// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// O FM-1 simulado que os testes usam.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const wasm = new WebAssembly.Module(readFileSync(new URL('../build/preview/neblina.wasm', import.meta.url)));
export const PLAY = 12, HOME = 8, ARP = 10, SEQ = 11, REC = 13, GLO = 7, SAVE = 9, OCT_UP = 1, EDIT = 6, LAYERS = [6, 2, 3, 4, 5];
export const SONGS = 8, STEPS = 64;
export class Device {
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
    return { song: s[1], mode: s[0] & 3, at: s[0] >> 2, form: s[3], note: s[4],
      phase: s[5] & 3, paused: s[5] >> 2 & 1, done: s[5] >> 4, minutes: s[6], playing: s[14], step: s[15], tempo: s[18] | s[19] << 8, leds: s.slice(168, 209) };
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
