/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* NEBLINA: musica e timbres (presets.c) usados pela tela unica (screen.c).
 *
 * Cada passo do sequenciador vale uma colcheia, entao os 64 passos cobrem
 * oito compassos e o motor roda na metade do andamento mostrado na tela. */
#ifndef NEBLINA_H
#define NEBLINA_H
#include "instrument.h"

enum { NB_LEAD, NB_GUITAR, NB_PAD, NB_BASS, NB_DRUMS, NB_LAYERS };
enum { NB_SONGS = 8, NB_BARS = 8, NB_BAR = 8, NB_KEYS = 16, NB_STRUM = 7 };
/* Dose inicial de reverb, 0..10; cada ponto soma 5 / 4 / 10 aos efeitos. */
enum { NB_FOG = 7 };
enum { NB_VOICE_GUITAR, NB_VOICE_WHISPER, NB_VOICES };

struct nb_scene {
    uint8_t song, part;  /* part: 0 = A, 1 = B */
    uint8_t layers;      /* camadas que esta parte do arranjo usa */
    uint8_t improvise;   /* 0 = melodia escrita; 1 = melodia nova */
    int8_t shift;        /* transposicao em semitons */
    uint32_t seed;
};
const char *nb_name(unsigned song);
unsigned nb_bpm(unsigned song);
unsigned nb_tonic(const struct nb_scene *s);
/* Escreve os 64 passos de uma camada. */
void nb_cells(const struct nb_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS]);
/* Cifra de um compasso; \x81 = m e \x82 = b (glifos em screen.c). */
void nb_chord_name(const struct nb_scene *s, unsigned bar, char out[8]);
/* Tecla branca 0..15: sempre um grau da escala da musica. */
unsigned nb_scale_note(const struct nb_scene *s, unsigned index);
/* Tecla preta: acorde do campo harmonico aberto em quatro cordas. */
void nb_strum(const struct nb_scene *s, unsigned chord, uint8_t notes[4]);
void nb_voice(unsigned voice, uint8_t patch[156]);

/* Acordes gravados pelo usuario (project.c). Bits 0..26: teclas, a partir do
 * fa 53; bits 27..31: oitava + 2. Ficam no fim do setor de afinacao, com uma marca
 * propria: sem ela (setor novo ou usado pelo Garoa) os bancos abrem vazios. */
enum { NB_BANKS = 13, NB_SLOTS = 16 };
#define NB_EMPTY 0xffffffffU
extern uint32_t nb_chords[NB_BANKS][NB_SLOTS];
void nb_chords_save(void);                   /* grava 1,5 s depois da ultima mudanca */
int nb_chords_failed(void);
#endif
