/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* NEBLINA, dezembro de 2026: substitui os projetos de demonstracao do FM1 Open.
 * Oito composicoes originais de dream pop lento e os timbres que elas usam. */
#include "neblina.h"
#include "fm_patch.h"
#include "drum808.h"
#include <string.h>

/* Acordes, um por compasso: 1 I7M, 2 ii7, 3 iii7, 4 IV7M, 5 V, 6 vi7, m = iv menor.
 * Melodia, uma colcheia por letra: 1-7 graus da escala, a-g uma oitava acima,
 * A-G uma oitava abaixo, '-' sustenta, '.' pausa. No iv menor o grau 6 desce
 * meio tom. */
static const struct nb_song {
    char name[13];
    uint8_t bpm, tonic, arp, beat;
    char chords[2][NB_BARS + 1];
    char melody[2][GROOVE_STEPS + 1];
} songs[NB_SONGS] = {
    {"NEBLINA", 72, 62, 0, 0, {"16451344", "2516254m"},
     {"..5-6-5-" "3-------" "..1-2-3-" "2-----5." "..5-6-a-" "7---5---" "6---5-3-" "3-------",
      "a---6-4-" "5-------" "3-4-5-7-" "a-----6-" "..6-5-4-" "2-4-5---" "6---5-1-" "1-------"}},
    {"TARDE AZUL", 78, 57, 1, 1, {"66441155", "45364511"},
     {"a---7-5-" "6-------" "....6-5-" "3-------" "....5-3-" "5---3-2-" "2-------" "....2-3-",
      "6-a-6---" "7-b-7---" "5---3---" "6-5-3---" "6-a-c-b-" "b---7---" "a-------" "........"}},
    {"3H15", 66, 64, 2, 2, {"14146345", "43214325"},
     {"3---5---" "6---5---" "3---5---" "a---6---" "..a-7-6-" "5-----3-" "4---3-1-" "2-------",
      "6-----a-" "7-5-----" "4-----6-" "5-3-----" "6---a-c-" "b---7---" "6-5-4---" "5-------"}},
    {"CINEMA VAZIO", 62, 60, 3, 2, {"6341634m", "45664511"},
     {"c-----b-" "b-7-----" "a-----6-" "5-------" "c-----b-" "7-5-7---" "6---a---" "a-------",
      "..6-6-a-" "b---7---" "c-b-a---" "6-------" "..6-6-a-" "b---d-c-" "c-------" "5-------"}},
    {"NEON E CHUVA", 84, 53, 1, 1, {"134m134m", "25362511"},
     {"5-3-5---" "7-5-----" "6-5-6-a-" "a-------" "5-3-5---" "7-b-7---" "c-b-a---" "a-------",
      "4-6-a---" "7---5---" "5-7-b---" "a---6---" "4-6-a-b-" "b---7-5-" "3-------" "....5-3-"}},
    {"LUZ ACESA", 70, 55, 0, 0, {"15641544", "65416545"},
     {"1-2-3-5-" "5---2---" "3-2-1---" "F-------" "1-2-3-5-" "7---5---" "6-5-3---" "3-------",
      "a-7-6---" "7-6-5---" "6-5-4---" "5-------" "a-7-6---" "b-a-7---" "a---6-5-" "5-------"}},
    {"DOMINGO 23H", 68, 58, 2, 0, {"23412345", "1564154m"},
     {"4---3-4-" "5---7---" "6-----5-" "3-------" "4---3-4-" "7---5---" "a-b-a-6-" "7---5---",
      "c---a-5-" "b---7---" "c-b-a---" "6-------" "c---a-5-" "b---d---" "c---a---" "a-------"}},
    {"CARTA ANTIGA", 76, 54, 3, 1, {"65446511", "41564125"},
     {"6---a-b-" "b-------" "a-6-5-6-" "6-------" "6---a-b-" "d---b---" "c-------" "....b-a-",
      "a---6---" "5---3---" "2-5-7---" "6-------" "a---c---" "c-b-a---" "6---4---" "5-------"}},
};
static const uint8_t scale[7] = {0, 2, 4, 5, 7, 9, 11};
/* Formatos fixos na tabela de acordes do sequenciador: 7M, m7, maior, menor. */
static const uint8_t shapes[4][8] = {{4, 7, 11, 16}, {4, 7, 10, 15}, {4, 7, 12, 16}, {4, 7, 12, 15}};
static const uint8_t chord_shape[7] = {0, 1, 1, 0, 2, 1, 3};
/* Dedilhados: indices em {tonica, 5, 8, 3, 5 aguda, 8 aguda}; 7 = silencio. */
static const uint8_t arps[4][NB_BAR] = {
    {0, 1, 2, 3, 4, 3, 2, 1}, {0, 2, 3, 4, 2, 3, 4, 3},
    {0, 1, 3, 2, 4, 3, 5, 3}, {0, 3, 7, 4, 2, 3, 7, 4}};
/* Bumbo, caixa e chimbal; bit 0 = primeira colcheia. */
static const uint8_t beats[3][3] = {{0x11, 0x44, 0xff}, {0x29, 0x44, 0x55}, {0x21, 0x10, 0x55}};
/* Inicio e duracao das notas do baixo. */
static const uint8_t bass_hits[3][2] = {{0, 3}, {3, 1}, {4, 4}};

const char *nb_name(unsigned song) { return songs[song % NB_SONGS].name; }
unsigned nb_bpm(unsigned song) { return songs[song % NB_SONGS].bpm; }
unsigned nb_tonic(const struct nb_scene *s) { return (unsigned)((int)songs[s->song].tonic + s->shift); }

/* Acorde do campo harmonico: 0..5 = I..vi, 6 = iv menor. */
static unsigned chord_at(const struct nb_scene *s, unsigned bar)
{
    char c = songs[s->song].chords[s->part][bar % NB_BARS];
    return c == 'm' ? 6U : (unsigned)(c - '1');
}
static unsigned chord_degree(unsigned chord) { return chord == 6 ? 3 : chord; }
/* Tonica do acorde entre A2 e G#3: grave o bastante para o violao soar aberto. */
static unsigned chord_root(const struct nb_scene *s, unsigned chord)
{ return 45U + (nb_tonic(s) + scale[chord_degree(chord)] + 3U) % 12U; }
unsigned nb_scale_note(const struct nb_scene *s, unsigned index)
{ return nb_tonic(s) + index / 7U * 12U + scale[index % 7U]; }
void nb_strum(const struct nb_scene *s, unsigned chord, uint8_t notes[4])
{
    const uint8_t *shape = shapes[chord_shape[chord % NB_STRUM]];
    unsigned root = chord_root(s, chord % NB_STRUM);
    for (unsigned i = 0; i < 4; ++i) notes[i] = (uint8_t)(root + (i ? shape[i] : 0U));
}
void nb_chord_name(const struct nb_scene *s, unsigned bar, char out[8])
{
    static const char sharp[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char flat[12][3] = {"C", "D\x82", "D", "E\x82", "E", "F", "G\x82", "G", "A\x82", "A", "B\x82", "B"};
    static const char suffix[4][3] = {"7M", "\2017", "", "\201"};
    unsigned chord = chord_at(s, bar), root = chord_root(s, chord) % 12U;
    /* Fa, Si b, Mi b, La b e Re b maiores se escrevem com bemois. */
    unsigned flats = (0x52aU >> (nb_tonic(s) % 12U)) & 1U;
    strcpy(out, flats || chord == 6 ? flat[root] : sharp[root]);
    strcat(out, suffix[chord_shape[chord]]);
}

/* Melodia nova: um motivo de quatro compassos que volta variado. Os tempos
 * fortes caem em notas do acorde; entre eles a linha anda por graus vizinhos. */
static unsigned dice(uint32_t *seed, unsigned sides)
{
    *seed ^= *seed << 13; *seed ^= *seed >> 17; *seed ^= *seed << 5;
    return (*seed >> 8) % sides;
}
static int nearest_tone(int at, unsigned chord)
{
    /* No iv menor so a tonica e a quinta: o grau 6 ali e alterado. */
    unsigned root = chord_degree(chord), tones = chord == 6 ? 0x11U : 0x15U;
    for (int distance = 0; distance < 7; ++distance)
        for (int side = -1; side <= 1; side += 2) {
            int candidate = at + side * distance;
            if (candidate < 0 || candidate > 11) continue;
            if ((tones >> (((unsigned)candidate + 7U - root) % 7U)) & 1U) return candidate;
        }
    return at;
}
static void improvise(const struct nb_scene *s, char line[GROOVE_STEPS])
{
    static const uint8_t rhythms[8] = {0x11, 0x51, 0x15, 0x54, 0x45, 0x49, 0x55, 0x50};
    uint32_t seed = (s->seed + 1U) * 2654435761U ^ (s->part + 1U) * 40503U;
    if (!seed) seed = 1;
    uint8_t motif[3];
    for (unsigned i = 0; i < 3; ++i) motif[i] = rhythms[dice(&seed, 8)];
    int at = 2 + (int)dice(&seed, 4) + (s->part ? 3 : 0);
    unsigned singing = 0;
    for (unsigned bar = 0; bar < NB_BARS; ++bar) {
        unsigned chord = chord_at(s, bar), mask = bar % 4U == 3U ? 1U : motif[bar % 4U];
        /* O arco sobe na primeira metade e desce na segunda. */
        int climb = bar % 4U < 2U ? 1 : -1;
        for (unsigned step = 0; step < NB_BAR; ++step) {
            char *out = &line[bar * NB_BAR + step];
            if (!((mask >> step) & 1U)) { *out = singing && step ? '-' : '.'; continue; }
            int move = (int)dice(&seed, 3) - 1 + (dice(&seed, 3) ? climb : 0);
            at += move;
            if (at < 1) at = 2;
            if (at > 10) at = 9;
            if (step % 4U == 0) at = nearest_tone(at, chord);
            *out = (char)(at < 7 ? '1' + at : 'a' + at - 7);
            singing = 1;
        }
    }
    /* A ultima frase repousa numa nota do ultimo acorde. */
    at = nearest_tone(at > 7 ? 7 : at, chord_at(s, NB_BARS - 1U));
    line[(NB_BARS - 1U) * NB_BAR] = (char)(at < 7 ? '1' + at : 'a' + at - 7);
}

/* Nota longa: a ligadura atravessa os passos vazios e o ultimo passo a solta. */
static void put(struct groove_step *cells, unsigned at, unsigned length, unsigned note,
                unsigned velocity, unsigned chord)
{
    struct groove_step cell = {(uint8_t)note, (uint8_t)velocity, (uint16_t)(chord | 15U << 5)};
    cells[at + length - 1U] = cell;
    cell.drums |= length > 1 ? 1U << 12 : 0;
    cells[at] = cell;
}
static void lead_cells(const struct nb_scene *s, struct groove_step *cells)
{
    char made[GROOVE_STEPS];
    const char *line = songs[s->song].melody[s->part];
    if (s->improvise) { improvise(s, made); line = made; }
    for (unsigned at = 0; at < GROOVE_STEPS;) {
        char c = line[at];
        unsigned length = 1;
        if (c == '.' || c == '-') { ++at; continue; }
        while (at + length < GROOVE_STEPS && line[at + length] == '-') ++length;
        int octave = c >= 'a' ? 12 : c >= 'A' ? -12 : 0;
        unsigned degree = (unsigned)(c - (c >= 'a' ? 'a' : c >= 'A' ? 'A' : '1'));
        unsigned flat = degree == 5 && chord_at(s, at / NB_BAR) == 6;
        /* Leve variacao de toque: tempos fortes um pouco mais presentes. */
        unsigned velocity = (at % 4U ? 78U : 90U) + at * 5U % 7U;
        put(cells, at, length, (unsigned)((int)(nb_tonic(s) + scale[degree] - flat) + octave), velocity, 0);
        at += length;
    }
}
static void drum_cells(const struct nb_scene *s, struct groove_step *cells)
{
    const uint8_t *beat = beats[songs[s->song].beat];
    for (unsigned at = 0; at < GROOVE_STEPS; ++at) {
        unsigned step = at % NB_BAR, bit = 1U << step;
        struct groove_step *cell = &cells[at];
        if (beat[0] & bit) cell->drums |= 1U << D8_BD;
        if (beat[1] & bit) cell->drums |= 1U << D8_SD;
        if (beat[2] & bit) cell->drums |= 1U << D8_CH;
        if (at == GROOVE_STEPS - 1U) cell->drums = 1U << D8_OH; /* respiro antes da volta */
        if (cell->drums)
            cell->velocity = beat[1] & bit ? 84 : beat[0] & bit ? 88 : step % 2U ? 40 : 54;
    }
}
void nb_cells(const struct nb_scene *s, unsigned layer, struct groove_step cells[GROOVE_STEPS])
{
    memset(cells, 0, GROOVE_STEPS * sizeof *cells);
    if (!((s->layers >> layer) & 1U)) return;
    if (layer == NB_LEAD) { lead_cells(s, cells); return; }
    if (layer == NB_DRUMS) { drum_cells(s, cells); return; }
    for (unsigned bar = 0; bar < NB_BARS; ++bar) {
        unsigned chord = chord_at(s, bar), root = chord_root(s, chord), first = bar * NB_BAR;
        const uint8_t *shape = shapes[chord_shape[chord]];
        if (layer == NB_PAD)
            put(cells, first, NB_BAR, root, 78, chord_shape[chord] + 1U);
        else if (layer == NB_BASS) {
            for (unsigned i = 0; i < 3; ++i)
                put(cells, first + bass_hits[i][0], bass_hits[i][1],
                    root - 12U + (i == 1 && bar % 2U ? 7U : 0U), i == 1 ? 72 : 92, 0);
        } else {
            unsigned third = shape[3] - 12U;
            const uint8_t tones[6] = {0, 7, 12, (uint8_t)(12U + third), 19, 24};
            const uint8_t *arp = arps[songs[s->song].arp];
            for (unsigned step = 0; step < NB_BAR; ++step)
                if (arp[step] < 6)
                    put(cells, first + step, 1, root + tones[arp[step]],
                        (step % 4U ? 64U : 80U) + (first + step * 3U) % 7U, 0);
        }
    }
}

/* Timbres FM no formato DX7 (algoritmo 5: tres pares modulador -> portadora).
 * Os pares desafinados de leve fazem o papel do chorus. */
struct nb_pair { uint8_t level, ratio, detune, mod_level, mod_ratio, mod_decay, mod_body; };
static const struct nb_patch {
    char name[11];
    uint8_t rate[4], body, sustain, mod_attack;
    struct nb_pair pair[3];
    uint8_t feedback, lfo_rate, lfo_delay, vibrato, tremolo, tremolo_sense, vibrato_sense;
} patches[] = {
    /* Guitarra limpa com tremolo de amplificador: ataque de palheta e cauda longa. */
    {"GUITARRA  ", {95, 34, 22, 42}, 86, 0, 99,
     {{95, 1, 5, 80, 1, 36, 86}, {92, 1, 9, 75, 2, 38, 80}, {80, 1, 7, 74, 5, 62, 50}},
     2, 34, 0, 3, 26, 2, 1},
    /* Voz sussurrada: ataque macio, quase senoidal, vibrato que chega depois. */
    {"SUSSURRO  ", {58, 45, 35, 46}, 95, 90, 60,
     {{95, 1, 5, 74, 1, 45, 88}, {90, 1, 9, 64, 2, 45, 86}, {74, 2, 7, 60, 1, 50, 80}},
     1, 33, 38, 9, 6, 1, 2},
    /* Dedilhado: mais curto e fino que a guitarra solo. */
    {"DEDILHADO ", {96, 42, 26, 45}, 78, 0, 99,
     {{95, 1, 4, 80, 1, 40, 84}, {91, 1, 10, 74, 3, 48, 70}, {80, 1, 7, 74, 7, 66, 40}},
     1, 34, 0, 3, 30, 2, 1},
    /* Cama escura que respira devagar. */
    {"NEVOA     ", {38, 40, 30, 36}, 94, 90, 40,
     {{90, 1, 4, 74, 1, 40, 90}, {88, 1, 10, 66, 2, 38, 86}, {74, 2, 8, 60, 1, 40, 84}},
     2, 14, 0, 5, 8, 1, 2},
    /* Baixo redondo, tocado com o polegar. */
    {"POLEGAR   ", {94, 45, 28, 58}, 90, 70, 99,
     {{99, 1, 7, 78, 1, 45, 84}, {80, 2, 7, 66, 1, 50, 74}, {0, 1, 7, 0, 1, 60, 0}},
     0, 20, 0, 0, 0, 0, 0},
};
enum { PATCH_ARP = NB_VOICES, PATCH_PAD, PATCH_BASS };
void nb_voice(unsigned voice, uint8_t p[156])
{
    const struct nb_patch *q = &patches[voice];
    memset(p, 0, 156);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *v = p + 21 * op;              /* o operador 6 vem primeiro */
        const struct nb_pair *pair = &q->pair[2U - op / 2U];
        unsigned carrier = op & 1U;
        v[0] = carrier ? q->rate[0] : q->mod_attack;
        v[1] = carrier ? q->rate[1] : pair->mod_decay;
        v[2] = q->rate[2]; v[3] = q->rate[3];
        v[4] = 99;
        v[5] = carrier ? q->body : pair->mod_body;
        v[6] = carrier ? q->sustain : q->sustain ? pair->mod_body : 0;
        v[8] = 39; v[10] = carrier ? 0 : 14;   /* agudos menos metalicos */
        v[13] = 1;
        v[14] = carrier ? q->tremolo_sense : 0;
        v[15] = carrier ? 2 : 3;
        v[16] = carrier ? pair->level : pair->mod_level;
        v[18] = carrier ? pair->ratio : pair->mod_ratio;
        v[20] = carrier ? pair->detune : 7;
    }
    for (unsigned i = 126; i < 130; ++i) p[i] = 99;
    for (unsigned i = 130; i < 134; ++i) p[i] = 50;
    p[134] = 4; p[135] = q->feedback; p[136] = 1;
    p[137] = q->lfo_rate; p[138] = q->lfo_delay;
    p[139] = q->vibrato; p[140] = q->tremolo;
    p[142] = 4; p[143] = q->vibrato_sense;     /* LFO senoidal, livre */
    p[144] = 24; memcpy(p + 145, q->name, 10); p[155] = 63;
}

static void kit(uint8_t *data)
{
    /* Bumbo macio, caixa de vassourinha afogada no reverb e chimbal discreto. */
    static const uint8_t levels[D8_NUM] = {80, 58, 40, 40, 40, 36, 30, 20, 20, 20, 20};
    static const uint8_t pans[D8_NUM] = {64, 60, 50, 64, 78, 50, 70, 80, 44, 78, 74};
    unsigned at = D8_NUM;
    for (unsigned variant = 0; variant < 2; ++variant)
        for (unsigned part = 0; part <= D8_NUM; ++part)
            for (int i = 0; i < drum808_nparams((int)part); ++i) {
                const fm1_param_t *d = drum808_param((int)part, i);
                unsigned value = d->def;
                if (!strcmp(d->name, "Sound")) value = variant; /* cada conjunto exige o seu */
                if (part < D8_NUM) {
                    if (!strcmp(d->name, "Level")) value = levels[part];
                    else if (!strcmp(d->name, "Pan")) value = pans[part];
                    else if (!strcmp(d->name, "Rev")) value = part == D8_SD ? 70 : part == D8_BD ? 10 : 30;
                    else if (!strcmp(d->name, "Tune") && part == D8_SD) value = 46;
                }
                data[at++] = (uint8_t)value;
            }
}
const char *groove_factory_name(unsigned index) { return index < NB_SONGS ? songs[index].name : NULL; }
int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= NB_SONGS) return GROOVE_PROJECT_INVALID;
    static const struct { uint8_t patch, volume, sends; } mix[NB_DRUMS] = {
        {NB_VOICE_GUITAR, 118, 15 + 16 * 6}, {PATCH_ARP, 104, 12 + 16 * 3},
        {PATCH_PAD, 84, 12}, {PATCH_BASS, 110, 1}};
    memset(p, 0, sizeof *p);
    memset(p->name, ' ', sizeof p->name);
    memcpy(p->name, songs[index].name, strlen(songs[index].name));
    p->tempo = (uint16_t)(songs[index].bpm / 2U);
    p->mute = (uint8_t)(255U << NB_LAYERS);
    p->effects[0] = 74 + 5 * NB_FOG; p->effects[1] = 133; /* colcheia pontuada */
    p->effects[2] = 28 + 4 * NB_FOG; p->effects[3] = 27 + 10 * NB_FOG;
    groove_sequence_defaults(&p->sequence);
    memcpy(p->sequence.chord, shapes, sizeof shapes);
    groove_project_arp_defaults(p);
    const struct nb_scene scene = {(uint8_t)index, 0, (1U << NB_LAYERS) - 1U, 0, 0, 0};
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_preset *v = &p->preset[t];
        v->modified = 1; v->controls.envelope[2] = 100;
        if (t < NB_DRUMS) {
            v->type = GROOVE_DX7; v->volume = mix[t].volume;
            nb_voice(mix[t].patch, v->data); v->data[209] = mix[t].sends;
        } else if (t == NB_DRUMS) {
            v->type = GROOVE_808; v->volume = 92; kit(v->data);
        } else {
            v->type = GROOVE_PSG; v->volume = 100; /* sem uso: motor mais leve */
            v->data[1] = 16; v->data[2] = 24; v->data[3] = 38;
        }
        if (t < NB_LAYERS) nb_cells(&scene, t, p->step[t]);
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
