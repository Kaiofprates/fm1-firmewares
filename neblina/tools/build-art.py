#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
"""Converte art/capa.jpg e art/quadros.jpg em app/art.inc.

Uso: python3 tools/build-art.py   (precisa de Pillow e numpy)

A capa abre o aparelho em 240x240. Cada quadro vira 136x118 em 16 tons, com o fundo da folha removido para a
personagem flutuar no preto da tela. Um codificador aritmetico adaptativo usa
os vizinhos de cima e da esquerda; app/art.c desfaz a conta na RAM."""
import pathlib
import numpy as np
from PIL import Image, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
W, H, CROP = 136, 118, (381, 330)
# Canto do recorte em cada celula: alinha as cabecas entre os quadros.
ORIGIN = [(185, 60), (175, 28), (173, 36), (185, 28), (169, 46), (173, 60)]
FOGGY = (0, 5)  # neblina ate a borda: fundo fixo e margens esfumadas


def frames():
    sheet = Image.open(ROOT / 'art/quadros.jpg').convert('L')
    k = sheet.width / 2000
    for i, (ox, oy) in enumerate(ORIGIN):
        x, y = (74, 711, 1348)[i % 3], (214, 666)[i // 3]
        cell = np.asarray(sheet.crop([int(v * k) for v in (x + 3, y + 3, x + 575, y + 317)])).astype(float)
        if i in FOGGY:
            ground = np.linspace(30, 45, len(cell))
        else:
            sides = np.concatenate([cell[:, 8:60], cell[:, -60:-8]], axis=1)
            ground = np.percentile(sides, 35, axis=1)
            ground = np.convolve(np.pad(ground, 20, 'edge'), np.ones(41) / 41, 'valid')
        light = np.clip((cell - ground[:, None] - 10) * 255 / 200, 0, 255).astype('uint8')
        image = Image.fromarray(light).crop((ox, oy, ox + CROP[0], oy + CROP[1]))
        small = np.asarray(image.resize((W, H), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 60, 2))).astype(float)
        soft = 20 if i in FOGGY else 5
        edge = np.minimum(np.minimum(np.arange(W), np.arange(W)[::-1])[None, :] / soft,
                          np.minimum(np.arange(H), np.arange(H)[::-1])[:, None] / soft)
        yield np.rint(small * np.clip(edge, 0, 1) / 17).astype(int)


def cover():
    """Recorte central da capa. O subtitulo some: ilegivel nesse tamanho."""
    image = Image.open(ROOT / 'art/capa.jpg').convert('L')
    k = image.width / 2000
    light = np.asarray(image).astype(float)
    # Apaga so os tracos claros do subtitulo, repondo o fundo em volta deles.
    y0, y1, x0, x1 = (int(v * k) for v in (184, 218, 640, 1360))
    top, bottom = light[y0 - 6:y0].mean(0)[x0:x1], light[y1:y1 + 6].mean(0)[x0:x1]
    blend = np.linspace(0, 1, y1 - y0)[:, None]
    light[y0:y1, x0:x1] = top * (1 - blend) + bottom * blend
    image = Image.fromarray(light.astype('uint8')).crop([int(v * k) for v in (490, 55, 1510, 1075)])
    small = np.asarray(image.filter(ImageFilter.MedianFilter(5)).resize((240, 240), Image.LANCZOS)).astype(float)
    return np.rint(np.clip((small - 22) * 255 / 215, 0, 255) / 17).astype(int)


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


def main():
    pictures, coder = [cover(), *frames()], Encoder()
    for picture in pictures:
        for y in range(len(picture)):
            for x in range(len(picture[0])):
                left = picture[y][x - 1] if x else 0
                up = picture[y - 1][x] if y else 0
                node = 1
                for shift in (3, 2, 1, 0):
                    value = int(picture[y][x]) >> shift & 1
                    coder.bit((up, left, node), value)
                    node = node * 2 + value
    data = coder.finish()
    lines = [','.join(map(str, data[i:i + 32])) for i in range(0, len(data), 32)]
    (ROOT / 'app/art.inc').write_text(
        '/* Gerado por tools/build-art.py a partir de art/. */\n'
        'static const uint8_t art_packed[] = {\n' + ',\n'.join(lines) + '};\n')
    raw = b''.join(bytes(int(v) for v in p.flat) for p in pictures)
    (ROOT / 'build').mkdir(exist_ok=True)
    (ROOT / 'build/art.raw').write_bytes(raw)  # conferencia em tests/
    strip = Image.fromarray((np.concatenate(pictures[1:], axis=1) * 17).astype('uint8'))
    strip.save(ROOT / 'build/art.png')
    Image.fromarray((pictures[0] * 17).astype('uint8')).save(ROOT / 'build/cover.png')
    print(f'{len(pictures)} imagens, {len(data)} bytes')


main()
