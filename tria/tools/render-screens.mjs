// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Captura telas reais 240x240 do TRIA direto do WebAssembly
// e gera art/telas.png, art/rituais.png e art/tria.gif via Pillow.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const mod = new WebAssembly.Module(readFileSync(join(root, 'build/preview/tria.wasm')));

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

// --- Faixa 1 (art/telas.png): Capa, PIRAMIDE (preto), PIRAMIDE +50c (invertido!), BOLINHAS (branco) ---
const s1 = makeSim();
s1.run(0.35);
writeFileSync(join(tmpDir, '0_cover.raw'), s1.snapRgb());

s1.tap(PLAY);
s1.run(0.95);
writeFileSync(join(tmpDir, '1_piramide.raw'), s1.snapRgb());

// GIF animado (alternando passos + um momento com +50c invertido!)
for (let f = 0; f < 18; f++) {
  if (f === 11) s1.hold(GLO, true);
  if (f === 15) s1.hold(GLO, false);
  s1.run(0.09);
  writeFileSync(join(tmpDir, `gif_${String(f).padStart(2, '0')}.raw`), s1.snapRgb());
}

// PIRAMIDE segurando GLO (+50c ativo -> inversao de polaridade + triangulo invertido!)
s1.hold(GLO, true);
s1.run(0.25);
writeFileSync(join(tmpDir, '2_plus50c.raw'), s1.snapRgb());
s1.hold(GLO, false);

// BOLINHAS (Ritual 2, polaridade branca com bolas pretas, pagina FASE)
s1.turn(0, 1);
s1.tap(SEQ); // pagina FASE
s1.run(0.85);
writeFileSync(join(tmpDir, '3_bolinhas.raw'), s1.snapRgb());

// --- Faixa 2 (art/rituais.png): ANGINA (REC), SAGUENAY (FASE 2), MASCARA (PELOG/ECO), VERTICE (FILL) ---
const s2 = makeSim();
s2.tap(PLAY);
s2.turn(0, 1); s2.turn(0, 1); // ANGINA (2)
s2.tap(REC);
s2.run(0.85);
writeFileSync(join(tmpDir, '4_angina.raw'), s2.snapRgb());
s2.tap(REC);

s2.turn(0, 1); // SAGUENAY (3, branco)
s2.tap(SAVE); s2.tap(SAVE); // FASE 1 -> FASE 2 (DUO 24)
s2.run(0.85);
writeFileSync(join(tmpDir, '5_saguenay.raw'), s2.snapRgb());

s2.turn(0, 1); s2.turn(0, 1); // CUBISMO -> MASCARA (5, PELOG)
s2.tap(SEQ); s2.tap(SEQ); // pagina ECO
s2.run(0.85);
writeFileSync(join(tmpDir, '6_mascara.raw'), s2.snapRgb());

s2.turn(0, 1); s2.turn(0, 1); // RITUAL -> VERTICE (7, BOHLEN)
s2.tap(SEQ); // volta para MICRO
s2.run(0.4);
s2.hold(ARP, true); // segura ARP para VIRADA METRICA (inverte polaridade!)
s2.run(0.35);
writeFileSync(join(tmpDir, '7_vertice.raw'), s2.snapRgb());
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

build_strip(['0_cover.raw', '1_piramide.raw', '2_plus50c.raw', '3_bolinhas.raw'], 'telas.png')
build_strip(['4_angina.raw', '5_saguenay.raw', '6_mascara.raw', '7_vertice.raw'], 'rituais.png')

frames = []
for p in sorted(glob.glob(os.path.join(tmp, 'gif_*.raw'))):
    frames.append(Image.frombytes('RGB', (240, 240), open(p, 'rb').read()))
frames[0].save(os.path.join(art, 'tria.gif'), save_all=True, append_images=frames[1:], duration=90, loop=0, optimize=True)
print('Gerados:', os.path.join(art, 'telas.png'), os.path.join(art, 'rituais.png'), os.path.join(art, 'tria.gif'))
`], { stdio: 'inherit' });
