#pragma once
// Interpretação das respostas do ELM327. C++ puro, sem Arduino, para poder testar fora da placa.
#include <stdint.h>
#include <stdlib.h>
#include <ctype.h>
#include <string>
#include <vector>

namespace obd {

constexpr int PID_BLOCK = 0x20; // cada mapa de suportados cobre 32 PIDs

constexpr uint8_t LOAD = 0x04, COOLANT = 0x05, SHORT_TRIM = 0x06, LONG_TRIM = 0x07, RPM = 0x0C,
                  SPEED = 0x0D, ADVANCE = 0x0E, INTAKE = 0x0F, THROTTLE = 0x11, RUNTIME = 0x1F,
                  LAMBDA = 0x24, FUEL = 0x2F, VOLTS = 0x42, AMBIENT = 0x46, OIL = 0x5C;

struct Reading {
  uint8_t pid;
  uint8_t data[4];
};

// Bytes de cada resposta (SAE J1979); -1 para o que o painel não usa.
inline int dataSize(uint8_t pid) {
  if (pid % PID_BLOCK == 0) return 4;
  switch (pid) {
    case LOAD: case COOLANT: case SHORT_TRIM: case LONG_TRIM: case SPEED: case ADVANCE:
    case INTAKE: case THROTTLE: case FUEL: case AMBIENT: case OIL: return 1;
    case RPM: case RUNTIME: case VOLTS: return 2;
    case LAMBDA: return 4;
    default: return -1;
  }
}

inline float decode(const Reading &r) {
  const int a = r.data[0], b = r.data[1];
  switch (r.pid) {
    case LOAD: case THROTTLE: case FUEL: return a * 100.0f / 255;
    case COOLANT: case INTAKE: case AMBIENT: case OIL: return a - 40;
    case SHORT_TRIM: case LONG_TRIM: return (a - 128) * 100.0f / 128;
    case ADVANCE: return a / 2.0f - 64;
    case RPM: return (a * 256 + b) / 4.0f;
    case RUNTIME: return a * 256 + b;
    case LAMBDA: return (a * 256 + b) * 2 / 65536.0f;
    case VOLTS: return (a * 256 + b) / 1000.0f;
    default: return a;
  }
}

inline bool isHex(const std::string &s) {
  if (s.empty()) return false;
  for (char c : s)
    if (!isxdigit((unsigned char)c)) return false;
  return true;
}

// Junta as linhas em mensagens hexadecimais, remontando respostas longas do CAN.
inline std::vector<std::string> payloads(const std::string &text) {
  std::vector<std::string> messages;
  std::string line, frames;
  int total = -1;
  for (size_t i = 0; i <= text.size(); i++) {
    const char c = i < text.size() ? text[i] : '\r';
    if (c != '\r' && c != '\n') {
      if (c != ' ' && c != '>') line += (char)toupper((unsigned char)c);
      continue;
    }
    if (line.size() == 3 && isHex(line)) total = (int)strtol(line.c_str(), nullptr, 16) * 2;
    else if (line.size() > 2 && line[1] == ':' && isHex(line.substr(2))) frames += line.substr(2);
    else if (line.size() % 2 == 0 && isHex(line)) messages.push_back(line);
    line.clear();
  }
  if (!frames.empty()) {
    if (total >= 0 && total < (int)frames.size()) frames.resize(total);
    messages.push_back(frames);
  }
  return messages;
}

inline std::vector<Reading> parseReply(const std::string &text) {
  std::vector<Reading> out;
  for (const std::string &m : payloads(text)) {
    if (m.compare(0, 2, "41") != 0) continue;
    size_t at = 2;
    while (at + 2 <= m.size()) {
      Reading r = {(uint8_t)strtol(m.substr(at, 2).c_str(), nullptr, 16), {0, 0, 0, 0}};
      const int size = dataSize(r.pid);
      if (size < 0 || m.size() < at + 2 + size * 2) break;
      for (int i = 0; i < size; i++)
        r.data[i] = (uint8_t)strtol(m.substr(at + 2 + i * 2, 2).c_str(), nullptr, 16);
      out.push_back(r);
      at += 2 + size * 2;
    }
  }
  return out;
}

// Marca em supported[] os PIDs de um mapa (0100, 0120, 0140).
inline void addSupported(const Reading &map, bool supported[256]) {
  for (int i = 0; i < PID_BLOCK; i++)
    if (map.data[i / 8] & (0x80 >> (i % 8))) {
      const int pid = map.pid + i + 1;
      if (pid < 256) supported[pid] = true;
    }
}

// O painel só lê: comandos do adaptador (AT) e dados em tempo real (modo 01).
inline bool readOnly(const char *command) {
  return (command[0] == 'A' && command[1] == 'T') || (command[0] == '0' && command[1] == '1');
}

} // namespace obd
