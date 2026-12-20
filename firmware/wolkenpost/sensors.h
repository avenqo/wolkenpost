// Wolkenpost – PIR, light, temperature and touch gestures.
#pragma once
#include "config.h"

enum TouchEvent : uint8_t { T_NONE, T_TAP, T_DOUBLE, T_PAUSE, T_INFO };

void sensorsBegin();
void sensorsUpdate(uint32_t now);   // call every loop

bool     motion();                  // PIR output high
uint16_t ldr();                     // smoothed raw value 0..4095, brighter = higher
bool     night();                   // below the night threshold (with hysteresis): halo is the night light
uint8_t  displayLevel();            // matrix level from the LDR and the brightness points (light.h)
uint8_t  haloLevel();

bool     tempValid();
float    tempC();                   // corrected, rounded to 0.5 °C
float    tempRawC();                // as the sensor reads it, without correction
float    tempOffset();
bool     tempSetOffset(float c);    // checks, applies and saves to flash (namespace "sens"); false if out of range or flash error
uint8_t  tempSensorCount();

TouchEvent takeTouchEvent();        // returns each gesture once
bool       touchDown();
uint32_t   touchHeldMs(uint32_t now);
bool       takeTouchStart();        // true once per new touch (wakes the display)
void       injectTouchEvent(TouchEvent e);   // serial test commands
