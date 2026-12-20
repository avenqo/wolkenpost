#include "sensors.h"
#include "light.h"
#include <Preferences.h>
#include <OneWire.h>
#include <DallasTemperature.h>

static OneWire           oneWire(PIN_TEMP);
static DallasTemperature ds(&oneWire);

static float    ldrAvg = 0;
static uint32_t ldrLast = 0;
static bool     isNight = false;

static float    temperature = NAN;      // raw reading, without correction
static float    tempOff = TEMP_OFFSET;
static uint8_t  sensorCount = 0;
static uint32_t tempRequested = 0, tempLast = 0;
static bool     tempPending = false;

// touch state
static bool       tDown = false;
static uint32_t   tDownAt = 0, tUpAt = 0;
static bool       tPendingTap = false;   // a tap waiting for a possible second tap
static bool       tInfoFired = false;
static bool       tStart = false;
static TouchEvent tEvent = T_NONE;

void sensorsBegin() {
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_TOUCH, INPUT);
  analogSetPinAttenuation(PIN_LDR, ADC_11db);
  lightBegin();
  Preferences prefs;
  if (prefs.begin("sens", true)) {                  // fails when nothing was ever saved
    float o = prefs.getFloat("toff", TEMP_OFFSET);
    if (fabsf(o) <= TEMP_OFFSET_MAX) tempOff = o;
    prefs.end();
  }
  ldrAvg = analogRead(PIN_LDR);
  isNight = ldrAvg < lightCfg().nightBelow;

  ds.begin();
  sensorCount = ds.getDeviceCount();
  ds.setResolution(11);                   // 0.125 °C steps, 375 ms conversion
  ds.setWaitForConversion(false);         // never block the display
  ds.requestTemperatures();
  tempRequested = millis();
  tempPending = true;
  Serial.printf("[sens] DS18B20 found: %u, correction %+.1f °C\n", sensorCount, tempOff);
}

static void updateTemp(uint32_t now) {
  if (tempPending && now - tempRequested >= 400) {
    float t = ds.getTempCByIndex(0);
    tempPending = false;
    tempLast = now;
    if (t > -55 && t < 125 && t != 85.0f) {        // 85 °C = power-on value, -127 = no sensor
      temperature = t;
    } else {
      temperature = NAN;
      sensorCount = ds.getDeviceCount();          // sensor lost or added
    }
  }
  if (!tempPending && now - tempLast >= TEMP_INTERVAL_MS) {
    if (!sensorCount) { ds.begin(); sensorCount = ds.getDeviceCount(); }
    ds.requestTemperatures();
    tempRequested = now;
    tempPending = true;
  }
}

static void updateLight(uint32_t now) {
  if (now - ldrLast < 100) return;
  ldrLast = now;
  ldrAvg += (analogRead(PIN_LDR) - ldrAvg) * 0.05f;   // ~2 s time constant
  const LightCfg& c = lightCfg();
  if (isNight && ldrAvg > c.dayAbove) isNight = false;
  else if (!isNight && ldrAvg < c.nightBelow) isNight = true;
}

static void updateTouch(uint32_t now) {
  bool down = digitalRead(PIN_TOUCH);
  if (down && !tDown) {                                       // press
    tDown = true; tDownAt = now; tInfoFired = false; tStart = true;
  } else if (!down && tDown) {                                // release
    tDown = false; tUpAt = now;
    uint32_t held = now - tDownAt;
    if (held < 30) return;                                    // glitch
    if (tInfoFired) return;                                   // info already shown while holding
    if (held >= HOLD_PAUSE_MS) { tEvent = T_PAUSE; tPendingTap = false; return; }
    if (held <= TAP_MAX_MS) {
      if (tPendingTap) { tPendingTap = false; tEvent = T_DOUBLE; }
      else tPendingTap = true;
    }
  }
  if (tDown && !tInfoFired && now - tDownAt >= HOLD_INFO_MS) { tInfoFired = true; tEvent = T_INFO; tPendingTap = false; }
  if (tPendingTap && !tDown && now - tUpAt > DOUBLE_TAP_GAP_MS) { tPendingTap = false; tEvent = T_TAP; }
}

void sensorsUpdate(uint32_t now) {
  updateLight(now);
  updateTemp(now);
  updateTouch(now);
}

bool     motion()          { return digitalRead(PIN_PIR); }
uint16_t ldr()             { return (uint16_t)ldrAvg; }
bool     night()           { return isNight; }
bool     tempValid()       { return !isnan(temperature); }
float    tempC()           { return roundf((temperature + tempOff) * 2) / 2; }
float    tempRawC()        { return temperature; }
float    tempOffset()      { return tempOff; }

bool tempSetOffset(float c) {
  if (isnan(c) || fabsf(c) > TEMP_OFFSET_MAX) return false;
  c = roundf(c * 10) / 10;
  Preferences prefs;
  if (!prefs.begin("sens", false)) return false;
  bool ok = prefs.putFloat("toff", c) == sizeof(float);
  prefs.end();
  if (ok) tempOff = c;
  Serial.printf("[sens] temperature correction %+.1f °C %s\n", c, ok ? "saved" : "NOT saved (flash error)");
  return ok;
}
uint8_t  tempSensorCount() { return sensorCount; }

uint8_t displayLevel() { uint8_t d, h; lightLevels(ldrAvg, d, h); return d; }
uint8_t haloLevel()    { uint8_t d, h; lightLevels(ldrAvg, d, h); return h; }

TouchEvent takeTouchEvent() { TouchEvent e = tEvent; tEvent = T_NONE; return e; }
bool       touchDown()      { return tDown; }
uint32_t   touchHeldMs(uint32_t now) { return tDown ? now - tDownAt : 0; }
bool       takeTouchStart() { bool s = tStart; tStart = false; return s; }
void       injectTouchEvent(TouchEvent e) { tEvent = e; }
