/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRUMA: ruido, vento, mata, cachoeira e sinos em aritmetica inteira.
 *
 * Roda dentro da interrupcao de audio, um bloco de 128 quadros por vez, sem
 * libc, sem divisoes e sem tabelas na Flash. Quase tudo decide o que fazer uma
 * vez por bloco (2,9 ms) e so filtra ou soma por amostra. */
#include "nature.h"

enum { FRAMES = FM1_BLOCK_FRAMES, ECHO = 4096, BIRDS = 2, DROPS = 3, BELLS = 5, FULL = 32767 };
#define HZ(f) ((uint32_t)((f) * 97391.55))   /* passo de fase para f Hz */
struct bird { uint32_t phase, inc; int32_t slide, env, target; uint16_t wait; uint8_t kind, syllable, on, pan, loud; int8_t tune; };
struct drop { uint32_t phase, inc; int32_t env, slide; uint8_t pan; };
struct bell { uint32_t phase[2], inc[2]; int32_t env[2], rise[2]; uint8_t pan; };
struct nature_control nature;
static struct {
    uint32_t seed;
    int32_t gain[NA_LAYERS], music;
    int32_t noise[2][2], hush[2], roar[2][3], leaf[2];
    int32_t low[2], band[2], gust, gust_to, tone, tone_to, swell, swell_to;
    uint16_t gust_wait, swell_wait, bell_wait;
    uint8_t cluster;
    struct bird bird[BIRDS];
    struct drop drop[DROPS];
    struct bell bell[BELLS];
    unsigned at;
    int32_t damp;
} n = {.seed = 20261229U, .gust = 9000, .tone = 1500, .bell_wait = 60,
       .bird = {{.wait = 250, .syllable = 255}, {.wait = 900, .syllable = 255}}};
static int32_t bus[FM1_BLOCK_WORDS], send[FRAMES];
static int16_t echo[ECHO];

/* Um canto: ate quatro silabas (Hz/16 no comeco e no fim, duracao e pausa em
 * blocos), quantas silabas ao todo e a espera ate o proximo canto. */
static const struct song {
    struct { uint8_t from, to, length, gap; } part[4];
    uint8_t count, volume, wait;
} songs[] FM1_AUDIO_DATA = {
    {{{158, 176, 34, 22}, {182, 158, 46, 26}, {190, 146, 84, 40}, {0, 0, 0, 0}}, 3, 78, 5},     /* tres notas */
    {{{170, 205, 15, 8}, {212, 178, 12, 7}, {186, 232, 17, 12}, {216, 164, 22, 18}}, 8, 58, 4}, /* gorjeio */
    {{{132, 128, 100, 40}, {108, 106, 130, 60}, {0, 0, 0, 0}, {0, 0, 0, 0}}, 2, 82, 6},         /* assobio */
    {{{214, 196, 9, 7}, {218, 198, 9, 7}, {212, 192, 9, 7}, {208, 186, 10, 8}}, 11, 40, 5},     /* trinado */
    {{{255, 252, 5, 4}, {255, 252, 5, 4}, {255, 252, 5, 4}, {255, 252, 5, 130}}, 24, 20, 2},    /* grilo */
    {{{25, 24, 110, 90}, {25, 25, 40, 26}, {26, 25, 40, 30}, {25, 23, 160, 60}}, 4, 127, 8}};   /* coruja */
/* Uma oitava a partir do do 6 (1046,5 Hz) e a escala pentatonica. */
static const uint32_t pitch[12] FM1_AUDIO_DATA = {
    HZ(1046.50), HZ(1108.73), HZ(1174.66), HZ(1244.51), HZ(1318.51), HZ(1396.91),
    HZ(1479.98), HZ(1567.98), HZ(1661.22), HZ(1760.00), HZ(1864.66), HZ(1975.53)};
static const uint8_t pentatonic[5] FM1_AUDIO_DATA = {0, 2, 4, 7, 9};

#define INLINE static inline __attribute__((always_inline))
INLINE int32_t mul(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }
INLINE uint32_t dice(void) { return n.seed = n.seed * 1664525U + 1013904223U; }
/* 0..range-1, sem divisao; os bits altos sao os bons. */
INLINE uint32_t pick(uint32_t range) { return ((dice() >> 16) * range) >> 16; }
/* Seno por parabola corrigida, -32767..32767. */
INLINE int32_t sine(uint32_t phase)
{
    int32_t x = (int32_t)phase >> 16, a = x < 0 ? -x : x;
    int32_t y = (x * (32768 - a)) >> 13;
    if (y > FULL) y = FULL; else if (y < -FULL) y = -FULL;
    a = y < 0 ? -y : y;
    return y + (((((y * a) >> 15) - y) * 7373) >> 15);
}

unsigned nature_gust(void) { return (unsigned)n.gust >> 7; }

/* Ruido branco amaciado: brilho em cima, corpo embaixo, sem chiado cortante. */
static FM1_AUDIO_CODE void noise_block(int32_t gain, int32_t step)
{
    for (unsigned i = 0; i < FRAMES; ++i, gain += step)
        for (unsigned c = 0; c < 2; ++c) {
            int32_t white = (int32_t)dice() >> 10, *s = n.noise[c];
            s[0] += (white - s[0]) >> 1;
            s[1] += (white - s[1]) >> 4;
            n.hush[c] += ((s[0] >> 1) + s[1] * 2 - n.hush[c]) >> 1;
            bus[i * 2U + c] += mul(n.hush[c], gain);
        }
}
/* Rajadas: um passa-faixa que passeia entre 180 e 700 Hz, um por ouvido. */
static FM1_AUDIO_CODE void wind_block(int32_t gain, int32_t step)
{
    int32_t cut = n.tone, wide = cut + (cut >> 4), force = 5000 + n.gust;
    for (unsigned i = 0; i < FRAMES; ++i, gain += step)
        for (unsigned c = 0; c < 2; ++c) {
            int32_t white = (int32_t)dice() >> 12, f = c ? wide : cut;
            n.low[c] += mul(n.band[c], f);
            int32_t high = white - n.low[c] - (n.band[c] >> 2);
            n.band[c] += mul(high, f);
            bus[i * 2U + c] += mul(mul(n.band[c] * 5, force), gain);
        }
}
/* Folhas: so o agudo do ruido, que cresce com a rajada. */
static FM1_AUDIO_CODE void leaves_block(int32_t gain, int32_t step)
{
    int32_t force = 3000 + (mul(n.gust, n.gust) >> 1);
    for (unsigned i = 0; i < FRAMES; ++i, gain += step)
        for (unsigned c = 0; c < 2; ++c) {
            int32_t white = (int32_t)dice() >> 10;
            n.leaf[c] += (white - n.leaf[c]) >> 2;
            bus[i * 2U + c] += mul(mul((white - n.leaf[c]) >> 1, force), gain);
        }
}
static FM1_AUDIO_CODE void bird_next(struct bird *b)
{
    const struct song *s = &songs[b->kind];
    if (b->on) {                             /* fim da silaba: pausa */
        b->on = 0; b->target = 0;
        b->wait = s->part[b->syllable & 3U].gap;
        if (++b->syllable < s->count) return;
        b->wait = (uint16_t)(s->wait * 100U + pick(s->wait * 260U));
        b->syllable = 255;
        return;
    }
    if (b->syllable == 255) {                /* novo canto, outra ave, outra distancia */
        unsigned night = pick(255U) < nature.night;
        unsigned lane = (unsigned)(b - n.bird);
        b->kind = (uint8_t)(night ? 4U + (lane && pick(3U) == 0) : pick(4U));
        if (night && !lane) b->kind = 4;
        b->syllable = 0;
        b->tune = (int8_t)((int)pick(25U) - 12);
        b->loud = (uint8_t)(70U + pick(120U)); b->pan = (uint8_t)(40U + pick(176U));
        s = &songs[b->kind];
    }
    unsigned p = b->syllable & 3U;
    uint32_t from = s->part[p].from * HZ(16), to = s->part[p].to * HZ(16);
    from += (uint32_t)((int32_t)(from >> 8) * b->tune); to += (uint32_t)((int32_t)(to >> 8) * b->tune);
    b->inc = from; b->on = 1; b->wait = s->part[p].length;
    /* Quanto o som desliza por bloco: distancia x 1/duracao, em 1/256. */
    int32_t reach = (int32_t)(to - from) >> 8, share = 0;
    for (int32_t room = 256; room >= b->wait; room -= b->wait) ++share;
    b->slide = reach * share;
    b->target = (int32_t)s->volume * b->loud;
}
static FM1_AUDIO_CODE void birds_block(int32_t gain, int32_t step)
{
    for (unsigned v = 0; v < BIRDS; ++v) {
        struct bird *b = &n.bird[v];
        if (b->wait) --b->wait;
        if (!b->wait) bird_next(b);
        if (b->on) b->inc += (uint32_t)b->slide;
        int32_t from = b->env, to = from + ((b->target - from) >> (b->kind == 5 ? 4 : 2));
        if (to < 8 && !b->on) to = 0;
        b->env = to;
        if (!from && !to) continue;
        int32_t rise = (to - from) >> 7, level = from, g = gain;
        int32_t right = b->pan, left = 256 - right;
        for (unsigned i = 0; i < FRAMES; ++i, level += rise, g += step) {
            int32_t s = mul(sine(b->phase) * 72, mul(level, g));
            b->phase += b->inc;
            bus[i * 2U] += (s * left) >> 8; bus[i * 2U + 1U] += (s * right) >> 8;
            send[i] += s;
        }
    }
}
/* Agua: o ronco da queda, o chiado da espuma e as gotas que borbulham. */
static FM1_AUDIO_CODE void water_block(int32_t gain, int32_t step)
{
    int32_t force = 14000 + (n.swell >> 2), first = gain;
    for (unsigned i = 0; i < FRAMES; ++i, gain += step)
        for (unsigned c = 0; c < 2; ++c) {
            int32_t white = (int32_t)dice() >> 10, *s = n.roar[c];
            s[0] += (white - s[0]) >> 3;
            s[1] += (s[0] - s[1]) >> 3;
            s[2] += (s[1] - s[2]) >> 7;
            bus[i * 2U + c] += mul(mul((s[1] - s[2]) * 3 + (s[0] >> 1), force), gain);
        }
    if (pick(20U) == 0) {
        struct drop *d = &n.drop[pick(DROPS)];
        if (d->env < 400) {
            uint32_t size = pick(256U);
            d->inc = HZ(420) + size * HZ(4); d->slide = (int32_t)(d->inc >> 6);
            d->env = (int32_t)(2500U + pick(9000U)); d->pan = (uint8_t)pick(256U); d->phase = 0;
        }
    }
    for (unsigned v = 0; v < DROPS; ++v) {
        struct drop *d = &n.drop[v];
        if (d->env < 64) { d->env = 0; continue; }
        int32_t to = d->env - (d->env >> 4), rise = (to - d->env) >> 7, level = d->env, g = first;
        int32_t right = d->pan, left = 256 - right;
        for (unsigned i = 0; i < FRAMES; ++i, level += rise, g += step) {
            int32_t s = mul(sine(d->phase) * 40, mul(level, g));
            d->phase += d->inc;
            bus[i * 2U] += (s * left) >> 8; bus[i * 2U + 1U] += (s * right) >> 8;
        }
        d->env = to; d->inc += (uint32_t)d->slide;
    }
}
static FM1_AUDIO_CODE void bell_strike(void)
{
    struct bell *b = &n.bell[0];
    for (unsigned v = 1; v < BELLS; ++v) if (n.bell[v].env[0] < b->env[0]) b = &n.bell[v];
    unsigned note = nature.tonic + pentatonic[pick(5U)], octave = pick(3U) == 0;
    while (note > 11U) { note -= 12U; ++octave; }
    uint32_t inc = pitch[note];
    if (octave) inc <<= 1;
    /* Tubo de metal: o segundo modo fica 2,76 vezes acima e morre antes. */
    b->inc[0] = inc; b->inc[1] = inc * 2U + (inc >> 1) + (inc >> 2);
    int32_t loud = (int32_t)(3500U + pick(5500U));
    if (octave) loud -= loud >> 2;
    b->rise[0] = loud; b->rise[1] = loud >> 2;
    b->pan = (uint8_t)(30U + pick(196U));
}
/* Sinos de vento: poucas notas soltas que se juntam quando a rajada passa. */
static FM1_AUDIO_CODE void bells_block(int32_t gain, int32_t step)
{
    if (n.bell_wait) --n.bell_wait;
    else {
        bell_strike();
        if (n.cluster) { --n.cluster; n.bell_wait = (uint16_t)(35U + pick(130U)); }
        else {
            n.cluster = (uint8_t)pick(2U + ((unsigned)n.gust >> 13));
            n.bell_wait = (uint16_t)(420U + pick(900U));
        }
    }
    for (unsigned v = 0; v < BELLS; ++v) {
        struct bell *b = &n.bell[v];
        int32_t right = b->pan, left = 256 - right;
        for (unsigned p = 0; p < 2; ++p) {
            int32_t from = b->env[p], to = from - (from >> (p ? 6 : 9)) - 1;
            if (b->rise[p]) {                /* sobe em tres blocos, sem estalo */
                to = from + (b->rise[p] >> 1); b->rise[p] >>= 1;
                if (b->rise[p] < 64) b->rise[p] = 0;
            }
            if (to < 0) to = 0;
            b->env[p] = to;
            if (!from && !to) continue;
            int32_t change = (to - from) >> 7, level = from, g = gain;
            for (unsigned i = 0; i < FRAMES; ++i, level += change, g += step) {
                int32_t s = mul(sine(b->phase[p]) * 96, mul(level, g));
                b->phase[p] += b->inc[p];
                bus[i * 2U] += (s * left) >> 8; bus[i * 2U + 1U] += (s * right) >> 8;
                send[i] += s;
            }
        }
    }
}
/* Passeios lentos: rajadas, altura do vento e a respiracao da agua. */
static FM1_AUDIO_CODE void weather(void)
{
    if (n.gust_wait) --n.gust_wait;
    else {
        n.gust_to = (int32_t)pick(27000U); n.tone_to = 850 + (int32_t)pick(1700U) + (n.gust_to >> 5);
        n.gust_wait = (uint16_t)(300U + pick(1100U));
    }
    if (n.swell_wait) --n.swell_wait;
    else { n.swell_to = (int32_t)pick(32000U); n.swell_wait = (uint16_t)(40U + pick(200U)); }
    n.gust += (n.gust_to - n.gust) >> 8;
    n.tone += (n.tone_to - n.tone) >> 8;
    n.swell += (n.swell_to - n.swell) >> 6;
}
FM1_AUDIO_CODE void nature_mix(int32_t *output)
{
    int32_t from[NA_LAYERS], step[NA_LAYERS];
    /* A barreira impede o compilador de trocar o laco por memset, que mora na
     * Flash e nao pode ser chamado daqui. */
    for (unsigned i = 0; i < FRAMES; ++i) {
        bus[i * 2U] = bus[i * 2U + 1U] = send[i] = 0;
        __asm__ volatile("" ::: "memory");
    }
    /* Do silencio ao cheio em um segundo e meio: nada entra de repente. */
    for (unsigned v = 0; v < NA_LAYERS; ++v) {
        int32_t change = (int32_t)nature.level[v] - n.gain[v];
        change = change > 64 ? 64 : change < -64 ? -64 : change;
        from[v] = n.gain[v]; step[v] = change >> 7;
        n.gain[v] += change;
    }
    weather();
    if (from[NA_NOISE] | n.gain[NA_NOISE]) noise_block(from[NA_NOISE], step[NA_NOISE]);
    if (from[NA_WIND] | n.gain[NA_WIND]) wind_block(from[NA_WIND], step[NA_WIND]);
    if (from[NA_FOREST] | n.gain[NA_FOREST]) {
        leaves_block(from[NA_FOREST], step[NA_FOREST]);
        birds_block(from[NA_FOREST], step[NA_FOREST]);
    }
    if (from[NA_WATER] | n.gain[NA_WATER]) water_block(from[NA_WATER], step[NA_WATER]);
    if (from[NA_BELLS] | n.gain[NA_BELLS]) bells_block(from[NA_BELLS], step[NA_BELLS]);
    /* Aves e sinos ecoam ao longe, cada ouvido com o seu atraso. */
    int32_t change = (int32_t)nature.music - n.music, level = n.music;
    change = change > 128 ? 128 : change < -128 ? -128 : change;
    int32_t slope = change >> 7;
    for (unsigned i = 0; i < FRAMES; ++i, level += slope) {
        unsigned at = n.at;
        int32_t l = echo[(at - 2357U) & (ECHO - 1U)], r = echo[(at - 3571U) & (ECHO - 1U)];
        n.damp += ((l + r) * 64 - n.damp) >> 1;
        int32_t back = (n.damp + (n.damp >> 2)) + (send[i] >> 1);
        back >>= 8;
        echo[at] = (int16_t)(back > FULL ? FULL : back < -FULL ? -FULL : back);
        n.at = (at + 1U) & (ECHO - 1U);
        output[i * 2U] = mul(output[i * 2U], level) + bus[i * 2U] + l * 160;
        output[i * 2U + 1U] = mul(output[i * 2U + 1U], level) + bus[i * 2U + 1U] + r * 160;
    }
    n.music += change;
}
