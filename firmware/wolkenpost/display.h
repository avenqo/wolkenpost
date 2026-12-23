// Wolkenpost – frame buffers, drawing and output to the LEDs.
// Everything draws into fb (32×8) and halo (26) at full intensity; show() applies the
// calibration from flash, the brightness levels and the current limit, then sends the frame.
#pragma once
#include "config.h"

extern RGB fb[W * H];
extern RGB halo[HALO_LEDS];

enum Font : uint8_t { BIG, SMALL };   // BIG: 5×7, SMALL: 3×5 (both with ä ö ü ß °)

void displayBegin();                 // LEDs, calibration and layout from flash
void clearAll();
void setPx(int16_t x, int16_t y, RGB c);
RGB  scale(RGB c, uint8_t level);    // c × level / 255
RGB  blend(RGB a, RGB b, uint8_t t); // t = 0 → a, 255 → b
void fillHalo(RGB c);

int16_t textWidth(const char* utf8, Font f, bool fixedDigits = false);
int16_t drawText(int16_t x, int16_t y, const char* utf8, RGB c, Font f, bool fixedDigits = false);
void    drawCentered(const char* utf8, RGB c, Font f, bool fixedDigits = false);
// Copies text for the display: keeps the characters the fonts have, turns typographic quotes, dashes and the
// ellipsis into plain ones, line breaks into spaces, and drops the rest (emojis). Cuts at a whole character.
void    fontClean(const char* utf8, char* out, size_t size);

// ---------- calibration ----------
// Gains 0..255 per colour channel; 255 leaves a channel unchanged, so gains can only darken.
// Places count 0..3 from left to right as seen from the front; x 0..31, y 0..7 as for setPx.
// Changes take effect on the next frame and stay in RAM until calSave() writes them to flash.
// Module gains exist twice: for a dark (CAL_LEVEL_DARK) and a bright (CAL_LEVEL_BRIGHT) display level; the output
// interpolates between them by the current level. calPanel/calSetPanel work on the set chosen by calSelectSet.
void    calSelectSet(uint8_t set);       // 0 dark, 1 bright
uint8_t calSetLevel(uint8_t set);        // display level a set belongs to (defaults CAL_LEVEL_*, set in the web interface)
bool    calSetSetLevel(uint8_t set, uint8_t level);   // false if dark would not stay below bright
uint8_t calSet();
RGB  calPanel(uint8_t place);
void calSetPanel(uint8_t place, RGB gain);
RGB  calPixel(uint8_t x, uint8_t y);
void calSetPixel(uint8_t x, uint8_t y, RGB gain);
void calSetColour(uint8_t which, RGB c);   // 0 clock, 1 date, 2 moon, 3 indoor temperature (C_CLOCK, C_DATE, C_MOON, C_INDOOR)
bool calSave();                            // gains and colours to flash; false on a flash error
void calRevert();                          // back to what is in flash
void calReset();                           // all gains 255 and default colours (in RAM, until calSave)
bool calDirty();                           // changed since the last load or save

// One frame to the LEDs. dispLevel and haloLevel 0..255; returns the estimated current in mA.
uint16_t show(uint8_t dispLevel, uint8_t haloLevel);

// Horizontal scroll text, one pixel per step. Resumes where it stopped when it was interrupted.
struct Scroller {
  char     text[160] = "";
  int16_t  x = W;
  uint8_t  passes = 0;      // completed passes
  uint32_t last = 0;
  uint16_t stepMs = 45;     // ~22 px/s
  void set(const char* t);
  void reset() { x = W; passes = 0; last = 0; }
  void draw(uint32_t now, RGB c, Font f = BIG);   // draws and advances
};
