# Renault Sandero RS — painel OBD-II com ESP32

Um painel de bordo extra para o **Renault Sandero RS 2.0 (F4R, 6 marchas)**: uma placa **ESP32-2432S028** ("Cheap Yellow Display", tela de 2,8" com toque) lê o carro por um adaptador **ELM327 Bluetooth** e mostra giro, marcha, temperaturas, bateria e combustível, com avisos em símbolos.

> **Estado do projeto (dezembro de 2026):** o firmware compila e roda na placa, e as telas, os avisos, os idiomas e o pareamento foram feitos e gravados. **O teste dentro do carro ainda não foi concluído** (a primeira tentativa não conectou, o que motivou o pareamento atual). Trate tudo que depende do carro (conexão, marchas, avisos) como **não validado na prática**. O projeto é pessoal, em português, e vem sem garantia.

<p align="center">
  <img src="docs/img/tela1-logger.png" width="32%" alt="Tela 1: logger">
  <img src="docs/img/tela2-barras.png" width="32%" alt="Tela 2: barras">
  <img src="docs/img/tela3-todos-os-dados.png" width="32%" alt="Tela 3: todos os dados">
</p>

> **Sobre as imagens:** são capturas do que o próprio firmware desenha (320x240, ampliadas 2x), tiradas da placa em **modo demonstração**, com dados fictícios. No LCD real as cores aparecem mais claras por causa do backlight, e a lista de pareamento mostra aparelhos de exemplo. Não são fotos da placa no carro.

## O que ele faz

- **Lê só o que importa, só leitura.** Fala com o carro por comandos AT e pelo modo 01 do OBD-II (dados em tempo real). Não apaga códigos nem escreve na central.
- **Três telas de dados** (toque curto troca de tela; a tela escolhida é lembrada ao ligar) e uma tela de ajustes (toque longo de 1,5 s).
- **Marcha calculada** a partir de rotação e velocidade, já com a tabela de fábrica do RS 2.0. A calibração no carro é só um ajuste fino opcional.
- **Avisos em símbolos, sem texto, monocromático**: cada símbolo tem lugar fixo na tela e fica aceso ou apagado (nada pisca, exceto o quadro da marcha no corte).
- **Três idiomas**: português, inglês e francês, trocados nos ajustes.
- **Pareamento pela própria placa**: ela procura os aparelhos Bluetooth, lista, você escolhe o adaptador e digita a senha num teclado numérico na tela. Não precisa de celular.
- **Registro (log) na tela** com o que aconteceu na ligação ao carro, útil para diagnosticar sem notebook.
- **Brilho** manual ou automático (sensor de luz da placa), com resposta instantânea.

## As telas

| Tela 1 — normal | Tela 1 — avisos (água, bateria e tanque) |
|---|---|
| ![Tela 1](docs/img/tela1-logger.png) | ![Tela 1 com avisos](docs/img/tela1-avisos.png) |

| Tela 2 — normal | Tela 2 — avisos |
|---|---|
| ![Tela 2](docs/img/tela2-barras.png) | ![Tela 2 com avisos](docs/img/tela2-avisos.png) |

| Tela 3 — todos os dados | Ajustes |
|---|---|
| ![Tela 3](docs/img/tela3-todos-os-dados.png) | ![Ajustes](docs/img/ajustes.png) |

| Pareamento — lista | Pareamento — senha |
|---|---|
| ![Lista](docs/img/pareamento-lista.png) | ![Teclado](docs/img/pareamento-senha.png) |

| Registro |
|---|
| ![Registro](docs/img/registro.png) |

Resumo de cada uma:

| Tela | O que mostra |
|---|---|
| **1 — logger** | Conta-giros em arco com a faixa de troca, marcha em dígitos grandes, água, óleo, bateria e combustível, e uma faixa fixa de 5 símbolos de aviso. |
| **2 — barras** | Barras de água, óleo, bateria e tanque, a marcha num quadro (que pisca perto do corte) e os símbolos de aviso em grade 2x2. |
| **3 — tudo** | Doze valores: água, óleo, admissão, ambiente, bateria, combustível, carga, avanço, lambda, correções de combustível curta e longa, e tempo de motor ligado. |
| **Ajustes** | Brilho (manual/auto), fundo (apagado ou iluminado, com escolha de cor), idioma, calibrar marchas, Bluetooth (refazer pareamento), registro e sair. |
| **Pareamento** | Lista dos aparelhos Bluetooth achados (os que parecem adaptador primeiro) e teclado numérico para a senha. |
| **Registro** | As últimas 24 ocorrências da ligação, guardadas na flash. |

O canto de baixo à direita mostra o estado da ligação (conectando, sem sinal, sem resposta, sem ignição, ligação caiu, sem adaptador, demonstração).

### Avisos

Os limites ficam em [`firmware/painel/config.h`](firmware/painel/config.h). Valores atuais:

| Símbolo | Acende quando |
|---|---|
| Conta-giros (corte) | rotação ≥ 5500 rpm (o quadro da marcha na tela 2 pisca) |
| Termômetro | água ≥ 105 °C |
| Almotolia | óleo ≥ 130 °C |
| Bateria | tensão < 12,2 V ou > 15,2 V, com o motor ligado |
| Bomba de combustível | tanque < 10 % |

O corte de giro real do F4R não foi confirmado (a ficha dá rotação máxima por volta de 6500 rpm); 5500 é a escolha do dono do carro.

### Modo demonstração

Ligue a placa **com um dedo na tela** para entrar no modo demonstração: dados fictícios que passam por cenários (normal, tanque baixo, água+bateria+tanque, óleo+bateria alta) a cada 8 s, com o giro subindo até 7000. Serve para ver as telas e os avisos sem o carro.

## Hardware

| Peça | Detalhe |
|---|---|
| Placa | ESP32-2432S028R (tela 320x240 ST7789 ou ILI9341, toque resistivo XPT2046, sensor de luz no GPIO34). A versão com toque capacitivo (S028C) não está configurada. |
| Adaptador | ELM327 Bluetooth **clássico** (SPP). Adaptadores só BLE não funcionam com este firmware. |
| Alimentação | USB-C da placa (5 V do carro). |

Alguns lotes da placa usam outro controlador de tela, e o toque precisa de calibração própria: veja `PANEL_ST7789`, `INVERT_COLORS` e `TOUCH_CAL` em `config.h`.

## Como compilar e gravar

Requisitos: **arduino-cli** (ou a Arduino IDE), núcleo **esp32:esp32 2.0.17** e a biblioteca **LovyanGFX 1.2.x**.

```powershell
arduino-cli core install esp32:esp32@2.0.17
arduino-cli lib install LovyanGFX
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=huge_app firmware/painel
arduino-cli upload -p COM6 --fqbn esp32:esp32:esp32:PartitionScheme=huge_app firmware/painel
```

Troque `COM6` pela porta da sua placa. O esquema de partição `huge_app` é necessário (o firmware tem cerca de 1,2 MB).

## Primeiro uso: parear o adaptador

1. Ligue o adaptador na tomada OBD do carro, com a ignição ou o acessório ligado, e **desligue-o do celular** (ele só aceita uma conexão por vez).
2. Ligue a placa. Sem adaptador guardado, ela abre sozinha a tela de pareamento e começa a buscar (uns 10 s). Se não achar nada, busca de novo sozinha; o botão **BUSCAR** repete.
3. Toque no adaptador (nomes com OBD, ELM, VLINK, SCAN ou VGATE aparecem primeiro).
4. Digite a senha (normalmente 1234 ou 0000; vazia vale 1234) e toque em **OK**.
5. Ao conectar, a placa guarda endereço, senha e nome na flash e volta aos dados. Nas próximas vezes conecta direto.

Para trocar de adaptador: **Ajustes → BLUETOOTH → REFAZER** (apaga o adaptador guardado e reinicia a placa).

A placa se esconde de outros aparelhos (não aparece no Bluetooth do celular): ela é quem procura o adaptador. A conexão segue a mesma ordem do app de diagnóstico Android deste repositório: primeiro a conexão segura (com senha) e, se falhar, a aberta, porque vários clones só aceitam a segunda.

### Se não conectar

Abra **Ajustes → REGISTRO**. Cada linha é um evento com o dado que o explica, por exemplo `BT viu 3: OBDII`, `BT OBDII: segura não, aberta não` (a conexão falhou em cada etapa), `carro ligado: CAN 11/500`, `adaptador não respondeu a ATZ` ou `Bluetooth caiu após 42 s`. A placa também escreve a busca e a conexão na serial (115200 baud), com endereço e nome de cada aparelho.

## Marchas

A tabela de fábrica do RS 2.0 está em [`gear.h`](firmware/painel/gear.h): relações 3,73 / 2,10 / 1,63 / 1,29 / 1,02 / 0,81, diferencial 4,12 e pneu 205/45 R17. A marcha é a relação mais próxima de rotação ÷ velocidade. Como a tabela é teórica (pneu nominal), confira na estrada. A calibração opcional (Ajustes → CALIBRAR) só substitui a de fábrica depois de aprender as 6 marchas; cortar a energia no meio mantém a anterior.

## Estrutura do repositório

```
firmware/painel/   firmware Arduino (painel.ino, telas, idiomas, OBD, marchas, pareamento)
tools/             gerador de fontes e logo (make_fonts.py)
case/              caixa 3D impressa (gerador em Python, STL, gabaritos de teste)
android/           app Android de diagnóstico (APK sem Gradle)
obd_probe.py       sonda do ELM327 pelo PC, só biblioteca padrão
docs/HANDOVER.md   notas do desenvolvimento, em ordem, com decisões e pendências
```

### App Android de diagnóstico

Em `android/` há um app simples (Java, sem dependências) que conecta ao adaptador já pareado no celular, lista os dados que o carro informa, mede a velocidade de leitura e compartilha um relatório. Foi o que mostrou que o adaptador funciona e serviu de referência para a ordem de conexão do firmware. Gere o APK com `android/build.ps1` (precisa do Android SDK).

### Caixa

| Montada | Aberta (base, placa e moldura) |
|---|---|
| ![Caixa montada](docs/img/caixa-montada.png) | ![Caixa aberta](docs/img/caixa-aberta.png) |

Previews gerados por `case/caixinha/make_case.py` a partir do modelo atual.

Em `case/` estão os geradores (Python: trimesh, manifold3d, numpy, scipy, pillow) e os STL da caixa (moldura, base, suporte), mais peças de gabarito para provar na placa as medidas que ainda eram palpite. **Nada disso foi validado imprimindo**; veja as pendências em `docs/HANDOVER.md`. Material de teste: PETG; para o carro, ASA (PETG amolece perto de 75–80 °C).

## Pendências conhecidas

- Validar no carro: conexão, leitura estável, calibração e conferência das marchas, lambda.
- Imprimir e testar a caixa.
- Fotos reais da placa (as imagens do README são capturas do firmware).
- Modo diagnóstico (ler códigos de falha, modo 03) foi considerado e **não foi iniciado**.

## Aviso e licença

- Código sob **GPL-3.0** (veja [`LICENSE`](LICENSE)). A fonte de letras é a Inter (SIL Open Font License).
- Projeto pessoal e independente, **sem relação com a Renault**. "Renault", "Renault Sport" e "Sandero" são marcas dos seus donos. O logotipo usado na faixa inferior (`tools/renault_sport.png`, embutido em `fonts.h`) é uso pessoal e **não é licenciado por este projeto**; troque-o antes de redistribuir fora de uso pessoal.
- O firmware só lê dados do carro, mas use por sua conta e risco: não olhe a tela dirigindo e não confie nele para decisões de segurança.

---

## English summary

A personal dashboard for a Renault Sandero RS 2.0 (F4R): an ESP32-2432S028 touch display reads the car through a classic-Bluetooth ELM327 adapter and shows RPM, calculated gear, temperatures, battery and fuel, with monochrome warning symbols, three screens, three UI languages (PT/EN/FR) and an on-board Bluetooth pairing flow (scan, pick the adapter, type the PIN on a keypad). Read-only OBD-II (mode 01). Includes a 3D-printable case generator and an Android diagnostic app. **Not yet validated in the car.** Build with arduino-cli (`esp32:esp32` 2.0.17, LovyanGFX, partition scheme `huge_app`); see the commands above. GPL-3.0.
