// Wolkenpost – pins, timing and tuning values.
// Values marked "tune" need measuring on the finished cloud; the serial command "s" prints what you need.
#pragma once
#include <Arduino.h>

#define FW_VERSION "0.2.17"

// ---------- pins (ESP32 DevKit, see hardware/wolke.kicad_sch) ----------
const uint8_t PIN_MATRIX = 5;    // through 74AHCT125 gate A and R1
const uint8_t PIN_HALO   = 18;   // through 74AHCT125 gate B and R2
const uint8_t PIN_PIR    = 27;   // AM312, high while motion
const uint8_t PIN_LDR    = 34;   // ADC1, LDR to 3.3 V, R3 10 kΩ to GND: brighter = higher value
const uint8_t PIN_TEMP   = 4;    // DS18B20, R5 4.7 kΩ pull-up
const uint8_t PIN_TOUCH  = 32;   // TTP223, high while touched

// ---------- LEDs ----------
const uint8_t  MODULES   = 4;
const uint8_t  W = 32, H = 8;
const uint16_t MATRIX_LEDS = 256;
const uint16_t HALO_LEDS   = 26;
// Module layout as found on the prototype. "save" in the hardware test overrides these in flash.
const uint8_t DEFAULT_MODULE_ORDER[MODULES] = {3, 2, 1, 0};
const uint8_t DEFAULT_MODULE_ROT[MODULES]   = {2, 2, 2, 2};

// ---------- current limit ----------
const uint16_t MAX_MA    = 2000;  // budget for matrix + halo (estimated), for the 2 A supply
const uint8_t  MA_PER_CH = 9;     // measured on the built cloud with "max" in the hardware test (Dec 2026: 8.7); datasheet worst case 20

// ---------- presence and touch ----------
// Defaults; these three can be changed in the web interface (settings.cpp, flash namespace "set").
const int16_t  DEF_DISPLAY_MIN    = 10;                 // dark 10 min after the last motion or touch
const int16_t  DEF_WELCOME_H      = 16;                 // "Willkommen zurück" after 16 h without motion (0 = off)
const int16_t  DEF_PAUSE_MIN      = 60;                 // hold 3 s: everything off for 1 h
const uint16_t TAP_MAX_MS         = 600;                // longer touches are not taps
const uint16_t DOUBLE_TAP_GAP_MS  = 350;                // second tap must start within this time
const uint16_t HOLD_PAUSE_MS      = 3000;
const uint16_t HOLD_INFO_MS       = 10000;

// ---------- brightness ----------
// Defaults only: the thresholds and levels are set in the web interface and kept in flash (namespace "light").
// The LDR value is raw ADC 0..4095, brighter = higher, smoothed over about 2 s. Four points map it to the levels of
// the matrix and the halo (0..255), linear in between; the LDR values must rise from point to point.
const uint16_t LDR_NIGHT_BELOW = 150;   // raw ADC: halo switches to the night light below this ...
const uint16_t LDR_DAY_ABOVE   = 350;   // ... and back to the weather colours above this (hysteresis)
const uint16_t LIGHT_P1_LDR = 150;   const uint8_t LIGHT_P1_DISP = 4;    const uint8_t LIGHT_P1_HALO = 13;    // dark room
const uint16_t LIGHT_P2_LDR = 350;   const uint8_t LIGHT_P2_DISP = 24;   const uint8_t LIGHT_P2_HALO = 150;
const uint16_t LIGHT_P3_LDR = 1500;  const uint8_t LIGHT_P3_DISP = 90;   const uint8_t LIGHT_P3_HALO = 150;
const uint16_t LIGHT_P4_LDR = 3000;  const uint8_t LIGHT_P4_DISP = 160;  const uint8_t LIGHT_P4_HALO = 150;   // bright daylight
// Base rotation: seconds per page, set in the web interface and kept in flash (namespace "pages"); 0 = page off.
// Order: clock, date, weather now, weather today (min/max), indoor temperature, moon (only after sunset).
const uint8_t  PAGE_SECS_DEFAULT[6] = { 8, 4, 4, 3, 4, 4 };
const uint8_t  PAGE_SECS_MAX        = 60;
// Fade defaults (ms), changeable in the web interface
const int16_t  DEF_FADE_MS      = 800;   // display fades in and out over this time
const int16_t  DEF_PAGE_FADE_MS = 600;   // page or message change: old content fades out, new fades in
const int16_t  DEF_HALO_FADE_MS = 1200;  // halo crossfades when another layer takes it over
// Temperature colour defaults (°C): cold colour below, warm colour above
const int16_t  DEF_IN_COLD = 18, DEF_IN_HOT = 24;    // indoor
const int16_t  DEF_OUT_COLD = 0, DEF_OUT_HOT = 25;   // outdoor, current value

// ---------- network and time ----------
const char* const AP_NAME   = "Wolke-Setup";   // hotspot for the Wi-Fi setup
const char* const HOSTNAME  = "wolkenpost";
const char* const TZ_INFO   = "CET-1CEST,M3.5.0,M10.5.0/3";   // Europe/Berlin
const char* const NTP_1     = "de.pool.ntp.org";
const char* const NTP_2     = "pool.ntp.org";
const uint32_t WIFI_PORTAL_AFTER_MS = 3UL * 60 * 1000;  // no connection for 3 min: open the setup hotspot
const uint16_t WIFI_PORTAL_OPEN_S   = 300;              // hotspot closes after 5 min, then retry the saved network

// ---------- weather and warnings ----------
// Location (coordinates for the weather, regional key for the warnings) is not in the code: it is set over the
// serial console ("loc", "ars") and kept in flash, namespace "place". Later the VPS configuration can set it.
const uint32_t WEATHER_INTERVAL_MS = 15UL * 60 * 1000;   // Open-Meteo
const uint32_t WEATHER_STALE_MS    = 2UL * 3600 * 1000;  // older weather is not shown
const uint32_t WARN_INTERVAL_MS    = 5UL * 60 * 1000;    // NINA dashboard
const uint32_t WARN_STALE_MS       = 30UL * 60 * 1000;   // older warnings are dropped
const uint32_t WARN_NO_EXPIRY_S = 24UL * 3600;   // a warning without "expires" is dropped this long after "sent" (MoWaS entries can linger on NINA for months)
const uint32_t FETCH_RETRY_MS      = 2UL * 60 * 1000;    // after a failed request
const char* const WARN_SOURCES     = "dwd.,mow.";       // id prefixes kept: DWD weather, MoWaS civil protection
const uint8_t  WARN_INTERRUPT_LEVEL = 2;                // this level and higher interrupt the display; lower: icon only
const uint8_t  WARN_SCROLL_PASSES   = 2;                // an interrupting warning scrolls this often, then the icon stays
const uint8_t  WARN_HALO_AWAY       = 6;                // halo level for a warning while nobody is present (steady, dim)

// ---------- firmware updates and web interface (docs/ota.md) ----------
// The cloud asks GitHub for the latest release; it installs one only when someone presses the button in the
// web interface (http://wolkenpost.local or the IP from the info page). Images must be signed (ota_key.h).
const char* const OTA_RELEASES_URL = "https://api.github.com/repos/avenqo/wolkenpost/releases/latest";
const uint32_t OTA_FIRST_CHECK_MS  = 60UL * 1000;           // first check this long after the clock is set
const uint32_t OTA_CHECK_MS        = 24UL * 3600 * 1000;    // then once a day (plus up to 1 h at random)
const uint32_t OTA_RETRY_MS        = 30UL * 60 * 1000;      // after a failed check
const uint32_t OTA_CONFIRM_MS      = 10UL * 60 * 1000;      // a new image must get online within this time, else rollback

const uint8_t  CAL_LEVEL_DARK      = 12;    // module gains are set at these two display levels and
const uint8_t  CAL_LEVEL_BRIGHT    = 120;   // interpolated in between (the modules shift colour differently with level)
const uint32_t CAL_PREVIEW_MS      = 5UL * 60 * 1000;       // calibration preview ends this long after the last request
const uint32_t CAL_MARK_QUIET_MS   = 3000;                  // a marked pixel stops blinking this long after its gain was set

// ---------- messages over Telegram (docs/telegram.md) ----------
// Bot token and allowed chat IDs are entered in the web interface and kept only in flash (namespace "tg"), never in the code.
const uint32_t TG_POLL_MS          = 10UL * 60 * 1000;      // ask Telegram for new messages this often
const uint32_t TG_FIRST_POLL_MS    = 20UL * 1000;           // first poll this long after the clock is set
const uint8_t  TG_MAX_MSGS         = 8;                     // stored messages (direct, period, countdown together)
const uint8_t  TG_MAX_DIRECT       = 4;                     // of these at most this many direct messages waiting
const uint8_t  TG_MAX_CHATS        = 6;                     // allowed chat IDs
const uint8_t  TG_NAME_LEN         = 24;                    // prefix per chat, with the final 0
const int16_t  DEF_MSG_PASSES      = 2;                     // a scrolling message runs through this often each time it shows (web interface)
const int16_t  DEF_MSG_REPEAT_MIN  = 5;                     // an unread direct message scrolls once this often (web interface)
// An unread direct message expires at 23:59:59 local time of the day it arrived on the cloud.
const int16_t  DEF_MSG_SECS        = 15;                    // period message: seconds per turn (web interface)
const int16_t  DEF_COUNTDOWN_MIN   = 60;                    // countdown: about every 60 min (web interface)
const uint32_t TG_COUNTDOWN_NEW_MS = 10UL * 1000;           // a new countdown shows this soon after it arrived
// End of a countdown: in the last hour it shows every 10 min, in the last 10 min every minute, in the last minute the
// seconds count down; at zero its greeting runs with fireworks for about a minute (a tap ends it earlier).
const uint32_t TG_CD_HOUR_EVERY_S  = 600;                   // last hour: every 10 min
const uint32_t TG_CD_TEN_EVERY_S   = 60;                    // last 10 min: every minute
const uint32_t TG_CD_GREET_MS      = 60UL * 1000;           // greeting with fireworks, display time
const uint32_t TG_CD_GREET_KEEP_S  = 12UL * 3600;           // nobody there at zero: the greeting waits this long at most

// ---------- temperature ----------
const uint32_t TEMP_INTERVAL_MS = 60000;
const float    TEMP_OFFSET      = 0.0f;   // default correction added to the reading; set in the web interface (flash namespace "sens")
const float    TEMP_OFFSET_MAX  = 10.0f;  // the correction is limited to ±this

// ---------- colours ----------
struct RGB { uint8_t r, g, b; };
const RGB C_BLACK   = {0, 0, 0};
// Clock, date and moon colours can be changed in the web interface (kept in flash, namespace "wolke");
// these are the defaults.
const RGB DEF_CLOCK = {255, 190, 120};   // warm white
const RGB DEF_DATE  = {150, 190, 255};   // soft blue
const RGB DEF_MOON  = {200, 200, 215};
const RGB DEF_INDOOR = {255, 220, 170};  // indoor temperature between the cold and warm thresholds
extern RGB C_CLOCK, C_DATE, C_MOON, C_INDOOR;   // defined in display.cpp
// Text, night light, temperature and weather halo colours: defaults, changeable in the web interface (settings.cpp)
const RGB DEF_TEXT  = {255, 220, 170};
const RGB DEF_WARM  = {255, 150, 50};    // halo night light, welcome
const RGB DEF_COLD  = {120, 170, 255};   // temperatures below the cold threshold, daily minimum
const RGB DEF_HOT   = {255, 140, 60};    // temperatures above the warm threshold, daily maximum
const RGB DEF_H_SUN = {255, 150, 40}, DEF_H_CLEAR_NIGHT = {40, 50, 140};
const RGB DEF_H_PARTLY = {230, 170, 100}, DEF_H_PARTLY_NIGHT = {70, 70, 130};
const RGB DEF_H_CLOUDY = {120, 120, 135}, DEF_H_FOG = {120, 120, 130}, DEF_H_RAIN = {30, 80, 255};
const RGB DEF_H_SNOW = {100, 120, 190}, DEF_H_THUNDER = {80, 30, 150};
const RGB DEF_MSG   = {120, 255, 170};   // Telegram messages: text and halo
const RGB C_MOON_DK = {10, 10, 16};
const RGB C_HINT    = {120, 120, 120};   // grey for status hints
const RGB C_UPDATE  = {0, 90, 160};      // marker pixel bottom right on the clock page: an update is available
const RGB C_UPDATE_TEXT = {120, 180, 255};   // "Update" while one installs
// warning levels 1..4 (DWD yellow, orange, red, violet; MoWaS uses the same scale)
const RGB C_WARN[5] = { {0, 0, 0}, {255, 200, 0}, {255, 100, 0}, {255, 0, 0}, {170, 0, 255} };
