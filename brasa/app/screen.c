/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRASA, dezembro de 2026: tela RGB565 de noite no Sertao com mascote
 * cangaceiro animado em 3 expressoes (zero RAM heap) e controle ao vivo. */
#include "brasa.h"
#include "bass303.h"
#include "fm1_engine_control.h"
#include "mascot_art.inc"
#include <string.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xf8U) << 8) | (((g) & 0xfcU) << 3) | ((b) >> 3)))

/* Paleta Noite de Fogueira no Sertao (couro, ouro, brasa e mandacaru). */
enum {
    B_BG      = RGB565(12, 7, 5),
    B_PANEL   = RGB565(26, 15, 10),
    B_CARD    = RGB565(36, 21, 14),
    B_BORDER  = RGB565(96, 58, 34),
    B_MUTED   = RGB565(94, 72, 58),
    B_DIM     = RGB565(168, 134, 104),
    B_CREAM   = RGB565(248, 238, 218),
    B_GOLD    = RGB565(246, 198, 82),
    B_LEATHER = RGB565(214, 132, 58),
    B_EMBER   = RGB565(234, 88, 42),
    B_CACTUS  = RGB565(84, 198, 156),
    B_WHITE   = RGB565(255, 250, 240)
};

static const uint16_t layer_color[BR_LAYERS] = {
    B_GOLD,    /* SNF: Sanfona / Rabeca / Pifano */
    B_LEATHER, /* VLA: Viola Caipira */
    B_EMBER,   /* BIX: Baixo / Dub */
    B_CREAM,   /* FOL: Fole / Acordes */
    B_CACTUS,  /* TRI: Triangulo de Ferro */
    B_GOLD     /* ZAB: Zabumba & Bacalhau */
};
static const char *const layer_tag[BR_LAYERS] = {"SNF", "VLA", "BIX", "FOL", "TRI", "ZAB"};
static const char *const layer_label[BR_LAYERS] = {
    "SANFONA", "VIOLA", "BAIXO", "FOLE", "TRIANGULO", "ZABUMBA"
};

/* Fonte 5x7 + glifos m (\x81) e b (\x82) para cifras. */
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
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}
};
static const uint8_t punctuation[][6] = {
    {0x81, 0x7c, 0x04, 0x78, 0x04, 0x78}, /* m */
    {0x82, 0x7f, 0x48, 0x44, 0x44, 0x38}, /* b */
    {'-', 8, 8, 8, 8, 8},     {'/', 0x60, 0x18, 6, 1, 0}, {'+', 8, 8, 0x3e, 8, 8},
    {'#', 0x14, 0x7f, 0x14, 0x7f, 0x14}, {'%', 0x63, 0x13, 8, 0x64, 0x63},
    {':', 0, 0, 0x36, 0x36, 0}, {'.', 0, 0x60, 0x60, 0, 0}, {'!', 0, 0, 0x5f, 0, 0},
    {'*', 0x14, 8, 0x3e, 8, 0x14}
};

/* --- Renderizador por faixas DMA (16 linhas = 7680 bytes) --- */
enum { PAINT_ROWS = 16, PAINT_BANDS = FM1_SCREEN_HEIGHT / PAINT_ROWS };
_Static_assert(FM1_SCREEN_WIDTH * PAINT_ROWS <= FM1_SCREEN_DMA_PIXELS, "LCD band capacity");
static uint16_t paint_pixels[FM1_SCREEN_WIDTH * PAINT_ROWS];
static uint8_t paint_left[PAINT_BANDS], paint_right[PAINT_BANDS];
static unsigned paint_rendering, paint_top, paint_next, paint_x, paint_end;
static uint32_t paint_priority;

static void paint_mark(unsigned x, unsigned y, unsigned w, unsigned h)
{
    if (!w || !h || x >= FM1_SCREEN_WIDTH || y >= FM1_SCREEN_HEIGHT) return;
    if (w > FM1_SCREEN_WIDTH - x) w = FM1_SCREEN_WIDTH - x;
    if (h > FM1_SCREEN_HEIGHT - y) h = FM1_SCREEN_HEIGHT - y;
    for (unsigned b = y / PAINT_ROWS; b <= (y + h - 1U) / PAINT_ROWS; ++b) {
        paint_priority |= 1U << b;
        if (x < paint_left[b]) paint_left[b] = (uint8_t)x;
        if (x + w > paint_right[b]) paint_right[b] = (uint8_t)(x + w);
    }
}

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
    if (first >= end) return;
    unsigned stride = paint_end - paint_x;
    for (unsigned row = first; row < end; ++row) {
        uint16_t *p = paint_pixels + (row - paint_top) * stride + (x - paint_x);
        for (unsigned col = x; col < right; ++col) *p++ = color;
    }
}

static inline void paint_px(int x, int y, uint16_t color)
{
    if (!paint_rendering) return;
    if (x < (int)paint_x || x >= (int)paint_end || y < (int)paint_top || y >= (int)(paint_top + PAINT_ROWS))
        return;
    paint_pixels[(unsigned)(y - (int)paint_top) * (paint_end - paint_x) + (unsigned)(x - (int)paint_x)] = color;
}

/* Estrelinha / faisca de fogueira 5x5 para dar vida ao mascote! */
static void paint_spark(int cx, int cy, uint16_t color, unsigned big)
{
    if (!paint_rendering) return;
    paint_px(cx, cy, B_WHITE);
    paint_px(cx - 1, cy, color); paint_px(cx + 1, cy, color);
    paint_px(cx, cy - 1, color); paint_px(cx, cy + 1, color);
    if (big) {
        paint_px(cx - 2, cy, color); paint_px(cx + 2, cy, color);
        paint_px(cx, cy - 2, color); paint_px(cx, cy + 2, color);
    }
}

/* Decodifica um sprite RLE 16 cores direto da Flash para a faixa DMA atual. */
static void paint_sprite_rle(int dx, int dy, unsigned frame)
{
    if (!paint_rendering) return;
    unsigned f = frame % BR_MASCOT_FRAMES;
    int r0 = dy < (int)paint_top ? (int)paint_top : dy;
    int r1 = dy + (int)BR_SPRITE_SZ < (int)(paint_top + PAINT_ROWS)
           ? dy + (int)BR_SPRITE_SZ : (int)(paint_top + PAINT_ROWS);
    if (r0 >= r1) return;
    unsigned stride = paint_end - paint_x;
    for (int row = r0; row < r1; ++row) {
        unsigned sy = (unsigned)(row - dy);
        const uint8_t *src = br_spr_rle + br_spr_off[f][sy];
        uint16_t *dst = paint_pixels + (unsigned)(row - (int)paint_top) * stride;
        unsigned sx = 0;
        while (sx < BR_SPRITE_SZ) {
            uint8_t tok = *src++;
            unsigned idx = tok & 15U;
            unsigned run = (unsigned)(tok >> 4) + 1U;
            unsigned end_sx = sx + run;
            if (end_sx > BR_SPRITE_SZ) end_sx = BR_SPRITE_SZ;
            if (idx != 0) { /* indice 0 = fundo noite transparente */
                uint16_t col = br_art_pal[idx];
                int wx0 = dx + (int)sx, wx1 = dx + (int)end_sx;
                if (wx1 > (int)paint_x && wx0 < (int)paint_end) {
                    int c0 = wx0 < (int)paint_x ? (int)paint_x : wx0;
                    int c1 = wx1 > (int)paint_end ? (int)paint_end : wx1;
                    for (int c = c0; c < c1; ++c) dst[(unsigned)(c - (int)paint_x)] = col;
                }
            }
            sx = end_sx;
        }
    }
}

static void text(unsigned x, unsigned y, const char *s, unsigned scale, uint16_t color, uint16_t bg)
{
    if (!s || !scale || scale > 4 || x >= FM1_SCREEN_WIDTH || y >= FM1_SCREEN_HEIGHT ||
        7U * scale > FM1_SCREEN_HEIGHT - y)
        return;
    unsigned w = 6U * scale, h = 7U * scale;
    if (paint_rendering && (y >= paint_top + PAINT_ROWS || y + h <= paint_top)) return;
    if (!paint_rendering) {
        unsigned n = (unsigned)strlen(s), avail = (FM1_SCREEN_WIDTH - x) / w;
        if (n > avail) n = avail;
        if (n) paint_mark(x, y, n * w, h);
        return;
    }
    unsigned trans = (bg == 0x0001U);
    for (; *s && x + w <= FM1_SCREEN_WIDTH; ++s, x += w) {
        if (x >= paint_end) break;
        if (x + w <= paint_x) continue;
        char letter = *s >= 'a' && *s <= 'z' ? (char)(*s - 'a' + 'A') : *s;
        static const uint8_t blank[5] = {0};
        const uint8_t *shape = blank;
        if (*s >= '0' && *s <= '9') shape = font[*s - '0'];
        else if (letter >= 'A' && letter <= 'Z') shape = font[10 + letter - 'A'];
        else if (*s != ' ')
            for (unsigned i = 0; i < sizeof punctuation / sizeof punctuation[0]; ++i)
                if ((uint8_t)*s == punctuation[i][0]) { shape = punctuation[i] + 1; break; }
        unsigned r0 = y < paint_top ? paint_top : y;
        unsigned r1 = y + h < paint_top + PAINT_ROWS ? y + h : paint_top + PAINT_ROWS;
        unsigned c0 = x < paint_x ? paint_x : x;
        unsigned c1 = x + w < paint_end ? x + w : paint_end;
        unsigned stride = paint_end - paint_x;
        for (unsigned row = r0; row < r1; ++row) {
            unsigned mask = 1U << ((row - y) / scale);
            uint16_t *p = paint_pixels + (row - paint_top) * stride + (c0 - paint_x);
            for (unsigned col = c0; col < c1; ++col) {
                unsigned k = (col - x) / scale;
                if (k < 5U && (shape[k] & mask)) *p = color;
                else if (!trans) *p = bg;
                ++p;
            }
        }
    }
}

/* --- Controles fisicos do M-VAVE FM-1 --- */
enum { OCT_DOWN, OCT_UP, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC };
#define BTN(b) (1U << (b))
enum { PAGE_SERTAO, PAGE_DUB, PAGES };

static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* EDIT=Sanfona, FX=Viola, SCL=Baixo, ENV=Triangulo, LFO=Zabumba (HOME+ENV ou OCT-/+ = Fole). */
static const uint8_t layer_btn[5] = {EDIT, FX, SCL, ENV, LFO};
static const uint8_t layer_map[5] = {BR_SANFONA, BR_VIOLA, BR_BAIXO, BR_TRIANGULO, BR_ZABUMBA};

enum { COVER_MS = 2200, FILL_HOLD_MS = 220, NOTICE_MS = 2000 };

static struct {
    struct br_scene scene;
    uint8_t ready, page, voice, arp_on, rec_on, armed_part, has_undo;
    uint8_t bass_cut, viola_bright, swing;
    uint8_t fx[4]; /* rev_decay, dly_time, dly_fb, fx_ret */
    uint16_t bpm;
    int8_t octave;
    uint8_t cover, last_step, prev_playing, mascot_frame;
    uint8_t key_note[27];
    uint8_t chord_held[4], chord_key;
    uint32_t buttons, keys, arp_down_ms, boot_ms, notice_ms, frame_ms;
    uint32_t leds, button_leds;
    const char *notice;
    struct groove_view views[BR_LAYERS];
    uint8_t meter[BR_LAYERS];
} br;

static struct groove_step scratch_cells[GROOVE_STEPS];
static struct groove_tuning scratch_tuning[GROOVE_TRACKS];
static unsigned full_redraw = 1;

static int clamp_i(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void say(const char *msg)
{
    br.notice = msg;
    br.notice_ms = fm1_millis();
}

static void append_num(char *dst, int val)
{
    char tmp[12];
    unsigned n = 0;
    if (val < 0) { strcat(dst, "-"); val = -val; }
    do { tmp[n++] = (char)('0' + val % 10); val /= 10; } while (val);
    size_t len = strlen(dst);
    while (n--) dst[len++] = tmp[n];
    dst[len] = 0;
}

static int post_midi(uint8_t a, uint8_t b, uint8_t c, unsigned bytes)
{
    uint8_t m[3] = {a, b, c};
    return groove_midi_local(m, bytes);
}

static void apply_tuning(void)
{
    br_build_tuning(&br.scene, scratch_tuning);
    (void)groove_tuning_apply(scratch_tuning);
}

static void apply_layer_mutes(void)
{
    for (unsigned t = 0; t < BR_LAYERS; ++t) {
        struct groove_view v;
        groove_get_view(t, 0, &v);
        unsigned want_muted = !((br.scene.layers >> t) & 1U);
        if (v.muted != want_muted) groove_mix_toggle(t, 0);
    }
}

static void refresh_layer(unsigned t)
{
    br_cells(&br.scene, t, scratch_cells);
    groove_sequence_replace(t, 0, scratch_cells, GROOVE_STEPS);
}

static void refresh_all(unsigned keep_lead)
{
    for (unsigned t = keep_lead ? 1U : 0U; t < BR_LAYERS; ++t) refresh_layer(t);
}

static void release_live_notes(void)
{
    for (unsigned k = 0; k < 27U; ++k) {
        if (br.key_note[k] < 128U) {
            (void)post_midi(0x80U | (uint8_t)groove_channel(BR_SANFONA), br.key_note[k], 0, 3);
            br.key_note[k] = 255;
        }
    }
    if (br.chord_key < 27U) {
        for (unsigned i = 0; i < 4U; ++i)
            if (br.chord_held[i] < 128U)
                (void)post_midi(0x80U | (uint8_t)groove_channel(BR_VIOLA), br.chord_held[i], 0, 3);
        br.chord_key = 255;
    }
}

static int load_song(unsigned song, unsigned keep_play)
{
    release_live_notes();
    if (br.rec_on) { groove_edit_record(0, BR_SANFONA, 0); br.rec_on = 0; }
    unsigned was_playing = br.views[BR_SANFONA].playing;
    if (was_playing) (void)post_midi(0xfc, 0, 0, 1);

    int err = groove_factory_load(song % BR_SONGS);
    if (err) return err;

    br.scene.song = (uint8_t)(song % BR_SONGS);
    br.scene.part = 0;
    br.scene.layers = (uint8_t)((1U << BR_LAYERS) - 1U);
    br.scene.tuning = BR_TUNE_FITA; /* ja abre com calor de fita do Sertao! */
    br.scene.fill = 0;
    br.scene.shift = 0;
    br.scene.seed = 0;
    br.armed_part = 0;
    br.has_undo = 0;
    br.arp_on = 0;
    br.bpm = (uint16_t)br_bpm(br.scene.song);
    br.swing = (uint8_t)br_swing(br.scene.song);
    br.voice = (uint8_t)br_default_voice(br.scene.song);
    br_defaults(br.scene.song, &br.bass_cut, &br.viola_bright, br.fx);

    groove_arp_set(BR_SANFONA, 0);
    apply_tuning();
    apply_layer_mutes();
    groove_edit_forget_history();

    if (keep_play && was_playing) (void)post_midi(0xfa, 0, 0, 1);
    full_redraw = 1;
    return 0;
}

static void adjust_sertao(unsigned idx, int delta)
{
    if (idx == 0) { /* Timbre FM (SANFONA / RABECA / PIFANO / VIOLA FM) */
        br.voice = (uint8_t)(((int)br.voice + (delta > 0 ? 1 : BR_VOICES - 1)) % BR_VOICES);
        uint8_t patch[156];
        br_lead_voice(br.voice, patch);
        (void)groove_fm_import(BR_SANFONA, patch);
        static char msg[24];
        strcpy(msg, "VOZ "); strcat(msg, br_voice_name(br.voice)); say(msg);
    } else if (idx == 1) { /* Balanco / Swing (0..50%) */
        int next = clamp_i((int)br.swing + delta * 3, 0, 50);
        int diff = next - (int)br.swing;
        if (diff) { br.swing = (uint8_t)next; groove_sequence_setting_edit(0, diff); }
    } else if (idx == 2) { /* Calor / Reverb (0..127) */
        int next = clamp_i((int)br.fx[0] + delta * 5, 0, 127);
        int diff = next - (int)br.fx[0];
        if (diff) {
            br.fx[0] = (uint8_t)next;
            groove_effects_edit(0, diff);
            int ret = clamp_i((int)br.fx[3] + delta * 3, 24, 127);
            int rdiff = ret - (int)br.fx[3];
            if (rdiff) { br.fx[3] = (uint8_t)ret; groove_effects_edit(3, rdiff); }
        }
    } else { /* BPM (64..150) */
        int next = clamp_i((int)br.bpm + delta * 2, 64, 150);
        int diff = next - (int)br.bpm;
        if (diff) { br.bpm = (uint16_t)next; groove_tempo_edit(diff); }
    }
}

static void adjust_dub(unsigned idx, int delta)
{
    if (idx == 0) { /* Eco sincronizado 1/32T..1/4 */
        int next = clamp_i((int)br.fx[1] + delta, GROOVE_DELAY_SYNC, GROOVE_DELAY_LAST);
        int diff = next - (int)br.fx[1];
        if (diff) { br.fx[1] = (uint8_t)next; groove_effects_edit(1, diff); }
    } else if (idx == 1) { /* Feedback Dub */
        int next = clamp_i((int)br.fx[2] + delta * 5, 0, 118);
        int diff = next - (int)br.fx[2];
        if (diff) { br.fx[2] = (uint8_t)next; groove_effects_edit(2, diff); }
    } else if (idx == 2) { /* Corte do Baixo 303 */
        int next = clamp_i((int)br.bass_cut + delta * 5, 16, 120);
        int diff = next - (int)br.bass_cut;
        if (diff) { br.bass_cut = (uint8_t)next; groove_tone_edit(BR_BAIXO, 0, BASS303_CUTOFF, diff); }
    } else { /* Brilho da Viola Karplus-Strong */
        int next = clamp_i((int)br.viola_bright + delta * 5, 18, 127);
        int diff = next - (int)br.viola_bright;
        if (diff) { br.viola_bright = (uint8_t)next; groove_tone_edit(BR_VIOLA, 0, 1, diff); }
    }
}

static void handle_keys(uint32_t keys)
{
    uint32_t changed = keys ^ br.keys;
    if (!changed) return;
    uint8_t lch = (uint8_t)groove_channel(BR_SANFONA);
    uint8_t vch = (uint8_t)groove_channel(BR_VIOLA);

    for (unsigned i = 0; i < BR_KEYS; ++i) {
        unsigned k = white_keys[i];
        uint32_t bit = 1U << k;
        if (!(changed & bit)) continue;
        if (keys & bit) {
            int n = (int)br_scale_note(&br.scene, i) + br.octave * 12;
            uint8_t note = (uint8_t)clamp_i(n, 36, 106);
            br.key_note[k] = note;
            (void)post_midi(0x90U | lch, note, 112, 3);
            if (br.rec_on) br.has_undo = 1;
        } else if (br.key_note[k] < 128U) {
            (void)post_midi(0x80U | lch, br.key_note[k], 0, 3);
            br.key_note[k] = 255;
        }
    }

    for (unsigned i = 0; i < BR_CHORD_KEYS; ++i) {
        unsigned k = black_keys[i];
        uint32_t bit = 1U << k;
        if (!(changed & bit)) continue;
        if (keys & bit) {
            if (br.chord_key < 27U)
                for (unsigned j = 0; j < 4U; ++j)
                    (void)post_midi(0x80U | vch, br.chord_held[j], 0, 3);
            br_strum_notes(&br.scene, i, br.chord_held);
            br.chord_key = (uint8_t)k;
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x90U | vch, br.chord_held[j], 108, 3);
        } else if (br.chord_key == k) {
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x80U | vch, br.chord_held[j], 0, 3);
            br.chord_key = 255;
        }
    }
    br.keys = keys;
}

static void handle_controls(const struct fm1_controls *c, uint32_t now)
{
    uint32_t pressed = c->buttons & ~br.buttons;
    uint32_t released = br.buttons & ~c->buttons;
    unsigned home_held = (c->buttons & BTN(HOME)) != 0;

    if (c->encoders[0]) {
        int next = ((int)br.scene.song + (c->encoders[0] > 0 ? 1 : BR_SONGS - 1)) % BR_SONGS;
        (void)load_song((unsigned)next, 1);
    }
    if (c->encoders[1]) {
        int next = clamp_i((int)br.scene.shift + (c->encoders[1] > 0 ? 1 : -1), -6, 6);
        if (next != br.scene.shift) {
            br.scene.shift = (int8_t)next;
            refresh_all(0);
            apply_tuning();
            static char msg[18];
            strcpy(msg, "TOM "); if (next > 0) strcat(msg, "+");
            append_num(msg, next); strcat(msg, " ST"); say(msg);
        }
    }
    for (unsigned k = 0; k < 4U; ++k) {
        int d = c->encoders[2U + k];
        if (!d) continue;
        if (br.page == PAGE_SERTAO) adjust_sertao(k, d);
        else adjust_dub(k, d);
    }
    if (c->encoders[6]) {
        if (c->encoders[6] > 0) { ++br.scene.seed; say("REPENTE NOVO"); }
        else { br.scene.seed = 0; say("MELODIA ESCRITA"); }
        refresh_layer(BR_SANFONA);
    }

    if (pressed & BTN(PLAY)) {
        if (home_held) {
            (void)post_midi(0xfc, 0, 0, 1);
            (void)post_midi(0xfa, 0, 0, 1);
            say("DO COMECO");
        } else {
            (void)post_midi(br.views[BR_SANFONA].playing ? 0xfc : 0xfa, 0, 0, 1);
        }
    }

    if (pressed & BTN(REC)) {
        br.rec_on = !br.rec_on;
        if (br.rec_on) {
            if (!((br.scene.layers >> BR_SANFONA) & 1U)) {
                br.scene.layers |= 1U << BR_SANFONA;
                apply_layer_mutes();
            }
            groove_edit_record(1, BR_SANFONA, br.views[BR_SANFONA].play_step);
            say("REC SANFONA ATIVO");
        } else {
            groove_edit_record(0, BR_SANFONA, 0);
            say("GRAVACAO SALVA");
        }
    }

    if (pressed & BTN(SEQ)) {
        br.page = (uint8_t)((br.page + 1U) % PAGES);
        say(br.page == PAGE_SERTAO ? "KNOBS: SERTAO" : "KNOBS: DUB");
    }

    if (pressed & BTN(SAVE)) {
        if (br.views[BR_SANFONA].playing) {
            br.armed_part = 1;
            say(br.scene.part ? "PARTE A ARMADA" : "PARTE B ARMADA");
        } else {
            br.scene.part ^= 1U;
            refresh_all(br.rec_on);
            say(br.scene.part ? "PARTE B" : "PARTE A");
        }
    }

    if (pressed & BTN(GLO)) {
        br.scene.tuning = (uint8_t)((br.scene.tuning + 1U) % BR_TUNINGS);
        apply_tuning();
        static char msg[24];
        strcpy(msg, "AFINACAO "); strcat(msg, br_tuning_name(br.scene.tuning)); say(msg);
    }

    if (pressed & BTN(HOME)) {
        if (br.has_undo && groove_edit_undo() == 0) {
            br.has_undo = 0;
            say("DESFEITO");
        } else if (br.scene.seed) {
            br.scene.seed = 0;
            refresh_layer(BR_SANFONA);
            say("MELODIA ESCRITA");
        } else {
            ++br.scene.seed;
            refresh_layer(BR_SANFONA);
            say("REPENTE NOVO");
        }
    }

    if (pressed & BTN(ARP)) br.arp_down_ms = now;
    if ((c->buttons & BTN(ARP)) && br.views[BR_SANFONA].playing && !br.scene.fill &&
        now - br.arp_down_ms >= FILL_HOLD_MS) {
        br.scene.fill = 1;
        refresh_layer(BR_ZABUMBA);
        say("VIRADA ZABUMBA");
    }
    if (released & BTN(ARP)) {
        if (br.scene.fill) {
            br.scene.fill = 0;
            refresh_layer(BR_ZABUMBA);
        } else {
            br.arp_on = !br.arp_on;
            groove_arp_set(BR_SANFONA, br.arp_on);
            say(br.arp_on ? "ARPEJADOR LIGADO" : "ARPEJADOR DESLIG.");
        }
    }

    if ((pressed & (BTN(OCT_DOWN) | BTN(OCT_UP))) &&
        (c->buttons & BTN(OCT_DOWN)) && (c->buttons & BTN(OCT_UP))) {
        br.scene.layers ^= 1U << BR_FOLE;
        apply_layer_mutes();
        say((br.scene.layers & (1U << BR_FOLE)) ? "FOLE ON" : "FOLE OFF");
    } else if (pressed & BTN(OCT_DOWN)) {
        br.octave = (int8_t)clamp_i(br.octave - 1, -2, 2);
        static char msg[16]; strcpy(msg, "OITAVA "); append_num(msg, br.octave); say(msg);
    } else if (pressed & BTN(OCT_UP)) {
        br.octave = (int8_t)clamp_i(br.octave + 1, -2, 2);
        static char msg[16]; strcpy(msg, "OITAVA "); append_num(msg, br.octave); say(msg);
    }

    for (unsigned i = 0; i < 5U; ++i) {
        if (!(pressed & BTN(layer_btn[i]))) continue;
        unsigned layer = (layer_btn[i] == ENV && home_held) ? BR_FOLE : layer_map[i];
        br.scene.layers ^= (uint8_t)(1U << layer);
        apply_layer_mutes();
        static char msg[24];
        strcpy(msg, layer_label[layer]);
        strcat(msg, ((br.scene.layers >> layer) & 1U) ? " ON" : " OFF");
        say(msg);
    }

    handle_keys(c->keys);
    br.buttons = c->buttons;
}

static void conduct(void)
{
    unsigned step = br.views[BR_SANFONA].play_step;
    if (br.views[BR_SANFONA].playing && br.armed_part && step < br.last_step) {
        br.armed_part = 0;
        br.scene.part ^= 1U;
        refresh_all(br.rec_on);
        say(br.scene.part ? "PARTE B" : "PARTE A");
    }
    br.last_step = (uint8_t)step;
}

/* Escolhe a expressao do mascote cangaceiro (0=aberto, 1=fechado curtindo, 2=sonhando). */
static unsigned choose_mascot_frame(uint32_t now)
{
    if (br.keys || br.scene.fill || br.rec_on) return 0; /* alerta e feliz tocando! */
    if (!br.views[BR_SANFONA].playing) {
        /* Parado: sonhando com piscadas suaves. */
        return ((now / 1800U) % 5U == 0) ? 1U : 2U;
    }
    unsigned bar = (br.views[BR_SANFONA].play_step / BR_BAR) % BR_BARS;
    if (br.scene.part) return ((br.views[BR_SANFONA].play_step / 8U) & 1U) ? 1U : 0U;
    if (bar == 1 || bar == 3) return 1U; /* olhos fechados curtindo o baiao! */
    return 0U;
}

static void update_leds(uint32_t now)
{
    uint32_t bl = 0, kl = br.keys;
    if (br.views[BR_SANFONA].playing) bl |= BTN(PLAY);
    if (br.rec_on && ((now / 180U) & 1U)) bl |= BTN(REC);
    if (br.arp_on || br.scene.fill) bl |= BTN(ARP);
    if (br.scene.part || (br.armed_part && ((now / 160U) & 1U))) bl |= BTN(SAVE);
    if (br.scene.tuning != BR_TUNE_12TET) bl |= BTN(GLO);
    if (br.page != PAGE_SERTAO) bl |= BTN(SEQ);
    if (br.octave < 0) bl |= BTN(OCT_DOWN);
    if (br.octave > 0) bl |= BTN(OCT_UP);
    for (unsigned i = 0; i < 5U; ++i)
        if ((br.scene.layers >> layer_map[i]) & 1U) bl |= BTN(layer_btn[i]);

    if (br.views[BR_SANFONA].playing)
        kl |= 1U << white_keys[br.views[BR_SANFONA].play_step % 16U];

    for (unsigned b = 0; b < 14U; ++b) {
        uint32_t bit = 1U << b;
        if ((bl ^ br.button_leds) & bit) fm1_led_set(b, (bl & bit) != 0);
    }
    for (unsigned k = 0; k < 27U; ++k) {
        uint32_t bit = 1U << k;
        if ((kl ^ br.leds) & bit) fm1_led_set(14U + k, (kl & bit) != 0);
    }
    br.button_leds = bl;
    br.leds = kl;
}

/* --- Capa 240x240 do Cangaceiro em cores reais (zero RAM heap) --- */
static void draw_cover(uint32_t now)
{
    (void)now;
    if (!paint_rendering) {
        paint_mark(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT);
        return;
    }
    unsigned stride = paint_end - paint_x;
    unsigned r_end = paint_top + PAINT_ROWS;
    if (r_end > FM1_SCREEN_HEIGHT) r_end = FM1_SCREEN_HEIGHT;
    for (unsigned y = paint_top; y < r_end; ++y) {
        const uint8_t *src = br_cover_rle + br_cover_off[y];
        uint16_t *dst = paint_pixels + (y - paint_top) * stride;
        unsigned x = 0;
        while (x < FM1_SCREEN_WIDTH) {
            uint8_t tok = *src++;
            uint16_t col = br_art_pal[tok & 15U];
            unsigned run = (unsigned)(tok >> 4) + 1U;
            unsigned seg_end = x + run;
            if (seg_end > FM1_SCREEN_WIDTH) seg_end = FM1_SCREEN_WIDTH;
            if (seg_end > paint_x && x < paint_end) {
                unsigned c0 = x < paint_x ? paint_x : x;
                unsigned c1 = seg_end > paint_end ? paint_end : seg_end;
                for (unsigned c = c0; c < c1; ++c) dst[c - paint_x] = col;
            }
            x = seg_end;
        }
    }
    /* Faixa de couro e ouro na base da capa com o titulo BRASA. */
    paint_fill(0, 198, FM1_SCREEN_WIDTH, 42, B_PANEL);
    paint_fill(0, 198, FM1_SCREEN_WIDTH, 2, B_GOLD);
    text(75, 204, "BRASA", 3, B_GOLD, B_PANEL);
    text(45, 228, "SERTAO LO-FI  M-VAVE FM-1", 1, B_CREAM, B_PANEL);
}

static void draw_card(unsigned idx, const char *label, const char *val, unsigned pct, uint16_t accent)
{
    unsigned x = 6U + idx * 58U;
    unsigned y = 190U;
    paint_fill(x, y, 54, 31, B_CARD);
    paint_fill(x, y, 54, 1, B_BORDER);
    text(x + 3, y + 3, label, 1, B_DIM, B_CARD);
    text(x + 3, y + 12, val, 1, B_CREAM, B_CARD);
    paint_fill(x + 3, y + 24, 48, 4, B_BG);
    unsigned w = pct * 48U / 100U;
    if (w > 48U) w = 48U;
    if (w) paint_fill(x + 3, y + 24, w, 4, accent);
}

static void draw_main(uint32_t now)
{
    static const char *const sync_names[9] = {
        "1/32T", "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/8D", "1/4"
    };
    paint_fill(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT, B_BG);

    /* --- Cabecalho de couro e ouro (y = 0..32) --- */
    paint_fill(0, 0, FM1_SCREEN_WIDTH, 32, B_PANEL);
    paint_fill(0, 32, FM1_SCREEN_WIDTH, 1, B_BORDER);
    text(6, 4, br_name(br.scene.song), 2, B_CREAM, B_PANEL);
    text(6, 21, br_rhythm(br.scene.song), 1, B_GOLD, B_PANEL);

    char buf[16];
    buf[0] = (char)('1' + br.scene.song); buf[1] = '/'; buf[2] = '8'; buf[3] = 0;
    text(142, 6, buf, 1, B_DIM, B_PANEL);

    uint16_t b_bg = br.rec_on ? B_EMBER : br.scene.part ? B_CACTUS : B_GOLD;
    uint16_t b_fg = br.rec_on ? B_WHITE : B_BG;
    paint_fill(164, 4, 44, 11, b_bg);
    text(167, 6, br.rec_on ? " REC  " : br.scene.part ? "PART B" : "PART A", 1, b_fg, b_bg);

    buf[0] = 0; append_num(buf, (int)br.bpm);
    text(214, 6, buf, 1, B_CREAM, B_PANEL);
    text(164, 20, br_tuning_name(br.scene.tuning), 1,
         br.scene.tuning ? B_LEATHER : B_DIM, B_PANEL);
    if (br.arp_on) text(212, 20, "ARP", 1, B_CACTUS, B_PANEL);
    else if (br.scene.fill) text(208, 20, "FILL", 1, B_GOLD, B_PANEL);

    /* --- Coluna Esquerda: Cifra, progressao e 6 VU meters do Sertao --- */
    unsigned bar = (br.views[BR_SANFONA].play_step / BR_BAR) % BR_BARS;
    char cname[10];
    br_chord_name(&br.scene, bar, cname);
    text(8, 38, cname, 3, B_GOLD, B_BG);

    for (unsigned b = 0; b < BR_BARS; ++b) {
        br_chord_name(&br.scene, b, cname);
        cname[4] = 0;
        text(8U + b * 27U, 64, cname, 1, (b == bar) ? B_CREAM : B_MUTED, B_BG);
    }

    for (unsigned t = 0; t < BR_LAYERS; ++t) {
        unsigned y = 80U + t * 13U;
        unsigned on = (br.scene.layers >> t) & 1U;
        paint_fill(8, y + 1, 4, 6, on ? layer_color[t] : B_BORDER);
        text(15, y, layer_tag[t], 1, on ? B_CREAM : B_MUTED, B_BG);
        paint_fill(38, y + 1, 74, 6, B_PANEL);
        if (on) {
            unsigned bw = (unsigned)br.meter[t] * 72U / 127U;
            if (bw < 3U) bw = 3U;
            if (bw > 72U) bw = 72U;
            paint_fill(39, y + 2, bw, 4, layer_color[t]);
        }
    }

    /* --- Mascote Cangaceiro Animado em 112x112 + Faiscas de Fogueira! --- */
    int bob = (br.views[BR_SANFONA].playing && br.meter[BR_ZABUMBA] > 64) ? -2 : 0;
    paint_sprite_rle(122, 42 + bob, br.mascot_frame);

    /* Faiscas douradas cintilando ao redor do chapeu de couro no embalo. */
    unsigned sp = (now / 240U) & 3U;
    paint_spark(124, 52 + (int)(sp & 1U) * 2, B_GOLD, sp == 0);
    paint_spark(230, 62 - (int)(sp & 1U) * 2, B_LEATHER, sp == 2);
    paint_spark(126, 144, B_EMBER, sp == 1);
    paint_spark(228, 138, B_GOLD, sp == 3);

    /* --- Barra de progresso (64 passos / 4 compassos) --- */
    paint_fill(8, 166, 224, 4, B_PANEL);
    for (unsigned b = 1; b < 4U; ++b) paint_fill(8U + b * 56U, 166, 1, 4, B_BORDER);
    unsigned pw = (br.views[BR_SANFONA].play_step + 1U) * 224U / GROOVE_STEPS;
    if (pw > 224U) pw = 224U;
    paint_fill(8, 166, pw, 4, B_GOLD);

    /* --- Abas SERTAO / DUB (y = 176..186) --- */
    static const char *const tabs[PAGES] = {"SERTAO", "DUB"};
    for (unsigned p = 0; p < PAGES; ++p) {
        unsigned tx = 8U + p * 56U;
        unsigned act = (p == br.page);
        if (act) paint_fill(tx - 2U, 175, 44, 10, B_CARD);
        text(tx, 177, tabs[p], 1, act ? B_GOLD : B_DIM, act ? B_CARD : B_BG);
    }
    text(124, 177, "SEQ:PAG  GLO:FITA", 1, B_MUTED, B_BG);

    /* --- 4 Cartoes K1..K4 --- */
    char v[12];
    if (br.page == PAGE_SERTAO) {
        draw_card(0, "VOZ", br_voice_name(br.voice), (br.voice + 1U) * 25U, B_GOLD);
        v[0] = 0; append_num(v, br.swing); strcat(v, "%");
        draw_card(1, "BALANC", v, br.swing * 2U, B_LEATHER);
        v[0] = 0; append_num(v, br.fx[0] * 100 / 127); strcat(v, "%");
        draw_card(2, "CALOR", v, br.fx[0] * 100U / 127U, B_EMBER);
        v[0] = 0; append_num(v, (int)br.bpm);
        draw_card(3, "BPM", v, (br.bpm - 64U) * 100U / 86U, B_CACTUS);
    } else {
        unsigned sidx = br.fx[1] >= GROOVE_DELAY_SYNC && br.fx[1] <= GROOVE_DELAY_LAST
                      ? (br.fx[1] - GROOVE_DELAY_SYNC) : 5U;
        draw_card(0, "ECO", sync_names[sidx], sidx * 100U / 8U, B_CACTUS);
        v[0] = 0; append_num(v, br.fx[2] * 100 / 127); strcat(v, "%");
        draw_card(1, "REPETE", v, br.fx[2] * 100U / 127U, B_GOLD);
        v[0] = 0; append_num(v, br.bass_cut);
        draw_card(2, "BAIXO", v, br.bass_cut * 100U / 127U, B_EMBER);
        v[0] = 0; append_num(v, br.viola_bright);
        draw_card(3, "VIOLA", v, br.viola_bright * 100U / 127U, B_LEATHER);
    }

    /* --- Rodape (y = 228..236) --- */
    if (br.notice && now - br.notice_ms < NOTICE_MS) {
        text(6, 228, br.notice, 1, B_GOLD, B_BG);
    } else {
        br.notice = NULL;
        text(6, 228, br.views[BR_SANFONA].playing
             ? "SOLO:BRANCAS  VIOLA:PRETAS  REC:GRAVA"
             : "APERTE PLAY  SELECT:NOITE  SEQ:DUB", 1, B_DIM, B_BG);
    }
}

static void render_scene(uint32_t now)
{
    if (br.cover) draw_cover(now);
    else draw_main(now);
}

static void paint_flush(uint32_t now)
{
    if (full_redraw) {
        paint_mark(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT);
        full_redraw = 0;
    }
    while (paint_priority && fm1_screen_pending() == 0) {
        unsigned b = paint_next;
        paint_next = (paint_next + 1U) % PAINT_BANDS;
        if (!(paint_priority & (1U << b))) continue;
        paint_priority &= ~(1U << b);
        unsigned x = paint_left[b], end = paint_right[b];
        paint_left[b] = FM1_SCREEN_WIDTH;
        paint_right[b] = 0;
        if (end <= x) continue;
        paint_rendering = 1;
        paint_top = b * PAINT_ROWS;
        paint_x = x;
        paint_end = end;
        render_scene(now);
        paint_rendering = 0;
        (void)fm1_screen_submit(x, paint_top, end - x, PAINT_ROWS, paint_pixels, (end - x) * PAINT_ROWS);
    }
}

#ifndef FM1_HOST_TEST
static void *const ble_contract[] = {
    (void *)fm1_ble_scan, (void *)fm1_ble_connect, (void *)fm1_ble_disconnect,
    (void *)fm1_ble_get_status, (void *)fm1_ble_get_device,
    (void *)fm1_bluetooth_get_status
};
#endif

void groove_screen_init(void)
{
    memset(&br, 0, sizeof br);
    memset(br.key_note, 255, sizeof br.key_note);
    br.chord_key = 255;
    br.cover = 1;
    br.scene.layers = (uint8_t)((1U << BR_LAYERS) - 1U);
    br.scene.tuning = BR_TUNE_FITA;
    memset(paint_left, FM1_SCREEN_WIDTH, sizeof paint_left);
    memset(paint_right, 0, sizeof paint_right);
    paint_rendering = paint_next = paint_priority = 0;
    full_redraw = 1;
#ifndef FM1_HOST_TEST
    __asm__ volatile("" : : "r"(ble_contract));
#endif
    fm1_controls_init();
    for (unsigned k = 0; k < 41U; ++k) fm1_led_set(k, 0);
    fm1_screen_init();
    br.boot_ms = br.frame_ms = fm1_millis();
}

static unsigned vu_curve(unsigned raw)
{
    if (!raw) return 0;
    if (raw <= 16U) return 18U + raw * 4U;
    if (raw <= 48U) return 82U + (raw - 16U);
    unsigned v = 114U + (raw - 48U) / 6U;
    return v > 127U ? 127U : v;
}

void groove_screen_control(void)
{
    struct fm1_controls c;
    fm1_controls_read(&c);
    uint32_t now = fm1_millis();

    if (groove_master_update(c.knob) && now - br.boot_ms > 1000U) {
        static char vol[20];
        strcpy(vol, "VOLUME ");
        append_num(vol, (int)((fm1_engine_output_level() * 100U + 63U) / 127U));
        strcat(vol, "%");
        say(vol);
        full_redraw = 1;
    }

    unsigned touched = c.keys || c.buttons;
    for (unsigned i = 0; i < 7U; ++i) touched |= (c.encoders[i] != 0);
    if (br.cover && (touched || now - br.boot_ms >= COVER_MS)) {
        br.cover = 0;
        full_redraw = 1;
    }

    if (!br.ready) {
        if (load_song(0, 0) == 0) br.ready = 1;
        else { say("SEM MEMORIA: REINICIE"); br.buttons = c.buttons; }
    }

    for (unsigned t = 0; t < BR_LAYERS; ++t) {
        groove_get_view(t, 0, &br.views[t]);
        unsigned curved = vu_curve(br.views[t].level);
        if (curved > br.meter[t]) br.meter[t] = (uint8_t)curved;
    }

    if (br.ready) {
        conduct();
        handle_controls(&c, now);
        for (unsigned t = 0; t < BR_LAYERS; ++t) groove_get_view(t, 0, &br.views[t]);
        br.mascot_frame = (uint8_t)choose_mascot_frame(now);
    }

    if (br.views[BR_SANFONA].playing != br.prev_playing) {
        br.prev_playing = br.views[BR_SANFONA].playing;
        full_redraw = 1;
    }

    if (touched) {
        full_redraw = 1;
        br.frame_ms = now;
    } else if (now - br.frame_ms >= 33U) {
        br.frame_ms = now;
        for (unsigned t = 0; t < BR_LAYERS; ++t)
            br.meter[t] = (uint8_t)(br.meter[t] > 7U ? br.meter[t] - 7U : 0U);
        if (br.cover) full_redraw = 1;
        else {
            paint_mark(0, 33, FM1_SCREEN_WIDTH, 140);
            if (br.notice && now - br.notice_ms >= NOTICE_MS)
                paint_mark(0, 224, FM1_SCREEN_WIDTH, 16);
        }
    }
    update_leds(now);
    paint_flush(now);
}

void groove_screen_tap(uint32_t now)
{
    int bpm = groove_tempo_tap(now);
    if (bpm >= 64 && bpm <= 150) br.bpm = (uint16_t)bpm;
}

void groove_screen_mmc(unsigned command)
{
    unsigned stop = command == 1 || command == 9;
    unsigned play = command == 2 || command == 3;
    if (stop || play) (void)post_midi(stop ? 0xfc : 0xfb, 0, 0, 1);
}

#ifdef FM1_HOST_TEST
static const char web_knobs[4][2][12] = {
    {"VOZ", "FM"}, {"BALANCO", "SWG"}, {"CALOR", "REV"}, {"BPM", "SERTAO"}
};
int groove_screen_open(unsigned target) { (void)target; return 0; }
int groove_screen_preset(unsigned slot)
{
    if (slot >= BR_SONGS) return -1;
    return load_song(slot, br.views[BR_SANFONA].playing);
}
unsigned groove_screen_preset_position(void) { return br.scene.song | (1U << 8) | (1U << 9); }
void groove_screen_web_fine(unsigned fine) { (void)fine; }
unsigned groove_screen_web_context(void) { return 1; }
unsigned groove_screen_web_mask(void) { return 15; }
const void *groove_screen_web_targets(void) { return web_knobs; }
unsigned groove_screen_web_target_count(void) { return 0; }
int groove_screen_web_adjust(unsigned context, unsigned action, unsigned index, unsigned owner, int delta)
{ (void)context; (void)owner; return !action && index < 4 && delta ? (int)index + 3 : -1; }
const char *groove_screen_web_knobs(void) { return &web_knobs[0][0][0]; }
unsigned groove_screen_web_first(void) { return br.views[BR_SANFONA].play_step & ~15U; }
int groove_screen_web_step(unsigned step, unsigned toggle) { (void)step; (void)toggle; return -1; }
void groove_screen_snapshot(uint8_t state[8])
{
    memset(state, 0, 8);
    state[0] = br.page;
    state[1] = br.scene.song;
    state[2] = br.scene.tuning;
    state[3] = br.scene.part;
    state[4] = br.voice;
    state[5] = br.mascot_frame;
    state[6] = br.rec_on | (br.arp_on << 1) | (br.scene.fill << 2);
    state[7] = (uint8_t)(br.octave + 24);
}
#endif
