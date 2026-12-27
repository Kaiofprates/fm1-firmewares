/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* ORBITA, dezembro de 2026: tela orbital RGB565 em tempo real e controle de
 * performance ao vivo para o M-VAVE FM-1. */
#include "orbita.h"
#include "bass303.h"
#include "fm1_engine_control.h"
#include <string.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xf8U) << 8) | (((g) & 0xfcU) << 3) | ((b) >> 3)))

/* Paleta espacial base (RGB565). */
enum {
    C_BG       = RGB565(7, 9, 16),
    C_PANEL    = RGB565(15, 19, 31),
    C_CARD     = RGB565(20, 26, 42),
    C_BORDER   = RGB565(38, 48, 72),
    C_AXIS     = RGB565(26, 33, 52),
    C_MUTED    = RGB565(46, 54, 74),
    C_DIM      = RGB565(116, 128, 156),
    C_TEXT     = RGB565(238, 242, 250),
    C_WHITE    = RGB565(255, 255, 255),
    C_RED      = RGB565(255, 62, 74),
    C_RED_DARK = RGB565(88, 18, 26)
};

/* Cores exclusivas para cada um dos 6 aneis orbitais (do centro para fora):
 * 0: Lead DX7 (ouro branco), 1: Acordes DX7 (ciano), 2: Baixo 303 (lima acido),
 * 3: Pluck (coral quente), 4: PSG (violeta eletrico), 5: 808 (ambar solar). */
static const uint16_t ring_color[OB_LAYERS] = {
    RGB565(255, 236, 148),
    RGB565(64, 224, 255),
    RGB565(168, 255, 52),
    RGB565(255, 118, 88),
    RGB565(196, 124, 255),
    RGB565(255, 184, 48)
};
static const uint16_t ring_dim[OB_LAYERS] = {
    RGB565(58, 52, 28),
    RGB565(18, 52, 66),
    RGB565(34, 58, 16),
    RGB565(62, 28, 22),
    RGB565(46, 26, 66),
    RGB565(64, 44, 14)
};
static const uint8_t ring_radius[OB_LAYERS] = {16, 24, 32, 40, 48, 56};
static const char *const layer_tag[OB_LAYERS] = {"MLD", "ACD", "303", "PLK", "PSG", "808"};
static const char *const layer_label[OB_LAYERS] = {"MELODIA", "ACORDES", "ACIDO 303", "CORDAS", "CHIP PSG", "BATERIA"};

/* Tabela cosseno 64 posicoes em ponto fixo (-127..+127); seno = cos[(i+48)&63]. */
static const int8_t cos64[64] = {
    127, 126, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
      0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-126,
   -127,-126,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12,
      0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 126
};

/* Fonte 5x7 compacta (digitos 0-9, A-Z, pontuacao e simbolos de cifra m/b). */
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
    {'(', 0, 0x1c, 0x22, 0x41, 0}, {')', 0, 0x41, 0x22, 0x1c, 0},
    {'*', 0x14, 8, 0x3e, 8, 0x14}, {'|', 0, 0, 0x7f, 0, 0}
};

/* --- Renderizador por faixas DMA (16 linhas = 7680 bytes, zero flicker) --- */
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
    if (!paint_rendering) {
        int x0 = cx - r < 0 ? 0 : cx - r;
        int y0 = cy - r < 0 ? 0 : cy - r;
        paint_mark((unsigned)x0, (unsigned)y0, (unsigned)(r * 2 + 1), (unsigned)(r * 2 + 1));
        return;
    }
    int r2 = r * r;
    int y0 = cy - r < (int)paint_top ? (int)paint_top : cy - r;
    int y1 = cy + r >= (int)(paint_top + PAINT_ROWS) ? (int)(paint_top + PAINT_ROWS) - 1 : cy + r;
    for (int y = y0; y <= y1; ++y) {
        int dy = y - cy;
        int dy2 = dy * dy;
        for (int x = cx - r; x <= cx + r; ++x)
            if ((x - cx) * (x - cx) + dy2 <= r2) paint_px(x, y, color);
    }
}

static void paint_ring(int cx, int cy, int r, uint16_t color, unsigned dashed)
{
    if (!paint_rendering) {
        int x0 = cx - r < 0 ? 0 : cx - r;
        int y0 = cy - r < 0 ? 0 : cy - r;
        paint_mark((unsigned)x0, (unsigned)y0, (unsigned)(r * 2 + 1), (unsigned)(r * 2 + 1));
        return;
    }
    if (cy + r < (int)paint_top || cy - r >= (int)(paint_top + PAINT_ROWS)) return;
    int x = r, y = 0, err = 1 - r;
    unsigned n = 0;
    while (x >= y) {
        if (!dashed || ((n++ & 3U) == 0)) {
            paint_px(cx + x, cy + y, color); paint_px(cx + y, cy + x, color);
            paint_px(cx - y, cy + x, color); paint_px(cx - x, cy + y, color);
            paint_px(cx - x, cy - y, color); paint_px(cx - y, cy - x, color);
            paint_px(cx + y, cy - x, color); paint_px(cx + x, cy - y, color);
        }
        ++y;
        if (err < 0) err += 2 * y + 1;
        else { --x; err += 2 * (y - x) + 1; }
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
    unsigned transparent = (bg == 0x0001U); /* sentinela para fundo transparente */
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
                else if (!transparent) *p = bg;
                ++p;
            }
        }
    }
}

/* --- Controles fisicos do M-VAVE FM-1 --- */
enum { OCT_DOWN, OCT_UP, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC };
#define BTN(b) (1U << (b))
enum { PAGE_ACID, PAGE_GROOVE, PAGE_SPACE, PAGES };

static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* Botoes de mute rapido: EDIT=Melodia, FX=Acordes, SCL=303, ENV=Pluck, LFO=808 (HOME+ENV=PSG). */
static const uint8_t layer_btn[5] = {EDIT, FX, SCL, ENV, LFO};
static const uint8_t layer_map[5] = {OB_LEAD, OB_CHORDS, OB_ACID, OB_PLUCK, OB_DRUMS};

enum { COVER_MS = 2200, FILL_HOLD_MS = 220, NOTICE_MS = 2000 };

static struct {
    struct ob_scene scene;
    uint8_t ready, page, voice, arp_on, rec_on, armed_part, has_undo;
    uint8_t acid[4];    /* cutoff, reso, envmod, drive (0..127) */
    uint8_t space[4];   /* rev_decay, dly_time, dly_fb, fx_ret */
    uint8_t swing;      /* 0..50 */
    uint16_t bpm;       /* 60..180 */
    int8_t octave;      /* -2..+2 */
    uint8_t cover, last_step, lead_note, prev_playing;
    uint8_t key_note[27];
    uint8_t chord_held[4], chord_key;
    uint32_t buttons, keys, arp_down_ms, boot_ms, notice_ms, frame_ms;
    uint32_t leds, button_leds;
    const char *notice;
    struct groove_view views[OB_LAYERS];
    uint64_t step_mask[OB_LAYERS];
    uint8_t meter[OB_LAYERS]; /* nivel suavizado 0..127 para visual fluido */
} ob;

static struct groove_step scratch_cells[GROOVE_STEPS];
static struct groove_tuning scratch_tuning[GROOVE_TRACKS];
static unsigned full_redraw = 1;

static int clamp_i(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void say(const char *msg)
{
    ob.notice = msg;
    ob.notice_ms = fm1_millis();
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

static void sync_step_masks(void)
{
    for (unsigned t = 0; t < OB_LAYERS; ++t) {
        struct groove_view v;
        groove_sequence_view(t, 0, &v);
        ob.step_mask[t] = v.active_steps;
    }
}

static void apply_lengths(void)
{
    for (unsigned t = 0; t < OB_LAYERS; ++t)
        groove_sequence_length_set(t, ob_track_length(&ob.scene, t));
}

static void apply_tuning(void)
{
    ob_build_tuning(&ob.scene, scratch_tuning);
    (void)groove_tuning_apply(scratch_tuning);
}

static void refresh_layer(unsigned t)
{
    ob_cells(&ob.scene, t, scratch_cells);
    groove_sequence_replace(t, 0, scratch_cells, GROOVE_STEPS);
    sync_step_masks();
}

static void refresh_all_layers(unsigned keep_lead)
{
    for (unsigned t = keep_lead ? 1U : 0U; t < OB_LAYERS; ++t) {
        ob_cells(&ob.scene, t, scratch_cells);
        groove_sequence_replace(t, 0, scratch_cells, GROOVE_STEPS);
    }
    sync_step_masks();
}

static void apply_layer_mutes(void)
{
    for (unsigned t = 0; t < OB_LAYERS; ++t) {
        struct groove_view v;
        groove_get_view(t, 0, &v);
        unsigned want_muted = !((ob.scene.layers >> t) & 1U);
        if (v.muted != want_muted) groove_mix_toggle(t, 0);
    }
}

static void release_live_notes(void)
{
    for (unsigned k = 0; k < 27U; ++k) {
        if (ob.key_note[k] < 128U) {
            (void)post_midi(0x80U | (uint8_t)groove_channel(OB_LEAD), ob.key_note[k], 0, 3);
            ob.key_note[k] = 255;
        }
    }
    if (ob.chord_key < 27U) {
        for (unsigned i = 0; i < 4U; ++i)
            if (ob.chord_held[i] < 128U)
                (void)post_midi(0x80U | (uint8_t)groove_channel(OB_CHORDS), ob.chord_held[i], 0, 3);
        ob.chord_key = 255;
    }
}

static int load_system(unsigned sys, unsigned keep_play)
{
    release_live_notes();
    if (ob.rec_on) { groove_edit_record(0, OB_LEAD, 0); ob.rec_on = 0; }
    unsigned was_playing = ob.views[OB_LEAD].playing;
    if (was_playing) (void)post_midi(0xfc, 0, 0, 1);

    int err = groove_factory_load(sys % OB_SYSTEMS);
    if (err) return err;

    ob.scene.system = (uint8_t)(sys % OB_SYSTEMS);
    ob.scene.part = 0;
    ob.scene.layers = (uint8_t)((1U << OB_LAYERS) - 1U);
    ob.scene.density = 4;
    ob.scene.poly_mode = 1;
    ob.scene.fill = 0;
    ob.scene.shift = 0;
    ob.scene.seed = 0;
    ob.armed_part = 0;
    ob.has_undo = 0;
    ob.arp_on = 0;
    ob.bpm = (uint16_t)ob_bpm(ob.scene.system);
    ob.swing = (uint8_t)ob_swing(ob.scene.system);
    ob.voice = (uint8_t)(ob.scene.system % OB_LEAD_VOICES);
    ob_acid_defaults(ob.scene.system, ob.acid);
    ob_space_defaults(ob.scene.system, ob.space);
    groove_arp_set(OB_LEAD, 0);
    apply_lengths();
    apply_tuning();
    sync_step_masks();
    groove_edit_forget_history();

    if (keep_play && was_playing) (void)post_midi(0xfa, 0, 0, 1);
    full_redraw = 1;
    return 0;
}

static void adjust_acid(unsigned idx, int delta)
{
    static const uint8_t param_id[4] = {BASS303_CUTOFF, BASS303_RESO, BASS303_ENVMOD, BASS303_DRIVE};
    int step = delta * 4;
    int next = clamp_i((int)ob.acid[idx] + step, 0, 127);
    int diff = next - (int)ob.acid[idx];
    if (!diff) return;
    ob.acid[idx] = (uint8_t)next;
    groove_tone_edit(OB_ACID, 0, param_id[idx], diff);
}

static void adjust_space(unsigned idx, int delta)
{
    if (idx == 0) { /* Reverb decay */
        int next = clamp_i((int)ob.space[0] + delta * 5, 0, 127);
        int diff = next - (int)ob.space[0];
        if (diff) { ob.space[0] = (uint8_t)next; groove_effects_edit(0, diff); }
    } else if (idx == 1) { /* Delay sync division (128..136) */
        int next = clamp_i((int)ob.space[1] + delta, GROOVE_DELAY_SYNC, GROOVE_DELAY_LAST);
        int diff = next - (int)ob.space[1];
        if (diff) { ob.space[1] = (uint8_t)next; groove_effects_edit(1, diff); }
    } else if (idx == 2) { /* Delay feedback + return proportional */
        int next = clamp_i((int)ob.space[2] + delta * 5, 0, 118);
        int diff = next - (int)ob.space[2];
        if (diff) {
            ob.space[2] = (uint8_t)next;
            groove_effects_edit(2, diff);
            int ret = clamp_i((int)ob.space[3] + delta * 3, 20, 127);
            int rdiff = ret - (int)ob.space[3];
            if (rdiff) { ob.space[3] = (uint8_t)ret; groove_effects_edit(3, rdiff); }
        }
    } else { /* Lead FM Voice 0..3 */
        int next = ((int)ob.voice + (delta > 0 ? 1 : OB_LEAD_VOICES - 1)) % OB_LEAD_VOICES;
        ob.voice = (uint8_t)next;
        uint8_t patch[156];
        ob_lead_voice(ob.voice, patch);
        (void)groove_fm_import(OB_LEAD, patch);
        static char msg[24];
        strcpy(msg, "TIMBRE ");
        strcat(msg, ob_voice_name(ob.voice));
        say(msg);
    }
}

static void adjust_groove(unsigned idx, int delta)
{
    if (idx == 0) { /* Densidade Euclidiana 0..8 */
        int next = clamp_i((int)ob.scene.density + (delta > 0 ? 1 : -1), 0, 8);
        if (next != ob.scene.density) {
            ob.scene.density = (uint8_t)next;
            refresh_all_layers(ob.rec_on);
        }
    } else if (idx == 1) { /* Swing 0..50 */
        int next = clamp_i((int)ob.swing + delta * 3, 0, 50);
        int diff = next - (int)ob.swing;
        if (diff) { ob.swing = (uint8_t)next; groove_sequence_setting_edit(0, diff); }
    } else if (idx == 2) { /* Polirritmia 0..2 */
        int next = clamp_i((int)ob.scene.poly_mode + (delta > 0 ? 1 : -1), 0, 2);
        if (next != ob.scene.poly_mode) {
            ob.scene.poly_mode = (uint8_t)next;
            apply_lengths();
            refresh_layer(OB_PLUCK);
            refresh_layer(OB_PSG);
            say(next == 0 ? "MODO LINEAR" : next == 1 ? "POLIRRITMIA" : "POLI DENSA");
        }
    } else { /* BPM 60..180 */
        int next = clamp_i((int)ob.bpm + delta * 2, 60, 180);
        int diff = next - (int)ob.bpm;
        if (diff) { ob.bpm = (uint16_t)next; groove_tempo_edit(diff); }
    }
}

static void handle_keys(uint32_t keys)
{
    uint32_t changed = keys ^ ob.keys;
    if (!changed) return;
    uint8_t lead_ch = (uint8_t)groove_channel(OB_LEAD);
    uint8_t chord_ch = (uint8_t)groove_channel(OB_CHORDS);

    /* Teclas brancas: solo na escala (grava direto na pista 0 se REC ativo!). */
    for (unsigned i = 0; i < OB_KEYS; ++i) {
        unsigned k = white_keys[i];
        uint32_t bit = 1U << k;
        if (!(changed & bit)) continue;
        if (keys & bit) {
            int n = (int)ob_scale_note(&ob.scene, i) + ob.octave * 12;
            uint8_t note = (uint8_t)clamp_i(n, 36, 108);
            ob.key_note[k] = note;
            (void)post_midi(0x90U | lead_ch, note, 108, 3);
            if (ob.rec_on) ob.has_undo = 1;
        } else if (ob.key_note[k] < 128U) {
            (void)post_midi(0x80U | lead_ch, ob.key_note[k], 0, 3);
            ob.key_note[k] = 255;
        }
    }

    /* Teclas pretas: acordes harmonicos instantaneos na pista de acordes. */
    for (unsigned i = 0; i < OB_CHORD_KEYS; ++i) {
        unsigned k = black_keys[i];
        uint32_t bit = 1U << k;
        if (!(changed & bit)) continue;
        if (keys & bit) {
            if (ob.chord_key < 27U) {
                for (unsigned j = 0; j < 4U; ++j)
                    (void)post_midi(0x80U | chord_ch, ob.chord_held[j], 0, 3);
            }
            ob_chord_notes(&ob.scene, i, ob.chord_held);
            ob.chord_key = (uint8_t)k;
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x90U | chord_ch, ob.chord_held[j], 94, 3);
        } else if (ob.chord_key == k) {
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x80U | chord_ch, ob.chord_held[j], 0, 3);
            ob.chord_key = 255;
        }
    }
    ob.keys = keys;
}

static void handle_controls(const struct fm1_controls *c, uint32_t now)
{
    uint32_t pressed = c->buttons & ~ob.buttons;
    uint32_t released = ob.buttons & ~c->buttons;
    unsigned home_held = (c->buttons & BTN(HOME)) != 0;

    /* Encoders: 0=Sistema, 1=Tom, 2..5=K1..K4, 6=Mutacao generativa. */
    if (c->encoders[0]) {
        int next = ((int)ob.scene.system + (c->encoders[0] > 0 ? 1 : OB_SYSTEMS - 1)) % OB_SYSTEMS;
        (void)load_system((unsigned)next, 1);
    }
    if (c->encoders[1]) {
        int next = clamp_i((int)ob.scene.shift + (c->encoders[1] > 0 ? 1 : -1), -6, 6);
        if (next != ob.scene.shift) {
            ob.scene.shift = (int8_t)next;
            refresh_all_layers(0);
            apply_tuning();
            static char msg[20];
            strcpy(msg, "TOM ");
            if (next > 0) strcat(msg, "+");
            append_num(msg, next);
            strcat(msg, " ST");
            say(msg);
        }
    }
    for (unsigned k = 0; k < 4U; ++k) {
        int d = c->encoders[2U + k];
        if (!d) continue;
        if (ob.page == PAGE_ACID) adjust_acid(k, d);
        else if (ob.page == PAGE_GROOVE) adjust_groove(k, d);
        else adjust_space(k, d);
    }
    if (c->encoders[6]) {
        if (c->encoders[6] > 0) {
            ++ob.scene.seed;
            say("MUTACAO ORBITAL");
        } else {
            ob.scene.seed = 0;
            say("PADRAO ORIGINAL");
        }
        refresh_layer(OB_LEAD);
        refresh_layer(OB_ACID);
        refresh_layer(OB_PLUCK);
        refresh_layer(OB_PSG);
    }

    /* PLAY / HOME+PLAY */
    if (pressed & BTN(PLAY)) {
        if (home_held) {
            (void)post_midi(0xfc, 0, 0, 1);
            (void)post_midi(0xfa, 0, 0, 1);
            say("REINICIADO");
        } else {
            (void)post_midi(ob.views[OB_LEAD].playing ? 0xfc : 0xfa, 0, 0, 1);
        }
    }

    /* REC: grava overdub ao vivo na pista de melodia (DX7 Track 0)! */
    if (pressed & BTN(REC)) {
        ob.rec_on = !ob.rec_on;
        if (ob.rec_on) {
            if (!((ob.scene.layers >> OB_LEAD) & 1U)) {
                ob.scene.layers |= 1U << OB_LEAD;
                apply_layer_mutes();
            }
            groove_edit_record(1, OB_LEAD, ob.views[OB_LEAD].play_step);
            say("REC OVERDUB ATIVO");
        } else {
            groove_edit_record(0, OB_LEAD, 0);
            sync_step_masks();
            say("GRAVACAO SALVA");
        }
    }

    /* SEQ: alterna pagina de controles K1..K4 (ACIDO / GROOVE / ESPACO). */
    if (pressed & BTN(SEQ)) {
        ob.page = (uint8_t)((ob.page + 1U) % PAGES);
        say(ob.page == PAGE_ACID ? "KNOBS: ACIDO 303"
            : ob.page == PAGE_GROOVE ? "KNOBS: GROOVE" : "KNOBS: ESPACO");
    }

    /* SAVE: alterna Cena A / Cena B (sincroniza na virada se estiver tocando). */
    if (pressed & BTN(SAVE)) {
        if (ob.views[OB_LEAD].playing) {
            ob.armed_part = 1;
            say(ob.scene.part ? "CENA A ARMADA" : "CENA B ARMADA");
        } else {
            ob.scene.part ^= 1U;
            refresh_all_layers(ob.rec_on);
            say(ob.scene.part ? "CENA B" : "CENA A");
        }
    }

    /* GLO: alterna afinacao microtonal real via groove_tuning_apply. */
    if (pressed & BTN(GLO)) {
        ob.scene.tuning = (uint8_t)((ob.scene.tuning + 1U) % OB_TUNINGS);
        apply_tuning();
        static char msg[24];
        strcpy(msg, "AFINACAO ");
        strcat(msg, ob_tuning_name(ob.scene.tuning));
        say(msg);
    }

    /* HOME: Undo da gravacao, ou limpa mutacao (seed = 0) se nao houver undo. */
    if (pressed & BTN(HOME)) {
        if (ob.has_undo && groove_edit_undo() == 0) {
            ob.has_undo = 0;
            sync_step_masks();
            say("DESFEITO");
        } else if (ob.scene.seed) {
            ob.scene.seed = 0;
            refresh_all_layers(0);
            say("PADRAO ORIGINAL");
        } else {
            ++ob.scene.seed;
            refresh_layer(OB_LEAD);
            refresh_layer(OB_PLUCK);
            refresh_layer(OB_PSG);
            say("MUTACAO ORBITAL");
        }
    }

    /* ARP: toque rapido liga/desliga arpejador; segurar dispara VIRADA 808 ao vivo! */
    if (pressed & BTN(ARP)) ob.arp_down_ms = now;
    if ((c->buttons & BTN(ARP)) && ob.views[OB_LEAD].playing && !ob.scene.fill &&
        now - ob.arp_down_ms >= FILL_HOLD_MS) {
        ob.scene.fill = 1;
        refresh_layer(OB_DRUMS);
        say("VIRADA 808");
    }
    if (released & BTN(ARP)) {
        if (ob.scene.fill) {
            ob.scene.fill = 0;
            refresh_layer(OB_DRUMS);
        } else {
            ob.arp_on = !ob.arp_on;
            groove_arp_set(OB_LEAD, ob.arp_on);
            say(ob.arp_on ? "ARPEJADOR LIGADO" : "ARPEJADOR DESLIG.");
        }
    }

    /* Oitavas OCT- / OCT+; apertar ambos alterna a camada CHIP PSG. */
    if ((pressed & (BTN(OCT_DOWN) | BTN(OCT_UP))) &&
        (c->buttons & BTN(OCT_DOWN)) && (c->buttons & BTN(OCT_UP))) {
        ob.scene.layers ^= 1U << OB_PSG;
        apply_layer_mutes();
        say((ob.scene.layers & (1U << OB_PSG)) ? "CHIP PSG ON" : "CHIP PSG OFF");
    } else if (pressed & BTN(OCT_DOWN)) {
        ob.octave = (int8_t)clamp_i(ob.octave - 1, -2, 2);
        static char msg[16];
        strcpy(msg, "OITAVA "); append_num(msg, ob.octave); say(msg);
    } else if (pressed & BTN(OCT_UP)) {
        ob.octave = (int8_t)clamp_i(ob.octave + 1, -2, 2);
        static char msg[16];
        strcpy(msg, "OITAVA "); append_num(msg, ob.octave); say(msg);
    }

    /* 5 botoes de camadas: EDIT, FX, SCL, ENV, LFO (HOME + ENV alterna PSG). */
    for (unsigned i = 0; i < 5U; ++i) {
        if (!(pressed & BTN(layer_btn[i]))) continue;
        unsigned layer = (layer_btn[i] == ENV && home_held) ? OB_PSG : layer_map[i];
        ob.scene.layers ^= (uint8_t)(1U << layer);
        apply_layer_mutes();
        static char msg[24];
        strcpy(msg, layer_label[layer]);
        strcat(msg, ((ob.scene.layers >> layer) & 1U) ? " ON" : " OFF");
        say(msg);
    }

    handle_keys(c->keys);
    ob.buttons = c->buttons;
}

/* --- Sincronizacao de virada de cena A/B no compasso --- */
static void conduct(void)
{
    unsigned step = ob.views[OB_LEAD].play_step;
    if (ob.views[OB_LEAD].playing && ob.armed_part && step < ob.last_step) {
        ob.armed_part = 0;
        ob.scene.part ^= 1U;
        refresh_all_layers(ob.rec_on);
        say(ob.scene.part ? "CENA B" : "CENA A");
    }
    ob.last_step = (uint8_t)step;
}

/* --- LEDs do painel (14 botoes + 27 teclas) --- */
static void update_leds(uint32_t now)
{
    uint32_t bl = 0, kl = 0;
    if (ob.views[OB_LEAD].playing) bl |= BTN(PLAY);
    if (ob.rec_on && ((now / 180U) & 1U)) bl |= BTN(REC);
    if (ob.arp_on || ob.scene.fill) bl |= BTN(ARP);
    if (ob.scene.part || (ob.armed_part && ((now / 150U) & 1U))) bl |= BTN(SAVE);
    if (ob.scene.tuning != OB_TUNE_12TET) bl |= BTN(GLO);
    if (ob.page != PAGE_ACID) bl |= BTN(SEQ);
    if (ob.octave < 0) bl |= BTN(OCT_DOWN);
    if (ob.octave > 0) bl |= BTN(OCT_UP);
    for (unsigned i = 0; i < 5U; ++i)
        if ((ob.scene.layers >> layer_map[i]) & 1U) bl |= BTN(layer_btn[i]);

    /* Teclas iluminam notas pressionadas + pulso do passo atual nas brancas! */
    kl = ob.keys;
    if (ob.views[OB_LEAD].playing) {
        unsigned beat_key = white_keys[ob.views[OB_LEAD].play_step % 16U];
        kl |= 1U << beat_key;
    }

    for (unsigned b = 0; b < 14U; ++b) {
        uint32_t bit = 1U << b;
        if ((bl ^ ob.button_leds) & bit) fm1_led_set(b, (bl & bit) != 0);
    }
    for (unsigned k = 0; k < 27U; ++k) {
        uint32_t bit = 1U << k;
        if ((kl ^ ob.leds) & bit) fm1_led_set(14U + k, (kl & bit) != 0);
    }
    ob.button_leds = bl;
    ob.leds = kl;
}

/* --- Desenho da capa animada RGB565 --- */
static void draw_cover(uint32_t now)
{
    paint_fill(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT, C_BG);
    struct ob_palette pal = ob_colors(ob.scene.system);
    /* Estrelas sutis no fundo. */
    static const uint8_t stars[16][2] = {
        {18,22},{54,14},{196,18},{224,42},{28,74},{214,88},{14,154},{228,166},
        {42,204},{188,212},{98,22},{148,226},{24,118},{218,128},{78,196},{168,46}
    };
    for (unsigned i = 0; i < 16U; ++i)
        paint_fill(stars[i][0], stars[i][1], 2, 2, (i & 1U) ? C_BORDER : C_DIM);

    /* Aneis concentricos com planetas em orbita rapida na abertura. */
    unsigned phase = (now / 45U) & 63U;
    for (unsigned r = 0; r < OB_LAYERS; ++r) {
        int rad = 18 + (int)r * 10;
        paint_ring(120, 138, rad, ring_dim[r], 0);
        unsigned ang = (phase * (r + 1U) + r * 11U) & 63U;
        int px = 120 + (rad * cos64[ang]) / 127;
        int py = 138 + (rad * cos64[(ang + 48U) & 63U]) / 127;
        paint_disc(px, py, 3, ring_color[r]);
    }
    paint_disc(120, 138, 10, pal.primary);
    paint_disc(120, 138, 5, C_WHITE);

    /* Titulo ORBITA centralizado com sombra colorida. */
    text(49, 18, "ORBITA", 4, pal.glow, 0x0001U);
    text(48, 16, "ORBITA", 4, C_WHITE, 0x0001U);
    text(48, 50, "ESTACAO POLIRRITMICA", 1, pal.secondary, C_BG);
    text(30, 222, "DX7  303  PLK  PSG  808", 1, C_DIM, C_BG);
}

/* --- Desenho do Astrolabio Orbital ao vivo (centro 174, 100) --- */
static void draw_astrolabe(void)
{
    enum { CX = 174, CY = 100 };
    struct ob_palette pal = ob_colors(ob.scene.system);
    /* Cruz de mira astronomica sutil. */
    paint_fill(CX - 60, CY, 121, 1, C_AXIS);
    paint_fill(CX, CY - 60, 1, 121, C_AXIS);

    unsigned energy = 0;
    for (unsigned t = 0; t < OB_LAYERS; ++t) {
        unsigned active = (ob.scene.layers >> t) & 1U;
        int rad = ring_radius[t];
        unsigned len = ob_track_length(&ob.scene, t);
        unsigned lvl = ob.meter[t];
        if (active) energy += lvl;

        /* Anel base: colorido suave se ativo, tracejado escuro se mutado. */
        paint_ring(CX, CY, rad, active ? (lvl > 28 ? ring_color[t] : ring_dim[t]) : C_AXIS, !active);

        if (!active) continue;

        /* Nos de passos ativos ao redor do anel (mostra a geometria polirritmica!). */
        uint64_t mask = ob.step_mask[t];
        unsigned step_stride = (len == 64U) ? 2U : 1U;
        for (unsigned s = 0; s < len; s += step_stride) {
            unsigned lit = (unsigned)((mask >> s) & 1U);
            if (step_stride == 2U && s + 1U < len) lit |= (unsigned)((mask >> (s + 1U)) & 1U);
            if (!lit) continue;
            unsigned ang = (s * 64U / len + 48U) & 63U; /* topo = passo 0 */
            int nx = CX + (rad * cos64[ang]) / 127;
            int ny = CY + (rad * cos64[(ang + 48U) & 63U]) / 127;
            paint_fill((unsigned)(nx - 1), (unsigned)(ny - 1), 2, 2, ring_color[t]);
        }

        /* Planeta indicador do passo atual naquela pista. */
        unsigned pstep = ob.views[t].play_step % len;
        unsigned pang = (pstep * 64U / len + 48U) & 63U;
        int px = CX + (rad * cos64[pang]) / 127;
        int py = CY + (rad * cos64[(pang + 48U) & 63U]) / 127;
        int pr = lvl > 36 ? 3 : 2;
        paint_disc(px, py, pr, C_WHITE);
        paint_disc(px, py, 1, ring_color[t]);
    }

    /* Nucleo solar central reativo ao audio real (ou vermelho pulsante em REC). */
    int core_r = 5 + (int)(energy / 90U);
    if (core_r > 10) core_r = 10;
    uint16_t core_c = ob.rec_on ? C_RED : ob.scene.fill ? C_WHITE : pal.primary;
    paint_disc(CX, CY, core_r + 2, ob.rec_on ? C_RED_DARK : pal.glow);
    paint_disc(CX, CY, core_r, core_c);
    paint_disc(CX, CY, core_r > 4 ? core_r - 3 : 2, C_WHITE);
}

/* --- Cartoes K1..K4 na base da tela --- */
static void draw_card(unsigned idx, const char *label, const char *val, unsigned pct, uint16_t accent)
{
    unsigned x = 6U + idx * 58U;
    unsigned y = 191U;
    paint_fill(x, y, 54, 31, C_CARD);
    paint_fill(x, y, 54, 1, C_BORDER);
    text(x + 3, y + 3, label, 1, C_DIM, C_CARD);
    text(x + 3, y + 13, val, 1, C_TEXT, C_CARD);
    /* Barra medidora proporcional (48px). */
    paint_fill(x + 3, y + 24, 48, 4, C_BG);
    unsigned w = pct * 48U / 100U;
    if (w > 48U) w = 48U;
    if (w) paint_fill(x + 3, y + 24, w, 4, accent);
}

static void draw_main(uint32_t now)
{
    static const char *const sync_names[9] = {
        "1/32T", "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/8D", "1/4"
    };
    struct ob_palette pal = ob_colors(ob.scene.system);
    paint_fill(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT, C_BG);

    /* --- Cabecalho (y = 0..32) --- */
    paint_fill(0, 0, FM1_SCREEN_WIDTH, 32, C_PANEL);
    paint_fill(0, 32, FM1_SCREEN_WIDTH, 1, C_BORDER);
    text(8, 5, ob_name(ob.scene.system), 2, C_WHITE, C_PANEL);
    text(8, 22, ob_genre(ob.scene.system), 1, pal.secondary, C_PANEL);

    /* Badge 1/8 + Cena A/B ou REC + BPM. */
    char buf[16];
    buf[0] = (char)('1' + ob.scene.system);
    buf[1] = '/';
    buf[2] = '8';
    buf[3] = 0;
    text(132, 6, buf, 1, C_DIM, C_PANEL);

    uint16_t badge_bg = ob.rec_on ? C_RED : ob.scene.part ? pal.secondary : pal.primary;
    uint16_t badge_fg = ob.rec_on ? C_WHITE : C_BG;
    paint_fill(158, 4, 42, 11, badge_bg);
    text(161, 6, ob.rec_on ? " REC  " : ob.scene.part ? "CENA B" : "CENA A", 1, badge_fg, badge_bg);

    buf[0] = 0;
    append_num(buf, (int)ob.bpm);
    text(208, 6, buf, 1, C_TEXT, C_PANEL);
    text(158, 20, ob_tuning_name(ob.scene.tuning), 1,
         ob.scene.tuning ? pal.primary : C_DIM, C_PANEL);
    if (ob.arp_on) text(208, 20, "ARP", 1, pal.secondary, C_PANEL);
    else if (ob.scene.fill) text(204, 20, "FILL", 1, C_WHITE, C_PANEL);

    /* --- Coluna Esquerda: Cifra grande, progressao e 6 VU meters --- */
    unsigned bar = (ob.views[OB_LEAD].play_step / OB_BAR) % OB_BARS;
    char cname[10];
    ob_chord_name(&ob.scene, bar, cname);
    text(8, 39, cname, 3, pal.primary, C_BG);

    /* Progressao dos 4 compassos (y = 65..74). */
    for (unsigned b = 0; b < OB_BARS; ++b) {
        ob_chord_name(&ob.scene, b, cname);
        cname[4] = 0;
        uint16_t col = (b == bar) ? C_WHITE : C_MUTED;
        text(8U + b * 26U, 66, cname, 1, col, C_BG);
    }

    /* 6 Medidores de camadas em tempo real (y = 82..158). */
    for (unsigned t = 0; t < OB_LAYERS; ++t) {
        unsigned y = 82U + t * 13U;
        unsigned on = (ob.scene.layers >> t) & 1U;
        paint_fill(8, y + 1, 4, 6, on ? ring_color[t] : C_AXIS);
        text(15, y, layer_tag[t], 1, on ? C_TEXT : C_MUTED, C_BG);
        paint_fill(38, y + 1, 66, 6, C_PANEL);
        if (on) {
            unsigned bar_w = (unsigned)ob.meter[t] * 64U / 127U;
            if (bar_w < 3U) bar_w = 3U;
            if (bar_w > 64U) bar_w = 64U;
            paint_fill(39, y + 2, bar_w, 4, ring_color[t]);
        }
    }

    /* --- Astrolabio Orbital Vivo na Direita --- */
    draw_astrolabe();

    /* --- Linha do tempo (64 passos, 4 compassos) --- */
    paint_fill(8, 168, 224, 4, C_PANEL);
    for (unsigned b = 1; b < 4U; ++b) paint_fill(8U + b * 56U, 168, 1, 4, C_BORDER);
    unsigned prog_w = (ob.views[OB_LEAD].play_step + 1U) * 224U / GROOVE_STEPS;
    if (prog_w > 224U) prog_w = 224U;
    paint_fill(8, 168, prog_w, 4, pal.primary);

    /* --- Abas dos Knobs (y = 177..188) --- */
    static const char *const tab_name[PAGES] = {"ACIDO", "GROOVE", "ESPACO"};
    for (unsigned p = 0; p < PAGES; ++p) {
        unsigned tx = 8U + p * 54U;
        unsigned act = (p == ob.page);
        if (act) paint_fill(tx - 2U, 177, 46, 10, pal.glow);
        text(tx, 179, tab_name[p], 1, act ? pal.primary : C_DIM, act ? pal.glow : C_BG);
    }
    text(178, 179, "SEQ:PAG", 1, C_MUTED, C_BG);

    /* --- 4 Cartoes K1..K4 --- */
    char v[12];
    if (ob.page == PAGE_ACID) {
        v[0] = 0; append_num(v, ob.acid[0]);
        draw_card(0, "CUTOFF", v, ob.acid[0] * 100U / 127U, ring_color[OB_ACID]);
        v[0] = 0; append_num(v, ob.acid[1]);
        draw_card(1, "RESO", v, ob.acid[1] * 100U / 127U, ring_color[OB_ACID]);
        v[0] = 0; append_num(v, ob.acid[2]);
        draw_card(2, "ENVMOD", v, ob.acid[2] * 100U / 127U, pal.secondary);
        v[0] = 0; append_num(v, ob.acid[3]);
        draw_card(3, "DRIVE", v, ob.acid[3] * 100U / 127U, C_RED);
    } else if (ob.page == PAGE_GROOVE) {
        v[0] = 0; append_num(v, ob.scene.density); strcat(v, "/8");
        draw_card(0, "DENSI", v, ob.scene.density * 100U / 8U, pal.primary);
        v[0] = 0; append_num(v, ob.swing); strcat(v, "%");
        draw_card(1, "SWING", v, ob.swing * 2U, pal.secondary);
        const char *pm = ob.scene.poly_mode == 0 ? "LIN" : ob.scene.poly_mode == 1 ? "POLI" : "DENS";
        draw_card(2, "POLI", pm, (ob.scene.poly_mode + 1U) * 33U, ring_color[OB_PLUCK]);
        v[0] = 0; append_num(v, (int)ob.bpm);
        draw_card(3, "BPM", v, (ob.bpm - 60U) * 100U / 120U, ring_color[OB_DRUMS]);
    } else {
        v[0] = 0; append_num(v, ob.space[0] * 100 / 127); strcat(v, "%");
        draw_card(0, "REVERB", v, ob.space[0] * 100U / 127U, pal.secondary);
        unsigned sidx = ob.space[1] >= GROOVE_DELAY_SYNC && ob.space[1] <= GROOVE_DELAY_LAST
                      ? (ob.space[1] - GROOVE_DELAY_SYNC) : 5U;
        draw_card(1, "ECO", sync_names[sidx], sidx * 100U / 8U, ring_color[OB_CHORDS]);
        v[0] = 0; append_num(v, ob.space[2] * 100 / 127); strcat(v, "%");
        draw_card(2, "FEEDBK", v, ob.space[2] * 100U / 127U, ring_color[OB_PSG]);
        draw_card(3, "TIMBRE", ob_voice_name(ob.voice), (ob.voice + 1U) * 25U, ring_color[OB_LEAD]);
    }

    /* --- Rodape de aviso / dica (y = 228..236) --- */
    if (ob.notice && now - ob.notice_ms < NOTICE_MS) {
        text(6, 228, ob.notice, 1, pal.primary, C_BG);
    } else {
        ob.notice = NULL;
        text(6, 228, ob.views[OB_LEAD].playing
             ? "SOLO:BRANCAS  ACORDE:PRETAS  REC:GRAVA"
             : "APERTE PLAY  SELECT:SISTEMA  SEQ:KNOBS", 1, C_DIM, C_BG);
    }
}

static void render_scene(uint32_t now)
{
    if (ob.cover) draw_cover(now);
    else draw_main(now);
}

static void paint_flush(uint32_t now)
{
    if (full_redraw) {
        paint_mark(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT);
        full_redraw = 0;
    }
    /* No hardware, o primeiro submit liga o DMA e pending() vira 1 (nao bloqueia).
     * No simulador, pending() segue 0 e todas as faixas saem no mesmo quadro. */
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
/* A verificacao do SDK exige o Bluetooth MIDI completo ligado na imagem. */
static void *const ble_contract[] = {
    (void *)fm1_ble_scan, (void *)fm1_ble_connect, (void *)fm1_ble_disconnect,
    (void *)fm1_ble_get_status, (void *)fm1_ble_get_device,
    (void *)fm1_bluetooth_get_status
};
#endif

void groove_screen_init(void)
{
    memset(&ob, 0, sizeof ob);
    memset(ob.key_note, 255, sizeof ob.key_note);
    ob.chord_key = 255;
    ob.cover = 1;
    ob.scene.layers = (uint8_t)((1U << OB_LAYERS) - 1U);
    ob.scene.density = 4;
    ob.scene.poly_mode = 1;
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
    ob.boot_ms = ob.frame_ms = fm1_millis();
}

static unsigned vu_curve(unsigned raw)
{
    /* Curva pseudo-dB: sinais -24..-12 dB (raw 4..24) ja acendem bem no medidor. */
    if (!raw) return 0;
    if (raw <= 16U) return 18U + raw * 4U;      /* 22..82 */
    if (raw <= 48U) return 82U + (raw - 16U);   /* 82..114 */
    unsigned v = 114U + (raw - 48U) / 6U;
    return v > 127U ? 127U : v;
}

void groove_screen_control(void)
{
    struct fm1_controls c;
    fm1_controls_read(&c);
    uint32_t now = fm1_millis();

    if (groove_master_update(c.knob) && now - ob.boot_ms > 1000U) {
        static char vol[20];
        strcpy(vol, "VOLUME ");
        append_num(vol, (int)((fm1_engine_output_level() * 100U + 63U) / 127U));
        strcat(vol, "%");
        say(vol);
        full_redraw = 1;
    }

    unsigned touched = c.keys || c.buttons;
    for (unsigned i = 0; i < 7U; ++i) touched |= (c.encoders[i] != 0);
    if (ob.cover && (touched || now - ob.boot_ms >= COVER_MS)) {
        ob.cover = 0;
        full_redraw = 1;
    }

    if (!ob.ready) {
        if (load_system(0, 0) == 0) {
            ob.ready = 1;
        } else {
            say("SEM MEMORIA: REINICIE");
            ob.buttons = c.buttons;
        }
    }

    for (unsigned t = 0; t < OB_LAYERS; ++t) {
        groove_get_view(t, 0, &ob.views[t]);
        unsigned curved = vu_curve(ob.views[t].level);
        if (curved > ob.meter[t]) ob.meter[t] = (uint8_t)curved;
    }

    if (ob.ready) {
        conduct();
        handle_controls(&c, now);
        for (unsigned t = 0; t < OB_LAYERS; ++t) groove_get_view(t, 0, &ob.views[t]);
    }

    if (ob.views[OB_LEAD].playing != ob.prev_playing) {
        ob.prev_playing = ob.views[OB_LEAD].playing;
        full_redraw = 1;
    }

    /* Redesenho parcial a ~30 FPS com decaimento suave dos medidores VU. */
    if (touched) {
        full_redraw = 1;
        ob.frame_ms = now;
    } else if (now - ob.frame_ms >= 33U) {
        ob.frame_ms = now;
        for (unsigned t = 0; t < OB_LAYERS; ++t)
            ob.meter[t] = (uint8_t)(ob.meter[t] > 7U ? ob.meter[t] - 7U : 0U);
        if (ob.cover) full_redraw = 1;
        else {
            paint_mark(0, 33, FM1_SCREEN_WIDTH, 144);
            if (ob.notice && now - ob.notice_ms >= NOTICE_MS)
                paint_mark(0, 224, FM1_SCREEN_WIDTH, 16);
        }
    }
    update_leds(now);
    paint_flush(now);
}

void groove_screen_tap(uint32_t now)
{
    int bpm = groove_tempo_tap(now);
    if (bpm >= 60 && bpm <= 180) ob.bpm = (uint16_t)bpm;
}

void groove_screen_mmc(unsigned command)
{
    unsigned stop = command == 1 || command == 9;
    unsigned play = command == 2 || command == 3;
    if (stop || play) (void)post_midi(stop ? 0xfc : 0xfb, 0, 0, 1);
}

#ifdef FM1_HOST_TEST
static const char web_knobs[4][2][12] = {
    {"CUTOFF", "303"}, {"RESO", "303"}, {"ENVMOD", "303"}, {"DRIVE", "303"}
};
int groove_screen_open(unsigned target) { (void)target; return 0; }
int groove_screen_preset(unsigned slot)
{
    if (slot >= OB_SYSTEMS) return -1;
    return load_system(slot, ob.views[OB_LEAD].playing);
}
unsigned groove_screen_preset_position(void) { return ob.scene.system | (1U << 8) | (1U << 9); }
void groove_screen_web_fine(unsigned fine) { (void)fine; }
unsigned groove_screen_web_context(void) { return 1; }
unsigned groove_screen_web_mask(void) { return 15; }
const void *groove_screen_web_targets(void) { return web_knobs; }
unsigned groove_screen_web_target_count(void) { return 0; }
int groove_screen_web_adjust(unsigned context, unsigned action, unsigned index, unsigned owner, int delta)
{ (void)context; (void)owner; return !action && index < 4 && delta ? (int)index + 3 : -1; }
const char *groove_screen_web_knobs(void) { return &web_knobs[0][0][0]; }
unsigned groove_screen_web_first(void) { return ob.views[OB_LEAD].play_step & ~15U; }
int groove_screen_web_step(unsigned step, unsigned toggle) { (void)step; (void)toggle; return -1; }
void groove_screen_snapshot(uint8_t state[8])
{
    memset(state, 0, 8);
    state[0] = ob.page;
    state[1] = ob.scene.system;
    state[2] = ob.scene.tuning;
    state[3] = ob.scene.part;
    state[4] = ob.scene.density;
    state[5] = ob.acid[0]; /* cutoff 303 */
    state[6] = ob.rec_on | (ob.arp_on << 1) | (ob.scene.fill << 2) | (ob.scene.poly_mode << 3);
    state[7] = (uint8_t)(ob.octave + 24);
}
#endif
