#include "light.h"
#include <Preferences.h>

static const uint8_t CFG_VERSION = 1;
static const LightCfg DEFAULTS = {
  LDR_NIGHT_BELOW, LDR_DAY_ABOVE,
  { { LIGHT_P1_LDR, LIGHT_P1_DISP, LIGHT_P1_HALO },
    { LIGHT_P2_LDR, LIGHT_P2_DISP, LIGHT_P2_HALO },
    { LIGHT_P3_LDR, LIGHT_P3_DISP, LIGHT_P3_HALO },
    { LIGHT_P4_LDR, LIGHT_P4_DISP, LIGHT_P4_HALO } }
};
static LightCfg cfg = DEFAULTS;
static bool     dirty = false;

static bool valid(const LightCfg& c, const char*& error) {
  if (c.nightBelow >= c.dayAbove || c.dayAbove > 4095) { error = "Nacht-Schwelle muss unter der Tag-Schwelle liegen (0 bis 4095)"; return false; }
  for (uint8_t i = 0; i < LIGHT_POINTS; i++) {
    if (c.pt[i].ldr > 4095) { error = "Lichtwerte 0 bis 4095"; return false; }
    if (i && c.pt[i].ldr <= c.pt[i - 1].ldr) { error = "Die Lichtwerte müssen von Stufe zu Stufe steigen"; return false; }
  }
  return true;
}

static void load() {
  cfg = DEFAULTS;
  Preferences prefs;
  if (prefs.begin("light", true)) {                  // fails when nothing was ever saved
    LightCfg c;
    const char* err;
    if (prefs.getUChar("ver", 0) == CFG_VERSION && prefs.getBytesLength("cfg") == sizeof c &&
        prefs.getBytes("cfg", &c, sizeof c) == sizeof c && valid(c, err))
      cfg = c;
    prefs.end();
  }
  dirty = false;
}

void lightBegin() {
  load();
  lightPrint();
}

const LightCfg& lightCfg()      { return cfg; }
const LightCfg& lightDefaults() { return DEFAULTS; }
bool            lightDirty()    { return dirty; }
void            lightRevert()   { load(); }

bool lightSet(const LightCfg& c, const char*& error) {
  if (!valid(c, error)) return false;
  if (memcmp(&c, &cfg, sizeof c)) { cfg = c; dirty = true; }
  return true;
}

bool lightSave() {
  Preferences prefs;
  if (!prefs.begin("light", false)) return false;
  bool ok = prefs.putUChar("ver", CFG_VERSION) == 1 && prefs.putBytes("cfg", &cfg, sizeof cfg) == sizeof cfg;
  prefs.end();
  if (ok) dirty = false;
  Serial.printf("[light] settings %s\n", ok ? "saved to flash" : "NOT saved (flash error)");
  return ok;
}

void lightLevels(float ldr, uint8_t& disp, uint8_t& halo) {
  const LightPoint* p = cfg.pt;
  if (ldr <= p[0].ldr) { disp = p[0].disp; halo = p[0].halo; return; }
  for (uint8_t i = 1; i < LIGHT_POINTS; i++) {
    if (ldr <= p[i].ldr) {
      float t = (ldr - p[i - 1].ldr) / float(p[i].ldr - p[i - 1].ldr);
      disp = uint8_t(lroundf(p[i - 1].disp + t * (int(p[i].disp) - p[i - 1].disp)));
      halo = uint8_t(lroundf(p[i - 1].halo + t * (int(p[i].halo) - p[i - 1].halo)));
      return;
    }
  }
  disp = p[LIGHT_POINTS - 1].disp;
  halo = p[LIGHT_POINTS - 1].halo;
}

void lightPrint() {
  Serial.printf("[light] night below %u, day above %u%s\n", cfg.nightBelow, cfg.dayAbove, dirty ? " (not saved)" : "");
  for (uint8_t i = 0; i < LIGHT_POINTS; i++)
    Serial.printf("[light]   LDR %4u -> display %3u, halo %3u\n", cfg.pt[i].ldr, cfg.pt[i].disp, cfg.pt[i].halo);
}
