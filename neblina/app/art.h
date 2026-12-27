/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* A capa e os quadros da Neblina: 16 tons de cinza, dois pixels por byte. */
#ifndef NEBLINA_ART_H
#define NEBLINA_ART_H
#include <stdint.h>
enum { ART_W = 136, ART_H = 118, ART_COVER = 240 };
/* Ordem da folha de quadros. */
enum { ART_WAKE, ART_UP, ART_DOWN, ART_PLAY, ART_DREAM, ART_FADE, ART_FRAMES };
void art_init(void);
/* So na tarefa de controle: descomprime algumas linhas por chamada, sem
 * atrasar o painel. Devolve 1 enquanto ha trabalho. */
int art_poll(void);
const uint8_t *art_cover(void);              /* NULL ate ficar pronta */
void art_cover_free(void);
const uint8_t *art_frame(unsigned frame);    /* NULL ate ficar pronto */
#endif
