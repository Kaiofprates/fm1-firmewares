/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Decodificador aritmetico adaptativo; o par dele e tools/build-art.py. */
#include "art.h"
#include "art.inc"
#include <stdlib.h>
#include <string.h>

enum { CONTEXTS = 768, POSE_BYTES = ART_SIZE * ART_SIZE / 2, COVER_BYTES = ART_COVER * ART_COVER / 2,
       PIXELS_PER_POLL = 1440 };
struct node { uint16_t p, n; };
static struct {
    uint8_t *cover, *poses, *out;
    const uint8_t *in;
    uint32_t low, high, code;
    unsigned at, width, total;
    uint8_t row[ART_COVER], left, corner, busy, front, shown, ready, cover_ready;
    struct node model[CONTEXTS];
} art;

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
static void begin(unsigned picture, uint8_t *out, unsigned width)
{
    for (unsigned i = 0; i < CONTEXTS; ++i) { art.model[i].p = 32768; art.model[i].n = 0; }
    memset(art.row, 0, sizeof art.row);
    art.in = art_packed + art_start[picture];
    art.low = art.code = 0; art.high = ~0U;
    for (unsigned i = 0; i < 4; ++i) art.code = art.code << 8 | *art.in++;
    art.out = out; art.width = width; art.total = width * width;
    art.at = 0; art.busy = 1;
}
int art_init(void)
{
    free(art.cover); free(art.poses);
    memset(&art, 0, sizeof art);
    art.cover = malloc(COVER_BYTES);
    art.poses = malloc(2U * POSE_BYTES);
    if (!art.cover || !art.poses) {
        /* Sem memoria a tela segue sem a personagem; a musica vem primeiro. */
        free(art.cover); free(art.poses); art.cover = art.poses = NULL;
        return 0;
    }
    begin(0, art.cover, ART_COVER);
    return 1;
}
static unsigned pixel(unsigned x)
{
    unsigned up = art.row[x], next = x + 1U < art.width ? art.row[x + 1U] : 0, node = 1;
    unsigned around = up * 16U + (art.left == up) * 8U + (art.corner == up) * 4U +
                      (art.corner == art.left) * 2U + (next == up);
    if (bit(&art.model[around])) return up;
    if (art.left != up && bit(&art.model[256U + around])) return art.left;
    while (node < 16U) node = node * 2U + bit(&art.model[512U + art.left * 16U + node]);
    return node - 16U;
}
int art_poll(void)
{
    if (!art.busy) return 0;
    for (unsigned n = 0; n < PIXELS_PER_POLL; ++n) {
        unsigned x = art.at % art.width;
        if (!x) art.left = art.corner = 0;
        unsigned value = pixel(x);
        art.corner = art.row[x];
        art.left = art.row[x] = (uint8_t)value;
        uint8_t *pair = &art.out[art.at / 2U];
        *pair = art.at & 1U ? (uint8_t)(*pair | value << 4) : (uint8_t)value;
        if (++art.at < art.total) continue;
        art.busy = 0;
        if (art.width == ART_COVER) art.cover_ready = 1; else art.ready = 1;
        return 0;
    }
    return 1;
}
void art_request(unsigned pose)
{
    if (!art.poses || art.busy || pose >= ART_POSES) return;
    art.ready = 0;
    begin(pose + 1U, art.poses + (art.front ^ 1U) * POSE_BYTES, ART_SIZE);
}
void art_swap(void)
{
    if (!art.ready) return;
    art.front ^= 1U; art.shown = 1; art.ready = 0;
}
const uint8_t *art_cover(void) { return art.cover_ready ? art.cover : NULL; }
void art_cover_free(void)
{
    if (!art.cover_ready) return;            /* Ainda sendo escrita. */
    free(art.cover); art.cover = NULL; art.cover_ready = 0;
}
const uint8_t *art_now(void) { return art.shown ? art.poses + art.front * POSE_BYTES : NULL; }
const uint8_t *art_next(void) { return art.ready ? art.poses + (art.front ^ 1U) * POSE_BYTES : NULL; }
