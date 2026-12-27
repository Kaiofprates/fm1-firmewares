// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Testa o firmware microtonal TRIA no simulador WebAssembly.
// Rode depois de tools/build-preview.mjs:
//   node --test tests/tria.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const wasm = new WebAssembly.Module(readFileSync(new URL('../build/preview/tria.wasm', import.meta.url)));

const OCT_DOWN = 0, OCT_UP = 1, FX = 2, SCL = 3, ENV = 4, LFO = 5, EDIT = 6;
const GLO = 7, HOME = 8, SAVE = 9, ARP = 10, SEQ = 11, PLAY = 12, REC = 13;
const RITUALS = 8, STEPS = 64, LAYERS = 6;
const WHITE_KEYS = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
const BLACK_KEYS = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];

class Device {
  constructor() {
    this.c = new WebAssembly.Instance(wasm, {}).exports;
    this.c._initialize();
    this.c.sim_boot(1);
    this.block = this.c.sim_block_frames();
    this.run(0.15);
  }
  run(seconds) {
    let peak = 0, sum = 0, count = 0;
    const trackPeaks = new Array(LAYERS).fill(0);
    const n = Math.max(1, Math.ceil(seconds * 44100 / this.block));
    for (let i = 0; i < n; i++) {
      const out = new Float32Array(this.c.memory.buffer, this.c.sim_render(), this.block * 2);
      for (let j = 0; j < out.length; j++) {
        const v = out[j];
        assert.ok(Number.isFinite(v), 'amostra invalida (NaN/Inf)');
        peak = Math.max(peak, Math.abs(v));
        sum += v * v;
        count++;
      }
      const st = new Uint8Array(this.c.memory.buffer, this.c.sim_state(), 225);
      for (let t = 0; t < LAYERS; t++) {
        trackPeaks[t] = Math.max(trackPeaks[t], st[8 + t * 20 + 3]);
      }
    }
    return { peak, rms: Math.sqrt(sum / count), trackPeaks };
  }
  tap(button) { this.c.sim_control(0, button, 1); this.c.sim_control(0, button, 0); }
  hold(button, down) { this.c.sim_control(0, button, down ? 1 : 0); }
  key(index, down) { this.c.sim_control(1, index, down ? 1 : 0); }
  turn(encoder, delta) { this.c.sim_control(2, encoder, delta); }
  get state() {
    const s = new Uint8Array(this.c.memory.buffer, this.c.sim_state(), 225);
    const tracks = Array.from({ length: LAYERS }, (_, t) => {
      const at = 8 + t * 20;
      return {
        type: s[at], program: s[at + 1], volume: s[at + 2], level: s[at + 3],
        muted: s[at + 4], playing: s[at + 6], step: s[at + 7],
        length: s[209 + t]
      };
    });
    return {
      page: s[0], ritual: s[1], tuning: s[2], phase: s[3], microDepth: s[4],
      polarity: s[5], flags: s[6], octave: s[7] - 24,
      playing: tracks[0].playing, step: tracks[0].step,
      tempo: s[18] | (s[19] << 8),
      tracks,
      buttonLeds: s.slice(168, 182),
      keyLeds: s.slice(182, 209)
    };
  }
  cells(track) {
    assert.equal(this.c.sim_export(), 0);
    const file = new DataView(this.c.memory.buffer, this.c.sim_file(), 4064);
    return Array.from({ length: STEPS }, (_, i) => {
      const at = (track * STEPS + i) * 4;
      return { note: file.getUint8(at), velocity: file.getUint8(at + 1), bits: file.getUint16(at + 2, true) };
    });
  }
}

const factoryNames = c => Array.from({ length: RITUALS }, (_, i) =>
  Buffer.from(c.memory.buffer, c.sim_factory_name(i), 13).toString('latin1').split('\0')[0]);

test('os oito Rituais montam projetos FM-1 validos com nomes unicos', () => {
  const { c } = new Device();
  const names = factoryNames(c);
  assert.equal(new Set(names).size, RITUALS);
  assert.deepEqual(names, ['PIRAMIDE', 'BOLINHAS', 'ANGINA', 'SAGUENAY', 'CUBISMO', 'MASCARA', 'RITUAL', 'VERTICE']);
  assert.equal(c.sim_factory_name(RITUALS), 0);
  for (let i = 0; i < RITUALS; i++) {
    assert.equal(c.sim_factory_project(i), 0, `Ritual ${i} invalido`);
  }
});

test('todos os 5 motores de sintese estao ativos e audiveis em PIRAMIDE', () => {
  const d = new Device();
  // 0=PLUCK(4), 1=DX7(0), 2=303(1), 3=DX7(0), 4=PSG(3), 5=808(2)
  assert.deepEqual(d.state.tracks.map(t => t.type), [4, 0, 1, 0, 3, 2]);
  d.tap(PLAY);
  const res = d.run(2.2);
  assert.ok(res.rms > 0.02, `RMS muito baixo: ${res.rms}`);
  assert.ok(res.peak <= 1.0, `clipping no master: ${res.peak}`);
  for (let t = 0; t < LAYERS; t++) {
    assert.ok(res.trackPeaks[t] > 0, `faixa ${t} ficou muda`);
  }
});

test('riffs usam passos reais GROOVE_STEP_ALT (bit 13 = +50 cents) na Guitarra e Contra-Canto', () => {
  const d = new Device();
  const guitAlt = d.cells(0).filter(c => c.velocity > 0 && ((c.bits >> 13) & 1));
  const contraAlt = d.cells(1).filter(c => c.velocity > 0 && ((c.bits >> 13) & 1));
  assert.ok(guitAlt.length >= 8, `esperava passos +50c na Guitarra 24-TET, veio ${guitAlt.length}`);
  assert.ok(contraAlt.length >= 4, `esperava passos +50c no Contra-Canto, veio ${contraAlt.length}`);
});

test('segurar GLO aciona traste +50c ao vivo e inverte a polaridade P&B da tela', () => {
  const d = new Device();
  const pol0 = d.state.polarity;
  assert.equal((d.state.flags >> 3) & 1, 0);
  d.hold(GLO, true);
  d.run(0.05);
  assert.equal((d.state.flags >> 3) & 1, 1, 'alt_hold (+50c) deveria ativar');
  assert.equal(d.state.polarity, pol0 ^ 1, 'polaridade P&B deveria inverter ao segurar GLO');
  assert.equal(d.state.buttonLeds[GLO], 1);
  d.hold(GLO, false);
  d.run(0.05);
  assert.equal((d.state.flags >> 3) & 1, 0, 'alt_hold deveria desativar ao soltar GLO');
  assert.equal(d.state.polarity, pol0);
});

test('K1 na pagina MICRO varia profundidade microtonal de 100% a 0% (12-TET) ao vivo', () => {
  const d = new Device();
  assert.equal(d.state.page, 0);
  assert.equal(d.state.microDepth, 100);
  d.turn(2, -10);
  d.run(0.05);
  assert.equal(d.state.microDepth, 0);
  d.turn(2, 5);
  d.run(0.05);
  assert.equal(d.state.microDepth, 50);
});

test('K4 na pagina ECO alterna os 6 sistemas microtonais reais', () => {
  const d = new Device();
  d.tap(SEQ); d.tap(SEQ); // pagina ECO (2)
  assert.equal(d.state.page, 2);
  const seen = new Set([d.state.tuning]);
  for (let i = 0; i < 6; i++) {
    d.turn(5, 1);
    d.run(0.03);
    seen.add(d.state.tuning);
  }
  assert.equal(seen.size, 6, 'todos os 6 sistemas microtonais devem ser selecionaveis');
});

test('SAVE empilha as 3 fases do looper (FASE 1 Base -> FASE 2 Duo -> FASE 3 Tria)', () => {
  const d = new Device();
  assert.equal(d.state.phase, 2); // comeca em FASE 3 (todas ativas)
  assert.deepEqual(d.state.tracks.map(t => t.muted), [0, 0, 0, 0, 0, 0]);
  d.tap(SAVE); d.run(0.05); // FASE 1: apenas Baixo (2) e Bateria (5)
  assert.equal(d.state.phase, 0);
  assert.deepEqual(d.state.tracks.map(t => t.muted), [1, 1, 0, 1, 1, 0]);
  d.tap(SAVE); d.run(0.05); // FASE 2: Guitarra (0) + Baixo (2) + PSG (4) + Bateria (5)
  assert.equal(d.state.phase, 1);
  assert.deepEqual(d.state.tracks.map(t => t.muted), [0, 1, 0, 1, 0, 0]);
  d.tap(SAVE); d.run(0.05); // FASE 3: tudo
  assert.equal(d.state.phase, 2);
  assert.deepEqual(d.state.tracks.map(t => t.muted), [0, 0, 0, 0, 0, 0]);
});

test('polimetria real funciona e alterna entre 64/64, 48/32 e 48/16', () => {
  const d = new Device();
  assert.deepEqual(d.state.tracks.map(t => t.length), [64, 48, 64, 64, 32, 64]);
  d.tap(SEQ); // pagina FASE
  d.turn(3, -1); d.run(0.05); // 64/64
  assert.deepEqual(d.state.tracks.map(t => t.length), [64, 64, 64, 64, 64, 64]);
  d.turn(3, 1); d.turn(3, 1); d.run(0.05); // 48/16
  assert.deepEqual(d.state.tracks.map(t => t.length), [64, 48, 64, 64, 16, 64]);
});

test('REC grava notas 24-TET ao vivo (com GLO +50c) e HOME desfaz (Undo)', () => {
  const d = new Device();
  const before = d.cells(0).map(c => `${c.note}:${c.velocity}:${c.bits}`).join(',');
  d.tap(PLAY);
  d.run(0.1);
  d.tap(REC);
  d.hold(GLO, true); // grava nota com traste +50c ativo!
  for (const k of [WHITE_KEYS[1], WHITE_KEYS[5], WHITE_KEYS[8]]) {
    d.key(k, true);
    d.run(0.14);
    d.key(k, false);
    d.run(0.08);
  }
  d.hold(GLO, false);
  d.tap(REC);
  const after = d.cells(0).map(c => `${c.note}:${c.velocity}:${c.bits}`).join(',');
  assert.notEqual(after, before, 'REC deveria gravar notas na Guitarra 24-TET');
  d.tap(HOME);
  d.run(0.05);
  const undone = d.cells(0).map(c => `${c.note}:${c.velocity}:${c.bits}`).join(',');
  assert.equal(undone, before, 'HOME (Undo) deveria restaurar o loop original');
});

test('ARP toque liga arpejador e segurar dispara virada metrica + inversao visual', () => {
  const d = new Device();
  d.tap(PLAY); d.run(0.1);
  d.tap(ARP); d.run(0.05);
  assert.equal((d.state.flags >> 1) & 1, 1);
  d.hold(ARP, true);
  d.run(0.35);
  assert.equal((d.state.flags >> 2) & 1, 1, 'virada metrica (FILL) deveria ativar');
  d.hold(ARP, false);
  d.run(0.05);
  assert.equal((d.state.flags >> 2) & 1, 0);
});

test('todos os 8 Rituais tocam audio limpo e atualizam a tela sem clipping', () => {
  const d = new Device();
  d.tap(PLAY);
  for (let r = 0; r < RITUALS; r++) {
    const rev0 = d.c.sim_frame_revision();
    const res = d.run(0.8);
    assert.equal(d.state.ritual, r);
    assert.ok(res.rms > 0.02, `Ritual ${r} com RMS baixo: ${res.rms}`);
    assert.ok(res.peak <= 1.0, `Ritual ${r} clipou: ${res.peak}`);
    assert.ok(d.c.sim_frame_revision() > rev0, `tela nao atualizou no Ritual ${r}`);
    d.turn(0, 1);
    d.run(0.05);
  }
});

test('teclas brancas (Guitarra 24-TET) e pretas (blocos microtonais) soam parado', () => {
  const d = new Device();
  d.key(WHITE_KEYS[2], true);
  const wRes = d.run(0.25);
  d.key(WHITE_KEYS[2], false);
  assert.ok(wRes.rms > 0.004);
  d.run(0.35);
  d.key(BLACK_KEYS[1], true);
  const bRes = d.run(0.25);
  d.key(BLACK_KEYS[1], false);
  assert.ok(bRes.rms > 0.004);
});
