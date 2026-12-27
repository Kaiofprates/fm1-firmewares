/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* TRIA, dezembro de 2026: motor microtonal 24-TET, riffs com GROOVE_STEP_ALT
 * (+50 cents), agrupamentos impares e arquitetura em 3 fases para o FM-1. */
#include "tria.h"
#include "fm_patch.h"
#include "bass303.h"
#include "drum808.h"
#include "pluck.h"
#include "psg.h"
#include <string.h>

/* Seis sistemas microtonais reais (cents relativos a tonica, -127..+127).
 * main = escala principal; alt = traste de quarto de tom (+50c ou -50c). */
static const struct {
    char name[9];
    int8_t main[12];
    int8_t alt[12];
} tunings[TR_TUNINGS] = {
    /* 0: 24-TET Neutro (terca neutra 350c, setima neutra 1050c, alt = +50c em tudo!) */
    {"24-TET",
     {  0, -50,   0,  50, -50,   0,  50,   0, -50,  50, -50,  50},
     { 50,   0,  50, 100,   0,  50, 100,  50,   0, 100,   0, 100}},
    /* 1: Maqam Bayati (2a meio-bemol -50c, 6a meio-bemol -50c, alt = +50c) */
    {"BAYATI",
     {  0,  50, -50,   0, -50,   0,  50,   0,   0, -50,   0, -50},
     { 50, 100,   0,  50,   0,  50, 100,  50,  50,   0,  50,   0}},
    /* 2: Hijaz 24 (2a baixa, 3a brilhante, 6a/7a microtonal, alt = -50c) */
    {"HIJAZ24",
     {  0, -24,  12,  48, -14,   0,  42,   2, -32,  36, -44,  18},
     {-50, -74, -38,  -2, -64, -50,  -8, -48, -82, -14, -94, -32}},
    /* 3: Pelog / Gamelan (intervalos assimetricos hipnoticos) */
    {"PELOG",
     {  0,  34, -26,  42, -38,  18, -48,  12,  44, -22,  36, -42},
     { 50,  84,  24,  92,  12,  68,   2,  62,  94,  28,  86,   8}},
    /* 4: 19-TET aproximado (tercas puras e semitons largos) */
    {"19-TET",
     {  0, -37,  26, -11,  53, -47,  16, -21,  42,   5, -32,  32},
     {-50, -87, -24, -61,   3, -97, -34, -71,  -8, -45, -82, -18}},
    /* 5: Bohlen-Pierce / Dada (deslocamento radical por tritava) */
    {"BOHLEN",
     {  0,  46, -28,  18,  64, -10,  36, -38,   8,  54, -20,  26},
     { 50,  96,  22,  68, 114,  40,  86,  12,  58, 104,  30,  76}}
};

/* Escalas base de 7 graus (a microafinacao esculpe os quartos de tom reais). */
static const uint8_t scales[6][7] = {
    {0, 2, 3, 5, 7, 8, 10}, /* 0: Menor / 24-TET */
    {0, 2, 3, 5, 7, 9, 10}, /* 1: Bayati / Dorico */
    {0, 1, 4, 5, 7, 8, 10}, /* 2: Hijaz */
    {0, 1, 3, 7, 8, 10, 11},/* 3: Pelog */
    {0, 2, 4, 6, 7, 9, 11}, /* 4: Lidio / 19-TET */
    {0, 2, 3, 6, 7, 9, 10}  /* 5: Dada / Bohlen */
};

/* Acordes quartais, suspensos e clusters que soam incriveis em 24-TET. */
static const uint8_t chord_shapes[6][8] = {
    {3, 5, 10},        /* 1: quartal (1-4-b7) */
    {4, 3, 7, 10},     /* 2: m7 (vira neutro 350c em 24-TET!) */
    {3, 7, 14},        /* 3: 5+9 aberta */
    {4, 4, 7, 11},     /* 4: 7M microtonal */
    {3, 5, 7},         /* 5: sus4 */
    {4, 2, 7, 10}      /* 6: 7sus2 */
};

struct tr_ritual {
    char name[11];
    char meter[11];
    uint8_t bpm, tonic, scale, tuning, polarity;
    uint8_t contra_voice, contra_len, chip_len; /* paginas: 1=16, 2=32, 3=48, 0=64 */
    uint8_t pluck_bright, bass_drive, bass_wave;
    uint8_t rev_decay, dly_time, dly_fb, fx_ret;
    uint8_t group_accent[16]; /* 1 = acento metrico impar (7+7+2, 5+5+6, etc.) */
    uint8_t root_deg[TR_BARS];
};

static const struct tr_ritual rituals[TR_RITUALS] = {
    /* 0: PIRAMIDE - Math-rock 24-TET em 7+7+2 (16 passos) */
    {"PIRAMIDE", "7+7+2", 124, 62, 0, TR_TUNE_24TET, 0,
     0, 3, 2, 114, 76, 0, 56, 131, 44, 58,
     {1,0,0,0,0,0,0, 1,0,0,0,0,0,0, 1,0}, {0, 0, 3, 4}},

    /* 1: BOLINHAS - Polka-dot staccato em Hijaz 24 (5+5+6) */
    {"BOLINHAS", "5+5+6", 132, 57, 2, TR_TUNE_HIJAZ, 1,
     1, 3, 1, 120, 88, 1, 48, 133, 52, 54,
     {1,0,0,0,0, 1,0,0,0,0, 1,0,0,0,0,0}, {0, 1, 0, 4}},

    /* 2: ANGINA - Urgencia cardiaca quarto-tom (3+3+3+3+4) */
    {"ANGINA", "3+3+3+3+4", 138, 64, 0, TR_TUNE_24TET, 0,
     2, 2, 3, 124, 98, 0, 44, 131, 38, 52,
     {1,0,0, 1,0,0, 1,0,0, 1,0,0, 1,0,0,0}, {0, 5, 3, 1}},

    /* 3: SAGUENAY - Mantra hipnotico Bayati (5+7+4) */
    {"SAGUENAY", "5+7+4", 112, 60, 1, TR_TUNE_BAYATI, 1,
     3, 3, 2, 102, 64, 1, 78, 133, 62, 74,
     {1,0,0,0,0, 1,0,0,0,0,0,0, 1,0,0,0}, {0, 3, 4, 2}},

    /* 4: CUBISMO - Contraponto pitagocubista em 19-TET (7+5+4) */
    {"CUBISMO", "7+5+4", 126, 59, 4, TR_TUNE_19TET, 0,
     0, 3, 2, 112, 72, 0, 62, 134, 48, 62,
     {1,0,0,0,0,0,0, 1,0,0,0,0, 1,0,0,0}, {0, 2, 4, 5}},

    /* 5: MASCARA - Transe alienigena Pelog (9+7) */
    {"MASCARA", "9+7", 118, 55, 3, TR_TUNE_PELOG, 1,
     2, 3, 1, 108, 68, 1, 74, 135, 58, 70,
     {1,0,0,0,0,0,0,0,0, 1,0,0,0,0,0,0}, {0, 3, 2, 4}},

    /* 6: RITUAL - Stoner microtonal pesado em Bayati (6+6+4) */
    {"RITUAL", "6+6+4", 106, 53, 1, TR_TUNE_BAYATI, 0,
     3, 2, 3, 98, 92, 0, 82, 133, 64, 76,
     {1,0,0,0,0,0, 1,0,0,0,0,0, 1,0,0,0}, {0, 0, 6, 4}},

    /* 7: VERTICE - Finale Bohlen-Pierce dadaista (5+3+5+3) */
    {"VERTICE", "5+3+5+3", 142, 61, 5, TR_TUNE_BOHLEN, 1,
     1, 3, 1, 122, 94, 1, 52, 131, 46, 58,
     {1,0,0,0,0, 1,0,0, 1,0,0,0,0, 1,0,0}, {0, 4, 3, 5}}
};

static const char *const voice_names[TR_VOICES] = {"TRIA FM", "FERRO", "SINO 24", "ORGAO"};

static unsigned euclid_hit(unsigned step, unsigned len, unsigned pulses, unsigned rot)
{
    if (!len || !pulses) return 0;
    if (pulses >= len) return 1;
    return (((step + rot) % len) * pulses) % len < pulses;
}

static unsigned dice(uint32_t *seed, unsigned sides)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return (*seed >> 8) % sides;
}

const char *tr_name(unsigned ritual) { return rituals[ritual % TR_RITUALS].name; }
const char *tr_meter(unsigned ritual) { return rituals[ritual % TR_RITUALS].meter; }
const char *tr_tuning_name(unsigned tuning) { return tunings[tuning % TR_TUNINGS].name; }
const char *tr_voice_name(unsigned voice) { return voice_names[voice % TR_VOICES]; }
unsigned tr_bpm(unsigned ritual) { return rituals[ritual % TR_RITUALS].bpm; }
unsigned tr_default_tuning(unsigned ritual) { return rituals[ritual % TR_RITUALS].tuning; }
unsigned tr_default_polarity(unsigned ritual) { return rituals[ritual % TR_RITUALS].polarity; }

unsigned tr_tonic(const struct tr_scene *s)
{
    int t = (int)rituals[s->ritual % TR_RITUALS].tonic + s->shift;
    return (unsigned)(t < 42 ? 42 : t > 74 ? 74 : t);
}

uint8_t tr_phase_mask(unsigned phase)
{
    /* FASE 1: Baixo + Bateria | FASE 2: + Guitarra 24 + PSG | FASE 3: Tudo */
    if (phase == 0) return (uint8_t)((1U << TR_BASS) | (1U << TR_DRUMS));
    if (phase == 1) return (uint8_t)((1U << TR_GUIT) | (1U << TR_BASS) | (1U << TR_CHIP) | (1U << TR_DRUMS));
    return (uint8_t)((1U << TR_LAYERS) - 1U);
}

static unsigned pages_to_steps(unsigned pages)
{
    return pages == 1 ? 16U : pages == 2 ? 32U : pages == 3 ? 48U : 64U;
}

unsigned tr_track_length(const struct tr_scene *s, unsigned layer)
{
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    if (layer == TR_CONTRA) {
        if (s->poly_mode == 0) return 64U;
        if (s->poly_mode == 2) return 48U;
        return pages_to_steps(r->contra_len);
    }
    if (layer == TR_CHIP) {
        if (s->poly_mode == 0) return 64U;
        if (s->poly_mode == 2) return 16U;
        return pages_to_steps(r->chip_len);
    }
    return 64U;
}

static unsigned scale_semi(unsigned ritual, unsigned deg)
{
    const uint8_t *sc = scales[rituals[ritual % TR_RITUALS].scale];
    return (deg / 7U) * 12U + sc[deg % 7U];
}

unsigned tr_scale_note(const struct tr_scene *s, unsigned index, unsigned *alt_out)
{
    unsigned note = tr_tonic(s) + scale_semi(s->ritual, index);
    if (note > 106U) note = 106U;
    /* Graus 2 e 5 da escala recebem marcacao de quarto de tom natural em 24-TET. */
    if (alt_out) *alt_out = ((index % 7U) == 2U || (index % 7U) == 5U) ? 1U : 0U;
    return note;
}

void tr_chord_notes(const struct tr_scene *s, unsigned index, uint8_t notes[4])
{
    unsigned root = 48U + (tr_tonic(s) + scale_semi(s->ritual, index % 7U)) % 12U;
    const uint8_t *sh = chord_shapes[index % 6U];
    notes[0] = (uint8_t)root;
    notes[1] = (uint8_t)(root + sh[1]);
    notes[2] = (uint8_t)(root + sh[2]);
    notes[3] = (uint8_t)(root + (sh[0] > 3 ? sh[3] : 12U));
}

void tr_label_at(const struct tr_scene *s, unsigned bar, char out[10])
{
    static const char names[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    unsigned deg = r->root_deg[bar % TR_BARS];
    unsigned pc = (tr_tonic(s) + scale_semi(s->ritual, deg)) % 12U;
    strcpy(out, names[pc]);
    /* Sinal microtonal quando ha desvio significativo nessa classe de altura. */
    int c = tr_pitch_cents(s, pc, 0);
    if (c >= 20) strcat(out, "\x83");      /* quarto-sustenido */
    else if (c <= -20) strcat(out, "\x84");/* quarto-bemol */
    else strcat(out, "24");
}

int tr_pitch_cents(const struct tr_scene *s, unsigned pc, unsigned alt)
{
    unsigned tonic_pc = tr_tonic(s) % 12U;
    unsigned rel = (pc + 12U - tonic_pc) % 12U;
    int raw = alt ? tunings[s->tuning % TR_TUNINGS].alt[rel]
                  : tunings[s->tuning % TR_TUNINGS].main[rel];
    int scaled = (raw * (int)s->micro_depth) / 100;
    return scaled < -127 ? -127 : scaled > 127 ? 127 : scaled;
}

void tr_build_tuning(const struct tr_scene *s, struct groove_tuning out[GROOVE_TRACKS])
{
    memset(out, 0, GROOVE_TRACKS * sizeof *out);
    if (!s->micro_depth) return;
    unsigned tonic_pc = tr_tonic(s) % 12U;
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        for (unsigned pc = 0; pc < 12U; ++pc) {
            unsigned rel = (pc + 12U - tonic_pc) % 12U;
            int m = tr_pitch_cents(s, pc, 0);
            int a = tr_pitch_cents(s, pc, 1);
            /* Fisica do braco duplo: no baixo (TR_BASS), tonica e quinta ficam
             * limpas para peso firme nos graves, enquanto o resto flexiona em 24-TET. */
            if (t == TR_BASS && (rel == 0 || rel == 7)) { m = 0; a /= 2; }
            out[t].main[pc] = (int8_t)m;
            out[t].alt[pc] = (int8_t)a;
        }
    }
}

static void put_step(struct groove_step *cells, unsigned at, unsigned len, unsigned note,
                     unsigned vel, unsigned chord, unsigned gate, unsigned prob, unsigned tie_f, unsigned alt_f)
{
    if (at >= GROOVE_STEPS) return;
    if (note > 112U) note = 112U;
    if (vel > 127U) vel = 127U;
    if (!len) len = 1;
    if (at + len > GROOVE_STEPS) len = GROOVE_STEPS - at;
    uint16_t bits = (uint16_t)((chord & 31U) | ((gate & 15U) << 5) | ((prob & 7U) << 9) |
                               (alt_f ? GROOVE_STEP_ALT : 0U));
    if (len > 1U) {
        cells[at].note = (uint8_t)note;
        cells[at].velocity = (uint8_t)vel;
        cells[at].drums = (uint16_t)(bits | (1U << 12));
        cells[at + len - 1U].note = (uint8_t)note;
        cells[at + len - 1U].velocity = (uint8_t)vel;
        cells[at + len - 1U].drums = bits;
    } else {
        cells[at].note = (uint8_t)note;
        cells[at].velocity = (uint8_t)vel;
        cells[at].drums = (uint16_t)(bits | (tie_f ? (1U << 12) : 0U));
    }
}

/* --- Camada 0: Guitarra 24-TET Karplus-Strong (riffs com +50c em GROOVE_STEP_ALT!) --- */
static void guit_cells(const struct tr_scene *s, struct groove_step *cells)
{
    /* Riffs de math-rock: valor >= 0 = grau da escala; bit 6 (0x40) = traste ALT (+50c)! */
    static const int8_t riffs[8][16] = {
        { 0, 2, 0x42, 4, -1, 3, 0x43, 0,  2, 0x42, 5, 4, -1, 0x41, 0, -1}, /* PIRAMIDE */
        { 0,-1, 0x41, 2,  4, 0,-1, 0x43,  2, 0, 0x45, 4,  2, 0x41, 0, -1}, /* BOLINHAS */
        { 0, 0x40, 2, 0, 0x42, 3, 0, 0x43, 4, 0, 0x44, 5,  4, 0x42, 1, 0}, /* ANGINA */
        { 0,-1, 2, 0x42, -1, 4,-1, 0x43,  2,-1, 0x41, 0, -1, 4, 0x44, 2},  /* SAGUENAY */
        { 0, 4, 0x42, 6,  4, 0x43, 2, 0,  5, 0x44, 2, 4,  0, 0x41, 3, -1}, /* CUBISMO */
        { 0,-1, 0x42, 3, -1, 5, 0x44, 3,  2, 0,-1, 0x43,  4, 0x42, 0, -1}, /* MASCARA */
        { 0, 0, 0x41,-1,  3, 0x42, 0, 0,  0x43,-1, 4, 0x44, 3, 0x41, 0,-1},/* RITUAL */
        { 0, 3, 0x45, 2,  0, 0x44, 6, 3,  0, 0x42, 5, 4,  0x46, 3, 1, 0}   /* VERTICE */
    };
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    unsigned tonic = tr_tonic(s);
    uint32_t rng = (s->seed + 3U) * 2654435761U ^ ((unsigned)s->ritual * 619U);
    unsigned pulses = 6U + s->density; /* 6..14 */

    for (unsigned bar = 0; bar < TR_BARS; ++bar) {
        unsigned base = bar * TR_BAR;
        unsigned rdeg = r->root_deg[bar];
        for (unsigned step = 0; step < TR_BAR; ++step) {
            int raw = riffs[s->ritual % TR_RITUALS][step];
            unsigned alt = 0;
            int deg = -1;
            if (s->seed == 0) {
                if (raw >= 0) {
                    alt = (raw & 0x40) != 0;
                    deg = (raw & 0x3f) + (int)rdeg;
                    if (bar == 3 && step >= 12) deg += 2;
                    if (s->density <= 2 && !r->group_accent[step] && (step & 1U)) deg = -1;
                } else if (s->density >= 6 && euclid_hit(step, 16, pulses, bar)) {
                    deg = (int)rdeg + (int)((step * 3U) % 6U);
                    alt = (step & 1U);
                }
            } else if (euclid_hit(step, 16, pulses, (bar * 5U + s->seed) % 16U)) {
                deg = (int)rdeg + (int)dice(&rng, 7);
                alt = dice(&rng, 3) == 0; /* 1/3 das notas mutadas caem em quarto de tom! */
            }
            if (deg >= 0) {
                unsigned note = tonic + scale_semi(s->ritual, (unsigned)deg);
                while (note > 88U) note -= 12U;
                unsigned acc = r->group_accent[step];
                unsigned vel = acc ? 124U : (alt ? 116U : 104U);
                unsigned gate = acc ? 10U : 7U;
                put_step(cells, base + step, 1, note, vel, 0, gate, 0, 0, alt);
            }
        }
    }
}

/* --- Camada 1: Contra-Canto FM polimetrico (48 ou 32 passos, com quartos de tom!) --- */
static void contra_cells(const struct tr_scene *s, struct groove_step *cells)
{
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    unsigned len = tr_track_length(s, TR_CONTRA);
    unsigned pulses = 7U + s->density * 2U;
    if (pulses >= len) pulses = len - 2U;
    static const uint8_t pat[8] = {4, 2, 6, 3, 7, 4, 5, 2};
    unsigned rot = 3U + (unsigned)(s->seed % 9U);
    unsigned idx = 0;
    for (unsigned step = 0; step < len; ++step) {
        if (!euclid_hit(step, len, pulses, rot)) continue;
        unsigned bar = (step / TR_BAR) % TR_BARS;
        unsigned deg = r->root_deg[bar] + pat[idx % 8U];
        unsigned note = tr_tonic(s) + 12U + scale_semi(s->ritual, deg);
        while (note > 94U) note -= 12U;
        unsigned alt = (idx % 3U == 1U); /* contra-canto alterna +50c em cada 3a nota */
        unsigned vel = (idx % 3U == 0U) ? 118U : 96U;
        put_step(cells, step, 1, note, vel, 0, 7, 0, 0, alt);
        ++idx;
    }
}

/* --- Camada 2: Baixo Duplo TB-303 RAT (ostinato firme nos acentos impares) --- */
static void bass_cells(const struct tr_scene *s, struct groove_step *cells)
{
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    for (unsigned bar = 0; bar < TR_BARS; ++bar) {
        unsigned base = bar * TR_BAR;
        unsigned rdeg = r->root_deg[bar];
        unsigned root = 36U + (tr_tonic(s) + scale_semi(s->ritual, rdeg)) % 12U;
        for (unsigned step = 0; step < TR_BAR; ++step) {
            unsigned acc = r->group_accent[step];
            unsigned hit = acc || (step % 4U == 2U && s->density >= 3) ||
                           (step == 15U && s->density >= 4);
            if (!hit) continue;
            unsigned note = root;
            unsigned alt = 0;
            if (step == 15U) { note += 2U; alt = 1; } /* subida em quarto de tom para a cabeca! */
            else if (!acc && (step % 4U == 2U)) note += 7U; /* quinta limpa */
            else if (bar == 3 && acc && step > 0) note += 12U;
            unsigned slide = (step == 15U && bar < 3U);
            put_step(cells, base + step, 1, note, acc ? 122U : 90U, 0, slide ? 15U : 8U, 0, slide, alt);
        }
    }
    cells[GROOVE_STEPS - 1U].drums &= (uint16_t)~(1U << 12);
}

/* --- Camada 3: Blocos Harmonicos Microtonais DX7 (acordes quartais/neutros) --- */
static void chord_cells(const struct tr_scene *s, struct groove_step *cells)
{
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    for (unsigned bar = 0; bar < TR_BARS; ++bar) {
        unsigned base = bar * TR_BAR;
        unsigned rdeg = r->root_deg[bar];
        unsigned root = 48U + (tr_tonic(s) + scale_semi(s->ritual, rdeg)) % 12U;
        unsigned cid = (bar % 2U == 0) ? 2U : 1U; /* m7 neutro / quartal */
        for (unsigned step = 0; step < TR_BAR; ++step) {
            if (!r->group_accent[step]) continue;
            unsigned alt = (bar == 2 && step > 0);
            put_step(cells, base + step, 2, root, step == 0 ? 102U : 86U, cid, 10, 0, 0, alt);
        }
    }
}

/* --- Camada 4: Pulso Chip YM2149 PSG (polimetria dadaista aguda) --- */
static void chip_cells(const struct tr_scene *s, struct groove_step *cells)
{
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    unsigned len = tr_track_length(s, TR_CHIP);
    unsigned pulses = 5U + s->density;
    if (pulses >= len) pulses = len - 1U;
    unsigned rot = 1U + (unsigned)(s->seed % 5U);
    unsigned idx = 0;
    for (unsigned step = 0; step < len; ++step) {
        if (!euclid_hit(step, len, pulses, rot)) continue;
        unsigned bar = (step / TR_BAR) % TR_BARS;
        unsigned deg = r->root_deg[bar] + ((idx % 4U) * 2U);
        unsigned note = tr_tonic(s) + 12U + scale_semi(s->ritual, deg);
        while (note > 94U) note -= 12U;
        put_step(cells, step, 1, note, (idx & 1U) ? 116U : 126U, 0, 5, 0, 0, (idx % 2U));
        ++idx;
    }
}

/* --- Camada 5: Bateria Klek (agrupamentos impares + rimshot seco + virada metrica) --- */
static void drum_cells(const struct tr_scene *s, struct groove_step *cells)
{
    const struct tr_ritual *r = &rituals[s->ritual % TR_RITUALS];
    for (unsigned at = 0; at < GROOVE_STEPS; ++at) {
        unsigned bar = at / TR_BAR;
        unsigned step = at % TR_BAR;
        struct groove_step *c = &cells[at];
        uint16_t mask = 0;
        if (r->group_accent[step]) mask |= 1U << D8_BD;
        /* Caixa deslocada no contragolpe do agrupamento impar! */
        if (step > 0 && r->group_accent[(step + 13U) % 16U]) mask |= 1U << D8_SD;
        if ((step % 2U == 0) || s->density >= 5) mask |= 1U << D8_CH;
        if (step == 14U && s->density >= 3) mask |= 1U << D8_OH;
        if (s->density >= 4 && euclid_hit(step, 16, 3U + s->density / 2U, bar * 3U))
            mask |= 1U << D8_RS;
        if (bar == 3 && step == 12U) mask |= 1U << D8_HT;
        if (bar == 3 && step == 14U) mask |= 1U << D8_MT;
        if (bar == 3 && step == 15U) mask |= 1U << D8_LT;

        /* Virada metrica ao segurar ARP (modulacao em grupos de 3). */
        if (s->fill && step >= 6U) {
            mask = 0;
            unsigned k = (step - 6U) % 3U;
            if (k == 0) mask = (1U << D8_SD) | (1U << D8_HT);
            else if (k == 1) mask = (1U << D8_MT) | (1U << D8_RS);
            else mask = (1U << D8_BD) | (1U << D8_LT);
            if (step == 15U) mask |= 1U << D8_CY;
        }
        if (mask) {
            c->drums = mask;
            c->note = 0;
            c->velocity = (mask & ((1U << D8_BD) | (1U << D8_SD))) ? 114U : 80U;
        }
    }
}

void tr_cells(const struct tr_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS])
{
    memset(cells, 0, GROOVE_STEPS * sizeof *cells);
    if (layer >= TR_LAYERS) return;
    switch (layer) {
    case TR_GUIT:   guit_cells(s, cells);   break;
    case TR_CONTRA: contra_cells(s, cells); break;
    case TR_BASS:   bass_cells(s, cells);   break;
    case TR_CHORD:  chord_cells(s, cells);  break;
    case TR_CHIP:   chip_cells(s, cells);   break;
    case TR_DRUMS:  drum_cells(s, cells);   break;
    default: break;
    }
}

/* --- Timbres DX7 (4 vozes de contra-canto + 1 bloco harmonico dadaista) --- */
struct tr_fm_pair { uint8_t c_lvl, c_rat, c_det, m_lvl, m_rat, m_dec, m_sus; };
struct tr_fm_recipe {
    char name[11];
    uint8_t alg, fb, r[4], l2, l3, m_atk;
    struct tr_fm_pair pair[3];
};

static const struct tr_fm_recipe fm_recipes[5] = {
    /* 0: TRIA FM - palhetada nervosa de math-rock */
    {"TRIA FM   ", 4, 4, {98, 56, 36, 54}, 68, 12, 99,
     {{96, 1, 6, 86, 1, 52, 50}, {92, 1, 8, 82, 3, 60, 28}, {80, 2, 7, 78, 5, 68, 14}}},
    /* 1: FERRO - guitarra metalica seca */
    {"FERRO     ", 0, 6, {99, 60, 40, 58}, 54, 0, 99,
     {{96, 1, 7, 88, 2, 58, 30}, {88, 1, 9, 82, 4, 66, 20}, {78, 2, 5, 80, 7, 72, 0}}},
    /* 2: SINO 24 - sino microtonal puro */
    {"SINO 24   ", 4, 1, {99, 44, 28, 44}, 74, 0, 99,
     {{95, 1, 5, 80, 3, 48, 35}, {90, 1, 9, 76, 7, 56, 20}, {76, 2, 7, 74, 11, 64, 0}}},
    /* 3: ORGAO - orgao combo psicodelico */
    {"ORGAO     ", 6, 4, {94, 48, 30, 52}, 92, 86, 94,
     {{94, 1, 6, 78, 2, 40, 82}, {90, 2, 8, 72, 1, 44, 76}, {78, 4, 7, 68, 3, 50, 66}}},
    /* 4: BLOCO - acordes secos para TR_CHORD */
    {"BLOCO 24  ", 4, 3, {96, 50, 32, 48}, 78, 28, 96,
     {{94, 1, 5, 80, 1, 48, 60}, {90, 1, 9, 74, 2, 52, 52}, {78, 2, 7, 70, 3, 58, 38}}}
};

static void build_fm(unsigned idx, uint8_t p[156])
{
    const struct tr_fm_recipe *q = &fm_recipes[idx % 5U];
    memset(p, 0, 156);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *v = p + 21U * op;
        const struct tr_fm_pair *pr = &q->pair[2U - op / 2U];
        unsigned car = op & 1U;
        v[0] = car ? q->r[0] : q->m_atk;
        v[1] = car ? q->r[1] : pr->m_dec;
        v[2] = q->r[2];
        v[3] = q->r[3];
        v[4] = 99;
        v[5] = car ? q->l2 : pr->m_sus;
        v[6] = car ? q->l3 : (q->l3 ? pr->m_sus : 0);
        v[8] = 39;
        v[10] = car ? 0 : 10;
        v[13] = 1;
        v[15] = car ? 2 : 3;
        v[16] = car ? pr->c_lvl : pr->m_lvl;
        v[18] = car ? pr->c_rat : pr->m_rat;
        v[20] = car ? pr->c_det : 7;
    }
    for (unsigned i = 126; i < 130; ++i) p[i] = 99;
    for (unsigned i = 130; i < 134; ++i) p[i] = 50;
    p[134] = q->alg; p[135] = q->fb; p[136] = 1;
    p[137] = 28; p[142] = 4; p[144] = 24;
    memcpy(p + 145, q->name, 10);
    p[155] = 63;
}

void tr_contra_voice(unsigned voice, uint8_t patch[156])
{
    build_fm(voice % TR_VOICES, patch);
}

void tr_defaults(unsigned ritual, uint8_t *pluck_bright, uint8_t *bass_drive, uint8_t fx[4])
{
    const struct tr_ritual *r = &rituals[ritual % TR_RITUALS];
    if (pluck_bright) *pluck_bright = r->pluck_bright;
    if (bass_drive) *bass_drive = r->bass_drive;
    if (fx) { fx[0] = r->rev_decay; fx[1] = r->dly_time; fx[2] = r->dly_fb; fx[3] = r->fx_ret; }
}

static void build_kit(uint8_t *data)
{
    /* Bateria seca, estalada e percussiva estilo Klek de Poitrine. */
    static const uint8_t lvls[D8_NUM] = {112, 98, 86, 86, 88, 92, 68, 54, 62, 66, 62};
    static const uint8_t pans[D8_NUM] = {64, 60, 40, 64, 88, 50, 74, 80, 38, 76, 54};
    unsigned at = D8_NUM;
    for (unsigned variant = 0; variant < 2; ++variant)
        for (unsigned part = 0; part <= D8_NUM; ++part)
            for (int i = 0; i < drum808_nparams((int)part); ++i) {
                const fm1_param_t *d = drum808_param((int)part, i);
                unsigned val = d->def;
                if (!strcmp(d->name, "Sound")) val = variant;
                if (part < D8_NUM) {
                    if (!strcmp(d->name, "Level")) val = lvls[part];
                    else if (!strcmp(d->name, "Pan")) val = pans[part];
                    else if (!strcmp(d->name, "Rev")) val = (part == D8_SD || part == D8_RS) ? 34U : 12U;
                    else if (!strcmp(d->name, "Decay") && part == D8_BD) val = 58U; /* bumbo seco */
                    else if (!strcmp(d->name, "Tune") && part == D8_SD) val = 82U;  /* caixa alta e estalada */
                }
                if (val > d->max) val = d->max;
                data[at++] = (uint8_t)val;
            }
}

const char *groove_factory_name(unsigned index)
{
    return index < TR_RITUALS ? rituals[index].name : NULL;
}

int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= TR_RITUALS) return GROOVE_PROJECT_INVALID;
    const struct tr_ritual *r = &rituals[index];
    memset(p, 0, sizeof *p);
    memset(p->name, ' ', sizeof p->name);
    memcpy(p->name, r->name, strlen(r->name));
    p->tempo = r->bpm;
    p->mute = (uint8_t)(255U << TR_LAYERS);
    p->effects[0] = r->rev_decay;
    p->effects[1] = r->dly_time;
    p->effects[2] = r->dly_fb;
    p->effects[3] = r->fx_ret;
    groove_sequence_defaults(&p->sequence);
    p->sequence.swing = 8;
    memcpy(p->sequence.chord, chord_shapes, sizeof chord_shapes);
    groove_project_arp_defaults(p);
    p->arp[TR_GUIT][0] = (uint8_t)(1U | (1U << 2) | (1U << 4) | (2U << 6));

    const struct tr_scene scene = {
        (uint8_t)index, 2, (uint8_t)((1U << TR_LAYERS) - 1U),
        r->tuning, 100, 4, 1, 0, 0, 0
    };

    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_preset *v = &p->preset[t];
        v->modified = 1;
        if (t == TR_GUIT) {
            /* Guitarra 24-TET Karplus-Strong seca e brilhante. */
            v->type = GROOVE_PLUCK;
            v->volume = 126;
            v->data[0] = 88;              /* DECAY */
            v->data[1] = r->pluck_bright; /* BRIGHT */
            v->data[2] = 24;              /* TUNE */
            v->data[3] = 36;              /* RELEASE */
            v->data[209] = (uint8_t)(4U + 16U * 5U);
        } else if (t == TR_CONTRA) {
            v->type = GROOVE_DX7;
            v->volume = 122;
            v->sequence_pages = r->contra_len; /* polimetria 48/32 passos! */
            v->controls.envelope[2] = 100;
            build_fm(r->contra_voice, v->data);
            v->data[209] = (uint8_t)(6U + 16U * 6U);
        } else if (t == TR_BASS) {
            /* Baixo duplo 303 com overdrive RAT para pegada de rock microtonal! */
            v->type = GROOVE_303;
            v->volume = 86;
            v->program = r->bass_wave;
            v->controls.mono = 1;
            v->data[BASS303_CUTOFF] = 68;
            v->data[BASS303_RESO] = 52;
            v->data[BASS303_ENVMOD] = 64;
            v->data[BASS303_DECAY] = 58;
            v->data[BASS303_ACCENT] = 96;
            v->data[BASS303_WAVE] = r->bass_wave;
            v->data[BASS303_TUNE] = 64;
            v->data[BASS303_VOLUME] = 70;
            v->data[BASS303_DRIVE] = r->bass_drive;
            v->data[BASS303_DRVTYPE] = BASS303_DRV_RAT;
            v->data[BASS303_SLIDE] = 44;
            v->data[BASS303_ACCDEC] = 16;
            v->data[209] = (uint8_t)(2U + 16U * 1U);
        } else if (t == TR_CHORD) {
            v->type = GROOVE_DX7;
            v->volume = 114;
            v->controls.envelope[2] = 100;
            build_fm(4, v->data);
            v->data[209] = (uint8_t)(8U + 16U * 6U);
        } else if (t == TR_CHIP) {
            v->type = GROOVE_PSG;
            v->volume = 114;
            v->program = 0;
            v->sequence_pages = r->chip_len;
            v->controls.enabled = 1;
            v->controls.envelope[0] = 28;
            v->controls.envelope[1] = 60;
            v->controls.envelope[2] = 1; /* auto-pan */
            v->controls.envelope[3] = 0;
            v->data[0] = 0; v->data[1] = 14; v->data[2] = 24; v->data[3] = 22;
            v->data[209] = (uint8_t)(5U + 16U * 7U);
        } else if (t == TR_DRUMS) {
            v->type = GROOVE_808;
            v->volume = 104;
            build_kit(v->data);
        } else {
            v->type = GROOVE_PSG;
            v->volume = 0;
            v->program = 0;
            v->data[0] = 0; v->data[1] = 16; v->data[2] = 24; v->data[3] = 32;
        }
        if (t < TR_LAYERS) tr_cells(&scene, t, p->step[t]);
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
