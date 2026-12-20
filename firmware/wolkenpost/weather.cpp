#include "weather.h"
#include "fetch.h"
#include "place.h"
#include "net.h"

static Weather     data;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t    testUntil = 0;
static WeatherDiag diag;

static int16_t minutesOf(const char* iso) {   // "2026-12-18T08:13" → 493
  if (!iso || strlen(iso) < 16) return -1;
  return atoi(iso + 11) * 60 + atoi(iso + 14);
}

bool weatherFetch() {
  const Place& p = place();
  char url[320];
  snprintf(url, sizeof url,
           "https://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f"
           "&current=temperature_2m,weather_code,is_day"
           "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset"
           "&timezone=Europe%%2FBerlin&forecast_days=1",
           p.lat, p.lon);
  JsonDocument doc;
  int code = httpGetJson(url, doc);
  portENTER_CRITICAL(&mux);
  diag.code = code;
  diag.lastTry = time(nullptr);
  if (code == 200) diag.lastOk = diag.lastTry;
  portEXIT_CRITICAL(&mux);
  if (code != 200) {
    Serial.printf("[weather] request failed: %d\n", code);
    return false;
  }
  Weather w;
  JsonObject cur = doc["current"];
  JsonObject day = doc["daily"];
  if (cur["temperature_2m"].isNull() || cur["weather_code"].isNull()) {
    Serial.println("[weather] answer without current weather");
    return false;
  }
  w.temp  = cur["temperature_2m"];
  w.code  = cur["weather_code"];
  w.isDay = (int)cur["is_day"] != 0;
  w.tMax  = day["temperature_2m_max"][0] | NAN;
  w.tMin  = day["temperature_2m_min"][0] | NAN;
  w.sunrise = minutesOf(day["sunrise"][0].as<const char*>());
  w.sunset  = minutesOf(day["sunset"][0].as<const char*>());
  struct tm t;
  if (localNow(t)) w.sunYday = t.tm_yday;
  w.fetchedAt = millis();
  if (!w.fetchedAt) w.fetchedAt = 1;

  portENTER_CRITICAL(&mux);
  bool testing = testUntil && (int32_t)(testUntil - millis()) > 0;
  if (testing) {                                // keep the test weather, but take the sun times
    data.sunrise = w.sunrise; data.sunset = w.sunset; data.sunYday = w.sunYday;
  } else {
    testUntil = 0;
    data = w;
  }
  portEXIT_CRITICAL(&mux);
  Serial.printf("[weather] %.1f °C, code %u, %s, today %.0f..%.0f °C, sun %02d:%02d-%02d:%02d\n",
                w.temp, w.code, w.isDay ? "day" : "night", w.tMin, w.tMax,
                w.sunrise / 60, w.sunrise % 60, w.sunset / 60, w.sunset % 60);
  return true;
}

WeatherDiag weatherDiag() {
  portENTER_CRITICAL(&mux);
  WeatherDiag d = diag;
  portEXIT_CRITICAL(&mux);
  return d;
}

bool weatherGet(Weather& w) {
  portENTER_CRITICAL(&mux);
  w = data;
  portEXIT_CRITICAL(&mux);
  return w.fetchedAt && millis() - w.fetchedAt < WEATHER_STALE_MS && !isnan(w.temp);
}

bool sunTimesToday(int16_t& rise, int16_t& set) {
  struct tm t;
  if (!localNow(t)) return false;
  portENTER_CRITICAL(&mux);
  rise = data.sunrise; set = data.sunset;
  bool ok = data.sunYday == t.tm_yday && rise >= 0 && set > rise;
  portEXIT_CRITICAL(&mux);
  return ok;
}

WeatherKind weatherKind(uint8_t c) {
  if (c <= 1) return WK_CLEAR;
  if (c == 2) return WK_PARTLY;
  if (c == 3) return WK_CLOUDY;
  if (c == 45 || c == 48) return WK_FOG;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return WK_SNOW;
  if (c >= 95) return WK_THUNDER;
  if (c >= 51) return WK_RAIN;                  // drizzle, rain, freezing rain, showers
  return WK_CLOUDY;
}

void weatherTest(uint8_t code, float temp) {
  portENTER_CRITICAL(&mux);
  data.code = code; data.temp = temp; data.test = true;
  if (isnan(data.tMax)) { data.tMax = temp + 3; data.tMin = temp - 4; }
  data.fetchedAt = millis() ? millis() : 1;
  testUntil = millis() + 30UL * 60 * 1000;
  portEXIT_CRITICAL(&mux);
}

void weatherTestOff() {
  portENTER_CRITICAL(&mux);
  testUntil = 0;
  data.fetchedAt = 0;                           // fetched again right away
  portEXIT_CRITICAL(&mux);
  fetchWeatherNow();
}

void weatherPrint() {
  Weather w;
  bool ok = weatherGet(w);
  if (!w.fetchedAt) { Serial.println("[weather] none yet"); return; }
  Serial.printf("[weather] %s%.1f °C, code %u (kind %u), %s, today %.1f..%.1f °C, sun %02d:%02d-%02d:%02d, %lus old%s\n",
                w.test ? "TEST " : "", w.temp, w.code, weatherKind(w.code), w.isDay ? "day" : "night",
                w.tMin, w.tMax, w.sunrise / 60, w.sunrise % 60, w.sunset / 60, w.sunset % 60,
                (unsigned long)((millis() - w.fetchedAt) / 1000), ok ? "" : " (stale)");
}
