#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
"""Converte sulco/art/capa.jpg e sulco/art/poses.jpg em sulco/app/art.inc.

Uso: python3 tools/build-art.py   (requer apenas Python 3 + Pillow)

- Capa: 240x240 em 16 cores RGB565, RLE por linha (0 bytes de SRAM).
- 6 poses do Bento: 112x112 em 15 cores comuns + indice 0 transparente,
  RLE por linha indexado direto da Flash (0 bytes de SRAM, troca instantanea).
"""
from collections import deque
import pathlib
from PIL import Image, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
POSE_SIZE = 112
COVER_SIZE = 240

# 6 poses na grade 3x2 de art/poses.jpg (em milesimos da folha).
# Ordem deve bater com enum sulco_pose em app/art.h:
#   0: CURTINDO, 1: OUVINDO, 2: FREIO, 3: VIRANDO, 4: CAFE, 5: SONECA
POSES = [
    ("curtindo", (15, 60, 345, 495)),
    ("ouvindo",  (345, 60, 655, 495)),
    ("freio",    (645, 60, 985, 495)),
    ("virando",  (15, 505, 355, 945)),
    ("cafe",     (355, 505, 645, 945)),
    ("soneca",   (635, 505, 985, 945)),
]


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def cut_pose(sheet, box):
    """Recorta uma pose e remove o fundo creme por flood-fill + limpeza de halo."""
    w_s, h_s = sheet.size
    crop_box = (
        int(box[0] * w_s / 1000),
        int(box[1] * h_s / 1000),
        int(box[2] * w_s / 1000),
        int(box[3] * h_s / 1000),
    )
    img = sheet.crop(crop_box).convert("RGB")
    # Reduz 2x primeiro para acelerar e suavizar o contorno JPEG.
    img = img.resize((img.width // 2, img.height // 2), Image.LANCZOS)
    w, h = img.size
    px = img.load()

    # Cor media do papel nas bordas.
    rim = [px[x, 0] for x in range(w)] + [px[x, h - 1] for x in range(w)]
    bg = tuple(sorted(c[i] for c in rim)[len(rim) // 2] for i in range(3))

    def is_bg(r, g, b, tol=28):
        return (
            abs(r - bg[0]) <= tol
            and abs(g - bg[1]) <= tol
            and abs(b - bg[2]) <= tol
        )

    # Flood-fill pelas bordas para remover somente o fundo externo.
    outside = [[False] * w for _ in range(h)]
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            if is_bg(*px[x, y]) and not outside[y][x]:
                outside[y][x] = True
                q.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if is_bg(*px[x, y]) and not outside[y][x]:
                outside[y][x] = True
                q.append((x, y))

    while q:
        x, y = q.popleft()
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= nx < w and 0 <= ny < h and not outside[ny][nx]:
                if is_bg(*px[nx, ny], tol=32):
                    outside[ny][nx] = True
                    q.append((nx, ny))

    # Tambem limpa ilhas internas puras do papel creme (ex.: debaixo do arco do fone
    # e o espaco entre as patinhas dianteiras na pose do disco).
    visited_hole = [[False] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            if not outside[y][x] and not visited_hole[y][x] and is_bg(*px[x, y], tol=14):
                visited_hole[y][x] = True
                hq = deque([(x, y)])
                cells = []
                while hq:
                    cx, cy = hq.popleft()
                    cells.append((cx, cy))
                    for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
                        if 0 <= nx < w and 0 <= ny < h and not outside[ny][nx] and not visited_hole[ny][nx]:
                            if is_bg(*px[nx, ny], tol=18):
                                visited_hole[ny][nx] = True
                                hq.append((nx, ny))
                # Ilha grande de papel puro e fundo vazado (nao o brilho do olho).
                if len(cells) >= 36:
                    for cx, cy in cells:
                        outside[cy][cx] = True

    # Pega somente o maior componente conexo interno (remove sujeirinhas soltas).
    comp = [[0] * w for _ in range(h)]
    best_id, best_cnt = 0, 0
    cid = 0
    for y in range(h):
        for x in range(w):
            if not outside[y][x] and comp[y][x] == 0:
                cid += 1
                comp[y][x] = cid
                q = deque([(x, y)])
                cnt = 0
                while q:
                    cx, cy = q.popleft()
                    cnt += 1
                    for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
                        if 0 <= nx < w and 0 <= ny < h and not outside[ny][nx] and comp[ny][nx] == 0:
                            comp[ny][nx] = cid
                            q.append((nx, ny))
                if cnt > best_cnt:
                    best_cnt, best_id = cnt, cid

    mask = Image.new("L", (w, h), 0)
    mpx = mask.load()
    min_x, min_y, max_x, max_y = w, h, 0, 0
    for y in range(h):
        for x in range(w):
            if comp[y][x] == best_id:
                mpx[x, y] = 255
                if x < min_x: min_x = x
                if y < min_y: min_y = y
                if x > max_x: max_x = x
                if y > max_y: max_y = y

    pad = 2
    min_x = max(0, min_x - pad)
    min_y = max(0, min_y - pad)
    max_x = min(w - 1, max_x + pad)
    max_y = min(h - 1, max_y + pad)
    cropped = img.crop((min_x, min_y, max_x + 1, max_y + 1))
    cmask = mask.crop((min_x, min_y, max_x + 1, max_y + 1))

    # Ajusta mantendo proporcao, apoiado na base do quadrado POSE_SIZE x POSE_SIZE.
    scale = min((POSE_SIZE - 4) / cropped.width, (POSE_SIZE - 4) / cropped.height)
    nw = max(1, round(cropped.width * scale))
    nh = max(1, round(cropped.height * scale))
    small = cropped.resize((nw, nh), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 45, 2))
    smask = cmask.resize((nw, nh), Image.LANCZOS)

    canvas = Image.new("RGB", (POSE_SIZE, POSE_SIZE), (0, 0, 0))
    amask = Image.new("L", (POSE_SIZE, POSE_SIZE), 0)
    ox = (POSE_SIZE - nw) // 2
    oy = POSE_SIZE - nh - 1
    canvas.paste(small, (ox, oy))
    amask.paste(smask, (ox, oy))

    # Remove halo claro de 1px na borda (mistura de anti-aliasing com o fundo creme).
    cpx = canvas.load()
    apx = amask.load()
    for _ in range(2):
        erode = []
        for y in range(POSE_SIZE):
            for x in range(POSE_SIZE):
                if apx[x, y] <= 127:
                    continue
                is_edge = (
                    x == 0 or y == 0 or x == POSE_SIZE - 1 or y == POSE_SIZE - 1
                    or apx[x - 1, y] <= 127 or apx[x + 1, y] <= 127
                    or apx[x, y - 1] <= 127 or apx[x, y + 1] <= 127
                )
                if is_edge:
                    r, g, b = cpx[x, y]
                    if min(r, g, b) > 190 and max(r, g, b) - min(r, g, b) < 35:
                        erode.append((x, y))
        for x, y in erode:
            apx[x, y] = 0

    return canvas, amask


def quantize_palette(rgb_list, count):
    """Quantiza uma lista de pixels RGB para `count` cores (ordenadas por luminancia)."""
    n = len(rgb_list)
    strip = Image.new("RGB", (n, 1))
    strip.putdata(rgb_list)
    q = strip.quantize(colors=count, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[: count * 3]
    cols = [(pal[i], pal[i + 1], pal[i + 2]) for i in range(0, len(pal), 3)]
    cols.sort(key=lambda c: 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2])
    return cols


def nearest_idx(r, g, b, cols):
    best_i, best_d = 0, 1 << 30
    for i, (cr, cg, cb) in enumerate(cols):
        dr, dg, db = r - cr, g - cg, b - cb
        # Peso perceptivo simples.
        d = dr * dr * 3 + dg * dg * 4 + db * db * 2
        if d < best_d:
            best_d, best_i = d, i
    return best_i


def rle_encode_rows(grid, width, height):
    """Codifica cada linha em bytes (cor << 4) | (run - 1), run in 1..16."""
    data = bytearray()
    offsets = []
    for y in range(height):
        offsets.append(len(data))
        row = grid[y]
        x = 0
        while x < width:
            c = row[x]
            run = 1
            while x + run < width and row[x + run] == c and run < 16:
                run += 1
            data.append(((c & 0x0F) << 4) | ((run - 1) & 0x0F))
            x += run
    return data, offsets


def calm_grid(grid, width, height, keep_zero=True):
    """Remove pixels isolados de 1px para melhorar nitidez e compressao."""
    out = [row[:] for row in grid]
    for y in range(1, height - 1):
        for x in range(1, width - 1):
            c = grid[y][x]
            if keep_zero and c == 0:
                continue
            nb = (grid[y - 1][x], grid[y + 1][x], grid[y][x - 1], grid[y][x + 1])
            if c not in nb and (not keep_zero or 0 not in nb):
                out[y][x] = max(set(nb), key=nb.count)
    return out


def main():
    # 1) Capa 240x240 em 16 cores.
    cover_img = Image.open(ROOT / "art/capa.jpg").convert("RGB")
    cover_img = cover_img.resize((COVER_SIZE, COVER_SIZE), Image.LANCZOS)
    cover_img = cover_img.filter(ImageFilter.UnsharpMask(1, 35, 2))
    cover_q = cover_img.quantize(colors=16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    raw_pal = cover_q.getpalette()[: 16 * 3]
    cover_cols = [(raw_pal[i], raw_pal[i + 1], raw_pal[i + 2]) for i in range(0, 48, 3)]
    # Reordena paleta por luminancia e remapeia indices.
    order = sorted(range(16), key=lambda i: 0.30 * cover_cols[i][0] + 0.59 * cover_cols[i][1] + 0.11 * cover_cols[i][2])
    inv = [0] * 16
    for new_i, old_i in enumerate(order):
        inv[old_i] = new_i
    cover_cols = [cover_cols[i] for i in order]
    cpx = cover_q.load()
    cover_grid = [[inv[cpx[x, y]] for x in range(COVER_SIZE)] for y in range(COVER_SIZE)]
    cover_grid = calm_grid(cover_grid, COVER_SIZE, COVER_SIZE, keep_zero=False)
    cover_rle, cover_rows = rle_encode_rows(cover_grid, COVER_SIZE, COVER_SIZE)

    # 2) 6 poses do Bento em 112x112 (paleta comum de 15 cores + 0 transparente).
    sheet = Image.open(ROOT / "art/poses.jpg").convert("RGB")
    cut_list = []
    opaque_pixels = []
    for name, box in POSES:
        canvas, amask = cut_pose(sheet, box)
        cut_list.append((name, canvas, amask))
        cpx, apx = canvas.load(), amask.load()
        for y in range(POSE_SIZE):
            for x in range(POSE_SIZE):
                if apx[x, y] > 127:
                    opaque_pixels.append(cpx[x, y])

    pose_cols = quantize_palette(opaque_pixels, 15)
    # Indice 0 e transparente (cor 0x0000); 1..15 sao as 15 cores do Bento.
    pose_pal16 = [(0, 0, 0)] + pose_cols

    pose_rle = bytearray()
    pose_rows = []
    debug_strip = Image.new("RGB", (POSE_SIZE * len(POSES), POSE_SIZE), (30, 36, 56))
    dpx = debug_strip.load()

    for pi, (name, canvas, amask) in enumerate(cut_list):
        cpx, apx = canvas.load(), amask.load()
        grid = [[0] * POSE_SIZE for _ in range(POSE_SIZE)]
        for y in range(POSE_SIZE):
            for x in range(POSE_SIZE):
                if apx[x, y] > 127:
                    grid[y][x] = 1 + nearest_idx(*cpx[x, y], pose_cols)
        grid = calm_grid(grid, POSE_SIZE, POSE_SIZE, keep_zero=True)
        # Renderiza no preview de verificacao (sobre fundo azul noturno).
        for y in range(POSE_SIZE):
            for x in range(POSE_SIZE):
                idx = grid[y][x]
                if idx:
                    dpx[pi * POSE_SIZE + x, y] = pose_pal16[idx]
        base = len(pose_rle)
        rle, offs = rle_encode_rows(grid, POSE_SIZE, POSE_SIZE)
        pose_rle.extend(rle)
        pose_rows.append([base + o for o in offs])

    # Salva preview de debug temporario fora do repo? Nao, salva so se pedirmos ou imprime stats.
    # Escreve app/art.inc.
    lines = [
        "/* Gerado por tools/build-art.py — nao editar na mao. */",
        f"#define SULCO_COVER_SIZE {COVER_SIZE}U",
        f"#define SULCO_POSE_SIZE {POSE_SIZE}U",
        f"#define SULCO_POSE_COUNT {len(POSES)}U",
        "",
        "static const uint16_t art_cover_pal[16] = {",
        "    " + ", ".join(f"0x{rgb565(*c):04X}U" for c in cover_cols),
        "};",
        "",
        "static const uint16_t art_pose_pal[16] = {",
        "    " + ", ".join(f"0x{rgb565(*c):04X}U" for c in pose_pal16),
        "};",
        "",
        f"static const uint16_t art_cover_row[{COVER_SIZE}] = {{",
    ]
    for i in range(0, len(cover_rows), 16):
        lines.append("    " + ", ".join(str(v) for v in cover_rows[i : i + 16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint8_t art_cover_rle[{len(cover_rle)}] = {{")
    for i in range(0, len(cover_rle), 20):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in cover_rle[i : i + 20]) + ",")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint16_t art_pose_row[{len(POSES)}][{POSE_SIZE}] = {{")
    for pi, offs in enumerate(pose_rows):
        lines.append(f"    {{ /* {POSES[pi][0]} */")
        for i in range(0, len(offs), 16):
            lines.append("        " + ", ".join(str(v) for v in offs[i : i + 16]) + ",")
        lines.append("    },")
    lines.append("};")
    lines.append("")
    lines.append(f"static const uint8_t art_pose_rle[{len(pose_rle)}] = {{")
    for i in range(0, len(pose_rle), 20):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in pose_rle[i : i + 20]) + ",")
    lines.append("};")

    out_path = ROOT / "app/art.inc"
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    # Salva tira de debug no diretorio de scratch se existir argumento --debug.
    import sys
    if len(sys.argv) > 1 and sys.argv[1] == "--debug":
        out_dbg = pathlib.Path(sys.argv[2])
        out_dbg.parent.mkdir(parents=True, exist_ok=True)
        debug_strip.save(out_dbg)

    total = len(cover_rle) + len(pose_rle) + len(cover_rows) * 2 + len(POSES) * POSE_SIZE * 2
    print(f"app/art.inc gerado: capa={len(cover_rle)} B, 6 poses={len(pose_rle)} B, total Flash={total} B, RAM=0 B")


if __name__ == "__main__":
    main()
