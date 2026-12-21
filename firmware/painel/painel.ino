// Painel do Sandero R.S. para ESP32-2432S028 com adaptador ELM327 Bluetooth.
// Toque curto troca de tela. Toque longo abre os ajustes (brilho, fundo, calibrar marchas).
// Ligar a placa com o dedo na tela entra no modo demonstração (sem carro).
#include <BluetoothSerial.h>
#include <Preferences.h>
#include "config.h"
#include "obd.h"
#include "gear.h"
#include "board.h"
#include "lang.h"
#include "screens.h"
#include "log.h"

constexpr uint32_t COMMAND_TIMEOUT_MS = 1500;
constexpr uint32_t RESET_TIMEOUT_MS = 6000;   // o ATZ reinicia o chip do adaptador
constexpr uint32_t SEARCH_TIMEOUT_MS = 20000; // o primeiro pedido procura o protocolo
constexpr uint32_t RETRY_MS = 3000;
constexpr int JOURNAL_FORMAT = 2; // muda quando o jeito de escrever o registro muda: o antigo é apagado
constexpr bool LIGHT_DEBUG = false; // true: escreve a leitura do sensor de luz na serial (atrapalha ler o resto)
constexpr uint32_t FRAME_MS = 50;
constexpr uint32_t BLINK_MS = 100;
constexpr uint32_t LONG_PRESS_MS = 1500;
constexpr uint32_t SETTINGS_IDLE_MS = 30000; // sem toque, os ajustes fecham e voltam aos dados
constexpr int BRIGHT_AUTO_STEP = 4;          // no AUTO o brilho só muda quando a diferença passa disso (sem tremer)
constexpr int MIN_BACKLIGHT = 10;            // o menor brilho ainda deixa a tela legível
constexpr uint32_t OBD_STACK = 8192;
constexpr int MAX_FAILURES = 5; // respostas perdidas seguidas antes de reconectar

constexpr uint32_t JOURNAL_SAVE_MS = 10000;          // um registro novo vai para a flash depois deste tempo
constexpr uint32_t JOURNAL_REPEAT_SAVE_MS = 600000;  // só a contagem de repetições muda: salva bem mais raro, para não gastar a flash

// O estado da ligação e, se falhou, o motivo. O texto de cada um (curto: cabe ao lado da marca) está em
// lang.h, na mesma ordem (Words::link).
enum Link { LINK_CONNECTING, LINK_UP, LINK_DEMO, WHY_NO_ADAPTER, WHY_NO_ANSWER, WHY_NO_IGNITION, WHY_DROPPED, LINK_UNPAIRED };

Board lcd;
Screens screens(lcd);
BluetoothSerial bt;
Preferences store;
GearBox gearbox;

// Compartilhado entre a leitura do carro (núcleo 0) e a tela (núcleo 1).
struct CarData : Values {
  int link = LINK_CONNECTING; // um Link
};
CarData car;
portMUX_TYPE carLock = portMUX_INITIALIZER_UNLOCKED;
bool demo = false;

// O registro do que aconteceu com a ligação. Escreve o núcleo 0 (leitura do carro), lê o núcleo 1 (tela).
Journal journal;
portMUX_TYPE journalLock = portMUX_INITIALIZER_UNLOCKED;
uint16_t bootCount = 0;
volatile bool journalNew = false, journalRepeated = false; // o que ainda não foi para a flash
int lastReason = LINK_CONNECTING; // o motivo da última falha; só o núcleo 0 mexe
volatile bool wantAll = false; // a tela com todos os dados está aberta

// Diagnóstico (luz de injeção e códigos): a tela pede, o núcleo 0 lê entre uma volta e outra, sob diagLock.
Diagnosis diagnosis;
portMUX_TYPE diagLock = portMUX_INITIALIZER_UNLOCKED;
volatile bool diagRequest = false;
volatile uint32_t diagVersion = 0;

// O adaptador Bluetooth: escolhido na tela de pareamento e guardado na flash (endereço e senha). Sem ele a placa
// não procura nada sozinha: abre a tela de pareamento. "adapter" é lido pelo núcleo 0 e escrito por ele ao conectar.
// Etapas da última tentativa de conexão: 1 funcionou, 0 falhou, -1 nem tentou (a anterior já tinha funcionado).
struct LinkTry { int secure = -1, open = -1; };
struct Found { char name[24]; uint8_t address[6]; };
constexpr int MAX_FOUND = 32; // tudo que a busca achar (4 por página na tela)
struct Adapter { bool set = false; uint8_t address[6] = {}; char pin[PIN_MAX + 1] = ""; char name[24] = ""; };
Adapter adapter;
portMUX_TYPE pairLock = portMUX_INITIALIZER_UNLOCKED;
struct Pairing {
  Found list[MAX_FOUND] = {};
  int count = 0;                                      // sob pairLock
  volatile bool scanRequest = false;                  // a tela pede uma busca nova
  volatile bool connectRequest = false;               // a tela pede para conectar em "chosen" com "pin"
  volatile bool scanning = false;
  volatile uint32_t scanEnded = 0;                    // millis() do fim da última busca
  volatile int state = 0;                             // 0 livre, 1 conectando, 2 conectou (a tela guarda), 3 falhou
  Found chosen = {};
  char pin[PIN_MAX + 1] = "";
} pairing;

// O que se lê em rodízio. Com menos itens, cada um atualiza mais vezes.
constexpr uint8_t SIMPLE_PIDS[] = {obd::COOLANT, obd::OIL, obd::VOLTS, obd::FUEL};
constexpr uint8_t ALL_PIDS[] = {obd::COOLANT, obd::OIL,     obd::INTAKE,     obd::O2_POST,
                                obd::VOLTS,   obd::FUEL,    obd::LOAD,       obd::ADVANCE,
                                obd::O2_PRE,  obd::SHORT_TRIM, obd::LONG_TRIM, obd::RUNTIME};

void setLink(int state) {
  portENTER_CRITICAL(&carLock);
  car = CarData(); // sem ligação não há valor antigo na tela
  car.link = state;
  portEXIT_CRITICAL(&carLock);
}

void note(const char *text) {
  portENTER_CRITICAL(&journalLock);
  const Journal::Change change = journal.add(bootCount, millis() / 1000, text);
  portEXIT_CRITICAL(&journalLock);
  (change == Journal::NEW ? journalNew : journalRepeated) = true;
}

// A ligação falhou: a tela mostra 'why' (e continua mostrando durante a próxima tentativa) e o registro guarda o detalhe.
void fail(int why, const char *detail) {
  lastReason = why;
  setLink(why);
  note(detail);
}

bool ask(const String &command, std::string &reply, uint32_t timeout = COMMAND_TIMEOUT_MS) {
  reply.clear();
  if (!obd::readOnly(command.c_str())) return false;
  while (bt.available()) bt.read(); // sobra de uma resposta atrasada
  bt.print(command + "\r");
  const uint32_t start = millis();
  while (millis() - start < timeout) {
    if (!bt.available()) {
      delay(1);
      continue;
    }
    const char c = (char)bt.read();
    if (c == '>') return true;
    reply += c;
  }
  return false;
}

bool askOrFail(const String &command, std::string &reply, uint32_t timeout = COMMAND_TIMEOUT_MS) {
  if (ask(command, reply, timeout)) return true;
  char detail[LOG_TEXT];
  snprintf(detail, sizeof detail, W->noteNoAnswer, command.c_str());
  fail(WHY_NO_ANSWER, detail);
  return false;
}

// Média móvel pelo tempo decorrido, igual em qualquer ritmo de leitura.
float smoothedFuel(float previous, float value) {
  static uint32_t last = 0;
  const uint32_t now = millis();
  const float weight = min(1.0f, (now - last) / FUEL_SMOOTH_MS);
  last = now;
  return isnan(previous) ? value : previous + (value - previous) * weight;
}

void storeValue(const obd::Reading &r) {
  const float value = obd::decode(r);
  const float fuel = r.pid == obd::FUEL ? smoothedFuel(car.fuel, value) : NAN; // só este núcleo escreve em car
  portENTER_CRITICAL(&carLock);
  switch (r.pid) {
    case obd::RPM: car.rpm = value; break;
    case obd::SPEED: car.speed = value; break;
    case obd::COOLANT: car.coolant = value; break;
    case obd::OIL: car.oil = value; break;
    case obd::INTAKE: car.intake = value; break;
    case obd::AMBIENT: car.ambient = value; break;
    case obd::VOLTS: car.volts = value; break;
    case obd::FUEL: car.fuel = fuel; break;
    case obd::LOAD: car.load = value; break;
    case obd::ADVANCE: car.advance = value; break;
    case obd::O2_PRE: car.o2Pre = value; break;
    case obd::O2_POST: car.o2Post = value; break;
    case obd::SHORT_TRIM: car.shortTrim = value; break;
    case obd::LONG_TRIM: car.longTrim = value; break;
    case obd::RUNTIME: car.runtime = value; break;
  }
  portEXIT_CRITICAL(&carLock);
}

int request(const String &command) {
  std::string reply;
  if (!ask(command, reply)) return 0;
  const auto readings = obd::parseReply(reply);
  for (const auto &r : readings) storeValue(r);
  return readings.size();
}

String pidCommand(uint8_t pid) {
  char text[8];
  snprintf(text, sizeof text, "01%02X", pid);
  return text;
}

void publishDiagnosis(const Diagnosis &result) {
  portENTER_CRITICAL(&diagLock);
  diagnosis = result;
  portEXIT_CRITICAL(&diagLock);
  diagVersion = diagVersion + 1;
}

// Uma linha no REGISTRO com o resultado, para dar para ler depois.
void noteDiagnosis(const Diagnosis &result) {
  char text[LOG_TEXT];
  if (result.count) {
    String names;
    for (int i = 0; i < result.count; i++) names += String(i ? " " : "") + result.codes[i].name;
    snprintf(text, sizeof text, W->noteCodes, names.c_str());
  } else {
    snprintf(text, sizeof text, "%s", result.storedOk ? W->noteNoCodes : W->noteDiagFailed);
  }
  note(text);
}

// Só leitura: status da luz (0101), códigos confirmados (03) e pendentes (07) e os dois contadores de km.
void readDiagnosis() {
  std::string status, stored, pending, withMil, sinceClear;
  ask("0101", status);
  ask("03", stored);
  ask("07", pending);
  ask("0121", withMil);
  ask("0131", sinceClear);
  const Diagnosis result = diagnose(status, stored, pending, withMil, sinceClear);
  publishDiagnosis(result);
  noteDiagnosis(result);
}

// Uma sessão inteira com o adaptador; volta quando a ligação cai.
void session() {
  std::string reply;
  if (!askOrFail("ATZ", reply, RESET_TIMEOUT_MS)) return;
  for (const char *setup : {"ATE0", "ATL0", "ATS0", "ATH0", "ATSP0"})
    if (!askOrFail(setup, reply)) return;

  static bool supported[256];
  memset(supported, 0, sizeof supported);
  for (int base = 0; base <= 0x40; base += obd::PID_BLOCK) {
    if (base && !supported[base]) break;
    if (!askOrFail(pidCommand(base), reply, SEARCH_TIMEOUT_MS)) return;
    for (const auto &r : obd::parseReply(reply))
      if (r.pid == base) obd::addSupported(r, supported);
  }
  if (!supported[obd::RPM]) {
    fail(WHY_NO_IGNITION, W->noteNoIgnition);
    return;
  }
  portENTER_CRITICAL(&carLock);
  car.link = LINK_UP;
  portEXIT_CRITICAL(&carLock);
  lastReason = LINK_CONNECTING;
  char protocol[LOG_TEXT] = "?";
  if (ask("ATDP", reply)) { // o protocolo que o carro escolheu (CAN, KWP...) é o dado que mais ajuda a entender uma leitura ruim
    String text = String(reply.c_str());
    text.trim();
    const int open = text.indexOf('('), close = text.indexOf(')');
    if (open >= 0 && close > open) text = text.substring(open + 1, close); // "ISO 15765-4 (CAN 11/500)" -> "CAN 11/500"
    else if (text.startsWith("AUTO, ")) text.remove(0, 6);
    if (text.length()) snprintf(protocol, sizeof protocol, "%.14s", text.c_str());
  }
  char connected[LOG_TEXT];
  snprintf(connected, sizeof connected, W->noteConnected, protocol);
  note(connected);
  const uint32_t linkedAt = millis();

  // RPM e velocidade não vão para a tela: servem para a marcha e a luz de troca.
  const bool together = request("010C0D") == 2; // pedido múltiplo só funciona em CAN
  size_t next = 0;
  int failures = 0;

  while (bt.connected() && failures < MAX_FAILURES && !pairing.scanRequest && !pairing.connectRequest) {
    if (diagRequest) {
      diagRequest = false;
      readDiagnosis();
      continue;
    }
    bool ok;
    if (together) {
      ok = request("010C0D") > 0;
    } else {
      ok = request("010C1") > 0;
      request("010D1");
    }
    const uint8_t pid = wantAll ? ALL_PIDS[next % sizeof ALL_PIDS] : SIMPLE_PIDS[next % sizeof SIMPLE_PIDS];
    next++;
    // a sonda de antes do catalisador oscila depressa: na tela com todos os dados ela é pedida em toda volta
    if (wantAll && supported[obd::O2_PRE] && pid != obd::O2_PRE) request(pidCommand(obd::O2_PRE) + "1");
    if (supported[pid]) {
      request(pidCommand(pid) + "1");
    } else if (pid == obd::VOLTS && ask("ATRV", reply)) {
      const float volts = atof(reply.c_str()); // o adaptador mede a tensão da tomada
      portENTER_CRITICAL(&carLock);
      if (volts > 0) car.volts = volts;
      portEXIT_CRITICAL(&carLock);
    }
    failures = ok ? 0 : failures + 1;
  }
  if (pairing.scanRequest || pairing.connectRequest) return;
  if (!bt.connected()) {
    char dropped[LOG_TEXT];
    snprintf(dropped, sizeof dropped, W->noteBtDropped, (int)((millis() - linkedAt) / 1000));
    fail(WHY_DROPPED, dropped);
  } else {
    char detail[LOG_TEXT];
    snprintf(detail, sizeof detail, W->noteLostReplies, MAX_FAILURES);
    fail(WHY_NO_ANSWER, detail);
  }
}

// Abre a ligação com o adaptador pelo endereço, na mesma ordem do app de diagnóstico do celular (MainActivity.connect):
// primeiro a conexão segura (autenticada, com a senha) e, se falhar, a aberta, porque vários clones só aceitam a segunda.
constexpr int SCAN_MS = 10240;

// A placa é quem procura o adaptador: ninguém precisa achá-la nem conectar nela. A biblioteca a deixa visível ao
// iniciar, ao buscar e ao conectar; depois de cada um desses passos ela é escondida de novo.
void hideFromOthers() {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  esp_bt_gap_set_scan_mode(ESP_BT_SCAN_MODE_NONE);
#else
  esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
#endif
}

bool openLink(uint8_t address[6], const char *pin, LinkTry &tried) {
  bt.setPin(pin);
  tried = LinkTry();
  tried.secure = bt.connect(address, 0, (esp_spp_sec_t)(ESP_SPP_SEC_ENCRYPT | ESP_SPP_SEC_AUTHENTICATE)) ? 1 : 0;
  Serial.printf("BT: conexao segura %s\n", tried.secure ? "ok" : "falhou");
  if (!tried.secure) {
    tried.open = bt.connect(address, 0, ESP_SPP_SEC_NONE) ? 1 : 0;
    Serial.printf("BT: conexao aberta %s\n", tried.open ? "ok" : "falhou");
  }
  hideFromOthers();
  return tried.secure == 1 || tried.open == 1;
}

// Uma linha só para a tentativa que falhou: o nome e o que cada etapa deu (o REGISTRO junta as repetidas).
void noteLinkFailed(const char *name, const LinkTry &tried) {
  auto word = [](int step) { return step > 0 ? W->stepOk : step == 0 ? W->stepNo : W->stepSkipped; };
  char text[LOG_TEXT];
  snprintf(text, sizeof text, W->noteLinkTry, name, word(tried.secure), word(tried.open));
  note(text);
}

// Varre o Bluetooth e guarda a lista (os que parecem adaptador primeiro).
void scanForAdapters() {
  pairing.scanning = true;
  Serial.println("BT: buscando aparelhos...");
  // discoverAsync em vez de discover: a biblioteca deixa a placa visível ao buscar; aqui ela é escondida logo em seguida.
  const bool started = bt.discoverAsync(nullptr, SCAN_MS);
  hideFromOthers();
  if (started) delay(SCAN_MS + 500);
  bt.discoverAsyncStop();
  BTScanResults *found = started ? bt.getScanResults() : nullptr;
  const int count = found ? found->getCount() : 0;
  Serial.printf("BT: busca terminou, %d aparelho(s)%s\n", count, found ? "" : " (busca recusada: ja conectou antes?)");
  for (int i = 0; i < count; i++) {
    BTAdvertisedDevice *device = found->getDevice(i);
    Serial.printf("BT:   %s  %s\n", device->getAddress().toString().c_str(), device->getName().c_str());
  }
  static Found local[MAX_FOUND];
  int n = 0;
  for (int i = 0; i < count && n < MAX_FOUND; i++) { // tudo que a busca achou, na ordem em que achou: sem filtro nem escolha
    BTAdvertisedDevice *device = found->getDevice(i);
    const std::string name = device->getName();
    Found &f = local[n++];
    memcpy(f.address, device->getAddress().getNative(), 6);
    if (name.empty()) // aparelho sem nome: mostra o endereço
      snprintf(f.name, sizeof f.name, "%02X:%02X:%02X:%02X:%02X:%02X", f.address[0], f.address[1], f.address[2], f.address[3],
               f.address[4], f.address[5]);
    else
      snprintf(f.name, sizeof f.name, "%s", name.c_str());
  }
  portENTER_CRITICAL(&pairLock);
  memcpy(pairing.list, local, sizeof local);
  pairing.count = n;
  portEXIT_CRITICAL(&pairLock);
  // o que a busca viu vai para o REGISTRO: dá para conferir na própria tela, sem notebook
  char seen[LOG_TEXT];
  if (n == 0) snprintf(seen, sizeof seen, "%s", W->noteNothingSeen);
  else snprintf(seen, sizeof seen, W->noteSeen, n, local[0].name);
  note(seen);
  pairing.scanEnded = millis();
  pairing.scanning = false;
}

// A tela pediu para conectar no aparelho escolhido, com a senha digitada. Se conectar, o adaptador fica guardado.
bool tryChosen() {
  pairing.state = 1;
  uint8_t address[6];
  char pin[PIN_MAX + 1];
  memcpy(address, pairing.chosen.address, 6);
  snprintf(pin, sizeof pin, "%s", pairing.pin[0] ? pairing.pin : "1234"); // sem senha digitada: a mais comum
  Serial.printf("BT: conectando em %s com senha de %d digitos\n", pairing.chosen.name, (int)strlen(pin));
  LinkTry tried;
  if (!openLink(address, pin, tried)) {
    noteLinkFailed(pairing.chosen.name, tried);
    pairing.state = 3;
    return false;
  }
  portENTER_CRITICAL(&pairLock);
  memcpy(adapter.address, address, 6);
  snprintf(adapter.pin, sizeof adapter.pin, "%s", pin);
  snprintf(adapter.name, sizeof adapter.name, "%s", pairing.chosen.name);
  adapter.set = true;
  portEXIT_CRITICAL(&pairLock);
  pairing.state = 2; // a tela guarda na flash e volta aos dados
  return true;
}

void obdTask(void *) {
  bt.begin("Painel RS", true); // true: o ESP32 é quem chama o adaptador
  delay(800);                  // a biblioteca se torna visível quando termina de iniciar: espera para esconder depois
  hideFromOthers();
  for (;;) {
    if (pairing.scanRequest) {
      pairing.scanRequest = false;
      scanForAdapters();
      continue;
    }
    bool linked = false;
    if (pairing.connectRequest) {
      pairing.connectRequest = false;
      linked = tryChosen();
      if (!linked) continue; // a tela mostra que falhou e já pode tentar de novo
    } else if (!adapter.set) { // nada guardado: espera o pareamento, sem procurar sozinha
      if (lastReason != LINK_UNPAIRED) {
        lastReason = LINK_UNPAIRED;
        setLink(LINK_UNPAIRED);
      }
      delay(200);
      continue;
    } else {
      setLink(lastReason); // durante a nova tentativa continua aparecendo por que a anterior falhou
      uint8_t address[6];
      char pin[PIN_MAX + 1];
      portENTER_CRITICAL(&pairLock);
      memcpy(address, adapter.address, 6);
      snprintf(pin, sizeof pin, "%s", adapter.pin);
      portEXIT_CRITICAL(&pairLock);
      LinkTry tried;
      linked = openLink(address, pin, tried);
      if (!linked) {
        lastReason = WHY_NO_ADAPTER;
        setLink(WHY_NO_ADAPTER);
        noteLinkFailed(adapter.name, tried);
      }
    }
    if (linked) {
      session();
      bt.disconnect();
    }
    delay(RETRY_MS);
  }
}

// Dados de mentira para ver as telas em casa.
CarData demoData(uint32_t now) {
  static const float perKmh[GearBox::GEARS] = {125, 80, 58, 46, 38, 32};
  const int gear = (now / 4000) % GearBox::GEARS;
  CarData d;
  d.rpm = 2600 + (now % 4000) * 1.1f; // vai a 7000: passa pelo aviso de troca e pelo corte
  d.speed = roundf(d.rpm / perKmh[gear]);
  // A cada 8 s muda o cenário, para ver os símbolos: 0 tudo normal, 1 tanque, 2 água + bateria + tanque, 3 óleo + bateria.
  const int scene = (now / 8000) % 4;
  d.coolant = scene == 2 ? 110 : 90;
  d.oil = scene == 3 ? 135 : 55 + (now / 500) % 40; // fora do cenário 3, sobe de frio a quente para ver o aviso entrar e sair
  d.intake = 34;
  d.ambient = 30;
  d.volts = scene == 2 ? 11.6f : scene == 3 ? 15.5f : 14.1f;
  d.fuel = scene == 1 || scene == 2 ? 7 : 86;
  d.load = 41;
  d.advance = 4;
  d.o2Pre = 0.45f + 0.35f * sinf(now / 300.0f); // a de antes do catalisador oscila
  d.o2Post = 0.66f;                             // a de depois fica quase parada
  d.shortTrim = -3;
  d.longTrim = 2;
  d.runtime = now / 1000;
  d.link = LINK_DEMO;
  return d;
}

void saveGears() {
  store.putBytes("ratio", gearbox.ratio, sizeof gearbox.ratio);
  store.putInt("known", GearBox::GEARS);
}

// Brilho e fundo escolhidos nos ajustes; ficam guardados para a próxima vez que ligar.
int brightnessStep = Screens::BRIGHT_STEPS - 1;
uint32_t lastTouch = 0;
int page = 0; // a tela de dados escolhida; fica guardada para a próxima vez que ligar
bool backlit = true;   // fundo iluminado (true) ou apagado (false): só quem escolhe é o dono, o sensor não mexe
bool autoBright = false; // brilho automático: o sensor de luz ajusta o brilho da tela
int lightRaw = -1;     // sensor de luz, suavizado (0 a 4095); -1 antes da primeira leitura
float lightSmooth = 0; // a média das últimas amostras, em decimais
int lightInstant = 0;  // a última leitura, sem média (só para o registro na COM)
int lightPercent = 100; // a mesma leitura como claridade: 0 escuro, 100 sol
int tint = 0;        // a cor da luz, quando iluminado: 0 a TINT_COUNT - 1

void showPage(int which) {
  page = which % Screens::COUNT;
  store.putInt("page", page);
  screens.show(page);
}

int appliedLevel = -1; // o brilho que está na luz da tela agora

// O brilho escolhido nos ajustes; no AUTO ele é o teto com luz e cai para NIGHT_BRIGHT_PERCENT no escuro.
int targetLevel() {
  int level = BRIGHTNESS * (brightnessStep + 1) / Screens::BRIGHT_STEPS;
  if (autoBright)
    level = level * (NIGHT_BRIGHT_PERCENT + (100 - NIGHT_BRIGHT_PERCENT) * lightPercent / 100) / 100;
  return max(MIN_BACKLIGHT, level);
}

void applyBrightness() {
  appliedLevel = targetLevel();
  screens.setBacklight(appliedLevel);
}

void saveSettings() {
  store.putInt("bright", brightnessStep);
  store.putInt("backlit", backlit);
  store.putInt("autobr", autoBright);
  store.putInt("tint", tint);
  store.putInt("lang", language);
}

void changeBrightness(int by) {
  brightnessStep = constrain(brightnessStep + by, 0, Screens::BRIGHT_STEPS - 1);
  applyBrightness();
  saveSettings();
}

// O fundo é o apagado (índice 0 da paleta) ou uma das cores da luz (índices 1 em diante).
void applyLook() {
  screens.setLook(backlit ? 1 + tint : 0);
}

void changeLook() {
  applyLook();
  saveSettings();
  screens.show(Screens::SETTINGS); // as cores mudam, então desenha tudo de novo
}

// O pareamento visto da tela (núcleo 1): a página da lista, o aparelho escolhido e a senha que se digita.
int pairFirst = 0;
char pinText[PIN_MAX + 1] = "";

void openPairing() {
  pairFirst = 0;
  pairing.scanRequest = true;
  screens.show(Screens::PAIR_LIST);
}

void saveAdapter() {
  uint8_t address[6];
  char pin[PIN_MAX + 1], name[24];
  portENTER_CRITICAL(&pairLock);
  memcpy(address, adapter.address, 6);
  memcpy(pin, adapter.pin, sizeof pin);
  memcpy(name, adapter.name, sizeof name);
  portEXIT_CRITICAL(&pairLock);
  store.putBytes("amac", address, sizeof address);
  store.putString("apin", pin);
  store.putString("aname", name);
}

void fillPairView(View &v) {
  v.scanning = pairing.scanning;
  v.pairState = pairing.state;
  v.pairFirst = pairFirst;
  portENTER_CRITICAL(&pairLock);
  v.pairCount = pairing.count;
  for (int i = 0; i < PAIR_ROWS; i++) {
    const int at = pairFirst + i;
    if (at >= pairing.count) break;
    const uint8_t *a = pairing.list[at].address;
    snprintf(v.pairName[i], sizeof v.pairName[i], "%s", pairing.list[at].name);
    snprintf(v.pairInfo[i], sizeof v.pairInfo[i], "%02X:%02X:%02X", a[3], a[4], a[5]);
  }
  portEXIT_CRITICAL(&pairLock);
  snprintf(v.pairPin, sizeof v.pairPin, "%s", pinText);
  snprintf(v.pairTitle, sizeof v.pairTitle, "%s", pairing.chosen.name);
}

// A tela pede uma leitura nova. Na demonstração não há carro: respostas de mentira passam pela mesma interpretação.
uint32_t diagAskedAt = 0;
void requestDiagnosis() {
  Diagnosis reading;
  reading.state = DIAG_READING;
  publishDiagnosis(reading);
  diagAskedAt = millis();
  diagRequest = true;
}

void handleTap(int32_t x, int32_t y, float speed) {
  const Screens::Tap tap = screens.tap(x, y);
  if (tap >= Screens::PICK_TINT_0) {
    tint = tap - Screens::PICK_TINT_0;
    backlit = true; // escolher uma cor liga a luz
    changeLook();
    return;
  }
  switch (tap) {
    case Screens::DIM: changeBrightness(-1); break;
    case Screens::BRIGHTEN: changeBrightness(+1); break;
    case Screens::PICK_DARK: backlit = false; changeLook(); break;
    case Screens::PICK_LIT: backlit = true; changeLook(); break;
    case Screens::TOGGLE_AUTO:
      autoBright = !autoBright;
      applyBrightness();
      saveSettings();
      screens.show(Screens::SETTINGS); // desenha o botão de novo
      break;
    case Screens::CALIBRATE:
      if (demo || speed > 0) break; // só com o carro parado
      gearbox.startCalibration();
      screens.show(0);
      break;
    case Screens::NEXT_LANGUAGE:
      setLanguage((language + 1) % LANG_COUNT);
      saveSettings();
      screens.show(Screens::SETTINGS); // desenha os ajustes de novo, já no idioma novo
      break;
    case Screens::PAIR_RESET: // esquece o adaptador e recomeça: ao ligar de novo a placa abre o pareamento
      if (demo) break;
      store.remove("amac");
      store.remove("apin");
      store.remove("aname");
      delay(100);
      ESP.restart();
      break;
    case Screens::PAIR_RESCAN:
      pairFirst = 0;
      pairing.scanRequest = true;
      break;
    case Screens::PAIR_PAGE:
      pairFirst = pairFirst + PAIR_ROWS < pairing.count ? pairFirst + PAIR_ROWS : 0;
      break;
    case Screens::PAIR_CLOSE: screens.show(page); break;
    case Screens::KEY_BACK: screens.show(Screens::PAIR_LIST); break;
    case Screens::KEY_DEL:
      if (pinText[0]) pinText[strlen(pinText) - 1] = 0;
      if (pairing.state == 3) pairing.state = 0;
      break;
    case Screens::KEY_OK:
      if (pairing.state != 1) { // senha vazia vale: a conexão sem autenticação não pede nenhuma
        snprintf(pairing.pin, sizeof pairing.pin, "%s", pinText);
        pairing.connectRequest = true;
      }
      break;
    case Screens::OPEN_LOGS: screens.show(Screens::LOGS); break;
    case Screens::OPEN_DIAG: screens.show(Screens::DIAG); requestDiagnosis(); break;
    case Screens::DIAG_READ: requestDiagnosis(); break;
    case Screens::BACK: screens.show(Screens::SETTINGS); break;
    case Screens::EXIT: screens.show(page); break;
    default:
      if (tap >= Screens::PAIR_ROW_0 && tap < Screens::PAIR_ROW_0 + PAIR_ROWS) { // escolheu um aparelho da lista
        const int index = pairFirst + (tap - Screens::PAIR_ROW_0);
        bool picked = false;
        portENTER_CRITICAL(&pairLock);
        if (index < pairing.count) {
          pairing.chosen = pairing.list[index];
          picked = true;
        }
        portEXIT_CRITICAL(&pairLock);
        if (picked) {
          pinText[0] = 0;
          pairing.state = 0;
          screens.show(Screens::PAIR_PIN);
        }
      } else if (tap >= Screens::KEY_0 && tap <= Screens::KEY_9) { // um dígito da senha
        const size_t length = strlen(pinText);
        if (length < PIN_MAX) {
          pinText[length] = (char)('0' + (tap - Screens::KEY_0));
          pinText[length + 1] = 0;
        }
        if (pairing.state == 3) pairing.state = 0;
      }
      break; // NONE e PICK_TINT_0 (tratado acima)
  }
}

// O registro vai para a flash de tempos em tempos, e só quando mudou.
void saveJournal(uint32_t now) {
  static uint32_t lastSave = 0;
  const bool fresh = journalNew && now - lastSave >= JOURNAL_SAVE_MS;
  const bool counted = journalRepeated && now - lastSave >= JOURNAL_REPEAT_SAVE_MS;
  if (!fresh && !counted) return;
  static Journal copy;
  portENTER_CRITICAL(&journalLock);
  copy = journal;
  portEXIT_CRITICAL(&journalLock);
  journalNew = journalRepeated = false;
  lastSave = now;
  store.putBytes("log", copy.entries, copy.size * sizeof(LogEntry));
}

// Lê o sensor de luz sem atraso: em vez de uma média no tempo (que deixava o brilho lento), cada leitura
// já é a média de LIGHT_SAMPLES amostras seguidas, que tira o ruído do ADC; BRIGHT_AUTO_STEP segura o resto.
constexpr int ADC_MAX = 4095;
constexpr int LIGHT_SAMPLES = 16;
constexpr uint32_t LIGHT_PRINT_MS = 1000;
void readLight(bool boot = false) {
  (void)boot;
  int sum = 0;
  for (int i = 0; i < LIGHT_SAMPLES; i++) sum += analogRead(LDR_PIN);
  lightInstant = sum / LIGHT_SAMPLES;
  lightSmooth = (float)sum / LIGHT_SAMPLES;
  lightRaw = lroundf(lightSmooth);
  // Claridade em %: 0 no LDR_DARK_ADC e 100 no LDR_BRIGHT_ADC. Em escala de log, porque o sensor é muito mais sensível
  // no escuro (0 a ~100) do que no claro: linear, a diferença entre quarto escuro e luz acesa ficaria numa fatia de 1 %.
  const float dark = log1pf(LDR_DARK_ADC), bright = log1pf(LDR_BRIGHT_ADC);
  lightPercent = constrain((int)lroundf((log1pf(lightRaw) - dark) * 100.0f / (bright - dark)), 0, 100);
}

// No AUTO o brilho da tela acompanha a claridade; só o brilho, o fundo e a cor continuam o que o dono escolheu.
// Fora do AUTO só lê o sensor (os ajustes mostram o número).
void autoLight(uint32_t now) {
  readLight();
  static uint32_t lastPrint = 0;
  if (LIGHT_DEBUG && now - lastPrint >= LIGHT_PRINT_MS) { // para acertar LDR_DARK_ADC / LDR_BRIGHT_ADC lendo a COM da placa
    lastPrint = now;
    Serial.printf("luz agora=%d media=%d claridade=%d%% auto=%d\n", lightInstant, lightRaw, lightPercent, autoBright);
  }
  if (autoBright && abs(targetLevel() - appliedLevel) >= BRIGHT_AUTO_STEP) applyBrightness();
}

void handleTouch(uint32_t now, float speed) {
  static bool down = false, handled = false;
  static uint32_t since = 0;
  static int32_t lastX = 0, lastY = 0;
  int32_t x, y;
  const bool touched = lcd.getTouch(&x, &y);
  const bool inSettings = screens.inMenu(); // os ajustes e o registro: toque curto aperta botão
  if (touched) {
    lastX = x;
    lastY = y;
    lastTouch = now;
  }
  if (touched && !down) {
    since = now;
    handled = false;
    screens.press(x, y); // ponto de feedback no lugar do toque
  }
  if (touched && !handled && !inSettings && now - since >= LONG_PRESS_MS) {
    handled = true;
    screens.show(Screens::SETTINGS);
  }
  if (!touched && down) screens.release(); // tira o ponto antes de qualquer ação
  if (!touched && down && !handled) {
    if (inSettings) handleTap(lastX, lastY, speed);
    else showPage(screens.current() + 1);
  }
  const bool closesWhenIdle = screens.current() == Screens::SETTINGS || screens.current() == Screens::LOGS;
  if (closesWhenIdle && now - lastTouch > SETTINGS_IDLE_MS) screens.show(page);
  down = touched;
}

void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.setRotation(1); // deitada, 320 x 240
  uint16_t touchCal[8];
  memcpy(touchCal, TOUCH_CAL, sizeof touchCal);
  lcd.setTouchCalibrate(touchCal);
  int32_t x, y;
  delay(200);
  demo = lcd.getTouch(&x, &y);
  while (lcd.getTouch(&x, &y)) delay(20);

  store.begin("painel", false);
  setLanguage(store.getInt("lang", LANG_PT));
  // Calibração feita no carro, se houver e estiver completa; senão fica a tabela de fábrica.
  float savedRatio[GearBox::GEARS];
  if (store.getBytes("ratio", savedRatio, sizeof savedRatio) == sizeof savedRatio &&
      store.getInt("known", 0) == GearBox::GEARS)
    gearbox.load(savedRatio);
  brightnessStep = constrain(store.getInt("bright", brightnessStep), 0, Screens::BRIGHT_STEPS - 1);
  if (store.isKey("backlit")) {
    backlit = store.getInt("backlit", 1) != 0;
    tint = constrain(store.getInt("tint", 0), 0, TINT_COUNT - 1);
  } else if (store.isKey("look")) { // versão antiga: 0 era o azul aceso, 1 o cinza
    backlit = store.getInt("look", 0) == 0;
  }
  autoBright = store.getInt("autobr", 0) != 0;
  readLight(true);
  applyLook();
  applyBrightness();
  page = constrain(store.getInt("page", 0), 0, Screens::COUNT - 1);
  uint8_t savedAddress[6];
  if (store.getBytes("amac", savedAddress, sizeof savedAddress) == sizeof savedAddress) {
    memcpy(adapter.address, savedAddress, sizeof savedAddress);
    store.getString("apin", "").toCharArray(adapter.pin, sizeof adapter.pin);
    store.getString("aname", "").toCharArray(adapter.name, sizeof adapter.name);
    adapter.set = true;
  }

  bootCount = store.getInt("boot", 0) + 1;
  store.putInt("boot", bootCount);
  if (store.getInt("logv", 0) != JOURNAL_FORMAT) { // o registro de versões antigas tem linhas que não valem mais
    store.remove("log");
    store.putInt("logv", JOURNAL_FORMAT);
  }
  journal.adopt(store.getBytes("log", journal.entries, sizeof journal.entries));
  if (!demo) note(W->noteBoot);

  screens.show(page);
  if (!demo && !adapter.set) openPairing(); // sem adaptador guardado: começa pelo pareamento
  if (!demo) xTaskCreatePinnedToCore(obdTask, "obd", OBD_STACK, nullptr, 1, nullptr, 0);
}

// "-" sem leitura de rpm, "N" quando nenhuma marcha explica o rpm (parado, embreagem).
const char *gearText(const CarData &d, uint32_t now) {
  static const char *const names[] = {"N", "1", "2", "3", "4", "5", "6"};
  if (demo) return names[(now / 4000) % GearBox::GEARS + 1];
  if (isnan(d.rpm)) return "-";
  return names[gearbox.gearFor(d.rpm, d.speed)];
}

void loop() {
  static uint32_t lastFrame = 0;
  const uint32_t now = millis();
  if (now - lastFrame < FRAME_MS) {
    delay(1);
    return;
  }
  lastFrame = now;

  CarData d;
  if (demo) {
    d = demoData(now);
  } else {
    portENTER_CRITICAL(&carLock);
    d = car;
    portEXIT_CRITICAL(&carLock);
  }

  autoLight(now);
  handleTouch(now, d.speed);
  if (screens.current() == Screens::PAIR_LIST && !pairing.scanning && !pairing.scanRequest && pairing.count == 0 &&
      now - pairing.scanEnded > 2000 && pairing.scanEnded) // lista vazia: o adaptador pode ainda não ter energia
    pairing.scanRequest = true;
  if (pairing.state == 2) { // conectou pelo pareamento: guarda o adaptador e volta aos dados
    saveAdapter();
    pairing.state = 0;
    screens.show(page);
  }
  if (!demo && gearbox.learn(d.rpm, d.speed, now) && !gearbox.calibrating) saveGears();

  wantAll = screens.current() == Screens::FULL;

  View v;
  static_cast<Values &>(v) = d;
  v.gear = gearText(d, now);
  if (screens.current() == Screens::PAIR_LIST || screens.current() == Screens::PAIR_PIN) fillPairView(v);
  if (screens.current() == Screens::DIAG) {
    if (demo && diagRequest && now - diagAskedAt > 800) { // demonstração: um carro de mentira com três códigos
      diagRequest = false;
      publishDiagnosis(diagnose("410182076504\r", "430201710420\r", "47010300\r", "41210000\r", "41310140\r"));
    }
    static Diagnosis shownDiagnosis;
    portENTER_CRITICAL(&diagLock);
    shownDiagnosis = diagnosis;
    portEXIT_CRITICAL(&diagLock);
    v.diag = &shownDiagnosis;
    v.diagVersion = diagVersion;
    v.carLinked = demo || d.link == LINK_UP;
  }
  const bool linked = d.link == LINK_UP;
  v.status = linked ? "" : W->link[d.link]; // com a ligação feita o canto da tela fica limpo
  v.dots = !demo && !linked;
  v.dotPhase = (now / Screens::DOT_MS) % Screens::DOT_PHASES;
  v.blink = (now / BLINK_MS) % 2;
  v.brightness = brightnessStep;
  v.autoBright = autoBright;
  v.light = lightRaw;
  v.hot = d.coolant >= WATER_HOT_C;
  v.oilCold = d.oil < OIL_COLD_C;
  v.lowBattery = d.volts < VOLTS_LOW && d.rpm >= RUNNING_RPM;
  v.highBattery = d.volts > VOLTS_HIGH && d.rpm >= RUNNING_RPM;
  v.oilHot = d.oil >= OIL_HOT_C;
  v.fuelLow = d.fuel < FUEL_LOW_PERCENT;
  v.cut = d.rpm >= CUT_RPM;

  // Avisos são símbolos fixos, sem texto: giro no corte, água, bateria, óleo e tanque. Só a calibração usa texto.
  v.icons = (v.cut ? 1 << ICON_CUT : 0) | (v.hot ? 1 << ICON_WATER : 0) |
            (v.lowBattery || v.highBattery ? 1 << ICON_BATTERY : 0) | (v.oilHot ? 1 << ICON_OIL : 0) |
            (v.fuelLow ? 1 << ICON_FUEL : 0);

  if (gearbox.calibrating)
    snprintf(v.alert, sizeof v.alert, W->calibrating, gearbox.progress + 1);
  if (screens.current() == Screens::LOGS) {
    static LogEntry shown[Journal::CAPACITY];
    portENTER_CRITICAL(&journalLock);
    memcpy(shown, journal.entries, sizeof shown);
    v.logCount = journal.size;
    v.logVersion = journal.version;
    portEXIT_CRITICAL(&journalLock);
    v.log = shown;
  }
  screens.update(v);
  saveJournal(now);
}
