#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
"""Converte tria/art/capa.jpg em app/cover_art.inc (240x240, paleta de 16 cores RGB565 + RLE por linha).

Sem alocacao na RAM: screen.c decodifica cada linha direto da Flash durante a faixa DMA.
Uso: python3 tools/build-art.py
"""
import pathlib
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / 'art/capa.jpg'
OUT = ROOT / 'app/cover_art.inc'

def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)

def main():
    img = Image.open(SRC).convert('RGB')
    w, h = img.size
    side = min(w, h)
    left = (w - side) // 2
    top = (h - side) // 2
    img = img.crop((left, top, left + side, top + side)).resize((240, 240), Image.LANCZOS)
    q = img.quantize(colors=16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal_raw = q.getpalette()[:48]
    palette = [rgb565(pal_raw[i], pal_raw[i + 1], pal_raw[i + 2]) for i in range(0, 48, 3)]

    px = list(q.getdata())
    # RLE por linha: cada byte = (cor 0..15) | ((count - 1) << 4), onde count = 1..16.
    rle = bytearray()
    offsets = []
    for y in range(240):
        offsets.append(len(rle))
        row = px[y * 240:(y + 1) * 240]
        x = 0
        while x < 240:
            c = row[x]
            run = 1
            while x + run < 240 and row[x + run] == c and run < 16:
                run += 1
            rle.append((c & 0x0F) | ((run - 1) << 4))
            x += run

    pal_str = ', '.join(f'0x{v:04x}U' for v in palette)
    off_lines = [', '.join(str(v) for v in offsets[i:i + 16]) for i in range(0, 240, 16)]
    rle_lines = [', '.join(str(v) for v in rle[i:i + 24]) for i in range(0, len(rle), 24)]

    OUT.write_text(
        '/* Gerado por tools/build-art.py a partir de art/capa.jpg (240x240, 16 cores RGB565, RLE por linha). */\n'
        f'static const uint16_t cover_pal[16] = {{{pal_str}}};\n'
        'static const uint16_t cover_row_off[240] = {\n' + ',\n'.join(off_lines) + '\n};\n'
        'static const uint8_t cover_rle[] = {\n' + ',\n'.join(rle_lines) + '\n};\n'
    )
    print(f'Capa TRIA empacotada: 16 cores, {len(rle)} bytes RLE + 480 bytes indice -> {OUT}')

if __name__ == '__main__':
    main()
