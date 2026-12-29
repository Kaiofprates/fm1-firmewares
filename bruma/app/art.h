/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* A capa e as poses da Bruma: 16 cores, dois pixels por byte. Na RAM ficam so
 * a capa, enquanto aparece, e duas poses: a que esta na tela e a proxima. */
#ifndef BRUMA_ART_H
#define BRUMA_ART_H
#include <stdint.h>
enum { ART_SIZE = 144, ART_COVER = 240 };
/* Ordem de POSES em tools/build-art.py. */
enum { ART_LOOK, ART_FLUTE, ART_STAR, ART_TWIRL, ART_BUBBLE, ART_LOUNGE, ART_TEA, ART_YAWN,
       ART_SLEEP, ART_WAVE, ART_DANCE, ART_HUG, ART_PEEK, ART_POSES };
extern const uint8_t art_cover_colors[16][3];
extern const uint8_t art_colors[16][3];      /* 0 = transparente */
/* So na tarefa de controle. art_poll descomprime algumas linhas por chamada,
 * sem atrasar o painel, e devolve 1 enquanto ha trabalho. */
int art_init(void);                          /* 0 = sem memoria, segue sem arte */
int art_poll(void);
void art_request(unsigned pose);             /* so com art_poll() == 0 */
void art_swap(void);                         /* a proxima pose vira a atual */
const uint8_t *art_cover(void);              /* NULL ate ficar pronta */
void art_cover_free(void);
const uint8_t *art_now(void);                /* NULL ate a primeira art_swap */
const uint8_t *art_next(void);               /* NULL ate ficar pronta */
#endif
