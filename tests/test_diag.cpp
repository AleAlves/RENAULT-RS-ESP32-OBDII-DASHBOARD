// Testa no PC a leitura dos códigos de falha (obd.h e diag.h). Rodar com tests/run.ps1.
#include <cstdio>
#include <cstring>
#include "../firmware/painel/diag.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FALHOU linha %d: %s\n", __LINE__, #x); failures++; } } while (0)

int main() {
  // CAN, uma central, dois códigos confirmados e um pendente, luz acesa com 2 falhas
  Diagnosis d = diagnose("410182076504\r\r", "430201710420\r\r", "47010300\r\r", "4121007B\r", "413101F4\r");
  CHECK(d.mil == 1); CHECK(d.milCount == 2); CHECK(d.storedOk && d.pendingOk); CHECK(d.count == 3);
  CHECK(!strcmp(d.codes[0].name, "P0171") && !d.codes[0].pending);
  CHECK(!strcmp(d.codes[1].name, "P0420"));
  CHECK(!strcmp(d.codes[2].name, "P0300") && d.codes[2].pending);
  CHECK(d.kmMil == 123); CHECK(d.kmClear == 500);

  // CAN sem códigos: respondeu, e a lista é vazia
  d = diagnose("410100076504\r", "4300\r", "4700\r", "", "");
  CHECK(d.mil == 0 && d.milCount == 0 && d.count == 0 && d.storedOk && d.pendingOk && d.kmMil == -1);

  // sem resposta não é "sem falhas"
  d = diagnose("", "NO DATA\r", "", "", "");
  CHECK(d.mil == -1 && d.count == 0 && !d.storedOk && !d.pendingOk);

  // CAN, resposta longa em vários quadros (5 códigos), com sobra de zeros no último
  d = diagnose("", "00C\r0:430501710172\r1:03000301042000\r", "", "", "");
  CHECK(d.storedOk); CHECK(d.count == 5);
  CHECK(!strcmp(d.codes[4].name, "P0420"));

  // protocolo antigo: três por linha, sem byte de quantidade, completados com zeros
  d = diagnose("", "43017101720000\r43030000000000\r", "", "", "");
  CHECK(d.count == 3); CHECK(!strcmp(d.codes[2].name, "P0300"));

  // mesmo código confirmado e pendente aparece uma vez, como confirmado
  d = diagnose("", "43010171\r", "47010171\r", "", "");
  CHECK(d.count == 1 && !d.codes[0].pending);

  // letras dos sistemas
  CHECK(obd::codeName(0x01, 0x71) == "P0171");
  CHECK(obd::codeName(0x41, 0x23) == "C0123");
  CHECK(obd::codeName(0x81, 0x23) == "B0123");
  CHECK(obd::codeName(0xC1, 0x00) == "U0100");
  CHECK(obd::codeName(0x13, 0x45) == "P1345");

  // nada que apague passa
  CHECK(obd::readOnly("03") && obd::readOnly("07") && obd::readOnly("0101") && obd::readOnly("ATZ"));
  CHECK(!obd::readOnly("04") && !obd::readOnly("14") && !obd::readOnly("2F") && !obd::readOnly("31"));

  CHECK(!strcmp(describe("P0171", 0), "mistura pobre"));
  CHECK(!strcmp(describe("P1345", 1), "manufacturer code"));
  CHECK(!strcmp(describe("P0456", 2), "émissions"));

  printf(failures ? "%d falha(s)\n" : "tudo certo\n", failures);
  return failures != 0;
}
