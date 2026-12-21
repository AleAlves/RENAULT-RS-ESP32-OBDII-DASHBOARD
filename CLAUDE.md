# Handover: gravar e testar o painel a partir de um Mac

Este arquivo é para o Claude que vai abrir este repositório num Mac, levado até o carro. Leia tudo antes de agir.

**Responda em português do Brasil.** O dono do projeto escreve de forma informal e direta e não quer ter que voltar à garagem por falta de preparo. Seja objetivo e diga com clareza o que foi e o que não foi testado.

## O que é

Painel OBD-II para um Renault Sandero RS 2.0 (F4R): placa **ESP32-2432S028** (tela 320x240 ST7789, toque resistivo) lendo um **ELM327 Bluetooth clássico** (`OBDII`, ELM327 v1.5, carro em CAN 11/500). Visão geral no `README.md`; histórico e decisões em `docs/HANDOVER.md`.

## Estado em 2026-12-21

**Na placa** (gravado pelo Windows) está a versão com o ponto de toque, **sem** as sondas e **sem** a tela de falhas. Ela **conectou no carro e leu dados** (tela 3: água, óleo, bateria, combustível conferindo com o marcador).

**Neste repositório** há mudanças que **compilam mas nunca rodaram na placa**:

1. **Sondas lambda.** O PID `24` deste carro é um valor fixo (`80 00 00 00`). A tela 3 passou a mostrar **SONDA PRÉ V** (PID `14`, no lugar do LAMBDA) e **SONDA PÓS V** (PID `15`, no lugar da temperatura ambiente).
2. **Tela de falhas** (`diag.h`, tela `DIAG`): ajustes → **FALHAS**. O interpretador foi testado no PC (`tests/test_diag.cpp`); a tela nunca foi vista.
3. **`paintText` limitado à largura da tela** (proteção contra texto comprido).

Versão anterior para voltar, se a nova falhar: o commit `76c3ae5` (`git checkout 76c3ae5 -- firmware`, compilar e gravar; depois `git checkout main -- firmware`).

## Parte 1 — em casa, COM internet (antes de ir ao carro)

Instalar e compilar em casa: o download do núcleo do ESP32 é grande. Peça autorização antes de instalar.

```bash
brew install arduino-cli git
arduino-cli config init          # se já existir a configuração, ignore o erro
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@2.0.17
arduino-cli lib install LovyanGFX@1.2.19
```

Na pasta do repositório:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=huge_app firmware/painel
clang++ -std=c++17 tests/test_diag.cpp -o /tmp/test_diag && /tmp/test_diag
```

Esperado: cerca de 1,27 MB (40 %) e `tudo certo`.

Use a versão **2.0.17** do núcleo. A 3.x muda a API do Bluetooth. Em Mac com Apple Silicon, se aparecer `bad CPU type in executable`, falta o Rosetta: `softwareupdate --install-rosetta`. Se faltar `python3`, instale as ferramentas de linha de comando (`xcode-select --install`).

**Teste a placa em casa se der** (ver a porta abaixo): grave e confira se a tela acende. Sem o carro ela mostra "sem sinal" (há um adaptador salvo). Ligando a placa **com um dedo na tela** entra a demonstração, onde dá para ver a tela 3 e a tela de FALHAS (3 códigos de mentira).

## Parte 2 — a porta da placa

Ligue a placa com um cabo USB **de dados**.

```bash
arduino-cli board list
ls /dev/cu.*
```

A porta é algo como `/dev/cu.usbserial-XXXX` ou `/dev/cu.wchusbserialXXXX` (chip CH340). Se nada aparecer: troque o cabo; se continuar, instale o driver CH34x para macOS do fabricante (WCH). Se houver mais de uma porta, desplugue a placa e veja qual some. Não grave em nada que não seja a placa.

## Parte 3 — no carro

Pergunte antes de gravar. Depois:

```bash
arduino-cli compile --upload -p /dev/cu.PORTA --fqbn esp32:esp32:esp32:PartitionScheme=huge_app firmware/painel
```

- Funciona sem internet, se a parte 1 foi feita. O Claude em si precisa de internet: use o roteador do celular.
- Gravar **não apaga** o adaptador salvo nem os ajustes. **Não** use `erase_flash`/`--erase`, que apagaria o pareamento.
- O celular não pode estar conectado ao adaptador: ele aceita uma conexão só.

Serial, para acompanhar (a placa pode reiniciar ao abrir):

```bash
arduino-cli monitor -p /dev/cu.PORTA -c baudrate=115200
```

As linhas `BT:` só aparecem na busca e na conexão. Depois de conectada a placa fica quieta, e isso é normal.

## Parte 4 — o que conferir no carro

Motor ligado; o ideal é quente (água perto de 90 °C).

| Conferir | Esperado |
|---|---|
| Conexão | dados aparecem; canto de baixo à direita fica limpo |
| Toque | ponto no lugar do dedo; nos menus some ao soltar e a tela volta idêntica |
| Tela 3, SONDA PRÉ V | pula entre ~0,1 e ~0,9 V com o motor quente (frio pode ficar em 1,28) |
| Tela 3, SONDA PÓS V | quase parada |
| Ajustes → FALHAS | "lendo o carro..." e depois a luz de injeção, os km e os códigos (ou "nenhum código de falha") |
| Botões dos ajustes | FALHAS e REGISTRO (meia altura) acertam no toque |
| Ajustes → REGISTRO | linha `carro ligado: CAN 11/500`; após ler falhas, `falhas: ...` ou `diagnóstico: sem códigos` |
| Correção longa | estava em +12 % (curta entre -26 e +2): anotar os valores com o motor quente, parado e rodando |
| Marcha | confere com a marcha engatada, rodando |

Se a tela de falhas disser "o carro não respondeu", anote: isso **não** é "sem falhas".

Se algo der errado, peça uma foto da tela e do REGISTRO e guarde a saída da serial. Anote o que viu em `docs/relatos/AAAA-MM-DD.md` e pergunte antes de fazer commit e push, para a sessão do Windows enxergar.

## Regras

- O painel **só lê** o carro. Não adicione apagar códigos (modo 04) nem escrita na central.
- O repositório é público: nada de dados pessoais.
- Onde as coisas estão: `firmware/painel/painel.ino` (Bluetooth, sessão OBD, toque), `screens.h` (telas), `obd.h` e `diag.h` (interpretação, C++ puro), `lang.h` (textos PT/EN/FR; a fonte não tem `è î ù`), `config.h` (limites).
- Cada linha do REGISTRO tem 35 bytes; acentos ocupam 2.
