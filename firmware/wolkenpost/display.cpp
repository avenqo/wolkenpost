#include "display.h"
#include "font.h"
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>

RGB fb[W * H];
RGB halo[HALO_LEDS];
RGB C_CLOCK = DEF_CLOCK, C_DATE = DEF_DATE, C_MOON = DEF_MOON, C_INDOOR = DEF_INDOOR;

static Adafruit_NeoPixel stripMatrix(MATRIX_LEDS, PIN_MATRIX, NEO_GRB + NEO_KHZ800);
static Adafruit_NeoPixel stripHalo(HALO_LEDS, PIN_HALO, NEO_GRB + NEO_KHZ800);

// Calibration and layout in the namespace "wolke". The hardware test ("save") writes all of it; the web
// interface writes the gains ("pix", "pan") and the colours ("col"), never the layout.
static uint8_t pixGain[MATRIX_LEDS][3];   // per LED, by chain index
static uint8_t panGain[2][MODULES][3];    // per panel, by chain position; [0] dark, [1] bright (see CAL_LEVEL_*)
static uint8_t editSet = 1;
static uint8_t setLevel[2] = { CAL_LEVEL_DARK, CAL_LEVEL_BRIGHT };   // display level of each set ("callv")               // set the web sliders and "p" commands change
static uint8_t moduleOrder[MODULES];
static uint8_t moduleRot[MODULES];
static bool    mirror = false;

static bool dirty = false;

// Pixel gains and module gains multiply. Older calibrations dimmed a whole module through its 64 pixel gains,
// so the module sliders showed 255 although the module was dimmed. Move the part all pixels of a module
// share into the module gain (per channel: the brightest pixel becomes 255). The light that comes out
// stays the same, the module sliders show the real dimming, and only true single-pixel corrections remain.
static void normaliseGains() {
  for (uint8_t m = 0; m < MODULES; m++) {
    for (uint8_t ch = 0; ch < 3; ch++) {
      uint8_t top = 0;
      for (uint16_t i = m * 64; i < (m + 1) * 64; i++) top = max(top, pixGain[i][ch]);
      if (top == 255 || top == 0) continue;
      for (uint16_t i = m * 64; i < (m + 1) * 64; i++)
        pixGain[i][ch] = min<uint32_t>(255, ((uint32_t)pixGain[i][ch] * 255 + top / 2) / top);
      for (uint8_t k = 0; k < 2; k++) panGain[k][m][ch] = ((uint32_t)panGain[k][m][ch] * top + 127) / 255;
    }
  }
}

static void loadFromFlash() {
  memset(pixGain, 255, sizeof pixGain);
  memset(panGain, 255, sizeof panGain);
  setLevel[0] = CAL_LEVEL_DARK; setLevel[1] = CAL_LEVEL_BRIGHT;
  memcpy(moduleOrder, DEFAULT_MODULE_ORDER, MODULES);
  memcpy(moduleRot, DEFAULT_MODULE_ROT, MODULES);
  mirror = false;
  C_CLOCK = DEF_CLOCK; C_DATE = DEF_DATE; C_MOON = DEF_MOON; C_INDOOR = DEF_INDOOR;
  dirty = false;
  Preferences prefs;
  if (!prefs.begin("wolke", true)) {               // fails when nothing was ever saved
    Serial.println("[disp] no calibration in flash, using defaults");
    return;
  }
  bool pix = prefs.getBytesLength("pix") == sizeof pixGain;
  bool pan = prefs.getBytesLength("pan") == sizeof panGain[1];
  bool panLo = prefs.getBytesLength("pan_lo") == sizeof panGain[0];
  if (prefs.getBytesLength("callv") == 2) {
    uint8_t lv[2];
    prefs.getBytes("callv", lv, 2);
    if (lv[0] < lv[1]) { setLevel[0] = lv[0]; setLevel[1] = lv[1]; }
  }
  if (pix) prefs.getBytes("pix", pixGain, sizeof pixGain);
  if (pan) prefs.getBytes("pan", panGain[1], sizeof panGain[1]);   // "pan" = bright set (also what hardware_test writes)
  if (panLo) prefs.getBytes("pan_lo", panGain[0], sizeof panGain[0]);
  else memcpy(panGain[0], panGain[1], sizeof panGain[0]);          // no dark set yet: start as a copy of the bright one
  if (prefs.getBytesLength("order") == MODULES) prefs.getBytes("order", moduleOrder, MODULES);
  if (prefs.getBytesLength("rot") == MODULES) prefs.getBytes("rot", moduleRot, MODULES);
  if (prefs.isKey("mirror")) mirror = prefs.getBool("mirror");
  RGB col[4];                                      // 9 bytes before 0.2.11 (no indoor colour), now 12
  size_t colLen = prefs.getBytesLength("col");
  if (colLen == 3 * sizeof col[0] || colLen == sizeof col) {
    prefs.getBytes("col", col, colLen);
    C_CLOCK = col[0]; C_DATE = col[1]; C_MOON = col[2];
    if (colLen == sizeof col) C_INDOOR = col[3];
  }
  prefs.end();
  normaliseGains();
  Serial.printf("[disp] from flash: pixel gains %s, module gains %s\n", pix ? "yes" : "no", pan ? "yes" : "no");
  for (uint8_t p = 0; p < MODULES; p++) {
    const uint8_t* d = panGain[0][moduleOrder[p]];
    const uint8_t* g = panGain[1][moduleOrder[p]];
    Serial.printf("[disp]   p %u dark %u %u %u, bright %u %u %u\n", p + 1, d[0], d[1], d[2], g[0], g[1], g[2]);
  }
}

// Adafruit NeoPixel on ESP32 core 3.x/4.x has only one RMT channel for all strips: each show() on the other
// strip releases the previous pin, which then floats. Noise on a floating data line reaches the first
// LED as random bits (the halo "flickered" from its first LED on). So drive the pin low right after
// each frame; the next show() sets the RMT up again.
static void sendStrip(Adafruit_NeoPixel& s, uint8_t pin) {
  s.show();
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
}

void displayBegin() {
  loadFromFlash();
  stripMatrix.begin();
  stripHalo.begin();
  clearAll();
  show(0, 0);
}

// x 0..31 left to right, y 0..7 top to bottom → chain index
static uint16_t XY(uint8_t x, uint8_t y) {
  uint8_t place = x / 8, lx = x % 8, ly = y, t;
  switch (moduleRot[place] & 3) {
    case 1: t = lx; lx = 7 - ly; ly = t; break;
    case 2: lx = 7 - lx; ly = 7 - ly; break;
    case 3: t = lx; lx = ly; ly = 7 - t; break;
  }
  if (mirror) lx = 7 - lx;
  return moduleOrder[place] * 64 + ly * 8 + lx;
}

// ---------- calibration ----------
void    calSelectSet(uint8_t set) { editSet = set ? 1 : 0; }
uint8_t calSet() { return editSet; }
uint8_t calSetLevel(uint8_t set) { return setLevel[set ? 1 : 0]; }
bool calSetSetLevel(uint8_t set, uint8_t level) {
  set = set ? 1 : 0;
  if (set == 0 ? level >= setLevel[1] || level < 1 : level <= setLevel[0]) return false;
  setLevel[set] = level;
  dirty = true;
  return true;
}

RGB calPanel(uint8_t place) {
  const uint8_t* g = panGain[editSet][moduleOrder[place % MODULES]];
  return { g[0], g[1], g[2] };
}

void calSetPanel(uint8_t place, RGB v) {
  uint8_t* g = panGain[editSet][moduleOrder[place % MODULES]];
  g[0] = v.r; g[1] = v.g; g[2] = v.b;
  dirty = true;
}

RGB calPixel(uint8_t x, uint8_t y) {
  const uint8_t* g = pixGain[XY(x % W, y % H)];
  return { g[0], g[1], g[2] };
}

void calSetPixel(uint8_t x, uint8_t y, RGB v) {
  uint8_t* g = pixGain[XY(x % W, y % H)];
  g[0] = v.r; g[1] = v.g; g[2] = v.b;
  dirty = true;
}

void calSetColour(uint8_t which, RGB c) {
  (which == 0 ? C_CLOCK : which == 1 ? C_DATE : which == 2 ? C_MOON : C_INDOOR) = c;
  dirty = true;
}

bool calSave() {
  Preferences prefs;
  if (!prefs.begin("wolke", false)) return false;
  RGB col[4] = { C_CLOCK, C_DATE, C_MOON, C_INDOOR };
  bool ok = prefs.putBytes("pix", pixGain, sizeof pixGain) == sizeof pixGain;
  ok &= prefs.putBytes("pan", panGain[1], sizeof panGain[1]) == sizeof panGain[1];
  ok &= prefs.putBytes("pan_lo", panGain[0], sizeof panGain[0]) == sizeof panGain[0];
  ok &= prefs.putBytes("callv", setLevel, 2) == 2;
  ok &= prefs.putBytes("col", col, sizeof col) == sizeof col;
  prefs.end();
  if (ok) dirty = false;
  Serial.printf("[disp] calibration %s\n", ok ? "saved to flash" : "NOT saved (flash error)");
  return ok;
}

void calRevert() { loadFromFlash(); }

void calReset() {
  memset(pixGain, 255, sizeof pixGain);
  memset(panGain, 255, sizeof panGain);
  C_CLOCK = DEF_CLOCK; C_DATE = DEF_DATE; C_MOON = DEF_MOON; C_INDOOR = DEF_INDOOR;
  dirty = true;
}

bool calDirty() { return dirty; }

void clearAll() {
  memset(fb, 0, sizeof fb);
  memset(halo, 0, sizeof halo);
}

void setPx(int16_t x, int16_t y, RGB c) {
  if (x >= 0 && x < W && y >= 0 && y < H) fb[y * W + x] = c;
}

RGB scale(RGB c, uint8_t level) {
  return { uint8_t(c.r * level / 255), uint8_t(c.g * level / 255), uint8_t(c.b * level / 255) };
}

RGB blend(RGB a, RGB b, uint8_t t) {
  return { uint8_t(a.r + (b.r - a.r) * t / 255), uint8_t(a.g + (b.g - a.g) * t / 255),
           uint8_t(a.b + (b.b - a.b) * t / 255) };
}

void fillHalo(RGB c) {
  for (uint16_t i = 0; i < HALO_LEDS; i++) halo[i] = c;
}

// ---------- text ----------
static uint32_t nextCodepoint(const char*& s) {      // UTF-8 decoder, tolerant of bad input
  uint8_t c = *s++;
  if (c < 0x80) return c;
  int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : 0;
  uint32_t cp = c & (0x3F >> extra);
  while (extra-- > 0 && (*s & 0xC0) == 0x80) cp = (cp << 6) | (*s++ & 0x3F);
  return cp;
}

static int16_t glyphIndex(uint32_t cp) {
  int16_t lo = 0, hi = FONT_GLYPHS - 1;
  while (lo <= hi) {
    int16_t mid = (lo + hi) / 2;
    uint16_t v = pgm_read_word(&FONT_CODEPOINTS[mid]);
    if (v == cp) return mid;
    if (v < cp) lo = mid + 1; else hi = mid - 1;
  }
  return glyphIndex('?');
}

// Draws one glyph (or only measures it when draw is false); returns its width in pixels.
static uint8_t glyph(int16_t x, int16_t y, uint32_t cp, RGB c, Font f, bool fixedDigits, bool draw) {
  int16_t i = glyphIndex(cp);
  const uint8_t* cols = (f == BIG) ? FONT_BIG_COLS : FONT_SMALL_COLS;
  uint16_t off = pgm_read_word((f == BIG) ? &FONT_BIG_OFFSET[i] : &FONT_SMALL_OFFSET[i]);
  uint8_t  w   = pgm_read_byte((f == BIG) ? &FONT_BIG_WIDTH[i] : &FONT_SMALL_WIDTH[i]);
  uint8_t  box = w, pad = 0;
  if (fixedDigits && cp >= '0' && cp <= '9') {        // all digits equally wide, so clocks do not jump
    box = (f == BIG) ? 5 : 3;
    pad = (box - w) / 2;
  }
  if (draw) {
    for (uint8_t cx = 0; cx < w; cx++) {
      uint8_t bits = pgm_read_byte(&cols[off + cx]);
      for (uint8_t cy = 0; cy < 8; cy++)
        if (bits & (1 << cy)) setPx(x + pad + cx, y + cy, c);
    }
  }
  return box;
}

int16_t textWidth(const char* s, Font f, bool fixedDigits) {
  int16_t w = 0;
  while (*s) w += glyph(0, 0, nextCodepoint(s), C_BLACK, f, fixedDigits, false) + 1;
  return w > 0 ? w - 1 : 0;
}

int16_t drawText(int16_t x, int16_t y, const char* s, RGB c, Font f, bool fixedDigits) {
  while (*s) {
    uint32_t cp = nextCodepoint(s);
    if (x > W) { x += glyph(0, 0, cp, c, f, fixedDigits, false) + 1; continue; }   // off screen: measure only
    x += glyph(x, y, cp, c, f, fixedDigits, true) + 1;
  }
  return x;
}

static bool fontHas(uint32_t cp) {
  int16_t lo = 0, hi = FONT_GLYPHS - 1;
  while (lo <= hi) {
    int16_t mid = (lo + hi) / 2;
    uint16_t v = pgm_read_word(&FONT_CODEPOINTS[mid]);
    if (v == cp) return true;
    if (v < cp) lo = mid + 1; else hi = mid - 1;
  }
  return false;
}

void fontClean(const char* s, char* out, size_t size) {
  size_t n = 0;
  bool space = true;                                  // no leading or double spaces
  auto put = [&](const char* t) {
    size_t l = strlen(t);
    if (n + l >= size) return false;
    memcpy(out + n, t, l); n += l;
    return true;
  };
  while (*s) {
    uint32_t cp = nextCodepoint(s);
    const char* rep = nullptr;
    char one[5] = "";
    switch (cp) {
      case '\n': case '\r': case '\t': case 0xA0: rep = " "; break;
      case 0x2018: case 0x2019: case 0x201A: rep = "'"; break;          // ‘ ’ ‚
      case 0x201C: case 0x201D: case 0x201E: case 0xAB: case 0xBB: rep = "\""; break;   // “ ” „ « »
      case 0x2013: case 0x2014: rep = "-"; break;                        // – —
      case 0x2026: rep = "..."; break;                                   // …
      case 0x20AC: rep = "EUR"; break;
      default:
        if (cp >= 0xC0 && cp <= 0xFF && !fontHas(cp)) {                 // other accents: plain letter (é → e)
          static const char FOLD[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
          one[0] = FOLD[cp - 0xC0];
          rep = one;
          break;
        }
        if (cp >= 0x20 && fontHas(cp)) {                                 // encode back to UTF-8
          if (cp < 0x80) one[0] = cp;
          else { one[0] = 0xC0 | (cp >> 6); one[1] = 0x80 | (cp & 0x3F); }   // the fonts end below U+0800
          rep = one;
        }
    }
    if (!rep) continue;                                                  // emoji and other unknown characters
    if (rep[0] == ' ' && !rep[1]) { if (space) continue; space = true; }
    else space = false;
    if (!put(rep)) break;
  }
  while (n && out[n - 1] == ' ') n--;
  out[n] = 0;
}

void drawCentered(const char* s, RGB c, Font f, bool fixedDigits) {
  int16_t w = textWidth(s, f, fixedDigits);
  drawText((W - w) / 2, f == BIG ? 0 : 1, s, c, f, fixedDigits);
}

void Scroller::set(const char* t) {
  strlcpy(text, t, sizeof text);
  reset();
}

void Scroller::draw(uint32_t now, RGB c, Font f) {
  if (last == 0 || now - last > 300) last = now;     // first call or resumed: no jump
  int16_t w = textWidth(text, f);
  while (now - last >= stepMs) {
    last += stepMs;
    if (--x < -w) { x = W; passes++; }
  }
  drawText(x, f == BIG ? 0 : 1, text, c, f);
}

// ---------- output ----------
uint16_t show(uint8_t dispLevel, uint8_t haloLevel) {
  uint32_t sum = 0;                                  // all channels after calibration and levels
  const uint32_t FULL = 255UL * 255 * 255, HALF = FULL / 2;
  uint8_t mg[MODULES][3];                            // module gains for this level: dark and bright set interpolated
  int32_t t = constrain(((int32_t)dispLevel - setLevel[0]) * 256 / (setLevel[1] - setLevel[0]), 0, 256);
  for (uint8_t m = 0; m < MODULES; m++)
    for (uint8_t ch = 0; ch < 3; ch++)
      mg[m][ch] = (panGain[0][m][ch] * (256 - t) + panGain[1][m][ch] * t + 128) >> 8;
  for (uint8_t y = 0; y < H; y++) {
    for (uint8_t x = 0; x < W; x++) {
      RGB c = fb[y * W + x];
      uint16_t i = XY(x, y);
      if (!(c.r | c.g | c.b) || !dispLevel) { stripMatrix.setPixelColor(i, 0); continue; }
      const uint8_t* pg = pixGain[i];
      const uint8_t* ng = mg[i / 64];
      // one rounded division (255^4 still fits in 32 bit), so low levels keep as much of the calibration as possible
      uint8_t r = ((uint32_t)c.r * pg[0] * ng[0] * dispLevel + HALF) / FULL;
      uint8_t g = ((uint32_t)c.g * pg[1] * ng[1] * dispLevel + HALF) / FULL;
      uint8_t b = ((uint32_t)c.b * pg[2] * ng[2] * dispLevel + HALF) / FULL;
      stripMatrix.setPixelColor(i, r, g, b);
      sum += r + g + b;
    }
  }
  for (uint16_t i = 0; i < HALO_LEDS; i++) {
    RGB c = scale(halo[i], haloLevel);
    stripHalo.setPixelColor(i, c.r, c.g, c.b);
    sum += c.r + c.g + c.b;
  }
  // current limit: scale everything down when the estimate exceeds the budget
  const uint32_t idle = MATRIX_LEDS + HALO_LEDS;     // ~1 mA per LED when dark
  uint32_t ledMa = sum * MA_PER_CH / 255;
  uint32_t budget = MAX_MA > idle ? MAX_MA - idle : 0;
  if (ledMa > budget) {
    uint32_t k = budget * 255 / ledMa;
    for (Adafruit_NeoPixel* s : { &stripMatrix, &stripHalo }) {
      for (uint16_t i = 0; i < s->numPixels(); i++) {
        uint32_t c = s->getPixelColor(i);
        if (c) s->setPixelColor(i, ((c >> 16) & 0xFF) * k / 255, ((c >> 8) & 0xFF) * k / 255, (c & 0xFF) * k / 255);
      }
    }
    ledMa = ledMa * k / 255;
  }
  sendStrip(stripMatrix, PIN_MATRIX);
  sendStrip(stripHalo, PIN_HALO);
  return ledMa + idle;
}
