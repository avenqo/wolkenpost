// Wolkenpost – weather from Open-Meteo (no key, no server of our own).
#pragma once
#include "config.h"

enum WeatherKind : uint8_t { WK_CLEAR, WK_PARTLY, WK_CLOUDY, WK_FOG, WK_RAIN, WK_SNOW, WK_THUNDER };

struct Weather {
  float    temp = NAN;          // current, °C
  uint8_t  code = 0;            // WMO weather code
  bool     isDay = true;
  float    tMax = NAN, tMin = NAN;   // today
  int16_t  sunrise = -1, sunset = -1; // minutes after local midnight; -1 unknown
  int16_t  sunYday = -1;        // tm_yday the sun times belong to
  uint32_t fetchedAt = 0;       // millis; 0 = never
  bool     test = false;        // set by "wx test"
};

bool        weatherFetch();                 // fetch task only
bool        weatherGet(Weather& w);         // false if there is no weather or it is stale
bool        sunTimesToday(int16_t& rise, int16_t& set);   // minutes after midnight, false if unknown
WeatherKind weatherKind(uint8_t code);
void        weatherTest(uint8_t code, float temp);   // pretend this weather for 30 min (serial "wx test")
void        weatherTestOff();
void        weatherPrint();
struct WeatherDiag { int code = 0; time_t lastTry = 0, lastOk = 0; };   // code: HTTP status, <0 client error, 0 none yet
WeatherDiag weatherDiag();                   // last request, for the web status
