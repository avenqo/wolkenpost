// Wolkenpost – web interface in the home network: http://wolkenpost.local (or the IP from the info page).
// Location and regional key, firmware update from GitHub, upload of a signed .bin.
// Runs in the main loop while the cloud is online; it steps aside while the Wi-Fi setup hotspot is open,
// because that one uses port 80 too.
#pragma once
#include "config.h"

void webUpdate(uint32_t now);   // starts, serves and stops the server; call every loop
void webStop();                 // before the setup hotspot opens
bool uiEnglish();               // language of the web interface and the display texts (NINA warnings stay German)
