/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRUMA, dezembro de 2026: substitui os projetos de demonstracao do FM1 Open.
 * Seis cancoes de ninar originais, duas tradicionais em dominio publico (o
 * Acalanto de Brahms e Brilha, Brilha, Estrelinha) e os timbres delas. */
#include "bruma.h"
#include "fm_patch.h"
#include <string.h>

/* Acordes, um a cada `unit` colcheias: 1 I7M, 2 ii7, 3 iii7, 4 IV7M, 5 V,
 * 6 vi7; i e f = I e IV sem setima; n = I com nona; m = iv menor; T = II maior;
 * b = bVII maior.
 * Melodia, uma colcheia por letra: 1-7 graus da escala, a-g uma oitava acima,
 * '-' sustenta, '.' pausa. */
static const struct br_song {
    char name[13];
    uint8_t bpm, tonic, voice, harp, unit;
    char chords[2][13];
    char melody[2][BR_STEPS + 1];
} songs[BR_SONGS] = {
    {"BRUMA", 72, 65, BR_FLUTE, 0, 6, {"45362511", "4m36251n"},
     {"6---5-" "7---5-" "5---3-" "3-----" "4---6-" "5-4-2-" "3-----" "......",
      "a---7-" "a---5-" "7---5-" "6---3-" "4-5-6-" "5---2-" "1-----" "......"}},
    {"LUA DE PANO", 66, 62, BR_BOX, 1, 6, {"1T1T4325", "6341251n"},
     {"5-3-5-" "6---2-" "5-3-1-" "2-----" "6-a-6-" "5-7-5-" "4-6-4-" "5-----",
      "a-b-c-" "7---5-" "6-7-a-" "5-----" "4-5-6-" "7-5-2-" "1-----" "......"}},
    {"TREM NO CEU", 76, 60, BR_PIANO, 2, 6, {"15634125", "453641b5"},
     {"3-5-a-" "7---5-" "6-a-c-" "7-----" "6-5-4-" "5---3-" "4-3-2-" "5-----",
      "c---b-" "b-a-7-" "7---5-" "6-----" "a---6-" "5---3-" "4---2-" "2-----"}},
    {"JARDIM ALTO", 70, 64, BR_KALIMBA, 0, 6, {"14146255", "6644251n"},
     {"5-6-a-" "6---5-" "5-6-a-" "c-----" "b-a-6-" "a---6-" "5-----" "......",
      "c---a-" "b---a-" "6-a-b-" "a-----" "6-5-4-" "2---5-" "3-----" "......"}},
    {"BARQUINHO", 78, 58, BR_BOX, 1, 6, {"11414125", "4536251n"},
     {"5-35-3" "5-----" "6-a6-5" "5--3--" "4-64-6" "5--3--" "4-32-1" "2-----",
      "a-ba-6" "7--5--" "5-75-3" "6-----" "4-56-4" "5--2--" "1-----" "......"}},
    {"VAGA-LUMES", 68, 63, BR_FLUTE, 2, 6, {"64156425", "4563415n"},
     {"..3-6-" "a---6-" "5---3-" "2-----" "..3-6-" "a---b-" "a---6-" "7-----",
      "c-b-a-" "b---7-" "a---6-" "5-----" "6---a-" "5---3-" "2---5-" "1-----"}},
    /* Brahms, op. 49 n. 4 (1868). */
    {"ACALANTO", 72, 65, BR_BOX, 0, 6, {"iiii555i", "fi5ifi5i"},
     {"5--33-" "5---35" "a-7--6" "6-5-23" "4--223" "4---24" "765-7-" "a---11",
      "a---64" "5---31" "4-5-6-" "5---11" "a---64" "5---31" "4-3-2-" "1---33"}},
    /* Ah! vous dirai-je, maman (1761). */
    {"BRILHA", 80, 60, BR_BOX, 3, 4, {"iififi5iifi5", "ifi5iififi5i"},
     {"1-1-5-5-" "6-6-5---" "4-4-3-3-" "2-2-1---" "5-5-4-4-" "3-3-2---",
      "5-5-4-4-" "3-3-2---" "1-1-5-5-" "6-6-5---" "4-4-3-3-" "2-2-1---"}},
};
static const uint8_t scale[7] = {0, 2, 4, 5, 7, 9, 11};
/* Formatos na tabela de acordes do sequenciador: quantas notas e as distancias. */
enum { MAJ7, MIN7, MAJ, MIN, ADD9, SHAPES };
static const uint8_t shapes[SHAPES][8] = {
    {4, 7, 11, 16}, {4, 7, 10, 15}, {4, 7, 12, 16}, {4, 7, 12, 15}, {4, 7, 14, 16}};
static const struct { char letter; uint8_t root, shape; } chords[] = {
    {'1', 0, MAJ7}, {'2', 2, MIN7}, {'3', 4, MIN7}, {'4', 5, MAJ7}, {'5', 7, MAJ}, {'6', 9, MIN7},
    {'n', 0, ADD9}, {'i', 0, MAJ}, {'f', 5, MAJ}, {'m', 5, MIN}, {'T', 2, MAJ}, {'b', 10, MAJ}};
enum { FOREIGN = 9 };                        /* daqui em diante ha notas fora da escala */
/* Dedilhados: indices em {tonica, 5, 8, 10, 12, 15}; 7 = silencio. */
static const uint8_t harps[4][6] = {
    {0, 1, 2, 3, 2, 1}, {0, 7, 2, 3, 4, 3}, {0, 2, 3, 4, 3, 2}, {0, 2, 3, 2, 0, 0}};
static const char *const voice_names[BR_VOICES] = {"CAIXINHA", "FLAUTA", "KALIMBA", "PIANINHO"};

const char *br_name(unsigned song) { return songs[song % BR_SONGS].name; }
const char *br_voice_name(unsigned voice) { return voice_names[voice % BR_VOICES]; }
unsigned br_bpm(unsigned song) { return songs[song % BR_SONGS].bpm; }
unsigned br_song_voice(unsigned song) { return songs[song % BR_SONGS].voice; }
unsigned br_tonic(const struct br_scene *s) { return (unsigned)((int)songs[s->song].tonic + s->shift); }

static unsigned chord_at(const struct br_scene *s, unsigned step)
{
    const struct br_song *song = &songs[s->song];
    char c = song->chords[s->part][step / song->unit];
    for (unsigned i = 0; i < sizeof chords / sizeof chords[0]; ++i)
        if (chords[i].letter == c) return i;
    return 0;
}
/* Tonica do acorde entre la 2 e sol# 3. */
static unsigned chord_root(const struct br_scene *s, unsigned chord)
{ return 45U + (br_tonic(s) + chords[chord].root + 3U) % 12U; }
/* A caixinha de musica mora uma oitava acima. */
static unsigned lift(const struct br_scene *s) { return s->voice == BR_BOX ? 12 : 0; }
unsigned br_scale_note(const struct br_scene *s, unsigned index)
{ return br_tonic(s) + lift(s) + index / 7U * 12U + scale[index % 7U]; }
void br_strum(const struct br_scene *s, unsigned chord, uint8_t notes[4])
{
    chord %= BR_STRUM;                       /* 1 a 6 e a tonica com nona */
    unsigned root = chord_root(s, chord) + lift(s);
    for (unsigned i = 0; i < 4; ++i)
        notes[i] = (uint8_t)(root + (i ? shapes[chords[chord].shape][i] : 0U));
}

/* Melodia nova: um motivo de quatro compassos que volta variado. Os tempos
 * fortes caem em notas do acorde; entre eles a linha anda por graus vizinhos. */
static unsigned dice(uint32_t *seed, unsigned sides)
{
    *seed ^= *seed << 13; *seed ^= *seed >> 17; *seed ^= *seed << 5;
    return (*seed >> 8) % sides;
}
static unsigned in_chord(int degree, unsigned chord)
{
    unsigned note = (scale[(unsigned)degree % 7U] + 12U - chords[chord].root) % 12U;
    const uint8_t *shape = shapes[chords[chord].shape];
    return !note || note == shape[1] % 12U || note == shape[3] % 12U;
}
static int nearest_tone(int at, unsigned chord)
{
    for (int distance = 0; distance < 7; ++distance)
        for (int side = -1; side <= 1; side += 2) {
            int candidate = at + side * distance;
            if (candidate >= 0 && candidate <= 10 && in_chord(candidate, chord)) return candidate;
        }
    return at;
}
static char letter(int degree) { return (char)(degree < 7 ? '1' + degree : 'a' + degree - 7); }
static void improvise(const struct br_scene *s, char line[BR_STEPS])
{
    /* Um bit por colcheia; notas longas e poucas, para embalar. */
    static const uint8_t waltz[6] = {0x01, 0x11, 0x15, 0x11, 0x09, 0x05}, square[6] = {1, 5, 1, 5, 1, 5};
    uint32_t seed = (s->seed + 1U) * 2654435761U ^ (s->part + 1U) * 40503U ^ s->song * 977U;
    if (!seed) seed = 1;
    unsigned unit = songs[s->song].unit, bars = BR_STEPS / unit;
    uint8_t motif[3];
    for (unsigned i = 0; i < 3; ++i) motif[i] = (unit == 6 ? waltz : square)[dice(&seed, 6)];
    int at = 2 + (int)dice(&seed, 3) + (s->part ? 3 : 0);
    for (unsigned bar = 0; bar < bars; ++bar) {
        unsigned chord = chord_at(s, bar * unit), mask = bar % 4U == 3U ? 1U : motif[bar % 4U];
        /* O arco sobe na primeira metade e desce na segunda. */
        int climb = bar % 4U < 2U ? 1 : -1;
        for (unsigned step = 0; step < unit; ++step) {
            char *out = &line[bar * unit + step];
            if (!((mask >> step) & 1U)) { *out = '-'; continue; }
            at += (int)dice(&seed, 3) - 1 + (dice(&seed, 3) ? climb : 0);
            at = at < 0 ? 1 : at > 9 ? 8 : at;
            if (!step || chord >= FOREIGN) at = nearest_tone(at, chord);
            *out = letter(at);
        }
    }
    /* A ultima frase repousa numa nota do ultimo acorde. */
    line[BR_STEPS - unit] = letter(nearest_tone(at > 6 ? 6 : at, chord_at(s, BR_STEPS - unit)));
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
static void lead_cells(const struct br_scene *s, struct groove_step *cells)
{
    char made[BR_STEPS];
    const char *line = songs[s->song].melody[s->part];
    unsigned unit = songs[s->song].unit;
    if (s->improvise) { improvise(s, made); line = made; }
    for (unsigned at = 0; at < BR_STEPS;) {
        char c = line[at];
        unsigned length = 1;
        if (c == '.' || c == '-') { ++at; continue; }
        while (at + length < BR_STEPS && line[at + length] == '-') ++length;
        unsigned degree = (unsigned)(c >= 'a' ? c - 'a' + 7 : c - '1');
        /* O primeiro tempo embala; os outros vem mais leves. */
        unsigned velocity = (at % unit ? 66U : 80U) + at * 5U % 7U;
        put(cells, at, length, br_scale_note(s, degree), velocity, 0);
        at += length;
    }
}
void br_cells(const struct br_scene *s, unsigned part, struct groove_step cells[GROOVE_STEPS])
{
    memset(cells, 0, GROOVE_STEPS * sizeof *cells);
    if (!((s->parts >> part) & 1U)) return;
    if (part == BR_LEAD) { lead_cells(s, cells); return; }
    const struct br_song *song = &songs[s->song];
    for (unsigned first = 0; first < BR_STEPS; first += song->unit) {
        unsigned chord = chord_at(s, first), root = chord_root(s, chord), shape = chords[chord].shape;
        if (part == BR_STRINGS) put(cells, first, song->unit, root, 70, shape + 1U);
        else if (part == BR_BASS) {
            /* Metade dos compassos descansa na quinta. */
            put(cells, first, song->unit, root - 12U + (song->unit == 6 && first % 12U ? 7U : 0U), 78, 0);
        } else {
            const uint8_t tones[6] = {0, 7, 12, shapes[shape][3], 19, 24};
            for (unsigned step = 0; step < song->unit; ++step) {
                unsigned tone = harps[song->harp][step];
                if (tone < 6) put(cells, first + step, 1, root + 12U + tones[tone],
                                  (step ? 52U : 66U) + (first + step * 3U) % 7U, 0);
            }
        }
    }
}

/* Timbres FM no formato DX7 (algoritmo 5: tres pares modulador -> portadora). */
struct br_pair { uint8_t level, ratio, detune, mod_level, mod_ratio, mod_decay, mod_body; };
static const struct br_patch {
    char name[11];
    uint8_t rate[4], body, sustain, mod_attack;
    struct br_pair pair[3];
    uint8_t feedback, lfo_rate, lfo_delay, vibrato, tremolo, tremolo_sense, vibrato_sense;
} patches[] = {
    /* Pente de aco: fundamental longa, um brilho em 6x que some logo. */
    {"CAIXINHA  ", {99, 34, 25, 32}, 86, 0, 99,
     {{96, 1, 6, 62, 6, 62, 30}, {82, 2, 8, 50, 3, 58, 30}, {66, 6, 7, 40, 1, 70, 0}},
     0, 20, 0, 0, 0, 0, 0},
    /* Flauta de madeira: quase uma senoide, sopro macio e vibrato tardio. */
    {"FLAUTA    ", {56, 48, 36, 48}, 96, 92, 62,
     {{97, 1, 7, 58, 1, 40, 84}, {74, 2, 8, 44, 1, 44, 80}, {56, 3, 6, 48, 1, 58, 60}},
     4, 32, 44, 8, 5, 1, 2},
    /* Lamela tocada com o polegar: estalo curto e corpo redondo. */
    {"KALIMBA   ", {99, 42, 30, 40}, 85, 0, 99,
     {{98, 1, 7, 66, 5, 74, 0}, {78, 1, 10, 58, 3, 66, 20}, {60, 3, 7, 40, 7, 78, 0}},
     1, 20, 0, 0, 0, 0, 0},
    /* Piano de feltro: martelo abafado e cauda calma. */
    {"PIANINHO  ", {94, 36, 24, 44}, 84, 0, 96,
     {{96, 1, 6, 70, 1, 34, 80}, {88, 1, 9, 62, 2, 42, 74}, {66, 2, 7, 56, 3, 60, 40}},
     1, 20, 0, 0, 0, 0, 0},
    /* Harpa ao fundo. */
    {"HARPA     ", {97, 42, 28, 42}, 78, 0, 99,
     {{95, 1, 5, 66, 1, 48, 76}, {84, 1, 9, 58, 3, 56, 50}, {62, 2, 7, 48, 5, 70, 20}},
     0, 20, 0, 0, 0, 0, 0},
    /* Cordas de nuvem, que respiram devagar. */
    {"CORDAS    ", {34, 40, 30, 34}, 94, 90, 40,
     {{90, 1, 4, 66, 1, 40, 90}, {88, 1, 10, 58, 2, 38, 86}, {70, 2, 8, 52, 1, 40, 84}},
     1, 14, 0, 5, 8, 1, 2},
    /* Contrabaixo no colo. */
    {"COLO      ", {80, 42, 28, 50}, 92, 76, 90,
     {{98, 1, 7, 62, 1, 42, 80}, {68, 2, 7, 50, 1, 50, 70}, {0, 1, 7, 0, 1, 60, 0}},
     0, 20, 0, 0, 0, 0, 0},
};
enum { PATCH_HARP = BR_VOICES, PATCH_STRINGS, PATCH_BASS };
void br_voice(unsigned voice, uint8_t p[156])
{
    const struct br_patch *q = &patches[voice];
    memset(p, 0, 156);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *v = p + 21 * op;              /* o operador 6 vem primeiro */
        const struct br_pair *pair = &q->pair[2U - op / 2U];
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

const char *groove_factory_name(unsigned index) { return index < BR_SONGS ? songs[index].name : NULL; }
int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= BR_SONGS) return GROOVE_PROJECT_INVALID;
    static const struct { uint8_t patch, volume, sends; } mix[BR_PARTS] = {
        {0, 124, 15 + 16 * 4}, {PATCH_HARP, 84, 13 + 16 * 2}, {PATCH_STRINGS, 80, 13}, {PATCH_BASS, 100, 2}};
    memset(p, 0, sizeof *p);
    memset(p->name, ' ', sizeof p->name);
    memcpy(p->name, songs[index].name, strlen(songs[index].name));
    p->tempo = (uint16_t)(songs[index].bpm / 2U);
    p->mute = (uint8_t)(255U << BR_PARTS);
    p->effects[0] = 74 + 5 * BR_REVERB; p->effects[1] = 133;
    p->effects[2] = 20 + 4 * BR_REVERB; p->effects[3] = 27 + 10 * BR_REVERB;
    groove_sequence_defaults(&p->sequence);
    memcpy(p->sequence.chord, shapes, sizeof shapes);
    groove_project_arp_defaults(p);
    const struct br_scene scene = {(uint8_t)index, 0, (1U << BR_PARTS) - 1U, 0, songs[index].voice, 0, 0};
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_preset *v = &p->preset[t];
        v->modified = 1; v->controls.envelope[2] = 100;
        v->sequence_pages = 3;               /* 48 passos */
        if (t < BR_PARTS) {
            v->type = GROOVE_DX7; v->volume = mix[t].volume;
            br_voice(t ? mix[t].patch : songs[index].voice, v->data); v->data[209] = mix[t].sends;
            br_cells(&scene, t, p->step[t]);
        } else {
            v->type = GROOVE_PSG; v->volume = 100; /* sem uso: motor mais leve */
            v->data[1] = 16; v->data[2] = 24; v->data[3] = 38;
        }
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
