#pragma once
// As três telas no estilo de um LCD de logger, usando a tela inteira de 320 x 240.
// Tudo que tem curva ou diagonal é suavizado: letras e números vêm prontos em fonts.h e o
// conta-giros é desenhado amostrando cada ponto várias vezes.
#include <math.h>
#include <string.h>
#include <initializer_list>
#include "board.h"
#include "config.h"
#include "fonts.h"
#include "lang.h"
#include "log.h"
#include "diag.h"

// Mistura duas cores: percent = 0 dá a, 100 dá b.
constexpr uint32_t mix(uint32_t a, uint32_t b, int percent) {
  return (((a >> 16 & 255) * (100 - percent) + (b >> 16 & 255) * percent) / 100) << 16 |
         (((a >> 8 & 255) * (100 - percent) + (b >> 8 & 255) * percent) / 100) << 8 |
         ((a & 255) * (100 - percent) + (b & 255) * percent) / 100;
}

// O LCD: fundo, tinta e o que está apagado (sem vermelho: é tudo monocromático). Mudam com o fundo escolhido nos ajustes.
// Na placa a luz clareia tudo: o que aqui é 0x666e62 lá parece o #A3A69C do monitor, ou seja, a cor que se vê é
// mais ou menos a raiz quadrada do número. Os fundos de cor abaixo partem disso, mas só a placa dá a palavra final.
struct Look { uint32_t panel, dark, ghost; const char *name; };
// Dois modos: APAGADO (o LCD sem luz, cinza fosco, índice 0) e ILUMINADO, em que se escolhe a cor da luz
// (índices 1 a 4, em TINT_COUNT cores).
constexpr int LOOK_COUNT = 5, TINT_COUNT = LOOK_COUNT - 1;
constexpr Look LOOKS[LOOK_COUNT] = {
    {0x666e62, 0x0b0e0c, 0x5a6256, "APAGADO"},
    {0x56a8ff, 0x061530, 0x4a98ee, "AZUL"},  // luz de relógio
    // Cores de painel dos anos 90. O apagado é o fundo puxado 14 % para a tinta.
    {0xcf9e0e, 0x1a1200, mix(0xcf9e0e, 0x1a1200, 14), "AMARELO"},
    {0x6cc08b, 0x072016, mix(0x6cc08b, 0x072016, 14), "VERDE"},    // verde-menta, menos saturado
    {0xe8893a, 0x2a1204, mix(0xe8893a, 0x2a1204, 14), "LARANJA"},  // âmbar queimado
};
static uint32_t PANEL = LOOKS[0].panel, DARK = LOOKS[0].dark, GHOST = LOOKS[0].ghost;

// O que o carro informa. NAN quer dizer "não sei": aparece como "--".
struct Values {
  float rpm = NAN, speed = NAN, coolant = NAN, oil = NAN, intake = NAN, ambient = NAN;
  float volts = NAN, fuel = NAN, load = NAN, advance = NAN, o2Pre = NAN, o2Post = NAN;
  float shortTrim = NAN, longTrim = NAN, runtime = NAN;
};

// Pareamento do adaptador: quantas linhas da lista cabem e o tamanho máximo da senha.
constexpr int PAIR_ROWS = 4, PIN_MAX = 8;

// Os símbolos de aviso (desenhados em Screens::drawIcon).
enum Icon { ICON_CUT, ICON_WATER, ICON_BATTERY, ICON_OIL, ICON_FUEL, ICON_COUNT };

// O que as telas mostram.
struct View : Values {
  const char *gear = "-";
  const char *status = "";
  char alert[32] = "";
  bool hot = false;
  bool oilCold = false;
  bool lowBattery = false;
  bool highBattery = false;
  bool oilHot = false;
  bool fuelLow = false;
  uint8_t icons = 0;    // símbolos de aviso ativos, um bit por Icon (1 << ICON_...)
  bool cut = false;     // giro no limite: o quadro da marcha da tela 2 pisca
  bool blink = false; // fase do pisca da luz de troca
  int brightness = 7; // passo do brilho, mostrado nos ajustes
  bool autoBright = false; // brilho automático, pelo sensor de luz
  int light = -1;     // leitura do sensor de luz (0 a 4095), -1 sem leitura; só mostrada nos ajustes
  bool dots = false;  // ainda sem ligação: mostra os pontinhos andando depois do estado
  int dotPhase = 0;   // qual pontinho está aceso, 0 a DOT_PHASES - 1
  const LogEntry *log = nullptr; // o registro, do mais antigo ao mais novo; só preenchido na tela de registro
  int logCount = 0;
  uint32_t logVersion = 0;
  // Telas de pareamento: a lista (a página que está à vista) e o teclado da senha.
  int pairCount = 0, pairFirst = 0; // aparelhos achados e o primeiro da página
  bool scanning = false;
  int pairState = 0; // 0 livre, 1 conectando, 2 conectou, 3 falhou
  char pairName[PAIR_ROWS][24] = {};
  char pairInfo[PAIR_ROWS][12] = {};
  char pairPin[PIN_MAX + 1] = "";
  char pairTitle[24] = "";
  // Tela de diagnóstico: o que foi lido e se há ligação com o carro (sem ela o pedido fica esperando).
  const Diagnosis *diag = nullptr;
  uint32_t diagVersion = 0;
  bool carLinked = false;
};

class Screens {
public:
  static constexpr int COUNT = 3;
  static constexpr int FULL = 2; // a tela com todos os dados
  static constexpr int SETTINGS = 3, LOGS = 4, PAIR_LIST = 5, PAIR_PIN = 6, DIAG = 7; // ficam fora do rodízio de toques
  static constexpr int BRIGHT_STEPS = 8;
  static constexpr int DOT_MS = 250, DOT_PHASES = 4; // o pontinho aceso anda de um em um; na quarta fase todos apagam

  // PICK_TINT_0 tem que ser o último: a cor escolhida é PICK_TINT_0 + o número dela.
  enum Tap {
    NONE, DIM, BRIGHTEN, PICK_DARK, PICK_LIT, TOGGLE_AUTO, CALIBRATE, OPEN_LOGS, OPEN_DIAG, DIAG_READ, BACK, EXIT, NEXT_LANGUAGE,
    PAIR_RESET, PAIR_RESCAN, PAIR_PAGE, PAIR_CLOSE, KEY_DEL, KEY_OK, KEY_BACK,
    PAIR_ROW_0, PAIR_ROW_1, PAIR_ROW_2, PAIR_ROW_3, // PAIR_ROWS linhas, uma depois da outra
    KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
    PICK_TINT_0};

  explicit Screens(Board &board) : lcd(board) {}

  void show(int which) {
    screen = which;
    for (String &s : cache) s = "\x01"; // força redesenhar tudo
    memset(tachInk, 0xff, sizeof tachInk);
    if (screen == LOGS) logScroll = 0;
    if (screen == DIAG) diagScroll = 0;
    // Sem o preto no meio: o fundo cobre a tela inteira de qualquer jeito. A luz apaga enquanto a tela é refeita
    // e só volta a subir depois do primeiro update(), que já traz os números; assim a troca não aparece em etapas.
    fadeTo(0);
    fadePending = true;
    updated = false;
    dotActive = false; // a tela vai ser refeita inteira
    paintFrames();
  }

  int current() const { return screen; }
  bool inMenu() const { return screen >= SETTINGS; }

  // Troca o fundo; quem chama redesenha a tela em seguida com show().
  void setLook(int which) {
    look = constrain(which, 0, LOOK_COUNT - 1);
    PANEL = LOOKS[look].panel;
    DARK = LOOKS[look].dark;
    GHOST = LOOKS[look].ghost;
  }

  int lookIndex() const { return look; }

  // O que um toque faz nos ajustes e no registro. x e y são da tela inteira.
  Tap tap(int x, int y) {
    y -= WINDOW_Y;
    if (screen == LOGS) {
      const int last = max(0, (logCount - 1) / LOG_ROWS * LOG_ROWS); // a primeira linha da última página
      if (inside(x, y, newerBox())) logScroll = max(0, logScroll - LOG_ROWS);
      if (inside(x, y, olderBox())) logScroll = min(last, logScroll + LOG_ROWS);
      return inside(x, y, backBox()) ? BACK : NONE;
    }
    if (screen == DIAG) {
      if (inside(x, y, newerBox())) return DIAG_READ;
      if (inside(x, y, olderBox())) diagScroll = diagScroll + DIAG_ROWS < diagCount ? diagScroll + DIAG_ROWS : 0;
      return inside(x, y, backBox()) ? BACK : NONE;
    }
    if (screen == PAIR_LIST) {
      for (int i = 0; i < PAIR_ROWS; i++)
        if (inside(x, y, pairRowBox(i))) return (Tap)(PAIR_ROW_0 + i);
      if (inside(x, y, rescanBox())) return PAIR_RESCAN;
      if (inside(x, y, pageBox())) return PAIR_PAGE;
      return inside(x, y, pairCloseBox()) ? PAIR_CLOSE : NONE;
    }
    if (screen == PAIR_PIN) {
      for (int i = 0; i < 12; i++)
        if (inside(x, y, keyBox(i))) return i < 9 ? (Tap)(KEY_1 + i) : i == 9 ? KEY_DEL : i == 10 ? KEY_0 : KEY_OK;
      return inside(x, y, keyBackBox()) ? KEY_BACK : NONE;
    }
    if (screen != SETTINGS) return NONE;
    if (inside(x, y, minusBox())) return DIM;
    if (inside(x, y, plusBox())) return BRIGHTEN;
    if (inside(x, y, darkBox())) return PICK_DARK;
    if (inside(x, y, litBox())) return PICK_LIT;
    if (inside(x, y, autoBox())) return TOGGLE_AUTO;
    for (int i = 0; i < TINT_COUNT; i++)
      if (inside(x, y, tintBox(i))) return (Tap)(PICK_TINT_0 + i);
    if (inside(x, y, calibrateBox())) return CALIBRATE;
    if (inside(x, y, pairBox())) return PAIR_RESET;
    if (inside(x, y, logsBox())) return OPEN_LOGS;
    if (inside(x, y, diagBox())) return OPEN_DIAG;
    if (inside(x, y, exitBox())) return EXIT;
    if (inside(x, y, languageBox())) return NEXT_LANGUAGE;
    return NONE;
  }

  void update(const View &v) {
    lastView = v;
    updated = true;
    lcd.startWrite();
    paintBody(v);
    lcd.endWrite();
    if (fadePending) {
      fadePending = false;
      fadeTo(backlight);
    }
  }

  // O dedo encostou em (x, y): um ponto no lugar do toque, como feedback. Nos menus ele é desfeito em release() e a tela
  // volta como estava; nas telas de dados não há como apagá-lo, mas o toque troca a tela em seguida.
  void press(int x, int y) {
    if (fadePending || !updated) return; // a tela ainda está sendo refeita
    y -= WINDOW_Y;
    release();
    if (!inMenu()) {
      lcd.fillCircle(x, y + WINDOW_Y, DOT_R, DARK);
      return;
    }
    // pega a imagem do quadrado em volta do ponto, refazendo a tela na memória (a tela não pode ser lida de volta)
    dotX = constrain(x - DOT_BOX / 2, 0, WINDOW_W - DOT_BOX);
    dotY = constrain(y - DOT_BOX / 2, 0, WINDOW_H - DOT_BOX);
    cap = dotSaved;
    capX = dotX;
    capY = dotY;
    capW = capH = DOT_BOX;
    for (String &c : cache) c = "\x01"; // tudo é desenhado de novo, agora só para a memória
    memset(tachInk, 0xff, sizeof tachInk);
    paintFrames();
    paintBody(lastView);
    cap = nullptr;
    dotActive = true;
    lcd.fillCircle(x, y + WINDOW_Y, DOT_R, DARK);
  }

  // O dedo saiu: devolve o que estava sob o ponto.
  void release() {
    if (!dotActive) return;
    dotActive = false;
    lcd.startWrite();
    lcd.pushImage(dotX, dotY + WINDOW_Y, DOT_BOX, DOT_BOX, dotSaved);
    lcd.endWrite();
  }

  // O brilho que o usuário escolheu (0 a 255). É para onde a luz volta depois de uma troca de tela.
  void setBacklight(uint8_t level) {
    backlight = level;
    lit = level;
    lcd.setBrightness(level);
  }

private:
  static constexpr int WINDOW_Y = 0, WINDOW_W = 320, WINDOW_H = 240;
  static constexpr int FIELDS = 16;
  static constexpr int STATUS_TEXT = 14, STATUS_DOTS = 15; // campos do cache do estado da ligação
  // O estado da ligação fica no canto de baixo à direita, ao lado da marca, em todas as telas de dados.
  static constexpr int STATUS_X = 213, STATUS_Y = 221, STATUS_W = 105, STATUS_H = 18, STATUS_CY = 230,
                       STATUS_RIGHT = 314;
  static constexpr int DOT = 4, DOT_GAP = 3, DOT_RISE = 2, DOTS_W = 3 * DOT + 2 * DOT_GAP, DOTS_TEXT_GAP = 4;
  static constexpr int DOT_DIM_PERCENT = 35; // o pontinho apagado: o fundo puxado para a tinta, visível mas fraco
  static constexpr int LOG_ROWS = 8, LOG_ROW_Y = 32, LOG_ROW_H = 21, LOG_META_X = 6, LOG_TEXT_X = 84;
  static constexpr int BRAND_Y = 230; // a marca fica numa faixa embaixo; o resto da tela termina acima dela
  static constexpr int RPM_MARKS = 7, TICKS = RPM_MARKS * 4; // conta-giros em curva, até 7000 rpm
  static constexpr int ROWS = 4, ROW_STEP = 53, BLOCKS = 13;                                       // tela 2
  static constexpr int COLUMNS = 3, CELL_W = 100, CELL_H = 48, CELL_STEP_X = 104, CELL_STEP_Y = 54; // tela 3
  // Conta-giros: centro da elipse, raios de dentro e grossura, que cresce com o giro.
  static constexpr int TACH_X = 196, TACH_Y = 218, TACH_RX = 160, TACH_RY = 182, TACH_THIN = 20, TACH_THICK = 30;
  static constexpr float TACH_FILL = 0.74f; // quanto de cada passo é traço; o resto é a fresta
  static constexpr int SAMPLES = 4, MAX_SPAN = 64, INKS = 4;

  enum Align { LEFT, CENTER, RIGHT };

  // A troca leva FADE_STEPS * FADE_STEP_MS para apagar e o mesmo para acender: rápido o bastante para não
  // parecer lento, devagar o bastante para esconder o repintar.
  static constexpr int FADE_STEPS = 8, FADE_STEP_MS = 6;

  Board &lcd;
  int screen = 0;
  int look = 0;
  int logScroll = 0;    // quantas linhas do registro já passaram para cima
  int logCount = 0;     // quantas linhas o registro tem, como a tela viu da última vez
  int backlight = 255; // o brilho escolhido
  int lit = 255;       // o brilho que a luz está tendo agora
  bool fadePending = false;

  void fadeTo(int target) {
    const int from = lit;
    if (from == target) return;
    for (int i = 1; i <= FADE_STEPS; i++) {
      lit = from + (target - from) * i / FADE_STEPS;
      lcd.setBrightness(lit);
      delay(FADE_STEP_MS);
    }
  }
  String cache[FIELDS];
  uint8_t tachInk[TICKS];

  // Coordenadas sempre relativas à janela.
  // Com "cap" ligado, o desenho vai para uma imagem na memória (a região de um botão) em vez de ir para a tela: é como
  // se pega o que está sob o botão, já que a tela não pode ser lida de volta.
  void fill(int x, int y, int w, int h, uint32_t color) {
    if (cap) capFill(x, y, w, h, color);
    else lcd.fillRect(x, y + WINDOW_Y, w, h, color);
  }
  void frame(int x, int y, int w, int h, uint32_t color) {
    if (cap) {
      capFill(x, y, w, 1, color);
      capFill(x, y + h - 1, w, 1, color);
      capFill(x, y, 1, h, color);
      capFill(x + w - 1, y, 1, h, color);
    } else {
      lcd.drawRect(x, y + WINDOW_Y, w, h, color);
    }
  }
  void pushRow(int x, int y, int w, const lgfx::rgb888_t *line) {
    if (!cap) {
      lcd.pushImage(x, y + WINDOW_Y, w, 1, line);
      return;
    }
    if (y < capY || y >= capY + capH) return;
    for (int i = 0; i < w; i++) {
      const int px = x + i;
      if (px >= capX && px < capX + capW) cap[(y - capY) * capW + (px - capX)] = lgfx::rgb565_t(line[i].r, line[i].g, line[i].b);
    }
  }

  static lgfx::rgb888_t blend(uint32_t back, uint32_t ink, int weight, int total) {
    auto channel = [&](int shift) {
      return (uint8_t)((((back >> shift) & 255) * (total - weight) + ((ink >> shift) & 255) * weight) / total);
    };
    return lgfx::rgb888_t(channel(16), channel(8), channel(0));
  }

  // ---------- letras ----------

  static uint16_t next(const char *&s) {
    const uint8_t first = *s++;
    if (first < 0xc0 || !*s) return first;
    return (uint16_t)((first & 0x1f) << 6 | (*s++ & 0x3f));
  }

  static const Glyph *glyph(const Face &face, uint16_t code) {
    for (int i = 0; i < face.count; i++)
      if (face.glyphs[i].code == code) return &face.glyphs[i];
    return nullptr;
  }

  static int textWidth(const Face &face, const char *s) {
    int width = 0;
    while (*s)
      if (const Glyph *g = glyph(face, next(s))) width += g->advance;
    return width;
  }

  // Pinta a caixa inteira com o fundo e o texto por cima, linha por linha: troca o valor sem piscar.
  void paintText(const Face &face, const char *text, int pen, int baseline, uint32_t ink, uint32_t back, int x, int y,
                 int w, int h) {
    static uint8_t alpha[WINDOW_W];
    static lgfx::rgb888_t line[WINDOW_W];
    if (w > WINDOW_W) w = WINDOW_W; // um texto comprido demais é cortado, nunca estoura o buffer da linha
    for (int py = y; py < y + h; py++) {
      memset(alpha, 0, w);
      const char *s = text;
      int at = pen;
      while (*s) {
        const Glyph *g = glyph(face, next(s));
        if (!g) continue;
        const int row = py - (baseline - g->top);
        if (row >= 0 && row < g->h) {
          const uint8_t *bits = face.alpha + g->offset + row * ((g->w + 1) / 2);
          for (int i = 0; i < g->w; i++) {
            const int px = at + g->left + i - x;
            const uint8_t value = i & 1 ? bits[i / 2] & 15 : bits[i / 2] >> 4;
            if (px >= 0 && px < w && value > alpha[px]) alpha[px] = value;
          }
        }
        at += g->advance;
      }
      for (int i = 0; i < w; i++) line[i] = blend(back, ink, alpha[i], 15);
      pushRow(x, py, w, line);
    }
  }

  // Rótulo centrado na altura cy; a caixa é do tamanho exato das letras, para não apagar o vizinho.
  void label(const char *value, int x, int cy, Align align, uint32_t color = DARK, uint32_t back = PANEL,
             const Face &face = LABEL) {
    const int width = textWidth(face, value);
    const int pen = align == LEFT ? x : align == CENTER ? x - width / 2 : x - width;
    const int baseline = cy + (face.cap + 1) / 2;
    int top = 0, bottom = 0, left = 0, right = width;
    const char *s = value;
    int at = 0;
    while (*s) {
      const Glyph *g = glyph(face, next(s));
      if (!g) continue;
      if (g->h) {
        top = max(top, (int)g->top);
        bottom = max(bottom, g->h - g->top);
        left = min(left, at + g->left);
        right = max(right, at + g->left + g->w);
      }
      at += g->advance;
    }
    paintText(face, value, pen, baseline, color, back, pen + left, baseline - top, right - left, top + bottom);
  }

  // Número numa caixa fixa de largura "width": "x" é a esquerda, o meio ou a direita dela.
  void readout(int field, const String &value, int x, int top, const Face &face, int width, Align align,
               uint32_t ink = DARK, uint32_t back = PANEL) {
    if (!changed(field, value + "/" + String(ink) + "/" + String(back))) return;
    const int boxX = align == LEFT ? x : align == CENTER ? x - width / 2 : x - width;
    const int textW = textWidth(face, value.c_str());
    const int pen = align == LEFT ? x : align == CENTER ? x - textW / 2 : x - textW - 2;
    paintText(face, value.c_str(), pen, top + face.cap, ink, back, boxX, top - 1, width, face.cap + face.drop + 2);
  }

  // Só redesenha quando muda, para não piscar. Devolve true quando redesenhou.
  bool changed(int field, const String &key) {
    if (cache[field] == key) return false;
    cache[field] = key;
    return true;
  }

  // Rótulo que fica invertido quando pede atenção.
  void flagLabel(int field, const char *value, int x, int y, int width, bool flag, const Face &face = LABEL) {
    if (!changed(field, flag ? "1" : "0")) return;
    fill(x - width / 2, y - 7, width, 14, flag ? DARK : PANEL);
    label(value, x, y, CENTER, flag ? PANEL : DARK, flag ? DARK : PANEL, face);
  }

  static String number(float value, int decimals = 0) {
    if (isnan(value)) return String("--");
    String s = String(value, decimals);
    s.replace('.', ',');
    return s;
  }

  static String signedNumber(float value) {
    return !isnan(value) && value >= 0.5f ? String("+") + number(value) : number(value);
  }

  // Minutos:segundos; passando de 99 minutos, horas e minutos.
  static String duration(float seconds) {
    if (isnan(seconds)) return String("--");
    const int total = min((int)seconds, 10 * 3600 - 1); // cabem 4 dígitos
    char out[12];
    if (total < 100 * 60) snprintf(out, sizeof out, "%d:%02d", total / 60, total % 60);
    else snprintf(out, sizeof out, "%dh%02d", total / 3600, total / 60 % 60);
    return String(out);
  }

  static float fraction(float value, float low, float high) {
    if (isnan(value)) return 0;
    return constrain((value - low) / (high - low), 0.0f, 1.0f);
  }

  // ---------- conta-giros ----------

  struct Quad { float x[4], y[4]; };

  static Quad tick(int i) {
    const float step = 1.5708f / TICKS;
    const float thick = TACH_THIN + (TACH_THICK - TACH_THIN) * (float)i / (TICKS - 1);
    const float from = step * i, to = step * (i + TACH_FILL);
    Quad q;
    const float angle[4] = {from, from, to, to};
    const float out[4] = {0, thick, thick, 0};
    for (int k = 0; k < 4; k++) {
      q.x[k] = TACH_X - (TACH_RX + out[k]) * cosf(angle[k]);
      q.y[k] = TACH_Y - (TACH_RY + out[k]) * sinf(angle[k]);
    }
    return q;
  }

  // Repinta o retângulo de um traço, com todos os traços que passam por ele.
  void paintTick(int which) {
    const uint32_t colors[INKS] = {PANEL, DARK, GHOST, DARK}; // tinta 3: o pisca da troca de marcha, em tinta
    const Quad own = tick(which);
    float x0 = own.x[0], x1 = own.x[0], y0 = own.y[0], y1 = own.y[0];
    for (int k = 1; k < 4; k++) {
      x0 = min(x0, own.x[k]);
      x1 = max(x1, own.x[k]);
      y0 = min(y0, own.y[k]);
      y1 = max(y1, own.y[k]);
    }
    const int x = (int)floorf(x0), y = (int)floorf(y0);
    const int w = min((int)ceilf(x1) - x, MAX_SPAN), h = (int)ceilf(y1) - y;
    static uint8_t cover[MAX_SPAN][INKS];
    static uint8_t row[MAX_SPAN * SAMPLES];
    static lgfx::rgb888_t line[MAX_SPAN];
    const int from = max(0, which - 2), to = min(TICKS - 1, which + 2);
    Quad around[5];
    for (int n = from; n <= to; n++) around[n - from] = tick(n);
    for (int py = 0; py < h; py++) {
      memset(cover, 0, sizeof cover);
      for (int sy = 0; sy < SAMPLES; sy++) {
        const float at = y + py + (sy + 0.5f) / SAMPLES;
        memset(row, 0, w * SAMPLES);
        for (int n = from; n <= to; n++) {
          const Quad &q = around[n - from];
          float left = 1e9f, right = -1e9f; // onde esta linha entra e sai do traço
          for (int i = 0, j = 3; i < 4; j = i++) {
            if ((q.y[i] <= at) == (q.y[j] <= at)) continue;
            const float cross = q.x[i] + (at - q.y[i]) * (q.x[j] - q.x[i]) / (q.y[j] - q.y[i]);
            left = min(left, cross);
            right = max(right, cross);
          }
          if (left > right) continue;
          const int a = max(0, (int)ceilf((left - x) * SAMPLES - 0.5f));
          const int b = min(w * SAMPLES, (int)ceilf((right - x) * SAMPLES - 0.5f));
          if (b > a) memset(row + a, tachInk[n] == 0xff ? 0 : tachInk[n], b - a);
        }
        for (int i = 0; i < w * SAMPLES; i++) cover[i / SAMPLES][row[i]]++;
      }
      for (int px = 0; px < w; px++) {
        int r = 0, g = 0, b = 0;
        for (int k = 0; k < INKS; k++) {
          r += (colors[k] >> 16 & 255) * cover[px][k];
          g += (colors[k] >> 8 & 255) * cover[px][k];
          b += (colors[k] & 255) * cover[px][k];
        }
        constexpr int TOTAL = SAMPLES * SAMPLES;
        line[px] = lgfx::rgb888_t(r / TOTAL, g / TOTAL, b / TOTAL);
      }
      pushRow(x, y + py, w, line);
    }
  }

  void tach(const View &v) {
    const bool shift = v.rpm >= SHIFT_RPM;
    const int lit = (int)roundf(fraction(v.rpm, 0, RPM_MARKS * 1000) * TICKS);
    uint8_t want[TICKS];
    bool dirty[TICKS];
    for (int i = 0; i < TICKS; i++) {
      want[i] = shift ? (v.blink ? 3 : 2) : i < lit ? 1 : 2;
      dirty[i] = want[i] != tachInk[i];
      tachInk[i] = want[i];
    }
    for (int i = 0; i < TICKS; i++)
      if (dirty[i]) paintTick(i);
  }

  // ---------- símbolos de aviso ----------

  static constexpr int ICON_SMALL = 22, ICON_STEP = 26, ICON_MAX = 48;

  static bool inRect(float u, float v, float x0, float y0, float x1, float y1) {
    return u >= x0 && u <= x1 && v >= y0 && v <= y1;
  }
  static bool inCircle(float u, float v, float cx, float cy, float r) {
    return (u - cx) * (u - cx) + (v - cy) * (v - cy) <= r * r;
  }
  static bool inTriangle(float u, float v, float ax, float ay, float bx, float by, float cx, float cy) {
    const float d1 = (u - bx) * (ay - by) - (ax - bx) * (v - by);
    const float d2 = (u - cx) * (by - cy) - (bx - cx) * (v - cy);
    const float d3 = (u - ax) * (cy - ay) - (cx - ax) * (v - ay);
    return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
  }
  // Perto de um traço de ax,ay a bx,by, com meia grossura "half".
  static bool nearSegment(float u, float v, float ax, float ay, float bx, float by, float half) {
    const float dx = bx - ax, dy = by - ay;
    const float t = constrain(((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    const float px = ax + t * dx - u, py = ay + t * dy - v;
    return px * px + py * py <= half * half;
  }

  // O ponto (u, v) de um quadrado de 0 a 1 (v cresce para baixo) está dentro do símbolo?
  static bool inIcon(int kind, float u, float v) {
    switch (kind) {
      case ICON_CUT: { // conta-giros: arco, ponteiro e eixo
        const float dx = u - 0.5f, dy = v - 0.72f, d = dx * dx + dy * dy;
        if (dy <= 0.04f && d <= 0.46f * 0.46f && d >= 0.35f * 0.35f) return true;
        return nearSegment(u, v, 0.5f, 0.72f, 0.76f, 0.38f, 0.045f) || inCircle(u, v, 0.5f, 0.72f, 0.09f);
      }
      case ICON_WATER: { // termômetro na água
        if (inRect(u, v, 0.40f, 0.06f, 0.52f, 0.50f) || inCircle(u, v, 0.46f, 0.60f, 0.13f)) return true;
        if (inRect(u, v, 0.52f, 0.12f, 0.62f, 0.17f) || inRect(u, v, 0.52f, 0.24f, 0.62f, 0.29f) ||
            inRect(u, v, 0.52f, 0.36f, 0.62f, 0.41f))
          return true;
        if (u < 0.04f || u > 0.96f) return false;
        const float w = 0.035f * sinf(u * 15.708f);
        return fabsf(v - (0.80f + w)) <= 0.035f || fabsf(v - (0.92f + w)) <= 0.035f;
      }
      case ICON_BATTERY: { // bateria com + e -
        if (inRect(u, v, 0.16f, 0.14f, 0.30f, 0.26f) || inRect(u, v, 0.70f, 0.14f, 0.84f, 0.26f)) return true;
        if (inRect(u, v, 0.05f, 0.26f, 0.95f, 0.88f) && !inRect(u, v, 0.13f, 0.34f, 0.87f, 0.80f)) return true;
        return inRect(u, v, 0.24f, 0.54f, 0.44f, 0.60f) || inRect(u, v, 0.31f, 0.44f, 0.37f, 0.70f) ||
               inRect(u, v, 0.58f, 0.54f, 0.78f, 0.60f);
      }
      case ICON_OIL: { // almotolia com a gota
        if (inRect(u, v, 0.25f, 0.38f, 0.75f, 0.70f) || inRect(u, v, 0.34f, 0.28f, 0.54f, 0.38f) ||
            inRect(u, v, 0.30f, 0.23f, 0.58f, 0.29f))
          return true;
        if (nearSegment(u, v, 0.27f, 0.46f, 0.06f, 0.60f, 0.05f)) return true;
        if (inRect(u, v, 0.75f, 0.42f, 0.88f, 0.49f) || inRect(u, v, 0.82f, 0.42f, 0.90f, 0.62f) ||
            inRect(u, v, 0.75f, 0.56f, 0.90f, 0.62f))
          return true;
        return inCircle(u, v, 0.06f, 0.84f, 0.05f) || inTriangle(u, v, 0.06f, 0.70f, 0.01f, 0.82f, 0.11f, 0.82f);
      }
      case ICON_FUEL: { // bomba de combustível
        if (inRect(u, v, 0.10f, 0.08f, 0.58f, 0.92f) && !inRect(u, v, 0.19f, 0.17f, 0.49f, 0.42f)) return true;
        return inRect(u, v, 0.04f, 0.84f, 0.64f, 0.92f) || inRect(u, v, 0.58f, 0.34f, 0.76f, 0.42f) ||
               inRect(u, v, 0.72f, 0.20f, 0.80f, 0.72f) || inRect(u, v, 0.66f, 0.14f, 0.86f, 0.22f);
      }
    }
    return false;
  }

  // Pinta o símbolo num quadrado de "size" pontos (até ICON_MAX), com as bordas suavizadas.
  void drawIcon(int kind, int x, int y, int size, uint32_t ink, uint32_t back) {
    constexpr int N = 3; // N x N amostras por ponto
    static lgfx::rgb888_t line[ICON_MAX];
    for (int py = 0; py < size; py++) {
      for (int px = 0; px < size; px++) {
        int hit = 0;
        for (int sy = 0; sy < N; sy++)
          for (int sx = 0; sx < N; sx++)
            hit += inIcon(kind, (px + (sx + 0.5f) / N) / size, (py + (sy + 0.5f) / N) / size);
        line[px] = blend(back, ink, hit, N * N);
      }
      pushRow(x, y + py, size, line);
    }
  }

  // ---------- tela 1: painel de logger ----------

  void loggerFrame() {
    for (int i = 1; i <= RPM_MARKS; i++) {
      const float angle = 1.5708f * i / RPM_MARKS;
      char mark[2] = {(char)('0' + i), 0};
      // O último número recua para não sair debaixo da ponta da curva.
      const int x = lroundf(TACH_X - (TACH_RX - 14) * cosf(angle)) - (i == RPM_MARKS ? 4 : 0);
      label(mark, x, lroundf(TACH_Y - (TACH_RY - 14) * sinf(angle)), CENTER);
    }
    frame(186, 110, 130, 108, DARK);
    label(W->fuelPct, 191, 181, LEFT);
    label(W->waterC, 136, 100, CENTER);
    label(W->batteryV, 128, 164, CENTER);
  }

  void logger(const View &v) {
    tach(v);
    readout(0, number(v.coolant), 136, 109, JUMBO, 90, CENTER);
    readout(1, number(v.oil), 312, 120, BIG, 64, RIGHT);
    readout(2, number(v.volts, 1), 128, 173, JUMBO, 102, CENTER);
    readout(3, number(v.fuel), 312, 166, BIG, 64, RIGHT);
    readout(4, v.gear, 258, 6, GEAR_TALL, 58, CENTER);
    flagLabel(8, W->oilC, 217, 135, 50, v.oilCold);

    // A faixa do aviso: cinco símbolos, cada um no seu lugar fixo, acesos (tinta) ou apagados (fantasma).
    // Só durante a calibração das marchas ela dá lugar ao texto.
    if (changed(5, String(v.icons) + "/" + String(v.alert))) {
      fill(184, 84, 132, 25, PANEL);
      if (v.alert[0]) {
        label(v.alert, 250, 95, CENTER, DARK, PANEL, SMALL);
      } else {
        for (int k = 0; k < ICON_COUNT; k++)
          drawIcon(k, 186 + k * ICON_STEP, 85, ICON_SMALL, v.icons >> k & 1 ? DARK : GHOST, PANEL);
      }
    }
    statusBar(v);
  }

  // O estado da ligação: o texto (o motivo, se a última tentativa falhou) e, enquanto não há ligação, três
  // pontinhos em que um acende de cada vez. Com o carro ligado não sobra nada: o canto fica limpo.
  void statusBar(const View &v) {
    const int textRight = v.dots ? STATUS_RIGHT - DOTS_W - DOTS_TEXT_GAP : STATUS_RIGHT;
    if (changed(STATUS_TEXT, String(v.status) + (v.dots ? "/d" : "/s"))) {
      fill(STATUS_X, STATUS_Y, STATUS_W, STATUS_H, PANEL);
      if (v.status[0]) label(v.status, textRight, STATUS_CY, RIGHT, DARK, PANEL, SMALL);
      cache[STATUS_DOTS] = "\x01"; // a caixa foi apagada: os pontinhos voltam a ser desenhados
    }
    if (v.dots && changed(STATUS_DOTS, String(v.dotPhase))) {
      const int x0 = STATUS_RIGHT - DOTS_W;
      fill(x0, STATUS_CY - DOT / 2 - DOT_RISE, DOTS_W, DOT + DOT_RISE, PANEL);
      for (int i = 0; i < 3; i++) {
        const bool on = i == v.dotPhase;
        fill(x0 + i * (DOT + DOT_GAP), STATUS_CY - DOT / 2 - (on ? DOT_RISE : 0), DOT, DOT,
             on ? DARK : mix(PANEL, DARK, DOT_DIM_PERCENT));
      }
    }
  }

  // ---------- tela 2: barras ----------

  static int rowY(int row) { return 6 + row * ROW_STEP; }

  void barsFrame() {
    const char *const *rows = W->rows;
    const char *units[ROWS] = {"°C", "°C", "V", "%"};
    for (int i = 0; i < ROWS; i++) {
      if (i != 1) label(rows[i], 6, rowY(i) + 6, LEFT);
      label(units[i], 233, rowY(i) + 34, LEFT);
      if (i) fill(6, rowY(i) - 4, 240, 1, DARK);
    }
    frame(252, 6, 62, 212, DARK);
  }

  void barsRow(int row, const String &value, float part, uint32_t color = DARK) {
    const int y = rowY(row);
    const int lit = (int)roundf(part * BLOCKS);
    for (int i = 0; i < BLOCKS; i++) fill(6 + i * 12, y + 18, 9, 26, i < lit ? color : GHOST);
    readout(row, value, 230, y + 12, BIG, 68, RIGHT, color);
  }

  // Os símbolos de aviso embaixo do quadro da marcha, cada um no seu lugar fixo (grade 2 x 2): aceso (tinta)
  // quando há aviso, apagado (só o "fantasma" do LCD) quando não. Não piscam. Durante o pisca do corte o quadro
  // fica todo em tinta e os símbolos somem ("flash").
  void warningIcons(uint8_t mask, bool flash) {
    if (!changed(6, String(mask) + "/" + (flash ? "f" : "n"))) return;
    fill(254, 154, 58, 62, flash ? DARK : PANEL);
    if (flash) return;
    static const int8_t slotOf[ICON_COUNT] = {-1, 0, 1, 2, 3}; // água, bateria / óleo, tanque
    for (int k = 0; k < ICON_COUNT; k++) {
      if (slotOf[k] < 0) continue;
      drawIcon(k, 256 + slotOf[k] % 2 * 30, 158 + slotOf[k] / 2 * 30, 26, mask >> k & 1 ? DARK : GHOST, PANEL);
    }
  }

  void bars(const View &v) {
    barsRow(0, number(v.coolant), fraction(v.coolant, 40, 120));
    barsRow(1, number(v.oil), fraction(v.oil, 40, 140));
    barsRow(2, number(v.volts, 1), fraction(v.volts, 10, 15));
    barsRow(3, number(v.fuel), fraction(v.fuel, 0, 100));
    // Perto do corte de giro o quadro da marcha pisca: o fundo vira tinta e o número, fundo.
    const bool flash = v.cut && v.blink;
    if (changed(7, flash ? "1" : "0")) {
      fill(253, 7, 60, 210, flash ? DARK : PANEL);
      cache[4] = cache[6] = ""; // o número e o sinal de atenção foram apagados: voltam a ser desenhados
    }
    const uint32_t gearBack = flash ? DARK : PANEL;
    const uint8_t alerts = v.icons & ~(1 << ICON_CUT); // o corte já aparece no quadro piscando
    warningIcons(alerts, flash);
    // O rótulo do óleo fica invertido enquanto o óleo está frio (sem texto a mais).
    if (changed(5, String(v.oilCold) + "/" + String(language))) {
      const int y = rowY(1) + 6;
      fill(4, y - 7, 70, 14, PANEL); // limpa o maior rótulo possível
      if (v.oilCold) fill(4, y - 7, textWidth(LABEL, W->rows[1]) + 4, 14, DARK);
      label(W->rows[1], 6, y, LEFT, v.oilCold ? PANEL : DARK, v.oilCold ? DARK : PANEL);
    }
    readout(4, v.gear, 283, 75, GEAR_TALL, 58, CENTER, flash ? PANEL : DARK, gearBack);
    statusBar(v);
  }

  // ---------- ajustes ----------

  struct Box { int x, y, w, h; };
  // Funções, e não constantes: passar uma constante de classe por referência dá erro de ligação.
  static Box minusBox() { return {104, 40, 52, 50}; }
  static Box plusBox() { return {264, 40, 52, 50}; }
  static Box calibrateBox() { return {8, 176, 76, 54}; }
  static Box pairBox() { return {88, 176, 76, 54}; }
  static Box logsBox() { return {168, 176, 76, 26}; }
  static Box diagBox() { return {168, 204, 76, 26}; }
  static Box exitBox() { return {248, 176, 64, 54}; }
  static Box languageBox() { return {110, 2, 96, 22}; } // no cabeçalho, entre o título e a marca
  // O fundo: apagado ou iluminado, e abaixo as cores da luz (uma amostra de cada, na cor que ela dá).
  static constexpr int MODE_Y = 98, MODE_H = 30, MODE_W = 102, MODE_X = 104, MODE_STEP = 110;
  static constexpr int TINT_Y = 136, TINT_H = 30, TINT_W = 50, TINT_STEP = 54;
  static Box darkBox() { return {MODE_X, MODE_Y, MODE_W, MODE_H}; }
  static Box litBox() { return {MODE_X + MODE_STEP, MODE_Y, MODE_W, MODE_H}; }
  static Box autoBox() { return {8, 74, 64, 22}; } // brilho automático, embaixo do rótulo BRILHO
  static Box tintBox(int i) { return {MODE_X + i * TINT_STEP, TINT_Y, TINT_W, TINT_H}; }
  // O registro
  static Box newerBox() { return {8, 206, 98, 30}; }
  static Box olderBox() { return {110, 206, 98, 30}; }
  static Box backBox() { return {212, 206, 100, 30}; }
  static bool inside(int x, int y, const Box &b) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

  // ---------- feedback de toque ----------
  static constexpr int DOT_R = 7, DOT_BOX = 2 * DOT_R + 2; // o ponto do toque e o quadrado que se guarda sob ele
  lgfx::rgb565_t dotSaved[DOT_BOX * DOT_BOX];                 // o que estava sob o ponto
  bool dotActive = false;
  int dotX = 0, dotY = 0;
  lgfx::rgb565_t *cap = nullptr;              // onde o desenho cai enquanto se pega a imagem de um botão
  int capX = 0, capY = 0, capW = 0, capH = 0; // a região dessa imagem
  View lastView;                              // o último quadro, para refazer a tela na memória
  bool updated = false;                       // já houve um update() desde o último show()

  void capFill(int x, int y, int w, int h, uint32_t color) {
    const int x0 = max(x, capX), y0 = max(y, capY), x1 = min(x + w, capX + capW), y1 = min(y + h, capY + capH);
    const lgfx::rgb565_t c((color >> 16) & 255, (color >> 8) & 255, color & 255);
    for (int yy = y0; yy < y1; yy++)
      for (int xx = x0; xx < x1; xx++) cap[(yy - capY) * capW + (xx - capX)] = c;
  }

  // A tela inteira: fundo e partes fixas; e depois os valores. update() e show() usam as mesmas duas.
  void paintFrames() {
    fill(0, 0, WINDOW_W, WINDOW_H, PANEL);
    if (screen == 0) loggerFrame();
    else if (screen == 1) barsFrame();
    else if (screen == SETTINGS) settingsFrame();
    else if (screen == LOGS) logsFrame();
    else if (screen == PAIR_LIST) pairFrame();
    else if (screen == PAIR_PIN) keypadFrame();
    else if (screen == DIAG) diagFrame();
    else fullFrame();
    if (!inMenu()) label("\x01", WINDOW_W / 2, BRAND_Y, CENTER, DARK, PANEL, WORDMARK);
  }

  void paintBody(const View &v) {
    if (screen == 0) logger(v);
    else if (screen == 1) bars(v);
    else if (screen == SETTINGS) settings(v);
    else if (screen == LOGS) logs(v);
    else if (screen == PAIR_LIST) pairList(v);
    else if (screen == PAIR_PIN) keypad(v);
    else if (screen == DIAG) diagnosisScreen(v);
    else full(v);
  }


  void button(const Box &b) {
    frame(b.x, b.y, b.w, b.h, DARK);
    frame(b.x + 1, b.y + 1, b.w - 2, b.h - 2, DARK);
  }

  void settingsFrame() {
    label(W->settings, 8, 12, LEFT);
    label("\x01", 314, 13, RIGHT, DARK, PANEL, WORDMARK);
    fill(8, 26, 304, 1, DARK);
    label(W->brightness, 8, 65, LEFT);
    label(W->background, 8, MODE_Y + MODE_H / 2, LEFT);
    label(W->color, 8, TINT_Y + TINT_H / 2, LEFT);
    button(minusBox());
    button(plusBox());
    fill(minusBox().x + 17, minusBox().y + 24, 18, 3, DARK); // o "-"
    fill(plusBox().x + 17, plusBox().y + 24, 18, 3, DARK);   // o "+"
    fill(plusBox().x + 25, plusBox().y + 16, 3, 19, DARK);
    button(calibrateBox());
    button(pairBox());
    button(logsBox());
    button(diagBox());
    button(exitBox());
    const Box c = calibrateBox();
    label(W->calibrate1, c.x + c.w / 2, c.y + c.h / 2 - 8, CENTER);
    label(W->calibrate2, c.x + c.w / 2, c.y + c.h / 2 + 8, CENTER);
    label(W->pairTitle, pairBox().x + pairBox().w / 2, pairBox().y + pairBox().h / 2 - 8, CENTER);
    label(W->pairReset, pairBox().x + pairBox().w / 2, pairBox().y + pairBox().h / 2 + 8, CENTER);
    label(W->logs, logsBox().x + logsBox().w / 2, logsBox().y + logsBox().h / 2, CENTER);
    label(W->diagButton, diagBox().x + diagBox().w / 2, diagBox().y + diagBox().h / 2, CENTER);
    label(W->exit, exitBox().x + exitBox().w / 2, exitBox().y + exitBox().h / 2, CENTER);
  }

  // ---------- registro ----------

  void logsFrame() {
    label(W->logs, 8, 12, LEFT);
    fill(8, 26, 304, 1, DARK);
    const struct { Box box; const char *text; } buttons[] = {
        {newerBox(), W->newer}, {olderBox(), W->older}, {backBox(), W->back}};
    for (const auto &b : buttons) {
      button(b.box);
      label(b.text, b.box.x + b.box.w / 2, b.box.y + b.box.h / 2, CENTER, DARK, PANEL, SMALL);
    }
  }

  void logs(const View &v) {
    logCount = v.logCount;
    if (!changed(0, String(logScroll) + "/" + String(v.logVersion))) return;
    fill(0, LOG_ROW_Y, WINDOW_W, LOG_ROWS * LOG_ROW_H, PANEL);
    if (!v.logCount) {
      label(W->nothingLogged, WINDOW_W / 2, 100, CENTER, DARK, PANEL, SMALL);
      return;
    }
    for (int row = 0; row < LOG_ROWS; row++) {
      const int at = v.logCount - 1 - logScroll - row; // do mais novo para o mais antigo
      if (at < 0) break;
      const LogEntry &e = v.log[at];
      const int cy = LOG_ROW_Y + row * LOG_ROW_H + LOG_ROW_H / 2;
      char meta[24], times[8];
      snprintf(meta, sizeof meta, "#%u %s", (unsigned)e.boot, duration(e.sec).c_str());
      label(meta, LOG_META_X, cy, LEFT, DARK, PANEL, SMALL);
      label(e.text, LOG_TEXT_X, cy, LEFT, DARK, PANEL, SMALL);
      if (e.count > 1) {
        snprintf(times, sizeof times, "x%u", (unsigned)e.count);
        label(times, WINDOW_W - 6, cy, RIGHT, DARK, PANEL, SMALL);
      }
    }
  }

  void settings(const View &v) {
    if (changed(0, String((uint32_t)v.brightness)))
      for (int i = 0; i < BRIGHT_STEPS; i++) fill(166 + i * 12, 52, 9, 26, i <= v.brightness ? DARK : GHOST);
    if (changed(1, String((uint32_t)look))) {
      const bool litMode = look != 0;
      const Box modes[2] = {darkBox(), litBox()};
      const char *const *names = W->modes;
      for (int i = 0; i < 2; i++) {
        const Box b = modes[i];
        const bool picked = (i == 1) == litMode;
        fill(b.x, b.y, b.w, b.h, picked ? DARK : PANEL);
        button(b);
        label(names[i], b.x + b.w / 2, b.y + b.h / 2, CENTER, picked ? PANEL : DARK, picked ? DARK : PANEL);
      }
      // Cada amostra tem a cor da luz; a que está valendo tem a borda grossa (e só vale no modo iluminado).
      for (int i = 0; i < TINT_COUNT; i++) {
        const Box b = tintBox(i);
        fill(b.x, b.y, b.w, b.h, PANEL); // limpa o que sobrou da borda grossa
        fill(b.x + 3, b.y + 3, b.w - 6, b.h - 6, LOOKS[1 + i].panel);
        frame(b.x, b.y, b.w, b.h, DARK);
        if (litMode && look == 1 + i) frame(b.x + 1, b.y + 1, b.w - 2, b.h - 2, DARK);
      }
    }
    if (changed(4, String(language))) {
      const Box b = languageBox();
      fill(b.x, b.y, b.w, b.h, PANEL);
      button(b);
      label(W->name, b.x + b.w / 2, b.y + b.h / 2, CENTER, DARK, PANEL, SMALL);
    }
    // O botão do brilho automático, e a leitura do sensor ao vivo (para acertar LDR_DARK_ADC / LDR_BRIGHT_ADC em config.h).
    if (changed(2, String(v.autoBright))) {
      const Box b = autoBox();
      fill(b.x, b.y, b.w, b.h, v.autoBright ? DARK : PANEL);
      button(b);
      label("AUTO", b.x + b.w / 2, b.y + b.h / 2, CENTER, v.autoBright ? PANEL : DARK, v.autoBright ? DARK : PANEL, SMALL);
    }
    if (changed(3, String(v.light))) {
      fill(8, MODE_Y + MODE_H / 2 + 8, 92, 16, PANEL);
      if (v.light >= 0) {
        char text[16];
        snprintf(text, sizeof text, W->light, v.light);
        label(text, 8, MODE_Y + MODE_H / 2 + 17, LEFT, DARK, PANEL, SMALL);
      }
    }
  }

  // ---------- diagnóstico: luz de injeção e códigos de falha ----------

  static constexpr int DIAG_ROWS = 5, DIAG_ROW_Y = 70, DIAG_ROW_H = 24;
  int diagScroll = 0; // quantos códigos já passaram para cima
  int diagCount = 0;  // quantos códigos há, como a tela viu da última vez

  void diagFrame() {
    label(W->diagTitle, 8, 12, LEFT);
    fill(8, 26, 304, 1, DARK);
    const struct { Box box; const char *text; } buttons[] = {
        {newerBox(), W->diagAgain}, {olderBox(), W->pairMore}, {backBox(), W->back}};
    for (const auto &b : buttons) {
      button(b.box);
      label(b.text, b.box.x + b.box.w / 2, b.box.y + b.box.h / 2, CENTER);
    }
  }

  void diagnosisScreen(const View &v) {
    static const Diagnosis none;
    const Diagnosis &d = v.diag ? *v.diag : none;
    diagCount = d.count;
    if (!changed(0, String(v.diagVersion) + "/" + String(diagScroll) + "/" + String(v.carLinked))) return;
    fill(0, 28, WINDOW_W, 174, PANEL);
    if (d.state != DIAG_DONE) { // ainda não há resposta: ou está lendo, ou não há ligação com o carro
      label(v.carLinked ? W->diagReading : W->diagNoLink, WINDOW_W / 2, 110, CENTER, DARK, PANEL, SMALL);
      return;
    }
    char text[64];
    if (d.mil < 0) {
      label(W->diagNoReply, 8, 40, LEFT);
    } else {
      label(d.mil ? W->diagMilOn : W->diagMilOff, 8, 40, LEFT);
      snprintf(text, sizeof text, W->diagCount, d.milCount);
      label(text, WINDOW_W - 8, 40, RIGHT);
    }
    char withMil[8], sinceClear[8];
    snprintf(withMil, sizeof withMil, d.kmMil < 0 ? "--" : "%ld", d.kmMil);
    snprintf(sinceClear, sizeof sinceClear, d.kmClear < 0 ? "--" : "%ld", d.kmClear);
    snprintf(text, sizeof text, W->diagKm, withMil, sinceClear);
    label(text, 8, 57, LEFT, DARK, PANEL, SMALL);
    fill(8, 66, 304, 1, DARK);

    if (!d.count) { // "nenhum código" só quando o carro respondeu; senão é "sem resposta"
      label(d.storedOk ? W->diagNone : W->diagNoReply, WINDOW_W / 2, 120, CENTER, DARK, PANEL, SMALL);
      return;
    }
    for (int row = 0; row < DIAG_ROWS && diagScroll + row < d.count; row++) {
      const Code &c = d.codes[diagScroll + row];
      const int cy = DIAG_ROW_Y + row * DIAG_ROW_H + DIAG_ROW_H / 2;
      label(c.name, 8, cy, LEFT);
      label(describe(c.name, language), 64, cy, LEFT, DARK, PANEL, SMALL);
      if (c.pending) label(W->diagPending, WINDOW_W - 6, cy, RIGHT, DARK, PANEL, SMALL);
    }
  }

  // ---------- pareamento do adaptador ----------

  // A lista dos aparelhos achados no Bluetooth: toque no adaptador para escolher.
  static Box pairRowBox(int i) { return {8, 34 + i * 32, 304, 28}; }
  static Box rescanBox() { return {8, 190, 98, 34}; }
  static Box pageBox() { return {111, 190, 98, 34}; }
  static Box pairCloseBox() { return {214, 190, 98, 34}; }
  // O teclado da senha: 3 x 4 teclas (1 a 9, apagar, 0, OK), a caixa da senha em cima e VOLTAR ao lado.
  static Box pinBox() { return {8, 34, 232, 34}; }
  static Box keyBox(int i) { return {8 + i % 3 * 80, 76 + i / 3 * 38, 74, 34}; }
  static Box keyBackBox() { return {248, 76, 64, 34}; }

  // Texto de dígitos (fonte ROW) centrado em cx, cy.
  void digits(const char *text, int cx, int cy, uint32_t ink = DARK) {
    const int width = textWidth(ROW, text);
    const int pen = cx - width / 2, top = cy - ROW.cap / 2;
    paintText(ROW, text, pen, top + ROW.cap, ink, PANEL, pen, top - 1, width, ROW.cap + ROW.drop + 2);
  }

  void pairFrame() {
    label(W->pairTitle, 8, 12, LEFT);
    fill(8, 26, 304, 1, DARK);
    const struct { Box box; const char *text; } buttons[] = {
        {rescanBox(), W->pairRescan}, {pageBox(), W->pairMore}, {pairCloseBox(), W->back}};
    for (const auto &b : buttons) {
      button(b.box);
      label(b.text, b.box.x + b.box.w / 2, b.box.y + b.box.h / 2, CENTER);
    }
  }

  void pairList(const View &v) {
    String key = String(v.pairCount) + "/" + String(v.pairFirst) + "/" + String(v.scanning);
    for (int i = 0; i < PAIR_ROWS; i++) key += String("/") + v.pairName[i] + v.pairInfo[i];
    if (!changed(0, key)) return;
    for (int i = 0; i < PAIR_ROWS; i++) {
      const Box b = pairRowBox(i);
      fill(b.x, b.y, b.w, b.h, PANEL);
      if (!v.pairName[i][0]) continue;
      button(b);
      label(v.pairName[i], b.x + 12, b.y + b.h / 2, LEFT);
      label(v.pairInfo[i], b.x + b.w - 12, b.y + b.h / 2, RIGHT, DARK, PANEL, SMALL);
    }
    fill(8, 164, 304, 20, PANEL);
    const char *status = v.scanning ? W->pairScanning : v.pairCount ? W->pairPick : W->pairNone;
    label(status, 160, 174, CENTER, DARK, PANEL, SMALL);
  }

  void keypadFrame() {
    fill(8, 26, 304, 1, DARK);
    button(pinBox());
    for (int i = 0; i < 12; i++) {
      const Box b = keyBox(i);
      button(b);
      const int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
      if (i == 9) label("<", cx, cy, CENTER);
      else if (i == 11) label("OK", cx, cy, CENTER);
      else digits(i == 10 ? "0" : String(i + 1).c_str(), cx, cy);
    }
    button(keyBackBox());
    label(W->back, keyBackBox().x + keyBackBox().w / 2, keyBackBox().y + keyBackBox().h / 2, CENTER);
  }

  void keypad(const View &v) {
    if (changed(0, String(v.pairTitle))) {
      fill(8, 2, 300, 22, PANEL);
      label(v.pairTitle, 8, 12, LEFT);
    }
    // A caixa da senha: os dígitos, ou o que está acontecendo com a conexão.
    if (changed(1, String(v.pairState) + "/" + v.pairPin)) {
      const Box b = pinBox();
      fill(b.x + 2, b.y + 2, b.w - 4, b.h - 4, PANEL);
      const int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
      if (v.pairState == 1) label(W->pairConnecting, cx, cy, CENTER, DARK, PANEL, SMALL);
      else if (v.pairState == 3) label(W->pairFailed, cx, cy, CENTER, DARK, PANEL, SMALL);
      else if (v.pairPin[0]) digits(v.pairPin, cx, cy);
      else label(W->pairPin, cx, cy, CENTER, GHOST, PANEL, SMALL);
    }
  }

  // ---------- tela 3: todos os dados ----------

  static int cellX(int i) { return 6 + i % COLUMNS * CELL_STEP_X; }
  static int cellY(int i) { return 6 + i / COLUMNS * CELL_STEP_Y; }

  void fullFrame() {
    const char *const *names = W->cells;
    for (int i = 0; i < 12; i++) {
      frame(cellX(i), cellY(i), CELL_W, CELL_H, DARK);
      if (i != 1) label(names[i], cellX(i) + CELL_W / 2, cellY(i) + 9, CENTER, DARK, PANEL, SMALL);
    }
  }

  void cell(int i, const String &value, uint32_t color = DARK) {
    readout(i, value, cellX(i) + CELL_W / 2, cellY(i) + 17, ROW, 92, CENTER, color);
  }

  void full(const View &v) {
    cell(0, number(v.coolant));
    cell(1, number(v.oil));
    flagLabel(12, W->oilC, cellX(1) + CELL_W / 2, cellY(1) + 9, 56, v.oilCold, SMALL);
    cell(2, number(v.intake));
    cell(3, number(v.o2Post, 2));
    cell(4, number(v.volts, 1));
    cell(5, number(v.fuel));
    cell(6, number(v.load));
    cell(7, number(v.advance));
    cell(8, number(v.o2Pre, 2));
    cell(9, signedNumber(v.shortTrim));
    cell(10, signedNumber(v.longTrim));
    cell(11, duration(v.runtime));
    statusBar(v);
  }
};
