/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRUMA: musicas e timbres (presets.c) usados pela tela unica (screen.c).
 *
 * Cada passo do sequenciador vale uma colcheia; o motor roda na metade do
 * andamento mostrado. Uma volta tem 48 passos: oito compassos de valsa ou
 * seis de quatro tempos. */
#ifndef BRUMA_H
#define BRUMA_H
#include "instrument.h"

enum { BR_LEAD, BR_HARP, BR_STRINGS, BR_BASS, BR_PARTS };
enum { BR_SONGS = 8, BR_STEPS = 48, BR_KEYS = 16, BR_STRUM = 7 };
enum { BR_REVERB = 6 };                      /* dose inicial, 0..10 */
enum { BR_BOX, BR_FLUTE, BR_KALIMBA, BR_PIANO, BR_VOICES };

struct br_scene {
    uint8_t song, part;  /* part: 0 = A, 1 = B */
    uint8_t parts;       /* instrumentos que este trecho usa */
    uint8_t improvise;   /* 0 = melodia escrita; 1 = melodia nova */
    uint8_t voice;       /* timbre da melodia */
    int8_t shift;        /* transposicao em semitons */
    uint32_t seed;
};
const char *br_name(unsigned song);
const char *br_voice_name(unsigned voice);
unsigned br_bpm(unsigned song);
unsigned br_song_voice(unsigned song);       /* o timbre que combina com ela */
unsigned br_tonic(const struct br_scene *s);
void br_cells(const struct br_scene *s, unsigned part, struct groove_step cells[GROOVE_STEPS]);
/* Tecla branca 0..15: sempre um grau da escala da musica. */
unsigned br_scale_note(const struct br_scene *s, unsigned index);
/* Tecla preta: acorde do campo harmonico em quatro notas. */
void br_strum(const struct br_scene *s, unsigned chord, uint8_t notes[4]);
void br_voice(unsigned voice, uint8_t patch[156]);
#endif
