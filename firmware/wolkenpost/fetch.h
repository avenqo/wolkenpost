// Wolkenpost – background task for web requests (weather, warnings, Telegram, update check and download).
// Requests run one after the other on core 0, so the display loop on core 1 never waits for the network.
#pragma once
#include "config.h"
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>

void fetchBegin();
void fetchWeatherNow();          // next round fetches the weather right away
void fetchWarningsNow();
bool fetchTlsVerified();
void fetchSetupTls(WiFiClientSecure& client);   // certificate bundle, or no check if the core has none         // false: no CA bundle in this core, HTTPS without certificate check

// GET url and parse the JSON body (with an optional ArduinoJson filter). Only call from the fetch task.
// Returns the HTTP status, or a negative HTTPClient error, or -100 when the JSON did not parse.
int  httpGetJson(const char* url, JsonDocument& doc, const JsonDocument* filter = nullptr);
