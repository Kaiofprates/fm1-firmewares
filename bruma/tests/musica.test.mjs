// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Toca o firmware no simulador. Rode depois de tools/build-preview.mjs:
//   node --test tests/*.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { Device, PLAY, HOME, ARP, SEQ, GLO, OCT_UP, OCT_DOWN, SAVE, REC, SOUNDS, SONGS, STEPS } from './device.mjs';

const names = c => Array.from({ length: SONGS }, (_, i) =>
  Buffer.from(c.memory.buffer, c.sim_factory_name(i), 13).toString('latin1').split('\0')[0]);

test('as oito cancoes montam projetos validos', () => {
  const { c } = new Device();
  assert.equal(new Set(names(c)).size, SONGS);
  assert.equal(c.sim_factory_name(SONGS), 0);
  for (let i = 0; i < SONGS; i++) assert.equal(c.sim_factory_project(i), 0, `cancao ${i}`);
});

test('Brilha e Acalanto tem as notas certas', () => {
  const d = new Device();
  d.tap(PLAY); d.turn(0, -1); /* tocando, a troca abre na parte A: BRILHA */
  /* Uma nota ligada termina na proxima celula preenchida, que nao e nota nova. */
  const tune = () => {
    const starts = []; let tied = false;
    for (const cell of d.cells(0)) if (cell.velocity) { if (tied) tied = false; else { starts.push(cell.note); tied = !!(cell.bits >> 12 & 1); } }
    return starts.map(note => note - starts[0]);
  };
  assert.deepEqual(tune(), [0, 0, 7, 7, 9, 9, 7, 5, 5, 4, 4, 2, 2, 0, 7, 7, 5, 5, 4, 4, 2]);
  d.turn(0, -1);
  assert.deepEqual(tune().map(v => v + 7),
    [7, 4, 4, 7, 4, 7, 12, 11, 9, 9, 7, 2, 4, 5, 2, 2, 4, 5, 2, 5, 11, 9, 7, 11, 12, 0, 0]);
});

test('toda nota cabe no teclado MIDI, na escala, e termina dentro da volta', () => {
  const d = new Device();
  d.tap(PLAY); d.turn(0, 1); d.turn(0, -1);
  const tonic = [65, 62, 60, 64, 58, 63, 65, 60];
  for (let song = 0; song < SONGS; song++) {
    for (let take = 0; take < 30; take++) {
      const lead = d.cells(0);
      assert.ok(lead.filter(c => c.velocity).length >= 8, `melodia vazia na cancao ${song}`);
      assert.equal(lead[STEPS - 1].bits >> 12 & 1, 0, 'ligadura solta no fim');
      for (const cell of lead) if (cell.velocity) {
        assert.ok(cell.note >= 55 && cell.note <= 98, `nota ${cell.note}`);
        assert.ok([0, 2, 4, 5, 7, 9, 11].includes((cell.note - tonic[song] + 24) % 12), `fora da escala: ${cell.note}`);
      }
      d.tap(ARP);
    }
    d.tap(HOME); d.turn(0, 1);
  }
});

test('o andamento mostrado e o tocado coincidem', () => {
  const d = new Device();
  d.tap(PLAY); d.run(10);
  // 72 BPM: 24 colcheias em dez segundos.
  assert.ok(Math.abs(d.state.step - 24) <= 1, `passo ${d.state.step}`);
  d.turn(5, -20); d.run(.05);
  assert.equal(d.state.tempo, 30, 'o minimo do motor e 60 BPM na tela');
});

test('o arranjo troca na virada e a cancao seguinte entra sozinha', () => {
  const d = new Device();
  assert.ok(d.cells(0).every(c => !c.velocity), 'a abertura nao tem melodia');
  d.tap(PLAY); d.turn(5, 20);
  let last = d.state, seen = [];
  for (let i = 0; i < 6000 && seen.length < 8; i++) {
    d.run(.05);
    const now = d.state;
    assert.ok(now.step < STEPS, 'a volta tem 48 passos');
    if (now.form !== last.form) { seen.push(now.form + now.song * 10); d.turn(5, 20); }
    last = now;
  }
  assert.deepEqual(seen, [1, 2, 3, 4, 5, 10, 11, 12]);
});

test('SEQ repete a mesma cancao', () => {
  const d = new Device();
  d.tap(SEQ); d.tap(PLAY); d.turn(5, 20);
  const seen = new Set();
  let loops = 0, last = d.state;
  for (let i = 0; i < 4000 && loops < 8; i++) { d.run(.05); if (d.state.step < last.step) loops++; last = d.state; seen.add(last.song); }
  assert.equal(loops, 8); assert.deepEqual([...seen], [0]);
});

test('cada cancao traz o seu timbre ate alguem escolher outro', () => {
  const d = new Device();
  const lift = () => d.cells(0).find(c => c.velocity).note;
  d.tap(PLAY); d.turn(0, 1); /* LUA DE PANO, caixinha: uma oitava acima */
  const box = lift();
  d.tap(GLO); assert.equal(lift(), box - 12);
  d.tap(GLO); d.tap(GLO); d.tap(GLO); assert.equal(lift(), box);
});

test('teclas soltas nao deixam nota presa', () => {
  const d = new Device();
  for (let key = 0; key < 27; key++) { d.key(key, 1); d.run(.1); }
  assert.ok(d.run(.3).rms > .001, 'as teclas soam');
  d.tap(OCT_UP); d.turn(0, 1); d.tap(OCT_DOWN);
  for (let key = 0; key < 27; key++) d.key(key, 0);
  d.run(14);
  assert.ok(d.run(1).peak < .0005, 'silencio depois da cauda');
});

test('mil gestos ao acaso nao travam nem deixam som preso', () => {
  const d = new Device();
  let seed = 7; const pick = n => (seed = Math.imul(seed, 1103515245) + 12345 >>> 0) / 2 ** 32 * n | 0;
  const buttons = [OCT_UP, OCT_DOWN, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, ...SOUNDS];
  for (let i = 0; i < 1000; i++) {
    const kind = pick(3);
    if (kind === 0) d.c.sim_control(0, buttons[pick(buttons.length)], pick(2));
    else if (kind === 1) d.c.sim_control(1, pick(27), pick(2));
    else d.c.sim_control(2, pick(7), pick(5) - 2);
    assert.ok(d.run(pick(8) / 100 + .003).peak < 1, `estourou no gesto ${i}`);
  }
  d.c.sim_release(); d.run(.1);
  if (d.state.playing) d.tap(PLAY);
  SOUNDS.forEach((b, i) => { if (d.state.on >> i & 1) d.tap(b); });
  d.run(16);
  assert.equal(d.state.on, 0);
  assert.ok(d.run(1).peak < .0005, 'silencio no fim');
});
