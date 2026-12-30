// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Testes automatizados do firmware SULCO (DSP em tempo real, 8 discos Lado A/B,
// freio fisico, half-speed, reverso, disco riscado, chuva, LEDs e contrato SDK).
import test from 'node:test';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const wasmBytes = readFileSync(join(root, 'build/preview/sulco.wasm'));

async function boot() {
  const { instance } = await WebAssembly.instantiate(wasmBytes, {
    wasi_snapshot_preview1: {
      proc_exit: () => {},
      fd_write: () => 0,
      fd_close: () => 0,
      fd_seek: () => 0,
      environ_sizes_get: () => 0,
      environ_get: () => 0,
      clock_time_get: () => 0,
    },
  });
  const sim = instance.exports;
  sim.sim_boot(1);
  const block = sim.sim_block_frames();

  function renderBlocks(n) {
    let peak = 0;
    let sumSq = 0;
    let count = 0;
    for (let i = 0; i < n; i++) {
      const ptr = sim.sim_render();
      const buf = new Float32Array(sim.memory.buffer, ptr, block * 2);
      for (let j = 0; j < block * 2; j++) {
        const v = buf[j];
        assert.ok(Number.isFinite(v), 'amostra de audio finita');
        const a = Math.abs(v);
        if (a > peak) peak = a;
        sumSq += v * v;
        count++;
      }
    }
    return { peak, rms: Math.sqrt(sumSq / Math.max(1, count)) };
  }

  function stepMs(ms) {
    return renderBlocks(Math.max(1, Math.round((ms * 44100) / (1000 * block))));
  }

  function press(btn, holdMs = 60) {
    sim.sim_control(0, btn, 1);
    stepMs(holdMs);
    sim.sim_control(0, btn, 0);
    stepMs(40);
  }

  function snap() {
    const s = new Uint8Array(sim.memory.buffer, sim.sim_state(), 225);
    return {
      disc: s[0],
      side: s[1],
      rpm: s[2],
      cab: s[3],
      wear: s[4],
      rain: s[5],
      flags: s[6],
      voice: s[7],
      playing: s[8 + 6],
      tracks: Array.from({ length: 6 }, (_, t) => ({
        type: s[8 + t * 20],
        vol: s[8 + t * 20 + 2],
        level: s[8 + t * 20 + 3],
        muted: s[8 + t * 20 + 4],
        playing: s[8 + t * 20 + 6],
        step: s[8 + t * 20 + 7],
      })),
      btnLeds: Array.from(s.subarray(168, 182)),
      keyLeds: Array.from(s.subarray(182, 209)),
    };
  }

  function screenHash() {
    const scr = new Uint8Array(sim.memory.buffer, sim.sim_pixels(), 240 * 240 * 2);
    return createHash('sha256').update(scr).digest('hex');
  }

  return { sim, stepMs, renderBlocks, press, snap, screenHash };
}

test('capa de abertura carrega imediatamente e transita para a sala da vitrola', async () => {
  const d = await boot();
  d.stepMs(150);
  const coverState = d.snap();
  assert.equal((coverState.flags >> 6) & 1, 1, 'capa ativa no boot');
  const hCover = d.screenHash();

  d.stepMs(2700);
  const roomState = d.snap();
  assert.equal((roomState.flags >> 6) & 1, 0, 'sai da capa apos timeout');
  assert.notEqual(d.screenHash(), hCover, 'tela mudou da capa para a sala');
});

test('chuva na janela sintetiza audio mesmo com o disco parado e silencia ao desligar FX', async () => {
  const d = await boot();
  d.stepMs(2700);
  assert.equal(d.snap().playing, 0, 'disco parado inicialmente');
  const withRain = d.stepMs(500);
  assert.ok(withRain.rms > 0.0005, `chuva audivel com disco parado (rms=${withRain.rms})`);

  // Desliga chuva (FX = 2)
  d.press(2);
  d.stepMs(200);
  const quiet = d.stepMs(350);
  assert.ok(quiet.rms < withRain.rms * 0.2, `chuva silencia ao desligar FX (${quiet.rms} vs ${withRain.rms})`);
});

test('PLAY dispara todos os 6 motores do FM-1 com mix equilibrado e sem clipar', async () => {
  const d = await boot();
  d.stepMs(2700);
  d.press(12); // PLAY
  const peaks = [0, 0, 0, 0, 0, 0];
  let outPeak = 0;
  let outRms = 0;
  for (let i = 0; i < 40; i++) {
    const r = d.stepMs(60);
    if (r.peak > outPeak) outPeak = r.peak;
    outRms += r.rms;
    const s = d.snap();
    for (let t = 0; t < 6; t++) {
      if (s.tracks[t].level > peaks[t]) peaks[t] = s.tracks[t].level;
    }
  }
  assert.equal(d.snap().playing, 1, 'sequenciador tocando');
  assert.ok(outRms / 40 > 0.02, `saida pos-DSP com bom volume (rms=${outRms / 40})`);
  assert.ok(outPeak <= 1.0, `sem clipping digital (peak=${outPeak})`);
  for (let t = 0; t < 6; t++) {
    assert.ok(peaks[t] > 0, `faixa ${t} produziu audio real (peaks=${JSON.stringify(peaks)})`);
  }
});

test('freio fisico de prato (ARP) desacelera o disco e acelera de volta ao soltar', async () => {
  const d = await boot();
  d.stepMs(2700);
  d.press(12); // PLAY
  const normal = d.stepMs(500);
  assert.ok(normal.rms > 0.02);

  // Desliga chuva para medir so a musica no prato desacelerando ate parar!
  d.press(2); // FX off
  d.stepMs(200);
  d.sim.sim_control(0, 10, 1); // segura ARP (FREIO)
  d.stepMs(50);
  assert.equal((d.snap().flags >> 2) & 1, 1, 'freio ativo enquanto segura ARP');
  d.stepMs(900); // espera o prato parar completamente pela inercia fisica!
  const stopped = d.stepMs(250);
  assert.ok(stopped.rms < 0.005, `prato freado chega ao silencio (rms=${stopped.rms})`);

  // Solta ARP -> prato acelera de volta!
  d.sim.sim_control(0, 10, 0);
  d.stepMs(450);
  const resumed = d.stepMs(400);
  assert.equal((d.snap().flags >> 2) & 1, 0, 'freio liberado');
  assert.ok(resumed.rms > 0.02, `prato volta a tocar ao soltar freio (rms=${resumed.rms})`);
});

test('rotacoes GLO (33 -> 45 -> 16 RPM half-speed -> REVERSO) e disco riscado REC funcionam sem falhas', async () => {
  const d = await boot();
  d.stepMs(2700);
  d.press(12); // PLAY
  for (let mode = 1; mode <= 4; mode++) {
    d.press(7); // GLO
    const s = d.snap();
    assert.equal(s.rpm, mode % 4, `modo RPM ${mode % 4}`);
    const r = d.stepMs(450);
    assert.ok(r.rms > 0.015, `audio continuo em RPM modo ${s.rpm} (rms=${r.rms})`);
  }
  // Disco riscado (REC = 13)
  d.press(13);
  assert.equal((d.snap().flags >> 3) & 1, 1, 'stutter ativo');
  const st = d.stepMs(550);
  assert.ok(st.rms > 0.01, `disco riscado gera loop audivel (rms=${st.rms})`);
  d.press(13);
  assert.equal((d.snap().flags >> 3) & 1, 0, 'stutter liberado');
});

test('todos os 8 discos e Lado A/B carregam limpos com troca de gabinete, timbre e drop de bateria', async () => {
  const d = await boot();
  d.stepMs(2700);
  d.press(12); // PLAY
  for (let i = 0; i < 8; i++) {
    if (i > 0) {
      d.sim.sim_control(2, 0, 1); // PRESETS +1
      d.stepMs(120);
    }
    assert.equal(d.snap().disc, i, `disco ${i} carregado`);
    assert.equal(d.snap().side, 0, 'comeca no Lado A');
    const ra = d.stepMs(220);
    assert.ok(ra.rms > 0.015, `disco ${i} Lado A toca`);

    // Vira para Lado B (SEQ = 11)
    d.press(11);
    assert.equal(d.snap().side, 1, `disco ${i} virou para Lado B`);
    const rb = d.stepMs(220);
    assert.ok(rb.rms > 0.015, `disco ${i} Lado B toca`);
  }
  // Gabinetes (SCL = 3)
  d.press(3); assert.equal(d.snap().cab, 1, 'Vitrola de Mala');
  d.press(3); assert.equal(d.snap().cab, 2, 'Radio AM');
  // Drop de bateria (ENV = 4)
  d.press(4); assert.equal(d.snap().tracks[5].muted, 1, 'bateria dropada');
  d.press(4); assert.equal(d.snap().tracks[5].muted, 0, 'bateria voltou');
  // Troca de timbre (LFO = 5)
  const v0 = d.snap().voice;
  d.press(5); assert.equal(d.snap().voice, (v0 + 1) % 4, 'timbre FM avancou');
});

test('teclado ao vivo (brancas na escala, pretas em acordes) e modo Madrugada (SAVE) apagam LEDs', async () => {
  const d = await boot();
  d.stepMs(2700);
  d.press(2); // desliga chuva para medir so o teclado
  d.stepMs(200);

  // Tecla branca 0 (escala)
  d.sim.sim_control(1, 0, 1);
  const w = d.stepMs(180);
  d.sim.sim_control(1, 0, 0);
  assert.ok(w.rms > 0.008, `tecla branca soa (rms=${w.rms})`);

  // Tecla preta 1 (acorde de Rhodes)
  d.sim.sim_control(1, 1, 1);
  const b = d.stepMs(180);
  d.sim.sim_control(1, 1, 0);
  assert.ok(b.rms > 0.008, `tecla preta dispara acorde (rms=${b.rms})`);

  // Modo Madrugada (SAVE = 9) apaga todos os 41 LEDs mantendo o audio!
  d.press(12); // PLAY
  d.stepMs(150);
  d.press(9); // SAVE
  d.stepMs(120);
  const s = d.snap();
  assert.equal((s.flags >> 5) & 1, 1, 'modo madrugada ativo');
  assert.equal(s.btnLeds.reduce((a, x) => a + x, 0), 0, 'todos LEDs de botoes apagados');
  assert.equal(s.keyLeds.reduce((a, x) => a + x, 0), 0, 'todos LEDs de teclas apagados');
});

test('manifesto binario do SDK permanece integro bit a bit', () => {
  const manifest = JSON.parse(readFileSync(join(root, 'sdk/manifest.json'), 'utf8'));
  const files = manifest.files || manifest;
  let checked = 0;
  for (const [rel, expected] of Object.entries(files)) {
    if (typeof expected !== 'string' || expected.length !== 64) continue;
    const data = readFileSync(join(root, rel));
    const hash = createHash('sha256').update(data).digest('hex');
    assert.equal(hash, expected, `SDK integro: ${rel}`);
    checked++;
  }
  assert.ok(checked > 5, `verificados ${checked} arquivos do SDK`);
});
