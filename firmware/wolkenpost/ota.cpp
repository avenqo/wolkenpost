#include "ota.h"
#include "ota_key.h"
#include "net.h"
#include "fetch.h"
#include <Update.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <esp_ota_ops.h>

#ifndef UPDATE_SIGN
#error "build_opt.h with -DUPDATE_SIGN must be next to wolkenpost.ino (signature check for updates)"
#endif

// The core checks a fresh image right at boot unless the sketch says it will do that itself.
// We confirm only once the new image is online (otaUpdate), so a broken build rolls back on its own.
extern "C" bool verifyRollbackLater() { return true; }

static SemaphoreHandle_t lock;
static OtaStatus st;                           // guarded by lock
static char      assetUrl[300] = "";           // guarded by lock
static uint32_t  assetSize = 0;
static volatile bool busy = false;             // one install or upload at a time
static volatile bool wantCheck = false, wantInstall = false;
static bool      pendingVerify = false;
static volatile uint32_t restartAt = 0;
static UpdaterECDSAVerifier* verifier = nullptr;

// Flash writes stop the caches of both CPU cores, so the RMT interrupt that feeds the LED data stalls and the
// LEDs read garbage (random pixels flash). The download in the fetch task therefore writes only while no frame is
// being sent; the main loop skips a frame while a sector is written. Uploads run in the main loop itself.
static SemaphoreHandle_t flashLock;

bool otaTryLockLeds() { return xSemaphoreTake(flashLock, 0) == pdTRUE; }
void otaUnlockLeds()  { xSemaphoreGive(flashLock); }

struct FlashGuard {
  FlashGuard()  { xSemaphoreTake(flashLock, portMAX_DELAY); }
  ~FlashGuard() { xSemaphoreGive(flashLock); }
};

struct Locked {
  Locked()  { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Locked() { xSemaphoreGive(lock); }
};

static void setPhase(OtaPhase p, const char* msg = nullptr, uint8_t pct = 0) {
  Locked l;
  st.phase = p;
  st.percent = pct;
  if (msg) strlcpy(st.message, msg, sizeof st.message);
}

static bool claim() {
  bool ok = false;
  Locked l;
  if (!busy && !restartAt) { busy = true; ok = true; }
  return ok;
}

int otaCompareVersions(const char* a, const char* b) {
  int va[3] = {0, 0, 0}, vb[3] = {0, 0, 0};
  if (*a == 'v' || *a == 'V') a++;
  if (*b == 'v' || *b == 'V') b++;
  sscanf(a, "%d.%d.%d", &va[0], &va[1], &va[2]);
  sscanf(b, "%d.%d.%d", &vb[0], &vb[1], &vb[2]);
  for (uint8_t i = 0; i < 3; i++) if (va[i] != vb[i]) return va[i] < vb[i] ? -1 : 1;
  return 0;
}

void otaBegin() {
  lock = xSemaphoreCreateMutex();
  flashLock = xSemaphoreCreateMutex();
  verifier = new UpdaterECDSAVerifier((const uint8_t*)OTA_PUBLIC_KEY, OTA_PUBLIC_KEY_LEN, HASH_SHA256);
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t s;
  if (esp_ota_get_state_partition(running, &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) {
    pendingVerify = true;
    Serial.printf("[ota] new firmware " FW_VERSION " on %s, not confirmed yet: it must get online within %lu min\n",
                  running->label, (unsigned long)(OTA_CONFIRM_MS / 60000));
  } else {
    Serial.printf("[ota] running from %s\n", running ? running->label : "?");
  }
}

void otaUpdate(uint32_t now) {
  if (pendingVerify) {
    if (netOnline() && timeValid()) {            // Wi-Fi works and the internet answers (NTP): keep this version
      esp_ota_mark_app_valid_cancel_rollback();
      pendingVerify = false;
      Serial.println("[ota] new firmware confirmed");
    } else if (now > OTA_CONFIRM_MS) {
      Serial.println("[ota] new firmware did not get online, going back to the previous version");
      delay(100);
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
  }
  if (restartAt && (int32_t)(now - restartAt) >= 0) {
    Serial.println("[ota] restarting into the new firmware");
    delay(100);
    ESP.restart();
  }
}

// ---------- check ----------

static bool check() {
  OtaPhase before;
  { Locked l; before = st.phase; }
  setPhase(OTA_CHECKING);
  JsonDocument filter;
  filter["tag_name"] = true;
  filter["body"] = true;
  filter["html_url"] = true;
  filter["assets"][0]["name"] = true;
  filter["assets"][0]["browser_download_url"] = true;
  filter["assets"][0]["size"] = true;
  JsonDocument doc;
  int code = httpGetJson(OTA_RELEASES_URL, doc, &filter);
  Locked l;
  st.phase = before == OTA_FAILED ? OTA_FAILED : OTA_IDLE;   // keep showing why the last install failed
  if (code == 404) {                             // the repository has no release yet
    st.latest[0] = 0; st.notes[0] = 0; st.page[0] = 0; st.available = false;
    st.checkError[0] = 0;
    st.checkedAt = time(nullptr);
    Serial.println("[ota] no release on GitHub yet");
    return true;
  }
  if (code != 200) {
    snprintf(st.checkError, sizeof st.checkError, "GitHub nicht erreichbar (%d)", code);
    Serial.printf("[ota] check failed: %d\n", code);
    return false;
  }
  strlcpy(st.latest, doc["tag_name"] | "", sizeof st.latest);
  strlcpy(st.notes, doc["body"] | "", sizeof st.notes);
  strlcpy(st.page, doc["html_url"] | "", sizeof st.page);
  assetUrl[0] = 0; assetSize = 0;
  for (JsonObject a : doc["assets"].as<JsonArray>()) {
    const char* n = a["name"] | "";
    size_t len = strlen(n);
    if (len > 4 && !strcasecmp(n + len - 4, ".bin")) {
      strlcpy(assetUrl, a["browser_download_url"] | "", sizeof assetUrl);
      assetSize = a["size"] | 0;
      break;
    }
  }
  st.available = st.latest[0] && otaCompareVersions(st.latest, FW_VERSION) > 0 && assetUrl[0] && assetSize;
  st.checkError[0] = 0;
  st.checkedAt = time(nullptr);
  Serial.printf("[ota] latest release %s%s, running " FW_VERSION "%s\n", st.latest[0] ? st.latest : "-",
                assetUrl[0] ? "" : " (no .bin attached)", st.available ? " → update available" : "");
  return true;
}

// ---------- install from GitHub ----------

static uint8_t buf[4096];

static bool install() {
  char url[sizeof assetUrl], version[16];
  uint32_t size;
  { Locked l; strlcpy(url, assetUrl, sizeof url); size = assetSize; strlcpy(version, st.latest, sizeof version); }
  if (!url[0] || !size) { setPhase(OTA_FAILED, "Keine Firmware-Datei im Release"); return false; }
  Serial.printf("[ota] downloading %s (%lu bytes)\n", url, (unsigned long)size);
  setPhase(OTA_DOWNLOADING, "Lade herunter …", 0);

  WiFiClientSecure client;
  fetchSetupTls(client);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);   // github.com redirects to its download host
  http.setTimeout(15000);
  http.setConnectTimeout(10000);
  http.setUserAgent("Wolkenpost/" FW_VERSION);
  char msg[96];
  if (!http.begin(client, url)) { setPhase(OTA_FAILED, "Download-Adresse ungültig"); return false; }
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    snprintf(msg, sizeof msg, "Download fehlgeschlagen (%d)", code);
    setPhase(OTA_FAILED, msg);
    http.end();
    return false;
  }
  int len = http.getSize();
  if (len > 0 && (uint32_t)len != size) size = len;

  Update.installSignature(verifier);
  if (!Update.begin(size)) {
    snprintf(msg, sizeof msg, "Update nicht möglich: %s", Update.errorString());
    setPhase(OTA_FAILED, msg);
    http.end();
    return false;
  }
  NetworkClient* s = http.getStreamPtr();
  uint32_t done = 0, lastData = millis();
  while (done < size) {
    size_t avail = s->available();
    if (!avail) {
      if (!s->connected() || millis() - lastData > 15000) break;
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }
    size_t n = s->readBytes(buf, min(avail, sizeof buf));
    if (!n) continue;
    size_t w;
    { FlashGuard g; w = Update.write(buf, n); }
    if (w != n) break;
    done += n;
    lastData = millis();
    setPhase(OTA_DOWNLOADING, nullptr, done * 100 / size);
  }
  http.end();
  bool ended;
  { FlashGuard g; ended = done == size && Update.end(); }
  if (!ended) {
    { FlashGuard g; if (Update.isRunning()) Update.abort(); }
    if (done != size) snprintf(msg, sizeof msg, "Download abgebrochen (%lu von %lu Bytes)", (unsigned long)done, (unsigned long)size);
    else snprintf(msg, sizeof msg, "Abgelehnt: %s", Update.errorString());
    Serial.printf("[ota] %s\n", msg);
    setPhase(OTA_FAILED, msg);
    return false;
  }
  snprintf(msg, sizeof msg, "Version %s installiert, Neustart …", version);
  Serial.printf("[ota] %s\n", msg);
  setPhase(OTA_RESTARTING, msg, 100);
  return true;
}

void otaFetchTask(uint32_t now) {
  static uint32_t next = 0;
  static bool first = true;
  if (first) { next = now + OTA_FIRST_CHECK_MS; first = false; }
  if (wantInstall) {
    wantInstall = false;
    bool ok = install();
    { Locked l; busy = false; if (ok) restartAt = millis() + 3000; }   // let the web page show the result
    return;
  }
  if (wantCheck || (int32_t)(now - next) >= 0) {
    wantCheck = false;
    bool ok = check();
    next = millis() + (ok ? OTA_CHECK_MS + esp_random() % 3600000UL : OTA_RETRY_MS);
  }
}

void otaCheckNow() { wantCheck = true; }

bool otaInstallNow() {
  { Locked l; if (!st.available) return false; }
  if (!claim()) return false;
  setPhase(OTA_DOWNLOADING, "Wartet auf den Download …", 0);
  wantInstall = true;
  return true;
}

OtaStatus otaStatus() { Locked l; return st; }
bool otaAvailable() { Locked l; return st.available; }

int8_t otaProgress() {
  Locked l;
  return (st.phase == OTA_DOWNLOADING || st.phase == OTA_UPLOADING || st.phase == OTA_RESTARTING) ? st.percent : -1;
}

void otaPrint() {
  OtaStatus s = otaStatus();
  char when[24] = "never";
  if (s.checkedAt) { struct tm t; localtime_r(&s.checkedAt, &t); strftime(when, sizeof when, "%Y-%m-%d %H:%M", &t); }
  Serial.printf("[ota] running " FW_VERSION " | latest on GitHub %s | checked %s%s%s | %s\n",
                s.latest[0] ? s.latest : "-", when, s.checkError[0] ? " | " : "", s.checkError,
                s.available ? "update available ('update install')" : "up to date");
  if (s.message[0]) Serial.printf("[ota] last result: %s\n", s.message);
}

// ---------- browser upload (main loop) ----------

static uint32_t upSize = 0, upDone = 0;
static bool upOk = false;

bool otaUploadBegin(size_t size) {
  upOk = false;
  if (!claim()) { setPhase(OTA_FAILED, "Es läuft schon ein Update"); return false; }
  upSize = size; upDone = 0;
  Update.installSignature(verifier);
  if (!size || !Update.begin(size)) {
    char msg[96];
    snprintf(msg, sizeof msg, size ? "Update nicht möglich: %s" : "Dateigröße fehlt", Update.errorString());
    setPhase(OTA_FAILED, msg);
    Locked l; busy = false;
    return false;
  }
  Serial.printf("[ota] upload of %lu bytes started\n", (unsigned long)size);
  setPhase(OTA_UPLOADING, "Wird hochgeladen …", 0);
  upOk = true;
  return true;
}

bool otaUploadWrite(const uint8_t* data, size_t len) {
  if (!upOk) return false;
  if (Update.write((uint8_t*)data, len) != len) {
    char msg[96];
    snprintf(msg, sizeof msg, "Schreiben fehlgeschlagen: %s", Update.errorString());
    Update.abort();
    setPhase(OTA_FAILED, msg);
    upOk = false;
    Locked l; busy = false;
    return false;
  }
  upDone += len;
  setPhase(OTA_UPLOADING, nullptr, upSize ? upDone * 100 / upSize : 0);
  return true;
}

bool otaUploadEnd() {
  if (!upOk) return false;
  upOk = false;
  char msg[96];
  bool ok = upDone == upSize && Update.end();
  if (!ok) {
    if (Update.isRunning()) Update.abort();
    if (upDone != upSize) snprintf(msg, sizeof msg, "Datei unvollständig (%lu von %lu Bytes)", (unsigned long)upDone, (unsigned long)upSize);
    else snprintf(msg, sizeof msg, "Abgelehnt: %s", Update.errorString());
    setPhase(OTA_FAILED, msg);
  } else {
    strlcpy(msg, "Datei installiert, Neustart …", sizeof msg);
    setPhase(OTA_RESTARTING, msg, 100);
  }
  Serial.printf("[ota] upload: %s\n", msg);
  Locked l;
  busy = false;
  if (ok) restartAt = millis() + 3000;
  return ok;
}

void otaUploadAbort() {
  if (!upOk) return;
  upOk = false;
  Update.abort();
  setPhase(OTA_FAILED, "Hochladen abgebrochen");
  Locked l; busy = false;
}
