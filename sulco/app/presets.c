/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* SULCO: 8 discos de vinil brasileiros e lo-fi, cada um com Lado A e Lado B
 * (16 arranjos completos), 4 timbres FM sob medida e harmonia rica para tocar. */
#include "sulco.h"
#include "fm_patch.h"
#include "bass303.h"
#include "drum808.h"
#include <string.h>

/* Cores RGB565 dos selos de LP (inspirados em Elenco, Philips, Som Livre, Polydor). */
#define RGB565(r,g,b) (uint16_t)((((r)&0xF8)<<8)|(((g)&0xFC)<<3)|((b)>>3))

static const struct sulco_disc_info disc_meta[SU_DISCS] = {
    {"IPANEMA 64",  "BOSSA NOVA", 78, 65, 0, SU_V_FLAUTA, RGB565(226, 78, 56),  RGB565(250, 212, 130)},
    {"CONSOLACAO",  "SAMBA JAZZ", 92, 62, 1, SU_V_RHODES, RGB565(232, 166, 44), RGB565(255, 238, 182)},
    {"TIM E BRASA", "SOUL 70S",   96, 57, 1, SU_V_ORGAO,  RGB565(198, 52, 82),  RGB565(252, 182, 118)},
    {"SEBO 23H",    "LO-FI SP",   74, 63, 0, SU_V_RHODES, RGB565(64, 152, 148), RGB565(194, 238, 224)},
    {"BANDOLIM",    "CHORO ELEC", 88, 67, 0, SU_V_VIOLAO, RGB565(94, 148, 72),  RGB565(234, 232, 158)},
    {"MARACANA 76", "CLUBE MPB",  84, 64, 0, SU_V_FLAUTA, RGB565(68, 118, 198), RGB565(246, 206, 110)},
    {"COSMOS DUB",  "VINIL DUB",  76, 60, 1, SU_V_ORGAO,  RGB565(156, 78, 182), RGB565(244, 196, 104)},
    {"ULTIMA FAIXA","BOLERO 3H",  68, 58, 0, SU_V_RHODES, RGB565(188, 114, 68), RGB565(250, 226, 174)},
};

static const char *const voice_names[SU_VOICES] = {
    "RHODES", "VIOLAO", "FLAUTA", "ORGAO"
};

/* Formas de acorde na tabela do sequenciador (1..6).
 * Cada entrada: {qtd_notas, interv1, interv2, interv3} relativo a tonica. */
enum {
    SH_MAJ7 = 0, /* 0, 4, 7, 11 */
    SH_MIN7,     /* 0, 3, 7, 10 */
    SH_DOM7,     /* 0, 4, 7, 10 */
    SH_MAJ9,     /* 0, 4, 7, 14 */
    SH_MIN9,     /* 0, 3, 7, 14 */
    SH_DIM7,     /* 0, 3, 6, 9  */
    SH_COUNT
};

static const uint8_t chord_shapes[SH_COUNT][8] = {
    {4, 4, 7, 11},
    {4, 3, 7, 10},
    {4, 4, 7, 10},
    {4, 4, 7, 14},
    {4, 3, 7, 14},
    {4, 3, 6, 9},
};

/* Progressao harmonica: 8 compassos/meios-compassos (8 steps cada = 64 steps).
 * Cada acorde tem (deslocamento em semitons da tonica, forma SH_*). */
struct su_chord { int8_t semi; uint8_t shape; };

/* Melodia em 64 colcheias/semicolcheias:
 * '1'..'7' = graus da escala; 'a'..'g' = oitava acima;
 * 'L','M','N' = graus 5,6,7 abaixo; '-' sustenta; '.' pausa. */
struct su_side_data {
    struct su_chord prog[8];
    char melody[SU_STEPS + 1];
    uint8_t groove;  /* 0=bossa, 1=sambajazz, 2=soul, 3=lofi, 4=choro, 5=mpb, 6=dub, 7=bolero */
};

static const struct su_side_data sides[SU_DISCS][SU_SIDES] = {
    /* 0: IPANEMA 64 (Bossa Nova em F maior) */
    {
        { /* Lado A */
            {{0, SH_MAJ9}, {0, SH_MAJ7}, {2, SH_DOM7}, {2, SH_DOM7},
             {2, SH_MIN7}, {7, SH_DOM7}, {0, SH_MAJ7}, {7, SH_DOM7}},
            "5---3-2-1---3---5---3-2-3-------6---4-3-2---4---5---3-2-1-------",
            0
        },
        { /* Lado B: ponte lirica */
            {{5, SH_MAJ7}, {5, SH_MIN7}, {4, SH_MIN7}, {9, SH_DOM7},
             {2, SH_MIN9}, {7, SH_DOM7}, {0, SH_MAJ9}, {0, SH_MAJ7}},
            "..a-7-6-5---3---a---7-5-6-------4---6-a-7---5---3---5-2-1-------",
            0
        }
    },
    /* 1: CONSOLACAO (Samba-Jazz em D menor dorico) */
    {
        { /* Lado A */
            {{0, SH_MIN9}, {5, SH_DOM7}, {0, SH_MIN7}, {7, SH_MIN7},
             {3, SH_MAJ7}, {5, SH_DOM7}, {0, SH_MIN9}, {7, SH_DOM7}},
            "1--3-5--6-5-3-1-..5-6-a-7--5-3--5---3-1-2---4---1---3-5-1-------",
            1
        },
        { /* Lado B: improviso de Rhodes */
            {{5, SH_MAJ7}, {7, SH_DOM7}, {3, SH_MAJ7}, {0, SH_MIN7},
             {2, SH_MIN7}, {7, SH_DOM7}, {0, SH_MIN9}, {7, SH_DOM7}},
            "a--7-6--5-3-5-6-a---c-b-a-------6--5-3--2-3-5-3-1---..5-1-------",
            1
        }
    },
    /* 2: TIM E BRASA (Soul 70s em A menor) */
    {
        { /* Lado A */
            {{0, SH_MIN7}, {0, SH_MIN7}, {5, SH_DOM7}, {5, SH_DOM7},
             {3, SH_MAJ7}, {7, SH_MIN7}, {5, SH_DOM7}, {7, SH_DOM7}},
            "1---..1-3-4-5---..5-6-5-4---3---5---3-1-2---4---5---6-5-3-------",
            2
        },
        { /* Lado B: break soul cadenciado */
            {{5, SH_MAJ7}, {3, SH_MAJ7}, {0, SH_MIN9}, {7, SH_DOM7},
             {5, SH_MAJ7}, {2, SH_MIN7}, {7, SH_DOM7}, {0, SH_MIN7}},
            "a---6-5-3---5---a---c-a-7-------6---5-4-3---2---5---3-2-1-------",
            2
        }
    },
    /* 3: SEBO 23H (Lo-Fi SP em Eb maior) */
    {
        { /* Lado A */
            {{0, SH_MAJ9}, {9, SH_MIN9}, {2, SH_MIN9}, {7, SH_DOM7},
             {4, SH_MIN7}, {9, SH_MIN7}, {2, SH_MIN9}, {7, SH_DOM7}},
            "..5-3-2-1-------..6-5-3-2-------..a-7-5-6---3---4---3-2-1-------",
            3
        },
        { /* Lado B: chuva na madrugada */
            {{5, SH_MAJ7}, {4, SH_MIN7}, {2, SH_MIN9}, {0, SH_MAJ9},
             {9, SH_MIN7}, {2, SH_MIN7}, {7, SH_DOM7}, {0, SH_MAJ7}},
            "a-------7---5---6---4-3-5-------3---5-6-4---2---5---3-1-1-------",
            3
        }
    },
    /* 4: BANDOLIM (Choro Eletrico em G maior) */
    {
        { /* Lado A */
            {{0, SH_MAJ7}, {9, SH_DOM7}, {2, SH_MIN7}, {7, SH_DOM7},
             {0, SH_MAJ7}, {4, SH_MIN7}, {2, SH_MIN7}, {7, SH_DOM7}},
            "1-2-3-5-6-5-4-3-2-3-4-6-5-4-3-2-1-3-5-a-7-6-5-4-3-5-4-2-1-------",
            4
        },
        { /* Lado B: modulacao sentimental */
            {{9, SH_MIN7}, {4, SH_DOM7}, {9, SH_MIN7}, {2, SH_MIN7},
             {5, SH_MAJ7}, {0, SH_MAJ7}, {2, SH_DOM7}, {7, SH_DOM7}},
            "6-7-a-b-a-7-6-5-6-a-7-5-4-3-2-4-5-6-7-a-5-3-2-1-2-4-3-2-1-------",
            4
        }
    },
    /* 5: MARACANA 76 (Clube da Esquina em E maior) */
    {
        { /* Lado A */
            {{0, SH_MAJ9}, {2, SH_MAJ7}, {9, SH_MIN9}, {7, SH_MAJ7},
             {5, SH_MAJ7}, {4, SH_MIN7}, {2, SH_MIN9}, {7, SH_DOM7}},
            "3---5-7-6-------5---3-2-3-------a---7-6-5---3---4---6-5-3-------",
            5
        },
        { /* Lado B: refrao solar */
            {{5, SH_MAJ9}, {7, SH_MAJ7}, {0, SH_MAJ9}, {9, SH_MIN7},
             {5, SH_MAJ7}, {2, SH_MIN7}, {7, SH_DOM7}, {0, SH_MAJ9}},
            "a---b-c-b---7---a---7-5-6-------c---a-6-5---3---2---5-3-1-------",
            5
        }
    },
    /* 6: COSMOS DUB (Dub Analogico em C menor) */
    {
        { /* Lado A */
            {{0, SH_MIN7}, {0, SH_MIN7}, {5, SH_MIN7}, {5, SH_MIN7},
             {8, SH_MAJ7}, {7, SH_MIN7}, {0, SH_MIN7}, {7, SH_DOM7}},
            "1-------..3-5---4-------..1-4---6-------5---3---1-------..5-----",
            6
        },
        { /* Lado B: dub plate espacial */
            {{0, SH_MIN9}, {10, SH_MAJ7}, {8, SH_MAJ7}, {7, SH_DOM7},
             {5, SH_MIN7}, {3, SH_MAJ7}, {7, SH_DOM7}, {0, SH_MIN9}},
            "..a-----7-------6-------5-------4---6-5-3-------2---5---1-------",
            6
        }
    },
    /* 7: ULTIMA FAIXA (Bolero de Madrugada em Bb maior) */
    {
        { /* Lado A */
            {{0, SH_MAJ7}, {9, SH_MIN7}, {2, SH_MIN9}, {7, SH_DOM7},
             {4, SH_MIN7}, {9, SH_DOM7}, {2, SH_MIN7}, {7, SH_DOM7}},
            "5-----3-6-----4-2-----4-5-------a-----7-6-----5-4---3-2-1-------",
            7
        },
        { /* Lado B: despedida */
            {{5, SH_MAJ7}, {5, SH_MIN7}, {0, SH_MAJ9}, {9, SH_MIN7},
             {2, SH_MIN9}, {7, SH_DOM7}, {0, SH_MAJ9}, {0, SH_MAJ7}},
            "a-------7---6---5-------3-------4---5-6-5---2---1---------------",
            7
        }
    }
};

static const uint8_t scale_maj[7] = {0, 2, 4, 5, 7, 9, 11};
static const uint8_t scale_min[7] = {0, 2, 3, 5, 7, 9, 10}; /* dorico brasileiro! */

const struct sulco_disc_info *su_disc_info(unsigned disc)
{
    return &disc_meta[disc % SU_DISCS];
}

const char *su_voice_name(unsigned voice)
{
    return voice_names[voice % SU_VOICES];
}

/* Timbres DX7 feitos sob medida (Algoritmo 5: 3 pares modulador -> portadora). */
struct su_pair { uint8_t level, ratio, detune, mod_level, mod_ratio, mod_decay, mod_body; };
static const struct su_patch {
    char name[11];
    uint8_t rate[4], body, sustain, mod_attack;
    struct su_pair pair[3];
    uint8_t feedback, lfo_rate, lfo_delay, vibrato, tremolo, trem_s, vib_s;
} fm_patches[SU_VOICES] = {
    /* 0: RHODES QUENTE (tine cristalino curto + corpo redondo com tremolo suave) */
    {"RHODES    ", {99, 36, 22, 44}, 88, 0, 99,
     {{98, 1, 7, 68, 1, 36, 78}, {86, 1, 10, 62, 14, 72, 0}, {72, 2, 5, 52, 1, 46, 60}},
     1, 28, 0, 0, 14, 2, 0},
    /* 1: VIOLAO NYLON FM (ataque de unha suave, decaimento organico de madeira) */
    {"VIOLAO    ", {98, 44, 28, 46}, 82, 0, 99,
     {{98, 1, 7, 74, 1, 52, 45}, {84, 2, 8, 60, 3, 66, 20}, {58, 3, 6, 46, 5, 76, 0}},
     2, 18, 0, 0, 0, 0, 0},
    /* 2: FLAUTA DE MADEIRA (sopro aveludado e vibrato brasileiro tardio) */
    {"FLAUTA    ", {58, 48, 34, 48}, 96, 92, 64,
     {{98, 1, 7, 56, 1, 40, 84}, {76, 2, 8, 46, 1, 46, 78}, {54, 3, 6, 48, 1, 58, 56}},
     4, 34, 38, 10, 6, 1, 2},
    /* 3: ORGAO VALVULADO (Hammond quente de sebo, drawbars 8' + 4' + 2 2/3') */
    {"ORGAO     ", {94, 52, 40, 58}, 95, 93, 94,
     {{96, 1, 6, 58, 1, 40, 88}, {86, 2, 9, 52, 1, 42, 82}, {74, 3, 7, 48, 2, 48, 72}},
     3, 38, 0, 6, 12, 2, 1},
};

void su_voice(unsigned voice, uint8_t p[156])
{
    const struct su_patch *q = &fm_patches[voice % SU_VOICES];
    memset(p, 0, 156);
    for (unsigned op = 0; op < 6U; ++op) {
        uint8_t *v = p + 21U * op;
        const struct su_pair *pair = &q->pair[2U - op / 2U];
        unsigned carrier = op & 1U;
        v[0] = carrier ? q->rate[0] : q->mod_attack;
        v[1] = carrier ? q->rate[1] : pair->mod_decay;
        v[2] = q->rate[2];
        v[3] = q->rate[3];
        v[4] = 99;
        v[5] = carrier ? q->body : pair->mod_body;
        v[6] = carrier ? q->sustain : (q->sustain ? pair->mod_body : 0);
        v[8] = 39;
        v[10] = carrier ? 0 : 12;
        v[13] = 1;
        v[14] = carrier ? q->trem_s : 0;
        v[15] = carrier ? 2 : 3;
        v[16] = carrier ? pair->level : pair->mod_level;
        v[18] = carrier ? pair->ratio : pair->mod_ratio;
        v[20] = carrier ? pair->detune : 7;
    }
    for (unsigned i = 126; i < 130; ++i) p[i] = 99;
    for (unsigned i = 130; i < 134; ++i) p[i] = 50;
    p[134] = 4; /* Algoritmo 5 (0-based = 4) */
    p[135] = q->feedback;
    p[136] = 1;
    p[137] = q->lfo_rate;
    p[138] = q->lfo_delay;
    p[139] = q->vibrato;
    p[140] = q->tremolo;
    p[142] = 4;
    p[143] = q->vib_s;
    p[144] = 24;
    memcpy(p + 145, q->name, 10);
    p[155] = 63;
}

static uint8_t clamp_note(int n)
{
    while (n < 24) n += 12;
    while (n > 108) n -= 12;
    return (uint8_t)n;
}

uint8_t su_scale_note(unsigned disc, int transpose, unsigned white_index)
{
    const struct sulco_disc_info *d = su_disc_info(disc);
    const uint8_t *sc = d->minor ? scale_min : scale_maj;
    int note = (int)d->tonic + transpose + (int)(white_index / 7U) * 12 + (int)sc[white_index % 7U];
    return clamp_note(note);
}

void su_chord_notes(unsigned disc, unsigned side, int transpose,
                    unsigned black_index, uint8_t notes[4])
{
    const struct sulco_disc_info *d = su_disc_info(disc);
    const struct su_side_data *sd = &sides[disc % SU_DISCS][side % SU_SIDES];
    const struct su_chord *ch = &sd->prog[black_index & 7U];
    int root = 48 + (((int)d->tonic + transpose + ch->semi) % 12 + 12) % 12;
    notes[0] = clamp_note(root);
    notes[1] = clamp_note(root + chord_shapes[ch->shape][1]);
    notes[2] = clamp_note(root + chord_shapes[ch->shape][2]);
    notes[3] = clamp_note(root + chord_shapes[ch->shape][3]);
}

static void put_step(struct groove_step *cells, unsigned step, unsigned gate,
                     uint8_t note, uint8_t vel, unsigned chord_id)
{
    if (step >= SU_STEPS) return;
    if (gate < 1U) gate = 1U;
    if (gate > 15U) gate = 15U;
    /* Melodico: bits 0..4 acorde, 5..8 gate (0=50%, 15=passo cheio), bit 12 tie. */
    unsigned g_first = (gate > 1U) ? 15U : 11U;
    cells[step].note = note;
    cells[step].velocity = vel;
    cells[step].drums = (uint16_t)((chord_id & 31U) | (g_first << 5));
    for (unsigned k = 1U; k < gate && step + k < SU_STEPS; ++k) {
        cells[step + k].note = note;
        cells[step + k].velocity = vel;
        unsigned gk = (k + 1U < gate) ? 15U : 10U;
        cells[step + k].drums = (uint16_t)((chord_id & 31U) | (gk << 5) | (1U << 12));
    }
}

static void put_drum(struct groove_step *cells, unsigned step, uint16_t mask, uint8_t vel)
{
    if (step >= SU_STEPS) return;
    cells[step].note = 0; /* probabilidade 0 = sempre toca */
    if (vel > cells[step].velocity) cells[step].velocity = vel;
    cells[step].drums |= mask;
}

static int decode_degree(char c)
{
    if (c >= '1' && c <= '7') return (c - '1');
    if (c >= 'a' && c <= 'g') return 7 + (c - 'a');
    return -1;
}

static void fill_lead(const struct sulco_disc_info *d, const struct su_side_data *sd,
                      int transpose, struct groove_step *cells)
{
    const uint8_t *sc = d->minor ? scale_min : scale_maj;
    for (unsigned s = 0; s < SU_STEPS; ++s) {
        int deg = decode_degree(sd->melody[s]);
        if (deg < 0) continue;
        unsigned gate = 1U;
        while (s + gate < SU_STEPS && sd->melody[s + gate] == '-' && gate < 12U) ++gate;
        int n = (int)d->tonic + transpose + (deg / 7) * 12 + (int)sc[deg % 7];
        /* Expressao organica leve por posicao no compasso. */
        uint8_t vel = (uint8_t)(86U + ((s & 3U) == 0U ? 14U : 0U) + ((s * 7U) % 9U));
        put_step(cells, s, gate, clamp_note(n), vel, 0);
    }
}

static void fill_chords(const struct sulco_disc_info *d, const struct su_side_data *sd,
                        int transpose, struct groove_step *cells)
{
    static const uint8_t comp_mask[8] = {
        /* 0 bossa:  */ 0x49, /* 0, 3, 6 */
        /* 1 samba:  */ 0x49, /* 0, 3, 6 */
        /* 2 soul:   */ 0x15, /* 0, 2, 4 */
        /* 3 lofi:   */ 0x09, /* 0, 3 */
        /* 4 choro:  */ 0x55, /* 0, 2, 4, 6 */
        /* 5 mpb:    */ 0x29, /* 0, 3, 5 */
        /* 6 dub:    */ 0x44, /* contratempo 2, 6 (skank!) */
        /* 7 bolero: */ 0x49, /* 0, 3, 6 */
    };
    uint8_t mask = comp_mask[sd->groove & 7U];
    for (unsigned bar = 0; bar < 8U; ++bar) {
        const struct su_chord *ch = &sd->prog[bar];
        int root = 48 + (((int)d->tonic + transpose + ch->semi) % 12 + 12) % 12;
        unsigned base = bar * 8U;
        for (unsigned k = 0; k < 8U; ++k) {
            if (!((mask >> k) & 1U)) continue;
            unsigned gate = (sd->groove == 6U) ? 1U : (k == 0U ? 2U : 1U);
            uint8_t vel = (uint8_t)(k == 0U ? 82U : 68U);
            put_step(cells, base + k, gate, clamp_note(root), vel, ch->shape + 1U);
        }
    }
}

static void fill_pluck(const struct sulco_disc_info *d, const struct su_side_data *sd,
                       int transpose, struct groove_step *cells)
{
    /* Dedilhado de violao / bandolim nas notas do acorde atual. */
    static const int8_t arp[8][8] = {
        { 0, -1,  2,  1, -1,  3,  2, -1}, /* bossa */
        { 0,  2, -1,  3,  1, -1,  2,  1}, /* samba jazz */
        {-1, -1,  1, -1, -1,  2,  3, -1}, /* soul */
        { 0, -1, -1,  2, -1,  3, -1,  1}, /* lofi */
        { 0,  1,  2,  3,  2,  1,  3,  2}, /* choro */
        { 0,  2,  3, -1,  1,  2, -1,  3}, /* mpb */
        {-1, -1,  3, -1, -1, -1,  2, -1}, /* dub */
        { 0, -1,  1,  2,  3, -1,  2,  1}, /* bolero */
    };
    const int8_t *pat = arp[sd->groove & 7U];
    for (unsigned bar = 0; bar < 8U; ++bar) {
        const struct su_chord *ch = &sd->prog[bar];
        int root = 60 + (((int)d->tonic + transpose + ch->semi) % 12 + 12) % 12;
        uint8_t tones[4] = {
            clamp_note(root),
            clamp_note(root + chord_shapes[ch->shape][1]),
            clamp_note(root + chord_shapes[ch->shape][2]),
            clamp_note(root + chord_shapes[ch->shape][3]),
        };
        for (unsigned k = 0; k < 8U; ++k) {
            int idx = pat[k];
            if (idx < 0) continue;
            uint8_t vel = (uint8_t)(k == 0U ? 96U : 78U + (k * 3U) % 11U);
            put_step(cells, bar * 8U + k, 1U, tones[idx & 3], vel, 0);
        }
    }
}

static void fill_bass(const struct sulco_disc_info *d, const struct su_side_data *sd,
                      int transpose, struct groove_step *cells)
{
    for (unsigned bar = 0; bar < 8U; ++bar) {
        const struct su_chord *ch = &sd->prog[bar];
        int root = 36 + (((int)d->tonic + transpose + ch->semi) % 12 + 12) % 12;
        unsigned base = bar * 8U;
        if (sd->groove == 0U || sd->groove == 7U) {
            put_step(cells, base + 0U, 2U, clamp_note(root), 96, 0);
            put_step(cells, base + 3U, 1U, clamp_note(root + 7), 78, 0);
            put_step(cells, base + 4U, 2U, clamp_note(root + 7), 90, 0);
        } else if (sd->groove == 6U) {
            put_step(cells, base + 0U, 3U, clamp_note(root), 104, 0);
            put_step(cells, base + 5U, 2U, clamp_note(root + 7), 86, 0);
        } else if (sd->groove == 2U || sd->groove == 1U) {
            put_step(cells, base + 0U, 2U, clamp_note(root), 100, 0);
            put_step(cells, base + 3U, 2U, clamp_note(root + chord_shapes[ch->shape][1]), 86, 0);
            put_step(cells, base + 6U, 2U, clamp_note(root + 7), 92, 0);
        } else {
            put_step(cells, base + 0U, 3U, clamp_note(root), 96, 0);
            put_step(cells, base + 4U, 2U, clamp_note(root + 7), 84, 0);
            put_step(cells, base + 6U, 2U, clamp_note(root + 5), 80, 0);
        }
    }
}

static void fill_bell(const struct sulco_disc_info *d, const struct su_side_data *sd,
                      int transpose, struct groove_step *cells)
{
    for (unsigned bar = 0; bar < 8U; ++bar) {
        if ((bar & 1U) == 1U && sd->groove != 4U) continue;
        const struct su_chord *ch = &sd->prog[bar];
        int root = 72 + (((int)d->tonic + transpose + ch->semi) % 12 + 12) % 12;
        unsigned step = bar * 8U + ((bar & 2U) ? 6U : 2U);
        uint8_t note = clamp_note(root + chord_shapes[ch->shape][3]);
        put_step(cells, step, 2U, note, 118, 0);
    }
}

static void fill_drums(const struct su_side_data *sd, struct groove_step *cells)
{
    for (unsigned bar = 0; bar < 4U; ++bar) {
        unsigned b = bar * 16U;
        if (sd->groove == 0U) {
            /* Bossa: surdo/bumbo + aro suave (clave) + chimbal leve. */
            put_drum(cells, b + 0U,  (1U << D8_BD) | (1U << D8_CH), 92);
            put_drum(cells, b + 2U,  (1U << D8_CH), 64);
            put_drum(cells, b + 3U,  (1U << D8_RS), 82);
            put_drum(cells, b + 4U,  (1U << D8_CH), 66);
            put_drum(cells, b + 6U,  (1U << D8_RS) | (1U << D8_CH), 78);
            put_drum(cells, b + 8U,  (1U << D8_BD) | (1U << D8_CH), 88);
            put_drum(cells, b + 10U, (1U << D8_RS), 74);
            put_drum(cells, b + 12U, (1U << D8_CH), 66);
            put_drum(cells, b + 14U, (1U << D8_RS) | (1U << D8_CH), 76);
        } else if (sd->groove == 3U || sd->groove == 7U) {
            /* Lo-Fi / Bolero: bumbo macio no 0 e 10, caixa/aro no 4 e 12. */
            put_drum(cells, b + 0U,  (1U << D8_BD) | (1U << D8_CH), 96);
            put_drum(cells, b + 2U,  (1U << D8_CH), 62);
            put_drum(cells, b + 4U,  (1U << D8_SD) | (1U << D8_CH), 86);
            put_drum(cells, b + 6U,  (1U << D8_CH), 58);
            put_drum(cells, b + 10U, (1U << D8_BD) | (1U << D8_CH), 90);
            put_drum(cells, b + 12U, (1U << D8_SD) | (1U << D8_RS), 88);
            put_drum(cells, b + 14U, (1U << D8_CH), 62);
        } else if (sd->groove == 6U) {
            /* Dub one-drop: bumbo + aro juntos no 4 e 12. */
            put_drum(cells, b + 2U,  (1U << D8_CH), 68);
            put_drum(cells, b + 4U,  (1U << D8_BD) | (1U << D8_RS), 100);
            put_drum(cells, b + 6U,  (1U << D8_CH), 72);
            put_drum(cells, b + 10U, (1U << D8_CH), 66);
            put_drum(cells, b + 12U, (1U << D8_BD) | (1U << D8_RS), 96);
            put_drum(cells, b + 14U, (1U << D8_CH), 70);
        } else {
            /* Samba-Jazz / Soul / Choro / MPB: groove brasileiro vivo. */
            put_drum(cells, b + 0U,  (1U << D8_BD) | (1U << D8_CH), 98);
            put_drum(cells, b + 2U,  (1U << D8_CH), 68);
            put_drum(cells, b + 4U,  (1U << D8_SD) | (1U << D8_CH), 88);
            put_drum(cells, b + 6U,  (1U << D8_RS) | (1U << D8_CH), 74);
            put_drum(cells, b + 8U,  (1U << D8_BD) | (1U << D8_CH), 92);
            put_drum(cells, b + 10U, (1U << D8_CH), 70);
            put_drum(cells, b + 12U, (1U << D8_SD) | (1U << D8_CH), 90);
            put_drum(cells, b + 14U, (1U << D8_CH), 66);
            if (bar == 3U) put_drum(cells, b + 15U, (1U << D8_RS) | (1U << D8_HT), 78);
        }
    }
}

/* Kit TR-808 quentinho de sebo (bumbo seco, aro de bossa, escovinha suave). */
static void build_vinyl_kit(unsigned groove, uint8_t *data)
{
    static const uint8_t levels[D8_NUM] = {98, 76, 84, 70, 62, 66, 72, 54, 56, 60, 52};
    static const uint8_t pans[D8_NUM]   = {64, 60, 44, 64, 82, 48, 74, 80, 40, 76, 54};
    unsigned at = D8_NUM;
    for (unsigned variant = 0; variant < 2U; ++variant) {
        for (unsigned part = 0; part <= D8_NUM; ++part) {
            for (int i = 0; i < drum808_nparams((int)part); ++i) {
                const fm1_param_t *d = drum808_param((int)part, i);
                unsigned val = d->def;
                if (!strcmp(d->name, "Sound")) val = variant;
                if (part < D8_NUM) {
                    if (!strcmp(d->name, "Level")) val = levels[part];
                    else if (!strcmp(d->name, "Pan")) val = pans[part];
                    else if (!strcmp(d->name, "Rev"))
                        val = (part == D8_RS || part == D8_SD) ? (groove == 6U ? 72U : 42U)
                            : (part == D8_BD ? 4U : 18U);
                    else if (!strcmp(d->name, "Dly"))
                        val = (part == D8_RS && groove == 6U) ? 86U : 0U;
                    else if (!strcmp(d->name, "Decay") && part == D8_BD)
                        val = (groove == 0U || groove == 3U) ? 62U : 76U;
                    else if (!strcmp(d->name, "Tune") && part == D8_BD)
                        val = (groove == 6U) ? 46U : 52U;
                }
                if (val > d->max) val = d->max;
                data[at++] = (uint8_t)val;
            }
        }
    }
}

int su_build_disc(unsigned disc, unsigned side, int transpose, unsigned lead_voice,
                  struct groove_project *p)
{
    if (!p) return GROOVE_PROJECT_INVALID;
    disc %= SU_DISCS;
    side %= SU_SIDES;
    lead_voice %= SU_VOICES;

    const struct sulco_disc_info *d = &disc_meta[disc];
    const struct su_side_data *sd = &sides[disc][side];

    memset(p, 0, sizeof *p);
    memset(p->name, ' ', sizeof p->name);
    memcpy(p->name, d->name, strlen(d->name));
    p->tempo = d->bpm;
    p->mute = (uint8_t)(255U << SU_TRACKS); /* ativa 6 faixas, muta 6 e 7 */

    /* Efeitos de sala quentes (reverb + eco analogico suave). */
    p->effects[0] = 86;   /* reverb size/mix */
    p->effects[1] = 132;  /* delay tempo-sync */
    p->effects[2] = 36;   /* feedback suave */
    p->effects[3] = 48;   /* mix delay */

    groove_sequence_defaults(&p->sequence);
    p->sequence.swing = (sd->groove == 1U || sd->groove == 3U) ? 18 : 8;
    memcpy(p->sequence.chord, chord_shapes, sizeof chord_shapes);
    groove_project_arp_defaults(p);

    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_preset *v = &p->preset[t];
        v->modified = 1;
        v->sequence_pages = 0; /* 0 = 64 passos */

        if (t == SU_TRK_LEAD) {
            v->type = GROOVE_DX7;
            v->volume = 118;
            v->controls.envelope[2] = 100;
            su_voice(lead_voice, v->data);
            v->data[209] = 12 + 16 * 5;
            fill_lead(d, sd, transpose, p->step[t]);
        } else if (t == SU_TRK_CHORD) {
            v->type = GROOVE_DX7;
            v->volume = 92;
            v->controls.envelope[2] = 100;
            su_voice(side ? SU_V_ORGAO : SU_V_RHODES, v->data);
            v->data[209] = 14 + 16 * 3;
            fill_chords(d, sd, transpose, p->step[t]);
        } else if (t == SU_TRK_PLUCK) {
            v->type = GROOVE_PLUCK;
            v->volume = 116;
            v->data[0] = 68; /* decay */
            v->data[1] = 44; /* brightness quente de nylon */
            v->data[2] = 24; /* tuning centro (0..48) */
            v->data[3] = 48; /* release */
            v->data[209] = 10 + 16 * 2;
            v->controls.enabled = 1;
            v->controls.envelope[0] = 18;
            v->controls.envelope[1] = 36;
            v->controls.envelope[2] = 1; /* pan */
            v->controls.envelope[3] = 0; /* tri */
            fill_pluck(d, sd, transpose, p->step[t]);
        } else if (t == SU_TRK_BASS) {
            v->type = GROOVE_303;
            v->volume = 78;
            v->program = 0;
            v->controls.mono = 1;
            v->data[BASS303_CUTOFF] = 30;
            v->data[BASS303_RESO] = 14;
            v->data[BASS303_ENVMOD] = 22;
            v->data[BASS303_DECAY] = 56;
            v->data[BASS303_ACCENT] = 18;
            v->data[BASS303_WAVE] = 0;
            v->data[BASS303_TUNE] = 64;
            v->data[BASS303_VOLUME] = 68;
            v->data[BASS303_DRIVE] = 0;
            v->data[BASS303_DRVTYPE] = 0;
            v->data[BASS303_SLIDE] = 16;
            v->data[BASS303_ACCDEC] = 18;
            v->data[209] = 2;
            fill_bass(d, sd, transpose, p->step[t]);
        } else if (t == SU_TRK_BELL) {
            v->type = GROOVE_PSG;
            v->volume = 116;
            v->program = 0;
            v->data[0] = 0;  /* YM2149 */
            v->data[1] = 8;  /* attack */
            v->data[2] = 48; /* decay longo */
            v->data[3] = 36; /* release */
            v->data[209] = 15 + 16 * 6;
            v->controls.enabled = 1;
            v->controls.envelope[0] = 24;
            v->controls.envelope[1] = 54;
            v->controls.envelope[2] = 1;
            v->controls.envelope[3] = 0;
            fill_bell(d, sd, transpose, p->step[t]);
        } else if (t == SU_TRK_DRUM) {
            v->type = GROOVE_808;
            v->volume = 102;
            build_vinyl_kit(sd->groove, v->data);
            fill_drums(sd, p->step[t]);
        } else {
            v->type = GROOVE_PSG;
            v->volume = 0;
            v->program = 0;
            v->data[0] = 0;
            v->data[1] = 12;
            v->data[2] = 24;
            v->data[3] = 24;
        }
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}

const char *groove_factory_name(unsigned index)
{
    return index < SU_DISCS ? disc_meta[index].name : NULL;
}

int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (index >= SU_DISCS) return GROOVE_PROJECT_INVALID;
    return su_build_disc(index, 0, 0, disc_meta[index].voice, p);
}
