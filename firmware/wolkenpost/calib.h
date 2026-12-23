// Wolkenpost – calibration from the web interface (and the serial console).
// A preview shows a test colour on selected modules instead of the normal pages; it ends by itself
// CAL_PREVIEW_MS after the last calibration request, so the cloud never stays in a test pattern.
// The command lines are the same as in the hardware test, so its notes can be pasted:
//   p 2 165 210 210     module gains, place 1..4 from the left, or "a" for all four
//   p 2 b-20 g+10       steps (without a number: 10)
//   x 5 3 200 255 255   gain of the pixel at x 0..31, y 0..7
//   x 5 3               mark that pixel: it blinks in the preview (as in the hardware test); "x" alone unmarks
//                       setting the gain of the marked pixel keeps the mark; it shows its colour steadily for
//                       CAL_MARK_QUIET_MS, then blinks again
#pragma once
#include "config.h"

// Test views: colours of the display (clock, date, moon, temperatures normal/cold/warm) or plain colours. Only in RAM.
enum CalView : uint8_t { CV_OFF, CV_CLOCK, CV_DATE, CV_MOON, CV_TEMP, CV_COLD, CV_HOT, CV_WHITE, CV_RED, CV_GREEN, CV_BLUE, CV_COUNT };

void        calPreview(CalView v, uint8_t placeMask, uint8_t level);   // placeMask bit 0 = place 1
void        calKeepAlive();             // any calibration request extends the preview
bool        calPreviewDraw(uint32_t now, uint8_t& level);   // draws into fb; false when no preview is active
CalView     calView();
uint8_t     calPlaceMask();
uint8_t     calLevel();
const char* calViewName(CalView v);
CalView     calViewFromName(const char* name);
bool        calMarked(uint8_t& x, uint8_t& y);   // pixel marked with "x <x> <y>"

// Applies command lines (p, x; empty lines and lines starting with # are skipped).
// Returns the number of lines applied; problems go to errors, one line each.
uint16_t calCommands(const char* text, String& errors);
String   calExport();                   // current gains as command lines (only pixels that differ from 255)
