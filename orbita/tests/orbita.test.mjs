// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Testa o firmware ORBITA no simulador WebAssembly.
// Rode depois de tools/build-preview.mjs:
//   node --test tests/orbita.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const wasm = new WebAssembly.Module(readFileSync(new URL('../build/preview/orbita.wasm', import.meta.url)));

const OCT_DOWN = 0, OCT_UP = 1, FX = 2, SCL = 3, ENV = 4, LFO = 5, EDIT = 6;
const GLO = 7, HOME = 8, SAVE = 9, ARP = 10, SEQ = 11, PLAY = 12, REC = 13;
const SYSTEMS = 8, STEPS = 64, LAYERS = 6;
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
        assert.ok(Number.isFinite(v), 'amostra de audio invalida (NaN/Inf)');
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
      page: s[0], system: s[1], tuning: s[2], part: s[3], density: s[4],
      cutoff: s[5], flags: s[6], octave: s[7] - 24,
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
  projectBytes() {
    assert.equal(this.c.sim_export(), 0);
    return new Uint8Array(this.c.memory.buffer, this.c.sim_file(), 4064).slice();
  }
}

const factoryNames = c => Array.from({ length: SYSTEMS }, (_, i) =>
  Buffer.from(c.memory.buffer, c.sim_factory_name(i), 13).toString('latin1').split('\0')[0]);

test('os oito Sistemas montam projetos FM-1 validos com nomes unicos', () => {
  const { c } = new Device();
  const names = factoryNames(c);
  assert.equal(new Set(names).size, SYSTEMS);
  assert.deepEqual(names, ['SOLAR', 'ACIDO', 'CALOR', 'VORTICE', 'TOQUIO', 'LUNA', 'PIXEL', 'ECLIPSE']);
  assert.equal(c.sim_factory_name(SYSTEMS), 0);
  for (let i = 0; i < SYSTEMS; i++) {
    assert.equal(c.sim_factory_project(i), 0, `Sistema ${i} invalido`);
  }
});

test('todos os 5 motores de sintese (DX7, 303, Pluck, PSG, 808) estao ativos e audiveis', () => {
  const d = new Device();
  const st0 = d.state;
  // Tipos de motor: 0=DX7, 1=303, 2=808, 3=PSG, 4=PLUCK
  assert.deepEqual(st0.tracks.map(t => t.type), [0, 0, 1, 4, 3, 2]);
  d.tap(PLAY);
  const res = d.run(2.4);
  assert.ok(res.rms > 0.02, `RMS muito baixo: ${res.rms}`);
  assert.ok(res.peak <= 1.0, `clipping no master: ${res.peak}`);
  for (let t = 0; t < LAYERS; t++) {
    assert.ok(res.trackPeaks[t] > 0, `faixa ${t} ficou muda (pico 0)`);
  }
});

test('polirritmia real funciona e alterna entre LINEAR, POLI e DENSA', () => {
  const d = new Device();
  // SOLAR comeca em POLI: Pluck = 48 passos, PSG = 32 passos, demais = 64
  assert.deepEqual(d.state.tracks.map(t => t.length), [64, 64, 64, 48, 32, 64]);
  d.tap(SEQ); // vai para pagina GROOVE
  assert.equal(d.state.page, 1);
  d.turn(4, -1); // K3 -> LINEAR (poly_mode = 0)
  d.run(0.05);
  assert.deepEqual(d.state.tracks.map(t => t.length), [64, 64, 64, 64, 64, 64]);
  d.turn(4, 1); d.turn(4, 1); // K3 -> DENSA (poly_mode = 2: Pluck 48, PSG 16)
  d.run(0.05);
  assert.deepEqual(d.state.tracks.map(t => t.length), [64, 64, 64, 48, 16, 64]);
});

test('knobs ACIDO (K1..K4) modulam o TB-303 ao vivo sem travar', () => {
  const d = new Device();
  assert.equal(d.state.page, 0);
  const cut0 = d.state.cutoff;
  d.turn(2, 5); // K1 Cutoff +20
  d.turn(3, 3); // K2 Reso +12
  d.turn(4, 2); // K3 EnvMod +8
  d.turn(5, 4); // K4 Drive +16
  d.run(0.05);
  assert.ok(d.state.cutoff > cut0, 'Cutoff do 303 nao subiu');
  d.tap(PLAY);
  const res = d.run(0.8);
  assert.ok(res.rms > 0.02);
});

test('REC grava notas tocadas ao vivo nas teclas e HOME desfaz (Undo)', () => {
  const d = new Device();
  const before = d.cells(0).map(c => `${c.note}:${c.velocity}`).join(',');
  d.tap(PLAY);
  d.run(0.1);
  d.tap(REC);
  assert.equal(d.state.flags & 1, 1, 'REC deveria estar ativo');
  // Toca 3 notas nas teclas brancas durante a reproducao
  for (const k of [WHITE_KEYS[0], WHITE_KEYS[4], WHITE_KEYS[7]]) {
    d.key(k, true);
    d.run(0.14);
    d.key(k, false);
    d.run(0.08);
  }
  d.tap(REC);
  assert.equal(d.state.flags & 1, 0, 'REC deveria ter desligado');
  const recorded = d.cells(0).map(c => `${c.note}:${c.velocity}`).join(',');
  assert.notEqual(recorded, before, 'REC deveria ter gravado novas notas na faixa 0');
  // HOME desfaz a gravacao
  d.tap(HOME);
  d.run(0.05);
  const undone = d.cells(0).map(c => `${c.note}:${c.velocity}`).join(',');
  assert.equal(undone, before, 'HOME (Undo) deveria restaurar o padrao original');
});

test('SAVE arma Cena B enquanto toca e troca na virada do ciclo', () => {
  const d = new Device();
  d.tap(PLAY);
  d.tap(SEQ); // GROOVE
  d.turn(5, 30); // acelera BPM para virada rapida
  d.run(0.2);
  assert.equal(d.state.part, 0);
  d.tap(SAVE);
  let switched = false;
  for (let i = 0; i < 80; i++) {
    d.run(0.1);
    if (d.state.part === 1) { switched = true; break; }
  }
  assert.ok(switched, 'Cena B deveria entrar na virada do ciclo');
});

test('GLO alterna afinacao real (12-TET -> JUSTA -> FITA -> MICRO) e volta', () => {
  const d = new Device();
  assert.equal(d.state.tuning, 0);
  for (let expect = 1; expect <= 3; expect++) {
    d.tap(GLO);
    d.run(0.05);
    assert.equal(d.state.tuning, expect);
  }
  d.tap(GLO);
  d.run(0.05);
  assert.equal(d.state.tuning, 0);
});

test('ARP toque rapido liga arpejador e segurar dispara virada 808 (FILL)', () => {
  const d = new Device();
  d.tap(PLAY);
  d.run(0.1);
  // Toque rapido -> liga ARP
  d.tap(ARP);
  d.run(0.05);
  assert.equal((d.state.flags >> 1) & 1, 1, 'arpejador deveria ligar');
  // Segurar >220ms -> ativa FILL e restaura ao soltar
  d.hold(ARP, true);
  d.run(0.35);
  assert.equal((d.state.flags >> 2) & 1, 1, 'virada 808 (FILL) deveria ativar');
  const drumsFill = d.cells(5);
  assert.ok(drumsFill[14].drums !== 0, 'virada 808 deve preencher o fim do compasso');
  d.hold(ARP, false);
  d.run(0.05);
  assert.equal((d.state.flags >> 2) & 1, 0, 'FILL deveria desligar ao soltar ARP');
});

test('teclas brancas (solo) e pretas (acordes) produzem som limpo mesmo parado', () => {
  const d = new Device();
  d.key(WHITE_KEYS[3], true);
  const wRes = d.run(0.25);
  d.key(WHITE_KEYS[3], false);
  assert.ok(wRes.rms > 0.005, 'tecla branca deve soar melodia DX7');

  d.run(0.4);
  d.key(BLACK_KEYS[0], true);
  const bRes = d.run(0.25);
  d.key(BLACK_KEYS[0], false);
  assert.ok(bRes.rms > 0.005, 'tecla preta deve soar acorde DX7');
});

test('todos os 8 Sistemas tocam audio limpo, sem NaN nem sobrecarga, e atualizam a tela', () => {
  const d = new Device();
  d.tap(PLAY);
  for (let sys = 0; sys < SYSTEMS; sys++) {
    const rev0 = d.c.sim_frame_revision();
    const res = d.run(0.9);
    assert.equal(d.state.system, sys);
    assert.ok(res.rms > 0.02, `Sistema ${sys} com RMS baixo: ${res.rms}`);
    assert.ok(res.peak <= 1.0, `Sistema ${sys} clipou: ${res.peak}`);
    assert.ok(d.c.sim_frame_revision() > rev0, `tela nao atualizou no Sistema ${sys}`);
    d.turn(0, 1);
    d.run(0.05);
  }
});

test('botoes de camadas mutam e desmutam todas as 6 camadas e atualizam LEDs', () => {
  const d = new Device();
  const btns = [EDIT, FX, SCL, ENV, LFO];
  const map = [0, 1, 2, 3, 5];
  for (let i = 0; i < btns.length; i++) {
    assert.equal(d.state.tracks[map[i]].muted, 0);
    assert.equal(d.state.buttonLeds[btns[i]], 1);
    d.tap(btns[i]);
    d.run(0.05);
    assert.equal(d.state.tracks[map[i]].muted, 1);
    assert.equal(d.state.buttonLeds[btns[i]], 0);
    d.tap(btns[i]);
    d.run(0.05);
    assert.equal(d.state.tracks[map[i]].muted, 0);
  }
  // OCT- + OCT+ juntos alternam CHIP PSG (camada 4)
  d.hold(OCT_DOWN, true);
  d.hold(OCT_UP, true);
  d.run(0.05);
  d.hold(OCT_DOWN, false);
  d.hold(OCT_UP, false);
  d.run(0.05);
  assert.equal(d.state.tracks[4].muted, 1, 'PSG deveria mutar com OCT- + OCT+');
});
