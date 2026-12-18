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
