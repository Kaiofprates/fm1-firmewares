// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Captura quadros reais da tela 240x240 do ORBITA direto do WebAssembly
// e gera art/telas.png, art/sistemas.png e art/orbita.gif via Python Pillow.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const wasmBytes = readFileSync(join(root, 'build/preview/orbita.wasm'));
const mod = new WebAssembly.Module(wasmBytes);

const PLAY = 12, REC = 13, SEQ = 11, SAVE = 9, GLO = 7, ARP = 10;

function makeSim() {
  const c = new WebAssembly.Instance(mod, {}).exports;
  c._initialize();
  c.sim_boot(1);
  const block = c.sim_block_frames();
  const run = sec => {
    const n = Math.ceil(sec * 44100 / block);
    for (let i = 0; i < n; i++) c.sim_render();
  };
  const tap = btn => { c.sim_control(0, btn, 1); c.sim_control(0, btn, 0); };
  const hold = (btn, down) => c.sim_control(0, btn, down ? 1 : 0);
  const turn = (enc, d) => c.sim_control(2, enc, d);
  const snapRgb = () => {
    const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600);
    const out = Buffer.alloc(240 * 240 * 3);
    for (let i = 0; i < 57600; i++) {
      const v = px[i];
      out[i * 3]     = Math.round(((v >> 11) & 31) * 255 / 31);
      out[i * 3 + 1] = Math.round(((v >> 5) & 63) * 255 / 63);
      out[i * 3 + 2] = Math.round((v & 31) * 255 / 31);
    }
    return out;
  };
  return { c, run, tap, hold, turn, snapRgb };
}

const tmpDir = join(root, 'build/screens');
mkdirSync(tmpDir, { recursive: true });
mkdirSync(join(root, 'art'), { recursive: true });

// --- Faixa 1 (art/telas.png): Capa, SOLAR (ACIDO), ACIDO (REC), CALOR (GROOVE + JUSTA) ---
const s1 = makeSim();
s1.run(0.45);
writeFileSync(join(tmpDir, '0_cover.raw'), s1.snapRgb());

s1.tap(PLAY);
s1.run(1.15);
writeFileSync(join(tmpDir, '1_solar.raw'), s1.snapRgb());

// 18 quadros para GIF animado do astrolabio orbitando ao vivo
for (let f = 0; f < 18; f++) {
  s1.run(0.085);
  writeFileSync(join(tmpDir, `gif_${String(f).padStart(2, '0')}.raw`), s1.snapRgb());
}

s1.turn(0, 1); // ACIDO
s1.run(0.2);
s1.tap(SAVE);
s1.run(2.1);
s1.tap(REC);
s1.turn(2, 4);
s1.run(0.45);
writeFileSync(join(tmpDir, '2_acido.raw'), s1.snapRgb());

s1.tap(REC);
s1.turn(0, 1); // CALOR
s1.tap(SEQ);   // GROOVE
s1.tap(GLO);   // JUSTA
s1.run(0.85);
writeFileSync(join(tmpDir, '3_calor.raw'), s1.snapRgb());

// --- Faixa 2 (art/sistemas.png): VORTICE (ESPACO), TOQUIO (ARP), LUNA (FITA), ECLIPSE (FILL) ---
const s2 = makeSim();
s2.tap(PLAY);
s2.turn(0, 1); s2.turn(0, 1); s2.turn(0, 1); // VORTICE (3)
s2.tap(SEQ); s2.tap(SEQ); // pagina ESPACO
s2.run(0.95);
writeFileSync(join(tmpDir, '4_vortice.raw'), s2.snapRgb());

s2.turn(0, 1); // TOQUIO (4)
s2.tap(ARP);   // liga arpejador
s2.run(0.9);
writeFileSync(join(tmpDir, '5_toquio.raw'), s2.snapRgb());

s2.turn(0, 1); // LUNA (5)
s2.tap(GLO); s2.tap(GLO); // FITA
s2.run(0.9);
writeFileSync(join(tmpDir, '6_luna.raw'), s2.snapRgb());

s2.turn(0, 1); s2.turn(0, 1); // PIXEL (6) -> ECLIPSE (7)
s2.tap(SEQ);   // volta para ACIDO
s2.run(0.6);
s2.hold(ARP, true); // segura ARP para disparar VIRADA 808 (FILL)
s2.run(0.35);
writeFileSync(join(tmpDir, '7_eclipse.raw'), s2.snapRgb());
s2.hold(ARP, false);

execFileSync('python3', ['-c', `
from PIL import Image
import os, glob

tmp = ${JSON.stringify(tmpDir)}
art = ${JSON.stringify(join(root, 'art'))}

def build_strip(names, out_name):
    strip = Image.new('RGB', (240 * len(names), 240))
    for i, n in enumerate(names):
        im = Image.frombytes('RGB', (240, 240), open(os.path.join(tmp, n), 'rb').read())
        strip.paste(im, (i * 240, 0))
    strip.save(os.path.join(art, out_name), optimize=True)

build_strip(['0_cover.raw', '1_solar.raw', '2_acido.raw', '3_calor.raw'], 'telas.png')
build_strip(['4_vortice.raw', '5_toquio.raw', '6_luna.raw', '7_eclipse.raw'], 'sistemas.png')

frames = []
for p in sorted(glob.glob(os.path.join(tmp, 'gif_*.raw'))):
    frames.append(Image.frombytes('RGB', (240, 240), open(p, 'rb').read()))
frames[0].save(os.path.join(art, 'orbita.gif'), save_all=True, append_images=frames[1:], duration=85, loop=0, optimize=True)
print('Gerados:', os.path.join(art, 'telas.png'), os.path.join(art, 'sistemas.png'), os.path.join(art, 'orbita.gif'))
`], { stdio: 'inherit' });
