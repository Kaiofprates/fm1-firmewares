# Neblina

Firmware para o M-VAVE FM-1 com um único propósito: tocar melodias de dream pop lento. Guitarra com muito reverb, baixo redondo, bateria discreta e uma névoa de acordes por trás.

![Neblina tocando o FM-1](art/capa.gif)

![Telas: capa, espera, abertura e parte A](art/telas.png)

Aperte **PLAY** e ele toca. São oito músicas originais, cada uma com abertura, partes A e B e um trecho suspenso. As teclas tocam por cima, sempre na escala da música.

> O tocador já roda em um FM-1 de verdade. Os acordes gravados, a parte mais nova, passaram só nos testes do simulador. Faça um backup completo do aparelho antes de gravar.

## Controles

| Controle | O que faz |
| --- | --- |
| PLAY | Toca e para |
| SELECT ou PRESETS | Troca a música |
| ALGORITHM | Muda o tom, até 6 semitons para cada lado |
| K1 para a direita, ou ARP | Inventa uma melodia nova sobre os mesmos acordes |
| K1 para a esquerda, ou HOME | Volta à melodia escrita |
| K2 | Timbre da melodia |
| K3 | Neblina: quantidade de reverb e eco |
| K4 | Andamento, a partir de 60 BPM |
| EDIT, FX, SCL, ENV, LFO | Liga e desliga melodia, guitarra, névoa, baixo e bateria |
| SEQ | Noite inteira: uma música após a outra |
| OCT − e OCT + | Oitava das teclas |
| Teclas brancas | Notas da escala; os LEDs acompanham a melodia |
| Teclas pretas | Acordes dedilhados |
| REC | Inicia, pausa e continua o pomodoro; segurar cancela |
| GLO | Liga e desliga os seus acordes nas teclas brancas |
| SAVE | Monta e grava acordes |
| GLO + SAVE, por 3 segundos | Apaga todos os acordes gravados |
| HOME + PLAY | Recomeça do zero, sem apagar os acordes |

## Seus acordes

![Montar um acorde, gravar, tocar sobre a banda e junto do pomodoro](art/acordes.png)

São 208 lugares: 13 bancos de 16 acordes, um por tecla branca. A cifra é reconhecida sozinha; quando não há nome, aparece o baixo com um asterisco.

**Gravar**

1. Aperte **SAVE**. A primeira posição vazia fica marcada.
2. Toque o acorde, com até 8 notas, segurando ou soltando. OCT − e OCT + mudam a oitava.
3. Aperte **SAVE** de novo. O acorde é gravado e a marca avança.

**Tocar:** aperte **GLO** e use as teclas brancas. As que têm acorde ficam acesas. As pretas continuam com os acordes da música.

- **PRESETS** troca o banco. **ALGORITHM** move a marca enquanto você monta; gravar por cima substitui.
- **Apagar:** com a posição marcada e nenhum acorde montado, segure SAVE por 1,5 segundo.
- **Apagar todos:** segure GLO e SAVE juntos por 3 segundos. Soltar antes desiste. Não dá para desfazer.
- **Sair:** SAVE sem acorde, ou GLO, volta a tocar. GLO de novo volta às teclas da música.
- **Som:** K2 escolhe o timbre. Os acordes soam como foram gravados, sem seguir a mudança de tom.

Espere dois segundos depois do último SAVE antes de desligar: é quando os acordes vão para a memória.

Os bancos começam vazios. Acordes gravados com o Garoa não aparecem aqui e são substituídos na primeira vez que você gravar; para guardá-los, faça um backup antes.

## Pomodoro

![Pomodoro: tempos, foco, pausa e pausa longa](art/pomodoro.png)

Quatro focos de 25 minutos separados por pausas de 5, e uma pausa longa de 15 no fim. Depois recomeça sozinho.

- **Foco:** a banda toca uma música após a outra.
- **Pausa:** fica só a névoa de acordes, e a Neblina sonha. Na pausa longa, ela some.
- **Aviso:** um arpejo agudo no tom da música sobe para o foco e desce para a pausa.
- **Tempos:** com REC apertado, K1 muda o foco (5 a 90 minutos), K2 a pausa (1 a 30) e K3 a pausa longa (5 a 60).
- **Em silêncio:** PLAY para a música, mas o tempo continua e o aviso ainda toca.

A contagem e os tempos escolhidos se perdem ao desligar.

## Músicas

NEBLINA (72 BPM), TARDE AZUL (78), 3H15 (66), CINEMA VAZIO (62), NEON E CHUVA (84), LUZ ACESA (70), DOMINGO 23H (68) e CARTA ANTIGA (76).

Elas ficam em `app/presets.c`, com uma letra por colcheia e um acorde por compasso.

## A personagem

| Quadro | Quando aparece |
| --- | --- |
| Acordando | Logo depois da capa |
| Respirando, dois quadros | Parada, à espera |
| Tocando | Ao apertar uma tecla e na parte A |
| Sonhando | Na abertura, na parte B, no trecho suspenso e na pausa do pomodoro |
| Sumindo | Depois de 40 segundos sem uso e na pausa longa |

## Gravar no aparelho

1. Faça um backup completo com o M-Flasher e guarde o arquivo. Exporte também projetos, vozes e amostras.
2. Grave `Neblina-FM1.fwsc` com o M-UPGRADE, com o aparelho sempre na energia.
3. Para voltar, grave o firmware original pelo mesmo caminho ou restaure o backup.

A Neblina não abre nem altera os projetos guardados no aparelho. Só os seus acordes são salvos; o resto volta ao começo ao ligar.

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

O arquivo sai em `build/Neblina-FM1.fwsc`.

**Firmware no Windows** (não testado neste pacote):

```powershell
./sdk/Build.ps1 -FirmwareOnly -Toolchain 'C:\JL\pi32'
```

O arquivo sai em `build/dx7/generated/FM1_OFFICIAL_OPEN.fwsc`.

## Origem e licença

Derivado do [FM1 Open V14](https://open.m-vave.com/fm1-workbench), em dezembro de 2026. O aplicativo segue a [GPLv3 com a exceção de ligação do SDK do FM1](LICENSE.md). O SDK binário e as bibliotecas de terceiros têm termos próprios, em [THIRD_PARTY.md](THIRD_PARTY.md).

- **Reescritos:** `app/screen.c`, `app/presets.c`
- **Alterado:** `app/project.c`, para não reabrir a última sessão ao ligar e para guardar os acordes
- **Novos:** `app/neblina.h`, `app/art.c`, `app/art.h`, `app/art.inc`, `art/`, `preview/`, `tests/`, `tools/build-art.py`, `tools/build-preview.mjs`, `tools/build-firmware.sh`
- **Retirados:** os testes e o README em chinês do original

Projeto independente, sem vínculo com a M-VAVE.
