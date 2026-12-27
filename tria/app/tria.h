/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* TRIA: mantra microtonal 24-TET e estacao dada-pitagocubista para o M-VAVE FM-1.
 *
 * Inspirado na fisica de braco duplo 24-TET, loops em fases e estetica geometrica
 * preto e branco de bolas e triangulos:
 *   0: PLUCK (Guitarra 24-TET com GROOVE_STEP_ALT +50c e gravacao REC ao vivo)
 *   1: DX7   (Contra-canto FM polimetrico em 48/32 passos com quartos de tom)
 *   2: 303   (Baixo duplo com overdrive RAT e raiz limpa nos graves)
 *   3: DX7   (Blocos harmonicos / drone microtonal nas teclas pretas e Fase 3)
 *   4: PSG   (Pulso chip YM2149 em contra-ritmo com auto-pan)
 *   5: 808   (Bateria seca de math-rock em agrupamentos impares + viradas) */
#ifndef TRIA_H
#define TRIA_H
#include "instrument.h"

enum {
    TR_GUIT   = 0,
    TR_CONTRA = 1,
    TR_BASS   = 2,
    TR_CHORD  = 3,
    TR_CHIP   = 4,
    TR_DRUMS  = 5,
    TR_LAYERS = 6
};

enum {
    TR_RITUALS    = 8,
    TR_TUNINGS    = 6,
    TR_VOICES     = 4,
    TR_PHASES     = 3,
    TR_BARS       = 4,
    TR_BAR        = 16,
    TR_KEYS       = 16,
    TR_CHORD_KEYS = 11
};

enum {
    TR_TUNE_24TET  = 0,
    TR_TUNE_BAYATI = 1,
    TR_TUNE_HIJAZ  = 2,
    TR_TUNE_PELOG  = 3,
    TR_TUNE_19TET  = 4,
    TR_TUNE_BOHLEN = 5
};

struct tr_scene {
    uint8_t ritual;      /* 0..7 Ritual/mantra */
    uint8_t phase;       /* 0=FASE 1 (Base), 1=FASE 2 (Duo), 2=FASE 3 (Tria) */
    uint8_t layers;      /* mascara manual das 6 camadas */
    uint8_t tuning;      /* 0..5 sistema microtonal */
    uint8_t micro_depth; /* 0..100% profundidade dos desvios em cents */
    uint8_t density;     /* 0..8 densidade ritmica */
    uint8_t poly_mode;   /* 0=64/64, 1=48/32, 2=48/16 */
    uint8_t fill;        /* 1=virada metrica de bateria */
    int8_t shift;        /* transposicao em semitons (-6..+6) */
    uint32_t seed;       /* mutacao dadaista do riff */
};

const char *tr_name(unsigned ritual);
const char *tr_meter(unsigned ritual);
const char *tr_tuning_name(unsigned tuning);
const char *tr_voice_name(unsigned voice);
unsigned tr_bpm(unsigned ritual);
unsigned tr_default_tuning(unsigned ritual);
unsigned tr_default_polarity(unsigned ritual); /* 0 = preto c/ bolas brancas, 1 = branco c/ bolas pretas */
unsigned tr_tonic(const struct tr_scene *s);

/* Mascara de camadas recomendada para cada fase do looper (FASE 1..3). */
uint8_t tr_phase_mask(unsigned phase);

/* Comprimento em passos (16, 32, 48 ou 64) de cada pista. */
unsigned tr_track_length(const struct tr_scene *s, unsigned layer);

/* Gera os 64 passos de uma camada, marcando quartos de tom com GROOVE_STEP_ALT. */
void tr_cells(const struct tr_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS]);

/* Nome da nota/acorde com indicador microtonal (ex: D\x83 = D meio-sustenido / 24-TET). */
void tr_label_at(const struct tr_scene *s, unsigned bar, char out[10]);

/* Tecla branca 0..15 -> nota na escala do Ritual (retorna bit ALT em *alt_out se quarto de tom). */
unsigned tr_scale_note(const struct tr_scene *s, unsigned index, unsigned *alt_out);

/* Tecla preta 0..10 -> bloco harmonico microtonal de 4 notas. */
void tr_chord_notes(const struct tr_scene *s, unsigned index, uint8_t notes[4]);

/* Constroi as 8 tabelas de afinacao real (main + alt em cents -127..+127). */
void tr_build_tuning(const struct tr_scene *s, struct groove_tuning out[GROOVE_TRACKS]);

/* Retorna o desvio em cents da classe de altura pc (0..11) na afinacao atual (para a regua 24-TET). */
int tr_pitch_cents(const struct tr_scene *s, unsigned pc, unsigned alt);

void tr_contra_voice(unsigned voice, uint8_t patch[156]);
void tr_defaults(unsigned ritual, uint8_t *pluck_bright, uint8_t *bass_drive, uint8_t fx[4]);

#endif
