#pragma once

// Tudo que se ajusta no carro e na placa fica aqui.
// O adaptador Bluetooth não fica aqui: é escolhido na tela de pareamento (aparelho e senha) e guardado na flash.

// Há lotes da ESP32-2432S028 com outro controlador de tela. Se a imagem sair errada, troque aqui.
#define PANEL_ST7789 1                 // 0 = ILI9341, 1 = ST7789
constexpr bool INVERT_COLORS = false;  // cores em negativo: mude para true

// Calibração do toque desta placa, medida com a tela deitada (rotação 1). Outra placa pode precisar
// de números diferentes: se os toques caírem fora do lugar, calibre de novo e troque aqui.
constexpr uint16_t TOUCH_CAL[8] = {3486, 377, 3532, 3589, 570, 459, 571, 3589};

constexpr uint8_t BRIGHTNESS = 255;    // brilho da tela, 0 a 255: baixe se ofuscar à noite
// Sensor de luz da placa (LDR no GPIO34, entrada analógica). Quanto MAIOR o número, mais ESCURO. Medido em 2026-12-17:
// luz do quarto acesa lê 0, quarto com a luz apagada ~50, a mão tapando a placa 650 a 860. Falta medir o sol e a noite no
// carro: o número ao vivo aparece nos ajustes ("luz NNNN") e na COM da placa (115200). A claridade é calculada em escala
// de log entre os dois valores abaixo (o sensor é muito mais sensível no escuro).
constexpr int LDR_PIN = 34;
constexpr int LDR_DARK_ADC = 100;     // vale 0 % de claridade (quarto escuro)
constexpr int LDR_BRIGHT_ADC = 0;     // vale 100 % (luz acesa ou dia)
constexpr int NIGHT_BRIGHT_PERCENT = 20; // no AUTO, no escuro o brilho cai para esta parte do brilho escolhido
constexpr float SHIFT_RPM = 5500;      // a faixa do topo pisca a partir daqui
constexpr float SHIFT_LEAD_RPM = 1000; // e começa a acender isto antes
constexpr float CUT_RPM = 5500;        // perto do corte (o F4R vai a ~6500): daqui o símbolo acende e o quadro da marcha pisca
constexpr float WATER_HOT_C = 105;
constexpr float OIL_HOT_C = 130;       // óleo quente demais
constexpr float VOLTS_HIGH = 15.2f;    // com o motor ligado, acima disso o alternador/regulador está errado
constexpr float FUEL_LOW_PERCENT = 10; // tanque na reserva
constexpr float OIL_COLD_C = 70;       // abaixo disso: "óleo frio, pega leve"
constexpr float FUEL_SMOOTH_MS = 20000; // o combustível balança nas curvas; a média segura o número
constexpr float VOLTS_LOW = 12.2f;     // com o motor ligado o alternador segura bem mais que isso
constexpr float RUNNING_RPM = 500;
