#pragma once
// Diagnóstico de motor: luz de injeção e códigos de falha. C++ puro, sem Arduino: testado no PC (tests/test_diag.cpp).
// Só leitura: modo 01 (PIDs 01, 21 e 31), modo 03 (códigos confirmados) e modo 07 (pendentes). Nada apaga códigos.
#include <stdio.h>
#include <string.h>
#include "obd.h"

constexpr int MAX_CODES = 16;

enum DiagState { DIAG_WAITING, DIAG_READING, DIAG_DONE };

struct Code {
  char name[6]; // "P0171"
  bool pending; // visto pela central, mas a luz ainda não acendeu por ele
};

struct Diagnosis {
  int state = DIAG_WAITING;
  int mil = -1;       // luz de injeção: 1 acesa, 0 apagada, -1 sem resposta
  int milCount = -1;  // quantas falhas confirmadas a central diz ter
  long kmMil = -1;    // km rodados com a luz acesa, -1 sem resposta
  long kmClear = -1;  // km rodados desde que os códigos foram apagados
  bool storedOk = false, pendingOk = false; // o carro respondeu aos pedidos de códigos; sem isso não há "sem falhas"
  Code codes[MAX_CODES] = {};
  int count = 0;
};

inline void addCodes(Diagnosis &d, const std::vector<std::string> &names, bool pending) {
  for (const std::string &name : names) {
    bool known = false;
    for (int i = 0; i < d.count; i++)
      if (name == d.codes[i].name) known = true; // confirmado e pendente ao mesmo tempo: fica só como confirmado
    if (known || d.count == MAX_CODES) continue;
    Code &c = d.codes[d.count++];
    snprintf(c.name, sizeof c.name, "%s", name.c_str());
    c.pending = pending;
  }
}

// Monta o diagnóstico a partir das respostas cruas do adaptador (vazia = não respondeu).
inline Diagnosis diagnose(const std::string &status, const std::string &stored, const std::string &pending,
                          const std::string &kmWithMil, const std::string &kmSinceClear) {
  Diagnosis d;
  d.state = DIAG_DONE;
  for (const auto &r : obd::parseReply(status))
    if (r.pid == obd::MIL_STATUS) {
      if (r.data[0] & 0x80) d.mil = 1; // várias centrais: basta uma com a luz pedida
      else if (d.mil < 0) d.mil = 0;
      d.milCount = (d.milCount < 0 ? 0 : d.milCount) + (r.data[0] & 0x7f);
    }
  std::vector<std::string> names;
  d.storedOk = obd::parseCodes(stored, 3, names);
  addCodes(d, names, false);
  names.clear();
  d.pendingOk = obd::parseCodes(pending, 7, names);
  addCodes(d, names, true);
  for (const auto &r : obd::parseReply(kmWithMil))
    if (r.pid == obd::KM_MIL) d.kmMil = r.data[0] * 256L + r.data[1];
  for (const auto &r : obd::parseReply(kmSinceClear))
    if (r.pid == obd::KM_CLEAR) d.kmClear = r.data[0] * 256L + r.data[1];
  return d;
}

// Descrição curta dos códigos genéricos mais comuns (SAE J2012), em PT, EN e FR (a fonte não tem è, î, ù).
inline const char *describe(const char *code, int language) {
  static const struct { const char *code, *text[3]; } TABLE[] = {
      {"P0105", {"sensor de pressão do coletor", "manifold pressure sensor", "capteur de pression"}},
      {"P0110", {"sensor de temp. da admissão", "intake air temp sensor", "capteur temp. admission"}},
      {"P0115", {"sensor de temp. da água", "coolant temp sensor", "capteur temp. eau"}},
      {"P0120", {"sensor da borboleta", "throttle position sensor", "capteur papillon"}},
      {"P0130", {"sonda antes do catalisador", "upstream O2 sensor", "sonde amont"}},
      {"P0131", {"sonda pré: tensão baixa", "upstream O2: low voltage", "sonde amont: tension basse"}},
      {"P0132", {"sonda pré: tensão alta", "upstream O2: high voltage", "sonde amont: tension haute"}},
      {"P0133", {"sonda pré: resposta lenta", "upstream O2: slow", "sonde amont: lente"}},
      {"P0135", {"aquecedor da sonda pré", "upstream O2 heater", "chauffage sonde amont"}},
      {"P0136", {"sonda depois do catalisador", "downstream O2 sensor", "sonde aval"}},
      {"P0141", {"aquecedor da sonda pós", "downstream O2 heater", "chauffage sonde aval"}},
      {"P0170", {"correção de combustível", "fuel trim fault", "correction de carburant"}},
      {"P0171", {"mistura pobre", "mixture too lean", "mélange pauvre"}},
      {"P0172", {"mistura rica", "mixture too rich", "mélange riche"}},
      {"P0201", {"bico injetor do cilindro 1", "injector circuit cyl 1", "injecteur cylindre 1"}},
      {"P0202", {"bico injetor do cilindro 2", "injector circuit cyl 2", "injecteur cylindre 2"}},
      {"P0203", {"bico injetor do cilindro 3", "injector circuit cyl 3", "injecteur cylindre 3"}},
      {"P0204", {"bico injetor do cilindro 4", "injector circuit cyl 4", "injecteur cylindre 4"}},
      {"P0300", {"falha de combustão aleatória", "random misfire", "ratés aléatoires"}},
      {"P0301", {"falha no cilindro 1", "misfire cylinder 1", "ratés cylindre 1"}},
      {"P0302", {"falha no cilindro 2", "misfire cylinder 2", "ratés cylindre 2"}},
      {"P0303", {"falha no cilindro 3", "misfire cylinder 3", "ratés cylindre 3"}},
      {"P0304", {"falha no cilindro 4", "misfire cylinder 4", "ratés cylindre 4"}},
      {"P0325", {"sensor de detonação", "knock sensor", "capteur de cliquetis"}},
      {"P0335", {"sensor de rotação", "crankshaft sensor", "capteur vilebrequin"}},
      {"P0340", {"sensor de fase", "camshaft sensor", "capteur arbre à cames"}},
      {"P0420", {"catalisador com baixa eficiência", "catalyst efficiency low", "catalyseur peu efficace"}},
      {"P0443", {"válvula do canister", "evap purge valve", "vanne de purge canister"}},
      {"P0500", {"sensor de velocidade", "vehicle speed sensor", "capteur de vitesse"}},
      {"P0505", {"controle da marcha lenta", "idle control", "régulation du ralenti"}},
      {"P0562", {"tensão do sistema baixa", "system voltage low", "tension basse"}},
      {"P0563", {"tensão do sistema alta", "system voltage high", "tension haute"}},
  };
  for (const auto &e : TABLE)
    if (!strcmp(e.code, code)) return e.text[language];
  // fora da tabela: diz pelo menos a família
  static const char *const MAKER[3] = {"código do fabricante", "manufacturer code", "code constructeur"};
  static const struct { const char *prefix, *text[3]; } FAMILY[] = {
      {"P01", {"ar e combustível", "air and fuel", "air et carburant"}},
      {"P02", {"ar e combustível (injeção)", "fuel injection", "injection"}},
      {"P03", {"ignição / combustão", "ignition / misfire", "allumage"}},
      {"P04", {"emissões", "emissions", "émissions"}},
      {"P05", {"marcha lenta / velocidade", "idle / speed", "ralenti / vitesse"}},
      {"P06", {"central do motor", "engine computer", "calculateur"}},
      {"P07", {"câmbio", "transmission", "transmission"}},
  };
  if (code[1] != '0') return MAKER[language];
  for (const auto &f : FAMILY)
    if (!strncmp(f.prefix, code, 3)) return f.text[language];
  return "";
}
