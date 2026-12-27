# Brasa

Firmware de **Sertão Lo-Fi, Baião, Xote, Coco, Maracatu e Dub Nordestino** para o **M-VAVE FM-1**.

Aperte **PLAY** e os **cinco motores de síntese do FM-1** montam um conjunto de fogueira no Sertão: **Sanfona / Rabeca / Pífano / Viola FM** (`DX7`), **Viola Caipira** (`Karplus-Strong`), **Baixo de Sanfona / Sub Dub** (`TB-303` suave), **Fole harmônico** (`DX7`), **Triângulo de Ferro metálico** (`YM2149 PSG`) e **Zabumba, Bacalhau, Pandeiro e Alfaia** (`TR-808`) — acompanhados por um **mascote cangaceiro animado em cores reais RGB565** que balança na zabumba e muda de expressão conforme a música.

![Mascote cangaceiro do Brasa](art/capa.gif)

![Brasa rodando no FM-1 em tempo real](art/brasa.gif)

![Telas do Brasa: capa 240x240, ASA E BRASA (olhos abertos), XOTE DA LUA (curtindo de olhos fechados) e MANDACARU (DUB + RABECA)](art/telas.png)

![Mais noites no Sertão: SERESTA 3H (sonhando), CARUARU (REC), SOL DO MEIO (Parte B) e CANGAÇO DUB (Virada de Zabumba)](art/noites.png)

> **Ainda não foi testado em um FM-1 de verdade.** Ele compila com `-Wall -Wextra -Werror`, decodifica toda a arte colorida direto da Flash (**0 bytes de RAM heap**) e passa em todos os testes de áudio e controle no simulador. Faça um backup completo do aparelho antes de gravar.

## Controles

| Controle | O que faz |
| --- | --- |
| **PLAY** | Toca e para (`HOME + PLAY` recomeça do passo 0) |
| **SELECT** | Troca entre as 8 Noites no Sertão |
| **ALGORITHM** | Transpõe o tom (±6 semitons) |
| **SEQ** | Alterna a página de `K1–K4`: **SERTÃO** ou **DUB** |
| **K1–K4 (SERTÃO)** | Voz FM (`SANFONA / RABECA / PIFANO / VIOLA FM`), Balanço/Swing (`0..50%`), Calor/Reverb (`0..100%`) e BPM (`64..150`) |
| **K1–K4 (DUB)** | Eco sincronizado (`1/32T..1/4`), Repete/Feedback (`0..100%`), Corte do Baixo (`303`) e Brilho da Viola (`Pluck`) |
| **REC** | **Gravação overdub ao vivo** na Sanfona/Solo com as teclas brancas |
| **HOME** | Desfaz (`Undo`) a gravação; sem undo, inventa um **Repente novo** ou volta à melodia escrita |
| **SAVE** | Alterna **Parte A / Parte B** (sincronizada na virada do ciclo) |
| **GLO** | Alterna a afinação real via `groove_tuning_apply`: **FITA** (calor analógico), **VIOLA** (terças justas), **RABECA** (inflexão nordestina na `#4` e `b7`) e **12-TET** |
| **ARP** | Toque rápido liga/desliga arpejador; **segurar** dispara **Virada de Zabumba e Bacalhau** |
| **EDIT, FX, SCL, ENV, LFO** | Liga e desliga Sanfona, Viola, Baixo, Triângulo e Zabumba (`HOME + ENV` ou `OCT− + OCT+` alterna Fole) |
| **OCT − / OCT +** | Oitava das teclas (`−2..+2`) |
| **Teclas brancas / pretas** | Brancas tocam solo no **Modo Nordestino** (`Lídio b7` / `Mixolídio`); pretas dedilham acordes na Viola Caipira |

## As 8 Noites no Sertão

1. **ASA E BRASA** (`94 BPM`, Ré Lídio b7) — Baião Lo-Fi quente no Modo Nordestino
2. **XOTE DA LUA** (`88 BPM`, Sol Mixolídio) — Xote lento de fogueira com sanfona doce
3. **MANDACARU** (`102 BPM`, Lá Lídio b7) — Baião Dub espacial com rabeca e eco de fita
4. **SERESTA 3H** (`78 BPM`, Mi Menor) — Seresta sertaneja lo-fi de madrugada com viola
5. **CARUARU** (`112 BPM`, Dó Mixolídio) — Banda de Pífanos e Coco sincopado com palmas
6. **SOL DO MEIO** (`98 BPM`, Fá Dórico) — Maracatu Dub com alfaias e agogô
7. **POEIRA FINA** (`84 BPM`, Mi♭ Maior) — Toada lo-fi de estrada de terra
8. **CANGAÇO DUB** (`108 BPM`, Si Lídio b7) — Forró-Dub psicodélico com baixo profundo

## O Mascote Cangaceiro (3 expressões coloridas em RGB565)

- **Olhos abertos felizes**: tocando teclas, na Parte A e nas viradas de Zabumba
- **Olhos fechados curtindo no embalo**: no balanço do baião/xote e nos refrões
- **Olhos semicerrados sonhando**: parado à espera, olhando o céu do sertão

## Compilar e testar

**Arte, Simulador WebAssembly e testes** (Node 22, Python 3 com Pillow, [WASI SDK 27](https://github.com/WebAssembly/wasi-sdk/releases)):

```sh
python3 tools/build-art.py
WASI_SDK=/caminho/wasi-sdk-27 node tools/build-preview.mjs
node --test tests/brasa.test.mjs
node tools/render-screens.mjs
```

O simulador sai em `build/preview/index.html` (com áudio 44.1 kHz, teclado QWERTY, roda do mouse nos encoders e **Web MIDI**).

**Firmware `.fwsc` no Linux** (Wine 32 bits, PowerShell 7 e toolchain JieLi 2.5.3):

```sh
FM1_PI32_TOOLCHAIN=/caminho/pi32 tools/build-firmware.sh
```

O arquivo sai em `build/Brasa-FM1.fwsc`.

## Origem e licença

Derivado do FM1 Open V14 (dezembro de 2026). O aplicativo segue a [GPLv3 com a exceção de ligação do SDK do FM1](LICENSE.md). O SDK binário e as bibliotecas de terceiros têm termos próprios em [THIRD_PARTY.md](THIRD_PARTY.md).

Projeto independente, sem vínculo com a M-VAVE.
