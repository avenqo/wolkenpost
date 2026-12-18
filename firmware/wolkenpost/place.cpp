#include "place.h"
#include <Preferences.h>

static Place p;

void placeBegin() {
  Preferences prefs;
  if (prefs.begin("place", true)) {
    if (prefs.isKey("lat") && prefs.isKey("lon")) {
      p.lat = prefs.getFloat("lat");
      p.lon = prefs.getFloat("lon");
      p.hasCoords = true;
    }
    if (prefs.isKey("ars")) prefs.getString("ars", p.ars, sizeof p.ars);
    prefs.end();
  }
  placePrint();
}

const Place& place() { return p; }

bool placeSetCoords(float lat, float lon) {
  if (lat < -90 || lat > 90 || lon < -180 || lon > 180 || (lat == 0 && lon == 0)) return false;
  Preferences prefs;
  if (!prefs.begin("place", false)) return false;
  prefs.putFloat("lat", lat);
  prefs.putFloat("lon", lon);
  prefs.end();
  p.lat = lat; p.lon = lon; p.hasCoords = true;
  return true;
}

bool placeSetArs(const char* d) {
  size_t n = strlen(d);
  if (n < 5 || n > 12) return false;
  for (size_t i = 0; i < n; i++) if (!isdigit((unsigned char)d[i])) return false;
  char key[13];
  memcpy(key, d, n);
  for (size_t i = n; i < 12; i++) key[i] = '0';
  key[12] = 0;
  Preferences prefs;
  if (!prefs.begin("place", false)) return false;
  prefs.putString("ars", key);
  prefs.end();
  strlcpy(p.ars, key, sizeof p.ars);
  return true;
}

void placeClear() {
  Preferences prefs;
  if (prefs.begin("place", false)) { prefs.clear(); prefs.end(); }
  p = Place();
}

void placePrint() {
  if (p.hasCoords) Serial.printf("[place] coordinates %.3f, %.3f", p.lat, p.lon);
  else Serial.print("[place] no coordinates (loc <lat> <lon>)");
  if (p.ars[0]) Serial.printf(" | regional key %s\n", p.ars);
  else Serial.println(" | no regional key (ars <12 digits>)");
}
