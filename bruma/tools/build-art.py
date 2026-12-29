#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
"""Converte as ilustracoes de art/ em app/art.inc.

Uso: python3 tools/build-art.py   (precisa de Pillow e numpy)

A capa vira 240x240 em 16 cores. Cada pose e recortada da folha, sem o papel,
e vira 144x144 com 15 cores comuns a todas e uma transparente. Um codificador
aritmetico adaptativo usa os vizinhos; app/art.c desfaz a conta na RAM."""
import pathlib
from collections import deque
import numpy as np
from PIL import Image, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
SIZE = 144
# Folha e recorte (em milesimos da folha) de cada pose, na ordem de app/art.h.
POSES = [
    ('olha', 1, (55, 380, 330, 690)), ('flauta', 2, (120, 50, 402, 392)),
    ('estrela', 1, (695, 45, 920, 368)), ('rodopio', 1, (352, 392, 660, 725)),
    ('bolhas', 1, (662, 390, 958, 697)), ('deitado', 2, (55, 410, 402, 706)),
    ('cha', 2, (412, 636, 655, 952)), ('boceja', 1, (178, 687, 425, 963)),
    ('sono', 2, (55, 728, 398, 955)), ('acena', 2, (515, 40, 790, 376)),
    ('danca', 1, (90, 45, 365, 380)), ('abraco', 1, (395, 60, 655, 362)),
    ('espia', 2, (395, 362, 680, 612)),
]


def cut(sheet, box):
    """Tira o papel: inunda a partir da borda e guarda so o desenho principal."""
    k = sheet.width / 1000
    image = sheet.crop([int(v * k) for v in box])
    image = image.resize((image.width // 2, image.height // 2), Image.LANCZOS)
    rgb = np.asarray(image).astype(float)
    h, w = rgb.shape[:2]
    rim = np.concatenate([rgb[:4].reshape(-1, 3), rgb[-4:].reshape(-1, 3)])
    paper = np.median(rim, axis=0)
    near = np.abs(rgb - paper).max(axis=2) < 26
    # Fecha as falhas do traco antes de inundar.
    wall = np.asarray(Image.fromarray((~near * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5))) > 0
    outside = np.zeros((h, w), bool)
    queue = deque((y, x) for y in range(h) for x in range(w) if (y in (0, h - 1) or x in (0, w - 1)) and not wall[y, x])
    for y, x in queue: outside[y, x] = True
    while queue:
        y, x = queue.popleft()
        for v, u in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= v < h and 0 <= u < w and not wall[v, u] and not outside[v, u]:
                outside[v, u] = True; queue.append((v, u))
    grown = np.asarray(Image.fromarray((outside * 255).astype('uint8')).filter(ImageFilter.MaxFilter(5))) > 0
    solid = ~(grown & (near | outside))
    # Tracos finos soltos somem na abertura; fica a maior mancha.
    core = Image.fromarray((solid * 255).astype('uint8')).filter(ImageFilter.MinFilter(9)).filter(ImageFilter.MaxFilter(9))
    core = np.asarray(core) > 0
    label = np.zeros((h, w), int); best = (0, 0); n = 0
    for y, x in zip(*np.nonzero(core)):
        if label[y, x]: continue
        n += 1; label[y, x] = n; queue = deque([(y, x)]); count = 0
        while queue:
            a, b = queue.popleft(); count += 1
            for v, u in ((a - 1, b), (a + 1, b), (a, b - 1), (a, b + 1)):
                if 0 <= v < h and 0 <= u < w and core[v, u] and not label[v, u]:
                    label[v, u] = n; queue.append((v, u))
        best = max(best, (count, n))
    body = Image.fromarray(((label == best[1]) * 255).astype('uint8')).filter(ImageFilter.MaxFilter(7))
    mask = (np.asarray(body) > 0) & solid
    ys, xs = np.nonzero(mask)
    box = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)
    return image.crop(box), Image.fromarray((mask * 255).astype('uint8')).crop(box)


def fit(image, mask):
    """Assenta o desenho no meio da base do quadrado."""
    scale = min(SIZE / image.width, SIZE / image.height)
    size = (round(image.width * scale), round(image.height * scale))
    alpha = np.asarray(mask.resize(size, Image.LANCZOS)) > 127
    small = image.filter(ImageFilter.MedianFilter(3)).resize(size, Image.LANCZOS)
    small = np.asarray(small.filter(ImageFilter.UnsharpMask(1, 50, 2)))
    # Restos de papel claro na borda virariam um halo sobre o ceu da noite.
    for _ in range(2):
        inner = np.pad(alpha, 1)
        inner = inner[:-2, 1:-1] & inner[2:, 1:-1] & inner[1:-1, :-2] & inner[1:-1, 2:]
        alpha = alpha & (inner | (small.min(axis=2) < 205))
    x, y = (SIZE - size[0]) // 2, SIZE - size[1]
    rgb, a = np.zeros((SIZE, SIZE, 3), 'uint8'), np.zeros((SIZE, SIZE), bool)
    rgb[y:y + size[1], x:x + size[0]] = small; a[y:y + size[1], x:x + size[0]] = alpha
    return rgb, a


def palette(pixels, count):
    """k-medias em cima do corte mediano, ordenado do escuro ao claro."""
    strip = Image.fromarray(pixels.reshape(1, -1, 3).astype('uint8'))
    colors = np.array(strip.quantize(count, method=Image.Quantize.MEDIANCUT).getpalette()[:count * 3], float).reshape(-1, 3)
    sample = pixels[::max(1, len(pixels) // 60000)].astype(float)
    for _ in range(25):
        near = ((sample[:, None] - colors[None]) ** 2).sum(2).argmin(1)
        for i in range(count):
            if (near == i).any(): colors[i] = sample[near == i].mean(0)
    return colors[np.argsort(colors @ [.3, .59, .11])]


def index(rgb, colors):
    flat = rgb.reshape(-1, 3).astype(float)
    return np.concatenate([((part[:, None] - colors[None]) ** 2).sum(2).argmin(1)
                           for part in np.array_split(flat, 32)]).reshape(rgb.shape[:2])


def calm(picture):
    """Pixels sozinhos adotam a cor do vizinho mais comum: menos ruido e bytes."""
    out = picture.copy()
    h, w = picture.shape
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            around = [picture[y - 1, x], picture[y + 1, x], picture[y, x - 1], picture[y, x + 1]]
            if picture[y, x] and picture[y, x] not in around and 0 not in around:
                out[y, x] = max(set(around), key=around.count)
    return out


class Encoder:
    def __init__(self):
        self.low, self.high, self.out = 0, 0xffffffff, bytearray()
        self.model = {}

    def bit(self, context, value):
        p, n = self.model.get(context, (32768, 0))
        span = self.high - self.low
        mid = self.low + (span >> 16) * p + ((span & 65535) * p >> 16)
        if value: self.high = mid
        else: self.low = mid + 1
        rate = n + 2 if n < 5 else 6
        p += (65535 - p >> rate) if value else -(p >> rate)
        self.model[context] = (min(max(p, 64), 65472), min(n + 1, 5))
        while not (self.low ^ self.high) >> 24:
            self.out.append(self.high >> 24)
            self.low = self.low << 8 & 0xffffffff
            self.high = self.high << 8 & 0xffffffff | 255

    def finish(self):
        self.out += (self.low + 1 & 0xffffffff).to_bytes(4, 'big')
        return bytes(self.out) + b'\0\0\0\0'


def pack(picture):
    """Cada imagem comeca do zero, para o aparelho abrir qualquer uma sozinha.
    Pergunta se o pixel repete o de cima, depois o da esquerda; so entao a cor."""
    coder, size = Encoder(), len(picture)
    for y in range(size):
        for x in range(size):
            value = int(picture[y][x])
            left = int(picture[y][x - 1]) if x else 0
            up = int(picture[y - 1][x]) if y else 0
            corner = int(picture[y - 1][x - 1]) if y and x else 0
            next_ = int(picture[y - 1][x + 1]) if y and x + 1 < size else 0
            around = up * 16 + (left == up) * 8 + (corner == up) * 4 + (corner == left) * 2 + (next_ == up)
            coder.bit(around, value == up)
            if value == up: continue
            if left != up:
                coder.bit(256 + around, value == left)
                if value == left: continue
            node = 1
            for shift in (3, 2, 1, 0):
                coder.bit(512 + left * 16 + node, value >> shift & 1)
                node = node * 2 + (value >> shift & 1)
    return coder.finish()


def main():
    cover = Image.open(ROOT / 'art/capa.jpg').convert('RGB').filter(ImageFilter.MedianFilter(5))
    cover = np.asarray(cover.resize((240, 240), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 40, 2)))
    cover_colors = palette(cover.reshape(-1, 3), 16)
    sheets = {i: Image.open(ROOT / f'art/poses-{i}.jpg').convert('RGB') for i in (1, 2)}
    poses = [fit(*cut(sheets[sheet], box)) for _, sheet, box in POSES]
    colors = palette(np.concatenate([rgb[a] for rgb, a in poses]), 15)
    pictures = [calm(index(cover, cover_colors))]
    pictures += [calm(np.where(a, index(rgb, colors) + 1, 0)) for rgb, a in poses]
    data, starts = b'', []
    for picture in pictures:
        starts.append(len(data))
        data += pack(picture)
    rows = lambda values, n: ',\n'.join(','.join(map(str, values[i:i + n])) for i in range(0, len(values), n))
    table = lambda c: ',\n'.join('    {%d,%d,%d}' % tuple(int(round(v)) for v in row) for row in c)
    (ROOT / 'app/art.inc').write_text(
        '/* Gerado por tools/build-art.py a partir de art/. */\n'
        f'const uint8_t art_cover_colors[16][3] = {{\n{table(cover_colors)}}};\n'
        f'const uint8_t art_colors[16][3] = {{\n    {{0,0,0}},\n{table(colors)}}};\n'
        f'static const uint16_t art_start[] = {{{",".join(map(str, starts))}}};\n'
        f'static const uint8_t art_packed[] = {{\n{rows(data, 32)}}};\n')
    (ROOT / 'build').mkdir(exist_ok=True)
    (ROOT / 'build/art.raw').write_bytes(b''.join(p.astype('uint8').tobytes() for p in pictures))
    look = np.vstack([[[70, 90, 130]], colors]).astype('uint8')
    strip = np.concatenate([look[p] for p in pictures[1:]], axis=1)
    strip = np.pad(strip, ((0, 0), (0, SIZE), (0, 0)))
    strip = np.concatenate([strip[:, :SIZE * 7], strip[:, SIZE * 7:]], axis=0)
    Image.fromarray(strip).save(ROOT / 'build/poses.png')
    Image.fromarray(cover_colors.astype('uint8')[pictures[0]]).save(ROOT / 'build/capa.png')
    print(f'{len(pictures)} imagens, {len(data)} bytes', np.diff(starts))


main()
