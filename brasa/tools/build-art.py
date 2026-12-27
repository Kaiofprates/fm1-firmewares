#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
"""Extrai a capa 240x240 e 3 quadros animados 112x112 do mascote cangaceiro
a partir de brasa/art/capa.gif e empacota tudo em app/mascot_art.inc
(paleta compartilhada de 16 cores RGB565 + RLE por linha, zero RAM heap!).

Quadros do mascote:
  0: Olhos abertos (tocando / alerta / parte A)
  1: Olhos fechados (curtindo no balanco / piscando)
  2: Olhos semicerrados (sonhando no sertao / espera / dub)

Uso: python3 tools/build-art.py
"""
import pathlib
from PIL import Image, ImageSequence

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / 'art/capa.gif'
OUT = ROOT / 'app/mascot_art.inc'

COVER_SZ = 240
SPRITE_SZ = 112
FRAME_IDXS = [2, 12, 22]  # aberto, fechado, sonhando

def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)

def clean_bg(img):
    """Limpa residuos cinzentos muito escuros no fundo preto para recorte perfeito."""
    px = img.load()
    w, h = img.size
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            # Remove particulas cinzas/brancas isoladas fora do personagem nas bordas laterais
            if r < 18 and g < 18 and b < 18:
                px[x, y] = (10, 6, 4)
    return img

def encode_rle(indexed_img):
    w, h = indexed_img.size
    data = list(indexed_img.get_flattened_data())
    rle = bytearray()
    offsets = []
    for y in range(h):
        offsets.append(len(rle))
        row = data[y * w:(y + 1) * w]
        x = 0
        while x < w:
            c = row[x]
            run = 1
            while x + run < w and row[x + run] == c and run < 16:
                run += 1
            rle.append((c & 0x0F) | ((run - 1) << 4))
            x += run
    return offsets, rle

def main():
    gif = Image.open(SRC)
    all_frames = [f.convert('RGB') for f in ImageSequence.Iterator(gif)]

    # Recorte quadrado centralizado no cangaceiro (360x360 no meio de 640x360)
    crops = []
    for idx in FRAME_IDXS:
        f = all_frames[min(idx, len(all_frames) - 1)]
        w, h = f.size
        left = (w - h) // 2
        sq = clean_bg(f.crop((left, 0, left + h, h)))
        crops.append(sq)

    cover_rgb = crops[0].resize((COVER_SZ, COVER_SZ), Image.LANCZOS)
    sprites_rgb = [c.resize((SPRITE_SZ, SPRITE_SZ), Image.LANCZOS) for c in crops]

    # Monta uma folha temporaria para gerar 1 paleta otimizada de 16 cores (indice 0 = fundo escuro!)
    atlas = Image.new('RGB', (COVER_SZ + SPRITE_SZ * 3, COVER_SZ), (10, 6, 4))
    atlas.paste(cover_rgb, (0, 0))
    for i, sp in enumerate(sprites_rgb):
        atlas.paste(sp, (COVER_SZ + i * SPRITE_SZ, 0))

    q_atlas = atlas.quantize(colors=16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal_raw = q_atlas.getpalette()[:48]
    pal_rgb = [(pal_raw[i], pal_raw[i + 1], pal_raw[i + 2]) for i in range(0, 48, 3)]

    # Garante que a cor mais escura vire indice 0 (transparente sobre o fundo da tela!).
    darkest = min(range(16), key=lambda i: pal_rgb[i][0] + pal_rgb[i][1] + pal_rgb[i][2])
    remap = list(range(16))
    remap[0], remap[darkest] = darkest, 0
    inv_remap = [0] * 16
    for new_i, old_i in enumerate(remap):
        inv_remap[old_i] = new_i

    palette = [rgb565(*pal_rgb[old_i]) for old_i in remap]
    palette[0] = rgb565(12, 7, 5)  # noite quente do sertao

    def quant_remap(rgb_im):
        q = rgb_im.quantize(palette=q_atlas, dither=Image.Dither.NONE)
        remapped = Image.new('P', q.size)
        remapped.putdata([inv_remap[v] for v in q.get_flattened_data()])
        return remapped

    cov_q = quant_remap(cover_rgb)
    spr_q = [quant_remap(sp) for sp in sprites_rgb]

    cov_off, cov_rle = encode_rle(cov_q)
    spr_rle = bytearray()
    spr_offs = []
    for sp in spr_q:
        base = len(spr_rle)
        offs, rle = encode_rle(sp)
        spr_offs.append([base + o for o in offs])
        spr_rle.extend(rle)

    def fmt_arr(vals, per_line):
        return ',\n'.join(', '.join(str(v) for v in vals[i:i + per_line]) for i in range(0, len(vals), per_line))

    pal_str = ', '.join(f'0x{v:04x}U' for v in palette)
    lines = [
        '/* Gerado por tools/build-art.py a partir de art/capa.gif (16 cores RGB565, RLE por linha). */',
        f'enum {{ BR_SPRITE_SZ = {SPRITE_SZ}, BR_MASCOT_FRAMES = {len(FRAME_IDXS)} }};',
        f'static const uint16_t br_art_pal[16] = {{{pal_str}}};',
        'static const uint16_t br_cover_off[240] = {',
        fmt_arr(cov_off, 16),
        '};',
        'static const uint8_t br_cover_rle[] = {',
        fmt_arr(cov_rle, 24),
        '};',
        f'static const uint16_t br_spr_off[{len(FRAME_IDXS)}][{SPRITE_SZ}] = {{',
    ]
    for i, offs in enumerate(spr_offs):
        sep = ',' if i + 1 < len(spr_offs) else ''
        lines.append('{' + fmt_arr(offs, 16) + '}' + sep)
    lines += [
        '};',
        'static const uint8_t br_spr_rle[] = {',
        fmt_arr(spr_rle, 24),
        '};',
        ''
    ]
    OUT.write_text('\n'.join(lines))
    total = len(cov_rle) + len(spr_rle) + 480 + len(FRAME_IDXS) * SPRITE_SZ * 2
    print(f'Arte BRASA empacotada: capa 240x240 ({len(cov_rle)} B) + 3 quadros {SPRITE_SZ}x{SPRITE_SZ} ({len(spr_rle)} B) = {total} bytes total')

if __name__ == '__main__':
    main()
