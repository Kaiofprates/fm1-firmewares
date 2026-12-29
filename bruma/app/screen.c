/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRUMA, dezembro de 2026: a tela unica do firmware.
 *
 * Substitui todos os editores do FM1 Open por uma caixinha de ninar: cancoes,
 * cinco sons da natureza e um tempo para dormir. A cena anoitece junto com a
 * crianca. A fonte e a pintura por faixas vem da tela original do FM1 Open V14. */
#include "bruma.h"
#include "nature.h"
#include "art.h"
#include "fm1_engine_control.h"
#include <string.h>
/* Dedicatoria particular, opcional: tools/build-dedication.py. */
#if __has_include("dedicatoria.inc")
#include "dedicatoria.inc"
#define GOOD_NIGHT "BOA NOITE, " DEDICATED_TO
enum { COVER_MS = 5200 };
#else
#define GOOD_NIGHT "BOA NOITE"
enum { COVER_MS = 3200 };
#endif
/* Five columns per glyph, bit 0 at the top. Digits followed by uppercase. */
static const uint8_t font[36][5] = {
    {0x3e, 0x51, 0x49, 0x45, 0x3e}, {0, 0x42, 0x7f, 0x40, 0},       {0x42, 0x61, 0x51, 0x49, 0x46},
    {0x21, 0x41, 0x45, 0x4b, 0x31}, {0x18, 0x14, 0x12, 0x7f, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3c, 0x4a, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x06, 0x49, 0x49, 0x29, 0x1e}, {0x7e, 0x11, 0x11, 0x11, 0x7e}, {0x7f, 0x49, 0x49, 0x49, 0x36},
    {0x3e, 0x41, 0x41, 0x41, 0x22}, {0x7f, 0x41, 0x41, 0x22, 0x1c}, {0x7f, 0x49, 0x49, 0x49, 0x41},
    {0x7f, 0x09, 0x09, 0x09, 0x01}, {0x3e, 0x41, 0x49, 0x49, 0x7a}, {0x7f, 0x08, 0x08, 0x08, 0x7f},
    {0, 0x41, 0x7f, 0x41, 0},       {0x20, 0x40, 0x41, 0x3f, 0x01}, {0x7f, 0x08, 0x14, 0x22, 0x41},
    {0x7f, 0x40, 0x40, 0x40, 0x40}, {0x7f, 0x02, 0x0c, 0x02, 0x7f}, {0x7f, 0x04, 0x08, 0x10, 0x7f},
    {0x3e, 0x41, 0x41, 0x41, 0x3e}, {0x7f, 0x09, 0x09, 0x09, 0x06}, {0x3e, 0x41, 0x51, 0x21, 0x5e},
    {0x7f, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7f, 0x01, 0x01},
    {0x3f, 0x40, 0x40, 0x40, 0x3f}, {0x1f, 0x20, 0x40, 0x20, 0x1f}, {0x3f, 0x40, 0x38, 0x40, 0x3f},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}};
/* A cena inteira se recompoe a cada quadro, em faixas de 16 linhas (7.680 bytes):
 * o painel nunca mostra um fundo pela metade. */
enum { WIDTH = FM1_SCREEN_WIDTH, HEIGHT = FM1_SCREEN_HEIGHT, PAINT_ROWS = 16, PAINT_BANDS = HEIGHT / PAINT_ROWS };
_Static_assert(WIDTH * PAINT_ROWS <= FM1_SCREEN_DMA_PIXELS, "LCD band capacity");
static uint16_t paint_pixels[WIDTH * PAINT_ROWS];
static uint32_t paint_dirty;                     /* um bit por faixa a enviar */
static int paint_top;
static void fill(int x, int y, int w, int h, uint16_t color)
{
    int right = x + w > WIDTH ? WIDTH : x + w, end = y + h;
    if (x < 0) x = 0;
    if (y < paint_top) y = paint_top;
    if (end > paint_top + PAINT_ROWS) end = paint_top + PAINT_ROWS;
    for (; y < end; ++y)
        for (int col = x; col < right; ++col) paint_pixels[(y - paint_top) * WIDTH + col] = color;
}
static int root(int value)
{
    int r = 0;
    for (int b = 64; b; b >>= 1) if ((r + b) * (r + b) <= value) r += b;
    return r;
}
static void disc(int cx, int cy, int r, uint16_t color)
{
    int first = cy - r > paint_top ? cy - r : paint_top;
    for (int y = first; y <= cy + r && y < paint_top + PAINT_ROWS; ++y) {
        int half = root(r * r - (y - cy) * (y - cy));
        fill(cx - half, y, half * 2 + 1, 1, color);
    }
}
static const uint8_t punctuation[][6] = {
    {0x81,0x7c,4,0x78,4,0x78}, {0x82,0x7f,0x48,0x44,0x44,0x38}, {0x83,0,6,9,9,6}, /* m, b e grau das cifras */
    {45,8,8,8,8,8}, {47,0x60,0x18,6,1,0}, {43,8,8,0x3e,8,8},
    {35,0x14,0x7f,0x14,0x7f,0x14}, {37,0x63,0x13,8,0x64,0x63},
    {62,0x41,0x22,0x14,8,0}, {63,2,1,0x51,9,6},
    {33,0,0,0x5f,0,0}, {34,0,7,0,7,0}, {36,0x24,0x2a,0x7f,0x2a,0x12},
    {38,0x36,0x49,0x55,0x22,0x50}, {39,0,5,3,0,0}, {40,0,0x1c,0x22,0x41,0},
    {41,0,0x41,0x22,0x1c,0}, {42,0x14,8,0x3e,8,0x14}, {44,0,0x50,0x30,0,0},
    {46,0,0x60,0x60,0,0}, {58,0,0x36,0x36,0,0}, {59,0,0x56,0x36,0,0},
    {60,8,0x14,0x22,0x41,0}, {61,0x14,0x14,0x14,0x14,0x14},
    {64,0x32,0x49,0x79,0x41,0x3e}, {91,0,0x7f,0x41,0x41,0},
    {92,1,6,0x18,0x60,0}, {93,0,0x41,0x41,0x7f,0}, {94,4,2,1,2,4},
    {95,0x40,0x40,0x40,0x40,0x40}, {96,0,1,2,4,0}, {123,0,8,0x36,0x41,0},
    {124,0,0,0x7f,0,0}, {125,0,0x41,0x36,8,0}, {126,8,4,8,0x10,8}
};
static void text(int x, int y, const char *s, int scale, uint16_t color)
{
    if (y >= paint_top + PAINT_ROWS || y + 7 * scale <= paint_top) return;
    for (; *s; ++s, x += 6 * scale) {
        char letter = *s >= 'a' && *s <= 'z' ? (char)(*s - 'a' + 'A') : *s;
        const uint8_t *shape = NULL;
        if (*s >= '0' && *s <= '9') shape = font[*s - '0'];
        else if (letter >= 'A' && letter <= 'Z') shape = font[10 + letter - 'A'];
        else
            for (unsigned i = 0; i < sizeof punctuation / sizeof punctuation[0]; ++i)
                if ((uint8_t)*s == punctuation[i][0]) shape = punctuation[i] + 1;
        if (!shape) continue;
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
                if (shape[col] >> row & 1) fill(x + col * scale, y + row * scale, scale, scale, color);
    }
}
static int text_width(const char *s, int scale) { return (int)strlen(s) * 6 * scale - scale; }
static void centered(int y, const char *s, int scale, uint16_t color)
{ text((WIDTH - text_width(s, scale)) / 2, y, s, scale, color); }

enum { OCT_DOWN, OCT_UP, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC };
#define BUTTON(b) (1U << (b))
static const uint8_t white_keys[BR_KEYS] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* Um botao para cada som, na ordem NA_NOISE..NA_BELLS. */
static const uint8_t sound_button[NA_LAYERS] = {EDIT, FX, SCL, ENV, LFO};
static const char *const sound_name[NA_LAYERS] = {"RUIDO", "VENTO", "MATA", "AGUA", "SINOS"};

/* O arranjo: uma volta de 48 passos por trecho. */
enum { LEAD = 1U << BR_LEAD, HARP = 1U << BR_HARP, STRINGS = 1U << BR_STRINGS, BASS = 1U << BR_BASS,
       ALL = (1U << BR_PARTS) - 1U };
static const struct { uint8_t part, parts; } form[] = {
    {0, HARP | STRINGS}, {0, ALL}, {1, ALL}, {0, ALL}, {1, ALL}, {0, STRINGS | HARP | BASS}};
enum { FORMS = sizeof form / sizeof form[0], LAST = BR_STEPS - 1 };
enum { MINUTE = 60000, SKY_MAX = 256, WINK_MS = 1500 };
static const uint8_t sleep_minutes[] = {0, 15, 30, 45, 60, 90};

static struct {
    struct br_scene scene;
    uint8_t ready, art, form, repeat, armed, last_step, retry, own_voice;
    int8_t tempo, octave;                        /* desvios escolhidos no painel; BPM sempre par */
    uint8_t reverb, music, lead_note;
    uint32_t buttons, keys, blocked, leds, button_leds;
    uint8_t key_note[27];                        /* 255 = solta */
    uint8_t strum[4], strum_sent, strum_key;
    uint32_t strum_ms, boot_ms, notice_ms, restart_ms;
    const char *notice;
} br;
/* Natureza: o que esta ligado, o que PLAY religa e o volume de cada som. */
static struct {
    uint8_t on, memory, volume, level[NA_LAYERS];
    uint8_t held, turned;                        /* botao apertado; girou um knob junto */
} wild;
/* Hora de dormir: ao longo do tempo a musica desacelera, se despe e some. */
static struct {
    uint8_t choice, asleep, dark, dim;           /* dark: SAVE; dim: escuro agora */
    uint32_t total_ms, left_ms, tick_ms, played_ms;
    unsigned gone;                               /* 0..256 do tempo escolhido */
} night;
static struct groove_step cells[GROOVE_STEPS], lead[GROOVE_STEPS];
static struct groove_view view;

static int clamp(int value, int low, int high)
{ return value < low ? low : value > high ? high : value; }
static void say(const char *message)
{ br.notice = message; br.notice_ms = fm1_millis(); }
static void append(char *out, int value)
{
    char digits[6]; unsigned n = 0, v = (unsigned)(value < 0 ? -value : value);
    out += strlen(out);
    if (value < 0) *out++ = '-';
    do { digits[n++] = (char)('0' + v % 10U); v /= 10U; } while (v);
    while (n) *out++ = digits[--n];
    *out = 0;
}
static void say_value(const char *name, int value, const char *unit)
{
    static char message[32];
    strcpy(message, name); append(message, value); strcat(message, unit);
    say(message);
}
static int post(uint8_t command, uint8_t a, uint8_t b, unsigned bytes)
{
    const uint8_t message[3] = {command, a, b};
    if (!groove_midi_local(message, bytes)) return 1;
    br.retry = 1; /* Fila cheia: a proxima passada zera as notas presas. */
    return 0;
}

/* --- Musica -------------------------------------------------------------- */
static void write_scene(unsigned count)
{
    br.scene.part = form[br.form].part;
    br.scene.parts = form[br.form].parts;
    /* Perto do sono a cancao se despe: melodia, baixo e por fim a harpa. */
    if (night.gone > 190U || (night.gone > 140U && br.scene.part)) br.scene.parts &= (uint8_t)~LEAD;
    if (night.gone > 205U) br.scene.parts &= (uint8_t)~BASS;
    if (night.gone > 222U) br.scene.parts &= (uint8_t)~HARP;
    for (unsigned part = 0; part < BR_PARTS; ++part) {
        br_cells(&br.scene, part, cells);
        groove_sequence_replace(part, 0, cells, count);
        if (part == BR_LEAD) memcpy(lead, cells, sizeof lead);
    }
}
static int shown_bpm(void) { return (int)br_bpm(br.scene.song) + br.tempo; }
static void set_tempo(void)
{
    int bpm = shown_bpm(), late = clamp((int)night.gone - 64, 0, 128);
    if (bpm > 60) bpm -= (bpm - 60) * late / 128;
    groove_tempo_edit(bpm / 2 - (int)groove_tempo_saved());
}
static void release_strum(void)
{
    for (unsigned i = 0; i < br.strum_sent; ++i) (void)post(0x80U + BR_HARP, br.strum[i], 0, 3);
    br.strum_sent = 0; br.strum_key = 255;
}
static void release_keys(void)
{
    for (unsigned key = 0; key < 27; ++key)
        if (br.key_note[key] != 255) {
            (void)post(0x80, br.key_note[key], 0, 3);
            br.key_note[key] = 255;
        }
    release_strum();
    br.blocked = br.keys;
}
static void set_voice(unsigned voice)
{
    static uint8_t patch[156];
    if (voice == br.scene.voice) return;
    br_voice(voice, patch);
    if (!groove_fm_import(BR_LEAD, patch)) br.scene.voice = (uint8_t)voice;
}
/* Cada cancao traz o seu timbre, ate alguem escolher outro. */
static void enter_song(int song)
{
    br.scene.song = (uint8_t)((song + BR_SONGS) % BR_SONGS);
    br.tempo = 0;
    if (!br.own_voice) set_voice(br_song_voice(br.scene.song));
}
static void set_song(int song, unsigned first)
{
    release_keys();
    enter_song(song);
    br.form = (uint8_t)first;
    br.armed = 0; br.last_step = 0;
    write_scene(BR_STEPS);
    set_tempo();
}
static void next_form(void)
{
    if (++br.form < FORMS) return;
    br.form = 1;
    if (br.repeat) return;
    enter_song(br.scene.song + 1);
    br.form = 0;
}
/* O trecho seguinte entra durante o ultimo passo da volta, antes que o
 * sequenciador leia o passo zero; o ultimo passo e trocado logo depois. */
static void conduct(void)
{
    if (!view.playing) return;
    /* Logo apos um recomeco o motor ainda pode informar a posicao antiga. */
    if (fm1_millis() - br.restart_ms < 60U) return;
    unsigned step = view.play_step;
    if (step == LAST && !br.armed) {
        next_form();
        write_scene(LAST);
        br.armed = 1;
    } else if (step < br.last_step) {
        if (!br.armed) next_form();
        write_scene(BR_STEPS);
        set_tempo();
        br.armed = 0;
    }
    br.last_step = (uint8_t)step;
}
static void rewind_song(void)
{
    br.armed = 0; br.last_step = 0;
    br.restart_ms = fm1_millis();
    (void)post(0xfa, 0, 0, 1);
}
static void set_reverb(int delta)
{
    int before = br.reverb;
    br.reverb = (uint8_t)clamp(before + delta, 0, 10);
    int change = br.reverb - before;
    groove_effects_edit(0, change * 5);          /* sustentacao */
    groove_effects_edit(2, change * 4);          /* repeticoes do eco */
    groove_effects_edit(3, change * 10);         /* volume do ambiente */
}
/* PLAY acorda e adormece tudo junto: a cancao e a natureza que a acompanha. */
static void play_or_stop(void)
{
    if (view.playing) {
        (void)post(0xfc, 0, 0, 1);
        wild.memory = wild.on; wild.on = 0;
        return;
    }
    if (!wild.on) wild.on = wild.memory;
    br.form = 0;
    write_scene(BR_STEPS);
    set_tempo();
    rewind_song();
}
static void defaults(void)
{
    static const uint8_t level[NA_LAYERS] = {5, 6, 6, 6, 6};
    memset(&br.scene, 0, sizeof br.scene);
    memset(&night, 0, sizeof night);
    memset(&wild, 0, sizeof wild);
    memcpy(wild.level, level, sizeof level);
    wild.volume = 7; wild.held = 255;
    wild.memory = 1U << NA_WIND | 1U << NA_FOREST;
    br.reverb = BR_REVERB; br.music = 7;
    br.octave = 0; br.repeat = 0; br.own_voice = 0;
    night.tick_ms = fm1_millis();
}
static int load(void)
{
    int result = groove_factory_load(br.scene.song);
    if (result) return result;
    br.scene.voice = (uint8_t)br_song_voice(br.scene.song);
    set_song(br.scene.song, 0);
    br.ready = 1;
    return 0;
}

/* --- Hora de dormir ------------------------------------------------------ */
static unsigned minutes_left(void) { return (night.left_ms + MINUTE - 1U) / MINUTE; }
static void timer_next(void)
{
    static char message[20];
    night.choice = (uint8_t)((night.choice + 1U) % sizeof sleep_minutes);
    night.total_ms = night.left_ms = sleep_minutes[night.choice] * (uint32_t)MINUTE;
    night.gone = 0;
    if (!night.choice) { say("SEM HORA PARA DORMIR"); return; }
    strcpy(message, "DORMIR EM "); append(message, sleep_minutes[night.choice]); strcat(message, " MIN");
    say(message);
}
static void fall_asleep(void)
{
    if (view.playing) (void)post(0xfc, 0, 0, 1);
    if (wild.on) wild.memory = wild.on;
    wild.on = 0;
    night.choice = 0; night.total_ms = night.left_ms = 0; night.gone = 0;
    night.asleep = 1;
}
static void night_poll(uint32_t now)
{
    uint32_t passed = now - night.tick_ms;
    night.tick_ms = now;
    if ((view.playing || wild.on) && night.played_ms < 60U * MINUTE) night.played_ms += passed;
    if (night.total_ms) {
        if (passed >= night.left_ms) fall_asleep();
        else {
            night.left_ms -= passed;
            night.gone = (night.total_ms - night.left_ms) / (night.total_ms / 256U);
            if (night.gone > 255U) night.gone = 255U;
        }
    }
    /* A musica some antes; a natureza fica mais um pouco e sai por ultimo. */
    unsigned song = night.asleep ? 0 : (unsigned)clamp((245 - (int)night.gone) * 4, 0, 256);
    unsigned wind = (unsigned)clamp((256 - (int)night.gone) * 12, 0, 256);
    nature.music = (uint16_t)(br.music * br.music * 327U * song / 256U);
    for (unsigned i = 0; i < NA_LAYERS; ++i)
        nature.level[i] = (uint16_t)((wild.on >> i & 1U) * wild.level[i] * wild.volume * 327U * wind / 256U);
    nature.tonic = (uint8_t)(br_tonic(&br.scene) % 12U);
}

/* --- Painel -------------------------------------------------------------- */
/* Pose por alguns segundos depois de um gesto. */
static struct { uint8_t pose, on; uint32_t until; } moment;
static void act(unsigned pose, uint32_t now) { moment.pose = (uint8_t)pose; moment.on = 1; moment.until = now + 6000U; }

static void play_keys(uint32_t keys, uint32_t now)
{
    uint32_t pressed = keys & ~br.keys;
    for (unsigned key = 0; key < 27; ++key)
        if (br.key_note[key] != 255 && !(keys & (1U << key))) {
            (void)post(0x80, br.key_note[key], 0, 3);
            br.key_note[key] = 255;
        }
    if (br.strum_key != 255 && !(keys & (1U << br.strum_key))) release_strum();
    br.blocked &= keys;
    pressed &= ~br.blocked;
    for (unsigned i = 0; i < BR_KEYS; ++i)
        if (pressed & (1U << white_keys[i])) {
            unsigned note = (unsigned)((int)br_scale_note(&br.scene, i) + br.octave * 12);
            if (note <= 127 && post(0x90, (uint8_t)note, 84, 3)) br.key_note[white_keys[i]] = (uint8_t)note;
        }
    for (unsigned i = 0; i < 11; ++i)
        if (pressed & (1U << black_keys[i])) {
            release_strum();
            br_strum(&br.scene, i, br.strum);
            br.strum_key = black_keys[i]; br.strum_ms = now;
        }
    /* A mao passa pela harpa: 45 ms entre uma corda e outra. */
    if (br.strum_key != 255)
        while (br.strum_sent < 4U && now - br.strum_ms >= br.strum_sent * 45U)
            if (!post(0x90U + BR_HARP, br.strum[br.strum_sent++], 74, 3)) break;
}
/* Toque liga e desliga o som; apertado, qualquer knob muda o volume dele. */
static void wild_poll(struct fm1_controls *c, uint32_t now)
{
    static const uint8_t pose[NA_LAYERS] = {ART_HUG, ART_TWIRL, ART_PEEK, ART_BUBBLE, ART_STAR};
    static char message[20];
    for (unsigned i = 0; wild.held == 255 && i < NA_LAYERS; ++i)
        if (c->buttons & ~br.buttons & BUTTON(sound_button[i])) { wild.held = (uint8_t)i; wild.turned = 0; }
    if (wild.held == 255) return;
    unsigned i = wild.held;
    if (c->buttons & BUTTON(sound_button[i])) {
        int turn = 0;
        for (unsigned k = 0; k < 7; ++k) { turn += c->encoders[k]; c->encoders[k] = 0; }
        if (!turn) return;
        wild.turned = 1; wild.on |= (uint8_t)(1U << i);
        wild.level[i] = (uint8_t)clamp(wild.level[i] + turn, 1, 10);
        strcpy(message, sound_name[i]); strcat(message, " "); append(message, wild.level[i] * 10); strcat(message, "%");
        say(message);
        return;
    }
    wild.held = 255;
    if (wild.turned) return;
    wild.on ^= (uint8_t)(1U << i);
    if (wild.on >> i & 1U) act(pose[i], now);
    strcpy(message, sound_name[i]); strcat(message, wild.on >> i & 1U ? " VEM" : " VAI");
    say(message);
}
static void controls(struct fm1_controls *c, uint32_t now)
{
    uint32_t pressed = c->buttons & ~br.buttons;
    br.buttons = c->buttons;
    if (br.retry && post(0xff, 0, 0, 1)) {
        br.retry = 0; br.strum_sent = 0; br.strum_key = 255;
        memset(br.key_note, 255, sizeof br.key_note);
        br.blocked = c->keys;
    }
    if ((c->buttons & (BUTTON(HOME) | BUTTON(PLAY))) == (BUTTON(HOME) | BUTTON(PLAY)) && pressed) {
        /* Recomeco completo: silencia tudo e repoe timbres e mixagem. */
        release_keys();
        (void)post(0xff, 0, 0, 1);
        if (view.playing) (void)post(0xfc, 0, 0, 1);
        defaults();
        br.ready = 0; br.keys = c->keys; br.blocked = c->keys;
        say("TUDO DE NOVO");
        return;
    }
    int turn = c->encoders[0] + c->encoders[6];
    if (turn) {
        set_song((int)br.scene.song + (turn > 0 ? 1 : -1), view.playing);
        /* Tocando, a cancao nova comeca do primeiro compasso da parte A. */
        if (view.playing) rewind_song();
    }
    if (c->encoders[1]) {
        release_keys();
        br.scene.shift = (int8_t)clamp(br.scene.shift + c->encoders[1], -6, 6);
        write_scene(BR_STEPS);
        say_value("TOM ", br.scene.shift, "");
    }
    if (c->encoders[2]) {
        br.music = (uint8_t)clamp(br.music + c->encoders[2], 0, 10);
        if (br.music) say_value("MUSICA ", br.music * 10, "%"); else say("SO A NATUREZA");
    }
    if (c->encoders[3]) {
        wild.volume = (uint8_t)clamp(wild.volume + c->encoders[3], 0, 10);
        say_value("NATUREZA ", wild.volume * 10, "%");
    }
    if (c->encoders[4]) { set_reverb(c->encoders[4]); say_value("AMBIENTE ", br.reverb * 10, "%"); }
    if (c->encoders[5]) {
        br.tempo = (int8_t)clamp(br.tempo + c->encoders[5] * 2, 60 - (int)br_bpm(br.scene.song), 30);
        set_tempo();
        say_value("", shown_bpm(), " BPM");
    }
    if (pressed & BUTTON(ARP)) {
        ++br.scene.seed; br.scene.improvise = 1;
        write_scene(BR_STEPS);
        say("MELODIA INVENTADA");
    } else if ((pressed & BUTTON(HOME)) && br.scene.improvise) {
        br.scene.improvise = 0;
        write_scene(BR_STEPS);
        say("MELODIA DA CANCAO");
    }
    if (pressed & BUTTON(GLO)) {
        release_keys();
        br.own_voice = 1;
        set_voice((br.scene.voice + 1U) % BR_VOICES);
        write_scene(BR_STEPS);                   /* a caixinha soa uma oitava acima */
        say(br_voice_name(br.scene.voice));
    }
    if (pressed & BUTTON(OCT_DOWN)) br.octave = (int8_t)clamp(br.octave - 1, -1, 1);
    if (pressed & BUTTON(OCT_UP)) br.octave = (int8_t)clamp(br.octave + 1, -1, 1);
    if (pressed & BUTTON(SEQ)) {
        br.repeat ^= 1U;
        say(br.repeat ? "SO ESTA CANCAO" : "UMA CANCAO APOS A OUTRA");
    }
    if (pressed & BUTTON(REC)) timer_next();
    if (pressed & BUTTON(SAVE)) night.dark ^= 1U;
    if (pressed & BUTTON(PLAY)) play_or_stop();
    play_keys(c->keys, now);
    br.keys = c->keys;
}
static void leds(void)
{
    uint32_t bits = 0, changed;
    if (!night.dim) {
        if (br.strum_key != 255) bits |= 1U << br.strum_key;
        for (unsigned i = 0; i < 27; ++i) if (br.key_note[i] != 255) bits |= 1U << i;
        /* As teclas mostram a melodia: da para aprender olhando. */
        if (br.lead_note)
            for (unsigned i = 0; i < BR_KEYS; ++i)
                if ((int)br_scale_note(&br.scene, i) + br.octave * 12 == br.lead_note) bits |= 1U << white_keys[i];
    }
    changed = bits ^ br.leds;
    for (unsigned key = 0; key < 27; ++key)
        if (changed & (1U << key)) fm1_led_set(key + 14, (bits >> key) & 1U);
    br.leds = bits;
    bits = 0;
    if (!night.dim) {
        bits = (view.playing ? BUTTON(PLAY) : 0) | (br.repeat ? BUTTON(SEQ) : 0) |
               (br.scene.improvise ? BUTTON(ARP) : 0) | (night.choice ? BUTTON(REC) : 0) |
               (br.octave < 0 ? BUTTON(OCT_DOWN) : br.octave > 0 ? BUTTON(OCT_UP) : 0);
        for (unsigned i = 0; i < NA_LAYERS; ++i)
            if ((wild.on >> i) & 1U) bits |= BUTTON(sound_button[i]);
    }
    changed = bits ^ br.button_leds;
    for (unsigned key = 0; key < 14; ++key)
        if (changed & (1U << key)) fm1_led_set(key, (bits >> key) & 1U);
    br.button_leds = bits;
}

/* --- Ceu ----------------------------------------------------------------- */
/* Tres horas do dia: tarde, crepusculo e noite. */
enum { TOP, BOTTOM, FAR, NEAR, INK, FAINT, ACCENT, FALL, SHINE, TINT, COLORS };
static const uint8_t hours[COLORS][3][3] = {
    {{250, 224, 168}, {186, 150, 190}, {18, 22, 56}},     /* ceu, no alto */
    {{253, 206, 168}, {248, 180, 150}, {62, 58, 104}},    /* ceu, no horizonte */
    {{254, 236, 206}, {238, 196, 192}, {58, 58, 104}},    /* nuvens distantes */
    {{255, 247, 230}, {250, 220, 208}, {86, 86, 134}},    /* chao de nuvem */
    {{120, 66, 44}, {92, 46, 66}, {240, 226, 200}},       /* letras */
    {{180, 146, 122}, {156, 104, 116}, {152, 150, 188}},  /* letras apagadas */
    {{206, 96, 52}, {186, 66, 62}, {250, 196, 116}},      /* destaque */
    {{196, 222, 226}, {196, 190, 222}, {110, 124, 178}},  /* agua */
    {{255, 252, 240}, {255, 232, 214}, {206, 208, 236}},  /* brilhos */
    {{255, 255, 255}, {250, 232, 236}, {158, 156, 196}}}; /* luz sobre a Bruma */
static struct {
    uint8_t rgb[COLORS][3];
    uint16_t color[COLORS], letter[2][COLORS], pose[16];   /* letter: no ceu, no chao */
    int hour, made;                              /* 0 tarde, 128 crepusculo, 256 noite */
} sky;
static uint16_t pack(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
static void sky_mix(void)
{
    int key = sky.hour * 2 + night.dim;
    if (sky.made == key) return;
    sky.made = key;
    int half = sky.hour >= 128, share = sky.hour - half * 128;
    for (unsigned i = 0; i < COLORS; ++i) {
        for (unsigned k = 0; k < 3; ++k)
            sky.rgb[i][k] = (uint8_t)(hours[i][half][k] + (hours[i][half + 1][k] - hours[i][half][k]) * share / 128);
        sky.color[i] = pack(sky.rgb[i][0], sky.rgb[i][1], sky.rgb[i][2]);
        /* Letra nao desbota: troca de escura para clara de uma vez, no ceu
         * antes do que no chao, que escurece depois. */
        for (unsigned ground = 0; ground < 2; ++ground) {
            const uint8_t *c = hours[i][sky.hour >= (ground ? 196 : 160) ? 2 : sky.hour >= 64];
            sky.letter[ground][i] = pack(c[0], c[1], c[2]);
        }
    }
    const uint8_t *tint = sky.rgb[TINT];
    for (unsigned i = 0; i < 16; ++i) {
        const uint8_t *c = art_colors[i];
        /* No escuro do quarto a tela quase nao ilumina. */
        sky.pose[i] = night.dim ? pack(c[0] * 44 / 255, c[1] * 34 / 255, c[2] * 34 / 255) :
                      pack(c[0] * tint[0] / 255, c[1] * tint[1] / 255, c[2] * tint[2] / 255);
    }
}

/* --- A Bruma ------------------------------------------------------------- */
enum { FADE = 16, NOTES = 5, FLOOR = 203, FRAME_MS = 90 };
static struct {
    uint8_t now, next, asked, mix, cover, leaving;
    uint32_t tick, tick_ms, touched_ms, pose_ms;
    struct { uint8_t age, shape; int8_t side; } note[NOTES];
    uint8_t notes, last_note;
} pet;

static unsigned pet_wants(uint32_t now)
{
    static const uint8_t awake[6] = {ART_LOOK, ART_TEA, ART_HUG, ART_LOOK, ART_PEEK, ART_BUBBLE};
    static const uint8_t calm[4] = {ART_LOUNGE, ART_LOOK, ART_HUG, ART_LOUNGE};
    uint32_t idle = now - pet.touched_ms;
    if (night.dim || night.asleep || night.gone > 214U) return ART_SLEEP;
    if (br.strum_key != 255) return ART_STAR;
    if (br.keys) return ART_FLUTE;
    if (moment.on && (int32_t)(moment.until - now) > 0) return moment.pose;
    moment.on = 0;
    if (night.gone > 176U) return ART_YAWN;
    if (view.playing) {
        if (!(br.scene.parts & LEAD)) return sky.hour > 200 && !night.total_ms ? ART_SLEEP : ART_LOUNGE;
        if (!br.scene.part) return ART_FLUTE;
        return sky.hour > 160 ? ART_HUG : ART_DANCE;
    }
    if (wild.on) return calm[now / 14000U % 4U];
    if (now - br.boot_ms < COVER_MS + 5000U) return ART_WAVE;
    if (idle > 180000U) return ART_SLEEP;
    return awake[idle / 11000U % 6U];
}
static void pet_move(uint32_t now)
{
    ++pet.tick;
    int target = night.total_ms ? (int)night.gone * 3 / 2 : (int)(night.played_ms / 2900U);
    if (night.asleep) target = SKY_MAX;
    target = target > SKY_MAX ? SKY_MAX : target;
    sky.hour += clamp(target - sky.hour, -4, 2);
    nature.night = (uint8_t)clamp((sky.hour - 90) * 2, 0, 255);
    if (pet.cover) {
        /* A capa surge devagar e se desfaz em nuvem. */
        if (pet.leaving) { if (pet.cover) --pet.cover; if (!pet.cover) art_cover_free(); }
        else if (art_cover() && pet.cover <= FADE) ++pet.cover;
        if (now - br.boot_ms >= COVER_MS && art_cover()) pet.leaving = 1;
    }
    for (unsigned i = 0; i < NOTES; ++i) if (pet.note[i].age && ++pet.note[i].age > 40) pet.note[i].age = 0;
    unsigned sounding = br.lead_note;
    if (!sounding) for (unsigned i = 0; i < 27; ++i) if (br.key_note[i] != 255) sounding = br.key_note[i];
    if (sounding && sounding != pet.last_note) {
        unsigned i = pet.notes++ % NOTES;
        pet.note[i].age = 1; pet.note[i].shape = pet.notes & 1U; pet.note[i].side = (int8_t)(pet.notes % 3U) - 1;
    }
    pet.last_note = (uint8_t)sounding;
    /* Pose nova: descomprime atras da cena, depois se dissolve na antiga. */
    if (art_poll()) return;
    if (art_next()) {
        if (pet.mix < FADE) { pet.mix += 2; return; }
        art_swap(); pet.now = pet.asked; pet.mix = 0; pet.pose_ms = now;
        return;
    }
    if (art_now() && now - pet.pose_ms < WINK_MS) return;
    unsigned want = pet_wants(now);
    if (!art_now() || want != pet.now) { pet.asked = (uint8_t)want; art_request(want); }
}
static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static void draw_pose(const uint8_t *pose, int x, int y, unsigned flip, unsigned from, unsigned to)
{
    if (!pose) return;
    for (int row = paint_top; row < paint_top + PAINT_ROWS; ++row) {
        if (row < y || row >= y + ART_SIZE) continue;
        uint16_t *line = paint_pixels + (row - paint_top) * WIDTH + x;
        for (unsigned col = 0; col < ART_SIZE; ++col) {
            unsigned grain = bayer[row & 3][col & 3U];
            if (grain < from || grain >= to) continue;
            unsigned at = (unsigned)(row - y) * ART_SIZE + (flip ? ART_SIZE - 1U - col : col);
            unsigned value = pose[at / 2U] >> (at & 1U ? 4 : 0) & 15U;
            if (value) line[col] = sky.pose[value];
        }
    }
}
static void draw_bruma(void)
{
    static const int8_t sway[16] = {0, 0, 1, 1, 2, 2, 2, 1, 1, 0, 0, -1, -1, -1, -1, 0};
    int x = (WIDTH - ART_SIZE) / 2, y = FLOOR - ART_SIZE + sway[pet.tick / 2U & 15U];
    unsigned beat = view.playing ? view.play_step / 6U & 1U : 0;
    draw_pose(art_now(), x, y, pet.now == ART_DANCE && beat, pet.mix, FADE);
    if (pet.mix) draw_pose(art_next(), x, y, pet.asked == ART_DANCE && beat, 0, pet.mix);
}
/* Colcheia solta ou duas ligadas, 9x10. */
static void draw_note(int x, int y, unsigned pair, uint16_t color)
{
    fill(x, y + 7, 4, 3, color); fill(x + 3, y, 1, 8, color);
    if (pair) { fill(x + 3, y, 7, 2, color); fill(x + 9, y, 1, 8, color); fill(x + 6, y + 7, 4, 3, color); }
    else { fill(x + 4, y + 1, 2, 1, color); fill(x + 5, y + 2, 1, 3, color); }
}
static int wrap(uint32_t value, unsigned range) { return (int)(value % range); }

static void draw_sky(void)
{
    for (int y = paint_top; y < paint_top + PAINT_ROWS; ++y) {
        const uint8_t *a = sky.rgb[TOP], *b = sky.rgb[BOTTOM];
        int c[3];
        for (unsigned k = 0; k < 3; ++k) c[k] = (a[k] * (239 - y) + b[k] * y) * 8 / 239;
        /* Reticula de duas cores: o degrade nao faz degraus em RGB565. */
        uint16_t pair[2];
        for (unsigned d = 0; d < 2; ++d) {
            int add = ((unsigned)y + d) & 1U ? 40 : 8;
            int r = (c[0] + add) >> 3, g = (c[1] + add / 2) >> 3, l = (c[2] + add) >> 3;
            pair[d] = pack(r > 255 ? 255 : r, g > 255 ? 255 : g, l > 255 ? 255 : l);
        }
        uint16_t *line = paint_pixels + (y - paint_top) * WIDTH;
        for (unsigned x = 0; x < WIDTH; ++x) line[x] = pair[x & 1U];
    }
    /* Estrelas acendem uma a uma. */
    int stars = clamp((sky.hour - 130) / 4, 0, 30);
    for (int i = 0; i < stars; ++i) {
        unsigned seed = (unsigned)i * 7919U + 13U;
        int x = (int)(seed * 31U % 236U), y = 42 + (int)(seed * 17U % 118U), big = !(i % 5);
        if ((pet.tick / 4U + seed) % 11U == 0) continue;
        fill(x, y, 1 + big, 1 + big, sky.color[SHINE]);
    }
    if (sky.hour < 150) disc(202, 62 + sky.hour, 17, sky.color[SHINE]);
    else {
        /* Lua crescente: cada linha perde o que o disco de sombra cobre. */
        int cy = 74 - clamp(sky.hour - 150, 0, 90) / 6;
        for (int y = paint_top; y < paint_top + PAINT_ROWS; ++y) {
            int d = y - cy;
            if (d < -15 || d > 15) continue;
            int half = root(225 - d * d), left = 204 - half, right = 204 + half;
            int e = d + 4, cover = 196 - e * e > 0 ? 211 - root(196 - e * e) : 999;
            fill(left, y, (cover < right ? cover : right) - left, 1, pack(250, 236, 196));
        }
    }
}
static void puff(int x, int y, int size, uint16_t color)
{
    disc(x, y, size, color); disc(x + size * 5 / 4, y - size / 3, size * 5 / 4, color);
    disc(x + size * 11 / 4, y + size / 6, size, color); disc(x + size * 15 / 4, y + size / 3, size * 2 / 3, color);
    fill(x, y, size * 4, size, color);
}
/* Cada som ligado aparece na paisagem. */
static void draw_wild(void)
{
    uint32_t t = pet.tick;
    if (wild.on >> NA_WATER & 1U) {
        /* A cachoeira desce de uma nuvem parada. */
        fill(8, 92, 34, 120, sky.color[FALL]);
        for (unsigned i = 0; i < 14; ++i) {
            int x = 9 + (int)(i * 11U % 32U), y = 92 + wrap(t * (5U + i % 3U) + i * 29U, 112);
            fill(x, y, 1 + (int)(i & 1U), 14, sky.color[SHINE]);
        }
        puff(2, 90, 11, sky.color[NEAR]);
        disc(8, 204, 9 + (int)(t / 3U & 1U), sky.color[NEAR]); disc(25, 206, 11, sky.color[NEAR]);
        disc(42, 205, 8 + (int)(t / 4U & 1U), sky.color[NEAR]);
    }
    if (wild.on >> NA_BELLS & 1U) {
        /* Sinos de vento pendurados na borda da tela. */
        int swing = (int)(nature_gust() / 90U) + 1;
        fill(204, 98, 30, 3, sky.letter[0][INK]); fill(218, 84, 1, 14, sky.letter[0][INK]);
        for (int i = 0; i < 4; ++i) {
            static const int8_t arc[8] = {0, 1, 1, 1, 0, -1, -1, -1};
            int x = 206 + i * 8 + arc[(t / 2U + (unsigned)i * 3U) & 7U] * swing / 2;
            fill(207 + i * 8, 101, 1, 7, sky.letter[0][INK]);
            fill(x, 108, 3, 24 - i * 4, sky.letter[0][ACCENT]); fill(x, 108, 1, 24 - i * 4, sky.color[SHINE]);
        }
    }
    if (wild.on >> NA_WIND & 1U)
        for (unsigned i = 0; i < 4; ++i) {
            /* Fios de vento que ondulam e enrolam. */
            static const int8_t wave[16] = {0, 1, 2, 3, 3, 3, 2, 1, 0, -1, -2, -3, -3, -3, -2, -1};
            int x = wrap(t * (3U + i % 2U) + i * 83U, 330) - 80, y = 52 + (int)(i * 37U % 120U);
            for (int k = 0; k < 60; k += 2) fill(x + k, y + wave[(unsigned)(k / 4 + (int)i * 5) & 15U], 2, k > 14 && k < 46 ? 2 : 1, sky.color[SHINE]);
        }
    if (wild.on >> NA_FOREST & 1U) {
        if (sky.hour < 170)
            for (unsigned i = 0; i < 6; ++i) {
                int fall = wrap(t + i * 31U, 170), x = wrap(i * 47U + t * 2U + (uint32_t)(fall / 9 % 3) * 3U, 250) - 6;
                uint16_t leaf = i & 1U ? pack(150, 172, 104) : pack(206, 158, 84);
                fill(x, 40 + fall, 5, 2, leaf); fill(x + 1, 39 + fall + (int)(t / 3U + i & 1U) * 3, 3, 1, leaf);
            }
        if (sky.hour < 128)
            for (unsigned i = 0; i < 3; ++i) {
                int x = 250 - wrap(t + i * 13U, 270), y = 50 + (int)i * 7, up = (int)(t / 3U + i) & 1;
                fill(x, y - up, 3, 1, sky.color[INK]); fill(x + 3, y + 1, 2, 1, sky.color[INK]); fill(x + 5, y - up, 3, 1, sky.color[INK]);
            }
        else
            for (unsigned i = 0; i < 8; ++i) {
                /* Vaga-lumes. */
                if ((t / 5U + i * 3U) % 7U > 3U) continue;
                int x = 20 + (int)(i * 61U % 200U) + wrap(t / 3U + i, 9), y = 110 + (int)(i * 43U % 84U) - wrap(t / 4U + i * 2U, 7);
                fill(x - 1, y, 4, 2, pack(188, 176, 92)); fill(x, y - 1, 2, 4, pack(250, 236, 140));
            }
    }
    if (wild.on >> NA_NOISE & 1U)
        for (unsigned i = 0; i < 26; ++i) {
            /* Chuvisco bem fino. */
            int y = 38 + wrap(t * 4U + i * 41U, 164), x = wrap(i * 67U + t, WIDTH);
            fill(x, y, 1, 3, sky.color[SHINE]);
        }
}
static void draw_scene(void)
{
    char line[32];
    uint32_t t = pet.tick;
    draw_sky();
    puff(wrap(t / 5U, 330) - 60, 62, 12, sky.color[FAR]);
    puff(wrap(t / 7U + 190U, 330) - 60, 118, 15, sky.color[FAR]);
    for (int i = 0; i < 7; ++i) disc(i * 44 - wrap(t / 8U, 44), 206, 24 + i * 5 % 9, sky.color[FAR]);
    draw_wild();
    draw_bruma();
    for (unsigned i = 0; i < NOTES; ++i) {
        int age = pet.note[i].age;
        if (age) draw_note(146 + age + pet.note[i].side * 14 + (age / 5 & 1) * 2, 116 - age * 2, pet.note[i].shape,
                           age > 30 ? sky.color[FAR] : sky.letter[0][INK]);
    }
    /* Chao de nuvem, com os sons escritos nele. */
    for (int i = 0; i < 8; ++i) disc(i * 38 - 10 + wrap(t / 10U, 38) - 19, 217, 17 + i * 3 % 5, sky.color[NEAR]);
    fill(0, 214, WIDTH, 26, sky.color[NEAR]);
    centered(9, br_name(br.scene.song), 2, sky.letter[0][INK]);
    if (night.total_ms) { strcpy(line, "DORMIR EM "); append(line, (int)minutes_left()); strcat(line, " MIN"); }
    else {
        strcpy(line, br_voice_name(br.scene.voice)); strcat(line, "  "); append(line, shown_bpm()); strcat(line, " BPM");
    }
    centered(29, line, 1, sky.letter[0][night.total_ms ? ACCENT : INK]);
    for (unsigned i = 0; i < NA_LAYERS; ++i) {
        unsigned on = wild.on >> i & 1U;
        int middle = 24 + (int)i * 48;
        text(middle - text_width(sound_name[i], 1) / 2, 211, sound_name[i], 1, sky.letter[1][on ? ACCENT : FAINT]);
        if (on) fill(middle - 15, 220, wild.level[i] * 3, 2, sky.letter[1][ACCENT]);
    }
    centered(228, br.notice ? br.notice : night.asleep ? GOOD_NIGHT :
             view.playing ? night.total_ms ? "SAVE APAGA A TELA" : "REC: HORA DE DORMIR" :
             "PLAY COMECA A CANCAO", 1, sky.letter[1][br.notice ? ACCENT : INK]);
}
#ifdef DEDICATED_TO
/* A assinatura surge e some junto com a capa, em tinta marrom. */
static void draw_sign(unsigned level)
{
    const uint8_t *ink = art_cover_colors[0];
    int left = (WIDTH - SIGN_W) / 2, top = 234 - SIGN_H;
    for (int y = paint_top > top ? paint_top : top; y < paint_top + PAINT_ROWS && y < top + SIGN_H; ++y)
        for (int x = 0; x < SIGN_W; ++x) {
            int at = (y - top) * SIGN_W + x, a = (sign[at / 2] >> (at & 1 ? 4 : 0) & 15) * (int)level;
            if (!a) continue;
            uint16_t *p = &paint_pixels[(y - paint_top) * WIDTH + left + x];
            int r = *p >> 11 << 3, g = (*p >> 5 & 63) << 2, b = (*p & 31) << 3;
            *p = pack(r + (ink[0] * 2 / 3 - r) * a / 240, g + (ink[1] * 2 / 3 - g) * a / 240, b + (ink[2] * 2 / 3 - b) * a / 240);
        }
}
#endif
static void draw_cover(unsigned level)
{
    const uint8_t *cover = art_cover();
    static uint16_t color[16];
    if (!color[0]) for (unsigned i = 0; i < 16; ++i) color[i] = pack(art_cover_colors[i][0], art_cover_colors[i][1], art_cover_colors[i][2]);
    if (!pet.leaving) fill(0, paint_top, WIDTH, PAINT_ROWS, color[11]);
    if (!cover) return;
    for (int row = paint_top; row < paint_top + PAINT_ROWS; ++row)
        for (unsigned col = 0; col < WIDTH; ++col) {
            if (bayer[row & 3][col & 3U] >= level) continue;
            unsigned at = (unsigned)row * WIDTH + col;
            paint_pixels[(unsigned)(row - paint_top) * WIDTH + col] = color[cover[at / 2U] >> (at & 1U ? 4 : 0) & 15U];
        }
#ifdef DEDICATED_TO
    draw_sign(level);
#endif
    if (pet.leaving && level < 8U) return;
    centered(14, "BRUMA", 4, color[0]);
#ifndef DEDICATED_TO
    centered(228, "CANCOES PARA DORMIR", 1, color[0]);
#endif
}
static void draw_dark(void)
{
    char line[16];
    uint16_t ink = pack(46, 34, 26);
    fill(0, paint_top, WIDTH, PAINT_ROWS, 0);
    draw_bruma();
    if (night.total_ms) { line[0] = 0; append(line, (int)minutes_left()); strcat(line, " MIN"); centered(222, line, 1, ink); }
    if (br.notice || night.asleep) centered(20, br.notice ? br.notice : GOOD_NIGHT, 1, ink);
}
static void draw(uint32_t now)
{
    if (br.notice && now - br.notice_ms >= 2200U) br.notice = NULL;
    /* O quadro seguinte so comeca depois de o anterior chegar inteiro ao painel. */
    if (paint_dirty || now - pet.tick_ms < (night.dim ? 3U * FRAME_MS : (unsigned)FRAME_MS)) return;
    pet.tick_ms = now;
    /* Ja e noite e ninguem mexe: a tela se apaga sozinha. */
    unsigned late = (night.asleep || sky.hour >= 240) && now - pet.touched_ms > 40000U;
    night.dim = (uint8_t)(night.dark || late);
    pet_move(now);
    sky_mix();
    paint_dirty = (1U << PAINT_BANDS) - 1U;
}
static void paint_flush(void)
{
    uint32_t started = fm1_millis();
    for (unsigned band = 0; band < PAINT_BANDS && paint_dirty; ++band) {
        if (!(paint_dirty >> band & 1U)) continue;
        if (fm1_screen_pending() > 0) break;
        paint_top = (int)(band * PAINT_ROWS);
        if (pet.cover && !pet.leaving) draw_cover(pet.cover - 1U);
        else {
            if (night.dim) draw_dark(); else draw_scene();
            if (pet.cover) draw_cover(pet.cover - 1U);
        }
        /* Falha de transporte: a faixa continua marcada e tenta de novo. */
        if (fm1_screen_submit(0, (unsigned)paint_top, WIDTH, PAINT_ROWS, paint_pixels, WIDTH * PAINT_ROWS)) break;
        paint_dirty &= ~(1U << band);
        if (fm1_millis() - started >= 4U) break;
    }
}

/* --- Contrato com o motor ------------------------------------------------ */
#ifndef FM1_HOST_TEST
/* A verificacao do SDK exige o Bluetooth MIDI completo na imagem, inclusive o
 * que so a antiga pagina BLE chamava. */
static void *const ble_contract[] = {
    (void *)fm1_ble_scan, (void *)fm1_ble_connect, (void *)fm1_ble_disconnect,
    (void *)fm1_ble_get_status, (void *)fm1_ble_get_device,
    (void *)fm1_bluetooth_get_status};
#endif
void groove_screen_init(void)
{
    memset(&br, 0, sizeof br);
    memset(br.key_note, 255, sizeof br.key_note);
    br.strum_key = 255;
    defaults();
    memset(&view, 0, sizeof view);
    memset(&pet, 0, sizeof pet);
    memset(&sky, 0, sizeof sky);
    memset(&moment, 0, sizeof moment);
    sky.made = -1; pet.cover = 1;
    paint_dirty = 0;
#ifndef FM1_HOST_TEST
    __asm__ volatile("" : : "r"(ble_contract)); /* ancora contra o --gc-sections */
#endif
    fm1_controls_init();
    for (unsigned key = 0; key < 41; ++key) fm1_led_set(key, 0);
    fm1_screen_init();
    br.boot_ms = pet.touched_ms = fm1_millis();
}
void groove_screen_control(void)
{
    struct fm1_controls c;
    fm1_controls_read(&c);
    uint32_t now = fm1_millis();
    if (groove_master_update(c.knob) && now - br.boot_ms > 1000U)
        say_value("VOLUME ", (int)((fm1_engine_output_level() * 100U + 63U) / 127U), "");
    unsigned touched = c.keys || c.buttons;
    for (unsigned i = 0; i < 7; ++i) touched |= c.encoders[i] != 0;
    if (touched) {
        pet.touched_ms = now;
        /* Acordar depois do sono: volta a tarde e a cancao esta pronta. */
        if (night.asleep) { night.asleep = 0; night.played_ms = 0; }
        if (pet.cover && art_cover()) pet.leaving = 1; /* qualquer gesto dispensa a abertura */
    }
    /* Os instrumentos reservam memoria antes da arte. */
    if (br.ready && !br.art) { br.art = 1; if (!art_init()) pet.cover = 0; }
    else (void)art_poll();
    if (!br.ready && load()) { say("SEM MEMORIA: DESLIGUE E LIGUE"); br.buttons = c.buttons; }
    groove_get_view(BR_LEAD, 0, &view);
    if (br.ready) {
        conduct();
        wild_poll(&c, now);
        controls(&c, now);
        groove_get_view(BR_LEAD, 0, &view);
    }
    night_poll(now);
    /* Nota da melodia que soa agora; a ligadura continua acesa. */
    unsigned step = view.play_step;
    br.lead_note = 0;
    if (view.playing && step < BR_STEPS) {
        while (step && !lead[step].velocity) --step;
        if (step == view.play_step || (lead[step].drums >> 12 & 1U)) br.lead_note = lead[step].note;
    }
    leds();
    draw(now);
    paint_flush();
}
void groove_screen_tap(uint32_t now) { (void)groove_tempo_tap(now); }
void groove_screen_mmc(unsigned command)
{
    unsigned stop = command == 1 || command == 9, play = command == 2 || command == 3;
    if (stop || play) (void)post(stop ? 0xfc : 0xfb, 0, 0, 1);
}

#ifdef FM1_HOST_TEST
/* O simulador do FM1 Open pergunta por editores que aqui nao existem. */
static char web_knobs[4][2][16];
int groove_screen_open(unsigned target) { (void)target; return 0; }
int groove_screen_preset(unsigned slot)
{
    if (slot >= BR_SONGS) return -1;
    set_song((int)slot, view.playing);
    return 0;
}
unsigned groove_screen_preset_position(void) { return br.scene.song | 1U << 8 | 1U << 9; }
void groove_screen_web_fine(unsigned fine) { (void)fine; }
unsigned groove_screen_web_context(void) { return 1; }
unsigned groove_screen_web_mask(void) { return 15; }
const void *groove_screen_web_targets(void) { return web_knobs; }
unsigned groove_screen_web_target_count(void) { return 0; }
int groove_screen_web_adjust(unsigned context, unsigned action, unsigned index, unsigned owner, int delta)
{ (void)context; (void)owner; return !action && index < 4 && delta ? (int)index + 3 : -1; }
const char *groove_screen_web_knobs(void) { return &web_knobs[0][0][0]; }
unsigned groove_screen_web_first(void) { return view.play_step & ~15U; }
int groove_screen_web_step(unsigned step, unsigned toggle) { (void)step; (void)toggle; return -1; }
void groove_screen_snapshot(uint8_t state[8])
{
    state[0] = (uint8_t)(wild.on | night.asleep << 5 | night.dim << 6);
    state[1] = br.scene.song; state[2] = pet.now; state[3] = br.form; state[4] = br.lead_note;
    state[5] = sleep_minutes[night.choice]; state[6] = (uint8_t)minutes_left();
    state[7] = (uint8_t)(br.octave + 24);
}
#endif
