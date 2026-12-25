/*
  Wolkenpost – hardware test
  --------------------------
  Checks every part of the assembled cloud: LED matrix (4 modules), halo strip, PIR, light sensor,
  DS18B20, touch and Wi-Fi reception. No network login or server needed.

  Board:      "ESP32 Dev Module" (ESP32 DevKit, WROOM-32D)
  Libraries:  Adafruit NeoPixel, OneWire, DallasTemperature (Library Manager)
  Serial:     115200 baud, line ending "Newline". Type h for help.

  Commands
    1   Matrix chain order: each module lit in its chain colour and number
    2   Matrix orientation: "1 2 3 4" from left to right, top-left pixel red
    3   Pixel walk across the whole display (finds dead or swapped pixels)
    4   Full colour fill R, G, B, W (power and light leakage between cells)
    5   Scrolling text
    6   Halo chase from start (green) to end (red), then rainbow
    7   Halo full white (checks feed at both ends)
    8   Sensors live: PIR, touch, LDR, temperature (serial + display)
    9   Wi-Fi scan with signal strength (antenna inside the cloud)
    0   All LEDs off
    + / -   brightness       a   run tests 1–7 automatically       h   help

  Maximum load (worst case for supply, fuse, wiring and heat):
    max        matrix and halo full white, limited to the firmware's current budget (MAX_MA, 2 A)
    max 4000   the same with another budget, 500..4500 mA (the supply fuse is 5 A)
  Calibration gains are ignored, so this is the highest current the LEDs can draw within that budget.
  The printout explains how to tune MA_PER_CH from two readings at the supply (max and 0).
  Ends by itself after 60 s; 0, any other test or the touch spot end it earlier. Use the 5 V supply, not USB.

  Fixing the display orientation (no rewiring, no reflashing needed to try):
    o 2143  module order: type the chain numbers test 1 shows, left to right
    r       rotate all modules by 90°        r 3   rotate only the module at place 3
    m       mirror all modules               s     print layout and calibration
  Goal in test 2: "1 2 3 4" readable, a red pixel in the top-left corner of every module.
  The touch spot also steps to the next test.

  Colour calibration (gains 0..255, 255 = unchanged; gains only darken). How-to: docs/calibration.md
    c       calibration view in white; colour in the same line: c w white, c k warm/clock, c t text,
            c r, c g, c b (cw, ck ... without the space work too)
    p 2 255 230 240   gain R G B of the module at place 2 (1..4, left to right from the front); p 2 shows it
    p a 255 230 190   the same for all modules
    v 23    light only the modules at places 2 and 3 in the calibration view (v alone: all four)
    p 2 b-20 g-10     step single channels (r, g, b; + or -; default step 10); p a b-10 steps all modules
    x 5 3 200 255 255 gain R G B of the pixel at x 5, y 3 (x 0..31 left to right, y 0..7 top to bottom);
                      x 5 3 only marks the pixel (it blinks) and shows its gain
    save    write layout and calibration to flash (namespace "wolke"; read by the main firmware)
    load    reload them from flash (done automatically at start)
    clear   reset all gains to 255 (type save to make it permanent)
*/

#include <Adafruit_NeoPixel.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <WiFi.h>
#include <Preferences.h>

// ---------- pins (see hardware/wolke_schaltplan.pdf) ----------
const uint8_t PIN_MATRIX = 5;
const uint8_t PIN_HALO   = 18;
const uint8_t PIN_PIR    = 27;
const uint8_t PIN_LDR    = 34;
const uint8_t PIN_TEMP   = 4;
const uint8_t PIN_TOUCH  = 32;

// ---------- LEDs ----------
const uint8_t  MODULES   = 4;
const uint8_t  W = 8 * MODULES, H = 8;
const uint16_t MATRIX_LEDS = W * H;
const uint16_t HALO_LEDS   = 26;
const uint16_t MAX_MA      = 2000;   // current limit for matrix + halo together (2 A supply), keep equal to firmware/wolkenpost/config.h
const uint16_t MA_PER_CH   = 9;      // estimate per colour channel at full level, keep equal to firmware/wolkenpost/config.h
const uint16_t MAXLOAD_MIN_MA = 500, MAXLOAD_MAX_MA = 4500;   // budgets allowed for "max <mA>", below the 5 A fuse
const uint32_t MAXLOAD_MS  = 60000;  // the max load test switches itself off after this time

// Display layout – adjust with the serial commands o, r, m and copy the result printed by s.
// MODULE_ORDER: chain position (0 = first after the ESP32) of the module at each place, left to right from the front.
// MODULE_ROT:   rotation of the module at each place in 90° steps clockwise (0..3).
// MIRROR:       mirror every module left/right.
uint8_t MODULE_ORDER[MODULES] = {3, 2, 1, 0};   // chain runs from right to left as seen from the front
uint8_t MODULE_ROT[MODULES]   = {2, 2, 2, 2};   // modules sit 90° turned against the single-module test (rot 3)
bool    MIRROR = false;

// Colour calibration, same format as the main firmware reads it (firmware/wolkenpost/display.cpp).
uint8_t PIX_GAIN[MATRIX_LEDS][3];   // per LED, by chain index
uint8_t PAN_GAIN[MODULES][3];       // per panel, by chain position

Adafruit_NeoPixel matrix(MATRIX_LEDS, PIN_MATRIX, NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel halo(HALO_LEDS, PIN_HALO, NEO_GRB + NEO_KHZ800);
OneWire oneWire(PIN_TEMP);
DallasTemperature temps(&oneWire);

void wifiScan();
void sensorsLive();
void handleLayout(const String& line);
bool handleCalibration(const String& line);
void printCalibration();

// ---------- state ----------
uint8_t  test = 0, brightness = 40;
bool     autoRun = false;
uint32_t stepTime = 0, autoTime = 0, step = 0;
float    lastTemp = NAN;
uint8_t  tempCount = 0;
bool     tempPending = false;
uint32_t tempTime = 0;
uint32_t calColour = 0xFFFFFF;       // colour of the calibration view
int16_t  markX = -1, markY = -1;     // pixel marked with "x x y"
uint8_t  viewMask = 0x0F;            // places lit in the calibration view, bit 0 = place 1
uint16_t maxLoadMa = MAX_MA;         // current budget of the max load test
uint8_t  shownBrightness = 0;        // brightness after the current limit, as last sent to the LEDs

// ---------- 5x7 font (columns, bit 0 = top) ----------
struct Glyph { char c; uint8_t col[5]; };
const Glyph FONT[] = {
  {' ',{0x00,0x00,0x00,0x00,0x00}}, {'-',{0x08,0x08,0x08,0x08,0x08}}, {'.',{0x00,0x60,0x60,0x00,0x00}},
  {':',{0x00,0x36,0x36,0x00,0x00}}, {'\x7f',{0x00,0x06,0x09,0x09,0x06}},
  {'0',{0x3E,0x51,0x49,0x45,0x3E}}, {'1',{0x00,0x42,0x7F,0x40,0x00}}, {'2',{0x42,0x61,0x51,0x49,0x46}},
  {'3',{0x21,0x41,0x45,0x4B,0x31}}, {'4',{0x18,0x14,0x12,0x7F,0x10}}, {'5',{0x27,0x45,0x45,0x45,0x39}},
  {'6',{0x3C,0x4A,0x49,0x49,0x30}}, {'7',{0x01,0x71,0x09,0x05,0x03}}, {'8',{0x36,0x49,0x49,0x49,0x36}},
  {'9',{0x06,0x49,0x49,0x29,0x1E}},
  {'A',{0x7E,0x11,0x11,0x11,0x7E}}, {'B',{0x7F,0x49,0x49,0x49,0x36}}, {'C',{0x3E,0x41,0x41,0x41,0x22}},
  {'D',{0x7F,0x41,0x41,0x22,0x1C}}, {'E',{0x7F,0x49,0x49,0x49,0x41}}, {'F',{0x7F,0x09,0x09,0x09,0x01}},
  {'G',{0x3E,0x41,0x49,0x49,0x7A}}, {'H',{0x7F,0x08,0x08,0x08,0x7F}}, {'I',{0x00,0x41,0x7F,0x41,0x00}},
  {'K',{0x7F,0x08,0x14,0x22,0x41}}, {'L',{0x7F,0x40,0x40,0x40,0x40}}, {'M',{0x7F,0x02,0x0C,0x02,0x7F}},
  {'N',{0x7F,0x04,0x08,0x10,0x7F}}, {'O',{0x3E,0x41,0x41,0x41,0x3E}}, {'P',{0x7F,0x09,0x09,0x09,0x06}},
  {'R',{0x7F,0x09,0x19,0x29,0x46}}, {'S',{0x46,0x49,0x49,0x49,0x31}}, {'T',{0x01,0x01,0x7F,0x01,0x01}},
  {'U',{0x3F,0x40,0x40,0x40,0x3F}}, {'W',{0x3F,0x40,0x38,0x40,0x3F}},
};
const uint8_t NUM_GLYPHS = sizeof(FONT) / sizeof(FONT[0]);

const uint8_t* glyph(char c) {
  if (c >= 'a' && c <= 'z') c -= 32;
  for (uint8_t i = 0; i < NUM_GLYPHS; i++) if (FONT[i].c == c) return FONT[i].col;
  return FONT[0].col;
}

// ---------- pixel mapping ----------
uint16_t XY(uint8_t x, uint8_t y) {              // x 0..31 left to right, y 0..7 top to bottom
  uint8_t place = x / 8, lx = x % 8, ly = y, t;
  switch (MODULE_ROT[place] & 3) {               // rotate inside the module
    case 1: t = lx; lx = 7 - ly; ly = t; break;
    case 2: lx = 7 - lx; ly = 7 - ly;    break;
    case 3: t = lx; lx = ly; ly = 7 - t; break;
  }
  if (MIRROR) lx = 7 - lx;
  return MODULE_ORDER[place] * 64 + ly * 8 + lx;  // progressive wiring: 8 LEDs per row
}
void setXY(int16_t x, int16_t y, uint32_t c) { if (x >= 0 && x < W && y >= 0 && y < H) matrix.setPixelColor(XY(x, y), c); }

int16_t drawText(const char* s, int16_t x0, uint32_t c) {   // returns x after the text
  for (; *s; s++) {
    const uint8_t* g = glyph(*s);
    for (uint8_t cx = 0; cx < 5; cx++)
      for (uint8_t cy = 0; cy < 7; cy++) if (g[cx] & (1 << cy)) setXY(x0 + cx, cy, c);
    x0 += 6;
  }
  return x0;
}

// ---------- current limit ----------
uint32_t rawSum(Adafruit_NeoPixel& s) {
  uint32_t sum = 0;
  for (uint16_t i = 0; i < s.numPixels(); i++) { uint32_t c = s.getPixelColor(i); sum += ((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF); }
  return sum;
}
uint32_t estimateMa(uint8_t b) {                 // ~20 mA per channel at full level, ~1 mA idle per LED
  return (rawSum(matrix) + rawSum(halo)) * MA_PER_CH / 255 * b / 255 + MATRIX_LEDS + HALO_LEDS;
}
const uint8_t TEST_MAX = 11;          // max load test, entered with "max"
void showAll() {
  bool maxLoad = test == TEST_MAX;
  uint8_t b = maxLoad ? 255 : brightness;        // the max load test starts from full brightness
  uint16_t budget = maxLoad ? maxLoadMa : MAX_MA;
  while (b > 1 && estimateMa(b) > budget) b--;   // never exceed the supply budget
  matrix.setBrightness(b); halo.setBrightness(b);
  // one RMT channel for both strips: hold each data pin low after its frame, a floating pin sends noise
  matrix.show(); pinMode(PIN_MATRIX, OUTPUT); digitalWrite(PIN_MATRIX, LOW);
  halo.show();   pinMode(PIN_HALO, OUTPUT);   digitalWrite(PIN_HALO, LOW);
  shownBrightness = b;
}

// ---------- tests ----------
const char* TEST_NAMES[] = {
  "0 all off", "1 matrix chain order", "2 matrix orientation", "3 pixel walk", "4 colour fill",
  "5 scrolling text", "6 halo chase", "7 halo white", "8 sensors live", "9 wifi scan"
};
const uint8_t TEST_CAL = 10;         // calibration view, entered with "c", not part of the touch or auto cycle
const uint32_t CHAIN_COLOURS[MODULES] = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF};

void setTest(uint8_t t) {
  test = t > TEST_MAX ? t % 10 : t; step = 0; stepTime = millis();
  matrix.clear(); halo.clear();
  if (test == TEST_CAL) { Serial.printf("\n--- calibration view, colour %06lX ---\n", (unsigned long)calColour); return; }
  if (test == TEST_MAX) {
    Serial.printf("\n--- max load: matrix and halo full white, budget %u mA, off after %lu s ---\n",
                  maxLoadMa, (unsigned long)(MAXLOAD_MS / 1000));
    Serial.println("Only on the 5 V supply, never on USB. Measure the current at the supply. 0 or touch ends it.");
    if (maxLoadMa > MAX_MA)
      Serial.printf("[WARN] %u mA is above the firmware limit of %u mA; the main firmware never draws this much.\n", maxLoadMa, MAX_MA);
    return;
  }
  Serial.printf("\n--- test %s ---\n", TEST_NAMES[test]);
  if (test == 1) Serial.println("Chain colours: module 1 red, 2 green, 3 blue, 4 white. Seen from the front, left to right?");
  if (test == 2) Serial.println("Expect \"1 2 3 4\" readable, red pixel top left in every module. Fix with o / r / m.");
  if (test == 4) Serial.println("Colours change every 3 s; watch for flicker and light bleeding between cells.");
  if (test == 6) Serial.println("First halo LED green, last red; the chase must reach every LED.");
  if (test == 7) Serial.println("Halo white: both ends equally bright means the strip is fed at both ends.");
  if (test == 9) wifiScan();
}

void render() {
  uint32_t now = millis();
  matrix.clear(); halo.clear();
  switch (test) {
    case 1:
      for (uint8_t m = 0; m < MODULES; m++) {
        uint32_t c = CHAIN_COLOURS[m];
        for (uint8_t i = 0; i < 64; i++) matrix.setPixelColor(m * 64 + i, (c >> 3) & 0x1F1F1F);  // dim fill
        char d[2] = {char('1' + m), 0};
        for (uint8_t place = 0; place < MODULES; place++) if (MODULE_ORDER[place] == m) drawText(d, place * 8 + 1, c);
      }
      break;
    case 2:
      drawText("1", 2, 0xFFFFFF); drawText("2", 10, 0xFFFFFF); drawText("3", 18, 0xFFFFFF); drawText("4", 26, 0xFFFFFF);
      for (uint8_t p = 0; p < MODULES; p++) setXY(p * 8, 0, 0xFF0000);   // top-left corner of every module
      break;
    case 3:
      if (now - stepTime > 60) { stepTime = now; step = (step + 1) % MATRIX_LEDS; }
      setXY(step % W, step / W, 0xFFFFFF);
      break;
    case 4: {
      const uint32_t cols[] = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF};
      matrix.fill(cols[(now / 3000) % 4]);
      break;
    }
    case 5: {
      static const char* msg = "WOLKENPOST 12:34 21.5\x7f";
      int16_t len = strlen(msg) * 6;
      if (now - stepTime > 70) { stepTime = now; step = (step + 1) % (len + W); }
      drawText(msg, W - (int16_t)step, 0xFF9632);
      break;
    }
    case 6:
      if (now - stepTime > 40) { stepTime = now; step++; }
      if (step < HALO_LEDS) {
        for (uint16_t i = 0; i <= step; i++) halo.setPixelColor(i, i == step ? 0xFFFFFF : 0x000010);
        halo.setPixelColor(0, 0x00FF00);
      } else {
        for (uint16_t i = 0; i < HALO_LEDS; i++) halo.setPixelColor(i, halo.gamma32(halo.ColorHSV(i * 65536UL / HALO_LEDS + now * 30)));
      }
      halo.setPixelColor(HALO_LEDS - 1, 0xFF0000);
      break;
    case 7:
      halo.fill(0xFFFFFF);
      break;
    case 8:
      sensorsLive();
      break;
    case TEST_MAX:                         // plain white, no calibration gains: the highest current per level
      if (now - stepTime > MAXLOAD_MS) {
        Serial.println("max load test ended (time limit); type max to run it again");
        setTest(0);
        break;
      }
      matrix.fill(0xFFFFFF); halo.fill(0xFFFFFF);
      break;
    case TEST_CAL: {                       // the same colour everywhere, with the gains applied
      uint8_t r = calColour >> 16, g = calColour >> 8, b = calColour;
      for (uint8_t y = 0; y < H; y++)
        for (uint8_t x = 0; x < W; x++) {
          uint16_t i = XY(x, y);
          const uint8_t* pg = PIX_GAIN[i];
          const uint8_t* ng = PAN_GAIN[i / 64];
          uint32_t c = matrix.Color((uint32_t)r * pg[0] * ng[0] / 65025, (uint32_t)g * pg[1] * ng[1] / 65025,
                                    (uint32_t)b * pg[2] * ng[2] / 65025);
          if (x == markX && y == markY && (now / 400) % 2) c = 0;   // marked pixel blinks
          if (!(viewMask & (1 << (x / 8)))) c = 0;                  // module not selected with "v"
          matrix.setPixelColor(i, c);
        }
      break;
    }
    default:
      break;
  }
  showAll();
  if (test == TEST_MAX && step == 0) {   // report once, after the current limit has chosen the brightness
    step = 1;
    uint32_t est = estimateMa(shownBrightness);
    Serial.printf("brightness %u/255, estimate %lu mA for the LEDs (%u mA per channel, %u mA idle); ESP32 not included\n",
                  shownBrightness, (unsigned long)est, MA_PER_CH, MATRIX_LEDS + HALO_LEDS);
    Serial.printf("To tune: MA_PER_CH = %u x (supply now - supply with 0) / %lu, in mA; same value in config.h\n",
                  MA_PER_CH, (unsigned long)(est - MATRIX_LEDS - HALO_LEDS));
  }
}

bool handleMaxLoad(const String& line) {         // "max" or "max 4000"
  if (line != "max" && !line.startsWith("max ")) return false;
  long ma = line.length() > 3 ? line.substring(4).toInt() : MAX_MA;
  if (ma < MAXLOAD_MIN_MA || ma > MAXLOAD_MAX_MA) {
    Serial.printf("max [mA]: budget %u..%u mA, default %u (the firmware limit)\n", MAXLOAD_MIN_MA, MAXLOAD_MAX_MA, MAX_MA);
    return true;
  }
  maxLoadMa = ma;
  autoRun = false;
  setTest(TEST_MAX);
  return true;
}

// ---------- sensors ----------
void readTemp() {
  uint32_t now = millis();
  if (!tempPending && now - tempTime > 1000) { temps.requestTemperatures(); tempPending = true; tempTime = now; }
  if (tempPending && now - tempTime > 800) {
    float t = temps.getTempCByIndex(0);
    lastTemp = (t == DEVICE_DISCONNECTED_C) ? NAN : t;
    tempPending = false;
  }
}

void sensorsLive() {
  bool pir = digitalRead(PIN_PIR), touch = digitalRead(PIN_TOUCH);
  uint16_t ldr = analogRead(PIN_LDR);
  // display: P (PIR) and T (touch) light up, LDR as a bar, temperature as digits
  drawText("P", 0, pir ? 0x00FF00 : 0x101010);
  drawText("T", 6, touch ? 0x00A0FF : 0x101010);
  uint8_t bar = map(ldr, 0, 4095, 0, 8);
  for (uint8_t y = 0; y < bar; y++) setXY(12, 7 - y, 0xFFC000);
  char buf[8];
  if (isnan(lastTemp)) snprintf(buf, sizeof buf, "--"); else snprintf(buf, sizeof buf, "%.1f", lastTemp);
  drawText(buf, 14, 0xFF9632);
  if (pir) for (uint16_t i = 0; i < HALO_LEDS; i += 4) halo.setPixelColor(i, 0x003000);

  static uint32_t lastPrint = 0;
  if (millis() - lastPrint > 500) {
    lastPrint = millis();
    Serial.printf("PIR %d | touch %d | LDR %4u raw, %4u mV | temp %s °C\n",
                  pir, touch, ldr, analogReadMilliVolts(PIN_LDR), buf);
  }
}

void wifiScan() {
  Serial.println("Scanning…");
  WiFi.mode(WIFI_STA); WiFi.disconnect();
  int n = WiFi.scanNetworks();
  if (n <= 0) Serial.println("No networks found – check the antenna end of the ESP32 (no metal or wires on top of it).");
  for (int i = 0; i < n; i++)
    Serial.printf("%2d  %4d dBm  %s\n", i + 1, WiFi.RSSI(i), WiFi.SSID(i).c_str());
  Serial.println("Rule of thumb: better than -70 dBm is fine, below -80 dBm is unreliable.");
  WiFi.scanDelete();
}

// ---------- start-up self-check ----------
void selfCheck() {
  Serial.println("\n=== Wolkenpost hardware test – self-check ===");
  temps.begin();
  tempCount = temps.getDeviceCount();
  temps.setResolution(12);
  temps.setWaitForConversion(false);
  if (tempCount == 0) Serial.println("[FAIL] DS18B20: none found. Check GPIO4, 4.7 kΩ pull-up to 3.3 V, pin order GND-DQ-VDD.");
  else {
    DeviceAddress a; temps.getAddress(a, 0);
    temps.setWaitForConversion(true); temps.requestTemperatures(); temps.setWaitForConversion(false);
    lastTemp = temps.getTempCByIndex(0);
    Serial.printf("[ OK ] DS18B20: %u found, %.2f °C (expect room temperature)\n", tempCount, lastTemp);
  }

  uint32_t sum = 0; for (uint8_t i = 0; i < 16; i++) sum += analogRead(PIN_LDR);
  uint16_t ldr = sum / 16;
  if (ldr < 20)        Serial.printf("[WARN] LDR: %u raw – almost 0 V. LDR open or GPIO34 not connected? (or very dark)\n", ldr);
  else if (ldr > 4075) Serial.printf("[WARN] LDR: %u raw – full scale. 10 kΩ to GND missing or LDR shorted?\n", ldr);
  else                 Serial.printf("[ OK ] LDR: %u raw (cover it: value must drop; torch: must rise)\n", ldr);

  Serial.printf("[INFO] PIR: %s (AM312 needs ~30 s after power-up to settle)\n", digitalRead(PIN_PIR) ? "HIGH" : "LOW");
  Serial.printf("[INFO] Touch: %s (must be LOW while not touched)\n", digitalRead(PIN_TOUCH) ? "HIGH" : "LOW");
  Serial.println("[INFO] LEDs: run tests 1-7 and check by eye. Type h for help.");
}

void printLayout() {
  Serial.printf("uint8_t MODULE_ORDER[MODULES] = {%u, %u, %u, %u};\n", MODULE_ORDER[0], MODULE_ORDER[1], MODULE_ORDER[2], MODULE_ORDER[3]);
  Serial.printf("uint8_t MODULE_ROT[MODULES]   = {%u, %u, %u, %u};\n", MODULE_ROT[0], MODULE_ROT[1], MODULE_ROT[2], MODULE_ROT[3]);
  Serial.printf("bool    MIRROR = %s;\n", MIRROR ? "true" : "false");
}

// ---------- colour calibration ----------
void clearCalibration() {
  memset(PIX_GAIN, 255, sizeof PIX_GAIN);
  memset(PAN_GAIN, 255, sizeof PAN_GAIN);
}

void printCalibration() {
  for (uint8_t place = 0; place < MODULES; place++) {
    const uint8_t* g = PAN_GAIN[MODULE_ORDER[place]];
    Serial.printf("p %u %u %u %u\n", place + 1, g[0], g[1], g[2]);
  }
  uint16_t n = 0;
  for (uint8_t y = 0; y < H; y++)
    for (uint8_t x = 0; x < W; x++) {
      const uint8_t* g = PIX_GAIN[XY(x, y)];
      if (g[0] != 255 || g[1] != 255 || g[2] != 255) { Serial.printf("x %u %u %u %u %u\n", x, y, g[0], g[1], g[2]); n++; }
    }
  Serial.printf("%u pixels with their own gain\n", n);
}

void saveSettings() {
  Preferences prefs;
  if (!prefs.begin("wolke", false)) { Serial.println("[FAIL] cannot open flash namespace \"wolke\""); return; }
  bool ok = prefs.putBytes("pix", PIX_GAIN, sizeof PIX_GAIN) == sizeof PIX_GAIN;
  ok &= prefs.putBytes("pan", PAN_GAIN, sizeof PAN_GAIN) == sizeof PAN_GAIN;
  ok &= prefs.putBytes("order", MODULE_ORDER, MODULES) == MODULES;
  ok &= prefs.putBytes("rot", MODULE_ROT, MODULES) == MODULES;
  ok &= prefs.putBool("mirror", MIRROR) == 1;
  prefs.end();
  Serial.println(ok ? "[ OK ] layout and calibration saved; the main firmware reads them at start"
                    : "[FAIL] saving to flash failed");
}

void loadSettings(bool quiet) {
  clearCalibration();
  Preferences prefs;
  if (!prefs.begin("wolke", true)) { if (!quiet) Serial.println("nothing saved yet, using the defaults"); return; }
  if (prefs.getBytesLength("pix") == sizeof PIX_GAIN) prefs.getBytes("pix", PIX_GAIN, sizeof PIX_GAIN);
  if (prefs.getBytesLength("pan") == sizeof PAN_GAIN) prefs.getBytes("pan", PAN_GAIN, sizeof PAN_GAIN);
  if (prefs.getBytesLength("order") == MODULES) prefs.getBytes("order", MODULE_ORDER, MODULES);
  if (prefs.getBytesLength("rot") == MODULES) prefs.getBytes("rot", MODULE_ROT, MODULES);
  if (prefs.isKey("mirror")) MIRROR = prefs.getBool("mirror");
  prefs.end();
  Serial.println("[INFO] layout and calibration loaded from flash");
}

// reads up to max numbers after the first word; returns how many were found
uint8_t numbers(const String& line, long* v, uint8_t max) {
  uint8_t n = 0;
  const char* s = line.c_str();
  while (*s && *s != ' ') s++;                   // skip the command word
  while (*s && n < max) {
    char* end;
    long x = strtol(s, &end, 10);
    if (end == s) { s++; continue; }
    v[n++] = x; s = end;
  }
  return n;
}

bool gainsValid(const long* v) {
  for (uint8_t i = 0; i < 3; i++) if (v[i] < 0 || v[i] > 255) { Serial.println("gains are 0..255"); return false; }
  return true;
}

bool handleCalibration(const String& line) {     // true if the line was a calibration command
  if (line == "save")  { saveSettings(); return true; }
  if (line == "load")  { loadSettings(false); printLayout(); return true; }
  if (line == "clear") { clearCalibration(); Serial.println("all gains 255 (not saved yet)"); return true; }
  char c = line[0];
  if (c == 'c' && (line.length() <= 3)) {         // "c", "c w", "cw"
    char k = line.length() == 1 ? 'w' : line[line.length() - 1];
    if (!strchr("wktrgb", k)) { Serial.println("colours: c w | c k | c t | c r | c g | c b"); return true; }
    switch (k) {
      case 'r': calColour = 0xFF0000; break;
      case 'g': calColour = 0x00FF00; break;
      case 'b': calColour = 0x0000FF; break;
      case 'k': calColour = 0xFFBE78; break;     // C_CLOCK of the main firmware
      case 't': calColour = 0xFFDCAA; break;     // C_TEXT of the main firmware
      default:  calColour = 0xFFFFFF; break;
    }
    setTest(TEST_CAL);
    if (line.length() == 1) Serial.println("other colours: type c and the letter in one line, e.g. c k (warm) or c r");
    return true;
  }
  if (c == 'v' && (line.length() == 1 || line[1] == ' ')) {   // "v 23": only places 2 and 3
    uint8_t m = 0;
    for (unsigned i = 1; i < line.length(); i++) if (line[i] >= '1' && line[i] <= '0' + MODULES) m |= 1 << (line[i] - '1');
    viewMask = m ? m : 0x0F;
    Serial.print("calibration view shows places");
    for (uint8_t p = 0; p < MODULES; p++) if (viewMask & (1 << p)) Serial.printf(" %u", p + 1);
    Serial.println();
    if (test != TEST_CAL) setTest(TEST_CAL);
    return true;
  }
  if (line.length() == 1 && strchr("wktgb", c)) {  // a colour letter on its own line
    Serial.printf("colour letters go after c in the same line: c %c\n", c);
    return true;
  }
  if (c == 'p' && (line.length() == 1 || line[1] == ' ')) {
    // p <place 1..4 | a> [r g b]       set the gains (a = all modules)
    // p <place 1..4 | a> b-20 g+10 ... step single channels; without a number the step is 10
    char tok[8][12]; uint8_t nt = 0;
    const char* s = line.c_str() + 1;
    while (*s && nt < 8) {
      while (*s == ' ') s++;
      if (!*s) break;
      uint8_t k = 0;
      while (*s && *s != ' ') { if (k < 11) tok[nt][k++] = *s; s++; }
      tok[nt++][k] = 0;
    }
    int from = 0, to = -1;
    if (nt >= 1 && (tok[0][0] == 'a' || tok[0][0] == '0') && !tok[0][1]) { from = 0; to = MODULES - 1; }
    else if (nt >= 1 && tok[0][0] >= '1' && tok[0][0] <= '0' + MODULES && !tok[0][1]) from = to = tok[0][0] - '1';
    if (to < 0) {
      Serial.println("p <place 1..4 | a> <r> <g> <b>   or   p <place | a> b-20 g+10 (steps)");
      return true;
    }
    bool ok = true;
    if (nt == 4 && isdigit(tok[1][0])) {              // absolute values
      long v[3] = { atol(tok[1]), atol(tok[2]), atol(tok[3]) };
      if (gainsValid(v))
        for (int p = from; p <= to; p++) { uint8_t* g = PAN_GAIN[MODULE_ORDER[p]]; g[0] = v[0]; g[1] = v[1]; g[2] = v[2]; }
    } else {
      for (uint8_t i = 1; i < nt; i++) {               // steps like b-20, r+
        const char* t = tok[i];
        int ch = t[0] == 'r' ? 0 : t[0] == 'g' ? 1 : t[0] == 'b' ? 2 : -1;
        int sign = t[1] == '+' ? 1 : t[1] == '-' ? -1 : 0;
        if (ch < 0 || !sign) { ok = false; continue; }
        int d = t[2] ? atoi(t + 2) : 10;
        for (int p = from; p <= to; p++) {
          uint8_t* g = PAN_GAIN[MODULE_ORDER[p]];
          g[ch] = constrain(g[ch] + sign * d, 0, 255);
        }
      }
      if (!ok) Serial.println("steps look like r-10, g+5, b-20");
    }
    for (int p = from; p <= to; p++) {
      const uint8_t* g = PAN_GAIN[MODULE_ORDER[p]];
      Serial.printf("p %d %u %u %u\n", p + 1, g[0], g[1], g[2]);
    }
    if (test != TEST_CAL) setTest(TEST_CAL);
    return true;
  }
  if (c == 'x' && (line.length() == 1 || line[1] == ' ')) {
    long v[5]; uint8_t n = numbers(line, v, 5);
    if (n < 2 || v[0] < 0 || v[0] >= W || v[1] < 0 || v[1] >= H) {
      Serial.println("x <x 0..31> <y 0..7> [r g b]"); markX = markY = -1; return true;
    }
    markX = v[0]; markY = v[1];
    uint8_t* g = PIX_GAIN[XY(markX, markY)];
    if (n == 5 && gainsValid(v + 2)) { g[0] = v[2]; g[1] = v[3]; g[2] = v[4]; markX = markY = -1; }
    else if (n != 2 && n != 5) Serial.println("x <x> <y> <r> <g> <b>");
    Serial.printf("x %ld %ld %u %u %u\n", v[0], v[1], g[0], g[1], g[2]);
    if (test != TEST_CAL) setTest(TEST_CAL);
    return true;
  }
  return false;
}

void printHelp() {
  Serial.println("\nCommands:");
  for (uint8_t i = 0; i < 10; i++) Serial.printf("  %s\n", TEST_NAMES[i]);
  Serial.println("  + / - brightness | a auto 1-7 | h help | touch = next test");
  Serial.printf("  max     max load: all LEDs full white at the %u mA budget, 60 s | max 4000 other budget (500-4500)\n", MAX_MA);
  Serial.println("  layout: o 2143 order | r rotate all | r 3 rotate place 3 | m mirror | s print settings");
  Serial.println("  colour: c = view in white, c k / c t / c r / c g / c b other colour (one line)");
  Serial.println("          p 2 255 230 240 module gain | p a ... all modules | p 2 b-20 g+10 steps");
  Serial.println("          v 23 compare only places 2 and 3 | v all places");
  Serial.println("          x 5 3 200 255 255 pixel gain");
  Serial.println("  flash:  save | load | clear      how-to: docs/calibration.md");
}

// ---------- input ----------
void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n'); line.trim();
  if (!line.length()) return;
  if (handleMaxLoad(line)) return;               // before the layout commands, "max" starts with m
  if (handleCalibration(line)) return;
  char c = line[0];
  if (c == 'o' || c == 'r' || c == 'm' || c == 's') { handleLayout(line); return; }
  if (c >= '0' && c <= '9') setTest(c - '0');
  else if (c == '+') brightness = min(255, brightness + 10);
  else if (c == '-') brightness = max(0, brightness - 10);
  else if (c == 'a') { autoRun = !autoRun; autoTime = millis(); if (autoRun) setTest(1); }
  else if (c == 'h') printHelp();
  else Serial.println("? -> h for help");
  if (c == '+' || c == '-') Serial.printf("brightness %u, estimate %lu mA\n", brightness, (unsigned long)estimateMa(brightness));
}

void handleLayout(const String& line) {
  char c = line[0];
  if (c == 'o') {                                // "o 2143": chain numbers seen in test 1, left to right
    uint8_t n = 0, order[MODULES];
    for (unsigned i = 1; i < line.length() && n < MODULES; i++)
      if (line[i] >= '1' && line[i] <= '0' + MODULES) order[n++] = line[i] - '1';
    if (n != MODULES) { Serial.println("o needs four digits, e.g. o 2143"); return; }
    for (uint8_t i = 0; i < MODULES; i++) MODULE_ORDER[i] = order[i];
  } else if (c == 'r') {
    int place = 0;
    for (unsigned i = 1; i < line.length(); i++) if (line[i] >= '1' && line[i] <= '0' + MODULES) place = line[i] - '0';
    for (uint8_t i = 0; i < MODULES; i++) if (place == 0 || place == i + 1) MODULE_ROT[i] = (MODULE_ROT[i] + 1) & 3;
  } else if (c == 'm') {
    MIRROR = !MIRROR;
  } else if (c == 's') {
    printLayout();
    printCalibration();
    return;
  }
  if (test != 1) setTest(2);
  printLayout();
}

void handleTouch() {
  static bool last = false; static uint32_t t = 0;
  bool now = digitalRead(PIN_TOUCH);
  if (now != last && millis() - t > 50) {
    t = millis(); last = now;
    if (now && test != 8) setTest(test >= 9 ? 1 : test + 1);   // in test 8 touch is shown, not used
  }
}

// ---------- Arduino ----------
void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_TOUCH, INPUT);
  matrix.begin(); halo.begin();
  matrix.clear(); halo.clear(); showAll();
  loadSettings(true);
  selfCheck();
  printHelp();
}

void loop() {
  handleSerial();
  handleTouch();
  readTemp();
  if (autoRun && millis() - autoTime > 8000) { autoTime = millis(); setTest(test >= 7 ? 1 : test + 1); }
  render();
  delay(10);
}
