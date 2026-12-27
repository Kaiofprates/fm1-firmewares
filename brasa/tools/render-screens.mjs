// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Captura quadros reais 240x240 do BRASA direto do WebAssembly
// e gera art/telas.png, art/noites.png e art/brasa.gif via Pillow.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const mod = new WebAssembly.Module(readFileSync(join(root, 'build/preview/brasa.wasm')));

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

// --- Faixa 1 (art/telas.png): Capa, ASA E BRASA (olhos abertos), XOTE DA LUA (olhos fechados curtindo), MANDACARU (DUB + RABECA) ---
const s1 = makeSim();
s1.run(0.35);
writeFileSync(join(tmpDir, '0_cover.raw'), s1.snapRgb());

s1.tap(PLAY);
s1.run(0.75); // Compasso 1: olhos abertos
writeFileSync(join(tmpDir, '1_asa.raw'), s1.snapRgb());

// 18 quadros para GIF animado (mostrando o cangaceiro balancando no zabumba e fechando os olhos!)
for (let f = 0; f < 18; f++) {
  s1.run(0.14);
  writeFileSync(join(tmpDir, `gif_${String(f).padStart(2, '0')}.raw`), s1.snapRgb());
}

s1.turn(0, 1); // XOTE DA LUA (1)
s1.run(3.1);   // Compasso 2: olhos fechados curtindo o xote!
writeFileSync(join(tmpDir, '2_xote.raw'), s1.snapRgb());

s1.turn(0, 1); // MANDACARU (2)
s1.tap(SEQ);   // pagina DUB
s1.tap(GLO); s1.tap(GLO); // FITA -> VIOLA -> RABECA
s1.run(0.8);
writeFileSync(join(tmpDir, '3_mandacaru.raw'), s1.snapRgb());

// --- Faixa 2 (art/noites.png): SERESTA 3H (sonhando parado), CARUARU (REC), SOL DO MEIO (PARTE B), CANGACO DUB (VIRADA) ---
const s2 = makeSim();
s2.run(2.4); // sai da capa automaticamente -> parado sonhando!
s2.turn(0, 1); s2.turn(0, 1); s2.turn(0, 1); // SERESTA 3H (3)
s2.run(0.3);
writeFileSync(join(tmpDir, '4_seresta.raw'), s2.snapRgb());

s2.tap(PLAY);
s2.turn(0, 1); // CARUARU (4)
s2.tap(REC);
s2.run(0.8);
writeFileSync(join(tmpDir, '5_caruaru.raw'), s2.snapRgb());
s2.tap(REC);

s2.turn(0, 1); // SOL DO MEIO (5)
s2.tap(PLAY);  // para rapido para virar Parte B limpa
s2.tap(SAVE);  // Parte B
s2.tap(PLAY);
s2.run(0.85);
writeFileSync(join(tmpDir, '6_sol.raw'), s2.snapRgb());

s2.turn(0, 1); s2.turn(0, 1); // POEIRA FINA -> CANGACO DUB (7)
s2.run(0.5);
s2.hold(ARP, true); // Virada de Zabumba!
s2.run(0.35);
writeFileSync(join(tmpDir, '7_cangaco.raw'), s2.snapRgb());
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

build_strip(['0_cover.raw', '1_asa.raw', '2_xote.raw', '3_mandacaru.raw'], 'telas.png')
build_strip(['4_seresta.raw', '5_caruaru.raw', '6_sol.raw', '7_cangaco.raw'], 'noites.png')

frames = []
for p in sorted(glob.glob(os.path.join(tmp, 'gif_*.raw'))):
    frames.append(Image.frombytes('RGB', (240, 240), open(p, 'rb').read()))
frames[0].save(os.path.join(art, 'brasa.gif'), save_all=True, append_images=frames[1:], duration=105, loop=0, optimize=True)
print('Gerados:', os.path.join(art, 'telas.png'), os.path.join(art, 'noites.png'), os.path.join(art, 'brasa.gif'))
`], { stdio: 'inherit' });
