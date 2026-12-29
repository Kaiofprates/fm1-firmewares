// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// O FM-1 simulado que os testes usam.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const wasm = new WebAssembly.Module(readFileSync(new URL('../build/preview/bruma.wasm', import.meta.url)));
export const OCT_DOWN = 0, OCT_UP = 1, GLO = 7, HOME = 8, SAVE = 9, ARP = 10, SEQ = 11, PLAY = 12, REC = 13;
export const SOUNDS = [6, 2, 3, 4, 5]; /* ruido, vento, mata, agua, sinos */
export const SONGS = 8, STEPS = 48, POSE = { FLUTE: 1, STAR: 2, TWIRL: 3, YAWN: 7, SLEEP: 8 };
export class Device {
  constructor() {
    this.c = new WebAssembly.Instance(wasm, {}).exports;
    this.c._initialize(); this.c.sim_boot(1); this.block = this.c.sim_block_frames(); this.run(.3);
  }
  /* Toca e mede; `each` recebe as amostras de cada bloco. */
  run(seconds, each) {
    let peak = 0, sum = 0, count = 0;
    for (let i = 0; i < seconds * 44100 / this.block; i++) {
      const out = new Float32Array(this.c.memory.buffer, this.c.sim_render(), this.block * 2);
      each?.(out);
      for (const v of out) { peak = Math.max(peak, Math.abs(v)); sum += v * v; count++; }
    }
    return { peak, rms: Math.sqrt(sum / count) };
  }
  press(button) { this.c.sim_control(0, button, 1); this.run(.02); }
  release(button) { this.c.sim_control(0, button, 0); this.run(.02); }
  tap(button) { this.press(button); this.release(button); }
  turn(encoder, delta) { this.c.sim_control(2, encoder, delta); this.run(.02); }
  key(key, on) { this.c.sim_control(1, key, on); this.run(.02); }
  get state() {
    const s = new Uint8Array(this.c.memory.buffer, this.c.sim_state(), 225);
    return { on: s[0] & 31, asleep: s[0] >> 5 & 1, dim: s[0] >> 6 & 1, song: s[1], pose: s[2], form: s[3], note: s[4],
      timer: s[5], left: s[6], playing: s[14], step: s[15], tempo: s[18] | s[19] << 8, leds: s.slice(168, 209) };
  }
  get pixels() { return new Uint16Array(this.c.memory.buffer, this.c.sim_pixels(), 57600).slice(); }
  /* Projeto vivo: 4 bytes por passo (nota, intensidade, acorde e ligadura). */
  cells(track) {
    assert.equal(this.c.sim_export(), 0);
    const file = new DataView(this.c.memory.buffer, this.c.sim_file(), 4064);
    return Array.from({ length: STEPS }, (_, i) => {
      const at = (track * 64 + i) * 4;
      return { note: file.getUint8(at), velocity: file.getUint8(at + 1), bits: file.getUint16(at + 2, true) };
    });
  }
}
