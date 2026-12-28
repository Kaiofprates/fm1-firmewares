// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
import test from 'node:test';
import assert from 'node:assert/strict';
import { Device, PLAY, HOME, SEQ, REC, LAYERS } from './device.mjs';

const FOCUS = 1, REST = 2, LONG = 3;
const down = d => { d.c.sim_control(0, REC, 1); d.run(.05); };
const up = d => { d.c.sim_control(0, REC, 0); d.run(.05); };
const rec = d => { down(d); up(d); };
/* Tempos minimos: foco 5, pausa 1 e pausa longa 5 minutos. */
const shorten = d => {
  down(d);
  for (let i = 0; i < 4; i++) { d.turn(2, -1); d.run(.02); d.turn(3, -1); d.run(.02); d.turn(4, -1); d.run(.02); }
  up(d);
};
const until = (d, limit, done) => {
  let t = 0;
  for (; t < limit && !done(d.state); t += .1) d.run(.1);
  assert.ok(t < limit, 'passou do limite'); return t;
};

test('REC inicia o foco de 25 minutos com musica; pausar congela o tempo', () => {
  const d = new Device(); rec(d); d.run(.3);
  let s = d.state;
  assert.deepEqual([s.phase, s.paused, s.done, s.minutes, s.playing, s.leds[REC], s.leds[SEQ]], [FOCUS, 0, 0, 25, 1, 1, 1]);
  d.run(61); assert.equal(d.state.minutes, 24);
  rec(d); d.run(130); s = d.state;
  assert.deepEqual([s.paused, s.minutes, s.playing], [1, 24, 0]);
  rec(d); d.run(.3); s = d.state;
  assert.deepEqual([s.paused, s.minutes, s.playing], [0, 24, 1]);
});

test('segurar REC cancela, para a musica e devolve o modo de repeticao', () => {
  const d = new Device(); rec(d); d.run(2); down(d); d.run(1.7);
  assert.equal(d.state.phase, 0); up(d); d.run(.5);
  const s = d.state;
  assert.deepEqual([s.phase, s.playing, s.leds[REC], s.leds[SEQ]], [0, 0, 0, 0]);
});

test('REC com os knobs muda os tempos, sem mexer na musica nem iniciar', () => {
  const d = new Device(); shorten(d); d.run(.2);
  assert.equal(d.state.phase, 0);
  assert.equal(d.state.leds[10], 0, 'inventou melodia');
  rec(d); d.run(.2); assert.equal(d.state.minutes, 5);
  down(d); d.turn(2, 1); d.run(2); up(d);
  assert.deepEqual([d.state.phase, d.state.paused, d.state.minutes], [FOCUS, 0, 10], 'estica a etapa em curso');
  d.run(9.5 * 60);
  down(d); d.turn(2, -1); d.run(.1); up(d);
  assert.equal(d.state.phase, FOCUS, 'encolher nao encerra a etapa');
});

test('ciclo completo: quatro focos, tres pausas, a longa e tudo de novo', () => {
  const d = new Device(); shorten(d); rec(d);
  const seen = []; let last = 0;
  for (let i = 0; i < 9; i++) {
    const phase = d.state.phase, time = until(d, 400, s => s.phase !== phase);
    seen.push([phase, Math.round(time / 60)]); last = d.state;
    assert.equal(last.playing, 1);
  }
  const f = [FOCUS, 5], r = [REST, 1];
  assert.deepEqual(seen, [f, r, f, r, f, r, f, [LONG, 5], f]);
  assert.equal(last.done, 1);
});

test('na pausa so a nevoa toca; no foco a banda volta', () => {
  const d = new Device(); shorten(d); rec(d);
  until(d, 400, s => s.phase === REST); d.run(1);
  const busy = track => d.cells(track).some(c => c.velocity);
  assert.deepEqual([0, 1, 2, 3, 4].map(busy), [false, false, true, false, false]);
  assert.ok(d.run(20).rms > 1e-4, 'nevoa muda');
  assert.deepEqual([0, 1, 2, 3, 4].map(busy), [false, false, true, false, false], 'a virada trouxe outra camada');
  until(d, 100, s => s.phase === FOCUS); d.run(.2);
  assert.ok(busy(1) && busy(3));
});

test('com a musica parada o tempo corre e o sino ainda avisa, sem nota presa', () => {
  const d = new Device(); shorten(d); rec(d); d.run(.5); d.tap(PLAY); d.tap(LAYERS[0]);
  d.run(240); assert.equal(d.state.playing, 0);
  assert.ok(d.run(1).rms < 1e-4);
  until(d, 100, s => s.phase === REST);
  assert.ok(d.run(2).rms > 1e-3, 'sino mudo');
  assert.equal(d.state.playing, 0);
  d.run(20); assert.ok(d.run(1).rms < 1e-4, 'sino preso');
});

test('HOME+PLAY encerra o pomodoro, e nada e gravado', () => {
  const d = new Device(), before = d.c.sim_flash_revision();
  shorten(d); rec(d); d.run(2);
  d.c.sim_control(0, HOME, 1); d.c.sim_control(0, PLAY, 1); d.c.sim_release(); d.run(.5);
  assert.deepEqual([d.state.phase, d.state.playing], [0, 0]);
  rec(d); d.run(.2); assert.equal(d.state.minutes, 25);
  assert.equal(d.c.sim_flash_revision(), before);
});
