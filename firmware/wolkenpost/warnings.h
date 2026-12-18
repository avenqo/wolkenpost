// Wolkenpost – official warnings from the NINA dashboard (DWD weather warnings, MoWaS civil protection).
// Fetched directly from warnung.bund.de, so warnings never depend on the VPS.
#pragma once
#include "config.h"

const uint8_t WARN_MAX = 6;

struct Warning {
  uint32_t key;         // hash of the warning id: an acknowledged warning stays acknowledged
  uint8_t  level;       // 1 minor .. 4 extreme
  char     source[5];   // "DWD", "MoWaS"
  char     text[96];    // headline, cleaned for the display font
};

struct Warnings {
  uint8_t  n = 0;
  Warning  w[WARN_MAX];
  uint32_t fetchedAt = 0;   // millis; 0 = never
  bool     test = false;
};

bool    warningsFetch();               // fetch task only
bool    warningsGet(Warnings& w);      // false if none fetched yet or stale (then w.n = 0)
uint8_t warningsMaxLevel();            // 0 = no warning
void    warningsTest(uint8_t level, const char* text);   // pretend a warning for 30 min (serial "warn test")
void    warningsTestOff();
void    warningsPrint();
