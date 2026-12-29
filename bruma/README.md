# Bruma

Firmware para o M-VAVE FM-1 que faz crianças dormirem: canções de ninar com vento, mata, cachoeira, sinos e ruído branco ao fundo, e um tempo para tudo ir se apagando.

![Bruma tocando flauta enquanto anoitece](art/bruma.gif)

![Telas: capa, tarde, crepúsculo, anoitecer e noite](art/telas.png)

Aperte **PLAY** e a primeira canção começa, com vento e pássaros. Aperte **REC** para escolher em quanto tempo dormir.

> Passou nos testes do simulador e nas verificações de compilação, mas ainda não rodou em um FM-1 de verdade. Faça um backup completo do aparelho antes de gravar.

## Controles

| Controle | O que faz |
| --- | --- |
| PLAY | Começa e para tudo: a canção e a natureza |
| REC | Hora de dormir: 15, 30, 45, 60, 90 minutos ou sem hora |
| EDIT | Ruído branco amaciado |
| FX | Vento, em rajadas |
| SCL | Mata: folhas e pássaros; à noite, grilos e uma coruja |
| ENV | Cachoeira |
| LFO | Sinos de vento, afinados com a canção |
| Segurar um desses cinco e girar um knob | Volume só daquele som |
| SELECT ou PRESETS | Troca a canção |
| ALGORITHM | Muda o tom, até 6 semitons para cada lado |
| K1 | Volume da música; em zero fica só a natureza |
| K2 | Volume da natureza |
| K3 | Ambiente: reverb e eco |
| K4 | Andamento, a partir de 60 BPM |
| GLO | Timbre da melodia: caixinha de música, flauta, kalimba ou pianinho |
| ARP | Inventa uma melodia nova sobre os mesmos acordes |
| HOME | Volta à melodia da canção |
| SEQ | Repete a mesma canção, em vez de uma após a outra |
| SAVE | Escurece a tela e apaga os LEDs; o som continua |
| OCT − e OCT + | Oitava das teclas |
| Teclas brancas | Notas da escala; os LEDs acompanham a melodia |
| Teclas pretas | Acordes de harpa |
| HOME + PLAY | Recomeça do zero |

Os sons da natureza também tocam sozinhos, sem apertar PLAY.

## Hora de dormir

Ao longo do tempo escolhido:

1. O céu passa da tarde ao crepúsculo e à noite. Os pássaros dão lugar aos grilos e à coruja.
2. A canção desacelera até 60 BPM.
3. Saem a melodia, o baixo e a harpa, nessa ordem. Ficam as cordas, cada vez mais baixas.
4. A natureza some por último, e o aparelho fica em silêncio com a tela escura.

Qualquer tecla acorda a Bruma. Sem hora marcada, anoitece em cerca de 12 minutos e o som segue até alguém parar. À noite, a tela escurece sozinha depois de 40 segundos sem uso.

Deixe o volume baixo e o aparelho longe do berço.

## Canções

| Canção | Timbre | Origem |
| --- | --- | --- |
| BRUMA | Flauta | Original |
| LUA DE PANO | Caixinha | Original |
| TREM NO CEU | Pianinho | Original |
| JARDIM ALTO | Kalimba | Original |
| BARQUINHO | Caixinha | Original |
| VAGA-LUMES | Flauta | Original |
| ACALANTO | Caixinha | Brahms, op. 49 n.º 4, domínio público |
| BRILHA | Caixinha | *Ah! vous dirai-je, maman*, domínio público |

Elas ficam em `app/presets.c`, com uma letra por colcheia.

## Os sons

Não há gravações: `app/nature.c` sintetiza tudo na hora, em aritmética inteira, dentro da interrupção de áudio. O vento é um filtro que passeia sobre ruído; os pássaros são senoides que deslizam, cada canto com altura, distância e lado diferentes; as gotas e os sinos nascem ao acaso. Por isso o fundo não tem um trecho que se repete.

## Gravar no aparelho

1. Faça um backup completo com o M-Flasher e guarde o arquivo. Exporte também projetos, vozes e amostras.
2. Grave `Bruma-FM1.fwsc` com o M-UPGRADE, com o aparelho sempre na energia.
3. Para voltar, grave o firmware original pelo mesmo caminho ou restaure o backup.

A Bruma não abre nem altera os projetos guardados no aparelho, e não guarda nada: ao ligar, tudo volta ao começo.

## Compilar

**Simulador e testes** (Node 22, Python 3 com Pillow e NumPy, [WASI SDK 27](https://github.com/WebAssembly/wasi-sdk/releases)):

```sh
python3 tools/build-art.py
WASI_SDK=/caminho/wasi-sdk-27 node tools/build-preview.mjs
node --test tests/*.test.mjs
```

O simulador sai em `build/preview/index.html`, uma página única que abre direto no navegador.

**Firmware no Linux** (Wine de 32 bits, PowerShell 7 e o [toolchain JieLi 2.5.3](https://jl-update.oss-cn-shenzhen.aliyuncs.com/2.5.3.exe), extraído com `innoextract`):

```sh
FM1_PI32_TOOLCHAIN=/caminho/pi32 tools/build-firmware.sh
```

O arquivo sai em `build/Bruma-FM1.fwsc`.

**Dedicatória (opcional):** com uma imagem de letra escura em fundo claro, de até 232×32 pixels, a abertura ganha uma assinatura e o fim da noite diz boa noite pelo nome. A imagem e o arquivo gerado ficam fora do git.

```sh
python3 tools/build-dedication.py NOME art/dedicatoria.png
```

## Origem e licença

Derivado do [FM1 Open V14](https://open.m-vave.com/fm1-workbench), em dezembro de 2026, a partir do pacote [Neblina](../neblina/). O aplicativo segue a [GPLv3 com a exceção de ligação do SDK do FM1](LICENSE.md). O SDK binário e as bibliotecas de terceiros têm termos próprios, em [THIRD_PARTY.md](THIRD_PARTY.md).

- **Reescritos:** `app/screen.c`, `app/presets.c`, `app/fm_factory.c` (os quatro timbres da Bruma no lugar dos 128 programas DX7)
- **Alterados:** `app/project.c`, para não reabrir a última sessão ao ligar; `app/audio_output.c`, para somar a natureza
- **Novos:** `app/bruma.h`, `app/nature.c`, `app/nature.h`, `app/art.c`, `app/art.h`, `app/art.inc`, `art/`, `preview/`, `tests/`, `tools/build-art.py`, `tools/build-dedication.py`, `tools/build-preview.mjs`, `tools/build-firmware.sh`

Projeto independente, sem vínculo com a M-VAVE.
