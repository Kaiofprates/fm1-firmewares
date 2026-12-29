// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
import test from 'node:test';
import assert from 'node:assert/strict';
import { Device, PLAY, SOUNDS, REC, HOME } from './device.mjs';

const dB = v => 20 * Math.log10(v + 1e-9);

test('cada som entra devagar, fica num volume parecido e some por completo', () => {
  SOUNDS.forEach((button, i) => {
    const d = new Device();
    assert.equal(d.run(.5).peak, 0, 'parado, o aparelho e mudo');
    d.tap(button);
    assert.equal(d.state.on, 1 << i);
    if (i !== 2 && i !== 4) assert.ok(d.run(.1).rms < .3 * d.run(8).rms, 'nada entra de repente');
    d.run(5);
    const { peak, rms } = d.run(30);
    assert.ok(dB(rms) > -46 && dB(rms) < -28, `som ${i}: ${dB(rms).toFixed(1)} dB`);
    assert.ok(peak < .25, `som ${i}: pico ${peak}`);
    d.tap(button); d.run(9);
    assert.ok(d.run(1).peak < 3e-5, `som ${i} nao calou`);
  });
});

test('tudo no maximo nao estoura nem estala', () => {
  const d = new Device();
  d.tap(PLAY); d.turn(2, 9); d.turn(3, 9);
  for (const b of SOUNDS) { d.press(b); d.turn(0, 9); d.release(b); }
  assert.equal(d.state.on, 31);
  assert.equal(d.state.song, 0, 'com o botao do som apertado, SELECT e o volume dele');
  assert.ok(d.run(60).peak < .9);
});

test('o ruido e o vento nao tem componente continua nem canais iguais', () => {
  for (const i of [0, 1, 3]) {
    const d = new Device();
    d.tap(SOUNDS[i]); d.run(4);
    let left = 0, right = 0, cross = 0, power = 0, n = 0;
    d.run(20, out => { for (let k = 0; k < out.length; k += 2) { left += out[k]; right += out[k + 1]; cross += out[k] * out[k + 1]; power += out[k] ** 2; n++; } });
    assert.ok(Math.abs(left / n) < 2e-4 && Math.abs(right / n) < 2e-4, `som ${i}: ${left / n} ${right / n}`);
    assert.ok(Math.abs(cross / power) < .3, `som ${i} soa mono`);
  }
});

test('PLAY leva a natureza junto e lembra dela', () => {
  const d = new Device();
  d.tap(PLAY); assert.equal(d.state.on, 0b00110, 'no primeiro PLAY, vento e mata');
  d.tap(SOUNDS[3]); d.tap(SOUNDS[1]); assert.equal(d.state.on, 0b01100);
  d.tap(PLAY); assert.equal(d.state.on, 0); assert.equal(d.state.playing, 0);
  d.run(18); assert.ok(d.run(1).peak < .0005, 'PLAY cala tudo');
  d.tap(PLAY); assert.equal(d.state.on, 0b01100);
});

test('a natureza toca sem musica, parada ou com K1 em zero', () => {
  const d = new Device();
  d.tap(SOUNDS[3]); d.run(3);
  assert.equal(d.state.playing, 0); assert.ok(d.run(1).rms > .005);
  const e = new Device();
  e.tap(PLAY); e.turn(2, -10); e.tap(SOUNDS[1]); e.tap(SOUNDS[2]); /* so a musica, em zero */
  e.run(12); assert.ok(e.run(4).peak < 1e-4);
});

test('HOME e PLAY juntos recomecam do zero', () => {
  const d = new Device();
  d.tap(PLAY); d.turn(0, 3); d.tap(REC); d.tap(SOUNDS[4]);
  d.press(HOME); d.press(PLAY); d.release(PLAY); d.release(HOME); d.run(.2);
  const s = d.state;
  assert.deepEqual([s.on, s.song, s.timer, s.playing], [0, 0, 0, 0]);
  d.tap(PLAY); assert.equal(d.state.on, 0b00110); assert.equal(d.state.playing, 1);
});
