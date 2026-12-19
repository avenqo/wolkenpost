// Wolkenpost – firmware updates: check GitHub Releases, install on request, browser upload, rollback.
//
// The cloud only looks for updates on its own; it installs one only when someone presses the button in the
// web interface (or types "update install"). Every image must carry a signature made with the private key
// that belongs to ota_key.h, whether it comes from GitHub or from the browser. A new image has to get online
// within OTA_CONFIRM_MS; if it does not, or if it restarts before that, the previous version boots again.
#pragma once
#include "config.h"

enum OtaPhase : uint8_t { OTA_IDLE, OTA_CHECKING, OTA_DOWNLOADING, OTA_UPLOADING, OTA_RESTARTING, OTA_FAILED };

struct OtaStatus {
  char     latest[16] = "";     // newest release on GitHub ("" = no check yet or no release)
  char     notes[320] = "";     // release notes, shortened
  char     page[160] = "";      // release page on GitHub
  bool     available = false;   // latest is newer than FW_VERSION and has a .bin
  time_t   checkedAt = 0;       // last successful check (epoch), 0 = never
  char     checkError[64] = ""; // last check failed: why
  OtaPhase phase = OTA_IDLE;
  uint8_t  percent = 0;
  char     message[96] = "";    // result of the last install or upload
};

void      otaBegin();               // rollback state and signature check; call early in setup()
void      otaUpdate(uint32_t now);  // main loop: confirms a new image, restarts after an install
void      otaFetchTask(uint32_t now); // from the fetch task: scheduled check and requested install
void      otaCheckNow();
bool      otaInstallNow();          // false: nothing to install or busy
OtaStatus otaStatus();              // a copy, safe from any task
bool      otaAvailable();
int8_t    otaProgress();            // 0..100 while downloading or uploading, -1 otherwise
void      otaPrint();

// Browser upload, called by the web server in the main loop. size = whole file including the signature.
bool otaUploadBegin(size_t size);
bool otaUploadWrite(const uint8_t* data, size_t len);
bool otaUploadEnd();                // true: verified, restart follows
void otaUploadAbort();

// The main loop sends a frame only while this succeeds (no flash write of a download running at that moment).
bool otaTryLockLeds();
void otaUnlockLeds();

int  otaCompareVersions(const char* a, const char* b);   // <0, 0, >0 like strcmp; accepts a leading "v"
