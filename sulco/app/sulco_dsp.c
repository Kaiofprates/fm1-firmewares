/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* SULCO: motor DSP de vitrola, fita, freio fisico, half-speed, reverso,
 * disco riscado e chuva na janela — tudo em aritmetica inteira dentro da
 * interrupcao de audio (128 quadros @ 44,1 kHz, 32 KiB de buffer estereo). */
#include "sulco_dsp.h"

enum {
    FRAMES = FM1_BLOCK_FRAMES,
    TAPE_BITS = 13,
    TAPE_LEN = 1 << TAPE_BITS,         /* 8192 frames @ 22.05 kHz = 371 ms estereo */
    TAPE_MASK = TAPE_LEN - 1,
    FULL = 32767,
    DROPS = 4
};

struct sulco_dsp_control sulco_dsp = {
    .playing = 0,
    .vinyl_on = 1,
    .rain_on = 1,
    .brake = 0,
    .stutter = 0,
    .rpm_mode = SULCO_RPM_33,
    .cabinet = SULCO_CAB_HIFI,
    .wear = 52,
    .rain_level = 42,
    .warmth = 96,
    .pitch = 64,
    .music_gain = 127,
    .scratch_kick = 0
};

struct rain_drop {
    uint32_t phase, inc;
    int32_t env, slide;
    uint8_t pan;
};

/* 32 KiB em SRAM para o buffer estereo do prato/fita. */
static int16_t tape[TAPE_LEN][2];

static struct {
    uint32_t seed;
    uint32_t widx;           /* indice de escrita no buffer 22.05 kHz */
    uint8_t dec_toggle;      /* alterna 0/1 para gravar 22.05 kHz */
    int32_t prev_in[2];      /* anti-aliasing simples na escrita */

    /* Cabecas de leitura em ponto fixo 16.16 (para modo normal e duplo-grao). */
    uint32_t rpos;           /* cabeca principal (normal / brake / stutter) */
    uint32_t grain_a, grain_b; /* par de cabecas com crossfade (16 RPM / reverso) */
    uint32_t grain_phase;    /* 0..65535 ciclo de crossfade triangular */
    uint8_t  prev_stutter;
    uint32_t stutter_anchor; /* inicio do sulco travado */
    uint32_t stutter_len;    /* comprimento do loop travado (em frames 22k) */

    /* Fisica do prato e wow/flutter. */
    int32_t  speed_q15;      /* velocidade atual (-32768..+42000; 32768 = 1.0x) */
    uint32_t platter_ang;    /* angulo acumulado do disco (0..2^32-1) */
    uint32_t wow_phase;      /* ~0.55 Hz (33 1/3 RPM) */
    uint32_t flut_phase;     /* ~5.9 Hz (correia do prato) */
    uint32_t rev_accum;      /* conta uma volta completa do LP para risco periodico */
    uint8_t  last_kick;
    int32_t  drop_click;     /* estalo de agulha pousando/trocando disco */

    /* Filtros de valvula / caixa / radio e vinil. */
    int32_t lp1[2], lp2[2], hp1[2];
    int32_t hiss_lp[2], hiss_hp[2];
    int32_t crackle_env[2];
    int32_t crackle_lp[2];

    /* Chuva na janela e pingos no vidro. */
    int32_t rain_lp1[2], rain_lp2[2], rain_swell;
    uint32_t rain_lfo;
    int32_t rain_gain_cur, vinyl_gain_cur;
    struct rain_drop drops[DROPS];
    int32_t thunder_env, thunder_lp;
    uint16_t thunder_wait;

    /* Telemetria para a tela. */
    volatile uint16_t ui_angle;
    volatile int16_t  ui_speed_q8;
    volatile uint8_t  ui_crackle;
    volatile uint8_t  ui_vu;
} st = {
    .seed = 0x501C0777U,
    .speed_q15 = 32768,
    .thunder_wait = 1800
};

#define INLINE static inline __attribute__((always_inline))

INLINE int32_t mul15(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 15);
}

INLINE uint32_t rng(void)
{
    return st.seed = st.seed * 1664525U + 1013904223U;
}

INLINE uint32_t rng_pick(uint32_t range)
{
    return ((rng() >> 16) * range) >> 16;
}

/* Seno por parabola corrigida em ponto fixo, retorna -32767..+32767. */
INLINE int32_t fast_sine(uint32_t phase)
{
    int32_t x = (int32_t)phase >> 16;
    int32_t a = x < 0 ? -x : x;
    int32_t y = (x * (32768 - a)) >> 13;
    if (y > FULL) y = FULL;
    else if (y < -FULL) y = -FULL;
    a = y < 0 ? -y : y;
    return y + (((((y * a) >> 15) - y) * 7373) >> 15);
}

INLINE int16_t clamp16(int32_t v)
{
    return v > 32767 ? 32767 : (v < -32768 ? -32768 : (int16_t)v);
}

INLINE int32_t clamp24(int32_t v)
{
    return v > 8388607 ? 8388607 : (v < -8388608 ? -8388608 : v);
}

/* Leitura interpolada linearmente do buffer circular estereo 16.16. */
INLINE void tape_read_interp(uint32_t pos16, int32_t out[2])
{
    uint32_t idx0 = (pos16 >> 16) & TAPE_MASK;
    uint32_t idx1 = (idx0 + 1U) & TAPE_MASK;
    int32_t frac = (int32_t)((pos16 >> 1) & 32767U);
    int32_t l0 = tape[idx0][0], l1 = tape[idx1][0];
    int32_t r0 = tape[idx0][1], r1 = tape[idx1][1];
    out[0] = l0 + mul15(l1 - l0, frac);
    out[1] = r0 + mul15(r1 - r0, frac);
}

/* Saturacao valvulada suave (harmonicos pares + soft-clipping em Q15). */
INLINE int32_t tube_warmth(int32_t x, int32_t drive_q15)
{
    /* x em escala ~int16 (-32768..+32767). */
    if (drive_q15 <= 0) return x;
    int32_t boosted = x + mul15(x, drive_q15);
    if (boosted > 48000) boosted = 48000;
    else if (boosted < -48000) boosted = -48000;
    /* Assimetria sutil de triodo + compressao suave x - k*x^3. */
    int32_t x2 = mul15(boosted, boosted);
    int32_t asym = mul15(x2, drive_q15 >> 3);
    int32_t x3 = mul15(x2, boosted);
    int32_t sat = boosted + asym - (x3 >> 2);
    /* Normaliza ganho para manter volume estavel. */
    int32_t atten = 32768 - (drive_q15 >> 2);
    return mul15(sat, atten);
}

void sulco_dsp_reset(void)
{
    for (unsigned i = 0; i < TAPE_LEN; ++i) {
        tape[i][0] = 0;
        tape[i][1] = 0;
    }
    sulco_dsp.playing = 0;
    sulco_dsp.vinyl_on = 1;
    sulco_dsp.rain_on = 1;
    sulco_dsp.brake = 0;
    sulco_dsp.stutter = 0;
    sulco_dsp.rpm_mode = SULCO_RPM_33;
    sulco_dsp.cabinet = SULCO_CAB_HIFI;
    sulco_dsp.wear = 52;
    sulco_dsp.rain_level = 42;
    sulco_dsp.warmth = 96;
    sulco_dsp.pitch = 64;
    sulco_dsp.music_gain = 127;
    st.widx = 0;
    st.rpos = (TAPE_LEN - 512U) << 16;
    st.grain_a = st.rpos;
    st.grain_b = ((TAPE_LEN - 2560U) & TAPE_MASK) << 16;
    st.grain_phase = 0;
    st.speed_q15 = 32768;
    st.prev_stutter = 0;
    st.drop_click = 0;
    st.ui_crackle = 0;
    st.ui_vu = 0;
}

uint16_t sulco_dsp_platter_angle(void) { return st.ui_angle; }
int16_t  sulco_dsp_speed_q8(void)      { return st.ui_speed_q8; }
uint8_t  sulco_dsp_crackle_hit(void)   { return st.ui_crackle; }
uint8_t  sulco_dsp_vu(void)            { return st.ui_vu; }

FM1_AUDIO_CODE void sulco_dsp_process(int32_t *output)
{
    /* Snapshot dos controles uma vez por bloco (2,9 ms). */
    const unsigned playing = sulco_dsp.playing;
    const unsigned vinyl_on = sulco_dsp.vinyl_on;
    const unsigned rain_on = sulco_dsp.rain_on;
    const unsigned brake = sulco_dsp.brake;
    const unsigned stutter = sulco_dsp.stutter;
    const unsigned rpm_mode = sulco_dsp.rpm_mode;
    const unsigned cabinet = sulco_dsp.cabinet;
    const int32_t wear = sulco_dsp.wear;           /* 0..127 */
    const int32_t rain_lvl = sulco_dsp.rain_level; /* 0..127 */
    const int32_t warmth = sulco_dsp.warmth;       /* 0..127 */
    const int32_t pitch = sulco_dsp.pitch;         /* 0..127, 64=centro */
    const int32_t music_g = sulco_dsp.music_gain;  /* 0..127 */

    /* Estalo curto de agulha pousando quando o usuario troca de disco ou lado. */
    uint8_t kick = sulco_dsp.scratch_kick;
    if (kick != st.last_kick) {
        st.last_kick = kick;
        st.drop_click = 14000;
        st.ui_crackle = 16;
    }

    /* Velocidade alvo do prato em Q15 (32768 = 1.0x). */
    int32_t pitch_delta = (pitch - 64) * 64; /* ~ +/-12.5% */
    int32_t target_speed = 32768 + pitch_delta;
    if (rpm_mode == SULCO_RPM_45) {
        target_speed += 2200; /* 45 RPM levemente mais vivo/agil */
    } else if (rpm_mode == SULCO_RPM_16) {
        target_speed = 16384 + (pitch_delta >> 1); /* 0.5x real! */
    } else if (rpm_mode == SULCO_RPM_REV) {
        target_speed = -(32768 + pitch_delta); /* reverso real! */
    }
    if (brake) {
        target_speed = 0;
    }

    /* Inercia fisica do prato: freio firme de ~0.65s (atrito + decaimento) e spin-up ~0.3s. */
    int32_t diff = target_speed - st.speed_q15;
    int32_t step_spd = diff >> 6;
    if (brake) {
        /* Atrito constante do dedo no prato garante parada limpa em zero! */
        if (st.speed_q15 > 0) step_spd -= 64;
        else if (st.speed_q15 < 0) step_spd += 64;
        if ((st.speed_q15 > 0 && st.speed_q15 + step_spd <= 0) ||
            (st.speed_q15 < 0 && st.speed_q15 + step_spd >= 0)) {
            st.speed_q15 = 0;
            step_spd = 0;
        }
    } else if (step_spd == 0 && diff != 0) {
        step_spd = diff > 0 ? 1 : -1;
    }
    st.speed_q15 += step_spd;

    /* Atualiza angulo do prato e contador de volta (1 volta = 1,8s em 33 RPM). */
    int32_t visual_spd = playing ? st.speed_q15 : (st.speed_q15 >> 3);
    if (!playing && !brake) visual_spd = 0;
    st.platter_ang += (uint32_t)(visual_spd * 210);
    st.ui_angle = (uint16_t)(st.platter_ang >> 16);
    st.ui_speed_q8 = (int16_t)(st.speed_q15 >> 7);

    /* Detecta transicao de entrada no modo DISCO RISCADO (locked groove). */
    if (stutter && !st.prev_stutter) {
        /* Trava os ultimos ~185 ms (4096 frames em 22.05 kHz). */
        st.stutter_len = 4096U;
        st.stutter_anchor = (st.widx - st.stutter_len) & TAPE_MASK;
        st.rpos = st.stutter_anchor << 16;
        st.drop_click = 9000;
        st.ui_crackle = 12;
    }
    st.prev_stutter = (uint8_t)stutter;

    /* Wow & Flutter: 0.55 Hz (furo excentrico) + 5.9 Hz (correia). */
    st.wow_phase += 6850000U;   /* ~0.55 Hz por bloco de 2.9 ms */
    st.flut_phase += 73500000U; /* ~5.9 Hz por bloco de 2.9 ms */
    int32_t wow = fast_sine(st.wow_phase);
    int32_t flut = fast_sine(st.flut_phase);
    /* Modula atraso de leitura suavemente proporcional ao desgaste (K1). */
    int32_t wf_depth = wear * 5; /* ate ~635 frames em 16.16 (~10 ms pico) */
    int32_t wf_mod = mul15(wow, wf_depth) + mul15(flut, wf_depth >> 2);

    /* Ganho suave para vinil e chuva (evita estalo ao ligar/desligar botoes). */
    int32_t vinyl_target = (vinyl_on && (playing || brake)) ? (4200 + wear * 165) : 0;
    /* Quando o prato desacelera no freio, o chiado da agulha acompanha a velocidade. */
    int32_t abs_spd = st.speed_q15 < 0 ? -st.speed_q15 : st.speed_q15;
    if (abs_spd > 32768) abs_spd = 32768;
    vinyl_target = mul15(vinyl_target, abs_spd);
    int32_t rain_target = rain_on ? (rain_lvl * 220) : 0;

    /* Risco periodico sincronizado na volta do prato quando desgaste >= 40. */
    if (vinyl_on && playing && abs_spd > 8000 && wear >= 40) {
        st.rev_accum += (uint32_t)abs_spd;
        /* ~620 blocos * 32768 ~= 1.8s = 33 1/3 RPM! */
        if (st.rev_accum >= 20316160U) {
            st.rev_accum -= 20316160U;
            int32_t pop = 5000 + wear * 95;
            st.crackle_env[0] += pop;
            st.crackle_env[1] += pop - (pop >> 3);
            st.ui_crackle = 10;
        }
    }

    /* Poeira aleatoria de vinil (mais frequente com K1 alto). */
    if (vinyl_on && abs_spd > 4000) {
        uint32_t prob = (uint32_t)(12 + (wear >> 2));
        if (rng_pick(1000U) < prob) {
            int32_t pop = (int32_t)(1800U + rng_pick((uint32_t)(2400 + wear * 55)));
            if (rng() & 1U) pop = -pop;
            unsigned side = rng() & 1U;
            st.crackle_env[side] += pop;
            st.crackle_env[side ^ 1U] += pop >> 2;
            if (pop > 4500 || pop < -4500) st.ui_crackle = 8;
        }
    }
    if (st.ui_crackle) --st.ui_crackle;

    /* Ondulacao lenta da chuva e disparo de pingos na vidraca. */
    st.rain_lfo += 1100000U;
    st.rain_swell = 22000 + (fast_sine(st.rain_lfo) >> 2);
    if (rain_on && rain_lvl > 6) {
        unsigned drop_chance = (unsigned)(14 + (rain_lvl >> 2));
        if (rng_pick(256U) < drop_chance) {
            struct rain_drop *d = &st.drops[rng_pick(DROPS)];
            if (d->env < 400) {
                /* Pingo no vidro: 550..1650 Hz subindo levemente (bolha/vidro). */
                uint32_t f = 550U + rng_pick(1100U);
                d->inc = f * 97391U;
                d->slide = (int32_t)(d->inc >> 6);
                d->env = (int32_t)(3000U + rng_pick(7500U));
                d->pan = (uint8_t)(24U + rng_pick(208U));
                d->phase = 0;
            }
        }
        /* Trovao distante muito sutil quando a chuva esta forte (K2 > 92). */
        if (rain_lvl > 92) {
            if (st.thunder_wait) --st.thunder_wait;
            else {
                st.thunder_env = 14000;
                st.thunder_wait = (uint16_t)(2600U + rng_pick(3200U));
            }
        }
    }

    /* Coeficientes do filtro de caixa/valvula (Q15). */
    /* warmth 0..127 -> lp_coef de ~3800 (abafado) ate ~28500 (aberto quente). */
    int32_t lp_coef = 3600 + warmth * 195;
    int32_t hp_coef = 220; /* remove DC suave */
    if (cabinet == SULCO_CAB_MALA) {
        lp_coef = (lp_coef * 3) >> 2;
        if (lp_coef > 14500) lp_coef = 14500;
        hp_coef = 1400; /* caixa de madeira pequena corta sub-grave */
    } else if (cabinet == SULCO_CAB_RADIO) {
        lp_coef = (lp_coef >> 1) + 2200;
        if (lp_coef > 9200) lp_coef = 9200;
        hp_coef = 3400; /* radio AM focado nos medios */
    }
    int32_t tube_drive = (wear * 185) + (cabinet == SULCO_CAB_MALA ? 4500 : 0);
    if (tube_drive > 24000) tube_drive = 24000;

    /* Usa o modo granular de duas cabecas quando em 16 RPM ou REVERSO (sem brake/stutter). */
    const unsigned dual_head = (!stutter && !brake && (rpm_mode == SULCO_RPM_16 || rpm_mode == SULCO_RPM_REV));
    /* Passo de leitura em 16.16 por amostra de 44.1 kHz: 0x8000 = 1.0x. */
    int32_t inc16 = st.speed_q15; /* ja esta em Q15: 32768 = 0x8000 = 0.5 frame/sample! */
    int32_t music_q15 = music_g * 258;
    int32_t peak_abs = 0;

    for (unsigned i = 0; i < FRAMES; ++i) {
        /* 1) Captura sinal da engine (24-bit -> 16-bit seguro) no buffer circular 22.05 kHz. */
        int32_t in_l = output[i * 2U] >> 8;
        int32_t in_r = output[i * 2U + 1U] >> 8;
        if (!stutter) {
            if (st.dec_toggle) {
                tape[st.widx][0] = clamp16((st.prev_in[0] + in_l) >> 1);
                tape[st.widx][1] = clamp16((st.prev_in[1] + in_r) >> 1);
                st.widx = (st.widx + 1U) & TAPE_MASK;
            } else {
                st.prev_in[0] = in_l;
                st.prev_in[1] = in_r;
            }
            st.dec_toggle ^= 1U;
        }

        /* 2) Leitura do prato/fita conforme o modo ativo. */
        int32_t sig[2] = {0, 0};

        if (stutter) {
            /* Disco riscado: loop travado em [stutter_anchor .. +stutter_len] com fade na emenda. */
            tape_read_interp(st.rpos, sig);
            int32_t step = inc16 > 0 ? inc16 : 32768;
            st.rpos += (uint32_t)step;
            uint32_t rel = ((st.rpos >> 16) - st.stutter_anchor) & TAPE_MASK;
            if (rel >= st.stutter_len) {
                st.rpos = st.stutter_anchor << 16;
                st.crackle_env[0] += 5500;
                st.crackle_env[1] += 4200;
                st.ui_crackle = 9;
            } else if (rel < 96U) {
                int32_t fade = (int32_t)(rel * 340U);
                sig[0] = mul15(sig[0], fade);
                sig[1] = mul15(sig[1], fade);
            } else if (rel > st.stutter_len - 96U) {
                int32_t fade = (int32_t)((st.stutter_len - rel) * 340U);
                sig[0] = mul15(sig[0], fade);
                sig[1] = mul15(sig[1], fade);
            }
        } else if (dual_head) {
            /* 16 RPM (half-speed) ou REVERSO com crossfade triangular sem clique! */
            int32_t sa[2], sb[2];
            tape_read_interp(st.grain_a, sa);
            tape_read_interp(st.grain_b, sb);
            /* Peso triangular 0..32767 em funcao de grain_phase (0..65535). */
            uint32_t ph = st.grain_phase;
            int32_t wa = (ph < 32768U) ? (int32_t)ph : (int32_t)(65535U - ph);
            int32_t wb = 32767 - wa;
            sig[0] = mul15(sa[0], wa) + mul15(sb[0], wb);
            sig[1] = mul15(sa[1], wa) + mul15(sb[1], wb);

            st.grain_a += (uint32_t)inc16;
            st.grain_b += (uint32_t)inc16;
            uint32_t prev_ph = st.grain_phase;
            /* Ciclo de janela ~240 ms (65536 / 6 ~= 10922 amostras @ 44.1 kHz). */
            st.grain_phase = (st.grain_phase + 6U) & 65535U;
            /* Quando wa zera (wrap em 0), reposiciona cabeca A atras do ponteiro de escrita. */
            if (st.grain_phase < prev_ph) {
                uint32_t back = (rpm_mode == SULCO_RPM_REV) ? 128U : 3600U;
                st.grain_a = ((st.widx - back) & TAPE_MASK) << 16;
            }
            /* Quando wb zera (passa por 32768), reposiciona cabeca B. */
            if (prev_ph < 32768U && st.grain_phase >= 32768U) {
                uint32_t back = (rpm_mode == SULCO_RPM_REV) ? 128U : 3600U;
                st.grain_b = ((st.widx - back) & TAPE_MASK) << 16;
            }
        } else {
            /* Modo normal 33/45 RPM + Wow & Flutter real + Freio fisico (Brake). */
            if (brake) {
                /* No freio, a cabeca de leitura avanca pela velocidade real desacelerando ate 0! */
                tape_read_interp(st.rpos, sig);
                st.rpos += (uint32_t)inc16;
                if (abs_spd < 4096) {
                    int32_t fade = abs_spd << 3;
                    sig[0] = mul15(sig[0], fade);
                    sig[1] = mul15(sig[1], fade);
                }
            } else {
                /* Calcula atraso alvo com wow/flutter + drift de pitch, mantendo a cabeca sempre segura. */
                uint32_t base_delay = 512U + (uint32_t)(wf_mod > -440 ? (440 + wf_mod) : 0);
                uint32_t target_pos = ((st.widx - base_delay) & TAPE_MASK) << 16;
                /* Se veio de brake/stutter, reaproxima suavemente sem salto brusco. */
                int32_t err = (int32_t)(target_pos - st.rpos);
                /* Envolve erro circular no espaco de TAPE_LEN << 16. */
                int32_t half_ring = (int32_t)(TAPE_LEN << 15);
                int32_t full_ring = (int32_t)(TAPE_LEN << 16);
                if (err > half_ring) err -= full_ring;
                else if (err < -half_ring) err += full_ring;
                if (err > (2048 << 16) || err < -(2048 << 16)) {
                    st.rpos = target_pos;
                } else {
                    st.rpos += (uint32_t)(inc16 + (err >> 9));
                }
                tape_read_interp(st.rpos, sig);
            }
        }

        /* 3) Saturacao valvulada + filtro de caixa de madeira / radio AM. */
        for (unsigned c = 0; c < 2U; ++c) {
            int32_t x = mul15(sig[c], music_q15);
            x = tube_warmth(x, tube_drive);
            /* Lowpass 2 polos suave + highpass de caixa. */
            st.lp1[c] += mul15(x - st.lp1[c], lp_coef);
            st.lp2[c] += mul15(st.lp1[c] - st.lp2[c], lp_coef);
            st.hp1[c] += mul15(st.lp2[c] - st.hp1[c], hp_coef);
            sig[c] = st.lp2[c] - st.hp1[c];
        }

        /* 4) Camada de vinil procedural (chiado quente + poeira + risco + pouso da agulha). */
        st.vinyl_gain_cur += (vinyl_target - st.vinyl_gain_cur) >> 8;
        if (st.vinyl_gain_cur > 8 || st.drop_click > 16 || st.crackle_env[0] || st.crackle_env[1]) {
            int32_t click_s = 0;
            if (st.drop_click > 16) {
                int32_t wn = ((int32_t)rng()) >> 18;
                click_s = mul15(wn, st.drop_click);
                st.drop_click -= (st.drop_click >> 7) + 1;
            }
            for (unsigned c = 0; c < 2U; ++c) {
                int32_t w = ((int32_t)rng()) >> 19; /* ruído base suave */
                st.hiss_lp[c] += (w - st.hiss_lp[c]) >> 2;
                st.hiss_hp[c] += (st.hiss_lp[c] - st.hiss_hp[c]) >> 4;
                int32_t hiss = mul15((st.hiss_lp[c] - st.hiss_hp[c]) * 3, st.vinyl_gain_cur);

                /* Poeira e risco com decaimento rapido tipo impulso de agulha. */
                int32_t pop = st.crackle_env[c];
                st.crackle_env[c] -= (pop >> 3) + (pop > 0 ? 1 : (pop < 0 ? -1 : 0));
                st.crackle_lp[c] += (pop - st.crackle_lp[c]) >> 1;
                int32_t dust = (pop - st.crackle_lp[c]) >> 1;

                sig[c] += hiss + dust + click_s;
            }
        }

        /* 5) Chuva na janela procedural (continua mesmo com o disco parado!). */
        st.rain_gain_cur += (rain_target - st.rain_gain_cur) >> 8;
        if (st.rain_gain_cur > 8) {
            int32_t rain_bus[2];
            for (unsigned c = 0; c < 2U; ++c) {
                int32_t w = ((int32_t)rng()) >> 18;
                st.rain_lp1[c] += (w - st.rain_lp1[c]) >> 2;
                st.rain_lp2[c] += (st.rain_lp1[c] - st.rain_lp2[c]) >> 4;
                int32_t bed = (st.rain_lp1[c] >> 1) + st.rain_lp2[c];
                rain_bus[c] = mul15(mul15(bed, st.rain_swell), st.rain_gain_cur);
            }
            /* Pingos batendo na vidraca (4 vozes estereo). */
            for (unsigned d = 0; d < DROPS; ++d) {
                struct rain_drop *dr = &st.drops[d];
                if (dr->env < 48) { dr->env = 0; continue; }
                int32_t ds = mul15(fast_sine(dr->phase) >> 3, mul15(dr->env, st.rain_gain_cur));
                dr->phase += dr->inc;
                int32_t right = dr->pan, left = 256 - right;
                rain_bus[0] += (ds * left) >> 8;
                rain_bus[1] += (ds * right) >> 8;
            }
            /* Trovao distante muito suave. */
            if (st.thunder_env > 32) {
                int32_t tw = ((int32_t)rng()) >> 17;
                st.thunder_lp += (tw - st.thunder_lp) >> 6;
                int32_t th = mul15(st.thunder_lp, mul15(st.thunder_env, st.rain_gain_cur));
                rain_bus[0] += th;
                rain_bus[1] += th;
            }
            sig[0] += rain_bus[0];
            sig[1] += rain_bus[1];
        }

        /* 6) Volta para 24-bit PCM com limitador seguro + medicao VU. */
        int32_t o0 = clamp24(sig[0] << 8);
        int32_t o1 = clamp24(sig[1] << 8);
        output[i * 2U] = o0;
        output[i * 2U + 1U] = o1;

        int32_t a0 = sig[0] < 0 ? -sig[0] : sig[0];
        int32_t a1 = sig[1] < 0 ? -sig[1] : sig[1];
        if (a0 > peak_abs) peak_abs = a0;
        if (a1 > peak_abs) peak_abs = a1;
    }

    /* Atualiza envelopes por bloco dos pingos de chuva e trovao. */
    for (unsigned d = 0; d < DROPS; ++d) {
        if (st.drops[d].env >= 48) {
            st.drops[d].env -= (st.drops[d].env >> 3) + 12;
            st.drops[d].inc += (uint32_t)st.drops[d].slide;
        }
    }
    if (st.thunder_env > 32) st.thunder_env -= (st.thunder_env >> 8) + 2;

    /* VU com decaimento suave para a tela. */
    unsigned vu_now = (unsigned)(peak_abs >> 7);
    if (vu_now > 127U) vu_now = 127U;
    if (vu_now > st.ui_vu) st.ui_vu = (uint8_t)vu_now;
    else if (st.ui_vu > 2U) st.ui_vu = (uint8_t)(st.ui_vu - 2U);
    else st.ui_vu = 0;
}
