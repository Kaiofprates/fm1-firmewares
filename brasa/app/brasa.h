/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRASA: Sertao Lo-Fi, Baiao, Xote, Coco, Maracatu e Dub Nordestino para o M-VAVE FM-1.
 *
 * Usa os 5 motores de sintese do FM-1 moldados para o universo do Sertao:
 *   0: DX7   (Sanfona / Rabeca / Pifano / Viola FM — tocavel e gravavel com REC)
 *   1: PLUCK (Viola Caipira / Violao de aco Karplus-Strong — dedilhados e acordes)
 *   2: 303   (Baixo quente de sanfona / Sub Dub com saturacao suave)
 *   3: DX7   (Fole / Cama harmonica em acordes 7, 7M, m7 e Lidio b7)
 *   4: PSG   (Triangulo de ferro metalico YM2149 em contra-tempo + auto-pan)
 *   5: 808   (Zabumba grave, bacalhau no aro, pandeiro, alfaia e agogo) */
#ifndef BRASA_H
#define BRASA_H
#include "instrument.h"

enum {
    BR_SANFONA   = 0,
    BR_VIOLA     = 1,
    BR_BAIXO     = 2,
    BR_FOLE      = 3,
    BR_TRIANGULO = 4,
    BR_ZABUMBA   = 5,
    BR_LAYERS    = 6
};

enum {
    BR_SONGS      = 8,
    BR_VOICES     = 4,
    BR_TUNINGS    = 4,
    BR_BARS       = 4,
    BR_BAR        = 16,
    BR_KEYS       = 16,
    BR_CHORD_KEYS = 11
};

enum {
    BR_TUNE_12TET  = 0,
    BR_TUNE_FITA   = 1,
    BR_TUNE_VIOLA  = 2,
    BR_TUNE_RABECA = 3
};

struct br_scene {
    uint8_t song;      /* 0..7 Noite no Sertao */
    uint8_t part;      /* 0 = Parte A, 1 = Parte B */
    uint8_t layers;    /* bitmask das 6 camadas */
    uint8_t tuning;    /* 0..3 afinacao (12-TET / FITA / VIOLA / RABECA) */
    uint8_t fill;      /* 1 = virada de zabumba e bacalhau */
    int8_t shift;      /* transposicao em semitons (-6..+6) */
    uint32_t seed;     /* 0 = melodia escrita; >0 = repente / improviso */
};

const char *br_name(unsigned song);
const char *br_rhythm(unsigned song);
const char *br_voice_name(unsigned voice);
const char *br_tuning_name(unsigned tuning);
unsigned br_bpm(unsigned song);
unsigned br_swing(unsigned song);
unsigned br_tonic(const struct br_scene *s);
unsigned br_default_voice(unsigned song);

void br_cells(const struct br_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS]);
void br_chord_name(const struct br_scene *s, unsigned bar, char out[10]);
unsigned br_scale_note(const struct br_scene *s, unsigned index);
void br_strum_notes(const struct br_scene *s, unsigned index, uint8_t notes[4]);
void br_lead_voice(unsigned voice, uint8_t patch[156]);
void br_defaults(unsigned song, uint8_t *bass_cut, uint8_t *viola_bright, uint8_t fx[4]);
void br_build_tuning(const struct br_scene *s, struct groove_tuning out[GROOVE_TRACKS]);

#endif
