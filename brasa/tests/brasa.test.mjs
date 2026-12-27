// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Testa o firmware BRASA (Sertao Lo-Fi) no simulador WebAssembly.
// Rode depois de tools/build-preview.mjs:
//   node --test tests/brasa.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const wasm = new WebAssembly.Module(readFileSync(new URL('../build/preview/brasa.wasm', import.meta.url)));

const OCT_DOWN = 0, OCT_UP = 1, FX = 2, SCL = 3, ENV = 4, LFO = 5, EDIT = 6;
const GLO = 7, HOME = 8, SAVE = 9, ARP = 10, SEQ = 11, PLAY = 12, REC = 13;
const SONGS = 8, STEPS = 64, LAYERS = 6;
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
        muted: s[at + 4], playing: s[at + 6], step: s[at + 7]
      };
    });
    return {
      page: s[0], song: s[1], tuning: s[2], part: s[3], voice: s[4],
      mascot: s[5], flags: s[6], octave: s[7] - 24,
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

const factoryNames = c => Array.from({ length: SONGS }, (_, i) =>
  Buffer.from(c.memory.buffer, c.sim_factory_name(i), 13).toString('latin1').split('\0')[0]);

test('as oito noites no Sertao montam projetos FM-1 validos com nomes unicos', () => {
  const { c } = new Device();
  const names = factoryNames(c);
  assert.equal(new Set(names).size, SONGS);
  assert.deepEqual(names, [
    'ASA E BRASA', 'XOTE DA LUA', 'MANDACARU', 'SERESTA 3H',
    'CARUARU', 'SOL DO MEIO', 'POEIRA FINA', 'CANGACO DUB'
  ]);
  assert.equal(c.sim_factory_name(SONGS), 0);
  for (let i = 0; i < SONGS; i++) {
    assert.equal(c.sim_factory_project(i), 0, `musica ${i} invalida`);
  }
});

test('todos os 5 motores de sintese (Sanfona, Viola, Baixo, Fole, Triangulo, Zabumba) soam juntos', () => {
  const d = new Device();
  // 0=DX7(0), 1=PLUCK(4), 2=303(1), 3=DX7(0), 4=PSG(3), 5=808(2)
  assert.deepEqual(d.state.tracks.map(t => t.type), [0, 4, 1, 0, 3, 2]);
  d.tap(PLAY);
  const res = d.run(2.6);
  assert.ok(res.rms > 0.02, `RMS muito baixo: ${res.rms}`);
  assert.ok(res.peak <= 1.0, `clipping no master: ${res.peak}`);
  for (let t = 0; t < LAYERS; t++) {
    assert.ok(res.trackPeaks[t] > 0, `camada ${t} ficou muda`);
  }
});

test('mascote cangaceiro alterna as 3 expressoes (sonhando, olhos abertos, olhos fechados)', () => {
  const d = new Device();
  d.run(2.3); // parado -> sonhando (2)
  assert.equal(d.state.mascot, 2, 'parado o mascote deve sonhar (frame 2)');
  d.tap(PLAY);
  d.run(0.5); // compasso 1 -> olhos abertos (0)
  assert.equal(d.state.mascot, 0, 'no compasso 1 tocando deve estar de olhos abertos (frame 0)');
  d.run(2.6); // compasso 2 -> olhos fechados curtindo (1)
  assert.equal(d.state.mascot, 1, 'no compasso 2 deve fechar os olhos curtindo o baiao (frame 1)');
});

test('K1 troca as 4 vozes nordestinas (SANFONA, RABECA, PIFANO, VIOLA FM) e SEQ alterna SERTAO/DUB', () => {
  const d = new Device();
  assert.equal(d.state.page, 0);
  const seen = new Set([d.state.voice]);
  for (let i = 0; i < 4; i++) {
    d.turn(2, 1);
    d.run(0.04);
    seen.add(d.state.voice);
  }
  assert.equal(seen.size, 4);
  d.tap(SEQ);
  d.run(0.04);
  assert.equal(d.state.page, 1, 'SEQ deve ir para pagina DUB');
  d.turn(2, 1); d.turn(3, 2); d.turn(4, 3); d.turn(5, 2);
  d.run(0.05);
  d.tap(SEQ);
  assert.equal(d.state.page, 0);
});

test('GLO alterna afinacao do Sertao (FITA -> VIOLA -> RABECA -> 12-TET)', () => {
  const d = new Device();
  assert.equal(d.state.tuning, 1); // abre em FITA
  d.tap(GLO); d.run(0.04); assert.equal(d.state.tuning, 2); // VIOLA
  d.tap(GLO); d.run(0.04); assert.equal(d.state.tuning, 3); // RABECA
  d.tap(GLO); d.run(0.04); assert.equal(d.state.tuning, 0); // 12-TET
  d.tap(GLO); d.run(0.04); assert.equal(d.state.tuning, 1); // FITA
});

test('REC grava melodia da Sanfona ao vivo e HOME desfaz (Undo)', () => {
  const d = new Device();
  const before = d.cells(0).map(c => `${c.note}:${c.velocity}`).join(',');
  d.tap(PLAY);
  d.run(0.1);
  d.tap(REC);
  assert.equal(d.state.flags & 1, 1);
  for (const k of [WHITE_KEYS[0], WHITE_KEYS[3], WHITE_KEYS[6]]) {
    d.key(k, true); d.run(0.16); d.key(k, false); d.run(0.08);
  }
  d.tap(REC);
  const after = d.cells(0).map(c => `${c.note}:${c.velocity}`).join(',');
  assert.notEqual(after, before, 'REC deveria gravar notas na Sanfona');
  d.tap(HOME);
  d.run(0.05);
  const undone = d.cells(0).map(c => `${c.note}:${c.velocity}`).join(',');
  assert.equal(undone, before, 'HOME (Undo) deveria restaurar a melodia original');
});

test('SAVE arma Parte B e vira no compasso; ARP segurado dispara virada de Zabumba', () => {
  const d = new Device();
  d.tap(PLAY);
  d.turn(5, 25); // acelera BPM
  d.run(0.1);
  d.tap(SAVE);
  let flipped = false;
  for (let i = 0; i < 90; i++) {
    d.run(0.1);
    if (d.state.part === 1) { flipped = true; break; }
  }
  assert.ok(flipped, 'Parte B deveria entrar na virada do ciclo');
  d.hold(ARP, true);
  d.run(0.35);
  assert.equal((d.state.flags >> 2) & 1, 1, 'virada de Zabumba (FILL) deveria ativar');
  d.hold(ARP, false);
  d.run(0.05);
  assert.equal((d.state.flags >> 2) & 1, 0);
});

test('todas as 8 musicas tocam audio limpo, sem NaN nem clipping, e atualizam a tela', () => {
  const d = new Device();
  d.tap(PLAY);
  for (let s = 0; s < SONGS; s++) {
    const rev0 = d.c.sim_frame_revision();
    const res = d.run(0.85);
    assert.equal(d.state.song, s);
    assert.ok(res.rms > 0.02, `musica ${s} com RMS baixo: ${res.rms}`);
    assert.ok(res.peak <= 1.0, `musica ${s} clipou: ${res.peak}`);
    assert.ok(d.c.sim_frame_revision() > rev0);
    d.turn(0, 1);
    d.run(0.05);
  }
});

test('teclas brancas (Sanfona na escala nordestina) e pretas (Viola) soam parado e botoes mutam camadas', () => {
  const d = new Device();
  d.key(WHITE_KEYS[4], true);
  const wRes = d.run(0.25);
  d.key(WHITE_KEYS[4], false);
  assert.ok(wRes.rms > 0.005);

  d.run(0.35);
  d.key(BLACK_KEYS[0], true);
  const bRes = d.run(0.25);
  d.key(BLACK_KEYS[0], false);
  assert.ok(bRes.rms > 0.005);

  const btns = [EDIT, FX, SCL, ENV, LFO];
  const map = [0, 1, 2, 4, 5];
  for (let i = 0; i < btns.length; i++) {
    d.tap(btns[i]); d.run(0.04);
    assert.equal(d.state.tracks[map[i]].muted, 1);
    d.tap(btns[i]); d.run(0.04);
    assert.equal(d.state.tracks[map[i]].muted, 0);
  }
  d.hold(OCT_DOWN, true); d.hold(OCT_UP, true); d.run(0.04);
  d.hold(OCT_DOWN, false); d.hold(OCT_UP, false); d.run(0.04);
  assert.equal(d.state.tracks[3].muted, 1, 'FOLE deveria mutar com OCT- + OCT+');
});
