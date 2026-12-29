#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
"""Poe uma dedicatoria na abertura e o nome da crianca no boa-noite.

Uso: python3 tools/build-dedication.py NOME [art/dedicatoria.png]

A imagem tem letra escura sobre fundo claro, com ate 232x32 pixels. O resultado,
app/dedicatoria.inc, e a imagem ficam fora do git: sao da familia. Sem eles o
firmware compila igual, com a abertura comum."""
import pathlib, sys, unicodedata
import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
if len(sys.argv) < 2: sys.exit(__doc__)
name = unicodedata.normalize('NFD', sys.argv[1].upper()).encode('ascii', 'ignore').decode()
if not name.replace(' ', '').isalnum() or len(name) > 14: sys.exit('Use um nome de ate 14 letras.')
ink = 255 - np.asarray(Image.open(sys.argv[2] if len(sys.argv) > 2 else ROOT / 'art/dedicatoria.png').convert('L')).astype(int)
ink = np.rint(ink * 15 / 255).astype(int)
ink[ink < 2] = 0
ys, xs = np.nonzero(ink)
ink = ink[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
ink = np.pad(ink, ((0, 0), (0, ink.shape[1] & 1)))
h, w = ink.shape
if w > 232 or h > 32: sys.exit(f'Imagem grande demais: {w}x{h}.')
data = (ink[:, ::2] | ink[:, 1::2] << 4).flatten().tolist()
rows = ',\n'.join(','.join(map(str, data[i:i + 32])) for i in range(0, len(data), 32))
(ROOT / 'app/dedicatoria.inc').write_text(
    '/* Gerado por tools/build-dedication.py. Particular: fora do git. */\n'
    f'#define DEDICATED_TO "{name}"\nenum {{ SIGN_W = {w}, SIGN_H = {h} }};\n'
    f'static const uint8_t sign[] = {{\n{rows}}};\n')
print(f'{w}x{h}, {len(data)} bytes, para {name}')
