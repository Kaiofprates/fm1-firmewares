/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Os sons do quarto e da mata, sintetizados na hora: nada de amostras. */
#ifndef BRUMA_NATURE_H
#define BRUMA_NATURE_H
#include "fm1.h"
enum { NA_NOISE, NA_WIND, NA_FOREST, NA_WATER, NA_BELLS, NA_LAYERS };
/* Escrito pela tarefa de controle e lido pela interrupcao de audio. Cada
 * campo vale sozinho; o audio desliza ate o novo valor. 32767 = cheio. */
struct nature_control {
    volatile uint16_t level[NA_LAYERS];
    volatile uint16_t music;                 /* volume do instrumento */
    volatile uint8_t tonic;                  /* 0..11: os sinos afinam com a musica */
    volatile uint8_t night;                  /* 0..255: passaros dao lugar a grilos e coruja */
};
extern struct nature_control nature;
/* So na interrupcao: aplica o volume da musica e soma a natureza (Q23). */
FM1_AUDIO_CODE void nature_mix(int32_t *output);
/* Quanto o vento sopra agora, 0..255, para a tela acompanhar. */
unsigned nature_gust(void);
#endif
