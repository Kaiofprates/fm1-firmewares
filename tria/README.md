# TRIA

Firmware microtonal **24-TET** de estética **Dadá Pitago-Cubista** para o **M-VAVE FM-1** — inspirado na física de braço duplo em quartos de tom, loops em fases, agrupamentos ímpares e identidade visual de **bolas preto e branco e triângulos** de *Angine de Poitrine*.

![Capa animada do TRIA](art/capa.gif)

![TRIA rodando em tempo real: triângulos com G, transferidor 24-TET girando, bolas P&B e inversão ocre no +50c](art/tria.gif)

![Telas do TRIA: capa oficial 240x240, PIRÂMIDE (24-TET), traste +50c invertido e BOLINHAS (HIJAZ24)](art/telas.png)

![Mais rituais e modos: ANGINA (REC), SAGUENAY (FASE 2), MÁSCARA (PELOG) e VÉRTICE (VIRADA)](art/rituais.png)

> **Ainda não foi testado em um FM-1 de verdade.** Ele compila com `-Wall -Wextra -Werror`, usa os recursos nativos de microafinação em duas camadas do SDK Open V14 (`groove_tuning_apply`, `GROOVE_STEP_ALT` e `groove_tuning_alt_hold`) e passa em todos os testes de áudio e controle no simulador. Faça um backup completo do aparelho antes de gravar.

## Destaques microtonais e visuais

- **Quarto de tom real (`24-TET`) no sequenciador e nas teclas**: os riffs da Guitarra 24-TET (`GROOVE_PLUCK`) e do Contra-Canto (`GROOVE_DX7`) marcam notas de quarto de tom direto no bit `GROOVE_STEP_ALT` (`+50 cents`), enquanto o Baixo Duplo (`GROOVE_303` com overdrive RAT) mantém tônica e quinta limpas nos graves.
- **Traste `+50c` ao vivo (`GLO`)**: segure **GLO** enquanto toca ou grava para deslocar as notas em `+50 cents` (`groove_tuning_alt_hold`) e **inverter instantaneamente a polaridade preto ↔ branco** da tela e o triângulo central!
- **Profundidade microtonal contínua (`K1 MICRO 0%..100%`)**: gire `K1` para morphar em tempo real de `12-TET` ocidental padrão (`0%`) até microtonalidade plena (`100%`) sem parar o loop.
- **Estética de bolas P&B + Triângulos**: malha hexagonal de bolinhas, triângulo equilátero com vértices pulsantes, passos orbitando as 3 arestas, anéis duplos nos passos `+50c` e régua de trastes `24-TET` em tempo real.

## Controles

| Controle | O que faz |
| --- | --- |
| **PLAY** | Toca e para (`HOME + PLAY` reinicia do passo 0) |
| **SELECT** | Troca entre os 8 Rituais microtonais |
| **ALGORITHM** | Transpõe o tom (±6 semitons) |
| **GLO (segurar)** | **Traste `+50c` ao vivo** (`groove_tuning_alt_hold`) + inversão de polaridade P&B |
| **SAVE** | Empilha as **3 Fases** do looper: `FASE 1` (Baixo + Bateria) → `FASE 2` (+ Guitarra 24 + PSG) → `FASE 3` (Tria completa) |
| **SEQ** | Alterna a página de `K1–K4`: **MICRO**, **FASE** ou **ECO** |
| **K1–K4 (MICRO)** | Profundidade Microtonal (`0..100%`), Brilho da Corda, Drive RAT do Baixo e BPM (`70..170`) |
| **K1–K4 (FASE)** | Densidade (`0/8..8/8`), Polimetria (`64/64`, `48/32`, `48/16`), Swing (`0..50%`) e Voz FM (`TRIA FM / FERRO / SINO 24 / ORGAO`) |
| **K1–K4 (ECO)** | Reverb, Eco sincronizado (`1/32T..1/4`), Feedback e **Sistema Microtonal** (`24-TET`, `BAYATI`, `HIJAZ24`, `PELOG`, `19-TET`, `BOHLEN`) |
| **REC** | **Grava overdub 24-TET ao vivo** na Guitarra (captura também o `+50c` quando `GLO` está pressionado!) |
| **HOME** | Desfaz (`Undo`) a gravação; sem undo, inverte a polaridade P&B manualmente (ou volta ao riff original se mutado) |
| **ARP** | Toque rápido liga/desliga arpejador 24-TET; **segurar** dispara **virada métrica** em grupos de 3 + inversão visual |
| **EDIT, FX, SCL, ENV, LFO** | Liga/desliga Guitarra 24, Contra-Canto FM, Baixo RAT, Blocos 24 e Bateria (`HOME + ENV` ou `OCT− + OCT+` alterna Chip PSG) |
| **OCT − / OCT +** | Oitava das teclas (`−2..+2`) |
| **Teclas brancas / pretas** | Brancas tocam Guitarra 24-TET; pretas disparam blocos harmônicos microtonais |

## Rituais (8 mantras microtonais)

1. **PIRÂMIDE** (`124 BPM`, `7+7+2`, `24-TET`) — Math-rock microtonal com terças neutras `350c` e traste `+50c`
2. **BOLINHAS** (`132 BPM`, `5+5+6`, `HIJAZ24`) — Staccato em polaridade branca com bolinhas pretas
3. **ANGINA** (`138 BPM`, `3+3+3+3+4`, `24-TET`) — Urgência cardíaca com baixo RAT e caixa seca
4. **SAGUENAY** (`112 BPM`, `5+7+4`, `BAYATI`) — Mantra hipnótico com segundas meio-bemol
5. **CUBISMO** (`126 BPM`, `7+5+4`, `19-TET`) — Contraponto polimétrico 48×64 em 19-TET
6. **MÁSCARA** (`118 BPM`, `9+7`, `PELOG`) — Transe alienígena em intervalos assimétricos de gamelão
7. **RITUAL** (`106 BPM`, `6+6+4`, `BAYATI`) — Stoner microtonal grave e pesado
8. **VÉRTICE** (`142 BPM`, `5+3+5+3`, `BOHLEN`) — Finale dadaísta em escala Bohlen-Pierce

## Compilar e testar

**Simulador WebAssembly e testes** (Node 22, Python 3 com Pillow, [WASI SDK 27](https://github.com/WebAssembly/wasi-sdk/releases)):

```sh
python3 tools/build-art.py
WASI_SDK=/caminho/wasi-sdk-27 node tools/build-preview.mjs
node --test tests/tria.test.mjs
node tools/render-screens.mjs
```

O simulador sai em `build/preview/index.html` (com tecla `Shift` mapeada para segurar o traste `+50c` ao vivo, teclado QWERTY e **Web MIDI**).

**Firmware `.fwsc` no Linux** (Wine 32 bits, PowerShell 7 e toolchain JieLi 2.5.3):

```sh
FM1_PI32_TOOLCHAIN=/caminho/pi32 tools/build-firmware.sh
```

O arquivo sai em `build/Tria-FM1.fwsc`.

## Origem e licença

Derivado do FM1 Open V14 (dezembro de 2026). O aplicativo segue a [GPLv3 com a exceção de ligação do SDK do FM1](LICENSE.md). O SDK binário e as bibliotecas de terceiros têm termos próprios em [THIRD_PARTY.md](THIRD_PARTY.md).

Projeto independente, sem vínculo com a M-VAVE.
