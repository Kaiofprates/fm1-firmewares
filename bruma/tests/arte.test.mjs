// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { Device, PLAY, POSE } from './device.mjs';

const here = path => readFileSync(new URL(path, import.meta.url));
const raw = here('../build/art.raw');
const table = name => here('../app/art.inc').toString().split(`${name}[16][3] = {`)[1].split('};')[0].match(/\d+/g).map(Number);
const pack = (r, g, b) => r >> 3 << 11 | g >> 2 << 5 | b >> 3;

test('o aparelho descomprime a capa igual a original', () => {
  const colors = table('art_cover_colors'), d = new Device();
  d.run(2.7);
  const shown = d.pixels;
  let wrong = 0;
  /* Fora do titulo e do rodape, onde pode haver uma dedicatoria. */
  for (let y = 48; y < 200; y++) for (let x = 0; x < 240; x++) {
    const c = raw[y * 240 + x] * 3;
    if (shown[y * 240 + x] !== pack(colors[c], colors[c + 1], colors[c + 2])) wrong++;
  }
  assert.equal(wrong, 0);
});

test('a pose na tela e a da folha', () => {
  const colors = table('art_colors'), d = new Device();
  d.key(1, 1); d.run(5); /* acorde: ela segura a estrela */
  assert.equal(d.state.pose, POSE.STAR);
  const pose = raw.subarray(57600 + 144 * 144 * POSE.STAR, 57600 + 144 * 144 * (POSE.STAR + 1)), shown = d.pixels;
  const matches = top => { let ok = 0, all = 0;
    for (let y = 0; y < 130; y++) for (let x = 0; x < 144; x++) {
      const c = pose[y * 144 + x] * 3; if (!c) continue;
      all++; if (shown[(y + top) * 240 + x + 48] === pack(colors[c], colors[c + 1], colors[c + 2])) ok++;
    } return ok / all; };
  assert.ok(Math.max(...[57, 58, 59, 60, 61, 62].map(matches)) > .97);
  d.key(1, 0); d.tap(PLAY); d.run(60);
  assert.ok(d.state.pose !== POSE.STAR);
});
