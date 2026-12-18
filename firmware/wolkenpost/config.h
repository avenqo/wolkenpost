// Wolkenpost – pins, timing and tuning values.
// Values marked "tune" need measuring on the finished cloud; the serial command "s" prints what you need.
#pragma once
#include <Arduino.h>

#define FW_VERSION "0.1.0"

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
const uint16_t HALO_LEDS   = 53;
// Module layout as found on the prototype. "save" in the hardware test overrides these in flash.
const uint8_t DEFAULT_MODULE_ORDER[MODULES] = {3, 2, 1, 0};
const uint8_t DEFAULT_MODULE_ROT[MODULES]   = {2, 2, 2, 2};

// ---------- current limit ----------
const uint16_t MAX_MA    = 3000;  // 5 V supply budget for matrix + halo
const uint8_t  MA_PER_CH = 20;    // datasheet worst case; measure at the supply and lower it (tune)

// ---------- presence and touch ----------
const uint32_t DISPLAY_TIMEOUT_MS = 10UL * 60 * 1000;   // dark 10 min after the last motion or touch
const uint32_t WELCOME_AFTER_MS   = 16UL * 3600 * 1000; // "Willkommen zurück" after 16 h without motion
const uint32_t PAUSE_MS           = 60UL * 60 * 1000;   // hold 3 s: everything off for 1 h
const uint16_t TAP_MAX_MS         = 600;                // longer touches are not taps
const uint16_t DOUBLE_TAP_GAP_MS  = 350;                // second tap must start within this time
const uint16_t HOLD_PAUSE_MS      = 3000;
const uint16_t HOLD_INFO_MS       = 10000;

// ---------- brightness (tune with the finished front on the wall) ----------
const uint16_t LDR_NIGHT_BELOW = 150;   // raw ADC: switch to the night profile below this ...
const uint16_t LDR_DAY_ABOVE   = 350;   // ... and back to day above this (hysteresis)
const uint16_t LDR_FULL        = 3000;  // raw value at which the day profile reaches maximum
const uint8_t  DISP_NIGHT      = 4;     // display level at night (0..255)
const uint8_t  DISP_DAY_MIN    = 24;    // display level in the day profile at LDR_DAY_ABOVE
const uint8_t  DISP_DAY_MAX    = 160;   // ... and at LDR_FULL
const uint8_t  HALO_NIGHT      = 13;    // halo level at night: about 5 % (night light)
const uint8_t  HALO_DAY        = 150;   // halo level in the day profile
const uint16_t FADE_MS         = 800;   // display fades in and out over this time

// ---------- network and time ----------
const char* const AP_NAME   = "Wolke-Setup";   // hotspot for the Wi-Fi setup
const char* const HOSTNAME  = "wolkenpost";
const char* const TZ_INFO   = "CET-1CEST,M3.5.0,M10.5.0/3";   // Europe/Berlin
const char* const NTP_1     = "de.pool.ntp.org";
const char* const NTP_2     = "pool.ntp.org";
const uint32_t WIFI_PORTAL_AFTER_MS = 3UL * 60 * 1000;  // no connection for 3 min: open the setup hotspot
const uint16_t WIFI_PORTAL_OPEN_S   = 300;              // hotspot closes after 5 min, then retry the saved network

// ---------- temperature ----------
const uint32_t TEMP_INTERVAL_MS = 60000;
const float    TEMP_OFFSET      = 0.0f;   // add to the reading if the sensor reads high or low (tune)

// ---------- colours ----------
struct RGB { uint8_t r, g, b; };
const RGB C_BLACK   = {0, 0, 0};
const RGB C_CLOCK   = {255, 190, 120};   // warm white
const RGB C_DATE    = {150, 190, 255};   // soft blue
const RGB C_TEXT    = {255, 220, 170};
const RGB C_WARM    = {255, 150, 50};    // halo night light, welcome
const RGB C_MOON    = {200, 200, 215};
const RGB C_MOON_DK = {10, 10, 16};
const RGB C_HINT    = {120, 120, 120};   // grey for status hints
