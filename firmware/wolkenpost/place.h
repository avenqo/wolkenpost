// Wolkenpost – where the cloud hangs: coordinates for the weather, regional key (ARS) for the warnings.
// Kept in flash (Preferences namespace "place"), set over the serial console, never in the repository.
#pragma once
#include "config.h"

struct Place {
  bool  hasCoords = false;
  float lat = 0, lon = 0;
  char  ars[13] = "";        // 12-digit Amtlicher Regionalschlüssel; "" = not set
};

void         placeBegin();
const Place& place();
bool         placeSetCoords(float lat, float lon);
bool         placeSetArs(const char* digits);   // 5 to 12 digits; missing digits become 0
void         placeClear();
void         placePrint();
