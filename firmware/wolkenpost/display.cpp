#include "display.h"
#include "font.h"
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>

RGB fb[W * H];
RGB halo[HALO_LEDS];

static Adafruit_NeoPixel stripMatrix(MATRIX_LEDS, PIN_MATRIX, NEO_GRB + NEO_KHZ800);
static Adafruit_NeoPixel stripHalo(HALO_LEDS, PIN_HALO, NEO_GRB + NEO_KHZ800);

// Calibration and layout, written by the hardware test ("save") into the namespace "wolke".
static uint8_t pixGain[MATRIX_LEDS][3];   // per LED, by chain index
static uint8_t panGain[MODULES][3];       // per panel, by chain position
static uint8_t moduleOrder[MODULES];
static uint8_t moduleRot[MODULES];
static bool    mirror = false;

void displayBegin() {
  memset(pixGain, 255, sizeof pixGain);
  memset(panGain, 255, sizeof panGain);
  memcpy(moduleOrder, DEFAULT_MODULE_ORDER, MODULES);
  memcpy(moduleRot, DEFAULT_MODULE_ROT, MODULES);
  Preferences prefs;
  if (prefs.begin("wolke", true)) {
    if (prefs.getBytesLength("pix") == sizeof pixGain) prefs.getBytes("pix", pixGain, sizeof pixGain);
    if (prefs.getBytesLength("pan") == sizeof panGain) prefs.getBytes("pan", panGain, sizeof panGain);
    if (prefs.getBytesLength("order") == MODULES) prefs.getBytes("order", moduleOrder, MODULES);
    if (prefs.getBytesLength("rot") == MODULES) prefs.getBytes("rot", moduleRot, MODULES);
    if (prefs.isKey("mirror")) mirror = prefs.getBool("mirror");
    prefs.end();
    Serial.println("[disp] calibration and layout loaded from flash");
  } else {
    Serial.println("[disp] no calibration in flash, using defaults");
  }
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
  for (uint8_t y = 0; y < H; y++) {
    for (uint8_t x = 0; x < W; x++) {
      RGB c = fb[y * W + x];
      uint16_t i = XY(x, y);
      if (!(c.r | c.g | c.b) || !dispLevel) { stripMatrix.setPixelColor(i, 0); continue; }
      const uint8_t* pg = pixGain[i];
      const uint8_t* ng = panGain[i / 64];
      uint8_t r = (uint32_t)c.r * pg[0] * ng[0] / 65025 * dispLevel / 255;
      uint8_t g = (uint32_t)c.g * pg[1] * ng[1] / 65025 * dispLevel / 255;
      uint8_t b = (uint32_t)c.b * pg[2] * ng[2] / 65025 * dispLevel / 255;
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
  stripMatrix.show();
  stripHalo.show();
  return ledMa + idle;
}
