/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef SULCO_DSP_H
#define SULCO_DSP_H

#include <stdint.h>
#include "fm1.h"
#include "fm1_block.h"

enum sulco_rpm_mode {
    SULCO_RPM_33 = 0,
    SULCO_RPM_45,
    SULCO_RPM_16,     /* Half-speed real (1 oitava abaixo) */
    SULCO_RPM_REV,    /* Reverso em tempo real */
    SULCO_RPM_COUNT
};

enum sulco_cabinet_mode {
    SULCO_CAB_HIFI = 0,   /* Valvulado quente */
    SULCO_CAB_MALA,       /* Vitrola de mala */
    SULCO_CAB_RADIO,      /* Radio AM antigo */
    SULCO_CAB_COUNT
};

/* Controles compartilhados entre a UI (tarefa de controle) e a interrupcao de audio. */
struct sulco_dsp_control {
    volatile uint8_t playing;      /* 1 = sequenciador tocando (prato gira) */
    volatile uint8_t vinyl_on;     /* 1 = poeira + chiado + risco na volta */
    volatile uint8_t rain_on;      /* 1 = chuva na janela ativa */
    volatile uint8_t brake;        /* 1 = segurando o prato (freio fisico) */
    volatile uint8_t stutter;      /* 1 = disco riscado (locked groove) */
    volatile uint8_t rpm_mode;     /* enum sulco_rpm_mode */
    volatile uint8_t cabinet;      /* enum sulco_cabinet_mode */
    volatile uint8_t wear;         /* 0..127: wow/flutter + valvulas + poeira (K1) */
    volatile uint8_t rain_level;   /* 0..127: intensidade da chuva na janela (K2) */
    volatile uint8_t warmth;       /* 0..127: abertura do filtro valvulado (K3) */
    volatile uint8_t pitch;        /* 0..127: pitch fader do prato, 64 = centro (K4) */
    volatile uint8_t music_gain;   /* 0..127: volume do vinil/musica */
    volatile uint8_t scratch_kick; /* contador incrementado ao trocar disco/lado */
};

extern struct sulco_dsp_control sulco_dsp;

/* Processa o bloco de 128 quadros estereo em 24 bits, antes do volume geral. */
FM1_AUDIO_CODE void sulco_dsp_process(int32_t *output);

/* Telemetria leve para a animacao da tela 240x240. */
uint16_t sulco_dsp_platter_angle(void); /* 0..65535 */
int16_t  sulco_dsp_speed_q8(void);      /* -256..+320 (256 = 1.0x) */
uint8_t  sulco_dsp_crackle_hit(void);   /* decai apos estalo de agulha */
uint8_t  sulco_dsp_vu(void);            /* 0..127 nivel pos-DSP */
void     sulco_dsp_reset(void);

#endif
