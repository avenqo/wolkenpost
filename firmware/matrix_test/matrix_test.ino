/*
  Wand-Wolke – Testprogramm für ein 8x8-WS2812B-Modul
  ----------------------------------------------------
  Bibliothek: "Adafruit NeoPixel" (Bibliotheksverwalter)
  Board:      beliebiger ESP32 (auch ESP32-C3)

  Bedienung über den seriellen Monitor (115200 Baud, Zeilenende "Neue Zeile"):
    0..9     Testmodus wählen
    n / p    nächster / vorheriger Modus   (BOOT-Taste = nächster Modus)
    + / -    Helligkeit
    f        Farbe wechseln (für Modi mit einer Farbe)
    a        Automatik an/aus (alle Modi nacheinander)
    t TEXT   Lauftext setzen, z. B. "t HALLO LENA"
    s        Geschwindigkeit Lauftext (langsam/mittel/schnell)
    h        Hilfe
*/

#include <Adafruit_NeoPixel.h>

// ---------- Hardware ----------
#define LED_PIN      5
#if CONFIG_IDF_TARGET_ESP32C3
  #define BUTTON_PIN 9          // BOOT-Taste ESP32-C3
#else
  #define BUTTON_PIN 0          // BOOT-Taste ESP32
#endif
#define W 8
#define H 8
#define NUM_LEDS (W * H)

// ---------- Anordnung der LEDs (mit Modus 0 prüfen) ----------
const bool SERPENTINE = false;  // true = jede zweite Zeile läuft rückwärts
const bool FLIP_X     = false;  // Spiegeln links/rechts
const bool FLIP_Y     = true;   // Spiegeln oben/unten
const bool SWAP_XY    = true;   // Zeilen und Spalten tauschen (Modul 90° gedreht)

const uint8_t START_BRIGHTNESS = 40;   // 0..255 – am USB-Port nicht über ~80 gehen!

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

// ---------- Zustand ----------
const uint8_t NUM_MODES = 10;
const char* MODE_NAMES[NUM_MODES] = {
  "0 Verdrahtung: LED 0..63 der Reihe nach",
  "1 Einzelpixel: Ecken, Mitte, Raender (Uebersprechen)",
  "2 Schachbrett (Pixeltrennung)",
  "3 Linien: abwechselnd Zeilen / Spalten",
  "4 Vollflaeche (Gleichmaessigkeit, Hotspots)",
  "5 Helligkeitsstufen pro Spalte",
  "6 Lauftext (Lesbarkeit)",
  "7 Pixel-Wanderung (jede Zelle einzeln)",
  "8 Regenbogen-Animation",
  "9 Aus (Aussehen im ausgeschalteten Zustand)"
};

struct NamedColor { const char* name; uint8_t r, g, b; };
const NamedColor COLORS[] = {
  {"Weiss",     255, 255, 255},
  {"Warmweiss", 255, 150,  60},
  {"Rot",       255,   0,   0},
  {"Gruen",       0, 255,   0},
  {"Blau",        0,   0, 255},
  {"Bernstein", 255, 120,   0},
  {"Cyan",        0, 200, 255},
};
const uint8_t NUM_COLORS = sizeof(COLORS) / sizeof(COLORS[0]);

uint8_t  mode = 0, colorIdx = 1, brightness = START_BRIGHTNESS, speedIdx = 1;
bool     autoMode = false;
uint32_t lastStep = 0, lastAuto = 0, step = 0;
String   text = "HALLO 12:34 6\x7f";   // \x7f = Gradzeichen
const uint16_t SCROLL_MS[] = {160, 90, 50};

// ---------- 5x7-Schrift (Spalten, Bit 0 = oben) ----------
struct Glyph { char c; uint8_t col[5]; };
const Glyph FONT[] = {
  {' ',{0x00,0x00,0x00,0x00,0x00}}, {'!',{0x00,0x00,0x5F,0x00,0x00}},
  {'-',{0x08,0x08,0x08,0x08,0x08}}, {'.',{0x00,0x60,0x60,0x00,0x00}},
  {':',{0x00,0x36,0x36,0x00,0x00}}, {'\x7f',{0x00,0x06,0x09,0x09,0x06}},
  {'0',{0x3E,0x51,0x49,0x45,0x3E}}, {'1',{0x00,0x42,0x7F,0x40,0x00}},
  {'2',{0x42,0x61,0x51,0x49,0x46}}, {'3',{0x21,0x41,0x45,0x4B,0x31}},
  {'4',{0x18,0x14,0x12,0x7F,0x10}}, {'5',{0x27,0x45,0x45,0x45,0x39}},
  {'6',{0x3C,0x4A,0x49,0x49,0x30}}, {'7',{0x01,0x71,0x09,0x05,0x03}},
  {'8',{0x36,0x49,0x49,0x49,0x36}}, {'9',{0x06,0x49,0x49,0x29,0x1E}},
  {'A',{0x7E,0x11,0x11,0x11,0x7E}}, {'B',{0x7F,0x49,0x49,0x49,0x36}},
  {'C',{0x3E,0x41,0x41,0x41,0x22}}, {'D',{0x7F,0x41,0x41,0x22,0x1C}},
  {'E',{0x7F,0x49,0x49,0x49,0x41}}, {'F',{0x7F,0x09,0x09,0x09,0x01}},
  {'G',{0x3E,0x41,0x49,0x49,0x7A}}, {'H',{0x7F,0x08,0x08,0x08,0x7F}},
  {'I',{0x00,0x41,0x7F,0x41,0x00}}, {'J',{0x20,0x40,0x41,0x3F,0x01}},
  {'K',{0x7F,0x08,0x14,0x22,0x41}}, {'L',{0x7F,0x40,0x40,0x40,0x40}},
  {'M',{0x7F,0x02,0x0C,0x02,0x7F}}, {'N',{0x7F,0x04,0x08,0x10,0x7F}},
  {'O',{0x3E,0x41,0x41,0x41,0x3E}}, {'P',{0x7F,0x09,0x09,0x09,0x06}},
  {'Q',{0x3E,0x41,0x51,0x21,0x5E}}, {'R',{0x7F,0x09,0x19,0x29,0x46}},
  {'S',{0x46,0x49,0x49,0x49,0x31}}, {'T',{0x01,0x01,0x7F,0x01,0x01}},
  {'U',{0x3F,0x40,0x40,0x40,0x3F}}, {'V',{0x1F,0x20,0x40,0x20,0x1F}},
  {'W',{0x3F,0x40,0x38,0x40,0x3F}}, {'X',{0x63,0x14,0x08,0x14,0x63}},
  {'Y',{0x07,0x08,0x70,0x08,0x07}}, {'Z',{0x61,0x51,0x49,0x45,0x43}},
};
const uint8_t NUM_GLYPHS = sizeof(FONT) / sizeof(FONT[0]);

// ---------- Hilfsfunktionen ----------
uint16_t XY(uint8_t x, uint8_t y) {
  if (SWAP_XY) { uint8_t t = x; x = y; y = t; }
  if (FLIP_X) x = W - 1 - x;
  if (FLIP_Y) y = H - 1 - y;
  if (SERPENTINE && (y & 1)) x = W - 1 - x;
  return y * W + x;
}

void setXY(uint8_t x, uint8_t y, uint32_t c) {
  if (x < W && y < H) strip.setPixelColor(XY(x, y), c);
}

uint32_t curColor(uint8_t scale = 255) {
  const NamedColor& c = COLORS[colorIdx];
  return strip.Color(c.r * scale / 255, c.g * scale / 255, c.b * scale / 255);
}

const uint8_t* glyphFor(char c) {
  if (c >= 'a' && c <= 'z') c -= 32;
  for (uint8_t i = 0; i < NUM_GLYPHS; i++) if (FONT[i].c == c) return FONT[i].col;
  return FONT[0].col;  // unbekannt -> Leerzeichen
}

// Text als Spaltenfolge: 5 Spalten pro Zeichen + 1 Leerspalte
uint8_t textColumn(int16_t idx) {
  int16_t len = text.length() * 6;
  if (idx < 0 || idx >= len) return 0;
  uint8_t ch = idx / 6, col = idx % 6;
  return col == 5 ? 0 : glyphFor(text[ch])[col];
}

void printStatus() {
  // Stromschätzung: ~20 mA pro Farbkanal bei Vollaussteuerung
  uint32_t sum = 0;
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    uint32_t c = strip.getPixelColor(i);   // Farbe ohne Helligkeitsskalierung
    sum += ((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF);
  }
  uint32_t mA = sum * 20 / 255 * brightness / 255 + NUM_LEDS;  // + ~1 mA Ruhestrom pro LED
  Serial.printf("Modus %s | Farbe %s | Helligkeit %u | Auto %s | ca. %lu mA\n",
                MODE_NAMES[mode], COLORS[colorIdx].name, brightness,
                autoMode ? "an" : "aus", (unsigned long)mA);
}

void printHelp() {
  Serial.println(F("\n=== Wand-Wolke Matrix-Test ==="));
  for (uint8_t i = 0; i < NUM_MODES; i++) Serial.println(MODE_NAMES[i]);
  Serial.println(F("n/p Modus | +/- Helligkeit | f Farbe | a Automatik | t TEXT | s Tempo | h Hilfe"));
}

void setMode(uint8_t m) {
  mode = m % NUM_MODES;
  step = 0;
  lastStep = 0;
  strip.clear();
}

// ---------- Testmuster ----------
void render() {
  uint32_t now = millis();
  strip.clear();

  switch (mode) {
    case 0: {  // LED-Index der Reihe nach, bereits gezeigte gedimmt
      if (now - lastStep > 150) { lastStep = now; step = (step + 1) % (NUM_LEDS + 8); }
      for (uint16_t i = 0; i < NUM_LEDS && i <= step; i++)
        strip.setPixelColor(i, i == step ? strip.Color(255, 255, 255) : strip.Color(0, 0, 40));
      strip.setPixelColor(0, strip.Color(0, 255, 0));            // LED 0 = grün
      if (step >= NUM_LEDS - 1) strip.setPixelColor(NUM_LEDS - 1, strip.Color(255, 0, 0)); // letzte = rot
      break;
    }
    case 1: {  // einzelne Pixel isoliert
      const uint8_t pts[][2] = {{0,0},{7,0},{0,7},{7,7},{3,3},{4,4},{3,0},{0,4},{7,3},{4,7}};
      for (auto& p : pts) setXY(p[0], p[1], curColor());
      break;
    }
    case 2: {  // Schachbrett, wechselt jede Sekunde
      bool inv = (now / 1000) & 1;
      for (uint8_t y = 0; y < H; y++)
        for (uint8_t x = 0; x < W; x++)
          if (((x + y) & 1) ^ inv) setXY(x, y, curColor());
      break;
    }
    case 3: {  // abwechselnd jede zweite Zeile / jede zweite Spalte
      bool rows = (now / 2000) & 1;
      for (uint8_t y = 0; y < H; y++)
        for (uint8_t x = 0; x < W; x++)
          if (rows ? !(y & 1) : !(x & 1)) setXY(x, y, curColor());
      break;
    }
    case 4: {  // Vollfläche
      strip.fill(curColor());
      break;
    }
    case 5: {  // Stufen: Spalte 0 sehr dunkel ... Spalte 7 voll
      const uint8_t lvl[W] = {2, 5, 10, 20, 40, 80, 150, 255};
      for (uint8_t y = 0; y < H; y++)
        for (uint8_t x = 0; x < W; x++) setXY(x, y, curColor(lvl[x]));
      break;
    }
    case 6: {  // Lauftext
      int16_t total = text.length() * 6 + W;
      if (now - lastStep > SCROLL_MS[speedIdx]) { lastStep = now; step = (step + 1) % total; }
      for (uint8_t x = 0; x < W; x++) {
        uint8_t bits = textColumn((int16_t)step - W + x);
        for (uint8_t y = 0; y < 7; y++) if (bits & (1 << y)) setXY(x, y, curColor());
      }
      break;
    }
    case 7: {  // ein Pixel wandert durch alle Zellen (logische XY-Reihenfolge)
      if (now - lastStep > 250) { lastStep = now; step = (step + 1) % NUM_LEDS; }
      setXY(step % W, step / W, curColor());
      break;
    }
    case 8: {  // Regenbogen
      for (uint8_t y = 0; y < H; y++)
        for (uint8_t x = 0; x < W; x++)
          setXY(x, y, strip.gamma32(strip.ColorHSV((x + y) * 4096 + now * 20)));
      break;
    }
    case 9:  // aus
      break;
  }
  strip.show();
}

// ---------- Eingaben ----------
void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  if (line.startsWith("t ") && line.length() > 2) {
    text = line.substring(2);
    setMode(6);
    Serial.println("Lauftext: " + text);
    printStatus();
    return;
  }
  char c = line[0];
  if (c >= '0' && c <= '9') setMode(c - '0');
  else if (c == 'n') setMode(mode + 1);
  else if (c == 'p') setMode(mode + NUM_MODES - 1);
  else if (c == '+') brightness = min(255, brightness + 10);
  else if (c == '-') brightness = max(0, brightness - 10);
  else if (c == 'f') colorIdx = (colorIdx + 1) % NUM_COLORS;
  else if (c == 'a') { autoMode = !autoMode; lastAuto = millis(); }
  else if (c == 's') speedIdx = (speedIdx + 1) % 3;
  else if (c == 'h') { printHelp(); return; }
  else { Serial.println("? -> h fuer Hilfe"); return; }

  strip.setBrightness(brightness);
  render();
  printStatus();
}

void handleButton() {
  static bool last = HIGH;
  static uint32_t lastChange = 0;
  bool now = digitalRead(BUTTON_PIN);
  if (now != last && millis() - lastChange > 40) {
    lastChange = millis();
    last = now;
    if (now == LOW) { setMode(mode + 1); render(); printStatus(); }
  }
}

// ---------- Arduino ----------
void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  strip.begin();
  strip.setBrightness(brightness);
  strip.show();
  printHelp();
  printStatus();
}

void loop() {
  handleSerial();
  handleButton();
  if (autoMode && millis() - lastAuto > 8000) {
    lastAuto = millis();
    setMode(mode + 1);
    render();
    printStatus();
  }
  render();
  delay(10);
}
