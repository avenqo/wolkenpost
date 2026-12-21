#include "fetch.h"
#include "net.h"
#include "place.h"
#include "weather.h"
#include "warnings.h"
#include "ota.h"
#include "telegram.h"
#include <HTTPClient.h>

// Root CA bundle of ESP-IDF, if this core links it in. Weak, so the build also works without it.
extern const uint8_t crtBundleStart[] asm("_binary_x509_crt_bundle_start") __attribute__((weak));
extern const uint8_t crtBundleEnd[]   asm("_binary_x509_crt_bundle_end") __attribute__((weak));

static volatile bool wantWeather = false, wantWarnings = false;

bool fetchTlsVerified() { return crtBundleStart != nullptr && crtBundleEnd != nullptr; }

void fetchSetupTls(WiFiClientSecure& client) {
  if (fetchTlsVerified()) client.setCACertBundle(crtBundleStart, crtBundleEnd - crtBundleStart);
  else client.setInsecure();
}

int httpGetJson(const char* url, JsonDocument& doc, const JsonDocument* filter) {
  WiFiClientSecure client;
  fetchSetupTls(client);
  HTTPClient http;
  http.useHTTP10(true);                 // no chunked encoding, so the stream is plain JSON
  http.setTimeout(10000);
  http.setConnectTimeout(8000);
  http.setUserAgent("Wolkenpost/" FW_VERSION);
  if (!http.begin(client, url)) return -1;
  int code = http.GET();
  if (code == HTTP_CODE_OK) {
    DeserializationError e = filter
      ? deserializeJson(doc, http.getStream(), DeserializationOption::Filter(*filter))
      : deserializeJson(doc, http.getStream());
    if (e) {
      Serial.printf("[fetch] JSON error: %s\n", e.c_str());
      code = -100;
    }
  }
  http.end();
  return code;
}

static void task(void*) {
  uint32_t nextWeather = 0, nextWarnings = 0;   // millis; 0 = as soon as possible
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(500));
    if (!netOnline() || !timeValid()) continue; // certificates need the time
    uint32_t now = millis();
    if (place().hasCoords && (wantWeather || (int32_t)(now - nextWeather) >= 0)) {
      wantWeather = false;
      bool ok = weatherFetch();
      nextWeather = millis() + (ok ? WEATHER_INTERVAL_MS : FETCH_RETRY_MS);
    }
    if (place().ars[0] && (wantWarnings || (int32_t)(now - nextWarnings) >= 0)) {
      wantWarnings = false;
      bool ok = warningsFetch();
      nextWarnings = millis() + (ok ? WARN_INTERVAL_MS : FETCH_RETRY_MS);
    }
    tgFetchTask(millis());                      // Telegram messages (every 10 min) and replies
    otaFetchTask(millis());                     // update check, and the download after "Install"
  }
}

void fetchBegin() {
  Serial.printf("[fetch] HTTPS %s\n", fetchTlsVerified() ? "with certificate check (IDF bundle)"
                                                         : "WITHOUT certificate check (no CA bundle in this core)");
  xTaskCreatePinnedToCore(task, "fetch", 16384, nullptr, 1, nullptr, 0);
}

void fetchWeatherNow()  { wantWeather = true; }
void fetchWarningsNow() { wantWarnings = true; }
