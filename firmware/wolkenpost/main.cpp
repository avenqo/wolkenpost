// Wolkenpost – main loop: presence, pause, fading, touch gestures and the serial console.
#include "config.h"
#include "display.h"
#include "sensors.h"
#include "net.h"
#include "layers.h"
#include "place.h"
#include "fetch.h"
#include "weather.h"
#include "warnings.h"
#include "ota.h"
#include "settings.h"
#include "web.h"
#include "calib.h"
#include "light.h"
#include "telegram.h"

static uint32_t lastActivity = 0;     // last motion or touch
static uint32_t lastMotion = 0;       // last PIR motion (for "Willkommen zurück")
static bool     wasMotion = false;
static bool     present = true;
static uint32_t pauseUntil = 0;       // 0 = no pause
static uint32_t pauseStart = 0;
static bool     ignoreGesture = false; // a touch that woke the dark display only wakes it
static float    fade = 0;             // 0 dark .. 1 full
static uint32_t lastFrame = 0, lastLog = 0;
static uint16_t lastMa = 0;
static bool     logOn = false;
static Layer*   shown = nullptr;
static bool     matrixOff = false;    // diagnostics: matrix stays dark ("matrix off")
static bool     haloFixed = false;    // diagnostics: halo shows one steady colour ("halo <r> <g> <b>")
static RGB      haloFix = {0, 0, 0};

static void printHelp() {
  Serial.println(F(
    "\nWolkenpost " FW_VERSION " – serial commands\n"
    "  s                 status\n"
    "  log               status every 2 s on/off\n"
    "  tap | dtap        touch: tap, double tap\n"
    "  hold3 | hold10    touch: pause 1 h, info page\n"
    "  pir               pretend motion\n"
    "  away <hours>      pretend the last motion was <hours> ago (then 'pir' → welcome back)\n"
    "  settime YYYY-MM-DD HH:MM:SS   set the clock by hand (NTP corrects it later)\n"
    "  loc <lat> <lon>   set the location for the weather, e.g. loc 52.52 13.40 (kept in flash)\n"
    "  ars <key>         set the regional key (ARS, 12 digits) for the warnings (kept in flash)\n"
    "  place [clear]     show or erase location and regional key\n"
    "  wx                show the weather and fetch it again now\n"
    "  wx test <code> <temp> | wx test off   pretend a weather (WMO code) for 30 min\n"
    "  warn              show the warnings and fetch them again now\n"
    "  warn test <1..4> [text] | warn test off   pretend a warning for 30 min\n"
    "  p 2 165 210 210 | p a b-10 | x 5 3 200 255 255   calibration gains as in the hardware test (RAM); x 5 3 marks a pixel for the web preview\n"
    "  cal               print the calibration | cal save | cal revert (load from flash) | cal reset (all 255)\n"
    "  toff <c>          temperature correction in °C, e.g. toff 1.0 (kept in flash)\n"
    "  light             brightness points and night threshold (set in the web interface)\n"
    "  tg                Telegram: token set?, allowed chats, stored messages; asks Telegram now\n"
    "  update            show the update state and ask GitHub again now\n"
    "  update install    install the newer version from GitHub (same as the button in the web interface)\n"
    "  matrix off|on     diagnostics: keep the matrix dark (halo keeps running)\n"
    "  halo <r> <g> <b>  diagnostics: steady halo colour at full level, e.g. halo 0 0 255\n"
    "  halo off          halo back to normal\n"
    "  wifi              open the setup hotspot now\n"
    "  wifireset         forget the saved Wi-Fi and restart\n"
    "  restart"));
}

static void printStatus(uint32_t now) {
  struct tm t;
  char tbuf[24] = "unknown";
  if (localNow(t)) strftime(tbuf, sizeof tbuf, "%Y-%m-%d %H:%M:%S", &t);
  const char* ns = netOnline() ? "online" : netSetupActive() ? "setup hotspot" : "connecting";
  char temp[32] = "--";
  if (tempValid()) snprintf(temp, sizeof temp, "%.1f (raw %.2f)", tempC(), tempRawC());
  Serial.printf("time %s | wifi %s", tbuf, ns);
  if (netOnline()) Serial.printf(" %s %d dBm", netIp().c_str(), netRssi());
  Serial.printf(" | LDR %u %s | level disp %u halo %u | temp %s °C (%u sensor) | %s, motion %d, idle %lus%s | layer %s | %u mA | heap %lu\n",
                ldr(), night() ? "night" : "day", displayLevel(), haloLevel(), temp, tempSensorCount(),
                present ? "present" : "away", motion(), (unsigned long)((now - lastActivity) / 1000),
                pauseUntil ? " | PAUSED" : "", layersCurrentName(), lastMa, (unsigned long)ESP.getFreeHeap());
  Weather wx;
  if (weatherGet(wx)) Serial.printf("  weather %.1f °C code %u%s", wx.temp, wx.code, wx.test ? " (test)" : "");
  else Serial.print(place().hasCoords ? "  weather -" : "  weather - (no location, see loc)");
  Serial.printf(" | warnings: max level %u%s", warningsMaxLevel(), place().ars[0] ? "" : " (no regional key, see ars)");
  Serial.printf(" | FW " FW_VERSION "%s\n", otaAvailable() ? ", update available" : "");
}

static void handleSerial(uint32_t now) {
  static char line[128];
  static uint8_t len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { if (len < sizeof line - 1) line[len++] = c; continue; }
    if (!len) continue;
    line[len] = 0; len = 0;
    String cmd(line); cmd.trim();
    if (cmd == "h" || cmd == "help") printHelp();
    else if (cmd == "s") printStatus(now);
    else if (cmd == "log") { logOn = !logOn; Serial.printf("log %s\n", logOn ? "on" : "off"); }
    else if (cmd == "tap") injectTouchEvent(T_TAP);
    else if (cmd == "dtap") injectTouchEvent(T_DOUBLE);
    else if (cmd == "hold3") injectTouchEvent(T_PAUSE);
    else if (cmd == "hold10") injectTouchEvent(T_INFO);
    else if (cmd == "pir") {
      if (welcomeAfterMs() && now - lastMotion >= welcomeAfterMs()) layersWelcome();
      lastMotion = lastActivity = now;
    }
    else if (cmd.startsWith("away ")) {
      uint32_t h = cmd.substring(5).toInt();
      lastMotion = now - h * 3600000UL;
      Serial.printf("last motion set to %lu h ago\n", (unsigned long)h);
    }
    else if (cmd.startsWith("settime ")) {
      struct tm t = {};
      if (sscanf(cmd.c_str() + 8, "%d-%d-%d %d:%d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday,
                 &t.tm_hour, &t.tm_min, &t.tm_sec) == 6) {
        t.tm_year -= 1900; t.tm_mon -= 1; t.tm_isdst = -1;
        setClock(mktime(&t));                           // local time, TZ is set by configTzTime
        Serial.println("clock set");
      } else Serial.println("format: settime 2026-12-31 23:58:50");
    }
    else if (cmd.startsWith("loc ")) {
      float lat, lon;
      if (sscanf(cmd.c_str() + 4, "%f %f", &lat, &lon) == 2 && placeSetCoords(lat, lon)) {
        placePrint();
        weatherTestOff();                               // fetch for the new place right away
      } else Serial.println("format: loc 52.520 13.405 (decimal degrees, point as separator)");
    }
    else if (cmd.startsWith("ars ")) {
      String k = cmd.substring(4); k.trim();
      if (placeSetArs(k.c_str())) { placePrint(); warningsTestOff(); }
      else Serial.println("format: ars 110000000000 (5 to 12 digits; only the district part, the first 5, is used)");
    }
    else if (cmd == "place") placePrint();
    else if (cmd == "place clear") { placeClear(); Serial.println("location and regional key erased"); }
    else if (cmd == "wx") { weatherPrint(); fetchWeatherNow(); }
    else if (cmd == "wx test off") { weatherTestOff(); Serial.println("weather test off"); }
    else if (cmd.startsWith("wx test ")) {
      int code; float temp;
      if (sscanf(cmd.c_str() + 8, "%d %f", &code, &temp) == 2) { weatherTest(code, temp); weatherPrint(); }
      else Serial.println("format: wx test 71 -2.5   (0 clear, 2 partly, 3 cloudy, 45 fog, 61 rain, 71 snow, 95 thunder)");
    }
    else if (cmd == "warn") { warningsPrint(); fetchWarningsNow(); }
    else if (cmd == "warn test off") { warningsTestOff(); Serial.println("warning test off"); }
    else if (cmd.startsWith("warn test ")) {
      int lvl = atoi(cmd.c_str() + 10);
      const char* sp = strchr(cmd.c_str() + 10, ' ');
      if (lvl >= 1 && lvl <= 4) { warningsTest(lvl, sp ? sp + 1 : nullptr); warningsPrint(); }
      else Serial.println("format: warn test 3 Amtliche WARNUNG vor ORKANBÖEN");
    }
    else if (cmd.startsWith("p ") || cmd.startsWith("x ")) {
      String err;
      calCommands(cmd.c_str(), err);
      Serial.print(err.length() ? err : calExport());
    }
    else if (cmd == "cal") Serial.print(calExport());
    else if (cmd == "cal save") calSave();
    else if (cmd == "cal revert") { calRevert(); Serial.print(calExport()); }
    else if (cmd == "cal reset") { calReset(); Serial.println("all gains 255, default colours (cal save to keep)"); }
    else if (cmd == "light") lightPrint();
    else if (cmd.startsWith("toff ")) {
      if (!tempSetOffset(cmd.substring(5).toFloat())) Serial.println("format: toff 1.0 (-10 to 10 °C)");
    }
    else if (cmd == "tg") { tgPrint(); tgPollNow(); }
    else if (cmd == "update") { otaPrint(); otaCheckNow(); }
    else if (cmd == "update install") Serial.println(otaInstallNow() ? "installing, see [ota] messages" : "nothing to install (run 'update' first) or busy");
    else if (cmd == "matrix off" || cmd == "matrix on") {
      matrixOff = cmd.endsWith("off");
      Serial.printf("matrix %s\n", matrixOff ? "dark (diagnostics)" : "normal");
    }
    else if (cmd == "halo off") { haloFixed = false; Serial.println("halo normal"); }
    else if (cmd.startsWith("halo ")) {
      int r, g, b;
      if (sscanf(cmd.c_str() + 5, "%d %d %d", &r, &g, &b) == 3) {
        haloFix = { uint8_t(constrain(r, 0, 255)), uint8_t(constrain(g, 0, 255)), uint8_t(constrain(b, 0, 255)) };
        haloFixed = true;
        Serial.printf("halo steady %u %u %u (diagnostics, 'halo off' to end)\n", haloFix.r, haloFix.g, haloFix.b);
      } else Serial.println("format: halo 0 0 255 | halo off");
    }
    else if (cmd == "wifi") netOpenSetup();
    else if (cmd == "wifireset") netForget();
    else if (cmd == "restart") ESP.restart();
    else Serial.println("unknown command, h for help");
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n\nWolkenpost " FW_VERSION);
  otaBegin();
  displayBegin();
  settingsBegin();
  sensorsBegin();
  netBegin();
  placeBegin();
  tgBegin();
  fetchBegin();
  layersBegin();
  lastActivity = lastMotion = millis();
  printHelp();
}

void loop() {
  uint32_t now = millis();
  sensorsUpdate(now);
  netUpdate(now);
  webUpdate(now);
  otaUpdate(now);
  handleSerial(now);

  static bool ipShown = false;                         // show the IP once after power-on
  if (!ipShown && netOnline()) { ipShown = true; layersShowIp(); }

  // ---------- presence ----------
  bool m = motion();
  bool paused = pauseUntil && (int32_t)(pauseUntil - now) > 0;
  if (!paused) pauseUntil = 0;
  if (m && !wasMotion && !paused && welcomeAfterMs() && now - lastMotion >= welcomeAfterMs()) layersWelcome();
  if (m) lastMotion = now;
  wasMotion = m;

  bool wasPresent = present;
  if (!paused && (m || touchDown())) lastActivity = now;
  present = now - lastActivity < displayTimeoutMs();
  if (takeTouchStart()) ignoreGesture = !wasPresent && !paused;

  // ---------- touch gestures ----------
  TouchEvent e = takeTouchEvent();
  if (e != T_NONE && ignoreGesture) { e = T_NONE; ignoreGesture = false; }
  if (paused) {
    if (e == T_TAP || e == T_DOUBLE) {                 // a tap ends the pause early
      pauseUntil = 0; paused = false; lastActivity = now; present = true;
      Serial.println("[pause] ended by touch");
    }
  } else {
    switch (e) {
      case T_TAP:    layersTap(now); break;
      case T_DOUBLE: layersDoubleTap(now); break;
      case T_PAUSE:
        pauseUntil = now + pauseMs(); pauseStart = now;
        Serial.printf("[pause] display and halo off for %d min\n", setNum(SN_PAUSE_MIN));
        break;
      case T_INFO:   layersShowInfo(); break;
      default: break;
    }
  }

  // ---------- frame ----------
  if (now - lastFrame < 20) return;                    // 50 frames per second
  uint32_t dt = now - lastFrame;
  lastFrame = now;

  bool pauseNote = pauseUntil && now - pauseStart < 1500;   // "Pause" shows briefly before going dark
  bool on = pauseNote || (present && !pauseUntil);
  float step = (float)dt / fadeMs();
  fade = on ? min(1.0f, fade + step) : max(0.0f, fade - step);

  clearAll();
  int8_t prog = otaProgress();
  uint8_t calLvl = 0;
  if (prog < 0 && calPreviewDraw(now, calLvl)) {       // calibration preview from the web interface
    fade = 1;
    if (otaTryLockLeds()) { lastMa = show(calLvl, 0); otaUnlockLeds(); }
    return;
  }
  if (prog >= 0) {                                     // update running: always visible, also while paused or away
    fade = 1;
    drawCentered("Update", C_UPDATE_TEXT, SMALL);
    for (int16_t x = 0; x < W * prog / 100; x++) setPx(x, H - 1, C_UPDATE);
  } else if (pauseUntil) {                             // "Pause" for 1.5 s, then it fades out with the display
    if (fade > 0) drawCentered("Pause", C_HINT, BIG);
  } else if (fade > 0 && !pauseUntil) {
    shown = layersDraw(now);
    uint32_t held = touchHeldMs(now);
    if (held > 800) {                                  // hold feedback: bar fills towards 10 s
      int16_t n = min<uint32_t>(W, held * W / HOLD_INFO_MS);
      RGB c = held >= HOLD_PAUSE_MS ? RGB{60, 110, 255} : C_HINT;
      for (int16_t x = 0; x < n; x++) setPx(x, H - 1, c);
    }
  }
  // Halo: while the display is on it belongs to the layers (weather etc.); while it is off and dark the
  // warm night light shows. In between both are mixed with the display fade, so there is no jump.
  uint8_t hl = haloLevel();
  if (!pauseUntil && fade == 0 && layersAwayHalo(now)) hl = WARN_HALO_AWAY;   // nobody here: dim, steady warning colour
  else if (prog < 0) {
    RGB off = (!pauseUntil && night()) ? setCol(SC_NIGHT) : C_BLACK;         // night light only when off and dark
    uint8_t f = fade * 255;
    for (uint16_t i = 0; i < HALO_LEDS; i++) halo[i] = blend(off, halo[i], f);
  }
  uint8_t dl = displayLevel() * fade;
  if (matrixOff) dl = 0;
  if (haloFixed) { fillHalo(haloFix); hl = 255; }
  if (otaTryLockLeds()) {                              // skip the frame while a download writes to flash
    lastMa = show(dl, hl);
    otaUnlockLeds();
  }

  if (logOn && now - lastLog > 2000) { lastLog = now; printStatus(now); }
}
