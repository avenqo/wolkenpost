#include "layers.h"
#include "display.h"
#include "sensors.h"
#include "net.h"
#include "place.h"
#include "weather.h"
#include "warnings.h"
#include "fetch.h"
#include "ota.h"
#include "web.h"
#include "settings.h"
#include "telegram.h"
#include <math.h>
#include <Preferences.h>

// ---------- seconds per page ----------
const char* const PAGE_NAMES[PAGE_COUNT] = { "Uhrzeit", "Datum", "Wetter jetzt", "Wetter heute (tiefste und höchste)",
                                              "Raumtemperatur", "Mond (nur abends und nachts)" };
static uint8_t secs[PAGE_COUNT];
enum SecIdx : uint8_t { S_CLOCK, S_DATE, S_WX_NOW, S_WX_DAY, S_INDOOR, S_MOON };

static void loadPageSecs() {
  memcpy(secs, PAGE_SECS_DEFAULT, sizeof secs);
  Preferences prefs;
  if (prefs.begin("pages", true)) {                 // fails when nothing was ever saved
    uint8_t s[PAGE_COUNT];
    if (prefs.getBytesLength("secs") == sizeof s && prefs.getBytes("secs", s, sizeof s) == sizeof s) {
      bool ok = true;
      for (uint8_t v : s) ok &= v <= PAGE_SECS_MAX;
      if (ok) memcpy(secs, s, sizeof secs);
    }
    prefs.end();
  }
  Serial.printf("[pages] seconds: clock %u, date %u, weather %u+%u, indoor %u, moon %u\n",
                secs[0], secs[1], secs[2], secs[3], secs[4], secs[5]);
}

const uint8_t* pageSecs() { return secs; }

bool pageSecsSet(const uint8_t* s) {
  for (uint8_t i = 0; i < PAGE_COUNT; i++) if (s[i] > PAGE_SECS_MAX) return false;
  Preferences prefs;
  if (!prefs.begin("pages", false)) return false;
  bool ok = prefs.putBytes("secs", s, PAGE_COUNT) == PAGE_COUNT;
  prefs.end();
  if (ok) memcpy(secs, s, sizeof secs);
  Serial.printf("[pages] seconds per page %s\n", ok ? "saved" : "NOT saved (flash error)");
  return ok;
}

static const char* const WEEKDAYS_DE[] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };
static const char* const WEEKDAYS_EN[] = { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" };

// Display text in the language chosen in the web interface (German or English)
static const char* tr(const char* de, const char* en) { return uiEnglish() ? en : de; }

// =====================================================================================
// 0 Info page – hold the touch spot for 10 s
// =====================================================================================
class InfoLayer : public Layer {
  Scroller sc;
  bool on = false;
  uint8_t passes = 1;
public:
  const char* name() const override { return "info"; }
  void show() {
    char buf[160];
    if (netOnline())
      snprintf(buf, sizeof buf, tr("WLAN %d dBm | IP %s, Web: wolkenpost.local | FW " FW_VERSION "%s%s | Ort %s | Warngebiet %s",
                                   "Wi-Fi %d dBm | IP %s, web: wolkenpost.local | FW " FW_VERSION "%s%s | location %s | warning area %s"),
               netRssi(), netIp().c_str(), otaAvailable() ? tr(", neu: ", ", new: ") : "", otaAvailable() ? otaStatus().latest : "",
               place().hasCoords ? "ok" : tr("fehlt", "missing"), place().ars[0] ? "ok" : tr("fehlt", "missing"));
    else if (netSetupActive())
      snprintf(buf, sizeof buf, tr("WLAN einrichten: Hotspot %s | FW " FW_VERSION, "Wi-Fi setup: hotspot %s | FW " FW_VERSION), AP_NAME);
    else
      snprintf(buf, sizeof buf, "%s", tr("WLAN getrennt | FW " FW_VERSION, "Wi-Fi disconnected | FW " FW_VERSION));
    sc.set(buf);
    on = true;
    passes = 1;
  }
  void showIp() {                                    // once after power-on, as soon as the Wi-Fi is connected
    char buf[64];
    snprintf(buf, sizeof buf, "IP %s", netIp().c_str());
    sc.set(buf);
    on = true;
    passes = 2;
  }
  bool active(uint32_t) override { return on; }
  void draw(uint32_t now) override {
    sc.draw(now, setCol(SC_TEXT));
    if (sc.passes >= passes) on = false;
  }
  void ack() override { on = false; }
  void replay() override { show(); }
};

// =====================================================================================
// 1 Warning – DWD and MoWaS from NINA. Level 2 and higher interrupts and scrolls the headlines,
//   then stays as an icon on the clock page; the halo shows the severity colour as long as it is valid.
// =====================================================================================
class WarningLayer : public Layer {
  Scroller sc;
  bool on = false, replayAll = false;
  uint8_t level = 0;
  uint32_t shownKeys[WARN_MAX];
  uint8_t nShown = 0;
  uint32_t done[16] = {};             // warnings already shown or acknowledged (ring)
  uint8_t doneNext = 0;
  Warnings w;
  uint32_t lastRead = 0;

  bool isDone(uint32_t k) { for (uint32_t d : done) if (d == k) return true; return false; }
  void markDone(uint32_t k) { if (!isDone(k)) { done[doneNext] = k; doneNext = (doneNext + 1) % 16; } }
  void read(uint32_t now) {
    if (lastRead && now - lastRead < 1000) return;
    lastRead = now;
    warningsGet(w);
  }
  void finish() {
    for (uint8_t i = 0; i < nShown; i++) markDone(shownKeys[i]);
    on = false; nShown = 0;
  }
public:
  const char* name() const override { return "warning"; }
  bool active(uint32_t now) override {
    read(now);
    if (on) return true;
    char buf[sizeof sc.text] = "";
    nShown = 0; level = 0;
    for (uint8_t i = 0; i < w.n; i++) {
      const Warning& x = w.w[i];
      if (!replayAll && (x.level < WARN_INTERRUPT_LEVEL || isDone(x.key))) continue;
      if (buf[0] && strlen(buf) + strlen(x.text) + 6 >= sizeof buf) break;
      if (buf[0]) strlcat(buf, "  +++  ", sizeof buf);
      strlcat(buf, x.text, sizeof buf);
      shownKeys[nShown++] = x.key;
      level = max(level, x.level);
    }
    replayAll = false;
    if (!nShown) return false;
    Serial.printf("[warn] showing: %s\n", buf);
    sc.set(buf);
    on = true;
    return true;
  }
  void draw(uint32_t now) override {
    sc.draw(now, C_WARN[level]);
    if (sc.passes >= WARN_SCROLL_PASSES) finish();
  }
  bool haloAlways() const override { return true; }
  bool drawHalo(uint32_t now) override {
    read(now);
    uint8_t top = w.n ? w.w[0].level : 0;
    if (top < WARN_INTERRUPT_LEVEL && !on) return false;
    RGB c = C_WARN[max(top, level)];
    if (on) fillHalo(scale(c, 150 + 105 * sinf(now / 400.0f)));   // pulses while the text runs
    else fillHalo(c);                                               // steady while the warning is valid
    return true;
  }
  void ack() override { finish(); }
  void replay() override { on = false; replayAll = true; lastRead = 0; }
};

// =====================================================================================
// 2 Message – a direct message from Telegram scrolls once every few minutes (web interface) until someone taps while it
//   runs; then the sender gets "read". A tap while it waits shows it at once (not yet read). Unread messages expire
//   at the end of their day (telegram.cpp). A run shows all waiting messages one after the other, oldest first; a new message
//   starts a run at once. The halo breathes in the message colour while a run is on screen.
// =====================================================================================
class MessageLayer : public Layer {
  Scroller sc;
  TgMsg list[TG_MAX_MSGS];
  uint8_t n = 0, showing = 0;          // number of the message on screen, 0 = none
  uint8_t pos = 0;                     // index among the waiting direct messages within the current run
  bool running = false, startNow = true;
  uint32_t lastRead = 0, runEnd = 0, newest = 0;    // runEnd: millis when the last run ended; newest: latest arrival already run
  bool replaying = false;              // double tap: the last read message once more
  char lastText[sizeof sc.text] = "";

  void read(uint32_t now) {
    if (lastRead && now - lastRead < 1000) return;
    lastRead = now;
    n = tgMessages(list);
  }
  const TgMsg* direct(uint8_t k) const {          // k-th waiting direct message, oldest first
    for (uint8_t i = 0; i < n; i++) if (list[i].type == TG_DIRECT && k-- == 0) return &list[i];
    return nullptr;
  }
  bool arrived() const {                          // a message newer than the last run came in
    for (uint8_t i = 0; i < n; i++) if (list[i].type == TG_DIRECT && list[i].start > newest) return true;
    return false;
  }
public:
  const char* name() const override { return "message"; }
  bool active(uint32_t now) override {
    read(now);
    if (replaying) return true;
    if (!direct(0)) { running = false; showing = 0; return false; }
    if (!running && (startNow || arrived() || now - runEnd >= msgRepeatMs())) {   // interval read each time: a change in the web applies at once
      running = true; startNow = false; pos = 0;
      for (uint8_t i = 0; i < n; i++) if (list[i].type == TG_DIRECT && list[i].start > newest) newest = list[i].start;
    }
    if (!running) return false;
    const TgMsg* m = direct(pos);
    if (!m) {                                     // run over: again after the interval set in the web
      running = false; showing = 0; runEnd = now;
      return false;
    }
    if (m->num != showing) {
      showing = m->num;
      char buf[sizeof sc.text];
      char pre[TG_NAME_LEN];
      tgPrefix(m->chat, m->from, pre, sizeof pre);
      if (pre[0]) snprintf(buf, sizeof buf, "%s: %s", pre, m->text);
      else strlcpy(buf, m->text, sizeof buf);
      sc.set(buf);
      Serial.printf("[tg] showing message %u\n", showing);
    }
    return true;
  }
  void draw(uint32_t now) override {
    sc.draw(now, setCol(SC_MSG));
    if (sc.passes < (replaying ? 1 : msgPasses())) return;
    if (replaying) { replaying = false; showing = 0; return; }
    pos++; showing = 0;                           // once through: the next waiting message, or the run ends
  }
  bool drawHalo(uint32_t now) override {
    if (replaying) return false;
    fillHalo(scale(setCol(SC_MSG), 150 + 100 * sinf(now / 900.0f)));
    return true;
  }
  void ack() override {
    if (replaying) { replaying = false; showing = 0; return; }
    if (!showing) return;
    strlcpy(lastText, sc.text, sizeof lastText);
    tgAck(showing);                    // removed from the list, so pos now points at the next one
    showing = 0;
    lastRead = 0;                      // next message, if any, at once
  }
  // Tap while a message waits but does not run: show it now. False if none waits.
  bool showNow() {
    lastRead = 0;
    read(millis());
    if (!direct(0)) return false;
    startNow = true; running = false; showing = 0;
    return true;
  }
  void replay() override {
    if (!lastText[0]) return;
    sc.set(lastText);
    replaying = true;
  }
  uint8_t scene(uint32_t now) const override { (void)now; return replaying ? 0 : showing; }
};

// =====================================================================================
// 4 Countdown – "Silvester: noch 10 Tage" for each countdown from Telegram, about every hour (web interface),
//   at random a little earlier or later; a new countdown shows a few seconds after it arrived.
// =====================================================================================
class CountdownLayer : public Layer {
  Scroller sc;
  bool on = false;
  uint32_t due = 0, lastCheck = 0;
  uint8_t known = 0;                   // countdowns seen at the last check
  bool started = false;
  TgMsg list[TG_MAX_MSGS];

  static uint32_t interval() { return countdownEveryMs() / 100 * random(75, 126); }
public:
  const char* name() const override { return "countdown"; }
  bool active(uint32_t now) override {
    if (on) return true;
    if (lastCheck && now - lastCheck < 1000) return false;
    lastCheck = now;
    if (!timeValid()) return false;
    uint8_t n = tgMessages(list), c = 0;
    for (uint8_t i = 0; i < n; i++) c += list[i].type == TG_COUNTDOWN;
    if (!started) { started = true; known = c; due = now + interval(); }
    if (c > known) due = now + TG_COUNTDOWN_NEW_MS;
    known = c;
    if (!c || (int32_t)(now - due) < 0) return false;
    char buf[sizeof sc.text] = "", one[sizeof sc.text];
    time_t t = time(nullptr);
    for (uint8_t i = 0; i < n; i++) {
      if (list[i].type != TG_COUNTDOWN) continue;
      tgCountdownText(list[i], t, one, sizeof one);
      if (buf[0] && strlen(buf) + strlen(one) + 6 >= sizeof buf) break;
      if (buf[0]) strlcat(buf, "  +++  ", sizeof buf);
      strlcat(buf, one, sizeof buf);
    }
    sc.set(buf);
    on = true;
    due = now + interval();
    return true;
  }
  void draw(uint32_t now) override {
    sc.draw(now, setCol(SC_MSG));
    if (sc.passes >= msgPasses()) on = false;
  }
  void ack() override { on = false; }
  void replay() override { due = millis(); lastCheck = 0; }
};

// =====================================================================================
// 5 New Year's Eve – seconds countdown from 23:59:00, fireworks until 00:10
// =====================================================================================
class NewYearLayer : public Layer {
  struct Burst { int8_t x, y; RGB c; uint32_t start; bool used; };
  Burst bursts[4] = {};
  uint8_t haloEnergy[HALO_LEDS] = {};
  RGB haloColour[HALO_LEDS] = {};
  uint32_t lastSpawn = 0, phaseStart = 0, lastDraw = 0;
  bool textPhase = false;
  int ackedYear = 0;
  Scroller sc;
  struct tm t;

  static RGB randomColour() {
    static const RGB cols[] = { {255, 40, 40}, {40, 255, 80}, {60, 120, 255}, {255, 200, 40},
                                {255, 60, 220}, {60, 230, 255}, {255, 255, 255} };
    return cols[random(sizeof cols / sizeof cols[0])];
  }
  void spawn(uint32_t now) {
    for (Burst& b : bursts) {
      if (b.used) continue;
      b = { int8_t(random(3, W - 3)), int8_t(random(2, H - 2)), randomColour(), now, true };
      uint16_t start = random(HALO_LEDS), len = random(6, 11);
      for (uint16_t i = 0; i < len; i++) {
        haloEnergy[(start + i) % HALO_LEDS] = 255;
        haloColour[(start + i) % HALO_LEDS] = b.c;
      }
      return;
    }
  }
  void drawFireworks(uint32_t now) {
    if (now - lastSpawn > (uint32_t)random(250, 700)) { spawn(now); lastSpawn = now; }
    for (Burst& b : bursts) {
      if (!b.used) continue;
      uint32_t age = now - b.start;
      if (age > 800) { b.used = false; continue; }
      int8_t r = age / 110;
      RGB c = scale(b.c, 255 - age * 255 / 800);
      if (r == 0) { setPx(b.x, b.y, {255, 255, 255}); continue; }
      int8_t d = (r * 7 + 5) / 10;                     // diagonal ≈ r × 0.7
      const int pts[8][2] = { {r, 0}, {-r, 0}, {0, r}, {0, -r}, {d, d}, {-d, d}, {d, -d}, {-d, -d} };
      for (auto& p : pts) setPx(b.x + p[0], b.y + p[1], c);
    }
  }
public:
  const char* name() const override { return "new year"; }
  bool active(uint32_t) override {
    if (!localNow(t)) return false;
    bool countdown = t.tm_mon == 11 && t.tm_mday == 31 && t.tm_hour == 23 && t.tm_min == 59;
    bool party = t.tm_mon == 0 && t.tm_mday == 1 && t.tm_hour == 0 && t.tm_min < 10;
    if (countdown) return ackedYear != t.tm_year + 1901;
    if (party) return ackedYear != t.tm_year + 1900;
    return false;
  }
  void draw(uint32_t now) override {
    bool resumed = now - lastDraw > 1000;                    // first frame, or back after dark, pause or another layer
    lastDraw = now;
    if (t.tm_mon == 11) {                                    // 23:59:xx
      char buf[12];
      int left = 60 - t.tm_sec;
      snprintf(buf, sizeof buf, "%d", left);
      drawCentered(buf, blend(C_CLOCK, {255, 30, 30}, (60 - left) * 255 / 60), BIG, true);
      phaseStart = now; textPhase = false;
      return;
    }
    if (resumed) { phaseStart = now; textPhase = false; }    // e.g. online or awake only after 00:00: fireworks first
    if (!textPhase && now - phaseStart > 12000) {            // 12 s fireworks, then the greeting
      char buf[40];
      snprintf(buf, sizeof buf, tr("Frohes neues Jahr %d!", "Happy New Year %d!"), t.tm_year + 1900);
      sc.set(buf);
      textPhase = true;
    }
    if (textPhase) {
      sc.draw(now, setCol(SC_TEXT));
      if (sc.passes >= 1) { textPhase = false; phaseStart = now; }
    } else {
      drawFireworks(now);
    }
  }
  bool drawHalo(uint32_t now) override {
    (void)now;
    if (t.tm_mon == 11) {                                    // halo fills up during the last minute
      uint16_t n = (t.tm_sec + 1) * HALO_LEDS / 60;
      for (uint16_t i = 0; i < HALO_LEDS; i++) halo[i] = i < n ? C_CLOCK : C_BLACK;
      return true;
    }
    for (uint16_t i = 0; i < HALO_LEDS; i++) {
      halo[i] = scale(haloColour[i], haloEnergy[i]);
      haloEnergy[i] = haloEnergy[i] * 230 / 256;             // decay
    }
    return true;
  }
  void ack() override {
    ackedYear = (t.tm_mon == 11) ? t.tm_year + 1901 : t.tm_year + 1900;
  }
  void replay() override { ackedYear = 0; lastDraw = 0; }   // back until 00:10, starting with fireworks
};

// =====================================================================================
// 6 Welcome back – first motion after 16 h without motion
// =====================================================================================
class WelcomeLayer : public Layer {
  Scroller sc;
  bool on = false;
  uint32_t start = 0;
public:
  const char* name() const override { return "welcome"; }
  void trigger() { sc.set(tr("Willkommen zur\xC3\xBC" "ck!", "Welcome back!")); on = true; start = 0; }
  bool active(uint32_t) override { return on; }
  void draw(uint32_t now) override {
    if (!start) start = now;
    sc.draw(now, setCol(SC_TEXT));
    if (sc.passes >= 1) on = false;
  }
  bool drawHalo(uint32_t now) override {
    if (!start) return false;
    uint32_t a = now - start;
    fillHalo(scale(setCol(SC_NIGHT), a >= 1500 ? 255 : a * 255 / 1500));   // short warm fade-in
    return true;
  }
  void ack() override { on = false; }
  void replay() override { trigger(); }
};

// =====================================================================================
// 9 Base rotation – clock, date, weather, indoor temperature, moon after sunset, Wi-Fi setup hint
// =====================================================================================

// Weather icons, 8×8. Letters pick the colour; precipitation is animated below the cloud.
static RGB iconColour(char ch, bool night) {
  switch (ch) {
    case 'Y': return night ? C_MOON : RGB{255, 190, 30};    // sun (moon at night)
    case 'W': return {200, 200, 210};                        // cloud
    case 'G': return {100, 100, 115};                        // dark cloud, fog
    case 'M': return C_MOON;
  }
  return C_BLACK;
}
static const char* const ICON_SUN[8] = {
  "Y..Y..Y.", "..YYY...", ".YYYYY..", "YYYYYYY.", ".YYYYY..", "..YYY...", "Y..Y..Y.", "........" };
static const char* const ICON_MOON[8] = {
  "..MMM...", ".MM.....", "MM......", "MM......", "MM......", ".MM.....", "..MMM...", "........" };
static const char* const ICON_PARTLY[8] = {
  "Y.Y.....", ".YY.....", "YYYY....", ".YY.WW..", "...WWWW.", "..WWWWWW", ".WWWWWWW", "........" };
static const char* const ICON_CLOUD[8] = {
  "........", "...WW...", "..WWWW..", ".WWWWWW.", "WWWWWWWW", "WWWWWWWW", ".WWWWWW.", "........" };
static const char* const ICON_CLOUD_TOP[8] = {   // with rain, snow or lightning below
  "..WWW...", ".WWWWWW.", "WWWWWWWW", ".WWWWWW.", "........", "........", "........", "........" };

static void drawIcon(int16_t x0, const char* const rows[8], bool night, char recolour = 0, RGB rc = C_BLACK) {
  for (uint8_t y = 0; y < 8; y++)
    for (uint8_t x = 0; x < 8; x++) {
      char ch = rows[y][x];
      if (ch == '.') continue;
      setPx(x0 + x, y, ch == recolour ? rc : iconColour(ch, night));
    }
}

static void drawWeatherIcon(int16_t x0, const Weather& wx, uint32_t now) {
  bool night = !wx.isDay;
  switch (weatherKind(wx.code)) {
    case WK_CLEAR:  drawIcon(x0, night ? ICON_MOON : ICON_SUN, night); break;
    case WK_PARTLY: drawIcon(x0, ICON_PARTLY, night); break;
    case WK_CLOUDY: drawIcon(x0, ICON_CLOUD, night, 'W', {150, 150, 165}); break;
    case WK_FOG:
      for (uint8_t y = 1; y < 8; y += 2)
        for (uint8_t x = 0; x < 8; x++)
          if ((x + y + now / 400) % 5 != 0) setPx(x0 + x, y, iconColour('G', night));
      break;
    case WK_RAIN: {
      drawIcon(x0, ICON_CLOUD_TOP, night, 'W', {150, 150, 165});
      static const uint8_t cols[] = { 1, 3, 5, 6 }, phase[] = { 0, 2, 1, 3 };
      for (uint8_t i = 0; i < 4; i++) setPx(x0 + cols[i], 4 + (now / 110 + phase[i]) % 4, {60, 120, 255});
      break;
    }
    case WK_SNOW: {
      drawIcon(x0, ICON_CLOUD_TOP, night);
      static const uint8_t cols[] = { 1, 4, 6 }, phase[] = { 0, 2, 1 };
      for (uint8_t i = 0; i < 3; i++) {
        uint8_t step = (now / 350 + phase[i]) % 4;
        setPx(x0 + cols[i] + (step & 1), 4 + step, {230, 235, 255});
      }
      break;
    }
    case WK_THUNDER: {
      drawIcon(x0, ICON_CLOUD_TOP, night, 'W', {110, 110, 125});
      uint32_t t = now % 2600;
      if (t < 900 || (t > 1100 && t < 1250)) {
        const int8_t bolt[][2] = { {4, 4}, {3, 5}, {4, 5}, {3, 6}, {2, 7} };
        for (auto& b : bolt) setPx(x0 + b[0], b[1], {255, 220, 0});
      }
      break;
    }
  }
}

static RGB tempColour(float v, int16_t cold, int16_t hot) {
  return v < cold ? setCol(SC_COLD) : v > hot ? setCol(SC_HOT) : setCol(SC_TEXT);
}

static void formatTemp(char* buf, size_t size, float v) {   // whole degrees: "-3°", "12°"
  int d = (int)lroundf(v);
  snprintf(buf, size, "%d\xC2\xB0", d);
}

// Halo colour by weather, day and night (dim at night, no thunder flashes); no weather: halo off
static bool weatherHalo(uint32_t now) {
  Weather wx;
  if (!weatherGet(wx)) return false;
  switch (weatherKind(wx.code)) {
    case WK_CLEAR:  fillHalo(setCol(wx.isDay ? SC_W_SUN : SC_W_CLEAR_NIGHT)); break;
    case WK_PARTLY: fillHalo(setCol(wx.isDay ? SC_W_PARTLY : SC_W_PARTLY_NIGHT)); break;
    case WK_CLOUDY: fillHalo(setCol(SC_W_CLOUDY)); break;
    case WK_FOG:    fillHalo(scale(setCol(SC_W_FOG), 150 + 60 * sinf(now / 2500.0f))); break;
    case WK_RAIN:                                     // blue, breathing slowly (all LEDs together)
      fillHalo(scale(setCol(SC_W_RAIN), 185 + 50 * sinf(now / 2000.0f)));
      break;
    case WK_SNOW:                                     // cold blue-white, slowly drifting towards white
      fillHalo(blend(setCol(SC_W_SNOW), {210, 220, 245}, 60 + 60 * sinf(now / 2500.0f)));
      break;
    case WK_THUNDER: {                                // violet, with a flash now and then
      uint32_t t = now % 7300;
      bool flash = !night() && (t < 90 || (t > 220 && t < 300));   // no flashes in the dark
      fillHalo(flash ? RGB{255, 255, 255} : setCol(SC_W_THUNDER));
      break;
    }
  }
  return true;
}
static float moonPhase(time_t now) {                // 0 = new moon, 0.5 = full moon
  const double ref = 947182440.0;                   // new moon 6 Jan 2000 18:14 UTC
  const double synodic = 29.530588853 * 86400.0;
  double p = fmod((double)now - ref, synodic) / synodic;
  return (float)(p < 0 ? p + 1 : p);
}

class BaseLayer : public Layer {
  enum Page : uint8_t { CLOCK, DATE, WEATHER, INDOOR, MOON, MSG, SETUP, PAGES };
  uint8_t page = CLOCK;
  uint32_t pageStart = 0;
  Scroller setupText;
  Scroller msgText;                                  // period message from Telegram
  bool msgFits = false;
  uint8_t msgNum = 0;                                // the period message shown last; the next turn takes the next one
  TgMsg tg[TG_MAX_MSGS];
  uint8_t nTg = 0;
  uint32_t tgRead = 0;

  const TgMsg* periodAfter(uint8_t num) {            // next period message running now, after number num (round robin)
    uint32_t now = millis();
    if (!tgRead || now - tgRead > 1000) { tgRead = now; nTg = tgMessages(tg); }
    time_t t = time(nullptr);
    const TgMsg* first = nullptr;
    const TgMsg* next = nullptr;
    for (uint8_t i = 0; i < nTg; i++) {
      const TgMsg& m = tg[i];
      if (m.type != TG_PERIOD || t < (time_t)m.start || t >= (time_t)m.end) continue;
      if (!first || m.num < first->num) first = &m;
      if (m.num > num && (!next || m.num < next->num)) next = &m;
    }
    return next ? next : first;
  }
  struct tm t;

  uint32_t duration(uint8_t p) const {               // ms; SETUP: 0 = one scroll pass
    switch (p) {
      case CLOCK:   return secs[S_CLOCK] * 1000UL;
      case DATE:    return secs[S_DATE] * 1000UL;
      case WEATHER: return (secs[S_WX_NOW] + secs[S_WX_DAY]) * 1000UL;
      case INDOOR:  return secs[S_INDOOR] * 1000UL;
      case MOON:    return secs[S_MOON] * 1000UL;
      case MSG:     return setNum(SN_MSG_SECS) * 1000UL;
    }
    return 0;
  }
  bool weatherDayPart(uint32_t now) const {          // weather page: min/max part (after the "now" part)
    return page == WEATHER && (int32_t)(now - pageStart) >= (int32_t)(secs[S_WX_NOW] * 1000UL);
  }
  bool available(uint8_t p) {
    if (p != SETUP && !duration(p)) return false;     // switched off in the web interface
    switch (p) {
      case CLOCK:  return timeValid();
      case DATE:   return timeValid();
      case WEATHER: { Weather wx; return weatherGet(wx); }
      case INDOOR: return tempValid();
      case MOON:   return afterSunset();
      case MSG:    return timeValid() && periodAfter(0);
      case SETUP:  return netSetupActive();
    }
    return false;
  }
  void nextPage(uint32_t now) {
    for (uint8_t i = 1; i <= PAGES; i++) {
      uint8_t p = (page + i) % PAGES;
      if (available(p)) { page = p; break; }
    }
    pageStart = now;
    if (page == MSG) {
      const TgMsg* m = periodAfter(msgNum);
      if (m) msgNum = m->num;
      msgText.set(m ? m->text : "");
      msgFits = textWidth(msgText.text, BIG) <= W;
    }
    if (page == SETUP) {
      char buf[80];
      snprintf(buf, sizeof buf, tr("WLAN einrichten: mit dem Handy ins WLAN \"%s\"", "Wi-Fi setup: connect your phone to the Wi-Fi \"%s\""), AP_NAME);
      setupText.set(buf);
    }
  }
  bool afterSunset() {
    if (!localNow(t)) return false;
    int16_t m = t.tm_hour * 60 + t.tm_min, rise, set;
    if (sunTimesToday(rise, set)) return m >= set || m < rise;
    return t.tm_hour >= 17 || t.tm_hour < 7;          // no weather yet: rough winter times
  }
  void drawClock() {
    char buf[8];
    if (localNow(t)) snprintf(buf, sizeof buf, "%02d:%02d", t.tm_hour, t.tm_min);
    else strcpy(buf, "--:--");
    drawCentered(buf, C_CLOCK, BIG, true);
    uint8_t lvl = warningsMaxLevel();                 // warning icon in the top right corner
    if (lvl) {
      RGB c = C_WARN[lvl];
      setPx(30, 0, c); setPx(29, 1, c); setPx(31, 1, c);
      setPx(29, 2, c); setPx(30, 2, c); setPx(31, 2, c);
    }
    if (otaAvailable()) setPx(W - 1, H - 1, C_UPDATE);   // update available: one pixel bottom right
  }
  void drawWeather(uint32_t now) {
    Weather wx;
    if (!weatherGet(wx)) return;
    drawWeatherIcon(0, wx, now);
    char buf[16];
    if (!weatherDayPart(now) || isnan(wx.tMin) || isnan(wx.tMax)) {   // current temperature
      formatTemp(buf, sizeof buf, wx.temp);
      int16_t w = textWidth(buf, BIG);
      drawText(9 + (W - 9 - w) / 2, 0, buf, tempColour(wx.temp, setNum(SN_OUT_COLD), setNum(SN_OUT_HOT)), BIG);
    } else {                                                          // today: min and max
      char lo[8], hi[8];
      formatTemp(lo, sizeof lo, wx.tMin);
      formatTemp(hi, sizeof hi, wx.tMax);
      int16_t wl = textWidth(lo, SMALL), wh = textWidth(hi, SMALL);
      int16_t x = 9 + (W - 9 - (wl + 4 + wh)) / 2;
      drawText(x, 1, lo, setCol(SC_COLD), SMALL);
      drawText(x + wl + 4, 1, hi, setCol(SC_HOT), SMALL);
    }
  }
  void drawDate() {
    if (!localNow(t)) return;
    char buf[16];
    snprintf(buf, sizeof buf, "%s %d.%d.", (uiEnglish() ? WEEKDAYS_EN : WEEKDAYS_DE)[t.tm_wday], t.tm_mday, t.tm_mon + 1);
    drawCentered(buf, C_DATE, SMALL);
  }
  void drawIndoor() {
    static const char* HOUSE[7] = { "..#..", ".###.", "#####", "#...#", "#.#.#", "#.#.#", "#####" };   // 5×7
    char buf[24];
    float v = tempC();
    int tenths = (int)lroundf(v * 10);
    snprintf(buf, sizeof buf, "%s%d%c%d\xC2\xB0", tenths < 0 ? "-" : "", abs(tenths) / 10, uiEnglish() ? '.' : ',', abs(tenths) % 10);
    RGB c = v < setNum(SN_IN_COLD) ? setCol(SC_COLD) : v > setNum(SN_IN_HOT) ? setCol(SC_HOT) : C_INDOOR;   // own colour (calibration tab)
    int16_t tw = textWidth(buf, BIG);
    bool icon = 5 + 2 + tw <= W;                     // house icon only if it fits
    int16_t x0 = (W - (icon ? 7 + tw : tw)) / 2;
    if (icon)
      for (uint8_t y = 0; y < 7; y++)
        for (uint8_t x = 0; x < 5; x++)
          if (HOUSE[y][x] == '#') setPx(x0 + x, y, C_HINT);
    drawText(icon ? x0 + 7 : x0, 0, buf, c, BIG);
  }
  float drawMoon() {                                 // returns the lit fraction
    float p = moonPhase(time(nullptr));
    float cx = 15.5f, cy = 3.5f, R = 3.9f;
    for (int8_t y = 0; y < 8; y++) {
      for (int8_t x = 12; x < 20; x++) {
        float dx = x - cx, dy = y - cy;
        if (dx * dx + dy * dy > R * R) continue;
        float w = sqrtf(R * R - dy * dy);
        float term = w * cosf(2 * PI * p);
        bool lit = (p < 0.5f) ? (dx > term) : (dx < -term);   // waxing: lit on the right
        setPx(x, y, lit ? C_MOON : C_MOON_DK);
      }
    }
    return (1 - cosf(2 * PI * p)) / 2;
  }
public:
  const char* name() const override { return "base"; }
  bool isMessage() const override { return false; }
  uint8_t scene(uint32_t now) const override {        // the weather page turns to min/max after its "now" part
    if (page == MSG) return 16 + msgNum;              // two period messages in a row fade over too
    return page * 2 + weatherDayPart(now);
  }
  bool active(uint32_t) override { return true; }
  void draw(uint32_t now) override {
    if (!pageStart) pageStart = now;
    bool expired = page != SETUP ? (int32_t)(now - pageStart) > (int32_t)duration(page) : setupText.passes >= 1;   // signed: a tap sets pageStart from millis(), after "now"
    if (page == MSG && !msgFits) expired = msgText.passes >= msgPasses();   // a scrolling text: run-throughs, not seconds
    if (expired || !available(page)) nextPage(now);
    if (!available(page)) { drawClock(); return; }    // nothing to show yet: "--:--"
    switch (page) {
      case CLOCK:  drawClock(); break;
      case DATE:   drawDate(); break;
      case WEATHER: drawWeather(now); break;
      case INDOOR: drawIndoor(); break;
      case MOON:   drawMoon(); break;
      case MSG:
        if (msgFits) drawCentered(msgText.text, setCol(SC_MSG), BIG);
        else msgText.draw(now, setCol(SC_MSG));
        break;
      case SETUP:  setupText.draw(now, setCol(SC_TEXT)); break;
    }
  }
  bool drawHalo(uint32_t now) override {
    if (page == MOON && available(MOON) && fabsf(moonPhase(time(nullptr)) - 0.5f) <= 0.034f) {
      uint8_t lvl = 60 + 50 * sinf(now / 1500.0f);     // full moon (about ±1 day): slow silver breathing
      fillHalo(scale(C_MOON, lvl));
      return true;
    }
    return weatherHalo(now);
  }
  void ack() override { nextPage(millis()); }        // tap on the base: next page
};

// =====================================================================================
static InfoLayer      infoLayer;
static WarningLayer   warningLayer;
static MessageLayer   messageLayer;
static NewYearLayer   newYearLayer;
static CountdownLayer countdownLayer;
static WelcomeLayer   welcomeLayer;
static BaseLayer      baseLayer;
static Layer* const LAYERS[] = { &infoLayer, &warningLayer, &newYearLayer, &messageLayer, &countdownLayer,
                                 &welcomeLayer, &baseLayer };
static Layer* current = nullptr;
static Layer* lastMessage = nullptr;

void layersBegin() { randomSeed(esp_random()); loadPageSecs(); }

// Soft changes: a new page or message fades out the old content and fades in the new one;
// a new halo owner crossfades from the colours shown last.
static RGB      shownFb[W * H], fadeFromFb[W * H];
static RGB      shownHalo[HALO_LEDS], fadeFromHalo[HALO_LEDS];
static uint32_t pageFadeStart = 0, haloFadeStart = 0;
static bool     pageFading = false, haloFading = false;
static uint16_t lastScene = 0xFFFF;
static const void* lastHaloOwner = nullptr;

static void applyPageFade(uint32_t now, uint16_t key) {
  if (key != lastScene) {
    if (lastScene != 0xFFFF) {
      memcpy(fadeFromFb, shownFb, sizeof fb);
      pageFadeStart = now;
      pageFading = true;
    }
    lastScene = key;
  }
  if (pageFading) {
    uint32_t a = now - pageFadeStart, total = pageFadeMs(), half = total / 2;
    if (a >= total) pageFading = false;
    else if (a < half) for (uint16_t i = 0; i < W * H; i++) fb[i] = scale(fadeFromFb[i], 255 - a * 255 / half);
    else               for (uint16_t i = 0; i < W * H; i++) fb[i] = scale(fb[i], (a - half) * 255 / half);
  }
  memcpy(shownFb, fb, sizeof fb);
}

static void applyHaloFade(uint32_t now, const void* owner) {
  if (owner != lastHaloOwner) {
    memcpy(fadeFromHalo, shownHalo, sizeof halo);
    haloFadeStart = now;
    haloFading = true;
    lastHaloOwner = owner;
  }
  if (haloFading) {
    uint32_t a = now - haloFadeStart;
    uint32_t total = haloFadeMs();
    if (a >= total) haloFading = false;
    else for (uint16_t i = 0; i < HALO_LEDS; i++) halo[i] = blend(fadeFromHalo[i], halo[i], a * 255 / total);
  }
  memcpy(shownHalo, halo, sizeof halo);
}

Layer* layersDraw(uint32_t now) {
  Layer* top = nullptr;
  for (Layer* l : LAYERS) if (l->active(now)) { top = l; break; }
  if (top != current) {
    Serial.printf("[layer] %s\n", top ? top->name() : "-");
    if (current && current->isMessage()) lastMessage = current;
    current = top;
  }
  if (top) top->draw(now);
  uint8_t idx = 0;
  for (uint8_t i = 0; i < sizeof LAYERS / sizeof LAYERS[0]; i++) if (LAYERS[i] == top) idx = i + 1;
  applyPageFade(now, idx << 8 | (top ? top->scene(now) : 0));

  const void* owner = nullptr;
  for (Layer* l : LAYERS)
    if ((l->haloAlways() || l->active(now)) && l->drawHalo(now)) { owner = l; break; }
  applyHaloFade(now, owner);
  return top;
}

void layersTap(uint32_t now) {
  (void)now;
  // A tap acknowledges what is on screen. Below the message layer it first brings a waiting message.
  // During the New Year show a tap ends the show as before; a waiting message follows by itself.
  bool above = current == &infoLayer || current == &warningLayer || current == &newYearLayer || current == &messageLayer;
  if (!above && messageLayer.showNow()) return;
  if (current) current->ack();
}

void layersDoubleTap(uint32_t now) {
  (void)now;
  if (lastMessage) lastMessage->replay();
}

void layersShowInfo() { infoLayer.show(); }
void layersShowIp()   { infoLayer.showIp(); }
void layersWelcome()  { welcomeLayer.trigger(); }
const char* layersCurrentName() { return current ? current->name() : "-"; }

bool layersAwayHalo(uint32_t now) {
  clearAll();
  return warningLayer.drawHalo(now);
}
