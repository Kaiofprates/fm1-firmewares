/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* ORBITA, dezembro de 2026: motor musical polirritmico com os 5 sintetizadores
 * reais do FM-1 (DX7, TB-303, Karplus-Strong Pluck, YM2149 PSG e TR-808). */
#include "orbita.h"
#include "fm_patch.h"
#include "bass303.h"
#include "drum808.h"
#include "pluck.h"
#include "psg.h"
#include <string.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xf8U) << 8) | (((g) & 0xfcU) << 3) | ((b) >> 3)))

/* Oito escalas de 7 graus (0..11 semitons). */
static const uint8_t scales[8][7] = {
    {0, 2, 3, 5, 7, 9, 10},  /* 0: Dorico (SOLAR) */
    {0, 1, 3, 5, 7, 8, 10},  /* 1: Frigio (ACIDO) */
    {0, 2, 3, 5, 7, 8, 10},  /* 2: Menor natural (CALOR, LUNA, ECLIPSE) */
    {0, 2, 4, 6, 7, 9, 11},  /* 3: Lidio (VORTICE) */
    {0, 2, 4, 5, 7, 9, 11},  /* 4: Maior (TOQUIO) */
    {0, 2, 3, 7, 8, 10, 12}, /* 5: Hirajoshi estendida (PIXEL / mistico) */
    {0, 2, 4, 5, 7, 9, 10},  /* 6: Mixolidio */
    {0, 3, 5, 6, 7, 10, 12}  /* 7: Blues / groove */
};

/* Oito tipos de acorde na tabela do sequenciador (count, offsets crescentes):
 * 1: m7, 2: 7M, 3: add9, 4: m9, 5: sus4(7), 6: 7, 7: min, 8: maj */
static const uint8_t chord_shapes[8][8] = {
    {4, 3, 7, 10},      /* 0 -> id 1: m7 */
    {4, 4, 7, 11},      /* 1 -> id 2: 7M */
    {4, 4, 7, 14},      /* 2 -> id 3: add9 */
    {4, 3, 7, 14},      /* 3 -> id 4: m9 */
    {4, 5, 7, 10},      /* 4 -> id 5: 7sus4 */
    {4, 4, 7, 10},      /* 5 -> id 6: 7 */
    {3, 3, 7},          /* 6 -> id 7: m */
    {3, 4, 7},          /* 7 -> id 8: M */
};

struct ob_acid_cfg {
    uint8_t wave, cutoff, reso, envmod, decay, accent, drive, drvtype, slide;
};

struct ob_system {
    char name[12];
    char genre[13];
    uint8_t bpm, tonic, scale, swing;
    uint8_t lead_voice, chord_voice;
    uint8_t pluck_len, psg_len;      /* paginas: 1=16, 2=32, 3=48, 0=64 */
    uint8_t pluck_pulses, psg_pulses;
    uint8_t drum_kit, drum_pattern;
    uint8_t acid_pattern, lead_pattern;
    uint8_t rev_decay, dly_time, dly_fb, fx_ret;
    uint8_t chord_deg[2][OB_BARS];   /* grau da escala 0..6 */
    uint8_t chord_qual[2][OB_BARS];  /* indice em chord_shapes 0..7 */
    struct ob_acid_cfg acid;
    uint8_t pluck_cfg[4];            /* decay, bright, tune(24), release */
    uint8_t psg_cfg[4];              /* mode, noise, tune(24), release */
    struct ob_palette colors;
};

static const struct ob_system systems[OB_SYSTEMS] = {
    /* 0: SOLAR - House polirritmico luminoso em Re Dorico */
    {"SOLAR", "HOUSE POLI", 116, 62, 0, 18, 0, 0, 3, 2, 11, 7, 0, 0, 0, 0,
     78, 133, 52, 74,
     {{0, 3, 5, 4}, {3, 4, 0, 6}},
     {{3, 1, 0, 4}, {1, 5, 3, 2}},
     {0, 56, 78, 72, 54, 88, 28, 1, 46},
     {96, 92, 24, 48}, {0, 12, 24, 24},
     {RGB565(255, 196, 48), RGB565(56, 232, 255), RGB565(56, 36, 12)}},

    /* 1: ACIDO - Acido hipnotico 303 + 808 em Fa Frigio */
    {"ACIDO", "ACID 303", 128, 53, 1, 8, 3, 2, 2, 3, 9, 11, 1, 1, 1, 1,
     66, 131, 60, 66,
     {{0, 0, 1, 6}, {0, 3, 1, 4}},
     {{6, 0, 2, 4}, {0, 6, 1, 5}},
     {0, 44, 112, 108, 62, 114, 78, 2, 64},
     {76, 108, 24, 28}, {1, 18, 24, 16},
     {RGB565(168, 255, 42), RGB565(255, 56, 184), RGB565(24, 52, 10)}},

    /* 2: CALOR - Groove brasileiro & dub em La Menor */
    {"CALOR", "GROOVE DUB", 104, 57, 2, 34, 2, 0, 3, 2, 13, 6, 2, 2, 2, 2,
     86, 133, 68, 86,
     {{0, 3, 5, 4}, {3, 2, 5, 4}},
     {{3, 0, 1, 5}, {0, 1, 1, 4}},
     {1, 48, 62, 56, 68, 82, 20, 1, 52},
     {106, 86, 24, 56}, {0, 10, 24, 34},
     {RGB565(255, 110, 64), RGB565(48, 226, 198), RGB565(60, 22, 16)}},

    /* 3: VORTICE - IDM polimetrico sonhador em Do Lidio */
    {"VORTICE", "IDM POLI", 118, 60, 3, 14, 0, 1, 3, 2, 17, 13, 3, 3, 3, 3,
     94, 135, 66, 88,
     {{0, 1, 4, 2}, {3, 4, 5, 0}},
     {{1, 2, 2, 0}, {4, 1, 3, 1}},
     {0, 60, 84, 66, 72, 74, 18, 1, 58},
     {114, 102, 24, 66}, {0, 16, 24, 40},
     {RGB565(184, 104, 255), RGB565(72, 255, 192), RGB565(36, 18, 64)}},

    /* 4: TOQUIO - City-Pop / Jazz FM em Mib Maior */
    {"TOQUIO", "CITY POP FM", 112, 63, 4, 24, 1, 0, 2, 3, 9, 11, 0, 4, 4, 4,
     74, 134, 46, 68,
     {{3, 4, 2, 5}, {1, 4, 0, 5}},
     {{1, 5, 0, 3}, {0, 4, 1, 3}},
     {1, 64, 54, 62, 50, 96, 26, 1, 32},
     {92, 98, 24, 42}, {0, 8, 24, 20},
     {RGB565(255, 92, 172), RGB565(82, 206, 255), RGB565(58, 18, 42)}},

    /* 5: LUNA - Dub Techno noturno em Sol Menor */
    {"LUNA", "DUB TECHNO", 122, 55, 2, 12, 0, 2, 3, 1, 11, 5, 2, 5, 5, 5,
     104, 133, 80, 96,
     {{0, 0, 5, 3}, {0, 6, 5, 4}},
     {{3, 0, 1, 0}, {3, 2, 1, 4}},
     {1, 38, 90, 74, 58, 84, 42, 1, 56},
     {84, 72, 24, 52}, {1, 20, 24, 30},
     {RGB565(90, 168, 255), RGB565(170, 242, 255), RGB565(16, 32, 62)}},

    /* 6: PIXEL - Arcade Chiptune x FM em Do Hirajoshi */
    {"PIXEL", "CHIPTUNE FM", 132, 60, 5, 4, 2, 3, 2, 1, 11, 7, 1, 6, 6, 6,
     54, 131, 42, 54,
     {{0, 3, 4, 2}, {0, 4, 3, 1}},
     {{6, 7, 6, 4}, {0, 5, 7, 6}},
     {1, 78, 82, 86, 44, 104, 52, 2, 28},
     {72, 116, 24, 22}, {0, 14, 24, 18},
     {RGB565(64, 244, 255), RGB565(255, 224, 64), RGB565(14, 48, 56)}},

    /* 7: ECLIPSE - Synthwave cinematografico em Si Menor */
    {"ECLIPSE", "SYNTHWAVE", 108, 59, 2, 6, 3, 3, 3, 2, 13, 9, 3, 7, 7, 7,
     92, 134, 56, 82,
     {{0, 5, 2, 6}, {3, 5, 0, 4}},
     {{6, 1, 2, 7}, {0, 1, 3, 5}},
     {0, 66, 96, 88, 56, 102, 64, 2, 40},
     {98, 94, 24, 44}, {1, 16, 24, 26},
     {RGB565(255, 76, 68), RGB565(255, 198, 72), RGB565(58, 16, 16)}}
};

static const char *const voice_names[OB_LEAD_VOICES] = {"CRISTAL", "SOLAR", "MARIMBA", "PULSAR"};
static const char *const tuning_names[OB_TUNINGS] = {"12-TET", "JUSTA", "FITA", "MICRO"};

/* Gerador Euclidiano exato E(pulses, len) com rotacao em O(1). */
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

const char *ob_name(unsigned system) { return systems[system % OB_SYSTEMS].name; }
const char *ob_genre(unsigned system) { return systems[system % OB_SYSTEMS].genre; }
const char *ob_voice_name(unsigned voice) { return voice_names[voice % OB_LEAD_VOICES]; }
const char *ob_tuning_name(unsigned tuning) { return tuning_names[tuning % OB_TUNINGS]; }
unsigned ob_bpm(unsigned system) { return systems[system % OB_SYSTEMS].bpm; }
unsigned ob_swing(unsigned system) { return systems[system % OB_SYSTEMS].swing; }
unsigned ob_tonic(const struct ob_scene *s)
{
    int t = (int)systems[s->system % OB_SYSTEMS].tonic + s->shift;
    return (unsigned)(t < 42 ? 42 : t > 74 ? 74 : t);
}
struct ob_palette ob_colors(unsigned system) { return systems[system % OB_SYSTEMS].colors; }

static unsigned pages_to_steps(unsigned pages)
{
    return pages == 1 ? 16U : pages == 2 ? 32U : pages == 3 ? 48U : 64U;
}

unsigned ob_track_length(const struct ob_scene *s, unsigned layer)
{
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    if (layer == OB_PLUCK) {
        if (s->poly_mode == 0) return 64U;
        if (s->poly_mode == 2) return 48U;
        return pages_to_steps(sys->pluck_len);
    }
    if (layer == OB_PSG) {
        if (s->poly_mode == 0) return 64U;
        if (s->poly_mode == 2) return 16U;
        return pages_to_steps(sys->psg_len);
    }
    return 64U;
}

static unsigned scale_semi(unsigned system, unsigned degree)
{
    const uint8_t *sc = scales[systems[system % OB_SYSTEMS].scale];
    return (degree / 7U) * 12U + sc[degree % 7U];
}

unsigned ob_scale_note(const struct ob_scene *s, unsigned index)
{
    unsigned note = ob_tonic(s) + scale_semi(s->system, index);
    return note > 108 ? 108 : note;
}

static unsigned chord_root_at(const struct ob_scene *s, unsigned bar)
{
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    unsigned deg = sys->chord_deg[s->part & 1U][bar % OB_BARS];
    unsigned pc = (ob_tonic(s) + scale_semi(s->system, deg)) % 12U;
    /* Raiz harmonica confortavel entre A2 (45) e G#3 (56). */
    return 45U + (pc + 3U) % 12U;
}

void ob_chord_notes(const struct ob_scene *s, unsigned index, uint8_t notes[4])
{
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    unsigned bar = index % OB_BARS;
    unsigned extra_oct = (index >= OB_BARS && index < 8U) ? 12U : 0U;
    unsigned deg = index < 7U ? index : sys->chord_deg[s->part & 1U][bar];
    unsigned qual = index < 4U ? sys->chord_qual[s->part & 1U][index]
                  : index < 7U ? (index % 2U ? 0U : 1U)
                               : sys->chord_qual[s->part & 1U][bar];
    unsigned root = 48U + (ob_tonic(s) + scale_semi(s->system, deg)) % 12U + extra_oct;
    if (root > 72U) root -= 12U;
    const uint8_t *sh = chord_shapes[qual % 8U];
    notes[0] = (uint8_t)root;
    notes[1] = (uint8_t)(root + sh[1]);
    notes[2] = (uint8_t)(root + sh[2]);
    notes[3] = (uint8_t)(root + (sh[0] > 3 ? sh[3] : 12U));
}

void ob_chord_name(const struct ob_scene *s, unsigned bar, char out[10])
{
    static const char sharp[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char flat[12][3] = {"C", "D\x82", "D", "E\x82", "E", "F", "G\x82", "G", "A\x82", "A", "B\x82", "B"};
    static const char suffix[8][5] = {"\x81""7", "7M", "9", "\x81""9", "S4", "7", "\x81", ""};
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    unsigned root = chord_root_at(s, bar) % 12U;
    unsigned qual = sys->chord_qual[s->part & 1U][bar % OB_BARS] % 8U;
    unsigned use_flat = ((0x52aU >> (ob_tonic(s) % 12U)) & 1U) || sys->scale == 1 || sys->scale == 2;
    strcpy(out, use_flat ? flat[root] : sharp[root]);
    strcat(out, suffix[qual]);
}

static void put_note(struct groove_step *cells, unsigned at, unsigned len, unsigned note,
                     unsigned vel, unsigned chord, unsigned gate, unsigned prob, unsigned tie_flag)
{
    if (at >= GROOVE_STEPS) return;
    if (note > 115U) note = 115U;
    if (vel > 127U) vel = 127U;
    if (len == 0) len = 1;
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
        cells[at].drums = (uint16_t)(bits | (tie_flag ? (1U << 12) : 0U));
    }
}

/* --- Camada 0: Melodia DX7 (composta ou mutada por seed + densidade) --- */
static void lead_cells(const struct ob_scene *s, struct groove_step *cells)
{
    static const int8_t motifs[8][16] = {
        { 4,-1, 6,-1, 7,-1, 4,-1, -1, 5, 4,-1, 2,-1,-1,-1}, /* SOLAR */
        { 0,-1,-1, 1, 0,-1, 4,-1,  3,-1, 1,-1, 0,-1, 6,-1}, /* ACIDO */
        {-1, 4, 5,-1, 7,-1,-1, 5,  4,-1, 2,-1, 0,-1,-1,-1}, /* CALOR */
        { 0,-1, 4,-1, 6, 7,-1, 4, -1, 2,-1, 6, 4,-1,-1,-1}, /* VORTICE */
        { 6,-1, 4, 2, 4,-1, 7,-1, -1, 6, 4,-1, 2,-1, 1,-1}, /* TOQUIO */
        { 4,-1,-1,-1, 2,-1,-1,-1,  0,-1,-1, 2, 4,-1,-1,-1}, /* LUNA */
        { 0, 2, 4, 6, 7,-1, 4, 2,  0, 4, 6, 7, 9,-1, 7, 4}, /* PIXEL */
        { 4,-1,-1, 4, 5,-1, 4,-1,  2,-1,-1, 0, 2,-1,-1,-1}  /* ECLIPSE */
    };
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    unsigned tonic = ob_tonic(s) + 12U;
    uint32_t rng = (s->seed + 1U) * 2654435761U ^ ((unsigned)s->system * 977U + (unsigned)s->part * 40503U);
    if (!rng) rng = 1;
    unsigned pulses = 3U + s->density; /* 3..11 notas por compasso */
    for (unsigned bar = 0; bar < OB_BARS; ++bar) {
        unsigned base = bar * OB_BAR;
        unsigned cdeg = sys->chord_deg[s->part & 1U][bar];
        for (unsigned step = 0; step < OB_BAR; ++step) {
            unsigned at = base + step;
            int deg = -1;
            if (s->seed == 0) {
                int m = motifs[sys->lead_pattern][step];
                if (m >= 0) {
                    /* Variacao natural entre compassos e Cena B. */
                    if (bar == 3 && step >= 12) m += (s->part ? 2 : -1);
                    else if (bar == 1 && (step & 3U) == 0) m += 1;
                    if (s->part) m += 2;
                    if (m < 0) m = 0;
                    /* Densidade filtra ou enriquece passos fora do pulso forte. */
                    if (s->density >= 4 || (step % 4U == 0) || euclid_hit(step, 16, pulses, bar))
                        deg = m + (int)(cdeg % 3U);
                } else if (s->density >= 6 && euclid_hit(step, 16, pulses - 2U, bar * 3U)) {
                    deg = (int)cdeg + (int)((step + bar) % 5U) + (s->part ? 2 : 0);
                }
            } else {
                /* Modo mutacao/improviso com arco melodico guiado pela harmonia. */
                if (euclid_hit(step, 16, pulses, (bar + s->seed) % 16U)) {
                    unsigned choice = dice(&rng, 5);
                    static const uint8_t chord_tones[5] = {0, 2, 4, 6, 7};
                    deg = (int)cdeg + (int)chord_tones[choice] + (s->part ? 2 : 0);
                    if (step % 4U != 0 && dice(&rng, 2)) deg += (int)dice(&rng, 3) - 1;
                    if (deg < 0) deg = 0;
                }
            }
            if (deg >= 0) {
                unsigned note = tonic + scale_semi(s->system, (unsigned)deg);
                while (note > 92U) note -= 12U;
                unsigned vel = (step % 4U == 0 ? 100U : 82U) + (at * 7U % 13U);
                unsigned gate = (step % 4U == 0) ? 11U : 7U;
                unsigned prob = (step % 4U == 0 || s->density <= 3) ? 0U : (step % 2U ? 6U : 0U);
                put_note(cells, at, 1, note, vel, 0, gate, prob, 0);
            }
        }
    }
}

/* --- Camada 1: Acordes FM (DX7 multi-algoritmo) --- */
static void chord_cells(const struct ob_scene *s, struct groove_step *cells)
{
    /* Padroes ritmicos de acordes por compasso (16 bits). */
    static const uint16_t stab_masks[8] = {
        0x0410, /* SOLAR: stabs syncopados de house */
        0x0101, /* ACIDO: stabs no 1 e 3 */
        0x1241, /* CALOR: balanco brasileiro / dub */
        0x0001, /* VORTICE: pad longo por compasso */
        0x4449, /* TOQUIO: comping city-pop */
        0x0804, /* LUNA: stabs dub deslocados (alimentam o eco!) */
        0x1111, /* PIXEL: pulso chiptune */
        0x0101  /* ECLIPSE: acordes amplos synthwave */
    };
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    uint16_t mask = stab_masks[s->system % OB_SYSTEMS];
    if (s->part) mask |= 0x0001U; /* Cena B reforca o tempo 1 */
    unsigned long_pad = (sys->chord_voice == 1);
    for (unsigned bar = 0; bar < OB_BARS; ++bar) {
        unsigned root = chord_root_at(s, bar);
        unsigned cid = sys->chord_qual[s->part & 1U][bar] + 1U;
        unsigned base = bar * OB_BAR;
        if (long_pad) {
            put_note(cells, base, 14, root, 78, cid, 14, 0, 0);
        } else {
            for (unsigned step = 0; step < OB_BAR; ++step) {
                if (!((mask >> step) & 1U)) continue;
                unsigned len = (sys->chord_voice == 2) ? 2U : (sys->chord_voice == 3 ? 6U : 3U);
                if (step + len > OB_BAR) len = OB_BAR - step;
                unsigned vel = (step == 0 ? 92U : 76U) + (bar * 3U);
                put_note(cells, base + step, len, root, vel, cid, 10, 0, 0);
            }
        }
    }
}

/* --- Camada 2: Baixo Acido TB-303 (com slide real em bit 12 e acentos!) --- */
static void acid_cells(const struct ob_scene *s, struct groove_step *cells)
{
    /* Mascara de notas (bit 0..15), mascara de acento e mascara de slide por estilo. */
    static const struct {
        uint16_t hits, accent, slide, oct_up;
    } lines[8] = {
        {0x5995, 0x0811, 0x0804, 0x4080}, /* SOLAR: rolling house bass */
        {0xfbdf, 0x4451, 0x2242, 0x1490}, /* ACIDO: 16th-note squelch total */
        {0x4249, 0x0201, 0x0040, 0x4000}, /* CALOR: sub dub sincopado */
        {0x94a5, 0x1021, 0x0480, 0x8020}, /* VORTICE: pulso IDM */
        {0x5a59, 0x0811, 0x0208, 0x4840}, /* TOQUIO: slap synth bass */
        {0x2491, 0x0401, 0x0080, 0x2000}, /* LUNA: dub techno hipnotico */
        {0xaaaa, 0x2222, 0x0000, 0x8888}, /* PIXEL: oitavado arcade */
        {0xffff, 0x1111, 0x0000, 0x0404}  /* ECLIPSE: baixo 16th driving */
    };
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    unsigned pat = sys->acid_pattern % 8U;
    uint32_t rng = (s->seed + 7U) * 1103515245U ^ ((unsigned)s->system * 313U);
    for (unsigned bar = 0; bar < OB_BARS; ++bar) {
        unsigned root = chord_root_at(s, bar) - 12U; /* oitava grave 33..44 */
        if (root < 33U) root += 12U;
        unsigned base = bar * OB_BAR;
        for (unsigned step = 0; step < OB_BAR; ++step) {
            unsigned bit = 1U << step;
            unsigned hit = (lines[pat].hits & bit) != 0;
            /* Densidade ajusta preenchimento da linha 303. */
            if (s->density <= 2 && (step & 1U)) hit = 0;
            if (s->density >= 6 && !hit && euclid_hit(step, 16, s->density + 3U, bar * 2U)) hit = 1;
            if (!hit) continue;
            unsigned note = root;
            if (lines[pat].oct_up & bit) note += 12U;
            else if (step == 14 || (s->part && step == 6)) note += 7U; /* quinta */
            else if (s->seed && dice(&rng, 4) == 0) note += scale_semi(s->system, 2U + dice(&rng, 4));
            unsigned acc = (lines[pat].accent & bit) != 0;
            unsigned slide = (lines[pat].slide & bit) != 0 && (base + step + 1U < GROOVE_STEPS);
            unsigned vel = acc ? 122U : 84U;
            unsigned gate = slide ? 15U : (acc ? 11U : 6U);
            put_note(cells, base + step, 1, note, vel, 0, gate, 0, slide);
        }
    }
    /* Garante que o ultimo passo nao deixe tie solto no fim do loop. */
    cells[GROOVE_STEPS - 1U].drums &= (uint16_t)~(1U << 12);
}

/* --- Camada 3: Cordas Fisicas Karplus-Strong (loop polirritmico Euclidiano) --- */
static void pluck_cells(const struct ob_scene *s, struct groove_step *cells)
{
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    unsigned len = ob_track_length(s, OB_PLUCK);
    unsigned pulses = sys->pluck_pulses + s->density;
    if (pulses > len - 2U) pulses = len - 2U;
    static const uint8_t arp_deg[8] = {0, 2, 4, 6, 4, 2, 7, 4};
    unsigned rot = (s->part ? 3U : 0U) + (unsigned)(s->seed % 7U);
    unsigned idx = 0;
    for (unsigned step = 0; step < len; ++step) {
        if (!euclid_hit(step, len, pulses, rot)) continue;
        unsigned bar = (step / OB_BAR) % OB_BARS;
        unsigned cdeg = sys->chord_deg[s->part & 1U][bar];
        unsigned note = ob_tonic(s) + scale_semi(s->system, cdeg + arp_deg[idx % 8U]);
        if (note < 52U) note += 12U;
        if (note > 88U) note -= 12U;
        unsigned vel = (idx % 3U == 0 ? 122U : 108U) + (step * 3U % 6U);
        unsigned prob = (idx % 4U == 3U) ? 6U : 0U; /* 6/8 de chance nas notas de passagem */
        put_note(cells, step, 1, note, vel, 0, 9, prob, 0);
        ++idx;
    }
}

/* --- Camada 4: Brilho Chip YM2149 PSG (contra-ritmo agudo + auto-pan) --- */
static void psg_cells(const struct ob_scene *s, struct groove_step *cells)
{
    const struct ob_system *sys = &systems[s->system % OB_SYSTEMS];
    unsigned len = ob_track_length(s, OB_PSG);
    unsigned pulses = sys->psg_pulses + (s->density / 2U);
    if (pulses < 2U) pulses = 2U;
    if (pulses >= len) pulses = len - 1U;
    static const uint8_t sparkle[6] = {7, 4, 9, 6, 11, 7};
    unsigned rot = 2U + (s->part ? 5U : 0U) + (unsigned)(s->seed % 5U);
    unsigned idx = 0;
    for (unsigned step = 0; step < len; ++step) {
        if (!euclid_hit(step, len, pulses, rot)) continue;
        unsigned bar = (step / OB_BAR) % OB_BARS;
        unsigned cdeg = sys->chord_deg[s->part & 1U][bar];
        unsigned note = ob_tonic(s) + 12U + scale_semi(s->system, cdeg + sparkle[idx % 6U]);
        while (note > 96U) note -= 12U;
        /* O DAC do YM2149 e exponencial (0..15): vel 114..126 coloca o brilho no ponto certo. */
        unsigned vel = (idx % 2U == 0 ? 126U : 116U);
        unsigned prob = (s->system == 6) ? 0U : 6U; /* PIXEL sempre firme; outros organicos */
        put_note(cells, step, 1, note, vel, 0, 6, prob, 0);
        ++idx;
    }
}

/* --- Camada 5: Bateria TR-808 Completa (11 vozes + viradas + densidade) --- */
static void drum_cells(const struct ob_scene *s, struct groove_step *cells)
{
    static const struct {
        uint16_t bd, sd, cp, rs, ch, oh, perc; /* perc: lt/mt/ht/cb */
    } grooves[8] = {
        {0x1111, 0x0000, 0x1010, 0x0240, 0xeeee, 0x4444, 0x0080}, /* SOLAR: four-on-the-floor */
        {0x1111, 0x1010, 0x1010, 0x0000, 0xffff, 0x4444, 0x2080}, /* ACIDO: techno 808 */
        {0x2449, 0x0000, 0x0010, 0x4924, 0x5555, 0x0400, 0x8208}, /* CALOR: sincope BR/dub */
        {0x4121, 0x1040, 0x0000, 0x2804, 0xabab, 0x0200, 0x8410}, /* VORTICE: breakbeat IDM */
        {0x0411, 0x1010, 0x1010, 0x0000, 0x5555, 0x4000, 0x0800}, /* TOQUIO: disco/city-pop */
        {0x1111, 0x0000, 0x0000, 0x0820, 0x4444, 0x0400, 0x0000}, /* LUNA: dub techno minimal */
        {0x1211, 0x1010, 0x0010, 0x0000, 0xeeee, 0x4040, 0x0420}, /* PIXEL: arcade punch */
        {0x0111, 0x1010, 0x1010, 0x0000, 0x5555, 0x0040, 0x0000}  /* ECLIPSE: synthwave */
    };
    unsigned g = systems[s->system % OB_SYSTEMS].drum_pattern % 8U;
    unsigned extra_hat = 6U + s->density; /* 6..14 */
    for (unsigned at = 0; at < GROOVE_STEPS; ++at) {
        unsigned bar = at / OB_BAR;
        unsigned step = at % OB_BAR;
        unsigned bit = 1U << step;
        struct groove_step *c = &cells[at];
        uint16_t mask = 0;
        if (grooves[g].bd & bit) mask |= 1U << D8_BD;
        if (grooves[g].sd & bit) mask |= 1U << D8_SD;
        if (grooves[g].cp & bit) mask |= 1U << D8_CP;
        if (grooves[g].rs & bit) mask |= 1U << D8_RS;
        if ((grooves[g].ch & bit) && (s->density >= 3 || (step % 2U == 0))) mask |= 1U << D8_CH;
        if ((grooves[g].oh & bit) && s->density >= 2) mask |= 1U << D8_OH;
        if ((grooves[g].perc & bit) && s->density >= 4) {
            mask |= (bar & 1U) ? (1U << D8_MT) : (1U << D8_LT);
            if (g == 1 || g == 6) mask |= 1U << D8_CB;
        }
        /* Polimento na densidade alta: chimbais euclidianos extras. */
        if (s->density >= 6 && euclid_hit(step, 16, extra_hat, bar)) mask |= 1U << D8_CH;
        /* Cena B ganha energia de prato no tempo 1 e caixa extra no fim. */
        if (s->part && at == 0) mask |= 1U << D8_CY;
        if (bar == 3 && step == 14 && (s->part || s->density >= 4)) mask |= (1U << D8_SD) | (1U << D8_HT);
        /* Modo FILL (segurando ARP): virada empolgante de tons + caixa + palma! */
        if (s->fill && step >= 8U) {
            mask = 0;
            if (step == 8) mask = (1U << D8_SD) | (1U << D8_HT);
            else if (step == 10) mask = (1U << D8_HT) | (1U << D8_CP);
            else if (step == 11) mask = (1U << D8_MT);
            else if (step == 12) mask = (1U << D8_SD) | (1U << D8_MT);
            else if (step == 13) mask = (1U << D8_LT);
            else if (step == 14) mask = (1U << D8_SD) | (1U << D8_LT) | (1U << D8_CP);
            else if (step == 15) mask = (1U << D8_BD) | (1U << D8_OH);
        }
        if (mask) {
            c->drums = mask;
            /* Probabilidade de bateria fica no nibble superior de note (nibble baixo = 0). */
            unsigned ghost = (mask == (1U << D8_CH) && (step & 1U) && !s->fill);
            c->note = ghost ? (uint8_t)(6U << 4) : 0U;
            c->velocity = (mask & ((1U << D8_BD) | (1U << D8_SD) | (1U << D8_CP))) ? 108U
                        : (step % 2U ? 66U : 82U);
        }
    }
}

void ob_cells(const struct ob_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS])
{
    memset(cells, 0, GROOVE_STEPS * sizeof *cells);
    if (layer >= OB_LAYERS || !((s->layers >> layer) & 1U)) return;
    switch (layer) {
    case OB_LEAD:   lead_cells(s, cells);  break;
    case OB_CHORDS: chord_cells(s, cells); break;
    case OB_ACID:   acid_cells(s, cells);  break;
    case OB_PLUCK:  pluck_cells(s, cells); break;
    case OB_PSG:    psg_cells(s, cells);   break;
    case OB_DRUMS:  drum_cells(s, cells);  break;
    default: break;
    }
}

/* --- Timbres DX7 (multi-algoritmo: Alg 5, Alg 7, Alg 1, Alg 2) --- */
struct ob_fm_pair { uint8_t c_lvl, c_rat, c_det, m_lvl, m_rat, m_dec, m_sus; };
struct ob_fm_recipe {
    char name[11];
    uint8_t alg, fb; /* alg: 0..31 */
    uint8_t r[4], l2, l3, m_atk;
    struct ob_fm_pair pair[3];
    uint8_t lfo_rate, lfo_delay, pmd, amd, ams, pms;
};

static const struct ob_fm_recipe fm_recipes[8] = {
    /* Leads 0..3 */
    {"CRISTAL   ", 4, 2, {96, 48, 28, 48}, 82, 30, 99,
     {{95, 1, 5, 82, 1, 46, 70}, {90, 1, 9, 76, 4, 56, 35}, {78, 2, 7, 74, 7, 68, 20}},
     32, 18, 6, 12, 1, 2},
    {"SOLAR LEAD", 6, 5, {86, 52, 34, 50}, 92, 82, 84,
     {{96, 1, 6, 86, 1, 42, 84}, {90, 1, 8, 78, 2, 46, 76}, {76, 1, 7, 72, 3, 52, 62}},
     36, 26, 10, 4, 0, 2},
    {"MARIMBA FM", 4, 1, {99, 64, 42, 60}, 35, 0, 99,
     {{98, 1, 7, 84, 4, 70, 0}, {90, 1, 6, 76, 1, 52, 20}, {72, 2, 8, 78, 10, 78, 0}},
     20, 0, 0, 0, 0, 0},
    {"PULSAR    ", 0, 6, {96, 54, 32, 54}, 88, 68, 95,
     {{96, 1, 7, 86, 1, 48, 74}, {82, 1, 9, 80, 2, 56, 62}, {74, 2, 5, 76, 3, 62, 50}},
     38, 12, 8, 8, 1, 2},
    /* Chords 4..7 */
    {"RHODES ORB", 4, 1, {96, 38, 24, 48}, 84, 18, 99,
     {{94, 1, 5, 76, 1, 40, 78}, {90, 1, 9, 72, 1, 44, 72}, {76, 1, 7, 78, 14, 66, 0}},
     34, 0, 2, 24, 2, 1},
    {"VIDRO PAD ", 4, 2, {42, 36, 26, 34}, 94, 90, 44,
     {{90, 1, 4, 72, 1, 36, 86}, {88, 1, 10, 66, 2, 38, 80}, {74, 2, 8, 62, 3, 42, 72}},
     18, 12, 6, 10, 1, 2},
    {"DUB STAB  ", 4, 4, {98, 56, 34, 46}, 64, 10, 98,
     {{95, 1, 6, 86, 1, 54, 44}, {90, 1, 9, 82, 2, 58, 36}, {82, 1, 5, 78, 3, 64, 28}},
     28, 0, 4, 14, 1, 1},
    {"METAIS FM ", 1, 5, {76, 46, 30, 44}, 92, 84, 70,
     {{94, 1, 5, 84, 1, 44, 80}, {90, 1, 9, 78, 1, 48, 76}, {76, 2, 7, 74, 2, 54, 68}},
     26, 20, 7, 6, 1, 2}
};

static void build_fm_patch(unsigned idx, uint8_t p[156])
{
    const struct ob_fm_recipe *q = &fm_recipes[idx % 8U];
    memset(p, 0, 156);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *v = p + 21U * op; /* OP6 primeiro */
        const struct ob_fm_pair *pr = &q->pair[2U - op / 2U];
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
    p[134] = q->alg;
    p[135] = q->fb;
    p[136] = 1;
    p[137] = q->lfo_rate;
    p[138] = q->lfo_delay;
    p[139] = q->pmd;
    p[140] = q->amd;
    p[142] = 4; /* seno */
    p[143] = q->pms;
    p[144] = 24;
    memcpy(p + 145, q->name, 10);
    p[155] = 63;
}

void ob_lead_voice(unsigned voice, uint8_t patch[156])
{
    build_fm_patch(voice % OB_LEAD_VOICES, patch);
}

void ob_acid_defaults(unsigned system, uint8_t out[4])
{
    const struct ob_acid_cfg *a = &systems[system % OB_SYSTEMS].acid;
    out[0] = a->cutoff;
    out[1] = a->reso;
    out[2] = a->envmod;
    out[3] = a->drive;
}

void ob_space_defaults(unsigned system, uint8_t out[4])
{
    const struct ob_system *sys = &systems[system % OB_SYSTEMS];
    out[0] = sys->rev_decay;
    out[1] = sys->dly_time;
    out[2] = sys->dly_fb;
    out[3] = sys->fx_ret;
}

/* --- Kit TR-808 customizado por estilo (4 personalidades) --- */
static void build_kit(unsigned style, uint8_t *data)
{
    static const uint8_t levels[4][D8_NUM] = {
        {102, 82, 68, 68, 68, 72, 84, 52, 58, 62, 58}, /* 0: House/City-Pop equilibrado */
        {114, 92, 74, 74, 74, 64, 94, 72, 64, 74, 68}, /* 1: Acid/Arcade punchy */
        {104, 76, 82, 82, 78, 92, 78, 56, 52, 56, 52}, /* 2: Dub/Groove BR (rim+toms) */
        {108, 96, 78, 78, 78, 68, 86, 54, 66, 60, 56}  /* 3: IDM/Synthwave */
    };
    static const uint8_t pans[D8_NUM] = {64, 62, 42, 64, 86, 46, 74, 82, 38, 78, 52};
    unsigned st = style % 4U;
    unsigned at = D8_NUM;
    for (unsigned variant = 0; variant < 2; ++variant)
        for (unsigned part = 0; part <= D8_NUM; ++part)
            for (int i = 0; i < drum808_nparams((int)part); ++i) {
                const fm1_param_t *d = drum808_param((int)part, i);
                unsigned val = d->def;
                if (!strcmp(d->name, "Sound")) val = variant;
                if (part < D8_NUM) {
                    if (!strcmp(d->name, "Level")) val = levels[st][part];
                    else if (!strcmp(d->name, "Pan")) val = pans[part];
                    else if (!strcmp(d->name, "Rev"))
                        val = (part == D8_SD || part == D8_CP) ? (st == 3 ? 76U : 48U)
                            : (part == D8_RS && st == 2) ? 68U
                            : (part == D8_BD) ? 4U : 22U;
                    else if (!strcmp(d->name, "Dly"))
                        val = (part == D8_RS && st == 2) ? 84U
                            : (part == D8_CP && st == 2) ? 52U : 0U;
                    else if (!strcmp(d->name, "Decay") && part == D8_BD)
                        val = (st == 1 || st == 2) ? 92U : 72U;
                    else if (!strcmp(d->name, "Tune") && part == D8_BD)
                        val = (st == 2) ? 46U : (st == 1 ? 58U : 54U);
                }
                if (val > d->max) val = d->max;
                data[at++] = (uint8_t)val;
            }
}

/* --- Afinacao microtonal real via groove_tuning_apply --- */
void ob_build_tuning(const struct ob_scene *s, struct groove_tuning out[GROOVE_TRACKS])
{
    /* Just Intonation (5-limit) relativa a tonica em cents. */
    static const int8_t just[12] = {0, 12, 4, 16, -14, -2, -10, 2, 14, -16, 18, -12};
    /* Deriva analogica de fita (cents sutis). */
    static const int8_t tape[12] = {3, -5, 4, -3, 6, -4, 2, -6, 5, -2, 7, -4};
    /* Microtonal (3a e 7a em quarto de tom tipo Maqam). */
    static const int8_t micro[12] = {0, -18, 4, -38, -42, -2, 12, 2, -16, -34, -36, -40};
    memset(out, 0, GROOVE_TRACKS * sizeof *out);
    if (s->tuning == OB_TUNE_12TET) return;
    unsigned tonic_pc = ob_tonic(s) % 12U;
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        for (unsigned pc = 0; pc < 12U; ++pc) {
            unsigned rel = (pc + 12U - tonic_pc) % 12U;
            int offset = 0;
            if (s->tuning == OB_TUNE_JUST) offset = just[rel];
            else if (s->tuning == OB_TUNE_TAPE) offset = tape[(pc + t * 3U) % 12U];
            else if (s->tuning == OB_TUNE_MICRO) offset = micro[rel];
            if (offset < -127) offset = -127;
            if (offset > 127) offset = 127;
            out[t].main[pc] = (int8_t)offset;
            out[t].alt[pc] = (int8_t)(offset / 2);
        }
    }
}

const char *groove_factory_name(unsigned index)
{
    return index < OB_SYSTEMS ? systems[index].name : NULL;
}

int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= OB_SYSTEMS) return GROOVE_PROJECT_INVALID;
    const struct ob_system *sys = &systems[index];
    memset(p, 0, sizeof *p);
    memset(p->name, ' ', sizeof p->name);
    memcpy(p->name, sys->name, strlen(sys->name));
    p->tempo = sys->bpm;
    p->mute = (uint8_t)(255U << OB_LAYERS); /* pistas 6 e 7 ociosas */
    p->effects[0] = sys->rev_decay;
    p->effects[1] = sys->dly_time;
    p->effects[2] = sys->dly_fb;
    p->effects[3] = sys->fx_ret;
    groove_sequence_defaults(&p->sequence);
    p->sequence.swing = sys->swing;
    memcpy(p->sequence.chord, chord_shapes, sizeof chord_shapes);
    groove_project_arp_defaults(p);
    /* Arpejador pronto na pista 0 (taxa 1/16, direcao up/down, 1 oitava). */
    p->arp[OB_LEAD][0] = (uint8_t)(1U | (2U << 2) | (1U << 4) | (2U << 6));
    p->arp[OB_LEAD][1] = 0; /* desligado ate apertar ARP */

    const struct ob_scene scene = {
        (uint8_t)index, 0, (uint8_t)((1U << OB_LAYERS) - 1U), 4, 1, 0, OB_TUNE_12TET, 0, 0
    };

    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_preset *v = &p->preset[t];
        v->modified = 1;
        if (t == OB_LEAD) {
            v->type = GROOVE_DX7;
            v->volume = 124;
            v->controls.envelope[2] = 100;
            build_fm_patch(sys->lead_voice, v->data);
            v->data[209] = (uint8_t)(8U + 16U * 6U); /* rev 8, dly 6 */
        } else if (t == OB_CHORDS) {
            v->type = GROOVE_DX7;
            v->volume = 118;
            v->controls.envelope[2] = 100;
            build_fm_patch(4U + sys->chord_voice, v->data);
            v->data[209] = (uint8_t)(10U + 16U * (index == 5 || index == 2 ? 11U : 5U));
        } else if (t == OB_ACID) {
            v->type = GROOVE_303;
            v->volume = 84;
            v->program = sys->acid.wave;
            v->controls.mono = 1; /* slide acido mono real */
            v->data[BASS303_CUTOFF] = sys->acid.cutoff;
            v->data[BASS303_RESO] = sys->acid.reso;
            v->data[BASS303_ENVMOD] = sys->acid.envmod;
            v->data[BASS303_DECAY] = sys->acid.decay;
            v->data[BASS303_ACCENT] = sys->acid.accent;
            v->data[BASS303_WAVE] = sys->acid.wave;
            v->data[BASS303_TUNE] = 64;
            v->data[BASS303_VOLUME] = 68;
            v->data[BASS303_DRIVE] = sys->acid.drive;
            v->data[BASS303_DRVTYPE] = sys->acid.drvtype;
            v->data[BASS303_SLIDE] = sys->acid.slide;
            v->data[BASS303_ACCDEC] = 18;
            v->data[209] = (uint8_t)(2U + 16U * 3U);
        } else if (t == OB_PLUCK) {
            v->type = GROOVE_PLUCK;
            v->volume = 124;
            v->sequence_pages = sys->pluck_len; /* polirritmia nativa! */
            /* Auto-pan estereo LFO orbitando devagar. */
            v->controls.enabled = 1;
            v->controls.envelope[0] = 22; /* rate */
            v->controls.envelope[1] = 56; /* depth */
            v->controls.envelope[2] = 1;  /* pan */
            v->controls.envelope[3] = 0;  /* triangle */
            for (unsigned i = 0; i < 4; ++i) v->data[i] = sys->pluck_cfg[i];
            v->data[209] = (uint8_t)(9U + 16U * 7U);
        } else if (t == OB_PSG) {
            v->type = GROOVE_PSG;
            v->volume = (index == 6 ? 124U : 114U);
            v->program = sys->psg_cfg[0];
            v->sequence_pages = sys->psg_len; /* contra-ritmo nativo! */
            v->controls.enabled = 1;
            v->controls.envelope[0] = 31; /* rate diferente do pluck */
            v->controls.envelope[1] = 64; /* depth */
            v->controls.envelope[2] = 1;  /* pan */
            v->controls.envelope[3] = 0;  /* triangle */
            for (unsigned i = 0; i < 4; ++i) v->data[i] = sys->psg_cfg[i];
            v->data[209] = (uint8_t)(7U + 16U * 9U);
        } else if (t == OB_DRUMS) {
            v->type = GROOVE_808;
            v->volume = 104;
            build_kit(sys->drum_kit, v->data);
        } else {
            v->type = GROOVE_PSG;
            v->volume = 0;
            v->program = 0;
            v->data[0] = 0; v->data[1] = 16; v->data[2] = 24; v->data[3] = 32;
        }
        if (t < OB_LAYERS) ob_cells(&scene, t, p->step[t]);
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
