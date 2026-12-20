// Wolkenpost – brightness from the light sensor (LDR), set in the web interface and kept in flash.
// Four points map the smoothed LDR value to a level for the matrix and one for the halo; between two points the
// levels are interpolated linearly, below the first and above the last point they stay at that point's levels.
// Separately, the night threshold (with hysteresis) decides when the halo becomes the warm night light instead of
// the weather colours.
#pragma once
#include "config.h"

const uint8_t LIGHT_POINTS = 4;

struct LightPoint { uint16_t ldr; uint8_t disp, halo; };
struct LightCfg {
  uint16_t   nightBelow, dayAbove;          // raw LDR: night below nightBelow, day again above dayAbove
  LightPoint pt[LIGHT_POINTS];              // ldr rising from point to point
};

void            lightBegin();               // loads the settings from flash (namespace "light"), else the defaults
const LightCfg& lightCfg();
const LightCfg& lightDefaults();
bool            lightSet(const LightCfg& c, const char*& error);   // checks and applies in RAM (not saved yet)
bool            lightSave();
void            lightRevert();              // back to what is in flash
bool            lightDirty();
void            lightLevels(float ldr, uint8_t& disp, uint8_t& halo);
void            lightPrint();
