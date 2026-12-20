#pragma once
// Marcha pela relação rpm / velocidade. O carro não informa a marcha, então o painel compara
// o rpm por km/h de agora com uma tabela. A tabela nasce da ficha técnica do Sandero RS 2.0
// (câmbio de 6 marchas) e pode ser refeita rodando: depois de iniciar a calibração, passe de
// 1ª a 6ª, segurando cada uma. A tabela nova só vale quando as 6 marchas foram aprendidas;
// antes disso (ou se a energia cair no meio) continua a anterior.
#include <math.h>
#include <stdint.h>

struct GearBox {
  static constexpr int GEARS = 6;
  static constexpr float MIN_SPEED = 8;       // abaixo disso a velocidade inteira é imprecisa demais
  static constexpr float MIN_RPM = 1200;      // evita marcha lenta com a embreagem apertada
  static constexpr float SAME_GEAR = 0.08f;   // variação aceita dentro de uma marcha
  static constexpr float NEXT_GEAR = 0.10f;   // a marcha seguinte é pelo menos isto mais longa
  static constexpr uint32_t STABLE_MS = 2000;

  // Ficha técnica do Sandero RS 2.0: relações do câmbio, diferencial e pneu 205/45 R17
  // (circunferência nominal; o pneu 195/55 R16 difere menos de 1%).
  static constexpr float FINAL_DRIVE = 4.12f;
  static constexpr float TYRE_METRES = 1.936f;

  float ratio[GEARS];        // rpm por km/h, da 1ª para a 6ª
  int progress = 0;          // marchas já aprendidas na calibração em curso
  bool calibrating = false;

  GearBox() { useFactory(); }

  void useFactory() {
    static const float box[GEARS] = {3.73f, 2.10f, 1.63f, 1.29f, 1.02f, 0.81f};
    for (int i = 0; i < GEARS; i++) ratio[i] = box[i] * FINAL_DRIVE * 1000 / (60 * TYRE_METRES);
  }

  // Tabela vinda da flash: só vale se estiver inteira e crescente (1ª tem mais rpm por km/h).
  bool load(const float *saved) {
    for (int i = 0; i < GEARS; i++) {
      if (!(saved[i] > 0) || (i > 0 && !(saved[i] < saved[i - 1]))) return false;
    }
    for (int i = 0; i < GEARS; i++) ratio[i] = saved[i];
    return true;
  }

  void startCalibration() {
    progress = 0;
    calibrating = true;
    reference = 0;
  }

  // Devolve true quando acabou de aprender uma marcha; ao aprender a última,
  // a tabela nova entra em uso e calibrating vira false.
  bool learn(float rpm, float speed, uint32_t now) {
    if (!calibrating || !(speed >= MIN_SPEED) || !(rpm >= MIN_RPM)) {
      reference = 0;
      return false;
    }
    const float r = rpm / speed;
    if (reference <= 0 || fabsf(r - reference) > reference * SAME_GEAR) {
      reference = r;
      since = now;
      sum = r;
      count = 1;
      return false;
    }
    sum += r;
    count++;
    if (now - since < STABLE_MS) return false;
    const float mean = sum / count;
    reference = 0;
    if (progress > 0 && mean > learned[progress - 1] * (1 - NEXT_GEAR)) return false; // ainda a mesma
    learned[progress++] = mean;
    if (progress == GEARS) {
      for (int i = 0; i < GEARS; i++) ratio[i] = learned[i];
      calibrating = false;
    }
    return true;
  }

  // 1 a 6, ou 0 quando não dá para saber (parado, embreagem).
  int gearFor(float rpm, float speed) const {
    if (!(speed >= MIN_SPEED / 2) || !(rpm > 0)) return 0;
    const float r = rpm / speed;
    int best = 0;
    float bestError = SAME_GEAR;
    for (int i = 0; i < GEARS; i++) {
      const float error = fabsf(r - ratio[i]) / ratio[i];
      if (error < bestError) {
        bestError = error;
        best = i + 1;
      }
    }
    return best;
  }

private:
  float learned[GEARS] = {0, 0, 0, 0, 0, 0};
  float reference = 0, sum = 0;
  uint32_t since = 0;
  int count = 0;
};
