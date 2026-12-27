// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Toca o firmware no simulador. Rode depois de tools/build-preview.mjs:
//   node --test tests/neblina.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const wasm = new WebAssembly.Module(readFileSync(new URL('../build/preview/neblina.wasm', import.meta.url)));
const PLAY = 12, HOME = 8, ARP = 10, SEQ = 11, EDIT = 6, LAYERS = [6, 2, 3, 4, 5];
const SONGS = 8, STEPS = 64;
class Device {
  constructor() {
    this.c = new WebAssembly.Instance(wasm, {}).exports;
    this.c._initialize(); this.c.sim_boot(1); this.block = this.c.sim_block_frames(); this.run(.2);
  }
  run(seconds) {
    let peak = 0, sum = 0, count = 0;
    for (let i = 0; i < seconds * 44100 / this.block; i++) {
      const out = new Float32Array(this.c.memory.buffer, this.c.sim_render(), this.block * 2);
      for (const v of out) { peak = Math.max(peak, Math.abs(v)); sum += v * v; count++; }
    }
    return { peak, rms: Math.sqrt(sum / count) };
  }
  tap(button) { this.c.sim_control(0, button, 1); this.c.sim_control(0, button, 0); }
  turn(encoder, delta) { this.c.sim_control(2, encoder, delta); }
  get state() {
    const s = new Uint8Array(this.c.memory.buffer, this.c.sim_state(), 225);
    return { song: s[1], form: s[3], note: s[4], playing: s[14], step: s[15], tempo: s[18] | s[19] << 8, leds: s.slice(168, 209) };
  }
  /* Projeto vivo: 4 bytes por passo (nota, intensidade, acorde e ligadura). */
  cells(track) {
    assert.equal(this.c.sim_export(), 0);
    const file = new DataView(this.c.memory.buffer, this.c.sim_file(), 4064);
    return Array.from({ length: STEPS }, (_, i) => {
      const at = (track * STEPS + i) * 4;
      return { note: file.getUint8(at), velocity: file.getUint8(at + 1), bits: file.getUint16(at + 2, true) };
    });
  }
}
const names = c => Array.from({ length: SONGS }, (_, i) =>
  Buffer.from(c.memory.buffer, c.sim_factory_name(i), 13).toString('latin1').split('\0')[0]);

test('as oito musicas montam projetos validos', () => {
  const { c } = new Device();
  assert.equal(new Set(names(c)).size, SONGS);
  assert.equal(c.sim_factory_name(SONGS), 0);
  for (let i = 0; i < SONGS; i++) assert.equal(c.sim_factory_project(i), 0, `musica ${i}`);
});

test('toda ligadura termina dentro da volta e toda nota cabe no teclado MIDI', () => {
  const d = new Device();
  d.tap(PLAY); d.run(.1); d.turn(0, -1); d.turn(0, 1); /* tocando, a troca abre na parte A */
  for (let song = 0; song < SONGS; song++) {
    for (let take = 0; take < 40; take++) {
      const lead = d.cells(0);
      assert.ok(lead.filter(c => c.velocity).length >= 12, `melodia vazia na musica ${song}`);
      assert.equal(lead[STEPS - 1].bits >> 12 & 1, 0, 'ligadura solta no fim');
      for (const cell of lead) if (cell.velocity) assert.ok(cell.note >= 45 && cell.note <= 95, `nota ${cell.note}`);
      d.tap(ARP);
    }
    d.tap(HOME); d.turn(0, 1);
  }
});

test('o andamento mostrado e o tocado coincidem', () => {
  const d = new Device();
  d.tap(PLAY); d.run(10);
  // 72 BPM: 144 colcheias por minuto, 24 em dez segundos.
  assert.ok(Math.abs(d.state.step - 24) <= 1, `passo ${d.state.step}`);
  d.turn(5, -20); d.run(.05);
  assert.equal(d.state.tempo, 30, 'o minimo do motor e 60 BPM na tela');
});

test('o arranjo troca de parte exatamente na virada', () => {
  const d = new Device();
  assert.ok(d.cells(0).every(c => !c.velocity), 'a abertura nao tem melodia');
  d.tap(PLAY); d.turn(5, 20);
  let last = d.state, seen = [last.form];
  for (let i = 0; i < 3600 && seen.length < 8; i++) {
    d.run(.05);
    const now = d.state;
    if (now.step < last.step) {
      if (now.form === 1 || now.form === 2) assert.ok(d.cells(0).some(c => c.velocity));
    }
    if (now.form !== last.form) seen.push(now.form);
    last = now;
  }
  assert.deepEqual(seen, [0, 1, 2, 3, 4, 5, 1, 2]);
});

test('trocar de musica em qualquer ponto comeca pela parte A', () => {
  const d = new Device();
  d.tap(PLAY); d.turn(5, 20);
  for (let i = 0; i < 40; i++) {
    d.run(.37 + i * .013); d.turn(0, 1); d.run(.12);
    assert.equal(d.state.form, 1, `volta ${i}`);
    assert.equal(d.state.step, 0);
  }
});

test('noite inteira passa para a proxima musica', () => {
  const d = new Device();
  d.tap(SEQ); d.tap(PLAY); d.turn(5, 20);
  let song = 0;
  for (let i = 0; i < 1300 && !song; i++) { d.run(.1); song = d.state.song; }
  assert.equal(song, 1);
  d.run(1);
  assert.equal(d.state.tempo, 39, 'TARDE AZUL a 78 BPM');
});

test('teclas brancas caem na escala e param ao soltar', () => {
  const d = new Device(), white = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
  for (const key of white) {
    d.c.sim_control(1, key, 1); assert.ok(d.run(.15).rms > .001, `tecla ${key} muda`);
    assert.equal(d.state.leds[14 + key], 1);
    d.c.sim_control(1, key, 0); d.run(.02);
    assert.equal(d.state.leds[14 + key], 0);
  }
  for (let key = 0; key < 27; key++) d.c.sim_control(1, key, 1);
  d.run(.5); d.c.sim_release(); d.run(12);
  assert.ok(d.run(1).rms < 1e-4, 'nota presa');
});

test('trocar musica, tom, timbre e oitava com teclas presas nao deixa nota soando', () => {
  const d = new Device();
  d.c.sim_control(1, 4, 1); d.c.sim_control(1, 5, 1); d.run(.3);
  d.turn(0, 1); d.run(.1); d.turn(1, 3); d.run(.1); d.turn(3, 1); d.tap(1); d.run(.1);
  d.c.sim_release(); d.run(12);
  assert.ok(d.run(1).rms < 1e-4);
});

test('parar silencia, e cada camada pode ser desligada', () => {
  const d = new Device();
  d.tap(PLAY); d.run(3); d.tap(PLAY); d.run(12);
  assert.ok(d.run(1).rms < 1e-4, 'som depois do stop');
  for (const button of LAYERS) d.tap(button);
  d.tap(PLAY); d.run(30);
  assert.ok(d.run(2).rms < 1e-4, 'camada desligada ainda soa');
  d.tap(EDIT); assert.ok(d.run(6).rms > 1e-3, 'melodia nao voltou');
});

test('neblina no maximo nao realimenta nem distorce', () => {
  const d = new Device();
  d.turn(4, 10); d.tap(PLAY); d.run(27);
  assert.ok(d.run(20).peak < .95);
  d.tap(PLAY); d.run(25);
  assert.ok(d.run(1).rms < 1e-3, 'reverb preso');
});

test('HOME+PLAY recomeca do zero', () => {
  const d = new Device();
  d.tap(ARP); d.turn(1, 4); d.tap(PLAY); d.run(2);
  d.c.sim_control(0, HOME, 1); d.c.sim_control(0, PLAY, 1); d.c.sim_release(); d.run(.3);
  assert.equal(d.state.playing, 0);
  assert.equal(d.state.leds[ARP], 0);
});

test('nada e gravado na memoria do usuario', () => {
  const d = new Device(), before = d.c.sim_flash_revision();
  d.tap(PLAY); d.turn(0, 1); d.turn(4, 2); d.tap(ARP); d.run(8);
  assert.equal(d.c.sim_flash_revision(), before);
});

/* art.raw: a capa 240x240 e seis quadros 136x118, um byte (0 a 15) por pixel. */
const art = readFileSync(new URL('../build/art.raw', import.meta.url));
const screen = d => new Uint16Array(d.c.memory.buffer, d.c.sim_pixels(), 240 * 240).slice();
const gray = v => (v >> 3) << 11 | (v >> 2) << 5 | v >> 3;
/* Fracao dos pixels do quadro que batem com a tela, no brilho e na altura dados. */
const match = (pixels, frame, light, bob) => {
  let same = 0;
  for (let y = 0; y < 118; y++) for (let x = 0; x < 136; x++) {
    const level = art[57600 + (frame * 118 + y) * 136 + x];
    same += pixels[(38 + bob + y) * 240 + 103 + x] === gray(Math.floor(level * 17 * light / 16));
  }
  return same / (136 * 118);
};
const best = (pixels, frame) => {
  let top = 0;
  for (let light = 13; light <= 16; light++) for (const bob of [0, 1]) top = Math.max(top, match(pixels, frame, light, bob));
  return top;
};

test('a capa abre em tela cheia, identica ao original', () => {
  const d = new Device(); d.run(1.8);
  const pixels = screen(d);
  let wrong = 0;
  for (let i = 0; i < 57600; i++) wrong += pixels[i] !== gray(art[i] * 17);
  assert.equal(wrong, 0);
});

test('tocar dispensa a capa e a musica comeca na hora', () => {
  const d = new Device(); d.run(.6); d.tap(PLAY); d.run(.5);
  assert.equal(d.state.playing, 1);
  assert.ok(best(screen(d), 0) < .97);
  let wrong = 0;
  const pixels = screen(d);
  for (let i = 0; i < 57600; i++) wrong += pixels[i] !== gray(art[i] * 17);
  assert.ok(wrong > 5000, 'a capa continuou na tela');
});

test('a Neblina acorda, respira, reage as teclas e adormece', () => {
  const d = new Device(), seen = new Set();
  const watch = seconds => {
    const found = new Set();
    for (let t = 0; t < seconds; t += .1) {
      d.run(.1);
      const pixels = screen(d);
      for (let f = 0; f < 6; f++) if (best(pixels, f) > .97) { found.add(f); seen.add(f); }
    }
    return [...found].sort();
  };
  d.run(3.4); assert.deepEqual(watch(.6), [0]);
  d.run(1); assert.deepEqual(watch(4.5), [1, 2]);
  d.c.sim_control(1, 7, 1); d.run(.6); assert.deepEqual(watch(.6), [3]); d.c.sim_control(1, 7, 0);
  d.run(41); assert.deepEqual(watch(.6), [5]);
  d.tap(PLAY); d.run(.8); assert.deepEqual(watch(.6), [4], 'a abertura, sem bateria, e o quadro sonhador');
  assert.equal(seen.size, 6);
});
