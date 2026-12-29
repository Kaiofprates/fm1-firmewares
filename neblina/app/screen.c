/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* NEBLINA, dezembro de 2026: a tela unica do firmware.
 *
 * Substitui todos os editores do FM1 Open por um tocador: escolher a musica,
 * ouvir, ligar e desligar camadas e tocar por cima sempre na escala certa.
 * A fonte e o desenho por faixas vem da tela original do FM1 Open V14. */
#include "neblina.h"
#include "art.h"
#include "fm1_engine_control.h"
#include <string.h>
#define GRAY(n) ((uint16_t)(((n) >> 3) << 11 | ((n) >> 2) << 5 | (n) >> 3))
enum { BACK = 0x0000, EMBER = 0xfb83 };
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
/* Compose the final pixels before touching the LCD. Sixteen rows cost 7,680
 * bytes; unchanged bands and unchanged horizontal margins are not transferred.
 * A page change never exposes the temporary background clear on the panel. */
enum { PAINT_ROWS = 16, PAINT_BANDS = FM1_SCREEN_HEIGHT / PAINT_ROWS };
_Static_assert(FM1_SCREEN_WIDTH * PAINT_ROWS <= FM1_SCREEN_DMA_PIXELS, "LCD band capacity");
static uint16_t paint_pixels[FM1_SCREEN_WIDTH * PAINT_ROWS];
static uint8_t paint_left[PAINT_BANDS], paint_right[PAINT_BANDS];
static unsigned paint_rendering, paint_top, paint_next, paint_x, paint_end;
static uint32_t paint_priority;
static void paint_mark(unsigned x, unsigned y, unsigned w, unsigned h)
{
    for (unsigned b = y / PAINT_ROWS; b <= (y + h - 1) / PAINT_ROWS; ++b) {
        paint_priority |= 1U << b;
        if (x < paint_left[b]) paint_left[b] = (uint8_t)x;
        if (x + w > paint_right[b]) paint_right[b] = (uint8_t)(x + w);
    }
}
/* Many LCD pages share this bounded fill; keep a single native copy. */
static __attribute__((noinline)) void paint_fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t color)
{
    if (!w || !h || x >= FM1_SCREEN_WIDTH || y >= FM1_SCREEN_HEIGHT) return;
    if (w > FM1_SCREEN_WIDTH - x) w = FM1_SCREEN_WIDTH - x;
    if (h > FM1_SCREEN_HEIGHT - y) h = FM1_SCREEN_HEIGHT - y;
    if (!paint_rendering) { paint_mark(x, y, w, h); return; }
    if (x >= paint_end || x + w <= paint_x) return;
    unsigned right = x + w < paint_end ? x + w : paint_end;
    if (x < paint_x) x = paint_x;
    unsigned first = y < paint_top ? paint_top : y;
    unsigned end = y + h < paint_top + PAINT_ROWS ? y + h : paint_top + PAINT_ROWS;
    for (unsigned row = first; row < end; ++row)
        for (unsigned col = x; col < right; ++col)
            paint_pixels[(row - paint_top) * (paint_end - paint_x) + col - paint_x] = color;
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
static void text(unsigned x, unsigned y, const char *s, unsigned scale, uint16_t color,
                 uint16_t background)
{
    if (!s || !scale || scale > 4 || x >= FM1_SCREEN_WIDTH ||
        y >= FM1_SCREEN_HEIGHT || 7U * scale > FM1_SCREEN_HEIGHT - y) return;
    unsigned w = 6U * scale, h = 7U * scale;
    if (paint_rendering && (y >= paint_top + PAINT_ROWS || y + h <= paint_top)) return;
    if (!paint_rendering) {
        unsigned n = (unsigned)strlen(s), available = (FM1_SCREEN_WIDTH - x) / w;
        if (n > available) n = available;
        if (n) paint_mark(x, y, n * w, h);
        return;
    }
    for (; *s && x + w <= FM1_SCREEN_WIDTH; ++s, x += w) {
        if (x >= paint_end) break;
        if (x + w <= paint_x) continue;
        char letter = *s >= 'a' && *s <= 'z' ? (char)(*s - 'a' + 'A') : *s;
        static const uint8_t blank[5] = {0};
        const uint8_t *shape = blank;
        if (*s >= '0' && *s <= '9')
            shape = font[*s - '0'];
        else if (letter >= 'A' && letter <= 'Z')
            shape = font[10 + letter - 'A'];
        else if (*s != ' ')
            for (unsigned i = 0; i < sizeof punctuation / sizeof punctuation[0]; ++i)
                if ((uint8_t)*s == punctuation[i][0]) {
                    shape = punctuation[i] + 1;
                    break;
                }
        unsigned first_row = y < paint_top ? paint_top : y;
        unsigned end_row = y + h < paint_top + PAINT_ROWS ? y + h : paint_top + PAINT_ROWS;
        unsigned first_col = x < paint_x ? paint_x : x;
        unsigned end_col = x + w < paint_end ? x + w : paint_end;
        unsigned stride = paint_end - paint_x;
        for (unsigned row = first_row; row < end_row; ++row) {
            unsigned mask = 1U << ((row - y) / scale);
            uint16_t *pixel = paint_pixels + (row - paint_top) * stride + first_col - paint_x;
            for (unsigned col = first_col; col < end_col; ++col) {
                unsigned column = (col - x) / scale;
                *pixel++ = column < 5U && (shape[column] & mask) ? color : background;
            }
        }
    }
}

enum { OCT_DOWN, OCT_UP, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC };
#define BUTTON(b) (1U << (b))
static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* Um botao liga e desliga cada camada, na ordem NB_LEAD..NB_DRUMS. */
static const uint8_t layer_button[NB_LAYERS] = {EDIT, FX, SCL, ENV, LFO};
static const char *const layer_name[NB_LAYERS] = {"MELODIA", "GUITARRA", "NEVOA", "BAIXO", "BATERIA"};

/* O arranjo: uma volta de oito compassos por parte. */
enum { LEAD = 1U << NB_LEAD, DRUMS = 1U << NB_DRUMS, ALL = (1U << NB_LAYERS) - 1U };
static const struct { char name[8]; uint8_t part, layers; } form[] = {
    {"ABERTA", 0, ALL & ~(LEAD | DRUMS)}, {"PARTE A", 0, ALL}, {"PARTE B", 1, ALL},
    {"PARTE A", 0, ALL}, {"PARTE B", 1, ALL}, {"SUSPENS", 0, ALL & ~DRUMS}};
enum { FORMS = sizeof form / sizeof form[0], REFRESH = GROOVE_STEPS };

static struct {
    struct nb_scene scene;
    uint8_t ready, art, form, layers, voice, night, armed, last_step, retry;
    int8_t tempo, octave;                        /* desvios escolhidos no painel; BPM sempre par */
    uint8_t fog, lead_note;
    uint32_t buttons, keys, blocked, leds, button_leds;
    uint8_t key_note[27];                        /* 255 = solta */
    uint8_t strum[8], strum_count, strum_sent, strum_key, strum_channel;
    uint32_t strum_ms, boot_ms, notice_ms, restart_ms;
    const char *notice;
} nb;
/* Pomodoro: quatro focos separados por pausas e, no fim, a pausa longa. */
enum { POMO_OFF, POMO_FOCUS, POMO_REST, POMO_LONG, POMO_ROUNDS = 4 };
enum { HOLD_MS = 1500, CHIME_NOTES = 4, CHIME_GAP_MS = 260, CHIME_HOLD_MS = 900, MINUTE = 60000 };
static const struct { uint8_t start, step, low, high; } spans[3] = {
    {25, 5, 5, 90}, {5, 1, 1, 30}, {15, 5, 5, 60}};
static struct {
    uint8_t phase, done, paused, music;          /* done: focos completos nesta rodada */
    uint8_t minutes[3];                          /* foco, pausa e pausa longa */
    uint8_t held, turned, night;                 /* REC: apertado, usado com os knobs */
    uint8_t chime[CHIME_NOTES], rung, hushed;    /* sino: notas tocadas e soltas */
    uint32_t left_ms, tick_ms, held_ms, chime_ms;
} pomo;
/* Acordes gravados: GLO liga as teclas a eles, SAVE monta novos. */
enum { KEYS_SONG, KEYS_CHORDS, KEYS_BUILD, CHORD_NOTES = 8, CHORD_KEYS = 0x7ffffff, WIPE_MS = 3000 };
static struct {
    uint8_t mode, bank, at;                      /* at: posicao em destaque ao montar */
    uint8_t down, taken, erasing;                /* taken: ja gravado, espera soltar tudo */
    uint8_t wiping;                              /* GLO+SAVE: 1 contando, 2 espera soltar */
    uint32_t mask, sounding, save_ms;            /* montado agora; ultimo que soou */
} own;
static struct groove_step cells[GROOVE_STEPS], lead[GROOVE_STEPS];
static struct groove_view view;
static unsigned full = 1;                        /* redesenha a tela inteira */
/* A Neblina: quadro atual, proximo quadro e a passagem entre os dois. */
enum { FADE_STEPS = 6, COVER_MS = 2600, WAKE_MS = 1600, SLEEP_MS = 40000 };
static struct {
    uint8_t from, to, mix, bob, glow, cover;     /* cover: brilho da capa, 0 = fora */
    uint32_t tick, tick_ms, touched_ms;
} pet;

static int clamp(int value, int low, int high)
{ return value < low ? low : value > high ? high : value; }
static void say(const char *message)
{ nb.notice = message; nb.notice_ms = fm1_millis(); }
static void append(char *out, int value, unsigned sign)
{
    char digits[6]; unsigned n = 0, v = (unsigned)(value < 0 ? -value : value);
    out += strlen(out);
    if (value < 0) *out++ = '-';
    else if (sign && value) *out++ = '+';
    do { digits[n++] = (char)('0' + v % 10U); v /= 10U; } while (v);
    while (n) *out++ = digits[--n];
    *out = 0;
}
static int post(uint8_t command, uint8_t a, uint8_t b, unsigned bytes)
{
    const uint8_t message[3] = {command, a, b};
    if (!groove_midi_local(message, bytes)) return 1;
    nb.retry = 1; /* Fila cheia: a proxima passada zera as notas presas. */
    return 0;
}

/* --- Musica -------------------------------------------------------------- */
static void scene_layers(void)
{
    nb.scene.part = form[nb.form].part;
    nb.scene.layers = form[nb.form].layers;
    /* Nas pausas do pomodoro fica so a nevoa. */
    if (pomo.phase > POMO_FOCUS) nb.scene.layers = 1U << NB_PAD;
    if (!(nb.layers & LEAD)) nb.scene.layers &= (uint8_t)~LEAD;
}
/* Regrava os primeiros `count` passos de todas as camadas. As outras camadas
 * silenciam no mixer; a melodia sai do padrao para o teclado seguir livre. */
static void write_scene(unsigned count)
{
    scene_layers();
    for (unsigned layer = 0; layer < NB_LAYERS; ++layer) {
        nb_cells(&nb.scene, layer, cells);
        groove_sequence_replace(layer, 0, cells, count);
        if (layer == NB_LEAD) memcpy(lead, cells, sizeof lead);
    }
}
static void set_tempo(void)
{
    int target = ((int)nb_bpm(nb.scene.song) + nb.tempo) / 2;
    groove_tempo_edit(target - (int)groove_tempo_saved());
}
static void release_strum(void)
{
    for (unsigned i = 0; i < nb.strum_sent; ++i)
        (void)post((uint8_t)(0x80U + nb.strum_channel), nb.strum[i], 0, 3);
    nb.strum_sent = 0; nb.strum_key = 255;
}
static void release_keys(void)
{
    for (unsigned key = 0; key < 27; ++key)
        if (nb.key_note[key] != 255) {
            (void)post(0x80, nb.key_note[key], 0, 3);
            nb.key_note[key] = 255;
        }
    release_strum();
    nb.blocked = nb.keys;
}
static void set_song(int song, unsigned first)
{
    nb.scene.song = (uint8_t)((song + NB_SONGS) % NB_SONGS);
    nb.tempo = 0;
    nb.form = (uint8_t)first;
    nb.armed = 0; nb.last_step = 0;
    write_scene(REFRESH);
    set_tempo();
}
static void next_form(void)
{
    if (++nb.form < FORMS) return;
    nb.form = 1;
    if (!nb.night) return;
    nb.scene.song = (uint8_t)((nb.scene.song + 1U) % NB_SONGS);
    nb.form = 0; nb.tempo = 0;
}
/* A parte seguinte entra durante o ultimo passo da volta, antes que o
 * sequenciador leia o passo zero; o ultimo passo e trocado logo depois. */
static void conduct(void)
{
    if (!view.playing) return;
    /* Logo apos um recomeco o motor ainda pode informar a posicao antiga. */
    if (fm1_millis() - nb.restart_ms < 60U) return;
    unsigned step = view.play_step;
    if (step == GROOVE_STEPS - 1U && !nb.armed) {
        next_form();
        write_scene(GROOVE_STEPS - 1U);
        nb.armed = 1;
    } else if (step < nb.last_step) {
        if (!nb.armed) next_form();
        write_scene(REFRESH);
        set_tempo();
        nb.armed = 0;
    }
    nb.last_step = (uint8_t)step;
}
static void rewind_song(void)
{
    nb.armed = 0; nb.last_step = 0;
    nb.restart_ms = fm1_millis();
    (void)post(0xfa, 0, 0, 1);
}
static void start(void)
{
    if (view.playing) { (void)post(0xfc, 0, 0, 1); return; }
    nb.form = 0;
    write_scene(REFRESH);
    rewind_song();
}
static void set_fog(int delta)
{
    unsigned before = nb.fog;
    nb.fog = (uint8_t)clamp((int)nb.fog + delta, 0, 10);
    int change = (int)nb.fog - (int)before;
    groove_effects_edit(0, change * 5);          /* sustentacao */
    groove_effects_edit(2, change * 4);          /* repeticoes do eco */
    groove_effects_edit(3, change * 10);         /* volume do ambiente */
}
static int load(void)
{
    int result = groove_factory_load(nb.scene.song);
    if (result) return result;
    nb.layers = ALL; nb.voice = NB_VOICE_GUITAR; nb.fog = NB_FOG;
    nb.scene.shift = 0; nb.scene.improvise = 0; nb.octave = 0;
    set_song(nb.scene.song, 0);
    nb.ready = 1;
    return 0;
}

/* --- Pomodoro ------------------------------------------------------------ */
static void pomo_reset(void)
{
    memset(&pomo, 0, sizeof pomo);
    for (unsigned i = 0; i < 3; ++i) pomo.minutes[i] = spans[i].start;
    pomo.rung = pomo.hushed = CHIME_NOTES;
}
/* O sino e a guitarra da melodia, no agudo e no tom da musica: sobe para o
 * foco e desce para a pausa. Soa tambem com a musica parada. */
static void chime_start(unsigned rising, uint32_t now)
{
    static const uint8_t degree[CHIME_NOTES] = {14, 16, 18, 21};
    while (pomo.hushed < pomo.rung) (void)post(0x80, pomo.chime[pomo.hushed++], 0, 3);
    for (unsigned i = 0; i < CHIME_NOTES; ++i)
        pomo.chime[i] = (uint8_t)nb_scale_note(&nb.scene, degree[rising ? i : CHIME_NOTES - 1U - i]);
    pomo.rung = pomo.hushed = 0; pomo.chime_ms = now;
}
static void chime_poll(uint32_t now)
{
    uint32_t since = now - pomo.chime_ms;
    if (pomo.rung < CHIME_NOTES && since >= pomo.rung * (unsigned)CHIME_GAP_MS)
        (void)post(0x90, pomo.chime[pomo.rung++], 104, 3);
    if (pomo.hushed < pomo.rung && since >= pomo.hushed * (unsigned)CHIME_GAP_MS + CHIME_HOLD_MS)
        (void)post(0x80, pomo.chime[pomo.hushed++], 0, 3);
}
static void pomo_enter(unsigned phase, uint32_t now)
{
    pomo.phase = (uint8_t)phase;
    pomo.left_ms = pomo.minutes[phase - 1U] * (uint32_t)MINUTE;
    pomo.tick_ms = pet.touched_ms = now;
    write_scene(REFRESH);
    chime_start(phase == POMO_FOCUS, now);
    say(phase == POMO_FOCUS ? "HORA DO FOCO" : phase == POMO_REST ? "HORA DA PAUSA" :
        "QUATRO FOCOS: PAUSA LONGA");
}
static void pomo_cancel(void)
{
    pomo.phase = POMO_OFF; pomo.paused = pomo.done = 0;
    nb.night = pomo.night;
    write_scene(REFRESH);
    if (view.playing) start();                   /* tocando, start() para */
    say("POMODORO CANCELADO");
}
/* Toque curto em REC: comeca, pausa e continua. */
static void pomo_tap(uint32_t now)
{
    if (!pomo.phase) {
        pomo.done = pomo.paused = 0;
        pomo.night = nb.night; nb.night = 1;     /* as musicas se seguem durante o foco */
        pomo_enter(POMO_FOCUS, now);
        if (!view.playing) start();
    } else if (!pomo.paused) {
        pomo.paused = 1; pomo.music = view.playing != 0;
        if (view.playing) start();
    } else {
        pomo.paused = 0; pomo.tick_ms = now;
        if (pomo.music && !view.playing) start();
    }
}
static void pomo_adjust(unsigned i, int delta)
{
    int before = pomo.minutes[i];
    int after = clamp(before + (delta > 0 ? 1 : -1) * spans[i].step, spans[i].low, spans[i].high);
    pomo.minutes[i] = (uint8_t)after;
    if (pomo.phase != i + 1U) return;
    /* A etapa em curso estica ou encolhe, mas nunca acaba de surpresa. */
    int left = (int)pomo.left_ms + (after - before) * MINUTE;
    if (after < before && left < MINUTE) left = pomo.left_ms < MINUTE ? (int)pomo.left_ms : MINUTE;
    pomo.left_ms = (uint32_t)left;
}
/* Antes dos outros controles: com REC apertado, K1 a K3 ajustam os tempos. */
static void pomo_poll(struct fm1_controls *c, uint32_t now)
{
    unsigned held = (c->buttons >> REC) & 1U;
    if (held && !pomo.held) { pomo.held_ms = now; pomo.turned = 0; }
    if (held)
        for (unsigned i = 0; i < 3; ++i)
            if (c->encoders[2U + i]) {
                pomo_adjust(i, c->encoders[2U + i]);
                c->encoders[2U + i] = 0; pomo.turned = 1;
            }
    if (held && !pomo.turned && pomo.phase && now - pomo.held_ms >= HOLD_MS) {
        pomo.turned = 1; pomo_cancel();
    }
    if (!held && pomo.held && !pomo.turned && now - pomo.held_ms < HOLD_MS) pomo_tap(now);
    pomo.held = (uint8_t)held;
    if (pomo.phase && !pomo.paused) {
        uint32_t passed = now - pomo.tick_ms;
        pomo.tick_ms = now;
        if (passed < pomo.left_ms) pomo.left_ms -= passed;
        else if (pomo.phase != POMO_FOCUS) {
            if (pomo.phase == POMO_LONG) pomo.done = 0;
            pomo_enter(POMO_FOCUS, now);
        } else pomo_enter(++pomo.done < POMO_ROUNDS ? POMO_REST : POMO_LONG, now);
    }
    chime_poll(now);
}

/* --- Acordes gravados ---------------------------------------------------- */
static unsigned chord_notes(uint32_t code, uint8_t notes[CHORD_NOTES])
{
    unsigned count = 0;
    for (unsigned key = 0; key < 27; ++key)
        if ((code >> key) & 1U) {
            if (count < CHORD_NOTES) notes[count] = (uint8_t)(29U + key + (code >> 27) * 12U);
            ++count;
        }
    return count;
}
/* Cifra das teclas, com a quinta justa opcional; sem cifra, o baixo e "*". */
static void own_name(uint32_t code, char out[16])
{
    static const char root_name[12][3] = {"C", "C#", "D", "E\x82", "E", "F", "F#", "G", "A\x82", "A", "B\x82", "B"};
    static const struct { char name[7]; uint8_t up[3]; } kinds[] = {
        {"", {4, 7, 0}}, {"\x81", {3, 7, 0}}, {"7M", {4, 7, 11}}, {"7M(9)", {4, 11, 2}}, {"6/9", {4, 9, 2}},
        {"\2017", {3, 7, 10}}, {"\2017(9)", {3, 10, 2}}, {"\2016", {3, 7, 9}}, {"7", {4, 7, 10}},
        {"7(9)", {4, 10, 2}}, {"7(13)", {4, 10, 9}}, {"7(\x82" "9)", {4, 10, 1}}, {"7(4)", {5, 10, 2}},
        {"\2017(\x82" "5)", {3, 6, 10}}, {"\x83", {3, 6, 9}}, {"(9)", {4, 7, 2}}, {"\201(9)", {3, 7, 2}},
        {"4", {5, 7, 0}}, {"5", {7, 7, 0}}};
    unsigned notes = 0, bass = 12;
    strcpy(out, "-");
    for (unsigned key = 0; key < 27; ++key)
        if ((code >> key) & 1U) {
            unsigned n = (key + 5U) % 12U;       /* a tecla 0 e um fa */
            if (bass == 12) bass = n;
            notes |= 0x1001U << n;
        }
    if (bass == 12) return;
    for (unsigned r = 0; r < 12; ++r) {
        unsigned root = (bass + r) % 12U, have = (notes >> root) & 0xfffU;
        for (unsigned k = 0; k < sizeof kinds / sizeof kinds[0]; ++k) {
            unsigned want = 1;
            for (unsigned i = 0; i < 3; ++i) want |= 1U << kinds[k].up[i];
            /* Triades e o "5" precisam da quinta para ter nome. */
            unsigned loose = kinds[k].up[2] ? 0xf7fU : 0xfffU;
            if ((want ^ have) & loose) continue;
            strcpy(out, root_name[root]); strcat(out, kinds[k].name);
            return;
        }
    }
    strcpy(out, root_name[bass]);
    if (notes & (notes - 1U) & 0xfffU) strcat(out, "*");
}
static void own_seek(void)
{
    for (unsigned i = 0; i < NB_SLOTS; ++i)
        if (nb_chords[own.bank][i] == NB_EMPTY) { own.at = (uint8_t)i; return; }
}
static void own_mode(unsigned mode)
{
    release_keys();
    own.mode = (uint8_t)mode;
    own.mask = 0; own.down = own.taken = own.erasing = 0;
    nb.notice = NULL; full = 1;
}
/* Antes dos outros controles, como o pomodoro. */
static void own_poll(struct fm1_controls *c, uint32_t now)
{
    uint32_t pressed = c->buttons & ~nb.buttons;
    uint32_t both = c->buttons & (BUTTON(GLO) | BUTTON(SAVE));
    if (own.wiping) {
        /* Soltar um dos dois antes da hora desiste. */
        if (own.wiping == 1 && both != (BUTTON(GLO) | BUTTON(SAVE))) { own.wiping = 2; say("NADA FOI APAGADO"); }
        else if (own.wiping == 1 && now - own.save_ms < WIPE_MS) say("SEGURE PARA APAGAR TODOS");
        else if (own.wiping == 1) {
            memset(nb_chords, 0xff, sizeof nb_chords);
            nb_chords_save();
            own_mode(KEYS_BUILD);
            own.bank = own.at = 0; own.sounding = 0;
            own.wiping = 2;
            say("TODOS OS ACORDES APAGADOS");
        }
        if (!both) own.wiping = 0;
    } else if (both == (BUTTON(GLO) | BUTTON(SAVE)) && (pressed & both)) {
        own_mode(KEYS_CHORDS);
        own.wiping = 1; own.save_ms = now;
    } else if (pressed & BUTTON(GLO)) own_mode(own.mode == KEYS_CHORDS ? KEYS_SONG : KEYS_CHORDS);
    else if ((pressed & BUTTON(SAVE)) && own.mode != KEYS_BUILD) { own_mode(KEYS_BUILD); own_seek(); }
    else if (pressed & BUTTON(SAVE)) {
        /* Com o acorde na mao vale o que esta apertado; senao, o ultimo tocado. */
        uint32_t held = c->keys & ~nb.blocked & CHORD_KEYS;
        uint32_t code = own.taken ? 0 : held ? held | (uint32_t)(nb.octave + 2) << 27 : own.mask;
        uint8_t notes[CHORD_NOTES];
        if (!code) { own.erasing = 1; own.save_ms = now; }
        else if (chord_notes(code, notes) > CHORD_NOTES) say("NO MAXIMO 8 NOTAS");
        else {
            nb_chords[own.bank][own.at] = code;
            nb_chords_save();
            say(own.at == NB_SLOTS - 1U ? "GRAVADO: PRESETS TROCA O BANCO" : "GRAVADO");
            if (own.at < NB_SLOTS - 1U) ++own.at;
            own.mask = 0; own.taken = 1;
        }
    }
    /* Sem acorde montado: um toque volta a tocar, segurar apaga a posicao. */
    if (own.erasing && !(c->buttons & BUTTON(SAVE))) own_mode(KEYS_CHORDS);
    else if (own.erasing && now - own.save_ms >= HOLD_MS) {
        own.erasing = 0;
        if (nb_chords[own.bank][own.at] != NB_EMPTY) {
            nb_chords[own.bank][own.at] = NB_EMPTY;
            nb_chords_save();
        }
        say("POSICAO APAGADA");
    }
    if (!own.mode) return;
    if (c->encoders[6]) {
        release_keys();
        own.bank = (uint8_t)clamp((int)own.bank + (c->encoders[6] > 0 ? 1 : -1), 0, NB_BANKS - 1);
        own.at = 0; own_seek();
        c->encoders[6] = 0;
    }
    if (own.mode == KEYS_BUILD && c->encoders[1]) {
        own.at = (uint8_t)clamp((int)own.at + c->encoders[1], 0, NB_SLOTS - 1);
        c->encoders[1] = 0;
    }
}
/* Junta as notas tocadas ate todas as teclas subirem. */
static void own_collect(uint32_t keys)
{
    uint32_t held = keys & ~nb.blocked & CHORD_KEYS;
    if (!held) own.down = own.taken = 0;
    else if (!own.taken) {
        if (!own.down) own.mask = 0;
        own.mask = (own.mask & CHORD_KEYS) | held | (uint32_t)(nb.octave + 2) << 27;
        own.down = 1;
    }
}

/* --- Painel -------------------------------------------------------------- */
static void play_keys(uint32_t keys, uint32_t now)
{
    uint32_t pressed = keys & ~nb.keys;
    for (unsigned key = 0; key < 27; ++key)
        if (nb.key_note[key] != 255 && !(keys & (1U << key))) {
            (void)post(0x80, nb.key_note[key], 0, 3);
            nb.key_note[key] = 255;
        }
    if (nb.strum_key != 255 && !(keys & (1U << nb.strum_key))) release_strum();
    nb.blocked &= keys;
    pressed &= ~nb.blocked;
    if (own.mode == KEYS_BUILD) {
        for (unsigned key = 0; key < 27; ++key)
            if (pressed & (1U << key)) {
                uint8_t note = (uint8_t)(53 + (int)key + nb.octave * 12);
                if (post(0x90, note, 90, 3)) nb.key_note[key] = note;
            }
        own_collect(keys);
        return;
    }
    for (unsigned i = 0; own.mode == KEYS_CHORDS && i < NB_SLOTS; ++i)
        if (pressed & (1U << white_keys[i])) {
            uint32_t code = nb_chords[own.bank][i];
            if (code == NB_EMPTY) { say("VAZIO: SAVE MONTA UM ACORDE"); continue; }
            release_strum();
            unsigned count = chord_notes(code, nb.strum);
            nb.strum_count = (uint8_t)(count < CHORD_NOTES ? count : CHORD_NOTES);
            nb.strum_key = white_keys[i]; nb.strum_ms = now;
            nb.strum_channel = NB_LEAD;          /* K2 escolhe o timbre */
            own.sounding = code;
        }
    for (unsigned i = 0; own.mode == KEYS_SONG && i < NB_KEYS; ++i)
        if (pressed & (1U << white_keys[i])) {
            unsigned note = nb_scale_note(&nb.scene, i) + (unsigned)(nb.octave * 12);
            if (note > 127) continue;
            /* O mesmo som pode estar preso em outra tecla depois de trocar a oitava. */
            if (post(0x90, (uint8_t)note, 96, 3)) nb.key_note[white_keys[i]] = (uint8_t)note;
        }
    for (unsigned i = 0; i < 11; ++i)
        if (pressed & (1U << black_keys[i])) {
            release_strum();
            nb_strum(&nb.scene, i % NB_STRUM, nb.strum);
            nb.strum_key = black_keys[i]; nb.strum_count = 4;
            nb.strum_ms = now;
            /* Sem a camada de guitarra, o acorde sai no timbre da melodia. */
            nb.strum_channel = nb.layers & (1U << NB_GUITAR) ? NB_GUITAR : NB_LEAD;
        }
    /* A mao desce pelas cordas: 28 ms entre uma e outra. */
    if (nb.strum_key != 255)
        while (nb.strum_sent < nb.strum_count && now - nb.strum_ms >= nb.strum_sent * 28U)
            if (!post((uint8_t)(0x90U + nb.strum_channel), nb.strum[nb.strum_sent++], 84, 3)) break;
}
/* Com a grade de acordes na tela, os knobs respondem no rodape. */
static void say_value(const char *name, int value, const char *unit)
{
    static char message[24];
    if (!own.mode) return;
    strcpy(message, name); append(message, value, 0); strcat(message, unit);
    say(message);
}
static void toggle_layer(unsigned layer)
{
    nb.layers ^= (uint8_t)(1U << layer);
    if (layer == NB_LEAD) write_scene(REFRESH);
    else groove_mix_toggle(layer, 0);
    static char message[20];
    strcpy(message, layer_name[layer]);
    strcat(message, nb.layers & (1U << layer) ? " LIGADA" : " MUDA");
    if (layer == NB_BASS) message[strlen(message) - 1U] = 'O'; /* o baixo, as outras */
    say(message);
}
static void controls(const struct fm1_controls *c, uint32_t now)
{
    uint32_t pressed = c->buttons & ~nb.buttons;
    nb.buttons = c->buttons;
    if (nb.retry && post(0xff, 0, 0, 1)) {
        nb.retry = 0; nb.strum_sent = 0; nb.strum_key = 255;
        memset(nb.key_note, 255, sizeof nb.key_note);
        nb.blocked = c->keys;
    }
    if ((c->buttons & (BUTTON(HOME) | BUTTON(PLAY))) == (BUTTON(HOME) | BUTTON(PLAY)) && pressed) {
        /* Recomeco completo: silencia tudo e repoe timbres e mixagem. */
        release_keys();
        (void)post(0xff, 0, 0, 1);
        pomo_reset(); nb.night = 0;
        own_mode(KEYS_SONG); own.bank = own.wiping = 0;
        nb.ready = 0; nb.keys = c->keys; nb.blocked = c->keys;
        say("TUDO RECOMECADO");
        return;
    }
    int turn = c->encoders[0] + c->encoders[6];
    if (turn) {
        release_keys();
        set_song((int)nb.scene.song + (turn > 0 ? 1 : -1), view.playing);
        /* Tocando, a musica nova comeca do primeiro compasso da parte A. */
        if (view.playing) rewind_song();
    }
    if (c->encoders[1]) {
        release_keys();
        nb.scene.shift = (int8_t)clamp(nb.scene.shift + c->encoders[1], -6, 6);
        write_scene(REFRESH);
    }
    if ((pressed & BUTTON(ARP)) || c->encoders[2] > 0) {
        ++nb.scene.seed; nb.scene.improvise = 1;
        write_scene(REFRESH);
        say("MELODIA NOVA");
    } else if ((pressed & BUTTON(HOME)) || c->encoders[2] < 0) {
        nb.scene.improvise = 0;
        write_scene(REFRESH);
        say("MELODIA ESCRITA");
    }
    if (c->encoders[3]) {
        unsigned voice = c->encoders[3] > 0 ? NB_VOICE_WHISPER : NB_VOICE_GUITAR;
        if (voice != nb.voice) {
            static uint8_t patch[156];
            release_keys();
            nb_voice(voice, patch);
            if (!groove_fm_import(NB_LEAD, patch)) nb.voice = (uint8_t)voice;
        }
        if (own.mode) say(nb.voice ? "TIMBRE SUSSURRO" : "TIMBRE GUITARRA");
    }
    if (c->encoders[4]) { set_fog(c->encoders[4]); say_value("NEBLINA ", nb.fog * 10, "%"); }
    if (c->encoders[5]) {
        nb.tempo = (int8_t)clamp(nb.tempo + c->encoders[5] * 2, 60 - (int)nb_bpm(nb.scene.song), 40);
        set_tempo();
        say_value("", (int)nb_bpm(nb.scene.song) + nb.tempo, " BPM");
    }
    for (unsigned layer = 0; layer < NB_LAYERS; ++layer)
        if (pressed & BUTTON(layer_button[layer])) toggle_layer(layer);
    if (own.mode == KEYS_BUILD && (pressed & (BUTTON(OCT_DOWN) | BUTTON(OCT_UP)))) {
        release_keys(); own.mask = 0; own.down = 0; /* um acorde, uma oitava */
    }
    if (pressed & BUTTON(OCT_DOWN)) nb.octave = (int8_t)clamp(nb.octave - 1, -1, 1);
    if (pressed & BUTTON(OCT_UP)) nb.octave = (int8_t)clamp(nb.octave + 1, -1, 1);
    if (pressed & BUTTON(SEQ)) {
        nb.night ^= 1U;
        say(nb.night ? "NOITE INTEIRA: UMA APOS A OUTRA" : "REPETE ESTA MUSICA");
    }
    if (pressed & BUTTON(PLAY)) start();
    play_keys(c->keys, now);
    nb.keys = c->keys;
}
static void leds(void)
{
    uint32_t bits = nb.strum_key != 255 ? 1U << nb.strum_key : 0;
    for (unsigned i = 0; i < 27; ++i) if (nb.key_note[i] != 255) bits |= 1U << i;
    /* As teclas mostram a melodia: da para aprender olhando. */
    if (own.mode == KEYS_BUILD) bits |= own.mask & CHORD_KEYS;
    else if (own.mode) {
        /* Acesas: posicoes com acorde. A que esta tocando apaga. */
        for (unsigned i = 0; i < NB_SLOTS; ++i)
            if (nb_chords[own.bank][i] != NB_EMPTY) bits ^= 1U << white_keys[i];
    } else if (nb.lead_note)
        for (unsigned i = 0; i < NB_KEYS; ++i)
            if (nb_scale_note(&nb.scene, i) + (unsigned)(nb.octave * 12) == nb.lead_note)
                bits |= 1U << white_keys[i];
    uint32_t changed = bits ^ nb.leds;
    for (unsigned key = 0; key < 27; ++key)
        if (changed & (1U << key)) fm1_led_set(key + 14, (bits >> key) & 1U);
    nb.leds = bits;
    bits = (view.playing ? BUTTON(PLAY) : 0) | (nb.night ? BUTTON(SEQ) : 0) |
           (nb.scene.improvise ? BUTTON(ARP) : 0) |
           (own.mode ? BUTTON(GLO) : 0) | (own.mode == KEYS_BUILD ? BUTTON(SAVE) : 0) |
           (pomo.phase && (!pomo.paused || !(fm1_millis() / 500U & 1U)) ? BUTTON(REC) : 0) |
           (nb.octave < 0 ? BUTTON(OCT_DOWN) : nb.octave > 0 ? BUTTON(OCT_UP) : 0);
    for (unsigned i = 0; i < NB_LAYERS; ++i)
        if ((nb.layers >> i) & 1U) bits |= BUTTON(layer_button[i]);
    changed = bits ^ nb.button_leds;
    for (unsigned key = 0; key < 14; ++key)
        if (changed & (1U << key)) fm1_led_set(key, (bits >> key) & 1U);
    nb.button_leds = bits;
}

/* --- Tela ---------------------------------------------------------------- */
#ifdef FM1_HOST_TEST
static char web_knobs[4][2][16];
#endif
/* Tudo o que a tela mostra, copiado uma vez por quadro. */
enum { TOP, PET, CHORD, BAR, TILES, KNOBS, FOOT, REGIONS };
static uint32_t drawn[REGIONS];

static struct { unsigned step, bar, seconds, gone; char knob[4][12]; } frame;
static const char *const pomo_name[] = {"", "FOCO", "PAUSA", "PAUSA LONGA"};

static unsigned nibble(const uint8_t *picture, unsigned at)
{ return picture[at / 2U] >> (at & 1U ? 4 : 0) & 15U; }
/* Mistura dois quadros (mix de 0 a FADE_STEPS) com brilho de 0 a 16. */
static void paint_art(unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t *from,
                      const uint8_t *to, unsigned blend, unsigned light)
{
    if (!paint_rendering) { paint_mark(x, y, w, h); return; }
    if (x >= paint_end || x + w <= paint_x) return;
    unsigned right = x + w < paint_end ? x + w : paint_end, left = x > paint_x ? x : paint_x;
    unsigned first = y < paint_top ? paint_top : y;
    unsigned end = y + h < paint_top + PAINT_ROWS ? y + h : paint_top + PAINT_ROWS;
    for (unsigned row = first; row < end; ++row)
        for (unsigned col = left; col < right; ++col) {
            unsigned at = (row - y) * w + col - x;
            unsigned value = nibble(from, at) * (FADE_STEPS - blend) + nibble(to, at) * blend;
            value = value * light * 17U / (16U * FADE_STEPS);
            paint_pixels[(row - paint_top) * (paint_end - paint_x) + col - paint_x] = GRAY(value);
        }
}
static unsigned pet_wants(uint32_t now)
{
    if (now - nb.boot_ms < COVER_MS + WAKE_MS && !view.playing && !nb.keys) return ART_WAKE;
    if (nb.keys) return ART_PLAY;
    if (pomo.phase > POMO_FOCUS && !pomo.paused) return pomo.phase == POMO_LONG ? ART_FADE : ART_DREAM;
    if (view.playing) {
        unsigned bar = view.play_step / NB_BAR;
        if (!(form[nb.form].layers & DRUMS)) return ART_DREAM;
        if (form[nb.form].part) return bar / 2U & 1U ? ART_DOWN : ART_DREAM;
        return bar & 1U ? ART_DOWN : ART_PLAY;
    }
    if (!pomo.phase && now - pet.touched_ms > SLEEP_MS) return ART_FADE;
    return pet.tick / 40U & 1U ? ART_DOWN : ART_UP; /* respira a cada dois segundos */
}
static void pet_move(uint32_t now, unsigned level)
{
    if (now - pet.tick_ms < 50U) return;
    pet.tick_ms = now;
    ++pet.tick;
    if (pet.cover) {
        /* A capa surge devagar e se desfaz do mesmo jeito. */
        unsigned leaving = now - nb.boot_ms >= COVER_MS && art_frame(ART_WAKE);
        if (leaving) { if (!--pet.cover) { art_cover_free(); full = 1; } }
        else if (art_cover() && pet.cover < 17) ++pet.cover;
    }
    /* Pulsa com o tempo quando toca; flutua um pixel quando espera. */
    pet.bob = (uint8_t)(view.playing ? view.play_step & 1U : pet.tick / 24U & 1U);
    unsigned glow = 13U + (level > 90U ? 3U : level / 30U);
    pet.glow = (uint8_t)(glow > pet.glow ? pet.glow + 1U : glow < pet.glow ? pet.glow - 1U : glow);
    if (pet.mix < FADE_STEPS && pet.from != pet.to) { ++pet.mix; return; }
    pet.from = pet.to; pet.mix = 0;
    unsigned want = pet_wants(now);
    if (art_frame(want)) pet.to = (uint8_t)want;
}
static void draw_pet(void)
{
    const uint8_t *from = art_frame(pet.from), *to = art_frame(pet.to);
    paint_fill(102, 38, 138, 119, BACK);
    if (!from || !to) return;
    paint_art(103, 38U + pet.bob, ART_W, ART_H, from, to, pet.mix, pet.glow);
    /* Particulas de neblina sobem mais depressa quanto mais alto o som. */
    for (unsigned i = 0; i < 9; ++i) {
        unsigned rise = (pet.tick * (1U + i % 3U) / 2U + i * 37U) % 112U;
        unsigned x = 106U + (i * 53U + (rise / 14U + i) % 3U * 2U) % 128U, size = 1U + i % 2U;
        paint_fill(x, 153U - rise, size, size, GRAY(150U - rise));
    }
}
static void draw_cover(void)
{
    const uint8_t *cover = art_cover();
    if (cover) paint_art(0, 0, ART_COVER, ART_COVER, cover, cover, 0, pet.cover - 1U);
    else paint_fill(0, 0, 240, 240, BACK);
}
static unsigned grid_shown(void) { return own.mode && !pomo.held; }
static void draw_grid(void)
{
    char name[16];
    paint_fill(0, 164, 240, 58, BACK);
    for (unsigned i = 0; i < NB_SLOTS; ++i) {
        uint32_t code = nb_chords[own.bank][i];
        unsigned x = 8 + i % 4U * 56U, y = 165 + i / 4U * 14U, filled = code != NB_EMPTY;
        unsigned here = own.mode == KEYS_BUILD ? i == own.at : nb.strum_key == white_keys[i];
        uint16_t face = !here ? BACK : own.mode == KEYS_BUILD ? EMBER : GRAY(220);
        if (here) paint_fill(x - 3, y, 54, 13, face);
        if (filled) own_name(code, name);
        else { name[0] = 0; append(name, (int)i + 1, 0); }
        text(x, y + 3, name, 1, here ? BACK : filled ? GRAY(230) : GRAY(70), face);
    }
}
static void draw_region(unsigned region)
{
    char line[40];
    if (region == TOP) {
        paint_fill(0, 0, 240, 38, BACK);
        text(8, 9, nb_name(nb.scene.song), 2, GRAY(240), BACK);
        line[0] = 0; append(line, nb.scene.song + 1, 0); strcat(line, "/"); append(line, NB_SONGS, 0);
        text(214, 9, line, 1, GRAY(130), BACK);
        text(8, 31, form[nb.form].name, 1, GRAY(170), BACK);
        text(62, 31, nb.scene.improvise ? "MELODIA NOVA" : "", 1, EMBER, BACK);
        text(nb.night ? 154 : 196, 31, nb.night ? "NOITE INTEIRA" : "REPETE", 1, GRAY(130), BACK);
    } else if (region == PET) draw_pet();
    else if (region == CHORD) {
        paint_fill(0, 38, 102, 119, BACK);
        if (pomo.phase) {
            text(8, 50, pomo_name[pomo.phase], 1, EMBER, BACK);
            line[0] = 0;
            if (frame.seconds < 600U) strcat(line, "0");
            append(line, (int)(frame.seconds / 60U), 0);
            strcat(line, frame.seconds % 60U < 10U ? ":0" : ":");
            append(line, (int)(frame.seconds % 60U), 0);
            text(8, 68, line, 3, pomo.paused ? GRAY(110) : GRAY(240), BACK);
            /* Um ponto por foco: feito, em curso ou por fazer. */
            for (unsigned i = 0; i < POMO_ROUNDS; ++i)
                paint_fill(8 + i * 14U, 100, 6, 6, i < pomo.done ? EMBER :
                           i == pomo.done && pomo.phase == POMO_FOCUS ? GRAY(200) : GRAY(48));
        } else {
            nb_chord_name(&nb.scene, frame.bar, line);
            text(8, 74, line, strlen(line) > 3 ? 3 : 4, GRAY(240), BACK);
        }
        if (own.mode) {
            own_name(own.mode == KEYS_BUILD ? own.mask : own.sounding, line);
            text(8, 118, line, 2, EMBER, BACK);
            strcpy(line, "BANCO "); append(line, own.bank + 1, 0); strcat(line, "/"); append(line, NB_BANKS, 0);
            text(8, 140, line, 1, GRAY(130), BACK);
            return;
        }
        for (unsigned i = 0; i < NB_LAYERS; ++i) {
            unsigned on = (nb.layers >> i) & 1U, here = (nb.scene.layers >> i) & 1U;
            paint_fill(8 + i * 16U, 126, 12, 4, on ? here ? GRAY(200) : GRAY(90) : GRAY(32));
        }
        text(8, 136, "CAMADAS", 1, GRAY(100), BACK);
    } else if (region == BAR) {
        paint_fill(8, 158, 224, 2, GRAY(48));
        if (pomo.phase) paint_fill(8, 158, frame.gone, 2, EMBER);
        else if (view.playing) paint_fill(8, 158, (frame.step + 1U) * 7U / 2U, 2, GRAY(220));
    } else if (region >= TILES && region <= KNOBS && grid_shown()) {
        if (region == KNOBS) draw_grid();
    } else if (region == TILES) {
        paint_fill(0, 164, 240, 16, BACK);
        for (unsigned i = 0; i < NB_BARS; ++i) {
            nb_chord_name(&nb.scene, i, line);
            text(8 + i * 28U, 168, line, 1, i == frame.bar ? GRAY(240) : GRAY(100), BACK);
        }
    } else if (region == KNOBS) {
        static const char *const label[4] = {"MELODIA", "TIMBRE", "NEBLINA", "BPM"};
        static const char *const spans_label[3] = {"FOCO", "PAUSA", "LONGA"};
        paint_fill(0, 186, 240, 36, BACK);
        paint_fill(8, 186, 224, 1, GRAY(48));
        for (unsigned i = 0; i < 4; ++i) {
            text(8 + i * 58U, 194, pomo.held && i < 3 ? spans_label[i] : label[i], 1,
                 pomo.held && i < 3 ? EMBER : GRAY(110), BACK);
            text(8 + i * 58U, 208, frame.knob[i], 1, GRAY(240), BACK);
        }
    } else {
        paint_fill(0, 226, 240, 14, BACK);
        text(8, 229, nb.notice ? nb.notice :
             pomo.held ? "GIRE K1, K2 OU K3" :
             nb_chords_failed() ? "NAO GRAVOU: TENTANDO DE NOVO" :
             own.mode == KEYS_CHORDS ? "SAVE MONTA  PRESETS BANCO  GLO SAI" :
             own.mode && own.mask ? "SAVE GRAVA NA POSICAO MARCADA" :
             own.mode ? "TOQUE UM ACORDE E APERTE SAVE" :
             pomo.paused ? "REC CONTINUA  SEGURE: CANCELA" :
             pomo.phase ? "REC PAUSA  SEGURE: CANCELA" :
             view.playing ? "BRANCAS: MELODIA  PRETAS: ACORDES" :
             "PLAY TOCA  SELECT TROCA  REC POMODORO", 1, nb.notice ? EMBER : GRAY(100), BACK);
    }
}
static uint32_t mix(uint32_t seed, const void *data, unsigned bytes)
{
    const uint8_t *p = data;
    while (bytes--) seed = (seed ^ *p++) * 16777619U;
    return seed;
}
static void draw(uint32_t now)
{
    if (nb.notice && now - nb.notice_ms >= 1800U) nb.notice = NULL;
    frame.step = view.play_step;
    frame.bar = view.playing ? view.play_step / NB_BAR : 0;
    unsigned level = 0;
    for (unsigned t = 0; t < NB_LAYERS; ++t) {
        struct groove_view v; groove_get_view(t, 0, &v);
        if (v.level > level) level = v.level;
    }
    pet_move(now, level);
    strcpy(frame.knob[0], nb.scene.improvise ? "NOVA " : "ESCRITA");
    if (nb.scene.improvise) append(frame.knob[0], (int)(nb.scene.seed % 1000U), 0);
    strcpy(frame.knob[1], nb.voice ? "SUSSURRO" : "GUITARRA");
    frame.knob[2][0] = 0; append(frame.knob[2], nb.fog * 10, 0); strcat(frame.knob[2], "%");
    frame.knob[3][0] = 0; append(frame.knob[3], (int)nb_bpm(nb.scene.song) + nb.tempo, 0);
    if (pomo.held)
        for (unsigned i = 0; i < 3; ++i) {
            frame.knob[i][0] = 0; append(frame.knob[i], pomo.minutes[i], 0); strcat(frame.knob[i], " MIN");
        }
    frame.seconds = (pomo.left_ms + 999U) / 1000U;
    frame.gone = 0;
    if (pomo.phase) {
        unsigned total = pomo.minutes[pomo.phase - 1U] * 60U;
        frame.gone = frame.seconds < total ? (total - frame.seconds) * 224U / total : 0;
    }
#ifdef FM1_HOST_TEST
    static const char *const label[4] = {"MELODIA", "TIMBRE", "NEBLINA", "BPM"};
    for (unsigned i = 0; i < 4; ++i) {
        strcpy(web_knobs[i][0], label[i]); strcpy(web_knobs[i][1], frame.knob[i]);
    }
#endif
    uint32_t scene = mix(2166136261U, &nb.scene, sizeof nb.scene) * 31U + nb.form;
    const uint32_t clock = pomo.phase ? (frame.seconds * 8U + pomo.done) * 8U + pomo.phase * 2U + pomo.paused : 0;
    uint32_t mine = 0;
    if (own.mode)
        mine = mix(mix(1U + own.mode, nb_chords[own.bank], sizeof nb_chords[0]),
                   own.mode == KEYS_BUILD ? &own.mask : &own.sounding, 4) * 31U +
               own.bank * 32U + own.at + nb.strum_key * 512U;
    static uint8_t grid;
    if (grid != grid_shown()) { grid = (uint8_t)grid_shown(); full = 1; }
    const uint32_t state[REGIONS] = {
        scene * 2U + nb.night, pet.tick,
        ((scene * 31U + nb.layers) * 8U + frame.bar) * 31U + clock + mine,
        pomo.phase ? 256U + frame.gone : view.playing ? frame.step + 1U : 0,
        scene * 8U + frame.bar, mix(1U + pomo.held, frame.knob, sizeof frame.knob) + mine,
        nb.notice ? mix(3U, nb.notice, (unsigned)strlen(nb.notice)) :
            view.playing + 2U * (pomo.phase != 0) + 4U * pomo.paused + 8U * pomo.held +
            16U * own.mode + 64U * (own.mask != 0) + 128U * (nb_chords_failed() != 0)};
    paint_priority = 0;
    if (pet.cover) {
        if (full || drawn[PET] != pet.cover) { drawn[PET] = pet.cover; draw_cover(); }
        full = 0;
        return;
    }
    for (unsigned region = 0; region < REGIONS; ++region)
        if (full || state[region] != drawn[region]) {
            drawn[region] = state[region];
            draw_region(region);                 /* aqui so marca a area alterada */
        }
    full = 0;
}
static void paint_flush(void)
{
    uint32_t started = fm1_millis();
    paint_rendering = 1;
    for (unsigned visited = 0; visited < PAINT_BANDS; ++visited) {
        int pending = fm1_screen_pending();
        if (pending) { if (pending < 0) full = 1; break; }
        unsigned band = paint_next;
        for (unsigned i = 0; paint_priority && i < PAINT_BANDS; ++i) {
            unsigned candidate = (paint_next + i) % PAINT_BANDS;
            if (paint_priority & (1U << candidate)) { band = candidate; break; }
        }
        paint_next = (band + 1U) % PAINT_BANDS;
        unsigned left = paint_left[band], width = paint_right[band] - left;
        if (left >= paint_right[band]) continue;
        paint_top = band * PAINT_ROWS; paint_x = left; paint_end = left + width;
        memset(paint_pixels, 0, width * PAINT_ROWS * sizeof *paint_pixels);
        if (pet.cover) draw_cover();
        else for (unsigned region = 0; region < REGIONS; ++region) draw_region(region);
        if (fm1_screen_submit(left, paint_top, width, PAINT_ROWS, paint_pixels, width * PAINT_ROWS)) {
            full = 1; /* Falha de transporte: redesenha a tela inteira. */
            break;
        }
        paint_left[band] = FM1_SCREEN_WIDTH; paint_right[band] = 0;
        paint_priority &= ~(1U << band);
        if (fm1_millis() - started >= 4U) break;
    }
    paint_rendering = 0;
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
    memset(&nb, 0, sizeof nb);
    memset(nb.key_note, 255, sizeof nb.key_note);
    nb.strum_key = 255; nb.layers = ALL; nb.fog = NB_FOG;
    pomo_reset();
    memset(&own, 0, sizeof own);
    memset(&view, 0, sizeof view);
    memset(&pet, 0, sizeof pet);
    pet.cover = 1; pet.glow = 13;
    memset(paint_left, FM1_SCREEN_WIDTH, sizeof paint_left);
    memset(paint_right, 0, sizeof paint_right);
    paint_rendering = paint_next = paint_priority = 0;
    full = 1;
#ifndef FM1_HOST_TEST
    __asm__ volatile("" : : "r"(ble_contract)); /* ancora contra o --gc-sections */
#endif
    fm1_controls_init();
    for (unsigned key = 0; key < 41; ++key) fm1_led_set(key, 0);
    fm1_screen_init();
    nb.boot_ms = pet.touched_ms = fm1_millis();
}
void groove_screen_control(void)
{
    struct fm1_controls c;
    fm1_controls_read(&c);
    uint32_t now = fm1_millis();
    if (groove_master_update(c.knob)) {
        static char volume[20];
        strcpy(volume, "VOLUME ");
        append(volume, (int)((fm1_engine_output_level() * 100U + 63U) / 127U), 0);
        if (now - nb.boot_ms > 1000U) say(volume);
    }
    unsigned touched = c.keys || c.buttons;
    for (unsigned i = 0; i < 7; ++i) touched |= c.encoders[i] != 0;
    if (touched) {
        pet.touched_ms = now;
        /* Qualquer gesto ja vale e dispensa a abertura. */
        if (pet.cover) { pet.cover = 0; full = 1; }
    }
    /* Os instrumentos reservam memoria antes da arte. */
    if (nb.ready && !nb.art) { nb.art = 1; art_init(); if (!art_poll()) { pet.cover = 0; full = 1; } }
    else (void)art_poll();
    if (!pet.cover) art_cover_free();
    if (!nb.ready && load()) {
        say("SEM MEMORIA: DESLIGUE E LIGUE");
        nb.buttons = c.buttons;
    }
    groove_get_view(NB_LEAD, 0, &view);
    if (nb.ready) {
        conduct();
        pomo_poll(&c, now);
        own_poll(&c, now);
        controls(&c, now);
        groove_get_view(NB_LEAD, 0, &view);
    }
    /* Nota da melodia que soa agora; a ligadura continua acesa. */
    unsigned step = view.play_step;
    nb.lead_note = 0;
    if (view.playing) {
        while (step && !lead[step].velocity) --step;
        if (step == view.play_step || (lead[step].drums >> 12 & 1U)) nb.lead_note = lead[step].note;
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
int groove_screen_open(unsigned target) { (void)target; return 0; }
int groove_screen_preset(unsigned slot)
{
    if (slot >= NB_SONGS) return -1;
    set_song((int)slot, view.playing);
    return 0;
}
unsigned groove_screen_preset_position(void) { return nb.scene.song | 1U << 8 | 1U << 9; }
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
    memset(state, 0, 8);
    state[0] = (uint8_t)(own.mode | own.at << 2);
    state[1] = nb.scene.song; state[3] = nb.form; state[4] = nb.lead_note;
    state[5] = (uint8_t)(pomo.phase | pomo.paused << 2 | pomo.done << 4);
    state[6] = (uint8_t)((pomo.left_ms + MINUTE - 1U) / MINUTE);
    state[7] = (uint8_t)(nb.octave + 24);
}
#endif
