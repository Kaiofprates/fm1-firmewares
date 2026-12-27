// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// Compila o firmware ORBITA para WebAssembly e monta o simulador em pagina unica.
// Uso: WASI_SDK=/caminho/wasi-sdk-27 node tools/build-preview.mjs
import { execFileSync } from 'node:child_process';
import { mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const sdk = process.env.WASI_SDK;
if (!sdk) throw Error('Defina WASI_SDK com a pasta do WASI SDK 27 (github.com/WebAssembly/wasi-sdk).');

const sources = ['app', 'web', 'third_party/synth'].flatMap(folder =>
  readdirSync(join(root, folder), { recursive: true })
    .map(name => `${folder}/${name.replaceAll('\\', '/')}`)
    .filter(name => name.endsWith('.c') && !name.startsWith('app/board/'))).sort();

const includes = ['web/engine', 'web/synth', 'third_party/synth', 'sdk/include', 'app/synth', 'app'];
const out = join(root, 'build/preview');
mkdirSync(out, { recursive: true });

execFileSync(join(sdk, 'bin/clang'), [
  '-std=c11', '-O2', '-fwrapv', '-fno-fast-math', '-ffp-contract=off', '-DFM1_HOST_TEST', '-DFM1_OPEN_WEB',
  '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-Wno-array-parameter', '-mexec-model=reactor',
  ...includes.map(folder => '-I' + folder), ...sources,
  '-Wl,--strip-all', '-Wl,-z,stack-size=131072', '-Wl,--initial-memory=4194304', '-Wl,--max-memory=33554432',
  '-o', join(out, 'orbita.wasm')], { cwd: root, stdio: 'inherit' });

const wasm = readFileSync(join(out, 'orbita.wasm')).toString('base64');
const page = readFileSync(join(root, 'preview/index.html'), 'utf8');
if (!page.includes('/*WASM*/')) throw Error('preview/index.html sem o marcador do WebAssembly.');
writeFileSync(join(out, 'index.html'), page.replace('/*WASM*/', () => wasm));
console.log('Simulador ORBITA: build/preview/index.html');
