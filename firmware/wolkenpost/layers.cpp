#include "layers.h"
#include "display.h"
#include "sensors.h"
#include "net.h"
#include <math.h>

static const char* const WEEKDAYS[] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };

// =====================================================================================
// 0 Info page – hold the touch spot for 10 s
// =====================================================================================
class InfoLayer : public Layer {
  Scroller sc;
  bool on = false;
public:
  const char* name() const override { return "info"; }
  void show() {
    char buf[160];
    if (netOnline())
      snprintf(buf, sizeof buf, "WLAN %d dBm | IP %s | FW " FW_VERSION " | Konfig -",
               netRssi(), netIp().c_str());
    else if (netSetupActive())
      snprintf(buf, sizeof buf, "WLAN einrichten: Hotspot %s | FW " FW_VERSION, AP_NAME);
    else
      snprintf(buf, sizeof buf, "WLAN getrennt | FW " FW_VERSION);
    sc.set(buf);
    on = true;
  }
  bool active(uint32_t) override { return on; }
  void draw(uint32_t now) override {
    sc.draw(now, C_TEXT);
    if (sc.passes >= 1) on = false;
  }
  void ack() override { on = false; }
};

// =====================================================================================
// 5 New Year's Eve – seconds countdown from 23:59:00, fireworks until 00:10
// =====================================================================================
class NewYearLayer : public Layer {
  struct Burst { int8_t x, y; RGB c; uint32_t start; bool used; };
  Burst bursts[4] = {};
  uint8_t haloEnergy[HALO_LEDS] = {};
  RGB haloColour[HALO_LEDS] = {};
  uint32_t lastSpawn = 0, phaseStart = 0;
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
    if (t.tm_mon == 11) {                                    // 23:59:xx
      char buf[12];
      int left = 60 - t.tm_sec;
      snprintf(buf, sizeof buf, "%d", left);
      drawCentered(buf, blend(C_CLOCK, {255, 30, 30}, (60 - left) * 255 / 60), BIG, true);
      phaseStart = now; textPhase = false;
      return;
    }
    if (!textPhase && now - phaseStart > 12000) {            // 12 s fireworks, then the greeting
      char buf[40];
      snprintf(buf, sizeof buf, "Frohes neues Jahr %d!", t.tm_year + 1900);
      sc.set(buf);
      textPhase = true;
    }
    if (textPhase) {
      sc.draw(now, C_TEXT);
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
  void trigger() { sc.set("Willkommen zur\xC3\xBC" "ck!"); on = true; start = 0; }
  bool active(uint32_t) override { return on; }
  void draw(uint32_t now) override {
    if (!start) start = now;
    sc.draw(now, C_TEXT);
    if (sc.passes >= 1) on = false;
  }
  bool drawHalo(uint32_t now) override {
    if (!start) return false;
    uint32_t a = now - start;
    fillHalo(scale(C_WARM, a >= 1500 ? 255 : a * 255 / 1500));   // short warm fade-in
    return true;
  }
  void ack() override { on = false; }
  void replay() override { trigger(); }
};

// =====================================================================================
// 9 Base rotation – clock, date, indoor temperature, moon after dark, Wi-Fi setup hint
// =====================================================================================
static float moonPhase(time_t now) {                // 0 = new moon, 0.5 = full moon
  const double ref = 947182440.0;                   // new moon 6 Jan 2000 18:14 UTC
  const double synodic = 29.530588853 * 86400.0;
  double p = fmod((double)now - ref, synodic) / synodic;
  return (float)(p < 0 ? p + 1 : p);
}

class BaseLayer : public Layer {
  enum Page : uint8_t { CLOCK, DATE, INDOOR, MOON, SETUP, PAGES };
  const uint16_t DURATION[PAGES] = { 8000, 4000, 4000, 4000, 0 };   // SETUP: one scroll pass
  uint8_t page = CLOCK;
  uint32_t pageStart = 0;
  Scroller setupText;
  struct tm t;

  bool available(uint8_t p) {
    switch (p) {
      case CLOCK:  return timeValid();
      case DATE:   return timeValid();
      case INDOOR: return tempValid();
      case MOON:   return localNow(t) && (t.tm_hour >= 17 || t.tm_hour < 7);   // TODO step 2: sunset from Open-Meteo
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
    if (page == SETUP) {
      char buf[80];
      snprintf(buf, sizeof buf, "WLAN einrichten: mit dem Handy ins WLAN \"%s\"", AP_NAME);
      setupText.set(buf);
    }
  }
  void drawClock() {
    char buf[8];
    if (localNow(t)) snprintf(buf, sizeof buf, "%02d:%02d", t.tm_hour, t.tm_min);
    else strcpy(buf, "--:--");
    drawCentered(buf, C_CLOCK, BIG, true);
  }
  void drawDate() {
    if (!localNow(t)) return;
    char buf[16];
    snprintf(buf, sizeof buf, "%s %d.%d.", WEEKDAYS[t.tm_wday], t.tm_mday, t.tm_mon + 1);
    drawCentered(buf, C_DATE, SMALL);
  }
  void drawIndoor() {
    static const char* HOUSE[7] = { "..#..", ".###.", "#####", "#...#", "#.#.#", "#.#.#", "#####" };   // 5×7
    char buf[24];
    float v = tempC();
    int tenths = (int)lroundf(v * 10);
    snprintf(buf, sizeof buf, "%s%d,%d\xC2\xB0", tenths < 0 ? "-" : "", abs(tenths) / 10, abs(tenths) % 10);
    RGB c = v < 18 ? RGB{120, 170, 255} : v > 24 ? RGB{255, 140, 60} : C_TEXT;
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
  bool active(uint32_t) override { return true; }
  void draw(uint32_t now) override {
    if (!pageStart) pageStart = now;
    bool expired = DURATION[page] ? now - pageStart > DURATION[page] : setupText.passes >= 1;
    if (expired || !available(page)) nextPage(now);
    if (!available(page)) { drawClock(); return; }    // nothing to show yet: "--:--"
    switch (page) {
      case CLOCK:  drawClock(); break;
      case DATE:   drawDate(); break;
      case INDOOR: drawIndoor(); break;
      case MOON:   drawMoon(); break;
      case SETUP:  setupText.draw(now, C_TEXT); break;
    }
  }
  bool drawHalo(uint32_t now) override {
    if (page != MOON || !available(MOON)) return false;
    float p = moonPhase(time(nullptr));
    if (fabsf(p - 0.5f) > 0.034f) return false;        // full moon: about ±1 day
    uint8_t lvl = 60 + 50 * sinf(now / 1500.0f);       // slow silver breathing
    fillHalo(scale(C_MOON, lvl));
    return true;
  }
  void ack() override { nextPage(millis()); }        // tap on the base: next page
};

// =====================================================================================
static InfoLayer    infoLayer;
static NewYearLayer newYearLayer;
static WelcomeLayer welcomeLayer;
static BaseLayer    baseLayer;
static Layer* const LAYERS[] = { &infoLayer, &newYearLayer, &welcomeLayer, &baseLayer };
static Layer* current = nullptr;
static Layer* lastMessage = nullptr;

void layersBegin() { randomSeed(esp_random()); }

Layer* layersDraw(uint32_t now) {
  Layer* top = nullptr;
  for (Layer* l : LAYERS) if (l->active(now)) { top = l; break; }
  if (top != current) {
    Serial.printf("[layer] %s\n", top ? top->name() : "-");
    if (current && current->isMessage()) lastMessage = current;
    current = top;
  }
  if (top) top->draw(now);
  bool haloDone = false;
  for (Layer* l : LAYERS)
    if (l->active(now) && l->drawHalo(now)) { haloDone = true; break; }
  if (!haloDone && night()) fillHalo(C_WARM);   // night light (halo level is ~5 % at night)
  return top;
}

void layersTap(uint32_t now) {
  (void)now;
  if (current) current->ack();
}

void layersDoubleTap(uint32_t now) {
  (void)now;
  if (lastMessage) lastMessage->replay();
}

void layersShowInfo() { infoLayer.show(); }
void layersWelcome()  { welcomeLayer.trigger(); }
const char* layersCurrentName() { return current ? current->name() : "-"; }
