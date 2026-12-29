// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
import test from 'node:test';
import assert from 'node:assert/strict';
import { Device, PLAY, REC, SAVE, OCT_UP, SOUNDS, POSE } from './device.mjs';

const light = d => d.pixels.reduce((sum, v) => sum + (v >> 11) + (v >> 6 & 31) + (v & 31), 0) / 57600 / 93;

test('REC percorre os tempos e volta a ficar sem hora', () => {
  const d = new Device();
  const seen = [];
  for (let i = 0; i < 6; i++) { d.tap(REC); seen.push(d.state.timer); }
  assert.deepEqual(seen, [15, 30, 45, 60, 90, 0]);
});

test('em quinze minutos a musica se despe, a cena anoitece e tudo cala', () => {
  const d = new Device();
  d.tap(PLAY); d.tap(REC); d.run(20);
  const minutes = [], day = light(d);
  let yawned = false, woke = 0;
  for (let m = 0; m < 14; m++) {
    minutes.push(d.run(58).rms); d.tap(OCT_UP); d.run(1.9); yawned ||= d.state.pose === POSE.YAWN;
    if (m === 8) woke = light(d);
  }
  assert.equal(d.state.left, 1);
  assert.ok(woke < day * .6, `a cena escurece: ${day} ${woke}`);
  assert.ok(yawned, 'ela boceja antes de dormir');
  assert.equal(d.state.tempo, 30, 'a cancao desacelerou ate 60 BPM');
  const last = [];
  for (let i = 0; i < 4; i++) last.push(d.run(10).rms);
  assert.ok(minutes[13] < minutes[2], 'o fim e mais baixo que o comeco');
  assert.ok(last[3] < last[0], 'a natureza sai por ultimo, aos poucos');
  d.run(12);
  assert.equal(d.state.asleep, 1); assert.equal(d.state.playing, 0); assert.equal(d.state.on, 0);
  d.run(8); assert.ok(d.run(2).peak < 1e-4, 'silencio');
  d.run(3); assert.equal(d.state.pose, POSE.SLEEP);
  /* No escuro qualquer toque acorda, e PLAY recomeca com a mesma natureza. */
  d.tap(PLAY); d.run(6);
  assert.equal(d.state.asleep, 0); assert.equal(d.state.playing, 1); assert.equal(d.state.on, 0b00110);
  assert.ok(d.run(3).rms > .002);
});

test('SAVE escurece a tela e os LEDs sem parar o som', () => {
  const d = new Device();
  d.tap(PLAY); d.run(6);
  assert.ok(d.state.leds.some(v => v)); assert.ok(light(d) > .7);
  d.tap(SAVE); d.run(4);
  assert.equal(d.state.dim, 1);
  assert.ok(d.state.leds.every(v => !v)); assert.ok(light(d) < .03, `${light(d)}`);
  assert.ok(d.run(2).rms > .002);
  d.tap(SOUNDS[3]); assert.equal(d.state.on, 0b01110, 'os botoes seguem valendo');
  d.tap(SAVE); d.run(1);
  assert.ok(light(d) > .7); assert.ok(d.state.leds.some(v => v));
});
