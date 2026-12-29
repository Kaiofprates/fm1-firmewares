// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
import test from 'node:test';
import assert from 'node:assert/strict';
import { Device, PLAY, HOME, GLO, SAVE, OCT_UP } from './device.mjs';

const SONG = 0, CHORDS = 1, BUILD = 2, BANKS = 13, EMPTY = 0xffffffff;
const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
const CM7 = [7, 11, 14, 18], DM = [9, 12, 16]; /* tecla 0 = fa */
const code = (keys, octave = 0) => (keys.reduce((m, k) => m | 1 << k, 0) | octave + 2 << 27) >>> 0;
const tap = (d, b) => { d.c.sim_control(0, b, 1); d.run(.05); d.c.sim_control(0, b, 0); d.run(.05); };
const hold = (d, keys, on) => { for (const k of keys) d.c.sim_control(1, k, on); d.run(.05); };
const strum = (d, keys) => { hold(d, keys, 1); hold(d, keys, 0); };
/* Ultimo setor da memoria: 8 + 16 * 200 + 24 + 8 bytes antes dos acordes. */
const CHORDS_AT = 3240;
const sector = d => {
  const flash = new Uint8Array(d.c.memory.buffer, d.c.sim_flash());
  for (let at = 4096; at < flash.length; at += 4096)
    if (flash[at] === 0x46 && flash[at + 1] === 0x4d && flash[at + 2] === 0x31 && flash[at + 3] === 0x54)
      return new DataView(d.c.memory.buffer, d.c.sim_flash() + at, 4096);
  return null;
};
const stored = (d, bank, slot) => sector(d).getUint32(CHORDS_AT + (bank * 16 + slot) * 4, true);
const reboot = d => { d.c.sim_boot(0); d.run(.3); };

test('monta segurando ou soltando, grava, toca e continua la depois de desligar', () => {
  const d = new Device();
  tap(d, SAVE); assert.deepEqual([d.state.mode, d.state.at], [BUILD, 0]);
  hold(d, CM7, 1); tap(d, SAVE); hold(d, CM7, 0); assert.equal(d.state.at, 1);
  strum(d, DM); tap(d, SAVE); assert.equal(d.state.at, 2);
  tap(d, SAVE); assert.equal(d.state.mode, CHORDS, 'SAVE sem acorde volta a tocar');
  d.run(2);
  assert.deepEqual([0, 1, 2].map(i => stored(d, 0, i)), [code(CM7), code(DM), EMPTY]);
  reboot(d);
  assert.equal(d.state.mode, SONG);
  tap(d, GLO);
  assert.deepEqual([d.state.leds[14], d.state.leds[16], d.state.leds[18]], [1, 1, 0]);
  hold(d, [0], 1); assert.ok(d.run(.5).rms > .003, 'acorde mudo'); hold(d, [0], 0);
  d.run(14); assert.ok(d.run(1).rms < 1e-4, 'acorde preso');
  hold(d, [4], 1); assert.ok(d.run(.5).rms < 1e-4, 'posicao vazia soou'); hold(d, [4], 0);
  tap(d, GLO); assert.equal(d.state.mode, SONG);
  hold(d, [4], 1); assert.ok(d.run(.3).rms > .001, 'teclas da musica nao voltaram');
});

test('os 208 lugares gravam sem estragar os vizinhos', () => {
  const d = new Device(), want = [];
  tap(d, SAVE);
  for (let bank = 0; bank < BANKS; bank++) {
    for (let slot = 0; slot < 16; slot++) {
      const n = bank * 16 + slot, keys = [n % 8, 8 + n % 7, 15 + n % 11];
      want.push(code(keys)); strum(d, keys); tap(d, SAVE);
    }
    d.turn(6, 1); d.run(.05);
  }
  d.run(2); reboot(d);
  want.forEach((value, n) => assert.equal(stored(d, n >> 4, n & 15), value, `acorde ${n}`));
  tap(d, GLO); for (let i = 0; i < 12; i++) { d.turn(6, 1); d.run(.05); }
  assert.ok(WHITE.every(k => d.state.leds[14 + k]), 'ultimo banco vazio depois de religar');
});

test('acordes de outro firmware nao aparecem, e o resto do setor fica intacto', () => {
  const d = new Device();
  tap(d, SAVE); strum(d, CM7); tap(d, SAVE); d.run(2);
  const raw = sector(d);
  /* O Garoa ocupa 128 lugares e deixa o fim do setor apagado. */
  for (let i = 0; i < 128; i++) raw.setUint32(CHORDS_AT + i * 4, code(DM, 1), true);
  for (let at = CHORDS_AT + 512; at < 4096; at++) raw.setUint8(at, 255);
  for (let i = 0; i < 24; i++) raw.setUint8(3208 + i, i * 7);
  for (let i = 0; i < 200; i++) raw.setUint8(8 + i, i);
  const before = new Uint8Array(raw.buffer, raw.byteOffset, 3240).slice();
  reboot(d); tap(d, GLO);
  assert.ok(WHITE.every(k => !d.state.leds[14 + k]), 'apareceu acorde do Garoa');
  tap(d, SAVE); assert.equal(d.state.at, 0);
  strum(d, CM7); tap(d, SAVE); d.run(2); reboot(d);
  assert.equal(stored(d, 0, 0), code(CM7));
  for (let n = 1; n < 208; n++) assert.equal(stored(d, n >> 4, n & 15), EMPTY);
  const now = sector(d);
  assert.deepEqual(new Uint8Array(now.buffer, now.byteOffset, 3240), before);
});

test('GLO+SAVE por 3 segundos limpa todos os bancos; soltar antes desiste', () => {
  const press = (d, b, on) => { d.c.sim_control(0, b, on); d.run(.05); };
  for (const [first, second] of [[GLO, SAVE], [SAVE, GLO]]) for (const from of [SONG, CHORDS, BUILD]) {
    const d = new Device();
    tap(d, SAVE); strum(d, CM7); tap(d, SAVE); d.turn(6, 1); d.run(.05); strum(d, DM); tap(d, SAVE);
    d.turn(6, -1); d.run(.05);
    if (from !== BUILD) tap(d, GLO);
    if (from === SONG) tap(d, GLO);
    assert.equal(d.state.mode, from);
    press(d, first, 1); press(d, second, 1); d.run(2.5); press(d, second, 0); press(d, first, 0); d.run(2);
    assert.deepEqual([stored(d, 0, 0), stored(d, 1, 0)], [code(CM7), code(DM)], 'apagou cedo demais');
    press(d, first, 1); press(d, second, 1); d.run(3.2); press(d, first, 0); press(d, second, 0);
    assert.deepEqual([d.state.mode, d.state.at], [BUILD, 0]);
    d.run(2); reboot(d);
    for (let n = 0; n < 208; n++) assert.equal(stored(d, n >> 4, n & 15), EMPTY);
    tap(d, SAVE); strum(d, DM); tap(d, SAVE); d.run(2);
    assert.equal(stored(d, 0, 0), code(DM), 'nao gravou depois de limpar');
  }
});

test('regravar, apagar, oitava e limite de notas', () => {
  const d = new Device();
  tap(d, SAVE); strum(d, CM7); tap(d, SAVE);
  d.turn(1, -1); d.run(.05); assert.equal(d.state.at, 0);
  tap(d, OCT_UP); strum(d, DM); tap(d, SAVE);
  strum(d, [0, 1, 2, 3, 4, 5, 6, 7, 8]); tap(d, SAVE);
  assert.equal(d.state.at, 1, 'nove notas nao cabem');
  strum(d, CM7); tap(d, SAVE); d.run(2);
  assert.deepEqual([stored(d, 0, 0), stored(d, 0, 1)], [code(DM, 1), code(CM7, 1)]);
  d.turn(1, -1); d.run(.05);
  d.c.sim_control(0, SAVE, 1); d.run(1.7); d.c.sim_control(0, SAVE, 0); d.run(2);
  assert.equal(d.state.mode, BUILD);
  assert.equal(stored(d, 0, 1), EMPTY);
});

test('tocar acordes sobre a banda nao distorce, e nada fica soando', () => {
  const d = new Device(), big = [0, 4, 7, 11, 14, 18, 21, 25];
  tap(d, SAVE); hold(d, big, 1); tap(d, SAVE); hold(d, big, 0); tap(d, GLO);
  d.turn(4, 10); d.tap(PLAY); d.run(28); let peak = 0;
  for (let i = 0; i < 12; i++) { hold(d, [0], 1); peak = Math.max(peak, d.run(.8).peak); hold(d, [0], 0); }
  assert.ok(peak < .97, `pico ${peak}`);
  hold(d, [0], 1); tap(d, GLO); tap(d, SAVE); hold(d, [0], 0); tap(d, GLO);
  hold(d, [0], 1); d.turn(6, 1); d.run(.1); hold(d, [0], 0);
  d.tap(PLAY); d.run(28); assert.ok(d.run(1).rms < 1e-3, 'nota presa');
});

test('HOME+PLAY sai do modo e preserva os acordes', () => {
  const d = new Device();
  tap(d, SAVE); strum(d, CM7); tap(d, SAVE);
  d.c.sim_control(0, HOME, 1); d.c.sim_control(0, PLAY, 1); d.c.sim_release(); d.run(2);
  assert.equal(d.state.mode, SONG);
  assert.equal(stored(d, 0, 0), code(CM7));
});
