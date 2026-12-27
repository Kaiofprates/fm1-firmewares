/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* ORBITA: estacao polirritmica, acido e performance ao vivo para o M-VAVE FM-1.
 *
 * Usa os cinco motores reais de sintese do FM-1 simultaneamente:
 *   0: DX7  (Melodia / Solo tocavel e gravavel com REC)
 *   1: DX7  (Acordes FM multi-algoritmo)
 *   2: 303  (Baixo acido TB-303 com slide, acento, cutoff/reso/drive ao vivo)
 *   3: PLUCK (Cordas fisicas Karplus-Strong em loop polirritmico + auto-pan)
 *   4: PSG  (Brilho chip YM2149 em contra-ritmo + auto-pan)
 *   5: 808  (Bateria TR-808 completa com swing, probabilidade e viradas)
 *
 * Cada passo vale uma semicolcheia (16 passos = 1 compasso, 64 = 4 compassos). */
#ifndef ORBITA_H
#define ORBITA_H
#include "instrument.h"

enum {
    OB_LEAD = 0,
    OB_CHORDS = 1,
    OB_ACID = 2,
    OB_PLUCK = 3,
    OB_PSG = 4,
    OB_DRUMS = 5,
    OB_LAYERS = 6
};

enum {
    OB_SYSTEMS = 8,
    OB_BARS = 4,
    OB_BAR = 16,
    OB_KEYS = 16,
    OB_CHORD_KEYS = 11,
    OB_LEAD_VOICES = 4,
    OB_TUNINGS = 4
};

enum {
    OB_TUNE_12TET = 0,
    OB_TUNE_JUST = 1,
    OB_TUNE_TAPE = 2,
    OB_TUNE_MICRO = 3
};

struct ob_scene {
    uint8_t system;     /* 0..7 Sistema musical */
    uint8_t part;       /* 0 = Cena A, 1 = Cena B */
    uint8_t layers;     /* bitmask das 6 camadas ativas */
    uint8_t density;    /* 0..8 densidade euclidiana (padrao 4) */
    uint8_t poly_mode;  /* 0 = linear, 1 = polirritmia suave, 2 = polirritmia densa */
    uint8_t fill;       /* 1 = injeta virada 808 + dinamica */
    uint8_t tuning;     /* 0..3 modo de afinacao */
    int8_t shift;       /* transposicao em semitons (-6..+6) */
    uint32_t seed;      /* mutacao generativa de melodia/acido */
};

struct ob_palette {
    uint16_t primary;   /* cor principal RGB565 do Sistema */
    uint16_t secondary; /* cor secundaria RGB565 */
    uint16_t glow;      /* brilho suave do fundo/aneis */
};

const char *ob_name(unsigned system);
const char *ob_genre(unsigned system);
const char *ob_voice_name(unsigned voice);
const char *ob_tuning_name(unsigned tuning);
unsigned ob_bpm(unsigned system);
unsigned ob_swing(unsigned system);
unsigned ob_tonic(const struct ob_scene *s);
struct ob_palette ob_colors(unsigned system);

/* Comprimento em passos (16, 32, 48 ou 64) de cada pista na polirritmia atual. */
unsigned ob_track_length(const struct ob_scene *s, unsigned layer);

/* Gera os 64 passos de uma camada conforme cena, densidade euclidiana e seed. */
void ob_cells(const struct ob_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS]);

/* Cifra do compasso (0..3). \x81 = 'm', \x82 = 'b' (glifos em screen.c). */
void ob_chord_name(const struct ob_scene *s, unsigned bar, char out[10]);

/* Tecla branca 0..15 -> nota sempre dentro da escala do Sistema. */
unsigned ob_scale_note(const struct ob_scene *s, unsigned index);

/* Tecla preta 0..10 -> acorde aberto de 4 notas no campo harmonico. */
void ob_chord_notes(const struct ob_scene *s, unsigned index, uint8_t notes[4]);

/* Timbres FM de solo (0..3) e parametros iniciais do 303 do Sistema. */
void ob_lead_voice(unsigned voice, uint8_t patch[156]);
void ob_acid_defaults(unsigned system, uint8_t out[4]); /* cutoff, reso, envmod, drive */
void ob_space_defaults(unsigned system, uint8_t out[4]); /* rev_decay, dly_time, dly_fb, fx_ret */

/* Preenche as 8 tabelas de afinacao microtonal (cents -127..+127) para groove_tuning_apply. */
void ob_build_tuning(const struct ob_scene *s, struct groove_tuning out[GROOVE_TRACKS]);

#endif
