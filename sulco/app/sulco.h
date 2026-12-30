/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef SULCO_H
#define SULCO_H

#include <stdint.h>
#include "instrument.h"

enum {
    SU_DISCS = 8,
    SU_SIDES = 2,
    SU_STEPS = 64,
    SU_VOICES = 4,
    SU_TRACKS = 6
};

/* 6 faixas ativas: cada engine real do FM-1 no lugar certo do mix de vinil. */
enum {
    SU_TRK_LEAD = 0,   /* DX7: melodia principal (Rhodes / Violao / Flauta / Orgao) */
    SU_TRK_CHORD = 1,  /* DX7: acordes quentes de Rhodes / Orgao valvulado */
    SU_TRK_PLUCK = 2,  /* Karplus-Strong: violao nylon / bandolim / skank */
    SU_TRK_BASS = 3,   /* TB-303: baixo redondo abafado (drive off, cutoff baixo) */
    SU_TRK_BELL = 4,   /* YM2149 PSG: brilho vintage / vibrafone lo-fi */
    SU_TRK_DRUM = 5    /* TR-808: bumbo seco, caixa poeirenta, escovinha */
};

enum {
    SU_V_RHODES = 0,
    SU_V_VIOLAO,
    SU_V_FLAUTA,
    SU_V_ORGAO
};

struct sulco_disc_info {
    char name[13];
    char style[13];
    uint8_t bpm;
    uint8_t tonic;       /* nota MIDI da tonica (ex: 65 = F4) */
    uint8_t minor;       /* 0 = maior/lidio, 1 = menor/dorico */
    uint8_t voice;       /* timbre solista padrao */
    uint16_t label_col;  /* cor RGB565 do selo central do vinil */
    uint16_t label_hi;   /* cor de destaque do selo */
};

const struct sulco_disc_info *su_disc_info(unsigned disc);
const char *su_voice_name(unsigned voice);
void su_voice(unsigned voice, uint8_t patch[156]);

/* Constroi um projeto completo para um disco (0..7) e lado (0=A, 1=B),
 * com transposicao opcional (-6..+6) e timbre solista escolhido. */
int su_build_disc(unsigned disc, unsigned side, int transpose, unsigned lead_voice,
                  struct groove_project *p);

/* Notas para tocar ao vivo no teclado do FM-1 (brancas = escala, pretas = acordes). */
uint8_t su_scale_note(unsigned disc, int transpose, unsigned white_index);
void    su_chord_notes(unsigned disc, unsigned side, int transpose,
                       unsigned black_index, uint8_t notes[4]);

#endif
