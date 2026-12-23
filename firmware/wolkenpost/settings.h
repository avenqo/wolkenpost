// Wolkenpost – further settings from the web interface, kept in flash (Preferences namespace "set").
// Times (display on after motion, welcome back, pause, fades), the temperature colour thresholds and the colours of
// text, night light, temperatures and weather halo. The defaults are in config.h.
// The values are stored as two arrays in a fixed order; new entries are only ever appended, so an older flash
// content still loads (missing entries get their default).
#pragma once
#include "config.h"

enum SetNum : uint8_t {
  SN_DISPLAY_MIN,     // display stays on this long after the last motion or touch
  SN_WELCOME_H,       // "Welcome back" after this long without motion, 0 = off
  SN_PAUSE_MIN,       // hold 3 s: everything off this long
  SN_IN_COLD, SN_IN_HOT,     // indoor temperature: cold colour below, warm colour above (°C)
  SN_OUT_COLD, SN_OUT_HOT,   // outdoor temperature (current value)
  SN_FADE_DISP, SN_FADE_PAGE, SN_FADE_HALO,   // ms
  SN_MSG_SECS,        // Telegram period message: seconds on screen per turn of the page rotation
  SN_CD_MIN,          // Telegram countdowns: shown about every this many minutes (±25 % at random)
  SN_MSG_REPEAT,      // Telegram direct message: scrolls again every this many minutes until read
  SN_MSG_PASSES,      // Telegram direct, period (when scrolling) and countdown text: run-throughs each time it shows
  SN_COUNT
};
enum SetCol : uint8_t {
  SC_NIGHT,           // halo night light, also the welcome halo
  SC_TEXT,            // scrolling text and normal temperatures
  SC_COLD, SC_HOT,    // temperatures below / above the thresholds, daily low / high
  SC_W_SUN, SC_W_CLEAR_NIGHT, SC_W_PARTLY, SC_W_PARTLY_NIGHT, SC_W_CLOUDY, SC_W_FOG, SC_W_RAIN, SC_W_SNOW, SC_W_THUNDER,
  SC_MSG,             // Telegram messages: text, and the halo while a message waits
  SC_COUNT
};

struct SetNumInfo { const char* key; const char* label; const char* unit; int16_t min, max, def; };   // label German
struct SetColInfo { const char* key; const char* label; RGB def; };

extern const SetNumInfo SET_NUM[SN_COUNT];
extern const SetColInfo SET_COL[SC_COUNT];

void     settingsBegin();                    // loads from flash, else the defaults
int16_t  setNum(SetNum n);
RGB      setCol(SetCol c);
// Checks and applies all values, then saves them; false with a German error on a bad value or flash error.
bool     settingsSet(const int16_t* num, const RGB* col, const char*& error);

inline uint32_t displayTimeoutMs() { return setNum(SN_DISPLAY_MIN) * 60000UL; }
inline uint32_t welcomeAfterMs()   { return setNum(SN_WELCOME_H) * 3600000UL; }   // 0 = off
inline uint32_t pauseMs()          { return setNum(SN_PAUSE_MIN) * 60000UL; }
inline uint16_t fadeMs()           { return setNum(SN_FADE_DISP); }
inline uint16_t pageFadeMs()       { return setNum(SN_FADE_PAGE); }
inline uint16_t haloFadeMs()       { return setNum(SN_FADE_HALO); }
inline uint32_t countdownEveryMs() { return setNum(SN_CD_MIN) * 60000UL; }
inline uint32_t msgRepeatMs()      { return setNum(SN_MSG_REPEAT) * 60000UL; }
inline uint8_t  msgPasses()        { return setNum(SN_MSG_PASSES); }
