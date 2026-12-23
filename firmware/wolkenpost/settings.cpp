#include "settings.h"
#include <Preferences.h>

const SetNumInfo SET_NUM[SN_COUNT] = {
  { "disp",    "Anzeige an nach der letzten Bewegung",     "min", 1, 240, DEF_DISPLAY_MIN },
  { "welcome", "„Willkommen zurück“ nach (0 = aus)",       "h",   0, 168, DEF_WELCOME_H },
  { "pause",   "Pause beim 3-Sekunden-Halten",             "min", 5, 720, DEF_PAUSE_MIN },
  { "incold",  "Raum: Kalt-Farbe unter",                   "°C", -30, 50, DEF_IN_COLD },
  { "inhot",   "Raum: Warm-Farbe über",                    "°C", -30, 50, DEF_IN_HOT },
  { "outcold", "Draußen: Kalt-Farbe unter",                "°C", -30, 50, DEF_OUT_COLD },
  { "outhot",  "Draußen: Warm-Farbe über",                 "°C", -30, 50, DEF_OUT_HOT },
  { "fdisp",   "Anzeige an und aus",                       "ms", 100, 5000, DEF_FADE_MS },
  { "fpage",   "Seitenwechsel",                            "ms", 100, 5000, DEF_PAGE_FADE_MS },
  { "fhalo",   "Halo",                                     "ms", 100, 5000, DEF_HALO_FADE_MS },
  { "msgsecs", "Zeitraum-Nachricht ohne Laufschrift: Dauer", "s",   3, 120, DEF_MSG_SECS },
  { "cdmin",   "Intervall Countdown-Anzeige (ca.)",        "min", 5, 720, DEF_COUNTDOWN_MIN },
  { "msgrep",  "Ungelesene Nachricht läuft alle",          "min", 1, 60, DEF_MSG_REPEAT_MIN },
  { "msgpass", "Laufschrift: Durchläufe pro Anzeige",      "×",   1, 10, DEF_MSG_PASSES },
};

const SetColInfo SET_COL[SC_COUNT] = {
  { "night",   "Nachtlicht und „Willkommen zurück“", DEF_WARM },
  { "text",    "Laufschrift und Außentemperatur",    DEF_TEXT },
  { "cold",    "Kalt und Tiefstwert",                DEF_COLD },
  { "hot",     "Warm und Höchstwert",                DEF_HOT },
  { "sun",     "Sonnig",                             DEF_H_SUN },
  { "clearn",  "Klar (nachts)",                      DEF_H_CLEAR_NIGHT },
  { "partly",  "Leicht bewölkt",                     DEF_H_PARTLY },
  { "partlyn", "Leicht bewölkt (nachts)",            DEF_H_PARTLY_NIGHT },
  { "cloudy",  "Bewölkt",                            DEF_H_CLOUDY },
  { "fog",     "Nebel",                              DEF_H_FOG },
  { "rain",    "Regen",                              DEF_H_RAIN },
  { "snow",    "Schnee",                             DEF_H_SNOW },
  { "thunder", "Gewitter",                           DEF_H_THUNDER },
  { "msg",     "Nachrichten (Telegram)",             DEF_MSG },
};

static int16_t num[SN_COUNT];
static RGB col[SC_COUNT];

int16_t setNum(SetNum n) { return num[n]; }
RGB     setCol(SetCol c) { return col[c]; }

void settingsBegin() {
  for (uint8_t i = 0; i < SN_COUNT; i++) num[i] = SET_NUM[i].def;
  for (uint8_t i = 0; i < SC_COUNT; i++) col[i] = SET_COL[i].def;
  Preferences prefs;
  if (!prefs.begin("set", true)) return;             // fails when nothing was ever saved
  int16_t n[SN_COUNT];
  size_t len = prefs.getBytes("num", n, sizeof n);   // an older, shorter array loads too
  for (uint8_t i = 0; i < len / sizeof n[0]; i++)
    if (n[i] >= SET_NUM[i].min && n[i] <= SET_NUM[i].max) num[i] = n[i];
  RGB c[SC_COUNT];
  len = prefs.getBytes("col", c, sizeof c);
  for (uint8_t i = 0; i < len / sizeof c[0]; i++) col[i] = c[i];
  prefs.end();
  Serial.printf("[set] display %d min, welcome %d h, pause %d min\n",
                num[SN_DISPLAY_MIN], num[SN_WELCOME_H], num[SN_PAUSE_MIN]);
}

bool settingsSet(const int16_t* n, const RGB* c, const char*& error) {
  for (uint8_t i = 0; i < SN_COUNT; i++)
    if (n[i] < SET_NUM[i].min || n[i] > SET_NUM[i].max) { error = SET_NUM[i].key; return false; }
  if (n[SN_IN_COLD] >= n[SN_IN_HOT] || n[SN_OUT_COLD] >= n[SN_OUT_HOT]) {
    error = "Die Kalt-Schwelle muss unter der Warm-Schwelle liegen";
    return false;
  }
  memcpy(num, n, sizeof num);
  memcpy(col, c, sizeof col);
  Preferences prefs;
  bool ok = prefs.begin("set", false);
  ok = ok && prefs.putBytes("num", num, sizeof num) == sizeof num;
  ok = ok && prefs.putBytes("col", col, sizeof col) == sizeof col;
  prefs.end();
  if (!ok) error = "Flash-Fehler";
  return ok;
}
