// Wolkenpost – Wi-Fi with setup hotspot, and time from NTP.
#pragma once
#include "config.h"
#include <time.h>

enum NetState : uint8_t { NET_CONNECTING, NET_ONLINE, NET_SETUP };

void     netBegin();
void     netUpdate(uint32_t now);
NetState netState();
bool     netOnline();
bool     netSetupActive();          // hotspot "Wolke-Setup" is open
void     netOpenSetup();            // open the hotspot now (serial "wifi")
void     netForget();               // erase the saved network and restart (serial "wifireset")
int8_t   netRssi();
String   netIp();

bool     timeValid();               // false until NTP answered once since power-on
bool     localNow(struct tm& t);    // false while the time is unknown
void     setClock(time_t t);        // for tests: set the clock by hand
