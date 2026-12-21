# Painel OBD do Sandero RS — notas de desenvolvimento (histórico)

Painel de bordo com OBD2 para um Renault Sandero RS. Notas do desenvolvimento, em português, mantidas como histórico (cada coisa está datada). O resumo atual está no README; para gravar a partir de um Mac, veja CLAUDE.md.

## Peças

| O quê | Detalhe |
|---|---|
| Placa | ESP32-2432S028 "Cheap Yellow Display", 2,8", 320x240, variante **ST7789**. Aparece como CH340 numa porta serial |
| Scanner | ELM327 Bluetooth, nome `OBDII`, PIN `1234` |
| Firmware | `firmware\painel\painel.ino` (Arduino, ESP32) |
| Fontes/logo | `tools\make_fonts.py` gera `fonts.h` a partir de `tools\renault_sport.png` (logo fornecido pelo dono, uso pessoal no carro dele) |
| Case 3D | `case\make_case.py` gera `corpo.stl` e `tampa.stl`; `case\make_mount.py` é a cunha (adiada) |
| Sonda | `obd_probe.py` (teste do ELM327 pelo PC) |

## Firmware — pronto e gravado na placa

Compilar e gravar com o arduino-cli que vem na Arduino IDE, `--fqbn esp32:esp32:esp32:PartitionScheme=huge_app`. Último build: 1212721 bytes (38 %).

- Três telas em 320x240 cheio (sem faixa preta), com a faixa inferior RENAULT SPORT (logo + listras) em todas.
- Visual escolhido: logger de LCD com dígitos de 7 segmentos inclinados, suaves (anti-aliased). Ele rejeita número serrilhado/"quebrado", fundo preto e a legenda "MARCHA".
- Tela de ajustes (toque longo 1,5 s): brilho e dois fundos, **ACESO** (azul 0x56a8ff) e **CINZA** (0x666e62). Cores têm que ser julgadas na placa real: o backlight deixa tudo bem mais claro que no monitor.
- Salvo na flash (Preferences, sem SD): ajustes, calibração das marchas e **a tela escolhida** (chave `page`, volta ao ligar).
- **Marchas**: a tabela nasce da ficha técnica do RS 2.0 (relações 3,73/2,10/1,63/1,29/1,02/0,81, diferencial 4,12, pneu 205/45 R17), em `gear.h`. A calibração no carro é só um ajuste fino opcional: a tabela nova só substitui a de fábrica quando as 6 marchas foram aprendidas e gravadas; cortar a energia no meio mantém a anterior. A tabela de fábrica é teórica (pneu nominal): conferir na estrada.
- **Avisos** (limites em `config.h`): são **símbolos, sem texto** (`drawIcon` em `screens.h`, formas feitas em código e suavizadas): conta-giros (corte), termômetro na água, bateria, almotolia (óleo) e bomba de combustível. Disparam em `CUT_RPM` (5500, escolhido pelo dono, igual ao `SHIFT_RPM` do conta-giros; a ficha do F4R dá ~6500 rpm, o corte exato não foi confirmado), água ≥ `WATER_HOT_C`, óleo ≥ `OIL_HOT_C`, bateria < `VOLTS_LOW` ou > `VOLTS_HIGH` com o motor ligado, tanque < `FUEL_LOW_PERCENT`. Tela 1: faixa sobre o quadro da água com os 5 símbolos em **lugar fixo**, acesos (tinta) ou apagados (fantasma do LCD, `GHOST`); não piscam; só a calibração das marchas troca a faixa por texto (os textos "tudo normal" e "óleo frio" foram removidos; o óleo frio segue no rótulo invertido). Tela 2: os 4 símbolos ficam embaixo da marcha em grade 2x2 fixa (acesos ou apagados, sem piscar), e no corte o quadro da marcha pisca (fundo em tinta, número invertido). Na demonstração o giro vai a 7000 e a cada 8 s muda o cenário (normal, tanque, água+bateria+tanque, óleo+bateria alta). **Tudo monocromático: o vermelho foi removido de todas as telas** (campo `alarm` saiu de `Look`; barras e números não mudam de cor, quem avisa são os símbolos).
- **Idiomas** (`lang.h`): português, inglês e francês; todos os textos da tela e do registro vêm da tabela `WORDS`. Botão do idioma no cabeçalho dos ajustes (toque cicla PT → EN → FR), salvo na flash (chave `lang`). A fonte só tem as letras acentuadas do PT/FR listadas no topo de `lang.h` (faltam è î û ù ï): ao escrever francês, evitar essas ou refazer `fonts.h` com `tools/make_fonts.py`. O estado da ligação virou `enum Link` (o texto sai do idioma atual). Textos já gravados no registro ficam no idioma em que foram escritos. O "ÓLEO FRIO" extra da tela 2 saiu: o rótulo só inverte.
- **Bluetooth / pareamento** (`painel.ino`, telas `PAIR_LIST` e `PAIR_PIN` em `screens.h`): o primeiro teste no carro (2026-12-20) deu "sem sinal" com o app Android achando o adaptador, então a busca fixa por nome (`OBDII`, em `config.h`) foi **removida**. Agora, sem adaptador guardado, a placa abre sozinha a tela que **lista os aparelhos Bluetooth** (**todos** os que a busca achar, na ordem em que achou, sem filtro nem ordenação por nome; aparelho sem nome aparece com o endereço; até 32, 4 por página, botões BUSCAR / MAIS / VOLTAR); tocando num deles abre um **teclado numérico** para a senha (até 8 dígitos); OK tenta conectar **sem autenticação e depois com a senha** (como o app Android, ao contrário) e, se conectar, guarda endereço, senha e nome na flash (chaves `amac`, `apin`, `aname`) e volta aos dados. Nos ajustes, o botão **BLUETOOTH / REFAZER** apaga o adaptador guardado e reinicia a placa, que abre o pareamento de novo (reiniciar é necessário: a biblioteca não varre depois de ter conectado). Sem adaptador a tela mostra "sem adaptador"; com adaptador guardado e sem conexão, o REGISTRO diz "BT: X não conectou". A placa **se esconde** (não visível, não conectável) ao iniciar, durante a busca (`discoverAsync` + `hideFromOthers()`, porque a biblioteca a deixa visível) e depois de cada conexão: quem procura é ela. A busca e a conexão escrevem na serial (115200, linhas `BT:`). Primeira busca em casa achou só um aparelho alheio (`910 Wireless`): o adaptador não aparece com o carro desligado. Ainda **não testado no carro**.
- **REGISTRO (o que cada linha quer dizer)** — uma linha por evento, sempre com o dado que explica; o mesmo texto seguido só conta (`x4`). Regra: **cada ciclo de tentativa escreve no máximo UMA linha**, senão linhas diferentes alternadas não se juntam e enchem o registro. Linhas: `ligou`; `BT viu N: nome` (a busca achou N aparelhos; nome é o 1º da lista) / `BT: nada achado`; `BT nome: segura X, aberta Y` (**só quando a conexão falhou**; ok / não / - = nem tentou; segura é tentada primeiro, como no app Android); `carro ligado: CAN 11/500` (o ELM respondeu e o carro tem RPM; mostra o protocolo do `ATDP`); `adaptador não respondeu a ATxx` (ligou o Bluetooth, o ELM não respondeu àquele comando); `ignição desligada: sem RPM`; `Bluetooth caiu após N s`; `N respostas perdidas seguidas`. O registro de versões anteriores é apagado uma vez (`JOURNAL_FORMAT`, chave `logv`); mude esse número quando mudar o jeito de escrever. A leitura do sensor de luz na serial ficou desligada (`LIGHT_DEBUG`). Na serial (115200) as linhas `BT:` mostram a busca, cada aparelho (endereço e nome) e cada etapa da conexão.
- **Feedback de toque (ponto)** — `Screens::press(x, y)` ao encostar e `release()` ao soltar, chamados por `handleTouch`. Um ponto escuro (`DOT_R` 7) no lugar do toque. Nos menus (ajustes, registro, pareamento, teclado) o ponto some quando o dedo sai e a tela volta como estava: a tela não pode ser lida de volta, então ao encostar o firmware refaz a tela numa imagem na memória só do quadradinho em volta do ponto (`cap`, `paintFrames`/`paintBody` com o último `View`; tudo o que desenha passa por `fill`/`frame`/`pushRow`) e `release()` põe essa imagem de volta, **antes** de qualquer ação do toque. Nas telas de dados o ponto não é apagado (o toque troca a tela em seguida). Não trava o laço. Havia uma versão com ripple (círculo que abre e some), trocada pelo ponto a pedido. **Compilado, não testado na placa.**
- **Sondas lambda (medido no carro, 2026-12-21, app Android):** CAN 11/500, ELM327 v1.5, 36 PIDs. O PID `24` (banda larga) vem **sempre** `80 00 00 00` (lambda 1,00 e 0 V): é um valor fixo, não serve. A sonda real é a `14` (sonda 1, antes do catalisador, tensão = A/200; o 2º byte é a correção) e existe a `15` (sonda 2, depois do catalisador; o app não leu o valor). Tela 3: **SONDA PRÉ V** (no lugar do LAMBDA, pedida em toda volta) e **SONDA PÓS V** (no lugar da temperatura ambiente). Logo após a partida a sonda fria dá 1,28 V (valor máximo). Também vistos em marcha lenta quente: correção curta -16 %, longa +11,7 %. PIDs suportados ainda não usados: `01` (luz de injeção e nº de falhas), `03` (malha aberta/fechada), `21`, `30`, `31`. **Compilado, não testado na placa.**
- **Primeira leitura no carro pela placa (2026-12-21, foto da tela 3): conectou e mostra dados.** Água 67, óleo 33 (rótulo invertido, óleo frio), admissão 38, ambiente 35, bateria 13,6, combustível 53 %, carga 32, avanço 11, lambda 1,00 (o fixo do PID 24), correção curta +2 e longa +12, motor ligado 4:36. Combustível confere com o marcador do carro (meio tanque); os 86–88 % dos relatórios do app devem ser de um momento com o tanque mais cheio.
- **Diagnóstico (tela FALHAS)** — `diag.h` (C++ puro) + tela `DIAG` em `screens.h`. Entrada: ajustes → FALHAS (o botão REGISTRO virou dois meios botões: REGISTRO em cima, FALHAS embaixo). O núcleo 0 lê entre uma volta e outra da sessão: `0101` (luz de injeção e nº de falhas), `03` (confirmados), `07` (pendentes), `0121` (km com a luz), `0131` (km desde que apagaram). Só leitura: `readOnly` deixa passar AT, 01, 03 e 07; o 04 (apagar) não passa. "Sem resposta" nunca vira "sem falhas". O resultado vai para o REGISTRO (`falhas: P0171 ...`). Na demonstração, respostas de mentira passam pelo mesmo interpretador (3 códigos). **Interpretador testado no PC** (`tests/run.ps1`, clang do Visual Studio; `tests/test_diag.cpp`); **tela compilada, nunca vista na placa.** Não lê ABS/airbag.
- Toque calibrado de verdade (`TOUCH_CAL` em `config.h`). `PANEL_ST7789 1`, `INVERT_COLORS false`, `setRotation(1)`.
- Lacuna conhecida: a calibração de marchas só cancela cortando a energia (agora sem perder a tabela anterior). Foi oferecido um botão de cancelar, **não foi pedido**.

**Depois do primeiro handover (gravado na placa, não visto de olho na placa ainda):**
- Troca de tela sem o pisca preto: a luz apaga rápido, a tela é refeita, a luz sobe (`FADE_STEPS`/`FADE_STEP_MS` em `screens.h`).
- Estado da ligação no canto de baixo à direita das **3 telas**: "conectando" com três pontinhos em que um acende de cada vez; quando conecta, o canto fica limpo. Se falha, mostra o **motivo** (sem sinal, sem resposta, sem ignição, ligação caiu) com os pontinhos, durante a tentativa seguinte também. Em modo demonstração mostra só "demonstração".
- **Registro** (`log.h`, `Journal`): 24 linhas, texto igual seguido só conta (`x4`), com o número da ligada e o tempo desde que ligou. Fica na flash (chave `log`): grava até 10 s depois de uma linha nova e só a cada 10 min se mudou só a contagem, para não gastar a flash com o carro desligado. Acesso: ajustes → REGISTRO (MAIS NOVOS / MAIS ANTIGOS / VOLTAR).
- **Fundos**: dois modos, APAGADO (cinza) e ILUMINADO com escolha da cor (azul, amarelo, verde-menta, âmbar; verde e laranja foram suavizados por serem feios demais, ainda não vistos na placa), amostras na própria cor nos ajustes. Chaves novas `backlit` e `tint`; a chave antiga `look` ainda é lida uma vez. As cores novas (`LOOKS` em `screens.h`) foram calculadas a partir de como a placa clareia as cores; **só a placa dá a palavra final**, ajustar ali.
- Só compilado e gravado: o `Journal` não foi testado no PC (não há g++ aqui).

**Ainda não testado:** scanner no carro, calibração de marchas no carro, lambda andando, os pontinhos e o registro com falha real.

## Case — peças geradas, nada impresso ainda

Impressora P1S, PETG de teste (depois ASA; PETG amolece por volta de 75–80 °C, painel de carro parado no sol precisa de sombra).

Medidas dadas pelo dono: placa 86 x 50; módulo da tela 69,5 x 50 (centrado: 8,25 de sobra em cada ponta); LCD 4,2 de altura; LCD + placa 10 mm; furos de 3,2 mm, centros a **78,5 x 42,0 mm** (medida de um case de exemplo que o dono confirmou que encaixa na placa; outro exemplo deu 78,2 x 42,0; as tentativas anteriores com 2,5 ou 3 mm da borda estavam erradas). Pinos de 2,6 mm; USB-C na ponta direita, no meio da largura. O **vão da tela é 69,2 x 50,2 mm** (tela medida 68,8 x 49,8 + 0,2 de folga por lado) (apertado depois que o dono mediu 1,8 mm de sobra no comprimento e 1 mm na largura; era 70,9 x 50,9) (a tela encaixa rente à frente, nada passa por cima; sobra uns 0,7 mm nas pontas e 0,45 mm nas laterais, e o dono estranhou a fresta, ver pendências).

Pedidos do dono: bem justo, o menor possível, **sem parafuso** (só suporte e encaixe), **sem botão**, bordas bem arredondadas, **frente numa peça só** (sem as duas tampinhas das pontas), **com tampa de trás**, prévias em cinza/preto (**nada vermelho**) e isométricas, 3D no painel de preview.

### Desenho atual

- **Corpo** 89,5 x 54,1 x 11,8 mm, uma peça só. A frente cobre as pontas da placa, rente à tela. A placa entra **por trás**; 4 pinos de 2,6 mm da frente atravessam os furos de 3,2.
- **Tampa de trás** 86,1 x 50,9 x 1,6 mm (mais os 4 pés), entra rente no fundo. Trava por pressão com **4 cunhas** (8 mm, saliência 0,4) em **4 ranhuras** de 0,5 mm por dentro das paredes compridas, em x = ±15. Fenda de puxar 8 x 2,5 mm a y = +19.
- **Pés da tampa**: 4 colunas de 5 mm sobre os furos, com 0,1 mm de folga atrás da placa, cada uma com furinho de 3,4 mm para a ponta do pino. É isso que segura a placa por trás (substituíram os 4 ganchos com fendas, que o dono estranhou por fora).
- **USB-C** pela norma: abertura em "comprimido" 12,75 x 6,9 mm (capinha máxima 12,35 x 6,5 + 0,4 de folga), centro 1,63 mm abaixo da face de trás da placa; sobra 0,9 mm de parede embaixo (janela fechada).
- Folga FIT 0,15, parede 1,6, raio de fora 4,5, de dentro 2,0, filete de cima 1,2.

Conferido no modelo (booleanas): corpo e tampa estanques; sem interseção corpo x tampa, corpo x tela, corpo/tampa x placa (raio do canto 2,5 e 1,5); plugue USB-C de 12,35 x 6,5 passa sem tocar o corpo; placa 0,3 mm para trás bate nos pés, 0,3 mm para a frente bate no bloco da frente.

### O que é palpite (não medido)

- **Altura do conector USB-C** na placa (supus tomada de 3,26 mm soldada atrás): medir da face de trás da placa ao centro do conector. A abertura só tem ~0,2 mm de margem acima/abaixo.
- Raio dos cantos da placa (2,5, da foto; precisa ser ≥ 1,5), espessura da placa (1,6), área ativa da tela.
- **Componentes na face de trás nos 4 furos**: se algum pé cair em cima de um componente, a tampa não fecha. Olhar a placa por trás.
- Força do encaixe da tampa só se vê imprimindo. Entrou dura: `LID_BUMP` 0,4 → 0,25. Saiu sozinha: aumentar.
- Teto sobre as pontas da placa e a janela da USB são pontes: pode precisar de suporte. Imprimir com a **face de trás para baixo** (tampa deitada).
- Montar de cabeça para baixo: antes de fechar a tampa a placa só encosta nos pinos e paredes.

### Gerar de novo

```powershell
cd <repo>\case
pip install -r requirements.txt
$env:PYTHONDONTWRITEBYTECODE = 1
python make_case.py <pasta-de-saída>
```

Escreve `corpo.stl`, `tampa.stl` e uma prévia isométrica. Dependências: trimesh, manifold3d, numpy, scipy, pillow. Os números ajustáveis estão no topo de `make_case.py`. As prévias completas e o visualizador 3D estão em `case\previas\` (cada script recebe a pasta/arquivo de saída como argumento):

```powershell
python previas\preview_board.py <pasta>      # montado, explodido, corte, vista de trás, USB com plugue
python previas\preview_cotas.py <pasta>      # vista de cima com cotas
python previas\make_viewer.py <arquivo.html> # visualizador 3D (WebGL, um .html sozinho, sem internet)
```

Para ver o 3D no painel de preview do app, servir a pasta do .html com `python -m http.server 8765 --bind 127.0.0.1` e abrir `http://127.0.0.1:8765/`; depois parar só esse servidor. Arquivo aberto por `file://` o painel não consegue inspecionar.

## Pendências, em ordem

1. Imprimir `corpo.stl` e `tampa.stl` **sem a placa** e testar o encaixe da tampa; depois com a placa.
2. Medir a altura do conector USB-C e ver o que há atrás dos 4 furos; ajustar `USB_BELOW_PCB`/`FOOT_D`.
3. A fresta em volta da tela (vão 70,9 x 50,9 contra tela 69,5 x 50): se quiser mais justo, definir a folga (ex.: 0,2 mm de cada lado dá 69,9 x 50,4).
4. **Fixação no painel (cunha)**: adiada pelo dono ("sem case, depois eu vejo isso"). `make_mount.py` existe (inclinação 15°, berço com encaixe, travas externas do corpo via `MOUNT_BUMP`, hoje 0), mas depende de funções de `make_case.py` e não foi revisada depois da mudança para pés/tampa.
5. Chave liga/desliga: o dono disse **sem botão** no case.
6. No carro: testar scanner (OBDII, PIN 1234), calibrar marchas, ver lambda andando. Depois reimprimir em ASA.

## Abertura da ponta trocada pela do exemplo (cyd-case-upper.3mf)

A abertura de USB em comprimido (12,75 x 6,9, centrada) foi trocada pela medida de um case de exemplo que encaixa na placa: **retângulo de 21,2 x 5,9 mm, de y = -16,95 a +4,25, de 1,25 mm à frente da face de trás da placa até 4,65 mm atrás** (constantes `END_OPEN_*` em `make_case.py`). Não é centrada na largura. Mapeado para a vista de frente com a USB na ponta direita; o lado (y negativo = lado de baixo da tela) é dedução, não foi medido na placa.
**Pendente:** um plugue USB-C de 12,35 mm centrado em y = 0 NÃO passa por essa abertura (limite em +4,25); só passa se o conector estiver mais para o lado negativo. As prévias `usb_*` e `placa_*` ainda desenham a tomada no meio (y = 0), o que não bate mais. Conferir na placa real onde fica cada conector na ponta e corrigir as prévias. O plugue de 6,5 mm também passa só com menos de 0,4 mm de folga em z.

## Caixa mais funda e tampa com degrau (pedido do dono)

- `REAR_EXTRA = 3.0` em `make_case.py`: 3 mm a mais de espaço atrás da placa (a placa não coube com 4,2).
- A cruz de encaixe foi **removida** (o dono não queria isso).
- **Tampa com degrau**: a tampa agora tem uma **aba** (`FLANGE_T` 1,6 mm) com o contorno de fora do corpo (89,5 x 53,4), que se apoia na borda de trás da parede, e um **miolo** (`LID_T` 1,6 mm) menor que entra no vão e trava por pressão (cunhas e ranhuras de antes, agora a z = `FLANGE_T` + `LID_T`/2). A borda de trás do corpo ficou em z = `FLANGE_T`. É o mesmo princípio do case de exemplo (aba de 92 x 56,4 e miolo de 88 x 52,4).
- Corpo 89,5 x 53,4 x 14,8 mm; tampa 89,5 x 53,4 x 10,5 mm (aba + miolo + pés); montado 16,4 mm de altura.
- Conferido no modelo: corpo e tampa estanques, sem interseção entre corpo, tampa, tela e placa; a aba cobre a borda da parede. Não imprimido. A interpretação do "degrau" (aba + miolo) é minha.

### Miolo e aba da tampa mais grossos (encaixe mais fácil)
- Miolo da tampa (a parte que entra no vão) 1,6 -> 3,2 mm e aba 1,6 -> 2,4 mm: o miolo guia a tampa mais fundo antes das travas pegarem. O espaço atrás da placa não mudou; o corpo ficou 16,4 mm e a caixa montada 18,8 mm de altura.
- Verificado no modelo: estanques, sem sobreposição corpo x tela, corpo x tampa, corpo x placa, tampa x placa. Não impresso ainda. Interpretação minha: "encaixe" = miolo/aba da tampa.
