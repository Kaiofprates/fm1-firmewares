/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* TRIA, dezembro de 2026: estetica dada-pitagocubista em preto e branco
 * (bolas polka-dot, triangulos concentricos e inversao de polaridade ao vivo)
 * + controle microtonal 24-TET com traste +50c em tempo real no M-VAVE FM-1. */
#include "tria.h"
#include "bass303.h"
#include "fm1_engine_control.h"
#include "cover_art.inc"
#include <string.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xf8U) << 8) | (((g) & 0xfcU) << 3) | ((b) >> 3)))

/* Paleta TRIA: preto puro, branco giz e ocre-ouro (#E0A931) da capa oficial. */
enum {
    K_BLACK      = RGB565(8, 8, 8),
    K_DARK       = RGB565(28, 28, 28),
    K_MID        = RGB565(102, 102, 102),
    K_SOFT       = RGB565(178, 178, 178),
    K_WHITE      = RGB565(252, 252, 250),
    K_OCHRE      = RGB565(224, 169, 49),
    K_OCHRE_DIM  = RGB565(184, 134, 34),
    K_OCHRE_DARK = RGB565(112, 82, 20)
};

struct tr_theme {
    uint16_t bg, fg, card, dot, dim, mid, accent;
};

static struct tr_theme theme_for(unsigned inv)
{
    if (!inv) {
        /* Modo escuro: preto com bolas brancas/cinza e transferidor ocre-ouro. */
        struct tr_theme t = {K_BLACK, K_WHITE, K_DARK, RGB565(56, 56, 56), K_SOFT, K_MID, K_OCHRE};
        return t;
    }
    /* Modo ocre (espelhando a capa enviada!): fundo ocre-ouro com bolas e triangulo P&B. */
    struct tr_theme t = {K_OCHRE, K_BLACK, K_WHITE, K_OCHRE_DIM, K_OCHRE_DARK, K_OCHRE_DARK, K_WHITE};
    return t;
}

static const char *const layer_tag[TR_LAYERS] = {"G24", "CTR", "B30", "BLC", "PSG", "BAT"};
static const char *const layer_label[TR_LAYERS] = {
    "GUITARRA 24", "CONTRA FM", "BAIXO RAT", "BLOCO 24", "CHIP PSG", "BATERIA"
};

/* Fonte 5x7 + glifos microtonais: \x83 = quarto-sustenido, \x84 = quarto-bemol. */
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
    {0x83, 0x14, 0x14, 0x7f, 0x14, 0x14}, /* quarto-sustenido (haste simples + 2 barras) */
    {0x84, 0x38, 0x44, 0x44, 0x48, 0x7f}, /* quarto-bemol (bemol espelhado) */
    {'-', 8, 8, 8, 8, 8},     {'/', 0x60, 0x18, 6, 1, 0}, {'+', 8, 8, 0x3e, 8, 8},
    {'#', 0x14, 0x7f, 0x14, 0x7f, 0x14}, {'%', 0x63, 0x13, 8, 0x64, 0x63},
    {':', 0, 0, 0x36, 0x36, 0}, {'.', 0, 0x60, 0x60, 0, 0}, {'!', 0, 0, 0x5f, 0, 0},
    {'*', 0x14, 8, 0x3e, 8, 0x14}, {'|', 0, 0, 0x7f, 0, 0}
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

static void paint_disc(int cx, int cy, int r, uint16_t color)
{
    if (!paint_rendering) return;
    if (cy + r < (int)paint_top || cy - r >= (int)(paint_top + PAINT_ROWS)) return;
    int r2 = r * r;
    int y0 = cy - r < (int)paint_top ? (int)paint_top : cy - r;
    int y1 = cy + r >= (int)(paint_top + PAINT_ROWS) ? (int)(paint_top + PAINT_ROWS) - 1 : cy + r;
    for (int y = y0; y <= y1; ++y) {
        int dy2 = (y - cy) * (y - cy);
        for (int x = cx - r; x <= cx + r; ++x)
            if ((x - cx) * (x - cx) + dy2 <= r2) paint_px(x, y, color);
    }
}

static void paint_ring(int cx, int cy, int r, uint16_t color)
{
    if (!paint_rendering) return;
    if (cy + r < (int)paint_top || cy - r >= (int)(paint_top + PAINT_ROWS)) return;
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        paint_px(cx + x, cy + y, color); paint_px(cx + y, cy + x, color);
        paint_px(cx - y, cy + x, color); paint_px(cx - x, cy + y, color);
        paint_px(cx - x, cy - y, color); paint_px(cx - y, cy - x, color);
        paint_px(cx + y, cy - x, color); paint_px(cx + x, cy - y, color);
        ++y;
        if (err < 0) err += 2 * y + 1;
        else { --x; err += 2 * (y - x) + 1; }
    }
}

/* Linha Bresenham com espessura 1..3 px. */
static void paint_line(int x0, int y0, int x1, int y1, uint16_t color, int thick)
{
    if (!paint_rendering) return;
    int miny = (y0 < y1 ? y0 : y1) - thick;
    int maxy = (y0 > y1 ? y0 : y1) + thick;
    if (maxy < (int)paint_top || miny >= (int)(paint_top + PAINT_ROWS)) return;
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        if (thick <= 1) paint_px(x0, y0, color);
        else {
            paint_px(x0, y0, color); paint_px(x0 + 1, y0, color);
            paint_px(x0, y0 + 1, color);
            if (thick >= 3) { paint_px(x0 - 1, y0, color); paint_px(x0, y0 - 1, color); }
        }
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

/* Triangulo preenchido recortado diretamente na faixa DMA atual (O(16) linhas). */
static void paint_tri_fill(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color)
{
    if (!paint_rendering) return;
    /* Ordena vertices por Y: y0 <= y1 <= y2 */
    int tx, ty;
    if (y0 > y1) { tx = x0; ty = y0; x0 = x1; y0 = y1; x1 = tx; y1 = ty; }
    if (y1 > y2) { tx = x1; ty = y1; x1 = x2; y1 = y2; x2 = tx; y2 = ty; }
    if (y0 > y1) { tx = x0; ty = y0; x0 = x1; y0 = y1; x1 = tx; y1 = ty; }
    if (y2 < (int)paint_top || y0 >= (int)(paint_top + PAINT_ROWS) || y0 == y2) return;
    int rs = y0 < (int)paint_top ? (int)paint_top : y0;
    int re = y2 >= (int)(paint_top + PAINT_ROWS) ? (int)(paint_top + PAINT_ROWS) - 1 : y2;
    for (int y = rs; y <= re; ++y) {
        int xa = x0 + (x2 - x0) * (y - y0) / (y2 - y0);
        int xb;
        if (y < y1 && y1 != y0) xb = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
        else if (y2 != y1) xb = x1 + (x2 - x1) * (y - y1) / (y2 - y1);
        else xb = x1;
        if (xa > xb) { tx = xa; xa = xb; xb = tx; }
        for (int x = xa; x <= xb; ++x) paint_px(x, y, color);
    }
}

static void paint_tri_outline(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color, int thick)
{
    paint_line(x0, y0, x1, y1, color, thick);
    paint_line(x1, y1, x2, y2, color, thick);
    paint_line(x2, y2, x0, y0, color, thick);
}

static void paint_box_outline(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t border, uint16_t fill)
{
    paint_fill(x, y, w, h, fill);
    paint_fill(x, y, w, 1, border);
    paint_fill(x, y + h - 1U, w, 1, border);
    paint_fill(x, y, 1, h, border);
    paint_fill(x + w - 1U, y, 1, h, border);
}

/* Campo de bolas polka-dot em malha hexagonal (assinatura Angine de Poitrine!). */
static void paint_polka_field(int x0, int y0, int x1, int y1, int sp, int rad, uint16_t color)
{
    if (!paint_rendering) return;
    if (y1 < (int)paint_top || y0 >= (int)(paint_top + PAINT_ROWS)) return;
    int row_idx = 0;
    for (int cy = y0; cy <= y1; cy += sp, ++row_idx) {
        if (cy + rad < (int)paint_top || cy - rad >= (int)(paint_top + PAINT_ROWS)) continue;
        int ox = (row_idx & 1) ? sp / 2 : 0;
        for (int cx = x0 + ox; cx <= x1; cx += sp) paint_disc(cx, cy, rad, color);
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
enum { PAGE_MICRO, PAGE_FASE, PAGE_ECO, PAGES };

static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* Botoes de mute rapido: EDIT=Guitarra24, FX=ContraFM, SCL=BaixoRAT, ENV=Blocos24, LFO=Bateria (HOME+ENV=PSG). */
static const uint8_t layer_btn[5] = {EDIT, FX, SCL, ENV, LFO};
static const uint8_t layer_map[5] = {TR_GUIT, TR_CONTRA, TR_BASS, TR_CHORD, TR_DRUMS};

enum { COVER_MS = 2200, FILL_HOLD_MS = 220, NOTICE_MS = 2000 };

static struct {
    struct tr_scene scene;
    uint8_t ready, page, voice, arp_on, rec_on, alt_hold, has_undo, polarity;
    uint8_t bright, drive, swing;
    uint8_t fx[4]; /* rev_decay, dly_time, dly_fb, fx_ret */
    uint16_t bpm;
    int8_t octave;
    uint8_t cover, prev_playing, active_alt_flash, active_pc;
    uint8_t key_note[27];
    uint8_t chord_held[4], chord_key;
    uint32_t buttons, keys, arp_down_ms, boot_ms, notice_ms, frame_ms;
    uint32_t leds, button_leds;
    const char *notice;
    struct groove_view views[TR_LAYERS];
    uint8_t meter[TR_LAYERS];
    uint16_t guit_alt_mask; /* quais passos do compasso atual tem GROOVE_STEP_ALT (+50c) */
} tr;

static struct groove_step scratch_cells[GROOVE_STEPS];
static struct groove_tuning scratch_tuning[GROOVE_TRACKS];
static unsigned full_redraw = 1;

static int clamp_i(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void say(const char *msg)
{
    tr.notice = msg;
    tr.notice_ms = fm1_millis();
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
    tr_build_tuning(&tr.scene, scratch_tuning);
    (void)groove_tuning_apply(scratch_tuning);
}

static void apply_lengths(void)
{
    for (unsigned t = 0; t < TR_LAYERS; ++t)
        groove_sequence_length_set(t, tr_track_length(&tr.scene, t));
}

static void apply_layer_mutes(void)
{
    for (unsigned t = 0; t < TR_LAYERS; ++t) {
        struct groove_view v;
        groove_get_view(t, 0, &v);
        unsigned want_muted = !((tr.scene.layers >> t) & 1U);
        if (v.muted != want_muted) groove_mix_toggle(t, 0);
    }
}

static void refresh_layer(unsigned t)
{
    tr_cells(&tr.scene, t, scratch_cells);
    groove_sequence_replace(t, 0, scratch_cells, GROOVE_STEPS);
}

static void refresh_all(unsigned keep_guit)
{
    for (unsigned t = keep_guit ? 1U : 0U; t < TR_LAYERS; ++t)
        refresh_layer(t);
}

static void release_live_notes(void)
{
    for (unsigned k = 0; k < 27U; ++k) {
        if (tr.key_note[k] < 128U) {
            (void)post_midi(0x80U | (uint8_t)groove_channel(TR_GUIT), tr.key_note[k], 0, 3);
            tr.key_note[k] = 255;
        }
    }
    if (tr.chord_key < 27U) {
        for (unsigned i = 0; i < 4U; ++i)
            if (tr.chord_held[i] < 128U)
                (void)post_midi(0x80U | (uint8_t)groove_channel(TR_CHORD), tr.chord_held[i], 0, 3);
        tr.chord_key = 255;
    }
}

static int load_ritual(unsigned ritual, unsigned keep_play)
{
    release_live_notes();
    if (tr.rec_on) { groove_edit_record(0, TR_GUIT, 0); tr.rec_on = 0; }
    unsigned was_playing = tr.views[TR_GUIT].playing;
    if (was_playing) (void)post_midi(0xfc, 0, 0, 1);

    int err = groove_factory_load(ritual % TR_RITUALS);
    if (err) return err;

    tr.scene.ritual = (uint8_t)(ritual % TR_RITUALS);
    tr.scene.phase = 2; /* Comeca em FASE 3 (Tria completa) */
    tr.scene.layers = tr_phase_mask(2);
    tr.scene.tuning = (uint8_t)tr_default_tuning(tr.scene.ritual);
    tr.scene.micro_depth = 100;
    tr.scene.density = 4;
    tr.scene.poly_mode = 1;
    tr.scene.fill = 0;
    tr.scene.shift = 0;
    tr.scene.seed = 0;
    tr.polarity = (uint8_t)tr_default_polarity(tr.scene.ritual);
    tr.has_undo = 0;
    tr.arp_on = 0;
    tr.alt_hold = 0;
    tr.bpm = (uint16_t)tr_bpm(tr.scene.ritual);
    tr.swing = 8;
    tr.voice = (uint8_t)(tr.scene.ritual % TR_VOICES);
    tr_defaults(tr.scene.ritual, &tr.bright, &tr.drive, tr.fx);

    groove_arp_set(TR_GUIT, 0);
    groove_tuning_alt_hold(TR_GUIT, 0);
    groove_tuning_alt_hold(TR_CONTRA, 0);
    apply_lengths();
    apply_tuning();
    apply_layer_mutes();
    groove_edit_forget_history();

    if (keep_play && was_playing) (void)post_midi(0xfa, 0, 0, 1);
    full_redraw = 1;
    return 0;
}

static void adjust_micro(unsigned idx, int delta)
{
    if (idx == 0) { /* Profundidade microtonal 0..100% em tempo real! */
        int next = clamp_i((int)tr.scene.micro_depth + delta * 10, 0, 100);
        if (next != tr.scene.micro_depth) {
            tr.scene.micro_depth = (uint8_t)next;
            apply_tuning();
        }
    } else if (idx == 1) { /* Brilho da corda Karplus-Strong (BRIGHT = param 1) */
        int next = clamp_i((int)tr.bright + delta * 5, 10, 127);
        int diff = next - (int)tr.bright;
        if (diff) { tr.bright = (uint8_t)next; groove_tone_edit(TR_GUIT, 0, 1, diff); }
    } else if (idx == 2) { /* Drive RAT do baixo duplo 303 */
        int next = clamp_i((int)tr.drive + delta * 5, 0, 127);
        int diff = next - (int)tr.drive;
        if (diff) { tr.drive = (uint8_t)next; groove_tone_edit(TR_BASS, 0, BASS303_DRIVE, diff); }
    } else { /* BPM 70..170 */
        int next = clamp_i((int)tr.bpm + delta * 2, 70, 170);
        int diff = next - (int)tr.bpm;
        if (diff) { tr.bpm = (uint16_t)next; groove_tempo_edit(diff); }
    }
}

static void adjust_fase(unsigned idx, int delta)
{
    if (idx == 0) { /* Densidade 0..8 */
        int next = clamp_i((int)tr.scene.density + (delta > 0 ? 1 : -1), 0, 8);
        if (next != tr.scene.density) {
            tr.scene.density = (uint8_t)next;
            refresh_all(tr.rec_on);
        }
    } else if (idx == 1) { /* Polimetria 0..2 */
        int next = clamp_i((int)tr.scene.poly_mode + (delta > 0 ? 1 : -1), 0, 2);
        if (next != tr.scene.poly_mode) {
            tr.scene.poly_mode = (uint8_t)next;
            apply_lengths();
            refresh_layer(TR_CONTRA);
            refresh_layer(TR_CHIP);
        }
    } else if (idx == 2) { /* Swing 0..50 */
        int next = clamp_i((int)tr.swing + delta * 3, 0, 50);
        int diff = next - (int)tr.swing;
        if (diff) { tr.swing = (uint8_t)next; groove_sequence_setting_edit(0, diff); }
    } else { /* Timbre FM do Contra-Canto (0..3) */
        tr.voice = (uint8_t)(((int)tr.voice + (delta > 0 ? 1 : TR_VOICES - 1)) % TR_VOICES);
        uint8_t patch[156];
        tr_contra_voice(tr.voice, patch);
        (void)groove_fm_import(TR_CONTRA, patch);
        static char msg[24];
        strcpy(msg, "VOZ "); strcat(msg, tr_voice_name(tr.voice)); say(msg);
    }
}

static void adjust_eco(unsigned idx, int delta)
{
    if (idx == 0) {
        int next = clamp_i((int)tr.fx[0] + delta * 5, 0, 127);
        int diff = next - (int)tr.fx[0];
        if (diff) { tr.fx[0] = (uint8_t)next; groove_effects_edit(0, diff); }
    } else if (idx == 1) {
        int next = clamp_i((int)tr.fx[1] + delta, GROOVE_DELAY_SYNC, GROOVE_DELAY_LAST);
        int diff = next - (int)tr.fx[1];
        if (diff) { tr.fx[1] = (uint8_t)next; groove_effects_edit(1, diff); }
    } else if (idx == 2) {
        int next = clamp_i((int)tr.fx[2] + delta * 5, 0, 118);
        int diff = next - (int)tr.fx[2];
        if (diff) { tr.fx[2] = (uint8_t)next; groove_effects_edit(2, diff); }
    } else { /* Sistema de afinacao microtonal (0..5) */
        tr.scene.tuning = (uint8_t)(((int)tr.scene.tuning + (delta > 0 ? 1 : TR_TUNINGS - 1)) % TR_TUNINGS);
        apply_tuning();
        static char msg[24];
        strcpy(msg, "ESCALA "); strcat(msg, tr_tuning_name(tr.scene.tuning)); say(msg);
    }
}

static void handle_keys(uint32_t keys)
{
    uint32_t changed = keys ^ tr.keys;
    if (!changed) return;
    uint8_t gch = (uint8_t)groove_channel(TR_GUIT);
    uint8_t cch = (uint8_t)groove_channel(TR_CHORD);

    for (unsigned i = 0; i < TR_KEYS; ++i) {
        unsigned k = white_keys[i];
        uint32_t bit = 1U << k;
        if (!(changed & bit)) continue;
        if (keys & bit) {
            unsigned dummy_alt = 0;
            int n = (int)tr_scale_note(&tr.scene, i, &dummy_alt) + tr.octave * 12;
            uint8_t note = (uint8_t)clamp_i(n, 36, 106);
            tr.key_note[k] = note;
            tr.active_pc = (uint8_t)(note % 12U);
            (void)post_midi(0x90U | gch, note, 118, 3);
            if (tr.rec_on) tr.has_undo = 1;
        } else if (tr.key_note[k] < 128U) {
            (void)post_midi(0x80U | gch, tr.key_note[k], 0, 3);
            tr.key_note[k] = 255;
        }
    }

    for (unsigned i = 0; i < TR_CHORD_KEYS; ++i) {
        unsigned k = black_keys[i];
        uint32_t bit = 1U << k;
        if (!(changed & bit)) continue;
        if (keys & bit) {
            if (tr.chord_key < 27U)
                for (unsigned j = 0; j < 4U; ++j)
                    (void)post_midi(0x80U | cch, tr.chord_held[j], 0, 3);
            tr_chord_notes(&tr.scene, i, tr.chord_held);
            tr.chord_key = (uint8_t)k;
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x90U | cch, tr.chord_held[j], 102, 3);
        } else if (tr.chord_key == k) {
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x80U | cch, tr.chord_held[j], 0, 3);
            tr.chord_key = 255;
        }
    }
    tr.keys = keys;
}

static void handle_controls(const struct fm1_controls *c, uint32_t now)
{
    uint32_t pressed = c->buttons & ~tr.buttons;
    uint32_t released = tr.buttons & ~c->buttons;
    unsigned home_held = (c->buttons & BTN(HOME)) != 0;

    if (c->encoders[0]) {
        int next = ((int)tr.scene.ritual + (c->encoders[0] > 0 ? 1 : TR_RITUALS - 1)) % TR_RITUALS;
        (void)load_ritual((unsigned)next, 1);
    }
    if (c->encoders[1]) {
        int next = clamp_i((int)tr.scene.shift + (c->encoders[1] > 0 ? 1 : -1), -6, 6);
        if (next != tr.scene.shift) {
            tr.scene.shift = (int8_t)next;
            refresh_all(0);
            apply_tuning();
            static char msg[18];
            strcpy(msg, "TOM ");
            if (next > 0) strcat(msg, "+");
            append_num(msg, next); strcat(msg, " ST");
            say(msg);
        }
    }
    for (unsigned k = 0; k < 4U; ++k) {
        int d = c->encoders[2U + k];
        if (!d) continue;
        if (tr.page == PAGE_MICRO) adjust_micro(k, d);
        else if (tr.page == PAGE_FASE) adjust_fase(k, d);
        else adjust_eco(k, d);
    }
    if (c->encoders[6]) {
        if (c->encoders[6] > 0) { ++tr.scene.seed; say("MUTACAO DADA"); }
        else { tr.scene.seed = 0; say("RIFF ORIGINAL"); }
        refresh_layer(TR_GUIT);
        refresh_layer(TR_CONTRA);
        refresh_layer(TR_CHIP);
    }

    if (pressed & BTN(PLAY)) {
        if (home_held) {
            (void)post_midi(0xfc, 0, 0, 1);
            (void)post_midi(0xfa, 0, 0, 1);
            say("REINICIADO");
        } else {
            (void)post_midi(tr.views[TR_GUIT].playing ? 0xfc : 0xfa, 0, 0, 1);
        }
    }

    /* REC: overdub ao vivo na Guitarra 24-TET (com suporte ao traste +50c!). */
    if (pressed & BTN(REC)) {
        tr.rec_on = !tr.rec_on;
        if (tr.rec_on) {
            if (!((tr.scene.layers >> TR_GUIT) & 1U)) {
                tr.scene.layers |= 1U << TR_GUIT;
                apply_layer_mutes();
            }
            groove_edit_record(1, TR_GUIT, tr.views[TR_GUIT].play_step);
            say("REC LOOP 24-TET");
        } else {
            groove_edit_record(0, TR_GUIT, 0);
            say("LOOP GRAVADO");
        }
    }

    /* GLO (segurar): aciona traste +50 cents ao vivo (groove_tuning_alt_hold) + inverte tela! */
    unsigned want_alt = (c->buttons & BTN(GLO)) != 0;
    if (want_alt != tr.alt_hold) {
        tr.alt_hold = (uint8_t)want_alt;
        groove_tuning_alt_hold(TR_GUIT, want_alt);
        groove_tuning_alt_hold(TR_CONTRA, want_alt);
        groove_tuning_alt_hold(TR_CHORD, want_alt);
        if (want_alt) say("TRASTE +50c ATIVO");
        full_redraw = 1;
    }

    /* SAVE: empilha Fases do looper (FASE 1 -> FASE 2 -> FASE 3), estilo RC-600! */
    if (pressed & BTN(SAVE)) {
        tr.scene.phase = (uint8_t)((tr.scene.phase + 1U) % TR_PHASES);
        tr.scene.layers = tr_phase_mask(tr.scene.phase);
        apply_layer_mutes();
        say(tr.scene.phase == 0 ? "FASE 1: BASE"
            : tr.scene.phase == 1 ? "FASE 2: DUO 24" : "FASE 3: TRIA");
    }

    /* SEQ: alterna pagina de knobs (MICRO / FASE / ECO). */
    if (pressed & BTN(SEQ)) {
        tr.page = (uint8_t)((tr.page + 1U) % PAGES);
        say(tr.page == PAGE_MICRO ? "KNOBS: MICRO 24"
            : tr.page == PAGE_FASE ? "KNOBS: FASE" : "KNOBS: ECO");
    }

    /* HOME: Undo da gravacao, ou inverte polaridade P&B manualmente (ou reseta seed). */
    if (pressed & BTN(HOME)) {
        if (tr.has_undo && groove_edit_undo() == 0) {
            tr.has_undo = 0;
            say("DESFEITO");
        } else if (tr.scene.seed) {
            tr.scene.seed = 0;
            refresh_all(0);
            say("RIFF ORIGINAL");
        } else {
            tr.polarity ^= 1U;
            say(tr.polarity ? "POLARIDADE BRANCA" : "POLARIDADE PRETA");
        }
    }

    /* ARP: toque liga arpejador microtonal; segurar dispara virada metrica! */
    if (pressed & BTN(ARP)) tr.arp_down_ms = now;
    if ((c->buttons & BTN(ARP)) && tr.views[TR_GUIT].playing && !tr.scene.fill &&
        now - tr.arp_down_ms >= FILL_HOLD_MS) {
        tr.scene.fill = 1;
        refresh_layer(TR_DRUMS);
        say("VIRADA METRICA");
    }
    if (released & BTN(ARP)) {
        if (tr.scene.fill) {
            tr.scene.fill = 0;
            refresh_layer(TR_DRUMS);
        } else {
            tr.arp_on = !tr.arp_on;
            groove_arp_set(TR_GUIT, tr.arp_on);
            say(tr.arp_on ? "ARP 24 LIGADO" : "ARP 24 DESLIG.");
        }
    }

    /* Oitavas OCT- / OCT+ (ambos juntos alternam CHIP PSG). */
    if ((pressed & (BTN(OCT_DOWN) | BTN(OCT_UP))) &&
        (c->buttons & BTN(OCT_DOWN)) && (c->buttons & BTN(OCT_UP))) {
        tr.scene.layers ^= 1U << TR_CHIP;
        apply_layer_mutes();
        say((tr.scene.layers & (1U << TR_CHIP)) ? "CHIP PSG ON" : "CHIP PSG OFF");
    } else if (pressed & BTN(OCT_DOWN)) {
        tr.octave = (int8_t)clamp_i(tr.octave - 1, -2, 2);
        static char msg[16]; strcpy(msg, "OITAVA "); append_num(msg, tr.octave); say(msg);
    } else if (pressed & BTN(OCT_UP)) {
        tr.octave = (int8_t)clamp_i(tr.octave + 1, -2, 2);
        static char msg[16]; strcpy(msg, "OITAVA "); append_num(msg, tr.octave); say(msg);
    }

    for (unsigned i = 0; i < 5U; ++i) {
        if (!(pressed & BTN(layer_btn[i]))) continue;
        unsigned layer = (layer_btn[i] == ENV && home_held) ? TR_CHIP : layer_map[i];
        tr.scene.layers ^= (uint8_t)(1U << layer);
        apply_layer_mutes();
        static char msg[24];
        strcpy(msg, layer_label[layer]);
        strcat(msg, ((tr.scene.layers >> layer) & 1U) ? " ON" : " OFF");
        say(msg);
    }

    handle_keys(c->keys);
    tr.buttons = c->buttons;
}

static void update_leds(uint32_t now)
{
    uint32_t bl = 0, kl = tr.keys;
    if (tr.views[TR_GUIT].playing) bl |= BTN(PLAY);
    if (tr.rec_on && ((now / 160U) & 1U)) bl |= BTN(REC);
    if (tr.alt_hold) bl |= BTN(GLO);
    if (tr.arp_on || tr.scene.fill) bl |= BTN(ARP);
    if (tr.scene.phase >= 1) bl |= BTN(SAVE);
    if (tr.page != PAGE_MICRO) bl |= BTN(SEQ);
    if (tr.octave < 0) bl |= BTN(OCT_DOWN);
    if (tr.octave > 0) bl |= BTN(OCT_UP);
    for (unsigned i = 0; i < 5U; ++i)
        if ((tr.scene.layers >> layer_map[i]) & 1U) bl |= BTN(layer_btn[i]);

    if (tr.views[TR_GUIT].playing) {
        unsigned k = white_keys[tr.views[TR_GUIT].play_step % 16U];
        kl |= 1U << k;
    }
    for (unsigned b = 0; b < 14U; ++b) {
        uint32_t bit = 1U << b;
        if ((bl ^ tr.button_leds) & bit) fm1_led_set(b, (bl & bit) != 0);
    }
    for (unsigned k = 0; k < 27U; ++k) {
        uint32_t bit = 1U << k;
        if ((kl ^ tr.leds) & bit) fm1_led_set(14U + k, (kl & bit) != 0);
    }
    tr.button_leds = bl;
    tr.leds = kl;
}

/* --- Capa oficial 240x240 RGB565 decodificada direto da Flash por faixa DMA --- */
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
        const uint8_t *src = cover_rle + cover_row_off[y];
        uint16_t *dst = paint_pixels + (y - paint_top) * stride;
        unsigned x = 0;
        while (x < FM1_SCREEN_WIDTH) {
            uint8_t tok = *src++;
            uint16_t col = cover_pal[tok & 15U];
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
}

/* Cosseno 24 posicoes (-127..+127) para o transferidor 24-TET ao redor do triangulo. */
static const int8_t cos24[24] = {
    127, 123, 110, 90, 64, 33, 0, -33, -64, -90, -110, -123,
   -127,-123,-110,-90,-64,-33, 0,  33,  64,  90,  110,  123
};

/* Mapeia indice 0..15 ao redor das 3 arestas de um triangulo equilatero. */
static void tri_edge_pt(int cx, int cy, int r, unsigned idx, int *ox, int *oy)
{
    int vx[3] = {cx, cx + (r * 866) / 1000, cx - (r * 866) / 1000};
    int vy[3] = {cy - r, cy + r / 2, cy + r / 2};
    unsigned pos = idx % 15U; /* 5 passos por aresta */
    unsigned edge = pos / 5U;
    unsigned frac = pos % 5U;
    int x0 = vx[edge], y0 = vy[edge];
    int x1 = vx[(edge + 1U) % 3U], y1 = vy[(edge + 1U) % 3U];
    *ox = x0 + (x1 - x0) * (int)frac / 5;
    *oy = y0 + (y1 - y0) * (int)frac / 5;
}

/* --- Triangulo Pitago-Cubista + Transferidor 24-TET (espelhando a capa!) --- */
static void draw_triangle_stage(const struct tr_theme *th)
{
    enum { CX = 170, CY = 104 };
    unsigned energy = 0;
    for (unsigned t = 0; t < TR_LAYERS; ++t) energy += tr.meter[t];

    /* Transferidor circular 24-TET girando devagar atras do triangulo (espelhando capa.gif!). */
    uint16_t dial_c = (th->bg == K_BLACK) ? th->accent : th->fg;
    unsigned rot = (tr.views[TR_GUIT].play_step / 2U) % 24U;
    paint_ring(CX, CY, 53, dial_c);
    for (unsigned i = 0; i < 24U; ++i) {
        unsigned a = (i + rot) % 24U;
        int c = cos24[a], s = cos24[(a + 18U) % 24U];
        int r0 = (i % 3U == 0) ? 47 : 50;
        int r1 = (i % 6U == 0) ? 59 : 53;
        paint_line(CX + (r0 * c) / 127, CY + (r0 * s) / 127,
                   CX + (r1 * c) / 127, CY + (r1 * s) / 127, dial_c, 1);
    }

    /* Triangulo externo (bateria / container metrico) */
    int r_out = 52 + (tr.meter[TR_DRUMS] > 60 ? 2 : 0);
    int ox0 = CX, oy0 = CY - r_out;
    int ox1 = CX + (r_out * 866) / 1000, oy1 = CY + r_out / 2;
    int ox2 = CX - (r_out * 866) / 1000, oy2 = CY + r_out / 2;

    /* Fundo P&B dentro do triangulo para alto contraste sobre o transferidor! */
    paint_tri_fill(ox0, oy0, ox1, oy1, ox2, oy2, th->card);
    paint_tri_outline(ox0, oy0, ox1, oy1, ox2, oy2, th->fg, 2);

    /* Triangulo medio (inverte para baixo quando GLO +50c ou passo ALT dispara!) */
    int r_mid = 33 + (int)(tr.meter[TR_GUIT] / 16U);
    if (r_mid > 40) r_mid = 40;
    unsigned flip = tr.alt_hold || tr.active_alt_flash;
    if (!flip) {
        paint_tri_outline(CX, CY - r_mid,
                          CX + (r_mid * 866) / 1000, CY + r_mid / 2,
                          CX - (r_mid * 866) / 1000, CY + r_mid / 2, th->fg, 2);
    } else {
        paint_tri_fill(CX, CY + r_mid,
                       CX + (r_mid * 866) / 1000, CY - r_mid / 2,
                       CX - (r_mid * 866) / 1000, CY - r_mid / 2, th->fg);
    }

    /* Nucleo central: medalhao pulsante com o G no meio do triangulo! */
    int core_r = 11 + (int)(energy / 180U);
    if (core_r > 14) core_r = 14;
    if (flip) {
        paint_disc(CX, CY, core_r, th->card);
        text(CX - 5, CY - 7, "G", 2, th->fg, 0x0001U);
    } else {
        paint_disc(CX, CY, core_r, th->fg);
        text(CX - 5, CY - 7, "G", 2, th->card, 0x0001U);
    }

    /* 3 grandes bolinhas nos vertices (pulso do baixo e bateria). */
    int vr = 4 + (tr.meter[TR_BASS] > 50 ? 2 : 0);
    paint_disc(ox0, oy0, vr, th->fg);
    paint_disc(ox1, oy1, vr, th->fg);
    paint_disc(ox2, oy2, vr, th->fg);

    /* Bolas de passo correndo pelas 3 arestas do triangulo! */
    unsigned cur = tr.views[TR_GUIT].play_step % 16U;
    for (unsigned i = 0; i < 15U; ++i) {
        int px, py;
        tri_edge_pt(CX, CY, r_out, i, &px, &py);
        unsigned is_alt = (tr.guit_alt_mask >> i) & 1U;
        if (i == cur % 15U && tr.views[TR_GUIT].playing) {
            paint_disc(px, py, 5, th->fg);
            paint_disc(px, py, 2, th->card);
        } else if (is_alt) {
            /* Passo quarto de tom (+50c): anel duplo! */
            paint_disc(px, py, 3, th->card);
            paint_ring(px, py, 3, th->fg);
        }
    }
}

/* --- Regua de trastes microtonais 24-TET (y = 165..177) --- */
static void draw_fretboard_24(const struct tr_theme *th)
{
    uint16_t box_bg = (th->bg == K_BLACK) ? th->bg : th->card;
    paint_box_outline(6, 165, 228, 12, th->fg, box_bg);
    for (unsigned pc = 0; pc < 12U; ++pc) {
        unsigned x_main = 12U + pc * 18U;
        unsigned x_alt = x_main + 9U;
        int cm = tr_pitch_cents(&tr.scene, pc, 0);
        int shift_px = cm / 22;
        unsigned xm = (unsigned)clamp_i((int)x_main + shift_px, 8, 230);
        paint_fill(xm, 167, 2, 8, (pc == tr.active_pc && !tr.alt_hold) ? th->fg : th->mid);
        paint_fill(x_alt, 169, 1, 5, tr.alt_hold ? th->fg : th->dot);
        if (cm >= 20 || cm <= -20) paint_disc((int)xm, 171, 2, (th->bg == K_BLACK) ? th->accent : th->fg);
    }
}

static void draw_card(unsigned idx, const char *label, const char *val, unsigned pct, const struct tr_theme *th)
{
    unsigned x = 6U + idx * 58U;
    unsigned y = 191U;
    uint16_t cbg = (th->bg == K_BLACK) ? th->bg : th->card;
    uint16_t track = (th->bg == K_BLACK) ? th->card : K_OCHRE_DIM;
    uint16_t bar = (th->bg == K_BLACK) ? th->accent : th->fg;
    paint_box_outline(x, y, 54, 31, th->fg, cbg);
    text(x + 3, y + 3, label, 1, th->dim, cbg);
    text(x + 3, y + 12, val, 1, th->fg, cbg);
    paint_fill(x + 3, y + 23, 48, 5, track);
    unsigned w = pct * 48U / 100U;
    if (w > 48U) w = 48U;
    if (w) paint_fill(x + 3, y + 23, w, 5, bar);
}

static void draw_main(uint32_t now)
{
    static const char *const sync_names[9] = {
        "1/32T", "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/8D", "1/4"
    };
    /* Segurar GLO (+50c) ou disparar FILL inverte a polaridade Preto <-> Ocre ao vivo! */
    unsigned inv = tr.polarity ^ (tr.alt_hold ? 1U : 0U) ^ (tr.scene.fill ? 1U : 0U);
    struct tr_theme th = theme_for(inv);
    uint16_t box_bg = (th.bg == K_BLACK) ? th.bg : th.card;
    uint16_t bar_trk = (th.bg == K_BLACK) ? th.card : K_OCHRE_DIM;
    uint16_t hi = (th.bg == K_BLACK) ? th.accent : th.fg;

    paint_fill(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT, th.bg);

    /* Campo de bolas P&B no miolo da tela (y = 32..164)! */
    paint_polka_field(8, 38, 232, 160, 18, 3, th.dot);

    /* --- Cabecalho brutalista (y = 0..31) --- */
    paint_fill(0, 0, FM1_SCREEN_WIDTH, 30, th.bg);
    paint_fill(0, 30, FM1_SCREEN_WIDTH, 2, th.fg);
    text(6, 4, tr_name(tr.scene.ritual), 2, th.fg, th.bg);
    text(6, 20, tr_meter(tr.scene.ritual), 1, th.dim, th.bg);

    char buf[16];
    buf[0] = (char)('1' + tr.scene.ritual); buf[1] = '/'; buf[2] = '8'; buf[3] = 0;
    text(118, 5, buf, 1, th.dim, th.bg);

    /* Badge de estado invertido (REC / +50c / FASE 1..3). */
    uint16_t b_bg = hi;
    uint16_t b_fg = (th.bg == K_BLACK) ? K_BLACK : K_WHITE;
    paint_fill(142, 3, 56, 11, b_bg);
    const char *badge = tr.rec_on ? "  REC   "
                      : tr.alt_hold ? "  +50c  "
                      : tr.scene.phase == 0 ? " FASE 1 "
                      : tr.scene.phase == 1 ? " FASE 2 " : " FASE 3 ";
    text(146, 5, badge, 1, b_fg, b_bg);

    buf[0] = 0; append_num(buf, (int)tr.bpm);
    text(208, 5, buf, 1, th.fg, th.bg);
    text(142, 19, tr_tuning_name(tr.scene.tuning), 1, hi, th.bg);
    if (tr.arp_on) text(206, 19, "ARP", 1, th.fg, th.bg);
    else if (tr.scene.fill) text(202, 19, "FILL", 1, th.fg, th.bg);

    /* --- Cartao Esquerdo recortado sobre as bolas: Nota 24-TET + 3 Triangulos + 6 VU --- */
    paint_box_outline(6, 36, 98, 124, th.fg, box_bg);
    unsigned bar = (tr.views[TR_GUIT].play_step / TR_BAR) % TR_BARS;
    char lbl[10];
    tr_label_at(&tr.scene, bar, lbl);
    text(12, 41, lbl, 3, hi, box_bg);

    /* 3 Mini-triangulos indicando FASE 1 / 2 / 3. */
    for (unsigned p = 0; p < TR_PHASES; ++p) {
        int tx = 78 + (int)p * 9;
        if (p <= tr.scene.phase) paint_tri_fill(tx, 65, tx - 4, 73, tx + 4, 73, hi);
        else paint_tri_outline(tx, 65, tx - 4, 73, tx + 4, 73, th.mid, 1);
    }
    text(12, 66, tr.alt_hold ? "+50c ON" : "24-TET", 1, th.dim, box_bg);

    /* 6 Medidores de camadas em alto contraste (y = 78..154). */
    for (unsigned t = 0; t < TR_LAYERS; ++t) {
        unsigned y = 79U + t * 13U;
        unsigned on = (tr.scene.layers >> t) & 1U;
        if (on) paint_disc(14, (int)y + 3, 2, th.fg);
        else paint_ring(14, (int)y + 3, 2, th.mid);
        text(20, y, layer_tag[t], 1, on ? th.fg : th.mid, box_bg);
        paint_fill(42, y + 1, 56, 6, bar_trk);
        if (on) {
            unsigned bw = (unsigned)tr.meter[t] * 54U / 127U;
            if (bw < 3U) bw = 3U;
            if (bw > 54U) bw = 54U;
            paint_fill(43, y + 2, bw, 4, hi);
        }
    }

    /* --- Triangulo Pitago-Cubista Vivo --- */
    draw_triangle_stage(&th);

    /* --- Regua de trastes 24-TET --- */
    draw_fretboard_24(&th);

    /* --- Abas dos Knobs (y = 180..189) --- */
    static const char *const tabs[PAGES] = {"MICRO", "FASE", "ECO"};
    for (unsigned p = 0; p < PAGES; ++p) {
        unsigned tx = 6U + p * 52U;
        unsigned act = (p == tr.page);
        if (act) paint_fill(tx, 180, 46, 9, th.fg);
        text(tx + 4, 181, tabs[p], 1, act ? th.bg : th.dim, act ? th.fg : th.bg);
    }
    text(170, 181, "GLO:+50c", 1, th.fg, th.bg);

    /* --- 4 Cartoes K1..K4 --- */
    char v[12];
    if (tr.page == PAGE_MICRO) {
        v[0] = 0; append_num(v, tr.scene.micro_depth); strcat(v, "%");
        draw_card(0, "MICRO", v, tr.scene.micro_depth, &th);
        v[0] = 0; append_num(v, tr.bright);
        draw_card(1, "CORDA", v, tr.bright * 100U / 127U, &th);
        v[0] = 0; append_num(v, tr.drive);
        draw_card(2, "DRIVE", v, tr.drive * 100U / 127U, &th);
        v[0] = 0; append_num(v, (int)tr.bpm);
        draw_card(3, "BPM", v, (tr.bpm - 70U) * 100U / 100U, &th);
    } else if (tr.page == PAGE_FASE) {
        v[0] = 0; append_num(v, tr.scene.density); strcat(v, "/8");
        draw_card(0, "DENSI", v, tr.scene.density * 100U / 8U, &th);
        const char *pm = tr.scene.poly_mode == 0 ? "64/64" : tr.scene.poly_mode == 1 ? "48/32" : "48/16";
        draw_card(1, "POLI", pm, (tr.scene.poly_mode + 1U) * 33U, &th);
        v[0] = 0; append_num(v, tr.swing); strcat(v, "%");
        draw_card(2, "SWING", v, tr.swing * 2U, &th);
        draw_card(3, "VOZ", tr_voice_name(tr.voice), (tr.voice + 1U) * 25U, &th);
    } else {
        v[0] = 0; append_num(v, tr.fx[0] * 100 / 127); strcat(v, "%");
        draw_card(0, "REVERB", v, tr.fx[0] * 100U / 127U, &th);
        unsigned sidx = tr.fx[1] >= GROOVE_DELAY_SYNC && tr.fx[1] <= GROOVE_DELAY_LAST
                      ? (tr.fx[1] - GROOVE_DELAY_SYNC) : 3U;
        draw_card(1, "ECO", sync_names[sidx], sidx * 100U / 8U, &th);
        v[0] = 0; append_num(v, tr.fx[2] * 100 / 127); strcat(v, "%");
        draw_card(2, "FEEDBK", v, tr.fx[2] * 100U / 127U, &th);
        draw_card(3, "ESCALA", tr_tuning_name(tr.scene.tuning), (tr.scene.tuning + 1U) * 16U, &th);
    }

    /* --- Rodape (y = 228..236) --- */
    if (tr.notice && now - tr.notice_ms < NOTICE_MS) {
        paint_fill(6, 226, 228, 11, th.fg);
        text(10, 228, tr.notice, 1, th.bg, th.fg);
    } else {
        tr.notice = NULL;
        text(6, 228, tr.views[TR_GUIT].playing
             ? "GLO:+50c  SAVE:FASE  ARP:VIRADA  REC"
             : "PLAY:TOCA  SELECT:RITUAL  GLO:+50c", 1, th.dim, th.bg);
    }
}

static void render_scene(uint32_t now)
{
    if (tr.cover) draw_cover(now);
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

/* --- Contrato com o motor e SDK do FM-1 --- */
#ifndef FM1_HOST_TEST
static void *const ble_contract[] = {
    (void *)fm1_ble_scan, (void *)fm1_ble_connect, (void *)fm1_ble_disconnect,
    (void *)fm1_ble_get_status, (void *)fm1_ble_get_device,
    (void *)fm1_bluetooth_get_status
};
#endif

void groove_screen_init(void)
{
    memset(&tr, 0, sizeof tr);
    memset(tr.key_note, 255, sizeof tr.key_note);
    tr.chord_key = 255;
    tr.cover = 1;
    tr.scene.phase = 2;
    tr.scene.layers = tr_phase_mask(2);
    tr.scene.micro_depth = 100;
    tr.scene.density = 4;
    tr.scene.poly_mode = 1;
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
    tr.boot_ms = tr.frame_ms = fm1_millis();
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

    if (groove_master_update(c.knob) && now - tr.boot_ms > 1000U) {
        static char vol[20];
        strcpy(vol, "VOLUME ");
        append_num(vol, (int)((fm1_engine_output_level() * 100U + 63U) / 127U));
        strcat(vol, "%");
        say(vol);
        full_redraw = 1;
    }

    unsigned touched = c.keys || c.buttons;
    for (unsigned i = 0; i < 7U; ++i) touched |= (c.encoders[i] != 0);
    if (tr.cover && (touched || now - tr.boot_ms >= COVER_MS)) {
        tr.cover = 0;
        full_redraw = 1;
    }

    if (!tr.ready) {
        if (load_ritual(0, 0) == 0) tr.ready = 1;
        else { say("SEM MEMORIA: REINICIE"); tr.buttons = c.buttons; }
    }

    for (unsigned t = 0; t < TR_LAYERS; ++t) {
        groove_get_view(t, 0, &tr.views[t]);
        unsigned curved = vu_curve(tr.views[t].level);
        if (curved > tr.meter[t]) tr.meter[t] = (uint8_t)curved;
    }

    if (tr.ready) {
        handle_controls(&c, now);
        for (unsigned t = 0; t < TR_LAYERS; ++t) groove_get_view(t, 0, &tr.views[t]);
        /* Le o passo atual da Guitarra 24-TET para detectar notas ALT (+50c) na tela! */
        unsigned stp = tr.views[TR_GUIT].play_step;
        struct groove_step cell;
        groove_sequence_read(TR_GUIT, stp, &cell, 1);
        if (tr.views[TR_GUIT].playing && cell.velocity) {
            tr.active_pc = (uint8_t)(cell.note % 12U);
            tr.active_alt_flash = (cell.drums & GROOVE_STEP_ALT) != 0;
        } else {
            tr.active_alt_flash = 0;
        }
        /* Atualiza mascara de passos +50c do compasso atual para o triangulo. */
        unsigned bar_start = (stp / TR_BAR) * TR_BAR;
        groove_sequence_read(TR_GUIT, bar_start, scratch_cells, TR_BAR);
        uint16_t amask = 0;
        for (unsigned i = 0; i < TR_BAR; ++i)
            if (scratch_cells[i].velocity && (scratch_cells[i].drums & GROOVE_STEP_ALT))
                amask |= (uint16_t)(1U << i);
        tr.guit_alt_mask = amask;
    }

    if (tr.views[TR_GUIT].playing != tr.prev_playing) {
        tr.prev_playing = tr.views[TR_GUIT].playing;
        full_redraw = 1;
    }

    if (touched) {
        full_redraw = 1;
        tr.frame_ms = now;
    } else if (now - tr.frame_ms >= 33U) {
        tr.frame_ms = now;
        for (unsigned t = 0; t < TR_LAYERS; ++t)
            tr.meter[t] = (uint8_t)(tr.meter[t] > 7U ? tr.meter[t] - 7U : 0U);
        if (tr.cover) full_redraw = 1;
        else {
            paint_mark(0, 32, FM1_SCREEN_WIDTH, 148);
            if (tr.notice && now - tr.notice_ms >= NOTICE_MS)
                paint_mark(0, 224, FM1_SCREEN_WIDTH, 16);
        }
    }
    update_leds(now);
    paint_flush(now);
}

void groove_screen_tap(uint32_t now)
{
    int bpm = groove_tempo_tap(now);
    if (bpm >= 70 && bpm <= 170) tr.bpm = (uint16_t)bpm;
}

void groove_screen_mmc(unsigned command)
{
    unsigned stop = command == 1 || command == 9;
    unsigned play = command == 2 || command == 3;
    if (stop || play) (void)post_midi(stop ? 0xfc : 0xfb, 0, 0, 1);
}

#ifdef FM1_HOST_TEST
static const char web_knobs[4][2][12] = {
    {"MICRO", "24"}, {"CORDA", "PLK"}, {"DRIVE", "RAT"}, {"BPM", "TRIA"}
};
int groove_screen_open(unsigned target) { (void)target; return 0; }
int groove_screen_preset(unsigned slot)
{
    if (slot >= TR_RITUALS) return -1;
    return load_ritual(slot, tr.views[TR_GUIT].playing);
}
unsigned groove_screen_preset_position(void) { return tr.scene.ritual | (1U << 8) | (1U << 9); }
void groove_screen_web_fine(unsigned fine) { (void)fine; }
unsigned groove_screen_web_context(void) { return 1; }
unsigned groove_screen_web_mask(void) { return 15; }
const void *groove_screen_web_targets(void) { return web_knobs; }
unsigned groove_screen_web_target_count(void) { return 0; }
int groove_screen_web_adjust(unsigned context, unsigned action, unsigned index, unsigned owner, int delta)
{ (void)context; (void)owner; return !action && index < 4 && delta ? (int)index + 3 : -1; }
const char *groove_screen_web_knobs(void) { return &web_knobs[0][0][0]; }
unsigned groove_screen_web_first(void) { return tr.views[TR_GUIT].play_step & ~15U; }
int groove_screen_web_step(unsigned step, unsigned toggle) { (void)step; (void)toggle; return -1; }
void groove_screen_snapshot(uint8_t state[8])
{
    memset(state, 0, 8);
    state[0] = tr.page;
    state[1] = tr.scene.ritual;
    state[2] = tr.scene.tuning;
    state[3] = tr.scene.phase;
    state[4] = tr.scene.micro_depth;
    state[5] = tr.polarity ^ (tr.alt_hold ? 1U : 0U);
    state[6] = tr.rec_on | (tr.arp_on << 1) | (tr.scene.fill << 2) | (tr.alt_hold << 3) | (tr.scene.poly_mode << 4);
    state[7] = (uint8_t)(tr.octave + 24);
}
#endif
