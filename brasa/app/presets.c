/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRASA, dezembro de 2026: 8 composicoes originais do Sertao (Baiao Lo-Fi, Xote,
 * Coco, Maracatu Dub, Seresta e Toada) no Modo Nordestino (Lidio b7 / Mixolidio). */
#include "brasa.h"
#include "fm_patch.h"
#include "bass303.h"
#include "drum808.h"
#include "pluck.h"
#include "psg.h"
#include <string.h>

/* Cinco escalas do universo nordestino (7 graus em semitons). */
static const uint8_t scales[5][7] = {
    {0, 2, 4, 6, 7, 9, 10}, /* 0: Modo Nordestino (Lidio b7 — alma do Baiao!) */
    {0, 2, 4, 5, 7, 9, 10}, /* 1: Mixolidio (Xote, Coco, Pifano) */
    {0, 2, 3, 5, 7, 8, 10}, /* 2: Menor natural (Seresta sertaneja) */
    {0, 2, 3, 5, 7, 9, 10}, /* 3: Dorico (Maracatu Dub) */
    {0, 2, 4, 5, 7, 9, 11}  /* 4: Maior (Toada de estrada de terra) */
};

/* Acordes quentes do Sertao: 7, 7M, m7, 6/9, sus4, M, m. */
static const uint8_t chord_shapes[7][8] = {
    {4, 4, 7, 10}, /* 1: 7 (dominante nordestino) */
    {4, 4, 7, 11}, /* 2: 7M */
    {4, 3, 7, 10}, /* 3: m7 */
    {4, 4, 7, 14}, /* 4: add9 / toada */
    {4, 5, 7, 10}, /* 5: 7sus4 */
    {3, 4, 7},     /* 6: M */
    {3, 3, 7}      /* 7: m */
};

struct br_song {
    char name[12];
    char rhythm[13];
    uint8_t bpm, tonic, scale, swing;
    uint8_t voice, groove_id, viola_style;
    uint8_t bass_cut, viola_bright;
    uint8_t rev_decay, dly_time, dly_fb, fx_ret;
    uint8_t chord_deg[2][BR_BARS];
    uint8_t chord_qual[2][BR_BARS]; /* 0..6 -> id 1..7 */
    int8_t melody[2][16];           /* -1 = pausa, 0..13 = grau da escala */
};

static const struct br_song songs[BR_SONGS] = {
    /* 0: ASA E BRASA - Baiao Lo-Fi em Re Lidio b7 (Modo Nordestino) */
    {"ASA E BRASA", "BAIAO LO-FI", 94, 62, 0, 28, 0, 0, 0, 56, 94,
     84, 133, 56, 78,
     {{0, 6, 3, 4}, {3, 4, 6, 0}},
     {{0, 5, 2, 0}, {1, 0, 5, 0}},
     {{ 0,-1, 2, 3, 4,-1, 3, 2,  4,-1, 6, 4, 3, 2, 0,-1},
      { 7,-1, 6, 4, 3,-1, 4, 6,  7,-1, 9, 7, 6, 4, 2,-1}}},

    /* 1: XOTE DA LUA - Xote lento de fogueira em Sol Mixolidio */
    {"XOTE DA LUA", "XOTE LENTO", 88, 55, 1, 32, 0, 1, 1, 48, 88,
     92, 134, 50, 82,
     {{0, 0, 3, 4}, {3, 0, 4, 0}},
     {{0, 3, 1, 0}, {1, 0, 4, 0}},
     {{ 4,-1,-1, 2, 4,-1, 5, 4,  2,-1,-1, 0, 2,-1, 4,-1},
      { 7,-1, 6, 5, 4,-1, 2, 4,  6,-1, 5, 4, 2,-1, 0,-1}}},

    /* 2: MANDACARU - Baiao Dub espacial com Rabeca em La Lidio b7 */
    {"MANDACARU", "BAIAO DUB", 102, 57, 0, 24, 1, 0, 2, 52, 98,
     98, 133, 74, 92,
     {{0, 6, 0, 4}, {3, 6, 4, 0}},
     {{0, 5, 0, 4}, {2, 5, 0, 0}},
     {{ 0, 3,-1, 4, 6,-1, 4, 3,  2,-1, 0, 3, 4,-1, 6,-1},
      { 7,-1, 6, 4, 6,-1, 7, 9,  7, 6, 4,-1, 3, 2, 0,-1}}},

    /* 3: SERESTA 3H - Seresta lo-fi de madrugada em Mi Menor */
    {"SERESTA 3H", "SERESTA", 78, 64, 2, 22, 3, 4, 1, 44, 80,
     104, 135, 62, 88,
     {{0, 5, 3, 4}, {3, 2, 5, 4}},
     {{2, 1, 2, 0}, {2, 1, 1, 0}},
     {{ 4,-1,-1, 2, 3,-1, 2, 0, -1,-1, 2, 3, 4,-1,-1,-1},
      { 7,-1, 6, 4, 5,-1, 4, 2,  3,-1, 2, 0, 2,-1,-1,-1}}},

    /* 4: CARUARU - Banda de Pifanos e Coco sincopado em Do Mixolidio */
    {"CARUARU", "COCO PIFANO", 112, 60, 1, 18, 2, 2, 0, 62, 108,
     68, 131, 42, 66,
     {{0, 6, 0, 4}, {0, 3, 6, 4}},
     {{0, 5, 0, 0}, {0, 1, 5, 0}},
     {{ 0, 2, 4,-1, 6, 4, 2, 0,  4, 6, 7,-1, 6, 4, 2,-1},
      { 7, 6, 7, 9, 7,-1, 6, 4,  7, 6, 4, 2, 4,-1, 0,-1}}},

    /* 5: SOL DO MEIO - Maracatu Dub com alfaias em Fa Dorico */
    {"SOL DO MEIO", "MARACATU", 98, 53, 3, 20, 1, 3, 2, 50, 96,
     94, 133, 68, 86,
     {{0, 0, 6, 3}, {0, 5, 6, 4}},
     {{2, 2, 5, 0}, {2, 1, 5, 2}},
     {{ 0,-1, 2, 3,-1, 5, 3, 2,  0,-1, 6, 5, 3,-1, 2,-1},
      { 7,-1, 5, 3, 5,-1, 7, 5,  6,-1, 5, 3, 2,-1, 0,-1}}},

    /* 6: POEIRA FINA - Toada de estrada de terra em Mib Maior */
    {"POEIRA FINA", "TOADA LO-FI", 84, 63, 4, 26, 3, 4, 1, 46, 86,
     96, 134, 54, 84,
     {{0, 5, 3, 4}, {3, 4, 2, 5}},
     {{1, 2, 1, 3}, {1, 3, 2, 2}},
     {{ 2,-1, 4, 5, 4,-1, 2, 0, -1, 2, 4,-1, 5, 4, 2,-1},
      { 7,-1, 5, 4, 5,-1, 7, 9,  7,-1, 5, 4, 2,-1, 0,-1}}},

    /* 7: CANGACO DUB - Forro-Dub psicodelico em Si Lidio b7 */
    {"CANGACO DUB", "FORRO DUB", 108, 59, 0, 24, 0, 0, 2, 58, 102,
     102, 133, 78, 94,
     {{0, 6, 3, 4}, {0, 3, 6, 4}},
     {{0, 5, 0, 4}, {0, 2, 5, 0}},
     {{ 0, 3, 4,-1, 6, 4, 3, 0,  4, 6, 7,-1, 6, 3, 0,-1},
      { 7,-1, 9, 7, 6, 4, 3,-1,  4, 6, 7, 9, 7, 6, 4,-1}}}
};

static const char *const voice_names[BR_VOICES] = {"SANFONA", "RABECA", "PIFANO", "VIOLA FM"};
static const char *const tuning_names[BR_TUNINGS] = {"12-TET", "FITA", "VIOLA", "RABECA"};

static unsigned dice(uint32_t *seed, unsigned sides)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return (*seed >> 8) % sides;
}

const char *br_name(unsigned song) { return songs[song % BR_SONGS].name; }
const char *br_rhythm(unsigned song) { return songs[song % BR_SONGS].rhythm; }
const char *br_voice_name(unsigned voice) { return voice_names[voice % BR_VOICES]; }
const char *br_tuning_name(unsigned tuning) { return tuning_names[tuning % BR_TUNINGS]; }
unsigned br_bpm(unsigned song) { return songs[song % BR_SONGS].bpm; }
unsigned br_swing(unsigned song) { return songs[song % BR_SONGS].swing; }
unsigned br_default_voice(unsigned song) { return songs[song % BR_SONGS].voice; }

unsigned br_tonic(const struct br_scene *s)
{
    int t = (int)songs[s->song % BR_SONGS].tonic + s->shift;
    return (unsigned)(t < 44 ? 44 : t > 74 ? 74 : t);
}

static unsigned scale_semi(unsigned song, unsigned deg)
{
    const uint8_t *sc = scales[songs[song % BR_SONGS].scale];
    return (deg / 7U) * 12U + sc[deg % 7U];
}

unsigned br_scale_note(const struct br_scene *s, unsigned index)
{
    unsigned note = br_tonic(s) + scale_semi(s->song, index);
    return note > 106U ? 106U : note;
}

static unsigned chord_root_at(const struct br_scene *s, unsigned bar)
{
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    unsigned deg = sg->chord_deg[s->part & 1U][bar % BR_BARS];
    unsigned pc = (br_tonic(s) + scale_semi(s->song, deg)) % 12U;
    return 45U + (pc + 3U) % 12U;
}

void br_strum_notes(const struct br_scene *s, unsigned index, uint8_t notes[4])
{
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    unsigned bar = index % BR_BARS;
    unsigned deg = index < 7U ? index : sg->chord_deg[s->part & 1U][bar];
    unsigned qual = index < 4U ? sg->chord_qual[s->part & 1U][index] : (index % 2U ? 2U : 0U);
    unsigned root = 48U + (br_tonic(s) + scale_semi(s->song, deg)) % 12U;
    const uint8_t *sh = chord_shapes[qual % 7U];
    notes[0] = (uint8_t)root;
    notes[1] = (uint8_t)(root + sh[1]);
    notes[2] = (uint8_t)(root + sh[2]);
    notes[3] = (uint8_t)(root + (sh[0] > 3 ? sh[3] : 12U));
}

void br_chord_name(const struct br_scene *s, unsigned bar, char out[10])
{
    static const char sharp[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char flat[12][3] = {"C", "D\x82", "D", "E\x82", "E", "F", "G\x82", "G", "A\x82", "A", "B\x82", "B"};
    static const char suffix[7][5] = {"7", "7M", "\2017", "9", "S4", "", "\201"};
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    unsigned root = chord_root_at(s, bar) % 12U;
    unsigned qual = sg->chord_qual[s->part & 1U][bar % BR_BARS] % 7U;
    unsigned use_flat = ((0x52aU >> (br_tonic(s) % 12U)) & 1U);
    strcpy(out, use_flat ? flat[root] : sharp[root]);
    strcat(out, suffix[qual]);
}

static void put_note(struct groove_step *cells, unsigned at, unsigned len, unsigned note,
                     unsigned vel, unsigned chord, unsigned gate, unsigned prob, unsigned tie_f)
{
    if (at >= GROOVE_STEPS) return;
    if (note > 112U) note = 112U;
    if (vel > 127U) vel = 127U;
    if (!len) len = 1;
    if (at + len > GROOVE_STEPS) len = GROOVE_STEPS - at;
    uint16_t bits = (uint16_t)((chord & 31U) | ((gate & 15U) << 5) | ((prob & 7U) << 9));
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

/* --- Camada 0: Sanfona / Rabeca / Pifano (melodia nordestina ou repente) --- */
static void sanfona_cells(const struct br_scene *s, struct groove_step *cells)
{
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    unsigned tonic = br_tonic(s) + 12U;
    uint32_t rng = (s->seed + 5U) * 2654435761U ^ ((unsigned)s->song * 887U + (unsigned)s->part * 40503U);
    for (unsigned bar = 0; bar < BR_BARS; ++bar) {
        unsigned base = bar * BR_BAR;
        unsigned cdeg = sg->chord_deg[s->part & 1U][bar];
        for (unsigned step = 0; step < BR_BAR; ++step) {
            int deg = -1;
            if (s->seed == 0) {
                int m = sg->melody[s->part & 1U][step];
                if (m >= 0) {
                    deg = m;
                    if (bar == 1 && (step & 3U) == 0) deg += 1;
                    else if (bar == 2) deg += (int)(cdeg % 3U);
                    else if (bar == 3 && step >= 12) deg = (int)cdeg; /* repouso na tonica */
                }
            } else {
                /* Repente generativo nordestino em colcheias e sincopes de baiao. */
                static const uint16_t baiao_rhy[4] = {0x5555, 0x4b4b, 0x2d69, 0x5295};
                if ((baiao_rhy[(bar + s->seed) % 4U] >> step) & 1U) {
                    static const uint8_t nord_tones[6] = {0, 2, 3, 4, 6, 7};
                    deg = (int)(cdeg % 4U) + (int)nord_tones[dice(&rng, 6)] + (s->part ? 2 : 0);
                }
            }
            if (deg >= 0) {
                unsigned note = tonic + scale_semi(s->song, (unsigned)deg);
                while (note > 92U) note -= 12U;
                unsigned vel = (step % 4U == 0 ? 114U : 96U) + ((base + step) * 3U % 9U);
                unsigned gate = (step % 2U == 0) ? 10U : 7U;
                put_note(cells, base + step, 1, note, vel, 0, gate, 0, 0);
            }
        }
    }
}

/* --- Camada 1: Viola Caipira Karplus-Strong (dedilhados e rasqueados) --- */
static void viola_cells(const struct br_scene *s, struct groove_step *cells)
{
    /* Padroes de dedilhado da viola (indice 0..5 nas cordas do acorde; 7 = pausa). */
    static const uint8_t picks[3][16] = {
        {0, 7, 2, 3, 4, 7, 3, 2, 0, 7, 4, 3, 5, 7, 3, 2}, /* 0: Baiao / Coco */
        {0, 7, 2, 7, 3, 4, 3, 7, 0, 7, 2, 7, 4, 3, 2, 7}, /* 1: Xote / Seresta / Toada */
        {0, 3, 7, 4, 2, 7, 5, 3, 0, 7, 4, 3, 2, 4, 7, 3}  /* 2: Dub / Maracatu */
    };
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    unsigned st = sg->viola_style % 3U;
    for (unsigned bar = 0; bar < BR_BARS; ++bar) {
        unsigned root = chord_root_at(s, bar);
        const uint8_t *sh = chord_shapes[sg->chord_qual[s->part & 1U][bar] % 7U];
        unsigned third = sh[1], fifth = sh[2], ext = sh[0] > 3 ? sh[3] : 12U;
        const uint8_t strings[6] = {0, (uint8_t)fifth, 12, (uint8_t)(12 + third), (uint8_t)(12 + fifth), (uint8_t)(12 + ext)};
        unsigned base = bar * BR_BAR;
        for (unsigned step = 0; step < BR_BAR; ++step) {
            unsigned p = picks[st][step];
            if (p >= 6U) continue;
            unsigned note = root + strings[p];
            if (note > 86U) note -= 12U;
            unsigned vel = (step % 4U == 0 ? 122U : 106U);
            unsigned prob = (step % 4U == 3U) ? 6U : 0U;
            put_note(cells, base + step, 1, note, vel, 0, 10, prob, 0);
        }
    }
}

/* --- Camada 2: Baixo da Sanfona / Sub Dub (TB-303 suave e profundo) --- */
static void baixo_cells(const struct br_scene *s, struct groove_step *cells)
{
    /* Baiao: 0, 6, 8, 14 | Xote: 0, 6, 8, 12 | Coco: 0, 3, 8, 10 | Maracatu: 0, 3, 6, 10, 14 */
    static const uint16_t masks[5] = {0x4141, 0x1141, 0x0509, 0x4449, 0x4101};
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    uint16_t mask = masks[sg->groove_id % 5U];
    for (unsigned bar = 0; bar < BR_BARS; ++bar) {
        unsigned root = chord_root_at(s, bar) - 12U;
        if (root < 33U) root += 12U;
        unsigned base = bar * BR_BAR;
        for (unsigned step = 0; step < BR_BAR; ++step) {
            if (!((mask >> step) & 1U)) continue;
            unsigned note = root;
            if (step == 6 || step == 8) note = root + 7U; /* baixo alternado tonica-quinta da sanfona! */
            else if (step == 14 && (bar & 1U)) note = root + 5U;
            unsigned slide = (step == 6 && sg->groove_id == 0);
            put_note(cells, base + step, 1, note, step == 0 ? 116U : 96U, 0, slide ? 15U : 11U, 0, slide);
        }
    }
    cells[GROOVE_STEPS - 1U].drums &= (uint16_t)~(1U << 12);
}

/* --- Camada 3: Fole / Cama Harmonica DX7 --- */
static void fole_cells(const struct br_scene *s, struct groove_step *cells)
{
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    for (unsigned bar = 0; bar < BR_BARS; ++bar) {
        unsigned root = chord_root_at(s, bar);
        unsigned cid = sg->chord_qual[s->part & 1U][bar] + 1U;
        unsigned base = bar * BR_BAR;
        if (sg->groove_id == 0 || sg->groove_id == 2) {
            /* Fole sincopado no 1 e contratempo */
            put_note(cells, base, 6, root, 94, cid, 12, 0, 0);
            put_note(cells, base + 8, 6, root, 84, cid, 12, 0, 0);
        } else {
            /* Cama longa respirando o compasso inteiro */
            put_note(cells, base, 14, root, 88, cid, 14, 0, 0);
        }
    }
}

/* --- Camada 4: Triangulo de Ferro Nordestino (YM2149 PSG agudo com acento aberto/fechado!) --- */
static void triangulo_cells(const struct br_scene *s, struct groove_step *cells)
{
    /* Passo 2, 6, 10, 14 = toque ABERTO (TING brilhante!), demais = fechado (tchi). */
    const struct br_song *sg = &songs[s->song % BR_SONGS];
    unsigned base_note = 88U + (br_tonic(s) % 7U); /* registro agudo metalico */
    for (unsigned at = 0; at < GROOVE_STEPS; ++at) {
        unsigned step = at % BR_BAR;
        unsigned hit = 0, open = 0;
        if (sg->groove_id == 0 || sg->groove_id == 2) { /* Baiao / Coco: tchi - TING tchi */
            hit = (step % 4U != 1U);
            open = (step % 4U == 2U);
        } else if (sg->groove_id == 1 || sg->groove_id == 3) { /* Xote / Maracatu */
            hit = (step % 2U == 0);
            open = (step % 4U == 2U);
        } else { /* Seresta / Toada suave */
            hit = (step % 4U == 2U) || (s->part && step % 4U == 0);
            open = (step % 4U == 2U);
        }
        if (!hit) continue;
        unsigned note = open ? base_note + 7U : base_note;
        unsigned vel = open ? 126U : 112U;
        put_note(cells, at, 1, note, vel, 0, open ? 7U : 2U, 0, 0);
    }
}

/* --- Camada 5: Zabumba, Bacalhau, Pandeiro e Alfaia (TR-808 moldada pro Sertao!) --- */
static void zabumba_cells(const struct br_scene *s, struct groove_step *cells)
{
    static const struct {
        uint16_t zab, bac, pan, oh, tom, agogo;
    } ritmos[5] = {
        /* 0: Baiao autentico (zabumba 0,3,6,8,11,14 + bacalhau 4,12) */
        {0x4949, 0x1010, 0xeeee, 0x0404, 0x0000, 0x0080},
        /* 1: Xote balancado (zabumba 0,6,8,14 + bacalhau 4,12) */
        {0x4141, 0x1010, 0x5555, 0x0400, 0x0000, 0x0000},
        /* 2: Coco / Banda de Pifanos (palma/bacalhau vivo + zabumba) */
        {0x4509, 0x9010, 0xffff, 0x4040, 0x0080, 0x2080},
        /* 3: Maracatu Dub (alfaias nos tons + zabumba + agogo) */
        {0x5449, 0x1010, 0x5555, 0x0400, 0x8424, 0x4924},
        /* 4: Seresta / Toada Lo-Fi (zabumba suave de fogueira) */
        {0x4101, 0x1010, 0x5555, 0x0000, 0x0000, 0x0000}
    };
    unsigned g = songs[s->song % BR_SONGS].groove_id % 5U;
    for (unsigned at = 0; at < GROOVE_STEPS; ++at) {
        unsigned bar = at / BR_BAR;
        unsigned step = at % BR_BAR;
        unsigned bit = 1U << step;
        struct groove_step *c = &cells[at];
        uint16_t mask = 0;
        if (ritmos[g].zab & bit) mask |= 1U << D8_BD;
        if (ritmos[g].bac & bit) mask |= (g == 4) ? (1U << D8_SD) : (1U << D8_RS);
        if (g == 2 && (bit & 0x1010U)) mask |= 1U << D8_CP; /* palma do coco */
        if (ritmos[g].pan & bit) mask |= 1U << D8_CH;
        if ((ritmos[g].oh & bit) && (s->part || g <= 2)) mask |= 1U << D8_OH;
        if (ritmos[g].tom & bit) mask |= (bar & 1U) ? (1U << D8_LT) : (1U << D8_MT);
        if (ritmos[g].agogo & bit) mask |= 1U << D8_CB;

        /* Virada de Zabumba e Bacalhau ao segurar ARP! */
        if (s->fill && step >= 8U) {
            mask = 0;
            if (step == 8 || step == 10) mask = (1U << D8_BD) | (1U << D8_RS);
            else if (step == 11) mask = (1U << D8_HT) | (1U << D8_RS);
            else if (step == 12) mask = (1U << D8_BD) | (1U << D8_MT);
            else if (step == 13) mask = (1U << D8_RS);
            else if (step == 14) mask = (1U << D8_BD) | (1U << D8_LT) | (1U << D8_RS);
            else if (step == 15) mask = (1U << D8_BD) | (1U << D8_OH);
        }
        if (mask) {
            c->drums = mask;
            c->note = 0;
            c->velocity = (mask & ((1U << D8_BD) | (1U << D8_RS) | (1U << D8_SD))) ? 110U : 72U;
        }
    }
}

void br_cells(const struct br_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS])
{
    memset(cells, 0, GROOVE_STEPS * sizeof *cells);
    if (layer >= BR_LAYERS) return;
    switch (layer) {
    case BR_SANFONA:   sanfona_cells(s, cells);   break;
    case BR_VIOLA:     viola_cells(s, cells);     break;
    case BR_BAIXO:     baixo_cells(s, cells);     break;
    case BR_FOLE:      fole_cells(s, cells);      break;
    case BR_TRIANGULO: triangulo_cells(s, cells); break;
    case BR_ZABUMBA:   zabumba_cells(s, cells);   break;
    default: break;
    }
}

/* --- Timbres FM do Sertao: Sanfona, Rabeca, Pifano, Viola FM e Fole --- */
struct br_fm_pair { uint8_t c_lvl, c_rat, c_det, m_lvl, m_rat, m_dec, m_sus; };
struct br_fm_recipe {
    char name[11];
    uint8_t alg, fb, r[4], l2, l3, m_atk;
    struct br_fm_pair pair[3];
    uint8_t lfo_rate, lfo_delay, pmd, amd, ams, pms;
};

static const struct br_fm_recipe fm_voices[5] = {
    /* 0: SANFONA - palhetas duplas com leve musette (detune 4 / 10) e calor de fole */
    {"SANFONA   ", 4, 4, {84, 52, 34, 54}, 94, 88, 86,
     {{96, 1, 4, 84, 1, 48, 82}, {94, 1, 10, 82, 2, 50, 78}, {76, 2, 7, 74, 3, 56, 66}},
     30, 14, 7, 10, 1, 2},
    /* 1: RABECA - arco expressivo, ataque macio e harmonicos rusticos */
    {"RABECA    ", 6, 5, {64, 46, 30, 48}, 95, 90, 62,
     {{96, 1, 6, 86, 1, 44, 86}, {90, 1, 8, 78, 3, 48, 76}, {72, 2, 7, 72, 2, 52, 70}},
     38, 22, 14, 8, 1, 3},
    /* 2: PIFANO - flauta de taboca de Caruaru, pura e arejada */
    {"PIFANO    ", 4, 1, {76, 54, 36, 56}, 92, 86, 82,
     {{98, 1, 7, 68, 1, 46, 64}, {82, 1, 8, 62, 3, 60, 40}, {56, 2, 6, 54, 2, 66, 28}},
     36, 18, 10, 6, 1, 2},
    /* 3: VIOLA FM - 10 cordas de aco brilhantes do sertao */
    {"VIOLA FM  ", 4, 2, {98, 44, 26, 46}, 76, 8, 99,
     {{96, 1, 5, 82, 1, 44, 68}, {92, 1, 9, 78, 2, 50, 56}, {80, 2, 7, 76, 4, 62, 24}},
     24, 0, 3, 12, 1, 1},
    /* 4: FOLE - cama harmonica quente de acordeon / harmonio */
    {"FOLE      ", 4, 2, {52, 40, 28, 40}, 92, 86, 54,
     {{92, 1, 5, 76, 1, 42, 80}, {90, 1, 9, 70, 2, 44, 74}, {72, 2, 7, 64, 1, 46, 70}},
     22, 10, 5, 14, 1, 2}
};

static void build_fm(unsigned idx, uint8_t p[156])
{
    const struct br_fm_recipe *q = &fm_voices[idx % 5U];
    memset(p, 0, 156);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *v = p + 21U * op;
        const struct br_fm_pair *pr = &q->pair[2U - op / 2U];
        unsigned car = op & 1U;
        v[0] = car ? q->r[0] : q->m_atk;
        v[1] = car ? q->r[1] : pr->m_dec;
        v[2] = q->r[2];
        v[3] = q->r[3];
        v[4] = 99;
        v[5] = car ? q->l2 : pr->m_sus;
        v[6] = car ? q->l3 : (q->l3 ? pr->m_sus : 0);
        v[8] = 39;
        v[10] = car ? 0 : 12;
        v[13] = 1;
        v[14] = car ? q->ams : 0;
        v[15] = car ? 2 : 3;
        v[16] = car ? pr->c_lvl : pr->m_lvl;
        v[18] = car ? pr->c_rat : pr->m_rat;
        v[20] = car ? pr->c_det : 7;
    }
    for (unsigned i = 126; i < 130; ++i) p[i] = 99;
    for (unsigned i = 130; i < 134; ++i) p[i] = 50;
    p[134] = q->alg; p[135] = q->fb; p[136] = 1;
    p[137] = q->lfo_rate; p[138] = q->lfo_delay;
    p[139] = q->pmd; p[140] = q->amd;
    p[142] = 4; p[143] = q->pms; p[144] = 24;
    memcpy(p + 145, q->name, 10);
    p[155] = 63;
}

void br_lead_voice(unsigned voice, uint8_t patch[156]) { build_fm(voice % BR_VOICES, patch); }

void br_defaults(unsigned song, uint8_t *bass_cut, uint8_t *viola_bright, uint8_t fx[4])
{
    const struct br_song *sg = &songs[song % BR_SONGS];
    if (bass_cut) *bass_cut = sg->bass_cut;
    if (viola_bright) *viola_bright = sg->viola_bright;
    if (fx) { fx[0] = sg->rev_decay; fx[1] = sg->dly_time; fx[2] = sg->dly_fb; fx[3] = sg->fx_ret; }
}

/* --- Afinacao do Sertao (12-TET, FITA quente, VIOLA justa, RABECA nordestina!) --- */
void br_build_tuning(const struct br_scene *s, struct groove_tuning out[GROOVE_TRACKS])
{
    static const int8_t fita[12]   = {4, -5, 3, -4, 5, -3, 2, -6, 4, -2, 6, -4};
    static const int8_t viola[12]  = {0, 12, 4, 16, -14, -2, -10, 2, 14, -16, 18, -12};
    /* Rabeca nordestina: #4 ligeiramente alta (+18c) e b7 azulada (-28c)! */
    static const int8_t rabeca[12] = {0, -12, 4, -18, -10, 0, 18, 2, -14, -8, -28, -14};
    memset(out, 0, GROOVE_TRACKS * sizeof *out);
    if (s->tuning == BR_TUNE_12TET) return;
    unsigned tonic_pc = br_tonic(s) % 12U;
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        for (unsigned pc = 0; pc < 12U; ++pc) {
            unsigned rel = (pc + 12U - tonic_pc) % 12U;
            int off = s->tuning == BR_TUNE_FITA   ? fita[(pc + t * 3U) % 12U]
                    : s->tuning == BR_TUNE_VIOLA  ? viola[rel]
                                                  : rabeca[rel];
            if (t == BR_BAIXO && (rel == 0 || rel == 7)) off = 0;
            out[t].main[pc] = (int8_t)off;
            out[t].alt[pc] = (int8_t)(off / 2);
        }
    }
}

static void build_zabumba_kit(uint8_t *data)
{
    /* Pele grave gorda (BD), bacalhau estalado (RS), pandeiro leve (CH/OH), alfaia (LT/MT), agogo (CB). */
    static const uint8_t lvls[D8_NUM] = {112, 76, 86, 82, 78, 96, 82, 66, 52, 58, 54};
    static const uint8_t pans[D8_NUM] = {64, 58, 44, 68, 84, 50, 74, 82, 40, 76, 52};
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
                    else if (!strcmp(d->name, "Rev"))
                        val = (part == D8_RS || part == D8_SD || part == D8_CP) ? 56U : (part == D8_BD ? 14U : 28U);
                    else if (!strcmp(d->name, "Dly"))
                        val = (part == D8_RS || part == D8_CB) ? 46U : 0U;
                    else if (!strcmp(d->name, "Tune") && part == D8_BD) val = 48U; /* zabumba cheia e quente */
                    else if (!strcmp(d->name, "Decay") && part == D8_BD) val = 78U;
                }
                if (val > d->max) val = d->max;
                data[at++] = (uint8_t)val;
            }
}

const char *groove_factory_name(unsigned index)
{
    return index < BR_SONGS ? songs[index].name : NULL;
}

int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= BR_SONGS) return GROOVE_PROJECT_INVALID;
    const struct br_song *sg = &songs[index];
    memset(p, 0, sizeof *p);
    memset(p->name, ' ', sizeof p->name);
    memcpy(p->name, sg->name, strlen(sg->name));
    p->tempo = sg->bpm;
    p->mute = (uint8_t)(255U << BR_LAYERS);
    p->effects[0] = sg->rev_decay;
    p->effects[1] = sg->dly_time;
    p->effects[2] = sg->dly_fb;
    p->effects[3] = sg->fx_ret;
    groove_sequence_defaults(&p->sequence);
    p->sequence.swing = sg->swing;
    memcpy(p->sequence.chord, chord_shapes, sizeof chord_shapes);
    groove_project_arp_defaults(p);
    p->arp[BR_SANFONA][0] = (uint8_t)(1U | (2U << 2) | (1U << 4) | (2U << 6));

    const struct br_scene scene = {
        (uint8_t)index, 0, (uint8_t)((1U << BR_LAYERS) - 1U), BR_TUNE_FITA, 0, 0, 0
    };

    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_preset *v = &p->preset[t];
        v->modified = 1;
        if (t == BR_SANFONA) {
            v->type = GROOVE_DX7;
            v->volume = 124;
            v->controls.envelope[2] = 100;
            build_fm(sg->voice, v->data);
            v->data[209] = (uint8_t)(9U + 16U * 6U);
        } else if (t == BR_VIOLA) {
            v->type = GROOVE_PLUCK;
            v->volume = 124;
            v->data[0] = 94;               /* DECAY */
            v->data[1] = sg->viola_bright; /* BRIGHT */
            v->data[2] = 24;               /* TUNE */
            v->data[3] = 44;               /* RELEASE */
            v->data[209] = (uint8_t)(8U + 16U * 5U);
        } else if (t == BR_BAIXO) {
            v->type = GROOVE_303;
            v->volume = 84;
            v->program = 1; /* onda quadrada quente filtrada = sub da sanfona / dub */
            v->controls.mono = 1;
            v->data[BASS303_CUTOFF] = sg->bass_cut;
            v->data[BASS303_RESO] = 32;
            v->data[BASS303_ENVMOD] = 36;
            v->data[BASS303_DECAY] = 68;
            v->data[BASS303_ACCENT] = 66;
            v->data[BASS303_WAVE] = 1;
            v->data[BASS303_TUNE] = 64;
            v->data[BASS303_VOLUME] = 72;
            v->data[BASS303_DRIVE] = 26;
            v->data[BASS303_DRVTYPE] = BASS303_DRV_SOFT;
            v->data[BASS303_SLIDE] = 48;
            v->data[BASS303_ACCDEC] = 24;
            v->data[209] = (uint8_t)(2U + 16U * 2U);
        } else if (t == BR_FOLE) {
            v->type = GROOVE_DX7;
            v->volume = 112;
            v->controls.envelope[2] = 100;
            build_fm(4, v->data);
            v->data[209] = (uint8_t)(11U + 16U * 5U);
        } else if (t == BR_TRIANGULO) {
            /* Triangulo de ferro metalico via YM2149 em modo MIX (tom agudo + brilho de ruido)! */
            v->type = GROOVE_PSG;
            v->volume = 112;
            v->program = 3; /* MIX = tom + ruido metalico */
            v->controls.enabled = 1;
            v->controls.envelope[0] = 24;
            v->controls.envelope[1] = 48;
            v->controls.envelope[2] = 1; /* auto-pan */
            v->controls.envelope[3] = 0;
            v->data[0] = 3; v->data[1] = 2; v->data[2] = 24; v->data[3] = 34;
            v->data[209] = (uint8_t)(7U + 16U * 4U);
        } else if (t == BR_ZABUMBA) {
            v->type = GROOVE_808;
            v->volume = 106;
            build_zabumba_kit(v->data);
        } else {
            v->type = GROOVE_PSG;
            v->volume = 0;
            v->program = 0;
            v->data[0] = 0; v->data[1] = 16; v->data[2] = 24; v->data[3] = 32;
        }
        if (t < BR_LAYERS) br_cells(&scene, t, p->step[t]);
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
