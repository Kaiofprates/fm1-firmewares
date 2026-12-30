/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* SULCO: toca-discos & sebo de bolso para o M-VAVE FM-1.
 * Tela animada 240x240 com o Bento, janela chuvosa, prato sincronizado com o
 * motor DSP (freio fisico, 16 RPM half-speed, reverso, disco riscado) e 8 LPs
 * com Lado A e Lado B. */
#include "sulco.h"
#include "sulco_dsp.h"
#include "art.h"
#include "fm1_engine_control.h"
#include <string.h>

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xf8U) << 8) | (((g) & 0xfcU) << 3) | ((b) >> 3)))

/* Paleta aconchegante de apartamento chuvoso e madeira de nogueira. */
enum {
    C_WALL_TOP   = RGB565(56, 38, 30),
    C_WALL_BOT   = RGB565(40, 27, 22),
    C_WALL_NITE  = RGB565(18, 22, 36),
    C_HDR_BG     = RGB565(32, 21, 17),
    C_HDR_NITE   = RGB565(12, 15, 26),
    C_WOOD_TOP   = RGB565(126, 76, 44),
    C_WOOD_MID   = RGB565(94, 54, 32),
    C_WOOD_DARK  = RGB565(60, 34, 20),
    C_WOOD_NITE  = RGB565(34, 24, 22),
    C_CREAM      = RGB565(250, 236, 208),
    C_AMBER      = RGB565(244, 182, 74),
    C_ORANGE     = RGB565(238, 118, 56),
    C_RED        = RGB565(228, 66, 66),
    C_TEAL       = RGB565(82, 192, 184),
    C_RAIN_SKY   = RGB565(24, 40, 68),
    C_RAIN_NITE  = RGB565(12, 20, 40),
    C_RAIN_DROP  = RGB565(138, 188, 236),
    C_CITY_SIL   = RGB565(16, 24, 42),
    C_CITY_WIN   = RGB565(248, 208, 108),
    C_VINYL_BLK  = RGB565(18, 18, 22),
    C_VINYL_GRV  = RGB565(34, 34, 42),
    C_VINYL_HI   = RGB565(92, 92, 106),
    C_ARM_MET    = RGB565(198, 194, 184),
    C_ARM_SHD    = RGB565(104, 98, 90),
    C_DIM        = RGB565(146, 126, 108),
    C_MUTED      = RGB565(72, 56, 48),
    C_BAR_BG     = RGB565(26, 18, 15),
    C_INK        = RGB565(52, 28, 18)
};

/* Tabela cosseno 64 posicoes (-127..+127); seno = cos64[(i+48)&63]. */
static const int8_t cos64[64] = {
    127, 126, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
      0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-126,
   -127,-126,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12,
      0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 126
};

/* Fonte bitmap 5x7 (0-9, A-Z e pontuacao). */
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
static const uint8_t punct[][6] = {
    {'-', 8, 8, 8, 8, 8},       {'/', 0x60, 0x18, 6, 1, 0}, {'+', 8, 8, 0x3e, 8, 8},
    {'%', 0x63, 0x13, 8, 0x64, 0x63}, {':', 0, 0, 0x36, 0x36, 0}, {'.', 0, 0x60, 0x60, 0, 0},
    {'!', 0, 0, 0x5f, 0, 0},    {'(', 0, 0x1c, 0x22, 0x41, 0}, {')', 0, 0x41, 0x22, 0x1c, 0},
    {'*', 0x14, 8, 0x3e, 8, 0x14}
};

/* --- Renderizador DMA em 15 faixas de 16 linhas (largura inteira 240 px) --- */
enum { PAINT_ROWS = 16, PAINT_BANDS = FM1_SCREEN_HEIGHT / PAINT_ROWS };
_Static_assert(FM1_SCREEN_WIDTH * PAINT_ROWS <= FM1_SCREEN_DMA_PIXELS, "LCD band capacity");
static uint16_t band_buf[FM1_SCREEN_WIDTH * PAINT_ROWS];
static uint32_t band_dirty;
static unsigned band_next, band_top;

static inline void mark_rows(unsigned y, unsigned h)
{
    if (!h || y >= FM1_SCREEN_HEIGHT) return;
    if (h > FM1_SCREEN_HEIGHT - y) h = FM1_SCREEN_HEIGHT - y;
    for (unsigned b = y / PAINT_ROWS; b <= (y + h - 1U) / PAINT_ROWS; ++b)
        band_dirty |= 1U << b;
}

static inline void px(int x, int y, uint16_t c)
{
    if (x < 0 || x >= (int)FM1_SCREEN_WIDTH) return;
    if (y < (int)band_top || y >= (int)(band_top + PAINT_ROWS)) return;
    band_buf[(unsigned)(y - (int)band_top) * FM1_SCREEN_WIDTH + (unsigned)x] = c;
}

static void fill_rect(int x, int y, int w, int h, uint16_t c)
{
    if (w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + w > (int)FM1_SCREEN_WIDTH ? (int)FM1_SCREEN_WIDTH : x + w;
    int y0 = y < (int)band_top ? (int)band_top : y;
    int y1 = y + h > (int)(band_top + PAINT_ROWS) ? (int)(band_top + PAINT_ROWS) : y + h;
    if (x0 >= x1 || y0 >= y1) return;
    for (int row = y0; row < y1; ++row) {
        uint16_t *p = band_buf + (unsigned)(row - (int)band_top) * FM1_SCREEN_WIDTH + (unsigned)x0;
        for (int col = x0; col < x1; ++col) *p++ = c;
    }
}

static void draw_frame(int x, int y, int w, int h, uint16_t c)
{
    fill_rect(x, y, w, 1, c);
    fill_rect(x, y + h - 1, w, 1, c);
    fill_rect(x, y, 1, h, c);
    fill_rect(x + w - 1, y, 1, h, c);
}

static void fill_disc(int cx, int cy, int r, uint16_t c)
{
    int r2 = r * r;
    int y0 = cy - r < (int)band_top ? (int)band_top : cy - r;
    int y1 = cy + r >= (int)(band_top + PAINT_ROWS) ? (int)(band_top + PAINT_ROWS) - 1 : cy + r;
    for (int y = y0; y <= y1; ++y) {
        int dy = y - cy;
        int dy2 = dy * dy;
        for (int x = cx - r; x <= cx + r; ++x)
            if ((x - cx) * (x - cx) + dy2 <= r2) px(x, y, c);
    }
}

static void draw_ring(int cx, int cy, int r, uint16_t c)
{
    if (cy + r < (int)band_top || cy - r >= (int)(band_top + PAINT_ROWS)) return;
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        px(cx + x, cy + y, c); px(cx + y, cy + x, c);
        px(cx - y, cy + x, c); px(cx - x, cy + y, c);
        px(cx - x, cy - y, c); px(cx - y, cy - x, c);
        px(cx + y, cy - x, c); px(cx + x, cy - y, c);
        ++y;
        if (err < 0) err += 2 * y + 1;
        else { --x; err += 2 * (y - x) + 1; }
    }
}

static void draw_line(int x0, int y0, int x1, int y1, uint16_t c, int thick)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        if (thick > 1) fill_rect(x0, y0, thick, thick, c);
        else px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static void draw_text(int x, int y, const char *s, unsigned scale, uint16_t col)
{
    if (!s || !scale || scale > 4U) return;
    unsigned h = 7U * scale, step = 6U * scale;
    if (y >= (int)(band_top + PAINT_ROWS) || y + (int)h <= (int)band_top) return;
    for (; *s; ++s, x += (int)step) {
        if (x >= (int)FM1_SCREEN_WIDTH) break;
        if (x + (int)step <= 0) continue;
        char ch = (*s >= 'a' && *s <= 'z') ? (char)(*s - 'a' + 'A') : *s;
        static const uint8_t blank[5] = {0};
        const uint8_t *g = blank;
        if (ch >= '0' && ch <= '9') g = font[ch - '0'];
        else if (ch >= 'A' && ch <= 'Z') g = font[10 + ch - 'A'];
        else if (ch != ' ') {
            for (unsigned i = 0; i < sizeof punct / sizeof punct[0]; ++i)
                if (punct[i][0] == (uint8_t)ch) { g = &punct[i][1]; break; }
        }
        int r0 = y < (int)band_top ? (int)band_top : y;
        int r1 = y + (int)h > (int)(band_top + PAINT_ROWS) ? (int)(band_top + PAINT_ROWS) : y + (int)h;
        for (int row = r0; row < r1; ++row) {
            unsigned bit = 1U << ((unsigned)(row - y) / scale);
            for (unsigned col_i = 0; col_i < 5U; ++col_i) {
                if (!(g[col_i] & bit)) continue;
                int bx = x + (int)(col_i * scale);
                for (unsigned k = 0; k < scale; ++k) px(bx + (int)k, row, col);
            }
        }
    }
}

/* --- Controles fisicos do M-VAVE FM-1 --- */
enum { OCT_DOWN, OCT_UP, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC };
#define BTN(b) (1U << (b))

static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t black_keys[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};

enum { COVER_MS = 2600, NOTICE_MS = 1800, FLIP_POSE_MS = 1400 };

static struct {
    uint8_t ready, cover;
    uint8_t disc, side, voice;
    int8_t  transpose, octave;
    uint8_t drums_on, night_mode;
    uint8_t prev_playing;
    uint8_t key_note[27];
    uint8_t chord_held[4], chord_key;
    uint32_t buttons, keys;
    uint32_t boot_ms, frame_ms, notice_ms, flip_ms;
    uint32_t leds, btn_leds;
    char notice[40];
    struct groove_view views[SU_TRACKS];
} su;

static unsigned full_redraw = 1;

static int clamp_i(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void append_num(char *dst, int v)
{
    char tmp[12];
    unsigned n = 0;
    if (v < 0) { strcat(dst, "-"); v = -v; }
    do { tmp[n++] = (char)('0' + (v % 10)); v /= 10; } while (v && n < 11U);
    unsigned len = (unsigned)strlen(dst);
    while (n && len < 38U) dst[len++] = tmp[--n];
    dst[len] = 0;
}

static void say(const char *msg)
{
    strncpy(su.notice, msg, sizeof su.notice - 1U);
    su.notice[sizeof su.notice - 1U] = 0;
    su.notice_ms = fm1_millis();
}

static int post_midi(uint8_t a, uint8_t b, uint8_t c, unsigned len)
{
    uint8_t msg[3] = {a, b, c};
    return groove_midi_local(msg, len);
}

static void release_keys(void)
{
    for (unsigned k = 0; k < 27U; ++k) {
        if (su.key_note[k] < 128U) {
            (void)post_midi(0x80, su.key_note[k], 0, 3);
            su.key_note[k] = 255;
        }
    }
    if (su.chord_key < 27U) {
        for (unsigned i = 0; i < 4U; ++i)
            if (su.chord_held[i] < 128U) (void)post_midi(0x81, su.chord_held[i], 0, 3);
        su.chord_key = 255;
    }
}

static void sync_mutes(void)
{
    uint8_t mask = (uint8_t)(255U << SU_TRACKS);
    if (!su.drums_on) mask |= (uint8_t)(1U << SU_TRK_DRUM);
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_view v;
        groove_get_view(t, 0, &v);
        unsigned want = (mask >> t) & 1U;
        if (v.muted != want) groove_mix_toggle(t, 0);
    }
}

static void sync_effects(void)
{
    /* K3 (warmth) tambem dosa a ambiencia de sala do reverb/delay suavemente. */
    uint8_t cur[4];
    groove_effects_get(cur);
    int rev = (int)(60U + (sulco_dsp.warmth >> 2));
    int dly = (int)(28U + (sulco_dsp.warmth >> 2));
    if (rev != cur[0]) groove_effects_edit(0, rev - cur[0]);
    if (dly != cur[3]) groove_effects_edit(3, dly - cur[3]);
}

static int load_disc(unsigned disc, unsigned side, unsigned keep_playing)
{
    struct groove_project *p = groove_project_scratch();
    disc %= SU_DISCS;
    side %= SU_SIDES;
    if (su_build_disc(disc, side, su.transpose, su.voice, p) != 0) return -1;
    release_keys();
    if (groove_project_apply(p) != 0) return -1;
    su.disc = (uint8_t)disc;
    su.side = (uint8_t)side;
    sync_mutes();
    sync_effects();
    /* Atualiza a contagem de pouso da agulha no DSP para o estalo organico. */
    sulco_dsp.scratch_kick = (uint8_t)(sulco_dsp.scratch_kick + 1U);
    if (keep_playing) (void)post_midi(0xfa, 0, 0, 1);
    full_redraw = 1;
    return 0;
}

/* --- Escolha da pose viva do Bento conforme o que esta acontecendo --- */
static unsigned current_pose(uint32_t now)
{
    if (sulco_dsp.brake || sulco_dsp.stutter) return POSE_FREIO;
    if (su.flip_ms && now - su.flip_ms < FLIP_POSE_MS) return POSE_VIRANDO;
    if (su.night_mode) return POSE_SONECA;
    if (!su.views[SU_TRK_LEAD].playing) return POSE_CAFE;
    /* Tocando: alterna suavemente entre olhos fechados curtindo e olhos abertos ouvindo. */
    unsigned step = su.views[SU_TRK_LEAD].play_step;
    return ((step >> 4) & 1U) ? POSE_OUVINDO : POSE_CURTINDO;
}

/* --- Desenho da Capa 240x240 --- */
static void render_cover(void)
{
    art_draw_cover_band(band_buf, band_top, PAINT_ROWS, 0);

    /* Titulo "SULCO" na parede creme limpa logo abaixo da prateleira, escala 4x. */
    draw_text(16, 36, "SULCO", 4, C_CREAM);
    draw_text(14, 34, "SULCO", 4, C_INK);
    draw_text(16, 66, "SEBO DE BOLSO", 1, C_WOOD_DARK);

    /* Faixa discreta no rodape para instrucao inicial. */
    fill_rect(0, 222, 240, 18, C_HDR_BG);
    fill_rect(0, 222, 240, 1, C_AMBER);
    draw_text(21, 228, "PLAY: SOLTAR AGULHA  8 DISCOS", 1, C_CREAM);
}

/* --- Desenho da Sala da Vitrola (240x240) --- */
static void render_room(uint32_t now)
{
    const struct sulco_disc_info *d = su_disc_info(su.disc);
    const unsigned playing = su.views[SU_TRK_LEAD].playing;
    const unsigned nite = su.night_mode;
    const unsigned dim_art = nite ? 2U : 0U;

    /* 1) Fundo da parede e cabecalho. */
    fill_rect(0, 0, 240, 38, nite ? C_HDR_NITE : C_HDR_BG);
    fill_rect(0, 37, 240, 1, nite ? C_MUTED : C_WOOD_TOP);
    fill_rect(0, 38, 240, 94, nite ? C_WALL_NITE : C_WALL_BOT);
    /* Halo quente circular de abajur na parede atras do Bento (sem bordas retas). */
    if (!nite) {
        fill_disc(178, 118, 62, C_WALL_TOP);
        fill_disc(178, 118, 42, RGB565(66, 46, 34));
        fill_disc(178, 118, 24, RGB565(76, 54, 38));
    }
    /* Bancada de madeira de nogueira (y=132..184). */
    fill_rect(0, 132, 240, 3, nite ? C_MUTED : C_WOOD_TOP);
    fill_rect(0, 135, 240, 49, nite ? C_WOOD_NITE : C_WOOD_DARK);
    /* Rodape do painel (y=184..239). */
    fill_rect(0, 184, 240, 1, nite ? C_MUTED : C_WOOD_TOP);
    fill_rect(0, 185, 240, 55, nite ? C_HDR_NITE : C_HDR_BG);

    /* 2) Cabecalho: nome do disco, estilo, lado e badge de rotacao/freio. */
    uint16_t title_col = nite ? C_DIM : C_CREAM;
    draw_text(8, 6, d->name, 2, title_col);
    char sub[32];
    strcpy(sub, d->style);
    strcat(sub, su.side ? "  LADO B" : "  LADO A");
    draw_text(8, 24, sub, 1, nite ? C_MUTED : C_AMBER);

    /* Badge direito (x=172..234, y=7..31). */
    const char *badge = "33 RPM";
    uint16_t b_bg = C_WOOD_MID, b_fg = C_CREAM;
    if (sulco_dsp.brake) {
        badge = "FREIO!"; b_bg = C_ORANGE; b_fg = C_INK;
    } else if (sulco_dsp.stutter) {
        badge = "RISCO!"; b_bg = C_RED; b_fg = C_CREAM;
    } else if (sulco_dsp.rpm_mode == SULCO_RPM_45) {
        badge = "45 RPM"; b_bg = C_AMBER; b_fg = C_INK;
    } else if (sulco_dsp.rpm_mode == SULCO_RPM_16) {
        badge = "16 RPM"; b_bg = C_TEAL; b_fg = C_INK;
    } else if (sulco_dsp.rpm_mode == SULCO_RPM_REV) {
        badge = "REVERS"; b_bg = C_RED; b_fg = C_CREAM;
    } else if (nite) {
        badge = "NOITE"; b_bg = C_WALL_NITE; b_fg = C_DIM;
    }
    fill_rect(172, 8, 62, 22, b_bg);
    draw_frame(172, 8, 62, 22, nite ? C_MUTED : C_CREAM);
    draw_text(185, 16, badge, 1, b_fg);

    /* 3) Janela do apartamento com cidade + chuva ou lua (x=10..108, y=42..104). */
    fill_rect(10, 42, 98, 62, nite ? C_WOOD_NITE : C_WOOD_MID);
    fill_rect(13, 45, 92, 56, nite ? C_RAIN_NITE : C_RAIN_SKY);

    /* Silhueta de 3 predinhos na janela com janelinhas acesas. */
    fill_rect(15, 76, 20, 25, C_CITY_SIL);
    fill_rect(38, 66, 24, 35, C_CITY_SIL);
    fill_rect(66, 72, 22, 29, C_CITY_SIL);
    fill_rect(90, 82, 14, 19, C_CITY_SIL);
    if (!nite) {
        fill_rect(19, 81, 3, 4, C_CITY_WIN);
        fill_rect(26, 88, 3, 4, C_CITY_WIN);
        fill_rect(43, 72, 4, 4, C_CITY_WIN);
        fill_rect(52, 72, 4, 4, C_CITY_WIN);
        fill_rect(43, 82, 4, 4, C_CITY_WIN);
        fill_rect(71, 78, 3, 4, C_CITY_WIN);
        fill_rect(79, 86, 3, 4, C_CITY_WIN);
    } else {
        fill_rect(43, 72, 4, 4, C_MUTED);
        fill_rect(71, 78, 3, 4, C_MUTED);
    }

    if (sulco_dsp.rain_on && sulco_dsp.rain_level > 4U) {
        /* Risquinhos de chuva caindo em diagonal animados pelo relogio! */
        unsigned drops = 6U + (sulco_dsp.rain_level >> 4); /* 6..13 gotas */
        unsigned tick = now >> 5;
        uint16_t rc = nite ? C_MUTED : C_RAIN_DROP;
        for (unsigned i = 0; i < drops; ++i) {
            int rx = 16 + (int)((i * 19U + tick * (2U + (i & 1U))) % 86U);
            int ry = 47 + (int)((i * 13U + tick * (3U + (i % 3U))) % 50U);
            px(rx, ry, rc);
            px(rx - 1, ry + 2, rc);
            px(rx - 1, ry + 3, rc);
        }
    } else {
        /* Sem chuva: lua crescente + estrelinhas. */
        fill_disc(88, 56, 6, nite ? C_DIM : C_AMBER);
        fill_disc(91, 54, 5, nite ? C_RAIN_NITE : C_RAIN_SKY);
        px(24, 53, C_CREAM); px(52, 50, C_CREAM); px(70, 58, C_CREAM); px(34, 60, C_AMBER);
    }
    /* Divisoria em cruz da janela de madeira. */
    fill_rect(58, 45, 2, 56, nite ? C_WOOD_NITE : C_WOOD_MID);
    fill_rect(13, 72, 92, 2, nite ? C_WOOD_NITE : C_WOOD_MID);
    draw_frame(10, 42, 98, 62, nite ? C_MUTED : C_WOOD_DARK);

    /* 4) Vitrola de madeira & prato girando sincronizado com o DSP (x=10..112, y=110..180). */
    fill_rect(10, 110, 102, 70, nite ? C_WOOD_NITE : C_WOOD_MID);
    draw_frame(10, 110, 102, 70, nite ? C_MUTED : C_WOOD_TOP);
    fill_rect(14, 114, 94, 62, nite ? RGB565(18, 16, 20) : RGB565(44, 28, 22));

    /* Disco de vinil (cx=50, cy=145, r=28). */
    const int cx = 50, cy = 145;
    fill_disc(cx, cy, 29, C_ARM_SHD);
    fill_disc(cx, cy, 28, C_VINYL_BLK);
    draw_ring(cx, cy, 24, C_VINYL_GRV);
    draw_ring(cx, cy, 19, C_VINYL_GRV);
    draw_ring(cx, cy, 14, C_VINYL_GRV);

    /* Reflexo especular do vinil girando exatamente com o angulo do prato DSP! */
    unsigned ang = (sulco_dsp_platter_angle() >> 10) & 63U;
    int gx = cos64[ang], gy = cos64[(ang + 48U) & 63U];
    uint16_t hi_col = sulco_dsp_crackle_hit() > 4U ? C_CREAM : (nite ? C_VINYL_GRV : C_VINYL_HI);
    draw_line(cx + (gx * 13) / 127, cy + (gy * 13) / 127,
              cx + (gx * 25) / 127, cy + (gy * 25) / 127, hi_col, 1);
    draw_line(cx - (gx * 13) / 127, cy - (gy * 13) / 127,
              cx - (gx * 25) / 127, cy - (gy * 25) / 127, hi_col, 1);

    /* Selo central colorido do disco (muda por LP!). */
    uint16_t lbl = nite ? C_MUTED : d->label_col;
    uint16_t lbl_hi = nite ? C_DIM : d->label_hi;
    fill_disc(cx, cy, 10, lbl);
    draw_ring(cx, cy, 8, lbl_hi);
    /* Letrinha A ou B girando/visivel no selo + pino central. */
    fill_disc(cx, cy, 2, C_ARM_MET);
    int mx = cx + (gx * 6) / 127;
    int my = cy + (gy * 6) / 127;
    fill_rect(mx, my, 2, 2, lbl_hi);

    /* Pivo e braco da agulha (pousa no vinil quando tocando, descansa quando parado). */
    fill_disc(95, 125, 5, C_ARM_SHD);
    fill_disc(95, 125, 3, C_ARM_MET);
    if (playing || sulco_dsp.brake || sulco_dsp.stutter) {
        /* Agulha pousada no sulco (progride de fora para dentro no compasso). */
        int prog = (int)(su.views[SU_TRK_LEAD].play_step >> 4); /* 0..3 */
        int tip_x = 74 - prog * 2;
        int tip_y = 152 + prog;
        draw_line(95, 125, 86, 146, C_ARM_MET, 2);
        draw_line(86, 146, tip_x, tip_y, C_ARM_MET, 2);
        fill_rect(tip_x - 2, tip_y - 1, 5, 4, nite ? C_DIM : C_RED);
    } else {
        draw_line(95, 125, 97, 162, C_ARM_MET, 2);
        fill_rect(95, 161, 5, 4, C_ARM_SHD);
    }
    /* Luz estroboscopica e mini VU na base da vitrola. */
    fill_rect(17, 168, 4, 4, playing ? C_ORANGE : C_MUTED);
    unsigned vu_segs = (sulco_dsp_vu() * 6U) / 127U;
    for (unsigned s = 0; s < 6U; ++s) {
        uint16_t vc = (s < vu_segs) ? (s >= 4U ? C_ORANGE : C_AMBER) : C_BAR_BG;
        fill_rect(82 + (int)s * 4, 169, 3, 4, nite ? C_MUTED : vc);
    }

    /* 5) Mascote Bento 112x112 a direita com balanco no compasso! */
    unsigned pose = current_pose(now);
    int bob = 0;
    if (playing && !sulco_dsp.brake && !nite) {
        bob = ((su.views[SU_TRK_LEAD].play_step >> 2) & 1U) ? -2 : 0;
    }
    art_draw_pose_band(band_buf, band_top, PAINT_ROWS, pose, 124, 70 + bob, dim_art);

    /* Detalhes flutuantes acima do Bento (notinhas musicais ou Zzz na madrugada). */
    if (nite) {
        unsigned zt = (now >> 8) & 7U;
        draw_text(196, 52 - (int)(zt & 3U), "Z", 1, C_DIM);
        draw_text(208, 46 - (int)((zt + 2U) & 3U), "Z", 1, C_MUTED);
    } else if (playing && !sulco_dsp.brake) {
        unsigned nt = (now >> 7) & 15U;
        int ny = 56 - (int)(nt >> 1);
        int nx = 132 + (int)((nt * 3U) & 15U);
        fill_rect(nx, ny, 2, 7, C_AMBER);
        fill_rect(nx - 2, ny + 5, 4, 3, C_AMBER);
        fill_rect(nx + 2, ny, 4, 2, C_AMBER);
        int nx2 = 212 - (int)(nt & 7U);
        int ny2 = 52 - (int)(((nt + 8U) & 15U) >> 1);
        fill_rect(nx2, ny2, 2, 6, d->label_hi);
        fill_rect(nx2 - 2, ny2 + 4, 4, 2, d->label_hi);
    }

    /* 6) Painel inferior: 5 pilulas de camada + 4 barrinhas dos knobs + legenda. */
    static const char *const cab_tag[SULCO_CAB_COUNT] = {"VALV", "MALA", "AM"};
    static const char *const vox_tag[SU_VOICES] = {"RHOD", "VIOL", "FLAU", "ORGA"};
    const char *pills[5] = {
        "VINIL", "CHUVA", cab_tag[sulco_dsp.cabinet % SULCO_CAB_COUNT],
        "BATER", vox_tag[su.voice % SU_VOICES]
    };
    unsigned pill_on[5] = {
        sulco_dsp.vinyl_on, sulco_dsp.rain_on, 1U, su.drums_on, 1U
    };
    uint16_t pill_col[5] = {C_AMBER, C_TEAL, C_ORANGE, C_RED, d->label_hi};
    for (unsigned i = 0; i < 5U; ++i) {
        int px0 = 6 + (int)i * 46;
        fill_rect(px0, 189, 44, 14, C_BAR_BG);
        uint16_t bar = pill_on[i] ? (nite ? C_DIM : pill_col[i]) : C_MUTED;
        fill_rect(px0, 201, 44, 2, bar);
        draw_text(px0 + 4, 192, pills[i], 1, pill_on[i] ? (nite ? C_DIM : C_CREAM) : C_MUTED);
    }

    /* 4 mini-medidores dos knobs K1..K4 (y=207..220). */
    static const char *const k_lbl[4] = {"DESG", "CHUV", "CALO", "PITC"};
    const uint8_t k_val[4] = {sulco_dsp.wear, sulco_dsp.rain_level, sulco_dsp.warmth, sulco_dsp.pitch};
    for (unsigned k = 0; k < 4U; ++k) {
        int kx = 6 + (int)k * 58;
        draw_text(kx, 207, k_lbl[k], 1, nite ? C_MUTED : C_DIM);
        fill_rect(kx, 216, 52, 5, C_BAR_BG);
        int fill_w = (int)((k_val[k] * 52U) / 127U);
        uint16_t kc = (k == 1U) ? C_TEAL : (k == 3U ? C_ORANGE : C_AMBER);
        fill_rect(kx, 216, fill_w, 5, nite ? C_DIM : kc);
        if (k == 3U) fill_rect(kx + 26, 215, 1, 7, C_CREAM); /* marca central 0% do pitch */
    }

    /* Rodape: aviso temporario (toast) ou dica curta (<= 36 chars). */
    if (su.notice[0] && now - su.notice_ms < NOTICE_MS) {
        draw_text(8, 227, su.notice, 1, nite ? C_DIM : C_AMBER);
    } else {
        const char *hint = playing ? "SEQ:LADO  GLO:RPM  ARP:FREIO  REC:RISC"
                                   : "PLAY:TOCAR  SELECT:DISCO  FX:CHUVA";
        draw_text(6, 227, hint, 1, nite ? C_MUTED : C_DIM);
    }
}

static void render_band(uint32_t now)
{
    if (su.cover) render_cover();
    else render_room(now);
}

static void paint_flush(uint32_t now)
{
    if (full_redraw) {
        band_dirty = (1U << PAINT_BANDS) - 1U;
        full_redraw = 0;
    }
    while (band_dirty && fm1_screen_pending() == 0) {
        unsigned b = band_next;
        band_next = (band_next + 1U) % PAINT_BANDS;
        if (!(band_dirty & (1U << b))) continue;
        band_dirty &= ~(1U << b);
        band_top = b * PAINT_ROWS;
        render_band(now);
        (void)fm1_screen_submit(0, band_top, FM1_SCREEN_WIDTH, PAINT_ROWS,
                                band_buf, FM1_SCREEN_WIDTH * PAINT_ROWS);
    }
}

/* --- Leitura e acao dos controles fisicos --- */
static void handle_controls(const struct fm1_controls *c, uint32_t now)
{
    uint32_t pressed = c->buttons & ~su.buttons;
    uint32_t released = su.buttons & ~c->buttons;

    /* Encoders 0 (PRESETS) e 6 (SELECT): trocam disco na caixa do sebo. */
    int disc_delta = c->encoders[0] + c->encoders[6];
    if (disc_delta) {
        unsigned next = (su.disc + (disc_delta > 0 ? 1U : SU_DISCS - 1U)) % SU_DISCS;
        su.voice = su_disc_info(next)->voice;
        su.flip_ms = now;
        if (load_disc(next, 0, su.views[SU_TRK_LEAD].playing) == 0) {
            char msg[40];
            strcpy(msg, "DISCO ");
            append_num(msg, (int)next + 1);
            strcat(msg, ": ");
            strcat(msg, su_disc_info(next)->name);
            say(msg);
        }
    }

    /* Encoder 1 (ALGORITHM): transposicao -6..+6 semitons. */
    if (c->encoders[1]) {
        int nt = clamp_i((int)su.transpose + (c->encoders[1] > 0 ? 1 : -1), -6, 6);
        if (nt != su.transpose) {
            su.transpose = (int8_t)nt;
            (void)load_disc(su.disc, su.side, su.views[SU_TRK_LEAD].playing);
            char msg[40];
            strcpy(msg, "TOM ");
            if (nt > 0) strcat(msg, "+");
            append_num(msg, nt);
            strcat(msg, " ST");
            say(msg);
        }
    }

    /* Encoders 2..5 = Knobs K1..K4: Desgaste, Chuva, Calor, Pitch Fader. */
    if (c->encoders[2]) {
        int v = clamp_i((int)sulco_dsp.wear + c->encoders[2] * 5, 0, 127);
        sulco_dsp.wear = (uint8_t)v;
        char msg[40]; strcpy(msg, "DESGASTE VINIL "); append_num(msg, (v * 100) / 127); strcat(msg, "%");
        say(msg);
    }
    if (c->encoders[3]) {
        int v = clamp_i((int)sulco_dsp.rain_level + c->encoders[3] * 5, 0, 127);
        sulco_dsp.rain_level = (uint8_t)v;
        if (v > 0) sulco_dsp.rain_on = 1;
        char msg[40]; strcpy(msg, "CHUVA NA JANELA "); append_num(msg, (v * 100) / 127); strcat(msg, "%");
        say(msg);
    }
    if (c->encoders[4]) {
        int v = clamp_i((int)sulco_dsp.warmth + c->encoders[4] * 5, 0, 127);
        sulco_dsp.warmth = (uint8_t)v;
        sync_effects();
        char msg[40]; strcpy(msg, "CALOR VALVULA "); append_num(msg, (v * 100) / 127); strcat(msg, "%");
        say(msg);
    }
    if (c->encoders[5]) {
        int v = clamp_i((int)sulco_dsp.pitch + c->encoders[5] * 4, 0, 127);
        sulco_dsp.pitch = (uint8_t)v;
        int pct = ((v - 64) * 12) / 64;
        char msg[40]; strcpy(msg, "PITCH PRATO "); if (pct > 0) strcat(msg, "+"); append_num(msg, pct); strcat(msg, "%");
        say(msg);
    }

    /* PLAY: solta / levanta a agulha do vinil. */
    if (pressed & BTN(PLAY)) {
        unsigned playing = su.views[SU_TRK_LEAD].playing;
        (void)post_midi(playing ? 0xfc : 0xfa, 0, 0, 1);
        sulco_dsp.scratch_kick = (uint8_t)(sulco_dsp.scratch_kick + 1U);
        say(playing ? "AGULHA LEVANTADA" : "AGULHA NO SULCO");
    }

    /* SEQ: vira o disco (LADO A <-> LADO B)! */
    if (pressed & BTN(SEQ)) {
        unsigned next_side = su.side ^ 1U;
        su.flip_ms = now;
        if (load_disc(su.disc, next_side, su.views[SU_TRK_LEAD].playing) == 0) {
            say(next_side ? "VIROU: LADO B" : "VIROU: LADO A");
        }
    }

    /* GLO: muda rotacao/modo do prato (33 -> 45 -> 16 HALF -> REVERSO). */
    if (pressed & BTN(GLO)) {
        unsigned next = (sulco_dsp.rpm_mode + 1U) % SULCO_RPM_COUNT;
        sulco_dsp.rpm_mode = (uint8_t)next;
        static const char *const rpm_msg[SULCO_RPM_COUNT] = {
            "PRATO: 33 RPM CLASSICO",
            "PRATO: 45 RPM COMPACTO",
            "PRATO: 16 RPM HALF-SPEED",
            "PRATO: REVERSO NA FITA"
        };
        say(rpm_msg[next]);
    }

    /* ARP (segurar): FREIO FISICO DE PRATO (Turntable Brake)! */
    if (pressed & BTN(ARP)) {
        sulco_dsp.brake = 1;
        say("FREIO DE PRATO!");
    }
    if (released & BTN(ARP)) {
        sulco_dsp.brake = 0;
        say("PRATO SOLTO");
    }

    /* REC: alterna DISCO RISCADO (Locked Groove / Stutter)! */
    if (pressed & BTN(REC)) {
        sulco_dsp.stutter ^= 1U;
        say(sulco_dsp.stutter ? "DISCO RISCADO: SULCO PRESO!" : "AGULHA LIBERADA");
    }

    /* EDIT: liga/desliga chiado & poeira do vinil. */
    if (pressed & BTN(EDIT)) {
        sulco_dsp.vinyl_on ^= 1U;
        say(sulco_dsp.vinyl_on ? "VINIL: POEIRA ATIVA" : "VINIL: LIMPO");
    }

    /* FX: liga/desliga chuva na janela. */
    if (pressed & BTN(FX)) {
        sulco_dsp.rain_on ^= 1U;
        say(sulco_dsp.rain_on ? "CHUVA NA JANELA: LIGADA" : "CHUVA: CEU LIMPO");
    }

    /* SCL: alterna gabinete (VALVULADO -> VITROLA DE MALA -> RADIO AM). */
    if (pressed & BTN(SCL)) {
        unsigned next = (sulco_dsp.cabinet + 1U) % SULCO_CAB_COUNT;
        sulco_dsp.cabinet = (uint8_t)next;
        static const char *const cab_msg[SULCO_CAB_COUNT] = {
            "CAIXA: VALVULADO QUENTE",
            "CAIXA: VITROLA DE MALA",
            "CAIXA: RADIO AM ANTIGO"
        };
        say(cab_msg[next]);
    }

    /* ENV: dropa/volta a bateria 808 instantaneamente (modo DJ lo-fi). */
    if (pressed & BTN(ENV)) {
        su.drums_on ^= 1U;
        sync_mutes();
        say(su.drums_on ? "BATERIA: NO GROOVE" : "BATERIA: SEM BEAT");
    }

    /* LFO: troca o timbre solista (RHODES -> VIOLAO -> FLAUTA -> ORGAO). */
    if (pressed & BTN(LFO)) {
        su.voice = (uint8_t)((su.voice + 1U) % SU_VOICES);
        if (load_disc(su.disc, su.side, su.views[SU_TRK_LEAD].playing) == 0) {
            char msg[40];
            strcpy(msg, "TIMBRE: ");
            strcat(msg, su_voice_name(su.voice));
            say(msg);
        }
    }

    /* SAVE: modo MADRUGADA (escurece a sala, Bento dorme, LEDs apagam). */
    if (pressed & BTN(SAVE)) {
        su.night_mode ^= 1U;
        say(su.night_mode ? "MODO MADRUGADA" : "ABAJUR ACESO");
    }

    /* HOME: reseta efeitos do prato para 33 RPM limpo. */
    if (pressed & BTN(HOME)) {
        sulco_dsp.rpm_mode = SULCO_RPM_33;
        sulco_dsp.brake = 0;
        sulco_dsp.stutter = 0;
        sulco_dsp.pitch = 64;
        su.night_mode = 0;
        su.drums_on = 1;
        sync_mutes();
        say("PRATO RESETADO 33 RPM");
    }

    /* OCT- / OCT+: oitava do teclado (-2..+2). */
    if (pressed & BTN(OCT_DOWN)) {
        su.octave = (int8_t)clamp_i(su.octave - 1, -2, 2);
        char msg[40]; strcpy(msg, "OITAVA "); append_num(msg, su.octave); say(msg);
    }
    if (pressed & BTN(OCT_UP)) {
        su.octave = (int8_t)clamp_i(su.octave + 1, -2, 2);
        char msg[40]; strcpy(msg, "OITAVA "); append_num(msg, su.octave); say(msg);
    }

    /* Teclado 27 teclas: brancas = escala do disco, pretas = acordes da harmonia! */
    uint32_t k_press = c->keys & ~su.keys;
    uint32_t k_rel = su.keys & ~c->keys;
    for (unsigned i = 0; i < 16U; ++i) {
        unsigned k = white_keys[i];
        if (k_press & (1U << k)) {
            int n = (int)su_scale_note(su.disc, su.transpose, i) + su.octave * 12;
            if (n < 24) n = 24;
            if (n > 108) n = 108;
            su.key_note[k] = (uint8_t)n;
            (void)post_midi(0x90, (uint8_t)n, 102, 3);
        }
        if ((k_rel & (1U << k)) && su.key_note[k] < 128U) {
            (void)post_midi(0x80, su.key_note[k], 0, 3);
            su.key_note[k] = 255;
        }
    }
    for (unsigned i = 0; i < 11U; ++i) {
        unsigned k = black_keys[i];
        if (k_press & (1U << k)) {
            if (su.chord_key < 27U) {
                for (unsigned j = 0; j < 4U; ++j)
                    (void)post_midi(0x81, su.chord_held[j], 0, 3);
            }
            su_chord_notes(su.disc, su.side, su.transpose, i, su.chord_held);
            su.chord_key = (uint8_t)k;
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x91, su.chord_held[j], 88, 3);
        }
        if ((k_rel & (1U << k)) && su.chord_key == k) {
            for (unsigned j = 0; j < 4U; ++j)
                (void)post_midi(0x81, su.chord_held[j], 0, 3);
            su.chord_key = 255;
        }
    }

    su.buttons = c->buttons;
    su.keys = c->keys;
}

static void update_leds(void)
{
    uint32_t bleds = 0, kleds = 0;
    if (!su.night_mode) {
        if (su.views[SU_TRK_LEAD].playing) bleds |= BTN(PLAY);
        if (su.side) bleds |= BTN(SEQ);
        if (sulco_dsp.rpm_mode != SULCO_RPM_33) bleds |= BTN(GLO);
        if (sulco_dsp.brake) bleds |= BTN(ARP);
        if (sulco_dsp.stutter) bleds |= BTN(REC);
        if (sulco_dsp.vinyl_on) bleds |= BTN(EDIT);
        if (sulco_dsp.rain_on) bleds |= BTN(FX);
        if (sulco_dsp.cabinet != SULCO_CAB_HIFI) bleds |= BTN(SCL);
        if (su.drums_on) bleds |= BTN(ENV);
        if (su.views[SU_TRK_LEAD].playing) {
            unsigned step = su.views[SU_TRK_LEAD].play_step;
            kleds |= 1U << white_keys[step & 15U];
        }
        kleds |= su.keys;
    }
    if (bleds != su.btn_leds) {
        for (unsigned i = 0; i < 14U; ++i)
            if (((bleds ^ su.btn_leds) >> i) & 1U) fm1_led_set(i, (bleds >> i) & 1U);
        su.btn_leds = bleds;
    }
    if (kleds != su.leds) {
        for (unsigned i = 0; i < 27U; ++i)
            if (((kleds ^ su.leds) >> i) & 1U) fm1_led_set(14U + i, (kleds >> i) & 1U);
        su.leds = kleds;
    }
}

/* --- Contrato obrigatorio com o SDK do M-VAVE FM-1 --- */
#ifndef FM1_HOST_TEST
static void *const ble_contract[] = {
    (void *)fm1_ble_scan, (void *)fm1_ble_connect, (void *)fm1_ble_disconnect,
    (void *)fm1_ble_get_status, (void *)fm1_ble_get_device,
    (void *)fm1_bluetooth_get_status
};
#endif

void groove_screen_init(void)
{
    memset(&su, 0, sizeof su);
    memset(su.key_note, 255, sizeof su.key_note);
    su.chord_key = 255;
    su.cover = 1;
    su.drums_on = 1;
    su.voice = su_disc_info(0)->voice;
    band_dirty = 0;
    band_next = 0;
    full_redraw = 1;
#ifndef FM1_HOST_TEST
    __asm__ volatile("" : : "r"(ble_contract));
#endif
    fm1_controls_init();
    for (unsigned k = 0; k < 41U; ++k) fm1_led_set(k, 0);
    fm1_screen_init();
    su.boot_ms = su.frame_ms = fm1_millis();
}

void groove_screen_control(void)
{
    struct fm1_controls c;
    fm1_controls_read(&c);
    uint32_t now = fm1_millis();

    if (groove_master_update(c.knob) && now - su.boot_ms > 1000U) {
        char msg[40];
        strcpy(msg, "VOLUME ");
        append_num(msg, (int)((fm1_engine_output_level() * 100U + 63U) / 127U));
        strcat(msg, "%");
        say(msg);
        full_redraw = 1;
    }

    unsigned touched = c.keys || c.buttons;
    for (unsigned i = 0; i < 7U; ++i) touched |= (c.encoders[i] != 0);
    if (su.cover && (touched || now - su.boot_ms >= COVER_MS)) {
        su.cover = 0;
        full_redraw = 1;
    }

    if (!su.ready) {
        if (load_disc(0, 0, 0) == 0) su.ready = 1;
    }

    for (unsigned t = 0; t < SU_TRACKS; ++t) groove_get_view(t, 0, &su.views[t]);

    if (su.ready) {
        handle_controls(&c, now);
        for (unsigned t = 0; t < SU_TRACKS; ++t) groove_get_view(t, 0, &su.views[t]);
    }

    sulco_dsp.playing = su.views[SU_TRK_LEAD].playing ? 1U : 0U;

    if (su.views[SU_TRK_LEAD].playing != su.prev_playing) {
        su.prev_playing = su.views[SU_TRK_LEAD].playing;
        full_redraw = 1;
    }

    if (touched) {
        full_redraw = 1;
        su.frame_ms = now;
    } else if (now - su.frame_ms >= 33U) {
        su.frame_ms = now;
        if (!su.cover) {
            /* Atualiza o cenario vivo (chuva, prato girando, Bento e notinhas) a 30 FPS. */
            mark_rows(38, 146);
            if (su.notice[0] && now - su.notice_ms >= NOTICE_MS) {
                su.notice[0] = 0;
                mark_rows(224, 16);
            }
        }
    }

    update_leds();
    paint_flush(now);
}

void groove_screen_tap(uint32_t now) { (void)groove_tempo_tap(now); }

void groove_screen_mmc(unsigned command)
{
    unsigned stop = command == 1 || command == 9;
    unsigned play = command == 2 || command == 3;
    if (stop || play) (void)post_midi(stop ? 0xfc : 0xfb, 0, 0, 1);
}

#ifdef FM1_HOST_TEST
static const char web_knobs[4][2][12] = {
    {"DESGASTE", "VINIL"}, {"CHUVA", "JANELA"}, {"CALOR", "VALVULA"}, {"PITCH", "PRATO"}
};
int groove_screen_open(unsigned target) { (void)target; return 0; }
int groove_screen_preset(unsigned slot)
{
    if (slot >= SU_DISCS) return -1;
    su.voice = su_disc_info(slot)->voice;
    return load_disc(slot, 0, su.views[SU_TRK_LEAD].playing);
}
unsigned groove_screen_preset_position(void) { return su.disc | (1U << 8) | (1U << 9); }
void groove_screen_web_fine(unsigned fine) { (void)fine; }
unsigned groove_screen_web_context(void) { return 1; }
unsigned groove_screen_web_mask(void) { return 15; }
const void *groove_screen_web_targets(void) { return web_knobs; }
unsigned groove_screen_web_target_count(void) { return 0; }
int groove_screen_web_adjust(unsigned context, unsigned action, unsigned index, unsigned owner, int delta)
{ (void)context; (void)owner; return !action && index < 4 && delta ? (int)index + 3 : -1; }
const char *groove_screen_web_knobs(void) { return &web_knobs[0][0][0]; }
unsigned groove_screen_web_first(void) { return su.views[SU_TRK_LEAD].play_step & ~15U; }
int groove_screen_web_step(unsigned step, unsigned toggle) { (void)step; (void)toggle; return -1; }
void groove_screen_snapshot(uint8_t state[8])
{
    state[0] = su.disc;
    state[1] = su.side;
    state[2] = sulco_dsp.rpm_mode;
    state[3] = sulco_dsp.cabinet;
    state[4] = sulco_dsp.wear;
    state[5] = sulco_dsp.rain_level;
    state[6] = (uint8_t)((sulco_dsp.vinyl_on << 0) | (sulco_dsp.rain_on << 1) |
                         (sulco_dsp.brake << 2) | (sulco_dsp.stutter << 3) |
                         (su.drums_on << 4) | (su.night_mode << 5) | (su.cover << 6));
    state[7] = su.voice;
}
#endif
