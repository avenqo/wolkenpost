#include "net.h"
#include "web.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include <sys/time.h>

static WiFiManager wm;
static NetState    state = NET_CONNECTING;
static uint32_t    since = 0;

static void startSetup(uint16_t timeoutS) {
  webStop();                        // the hotspot's own web server needs port 80
  Serial.printf("[net] opening hotspot \"%s\" (closes after %u s without use)\n", AP_NAME, timeoutS);
  wm.setConfigPortalTimeout(timeoutS);
  wm.startConfigPortal(AP_NAME);
  state = NET_SETUP;
  since = millis();
}

static void connectSaved() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin();                     // network saved by the setup hotspot
  state = NET_CONNECTING;
  since = millis();
}

void netBegin() {
  WiFi.mode(WIFI_STA);
  wm.setConfigPortalBlocking(false);   // the display keeps running while the hotspot is open
  wm.setTitle("Wolkenpost");
  wm.setHostname(HOSTNAME);
  wm.setDarkMode(true);
  wm.setShowInfoUpdate(false);         // no firmware upload through the hotspot
  const char* menu[] = { "wifi", "exit" };
  wm.setMenu(menu, 2);
  configTzTime(TZ_INFO, NTP_1, NTP_2); // time syncs on its own once online

  if (wm.getWiFiIsSaved()) {
    Serial.println("[net] connecting to the saved network");
    connectSaved();
  } else {
    Serial.println("[net] no network saved yet");
    startSetup(0);                     // first start: hotspot stays open until set up
  }
}

void netUpdate(uint32_t now) {
  switch (state) {
    case NET_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        state = NET_ONLINE;
        configTzTime(TZ_INFO, NTP_1, NTP_2);   // (re)start SNTP now that the network is up
        Serial.printf("[net] online: %s, %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
      } else if (now - since > WIFI_PORTAL_AFTER_MS) {
        startSetup(WIFI_PORTAL_OPEN_S);      // network gone or changed: let the recipient pick a new one
      }
      break;
    case NET_ONLINE:
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[net] connection lost, reconnecting");
        state = NET_CONNECTING;
        since = now;
      }
      break;
    case NET_SETUP:
      if (wm.process()) {                    // a network was entered and works
        state = NET_ONLINE;
        configTzTime(TZ_INFO, NTP_1, NTP_2);
        Serial.printf("[net] set up and online: %s\n", WiFi.localIP().toString().c_str());
      } else if (!wm.getConfigPortalActive()) {
        Serial.println("[net] hotspot closed, trying the saved network again");
        connectSaved();
      }
      break;
  }
}

NetState netState()       { return state; }
bool     netOnline()      { return state == NET_ONLINE; }
bool     netSetupActive() { return state == NET_SETUP; }
int8_t   netRssi()        { return WiFi.RSSI(); }
String   netIp()          { return WiFi.localIP().toString(); }

void netOpenSetup() {
  if (state != NET_SETUP) startSetup(WIFI_PORTAL_OPEN_S);
}

void netForget() {
  Serial.println("[net] erasing the saved network, restarting");
  wm.resetSettings();
  delay(200);
  ESP.restart();
}

bool timeValid() { return time(nullptr) > 1735689600; }   // after 1 Jan 2025

bool localNow(struct tm& t) {
  if (!timeValid()) return false;
  time_t now = time(nullptr);
  localtime_r(&now, &t);
  return true;
}

void setClock(time_t t) {
  struct timeval tv = { t, 0 };
  settimeofday(&tv, nullptr);
}
