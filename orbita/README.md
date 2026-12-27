# Órbita

Firmware de performance polirrítmica, ácido e síntese multi-motor para o **M-VAVE FM-1**.

Aperte **PLAY** e os **cinco motores de síntese do FM-1** entram juntos em órbita: **DX7 FM** (melodia gravável + acordes multi-algoritmo), **TB-303** (baixo ácido com slide e overdrive ao vivo), **Karplus-Strong Pluck** (cordas físicas em loop polirrítmico), **YM2149 PSG** (brilho chip em contra-ritmo com auto-pan) e **TR-808** completa (11 vozes, swing e viradas).

![Astrolábio do Órbita rodando em tempo real](art/orbita.gif)

![Telas do Órbita: capa, SOLAR (ÁCIDO), ÁCIDO com REC e CALOR (GROOVE + JUSTA)](art/telas.png)

![Mais sistemas e modos: VÓRTICE (ESPAÇO), TÓQUIO (ARP), LUNA (FITA) e ECLIPSE (VIRADA 808)](art/sistemas.png)

> **Ainda não foi testado em um FM-1 de verdade.** Ele compila com `-Wall -Wextra -Werror`, respeita integralmente o ABI do SDK Open V14 e passa em todos os testes de áudio e controle no simulador. Faça um backup completo do aparelho antes de gravar.

## Controles

| Controle | O que faz |
| --- | --- |
| **PLAY** | Toca e para (`HOME + PLAY` reinicia do passo 0) |
| **SELECT** | Troca entre os 8 Sistemas musicais |
| **ALGORITHM** | Transpõe o tom (±6 semitons) |
| **SEQ** | Alterna a página dos encoders `K1–K4`: **ÁCIDO**, **GROOVE** ou **ESPAÇO** |
| **K1–K4 (ÁCIDO)** | Cutoff, Resonance, EnvMod e Drive do TB-303 em tempo real |
| **K1–K4 (GROOVE)** | Densidade Euclidiana (`0/8..8/8`), Swing (`0..50%`), Polirritmia (`LIN / POLI / DENS`) e BPM (`60..180`) |
| **K1–K4 (ESPAÇO)** | Reverb, Eco sincronizado (`1/32T..1/4`), Feedback e Timbre FM da melodia (`CRISTAL / SOLAR / MARIMBA / PULSAR`) |
| **REC** | **Gravação overdub ao vivo** das teclas brancas direto na faixa de melodia |
| **HOME** | Desfaz (`Undo`) a gravação; se não houver undo, alterna mutação orbital / padrão original |
| **SAVE** | Alterna **Cena A / Cena B** (sincronizada na virada do ciclo enquanto toca) |
| **GLO** | Alterna a afinação real via `groove_tuning_apply`: **12-TET**, **JUSTA**, **FITA** (deriva analógica) e **MICRO** (quarto de tom) |
| **ARP** | Toque rápido liga/desliga o arpejador; **segurar** dispara **virada 808 ao vivo** |
| **EDIT, FX, SCL, ENV, LFO** | Liga e desliga Melodia, Acordes, Ácido 303, Cordas Pluck e Bateria 808 (`HOME + ENV` ou `OCT− + OCT+` alterna Chip PSG) |
| **OCT − / OCT +** | Oitava das teclas (`−2..+2`) |
| **Teclas brancas / pretas** | Brancas tocam solo sempre na escala (e gravam com `REC`); pretas disparam acordes harmônicos |

## Sistemas (8 mundos musicais)

1. **SOLAR** (`116 BPM`, Ré Dórico) — House polirrítmico luminoso (Pluck 48 passos × PSG 32 × Base 64)
2. **ÁCIDO** (`128 BPM`, Fá Frígio) — Ácido hipnótico 303 RAT + 808 punchy
3. **CALOR** (`104 BPM`, Lá Menor) — Groove brasileiro & dub com swing 34%, rimshot com eco e cordas dedilhadas
4. **VÓRTICE** (`118 BPM`, Dó Lídio) — IDM polimétrico com pad vítreo e texturas flutuantes
5. **TÓQUIO** (`112 BPM`, Mi♭ Maior) — City-Pop / Jazz FM com Rhodes e baixo synth
6. **LUNA** (`122 BPM`, Sol Menor) — Dub Techno noturno afogado em delay pontuado
7. **PIXEL** (`132 BPM`, Dó Hirajoshi) — Fusão Chiptune YM2149 × Marimba FM
8. **ECLIPSE** (`108 BPM`, Si Menor) — Synthwave cinematográfico com metais FM e 303 em semicolcheias

## Compilar e testar

**Simulador WebAssembly e testes** (Node 22, Python 3 com Pillow, [WASI SDK 27](https://github.com/WebAssembly/wasi-sdk/releases)):

```sh
WASI_SDK=/caminho/wasi-sdk-27 node tools/build-preview.mjs
node --test tests/orbita.test.mjs
node tools/render-screens.mjs
```

O simulador sai em `build/preview/index.html` (página única com áudio 44.1 kHz, teclado QWERTY, roda do mouse nos encoders e suporte a **Web MIDI**).

**Firmware `.fwsc` no Linux** (Wine 32 bits, PowerShell 7 e toolchain JieLi 2.5.3):

```sh
FM1_PI32_TOOLCHAIN=/caminho/pi32 tools/build-firmware.sh
```

O arquivo sai em `build/Orbita-FM1.fwsc`.

## Origem e licença

Derivado do FM1 Open V14 (dezembro de 2026). O aplicativo segue a [GPLv3 com a exceção de ligação do SDK do FM1](LICENSE.md). O SDK binário e as bibliotecas de terceiros têm termos próprios em [THIRD_PARTY.md](THIRD_PARTY.md).

- **Novos / reescritos:** `app/orbita.h`, `app/presets.c`, `app/screen.c`, `preview/index.html`, `tools/build-preview.mjs`, `tools/build-firmware.sh`, `tools/render-screens.mjs`, `tests/orbita.test.mjs`, `art/`
- **Alterado:** `app/project.c` (não reabre sessão anterior ao ligar)

Projeto independente, sem vínculo com a M-VAVE.
