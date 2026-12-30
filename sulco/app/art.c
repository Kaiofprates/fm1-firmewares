/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* SULCO: decodificador RLE direto da Flash faixa-a-faixa (0 bytes de SRAM). */
#include "art.h"
#include "art.inc"

static inline uint16_t shade_rgb565(uint16_t c, unsigned dim)
{
    if (!dim) return c;
    unsigned r = (c >> 11) & 31U;
    unsigned g = (c >> 5) & 63U;
    unsigned b = c & 31U;
    if (dim == 1U) {
        /* Luz quente de abajur a noite: preserva o ambar e suaviza o azul. */
        r = (r * 21U) >> 5;
        g = (g * 19U) >> 5;
        b = (b * 16U) >> 5;
    } else {
        /* Modo madrugada bem suave. */
        r = (r * 10U) >> 5;
        g = (g * 9U) >> 5;
        b = (b * 11U) >> 5;
    }
    return (uint16_t)((r << 11) | (g << 5) | b);
}

void art_draw_cover_band(uint16_t *band, unsigned band_y, unsigned band_h, unsigned dim)
{
    uint16_t pal[16];
    for (unsigned i = 0; i < 16U; ++i) pal[i] = shade_rgb565(art_cover_pal[i], dim);

    for (unsigned ly = 0; ly < band_h; ++ly) {
        unsigned y = band_y + ly;
        if (y >= SULCO_COVER_SIZE) break;
        const uint8_t *p = art_cover_rle + art_cover_row[y];
        uint16_t *dst = band + ly * 240U;
        unsigned x = 0;
        while (x < 240U) {
            uint8_t b = *p++;
            uint16_t col = pal[b >> 4];
            unsigned run = (b & 0x0FU) + 1U;
            if (x + run > 240U) run = 240U - x;
            for (unsigned k = 0; k < run; ++k) dst[x + k] = col;
            x += run;
        }
    }
}

void art_draw_pose_band(uint16_t *band, unsigned band_y, unsigned band_h,
                        unsigned pose, int dst_x, int dst_y, unsigned dim)
{
    if (pose >= SULCO_POSE_COUNT) return;
    uint16_t pal[16];
    pal[0] = 0;
    for (unsigned i = 1U; i < 16U; ++i) pal[i] = shade_rgb565(art_pose_pal[i], dim);

    for (unsigned ly = 0; ly < band_h; ++ly) {
        int y = (int)(band_y + ly) - dst_y;
        if (y < 0 || y >= (int)SULCO_POSE_SIZE) continue;
        const uint8_t *p = art_pose_rle + art_pose_row[pose][y];
        uint16_t *dst = band + ly * 240U;
        unsigned sx = 0;
        while (sx < SULCO_POSE_SIZE) {
            uint8_t b = *p++;
            unsigned ci = b >> 4;
            unsigned run = (b & 0x0FU) + 1U;
            if (ci != 0U) {
                uint16_t col = pal[ci];
                int dx = dst_x + (int)sx;
                for (unsigned k = 0; k < run; ++k, ++dx) {
                    if (dx >= 0 && dx < 240) dst[dx] = col;
                }
            }
            sx += run;
        }
    }
}
