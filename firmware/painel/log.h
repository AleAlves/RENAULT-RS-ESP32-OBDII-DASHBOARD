#pragma once
// Registro do que aconteceu com a ligação ao carro. C++ puro, sem Arduino: dá para testar fora da placa.
#include <stdint.h>
#include <string.h>

constexpr int LOG_TEXT = 36; // 35 letras (um acento ocupa 2) e o zero do fim

struct LogEntry {
  uint16_t boot;  // quantas vezes a placa já ligou
  uint16_t count; // quantas vezes seguidas o mesmo texto se repetiu
  uint32_t sec;   // segundos desde que a placa ligou, na primeira vez que apareceu
  char text[LOG_TEXT];
};

class Journal {
public:
  // Guardar tudo para sempre não cabe na flash, e o que importa é a última vez que deu problema.
  static constexpr int CAPACITY = 24;
  enum Change { NEW, REPEATED };

  LogEntry entries[CAPACITY]; // do mais antigo (0) ao mais novo (size - 1)
  int size = 0;
  uint32_t version = 0; // muda a cada alteração: a tela sabe quando redesenhar

  // O mesmo texto de novo não ocupa outra linha: só conta. Uma ligação que falha a cada poucos segundos
  // com o carro desligado ia encher o registro (e gastar a flash) com a mesma frase.
  Change add(uint16_t boot, uint32_t sec, const char *text) {
    version++;
    if (size && strncmp(entries[size - 1].text, text, LOG_TEXT - 1) == 0) {
      if (entries[size - 1].count < UINT16_MAX) entries[size - 1].count++;
      return REPEATED;
    }
    if (size == CAPACITY) {
      memmove(entries, entries + 1, (CAPACITY - 1) * sizeof(LogEntry));
      size--;
    }
    LogEntry &e = entries[size++];
    e.boot = boot;
    e.sec = sec;
    e.count = 1;
    strncpy(e.text, text, LOG_TEXT - 1);
    e.text[LOG_TEXT - 1] = 0;
    return NEW;
  }

  // Depois de ler 'bytes' bytes da flash para dentro de entries. Se não é um registro inteiro, começa vazio.
  void adopt(size_t bytes) {
    size = bytes % sizeof(LogEntry) == 0 ? (int)(bytes / sizeof(LogEntry)) : 0;
    if (size > CAPACITY) size = 0;
    for (int i = 0; i < size; i++) entries[i].text[LOG_TEXT - 1] = 0;
    version++;
  }
};
