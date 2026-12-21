#pragma once
// Todos os textos da tela e do registro, em três idiomas. A fonte (fonts.h) só tem as letras acentuadas
// do português e do francês que estão aqui: Á À Â Ã É Ê Í Ó Ô Õ Ú Ç á à â ã é ê í ó ô õ ú ç ª º °.
// Faltam è î û ù ï: no francês evite essas letras (use outra palavra) ou refaça fonts.h com tools/make_fonts.py.
#include <stdint.h>

enum Language { LANG_PT, LANG_EN, LANG_FR, LANG_COUNT };

// A ordem de "link" é a de Link, em painel.ino.
struct Words {
  const char *name; // o nome do idioma, no próprio idioma (botão dos ajustes)
  const char *link[8]; // conectando, ligado, demonstração, sem sinal, sem resposta, sem ignição, ligação caiu, sem adaptador
  const char *fuelPct, *waterC, *batteryV, *oilC; // rótulos da tela 1
  const char *rows[4];                            // tela 2: água, óleo, bateria, tanque
  const char *settings, *brightness, *background, *color, *calibrate1, *calibrate2, *logs, *exit;
  const char *newer, *older, *back, *nothingLogged;
  const char *modes[2]; // fundo apagado, iluminado
  const char *light;    // "luz %d"
  const char *cells[12]; // tela 3
  const char *calibrating; // "%d" é a marcha que falta
  const char *noteBoot, *noteConnected, *noteNoIgnition, *noteBtDropped;
  const char *noteNoAnswer;   // "%s" é o comando
  const char *noteLostReplies; // "%d" é quantas
  const char *noteSeen, *noteNothingSeen; // busca: quantos achou e o 1º; nada achado
  const char *noteLinkTry, *stepOk, *stepNo, *stepSkipped;     // tentativa que falhou: "%s" nome, segura, aberta
  // Pareamento do adaptador: a tela que lista os aparelhos e o teclado da senha.
  const char *pairTitle, *pairScanning, *pairNone, *pairPick, *pairRescan, *pairMore, *pairConnecting, *pairFailed,
      *pairPin, *pairReset;
  // Tela de diagnóstico (e as linhas dela no registro).
  const char *diagButton, *diagTitle, *diagReading, *diagNoLink, *diagNoReply, *diagNone, *diagMilOn, *diagMilOff;
  const char *diagCount;  // "%d" é quantas falhas
  const char *diagKm;     // "%s" km com a luz acesa, "%s" km desde que apagaram os códigos
  const char *diagPending, *diagAgain;
  const char *noteCodes;  // "%s" são os códigos
  const char *noteNoCodes, *noteDiagFailed;
};

static const Words WORDS[LANG_COUNT] = {
    {"PORTUGUÊS",
     {"conectando", "OBD ligado", "demonstração", "sem sinal", "sem resposta", "sem ignição", "ligação caiu", "sem adaptador"},
     "COMB. %", "ÁGUA °C", "BATERIA V", "ÓLEO °C",
     {"ÁGUA", "ÓLEO", "BATERIA", "TANQUE"},
     "AJUSTES", "BRILHO", "FUNDO", "COR", "CALIBRAR", "MARCHAS", "REGISTRO", "SAIR",
     "MAIS NOVOS", "MAIS ANTIGOS", "VOLTAR", "nada registrado ainda",
     {"APAGADO", "ILUMINADO"},
     "luz %d",
     {"ÁGUA °C", "ÓLEO °C", "ADMISSÃO °C", "SONDA PÓS V", "BATERIA V", "COMBUSTÍVEL %", "CARGA %", "AVANÇO °",
      "SONDA PRÉ V", "CORR. CURTA %", "CORR. LONGA %", "MOTOR LIGADO"},
     "calibrando: segure a %d\xC2\xAA",
     "ligou", "carro ligado: %s", "ignição desligada: sem RPM", "Bluetooth caiu após %d s",
     "adaptador não respondeu a %s", "%d respostas perdidas seguidas",
     "BT viu %d: %.18s", "BT: nada achado",
     "BT %.6s: segura %s, aberta %s", "ok", "não", "-",
     "BLUETOOTH", "buscando aparelhos...", "nenhum aparelho achado", "toque no adaptador", "BUSCAR", "MAIS",
     "conectando...", "falhou, tente de novo", "senha do adaptador", "REFAZER",
     "FALHAS", "DIAGNÓSTICO", "lendo o carro...", "sem ligação com o carro", "o carro não respondeu", "nenhum código de falha",
     "luz de injeção ACESA", "luz de injeção apagada", "falhas: %d", "km com a luz: %s     desde que apagaram: %s",
     "pendente", "LER DE NOVO", "falhas: %s", "diagnóstico: sem códigos", "diagnóstico: sem resposta"},

    {"ENGLISH",
     {"connecting", "OBD linked", "demo mode", "no signal", "no reply", "ignition off", "link lost", "no adapter"},
     "FUEL %", "WATER °C", "BATTERY V", "OIL °C",
     {"WATER", "OIL", "BATTERY", "TANK"},
     "SETTINGS", "BRIGHTNESS", "BACKGROUND", "COLOR", "CALIBRATE", "GEARS", "LOG", "EXIT",
     "NEWEST", "OLDEST", "BACK", "nothing logged yet",
     {"OFF", "LIT"},
     "light %d",
     {"WATER °C", "OIL °C", "INTAKE °C", "O2 POST V", "BATTERY V", "FUEL %", "LOAD %", "ADVANCE °",
      "O2 PRE V", "SHORT TRIM %", "LONG TRIM %", "RUN TIME"},
     "calibrating: hold %d",
     "powered on", "car linked: %s", "ignition off: no RPM", "Bluetooth lost after %d s",
     "adapter did not answer %s", "%d replies lost in a row",
     "BT saw %d: %.18s", "BT: nothing found",
     "BT %.10s: secure %s, open %s", "ok", "no", "-",
     "BLUETOOTH", "scanning...", "no devices found", "tap the adapter", "SCAN", "MORE", "connecting...",
     "failed, try again", "adapter PIN", "REDO",
     "CODES", "DIAGNOSTICS", "reading the car...", "not linked to the car", "the car did not answer", "no trouble codes",
     "engine light ON", "engine light off", "codes: %d", "km with light on: %s     since cleared: %s",
     "pending", "READ AGAIN", "codes: %s", "diagnostics: no codes", "diagnostics: no reply"},

    {"FRANÇAIS",
     {"connexion", "OBD connecté", "démo", "pas de signal", "sans réponse", "contact coupé", "liaison perdue", "aucun adaptateur"},
     "CARB. %", "EAU °C", "BATTERIE V", "HUILE °C",
     {"EAU", "HUILE", "BATTERIE", "RÉSERVOIR"},
     "RÉGLAGES", "LUMINOSITÉ", "FOND", "COULEUR", "CALIBRER", "RAPPORTS", "JOURNAL", "QUITTER",
     "RÉCENTS", "ANCIENS", "RETOUR", "rien d'enregistré",
     {"ÉTEINT", "ÉCLAIRÉ"},
     "lum. %d",
     {"EAU °C", "HUILE °C", "ADMISSION °C", "SONDE AVAL V", "BATTERIE V", "CARBURANT %", "CHARGE %", "AVANCE °",
      "SONDE AMONT V", "CORR. COURTE %", "CORR. LONGUE %", "TEMPS MOTEUR"},
     "calibrage : rapport %d",
     "démarré", "voiture liée : %s", "contact coupé : pas de RPM", "Bluetooth perdu après %d s",
     "adaptateur sans réponse à %s", "%d réponses perdues d'affilée",
     "BT a vu %d : %.16s", "BT : rien trouvé",
     "BT %.8s : sécu %s, libre %s", "ok", "non", "-",
     "BLUETOOTH", "recherche...", "aucun appareil trouvé", "touchez l'adaptateur", "CHERCHER", "PLUS",
     "connexion...", "échec, réessayez", "code PIN de l'adaptateur", "REFAIRE",
     "DÉFAUTS", "DIAGNOSTIC", "lecture...", "pas de liaison avec la voiture", "la voiture ne répond pas", "aucun code défaut",
     "voyant moteur ALLUMÉ", "voyant moteur éteint", "défauts : %d", "km voyant allumé : %s     depuis effacement : %s",
     "en attente", "RELIRE", "défauts : %s", "diagnostic : aucun code", "diagnostic : sans réponse"},
};

static int language = LANG_PT;
static const Words *W = &WORDS[LANG_PT];

inline void setLanguage(int which) {
  language = which < 0 || which >= LANG_COUNT ? LANG_PT : which;
  W = &WORDS[language];
}
