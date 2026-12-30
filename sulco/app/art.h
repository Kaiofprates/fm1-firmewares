/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef SULCO_ART_H
#define SULCO_ART_H

#include <stdint.h>

enum sulco_pose {
    POSE_CURTINDO = 0,
    POSE_OUVINDO,
    POSE_FREIO,
    POSE_VIRANDO,
    POSE_CAFE,
    POSE_SONECA,
    POSE_COUNT
};

/* Pinta a capa 240x240 direto da Flash na faixa atual (band_y..band_y+band_h-1). */
void art_draw_cover_band(uint16_t *band, unsigned band_y, unsigned band_h, unsigned dim);

/* Pinta uma das 6 poses 112x112 do Bento em (dst_x, dst_y) dentro da faixa atual.
 * Indice 0 e transparente; dim=0 normal, dim=1 abajur quente/noturno, dim=2 madrugada. */
void art_draw_pose_band(uint16_t *band, unsigned band_y, unsigned band_h,
                        unsigned pose, int dst_x, int dst_y, unsigned dim);

#endif
