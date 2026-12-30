// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Renderiza telas reais do firmware SULCO rodando em WebAssembly:
//   art/telas.png  (grade 3x2 com capa + 5 estados vivos e todas as poses do Bento)
//   art/discos.png (grade 4x2 com todos os 8 LPs e seus selos coloridos)
//   art/sulco.gif  (animacao real: capa -> tocando -> freio -> lado B -> madrugada)
import { readFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const wasmBytes = readFileSync(join(root, 'build/preview/sulco.wasm'));
const { instance } = await WebAssembly.instantiate(wasmBytes, {
  wasi_snapshot_preview1: {
    proc_exit: () => {},
    fd_write: () => 0,
    fd_close: () => 0,
    fd_seek: () => 0,
    environ_sizes_get: () => 0,
    environ_get: () => 0,
    clock_time_get: () => 0,
  },
});
const sim = instance.exports;
const block = sim.sim_block_frames();

function stepMs(ms) {
  const blocks = Math.max(1, Math.round((ms * 44100) / (1000 * block)));
  for (let i = 0; i < blocks; i++) sim.sim_render();
}

function press(btn, holdMs = 80) {
  sim.sim_control(0, btn, 1);
  stepMs(holdMs);
  sim.sim_control(0, btn, 0);
  stepMs(40);
}

function turn(enc, delta) {
  sim.sim_control(2, enc, delta);
  stepMs(60);
}

function grabRgb() {
  const src = new Uint16Array(sim.memory.buffer, sim.sim_pixels(), 240 * 240);
  const rgb = Buffer.alloc(240 * 240 * 3);
  for (let i = 0, j = 0; i < src.length; i++, j += 3) {
    const c = src[i];
    rgb[j] = ((c >> 11) & 31) * 255 / 31;
    rgb[j + 1] = ((c >> 5) & 63) * 255 / 63;
    rgb[j + 2] = (c & 31) * 255 / 31;
  }
  return rgb;
}

const tmpDir = join(root, 'build/frames');
mkdirSync(tmpDir, { recursive: true });

// 1) Capa de abertura (antes do timeout de 2.6s)
sim.sim_boot(1);
stepMs(180);
const coverFrame = grabRgb();
writeFileSync(join(tmpDir, 's0_cover.raw'), coverFrame);

// 2) Sai da capa -> IPANEMA 64 parado tomando cafe + chuva na janela
stepMs(2700);
const cafeFrame = grabRgb();
writeFileSync(join(tmpDir, 's1_cafe.raw'), cafeFrame);

// 3) PLAY: tocando Bossa Nova (Bento curtindo + prato girando + agulha no disco)
press(12, 60); // PLAY
stepMs(700);
const playFrame = grabRgb();
writeFileSync(join(tmpDir, 's2_play.raw'), playFrame);

// Captura sequencia para o GIF animado enquanto toca!
const gifFrames = [];
for (let i = 0; i < 6; i++) gifFrames.push(coverFrame);
for (let i = 0; i < 8; i++) {
  stepMs(110);
  gifFrames.push(grabRgb());
}

// 4) Troca para CONSOLACAO + segurar ARP (FREIO DE PRATO -> Bento segura o vinil!)
turn(0, 1); // CONSOLACAO
stepMs(1600); // deixa passar a pose de virando
sim.sim_control(0, 10, 1); // segura ARP (FREIO)
stepMs(280);
const brakeFrame = grabRgb();
writeFileSync(join(tmpDir, 's3_brake.raw'), brakeFrame);
for (let i = 0; i < 6; i++) {
  stepMs(100);
  gifFrames.push(grabRgb());
}
sim.sim_control(0, 10, 0); // solta freio
stepMs(300);

// 5) Vai para SEBO 23H, ativa 16 RPM (GLO x2) e vira pro Lado B (SEQ -> Bento segurando o LP!)
turn(0, 2); // SEBO 23H (disc 3)
press(7, 60); // 45 RPM
press(7, 60); // 16 RPM HALF-SPEED
press(11, 60); // SEQ -> LADO B (dispara POSE_VIRANDO!)
stepMs(180);
const flipFrame = grabRgb();
writeFileSync(join(tmpDir, 's4_flip.raw'), flipFrame);
for (let i = 0; i < 6; i++) {
  stepMs(110);
  gifFrames.push(grabRgb());
}

// 6) Vai para ULTIMA FAIXA, desliga chuva (lua na janela!) e ativa MODO MADRUGADA (SAVE -> Bento dormindo!)
press(8, 60); // HOME reset 33 RPM
turn(0, 4);   // ULTIMA FAIXA (disc 7)
stepMs(1500);
press(2, 60); // FX -> ceu limpo com lua crescente!
press(9, 60); // SAVE -> MODO MADRUGADA (Bento dormindo!)
stepMs(350);
const nightFrame = grabRgb();
writeFileSync(join(tmpDir, 's5_night.raw'), nightFrame);
for (let i = 0; i < 6; i++) {
  stepMs(130);
  gifFrames.push(grabRgb());
}

// Captura grade com todos os 8 discos tocando!
sim.sim_boot(1);
stepMs(2800);
press(12, 60); // PLAY
for (let d = 0; d < 8; d++) {
  if (d > 0) turn(0, 1);
  stepMs(1550); // passa a pose de virar para mostrar Bento curtindo/ouvindo com o selo do disco
  if (d === 3) press(11, 60); // mostra Lado B em um dos discos
  if (d === 5) press(2, 60);  // ceu limpo em Maracana 76
  if (d === 6) press(2, 60);  // volta chuva em Cosmos Dub
  stepMs(150);
  writeFileSync(join(tmpDir, `disc_${d}.raw`), grabRgb());
}

// Grava frames do GIF para o Python montar PNGs e GIF com Pillow.
gifFrames.forEach((buf, idx) => {
  writeFileSync(join(tmpDir, `gif_${String(idx).padStart(3, '0')}.raw`), buf);
});

const py = `
import pathlib
from PIL import Image

tmp = pathlib.Path(${JSON.stringify(tmpDir)})
art = pathlib.Path(${JSON.stringify(join(root, 'art'))})

def load(name):
    return Image.frombytes('RGB', (240, 240), (tmp / name).read_bytes())

# Grade 3x2 telas.png
gap = 6
sheet = Image.new('RGB', (240 * 3 + gap * 4, 240 * 2 + gap * 3), (20, 13, 10))
names = ['s0_cover.raw', 's1_cafe.raw', 's2_play.raw', 's3_brake.raw', 's4_flip.raw', 's5_night.raw']
for i, nm in enumerate(names):
    x = gap + (i % 3) * (240 + gap)
    y = gap + (i // 3) * (240 + gap)
    sheet.paste(load(nm), (x, y))
sheet.save(art / 'telas.png', optimize=True)

# Grade 4x2 discos.png
discs = Image.new('RGB', (240 * 4 + gap * 5, 240 * 2 + gap * 3), (20, 13, 10))
for i in range(8):
    x = gap + (i % 4) * (240 + gap)
    y = gap + (i // 4) * (240 + gap)
    discs.paste(load(f'disc_{i}.raw'), (x, y))
discs.save(art / 'discos.png', optimize=True)

# GIF animado sulco.gif
frames = [load(p.name) for p in sorted(tmp.glob('gif_*.raw'))]
frames[0].save(
    art / 'sulco.gif',
    save_all=True,
    append_images=frames[1:],
    duration=130,
    loop=0,
    optimize=True,
)
print('Renderizado:', art / 'telas.png', art / 'discos.png', art / 'sulco.gif', f'({len(frames)} frames)')
`;
execFileSync('python3', ['-c', py], { stdio: 'inherit' });
