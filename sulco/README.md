# SULCO

Firmware para o **M-VAVE FM-1** que transforma o sintetizador em um **toca-discos & sebo de bolso** com motor DSP próprio de vinil, fita, freio físico de prato, *half-speed* real, reverso, disco riscado e chuva na janela — acompanhado pelo **Bento**, o gatinho caramelo DJ de apartamento chuvoso.

![SULCO animado: capa, tocando, freio de prato, Lado B e madrugada](art/sulco.gif)

![Telas do SULCO: capa, café na chuva, bossa nova, freio de prato, Lado B em 16 RPM e modo madrugada](art/telas.png)

Aperte **PLAY** para pousar a agulha no primeiro LP (*Ipanema 64*). Segure **ARP** para frear o prato com a mão, aperte **SEQ** para virar o disco (**Lado A ↔ Lado B**), **GLO** para trocar a rotação (**33 / 45 / 16 RPM Half-Speed / Reverso**) e **REC** para travar um **disco riscado**. Mesmo com o disco parado, a **chuva na janela** continua caindo.

> Passou em todos os testes do simulador WASM e verificações de integridade do SDK, mas ainda não rodou em um FM-1 físico. Faça um backup completo do aparelho antes de gravar.

## Motor DSP em Tempo Real (`app/sulco_dsp.c`)

Ligado direto em [`fm1_output_mix`](app/audio_output.c) antes do volume geral, rodando 100% em aritmética inteira (zero float, zero divisão no loop de amostra, 32 KiB de buffer circular estéreo):

- **Prato físico & Wow/Flutter:** duas modulações senoidais em ponto fixo (excentricidade de 33⅓ RPM + correia) lendo o buffer circular estéreo com interpolação linear.
- **Freio de prato (`ARP` segurar):** desaceleração física contínua até `0 RPM` (~0,65s) com queda real de afinação e velocidade, acelerando de volta ao soltar.
- **16 RPM Half-Speed & Reverso (`GLO`):** leitura granular com duas cabeças e *crossfade* triangular sem cliques — cai uma oitava inteira em tempo real (`0,5×`) ou gira a fita ao contrário (`-1,0×`).
- **Disco riscado (`REC`):** congela o sulco em um *locked groove* rítmico com estalo de agulha na costura do loop.
- **Vinil & Valvulado procedural:** chiado quente proporcional à velocidade real do prato, poeira aleatória, risco periódico sincronizado na volta do LP, saturação de válvula com 2º harmônico e 3 gabinetes (**Valvulado**, **Vitrola de Mala** e **Rádio AM**).
- **Chuva na janela procedural:** chuva abafada atrás do vidro + 4 vozes estéreo de pingos batendo na vidraça + trovão distante quando `K2` está alto (toca até com o disco parado).

## Os 8 Discos (Lado A e Lado B = 16 arranjos)

![Os 8 LPs do sebo do SULCO](art/discos.png)

| # | Disco | Estilo | BPM | Timbre Padrão | Selo |
| --- | --- | --- | --- | --- | --- |
| 1 | **IPANEMA 64** | Bossa Nova | 78 | Flauta | Coral |
| 2 | **CONSOLACAO** | Samba-Jazz | 92 | Rhodes | Âmbar |
| 3 | **TIM E BRASA** | Soul 70s | 96 | Órgão | Vinho |
| 4 | **SEBO 23H** | Lo-Fi SP | 74 | Rhodes | Turquesa |
| 5 | **BANDOLIM** | Choro Elétrico | 88 | Violão | Verde |
| 6 | **MARACANA 76** | Clube da Esquina / MPB | 84 | Flauta | Azul |
| 7 | **COSMOS DUB** | Dub Analógico | 76 | Órgão | Roxo |
| 8 | **ULTIMA FAIXA** | Bolero 3h | 68 | Rhodes | Cobre |

Todos os 6 motores reais do FM-1 tocam juntos em cada LP: **DX7 Lead** (4 timbres feitos à mão: *Rhodes*, *Violão Nylon*, *Flauta de Madeira*, *Órgão Valvulado*), **DX7 Acordes**, **Karplus-Strong Violão/Bandolim** com auto-pan, **TB-303 Baixo Redondo**, **YM2149 PSG Brilho** e **TR-808 Bateria Lo-Fi**.

## Controles

| Controle | Ação |
| --- | --- |
| **PLAY** | Solta / levanta a agulha no disco |
| **PRESETS / SELECT** | Troca de LP na caixa do sebo (1..8) |
| **SEQ** | Vira o disco (**Lado A ↔ Lado B**) |
| **GLO** | Rotação do prato: **33 RPM → 45 RPM → 16 RPM (Half-Speed) → Reverso** |
| **ARP (segurar)** | **Freio físico de prato** (Bento segura o disco!) |
| **REC** | **Disco riscado** (*locked groove* / stutter) |
| **EDIT** | Liga / desliga poeira e chiado do vinil |
| **FX** | Liga / desliga chuva na janela (céu limpo mostra lua crescente) |
| **SCL** | Caixa de som: **Valvulado → Vitrola de Mala → Rádio AM** |
| **ENV** | Dropa / volta a bateria 808 (modo DJ lo-fi) |
| **LFO** | Troca o timbre solista (*Rhodes / Violão / Flauta / Órgão*) |
| **SAVE** | **Modo Madrugada** (escurece a sala, Bento cochila e apaga os 41 LEDs) |
| **HOME** | Reseta o prato para 33 RPM limpo |
| **ALGORITHM** | Transpõe o disco (`-6` a `+6` semitons) |
| **K1** | Desgaste do vinil (*Wow & Flutter* + válvulas + poeira) |
| **K2** | Intensidade da chuva na janela |
| **K3** | Calor valvulado (filtro + reverb/eco de sala) |
| **K4** | Pitch fader do prato (`±12%`) |
| **Teclas brancas** | Notas da escala do disco atual |
| **Teclas pretas** | Acordes quentes da harmonia do LP |

## Arte Embarcada Zero-RAM (`app/art.c`)

A capa `240×240` (16 cores) e todas as **6 poses do Bento** (`112×112`, 15 cores + transparência: *curtindo, ouvindo, freio, virando LP, café e soneca*) ocupam **39,9 KiB em Flash** e **0 bytes de RAM**, decodificadas faixa a faixa diretamente no buffer DMA do display.

## Compilar e Testar

**Simulador Web & Testes** (Node 22, Python 3 + Pillow, [WASI SDK 27](https://github.com/WebAssembly/wasi-sdk/releases)):

```sh
python3 tools/build-art.py
WASI_SDK=/caminho/wasi-sdk-27 node tools/build-preview.mjs
node --test tests/sulco.test.mjs
```

O simulador autônomo sai em `build/preview/index.html`.

**Firmware para o FM-1 no Linux** (Wine 32-bit, PowerShell 7 e toolchain JieLi PI32 2.5.3):

```sh
FM1_PI32_TOOLCHAIN=/caminho/pi32 tools/build-firmware.sh
```

O arquivo gerado sai em `build/Sulco-FM1.fwsc`.

## Origem e Licença

Derivado do [FM1 Open V14](https://open.m-vave.com/fm1-workbench). O aplicativo segue a [GPLv3 com a exceção de ligação do SDK do FM1](LICENSE.md). O SDK binário e bibliotecas de terceiros seguem [THIRD_PARTY.md](THIRD_PARTY.md). Não abre nem sobrescreve projetos salvos no aparelho ao ligar.
