/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Decodificador aritmetico adaptativo; o par dele e tools/build-art.py. */
#include "art.h"
#include "art.inc"
#include <stdlib.h>
#include <string.h>

enum { CONTEXTS = 256 * 16, FRAME_BYTES = ART_W * ART_H / 2, COVER_BYTES = ART_COVER * ART_COVER / 2,
       PIXELS_PER_POLL = 1440 };
struct node { uint16_t p, n; };
static struct {
    struct node *model;
    uint8_t *cover, *frames, *out;
    const uint8_t *in;
    uint32_t low, high, code;
    unsigned picture, at, width, total;
    uint8_t row[ART_COVER], left;
} art;

static void finish(void)
{
    free(art.model); art.model = NULL;
}
static unsigned bit(struct node *m)
{
    uint32_t span = art.high - art.low, p = m->p;
    uint32_t mid = art.low + (span >> 16) * p + ((span & 65535U) * p >> 16);
    unsigned value = art.code <= mid, rate = m->n < 5U ? m->n + 2U : 6U;
    if (value) { art.high = mid; p += (65535U - p) >> rate; }
    else { art.low = mid + 1U; p -= p >> rate; }
    m->p = (uint16_t)(p < 64U ? 64U : p > 65472U ? 65472U : p);
    if (m->n < 5U) ++m->n;
    while (!((art.low ^ art.high) >> 24)) {
        art.low <<= 8; art.high = art.high << 8 | 255U;
        art.code = art.code << 8 | *art.in++;
    }
    return value;
}
static void picture_begin(void)
{
    unsigned cover = art.picture == 0;
    art.out = cover ? art.cover : art.frames + (art.picture - 1U) * FRAME_BYTES;
    art.width = cover ? ART_COVER : ART_W;
    art.total = cover ? ART_COVER * ART_COVER : ART_W * ART_H;
    art.at = 0;
    memset(art.row, 0, sizeof art.row);
}
void art_init(void)
{
    free(art.cover); free(art.frames); finish();
    memset(&art, 0, sizeof art);
    art.cover = malloc(COVER_BYTES);
    art.frames = malloc(ART_FRAMES * FRAME_BYTES);
    art.model = malloc(CONTEXTS * sizeof *art.model);
    if (!art.cover || !art.frames || !art.model) {
        /* Sem memoria a tela segue sem a personagem; a musica vem primeiro. */
        free(art.cover); free(art.frames); art.cover = art.frames = NULL;
        finish();
        return;
    }
    for (unsigned i = 0; i < CONTEXTS; ++i) { art.model[i].p = 32768; art.model[i].n = 0; }
    art.in = art_packed; art.high = ~0U;
    for (unsigned i = 0; i < 4; ++i) art.code = art.code << 8 | *art.in++;
    picture_begin();
}
int art_poll(void)
{
    if (!art.model) return 0;
    for (unsigned n = 0; n < PIXELS_PER_POLL; ++n) {
        unsigned x = art.at % art.width, node = 1;
        if (!x) art.left = 0;
        struct node *tree = art.model + (art.row[x] * 16U + art.left) * 16U;
        while (node < 16U) node = node * 2U + bit(&tree[node]);
        art.left = art.row[x] = (uint8_t)(node - 16U);
        uint8_t *pair = &art.out[art.at / 2U];
        *pair = art.at & 1U ? (uint8_t)(*pair | art.left << 4) : art.left;
        if (++art.at < art.total) continue;
        if (++art.picture > ART_FRAMES) { finish(); return 0; }
        picture_begin();
    }
    return 1;
}
const uint8_t *art_cover(void) { return art.picture > 0 ? art.cover : NULL; }
void art_cover_free(void)
{
    if (!art.picture) return; /* Ainda sendo escrita. */
    free(art.cover); art.cover = NULL;
}
const uint8_t *art_frame(unsigned frame)
{ return art.frames && art.picture > frame + 1U ? art.frames + frame * FRAME_BYTES : NULL; }
