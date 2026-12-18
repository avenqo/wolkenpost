#include "warnings.h"
#include "fetch.h"
#include "place.h"
#include "net.h"
#include <utility>

static Warnings    data;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t    testUntil = 0;

static uint32_t hashOf(const char* s) {          // FNV-1a
  uint32_t h = 2166136261u;
  while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; }
  return h ? h : 1;
}

static uint8_t levelOf(const char* severity, bool mowas) {
  if (!severity) return mowas ? 2 : 1;
  if (!strcmp(severity, "Extreme"))  return 4;
  if (!strcmp(severity, "Severe"))   return 3;
  if (!strcmp(severity, "Moderate")) return 2;
  if (!strcmp(severity, "Minor"))    return 1;
  return mowas ? 2 : 1;                           // "Unknown": civil protection is never just an icon
}

// ISO 8601 with offset ("2026-12-18T16:00:00+01:00") → Unix time; 0 if it does not parse
static time_t parseIso(const char* s) {
  int y, mo, d, h, mi, sec = 0, oh = 0, om = 0;
  char sign = '+';
  if (!s || sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &sec) < 5) return 0;
  const char* tz = s + 19;
  if (strlen(s) >= 25 && (*tz == '+' || *tz == '-')) { sign = *tz; sscanf(tz + 1, "%d:%d", &oh, &om); }
  // days from civil (Howard Hinnant)
  y -= mo <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long days = era * 146097L + (long)doe - 719468L;
  long off = (oh * 60L + om) * 60L * (sign == '-' ? -1 : 1);
  return (time_t)(days * 86400L + h * 3600L + mi * 60L + sec - off);
}

// Copy a headline for the display: drop "Amtliche ", map typographic punctuation to ASCII.
static void cleanText(char* out, size_t size, const char* in) {
  if (!in) in = "Warnung";
  if (!strncmp(in, "Amtliche ", 9)) in += 9;
  size_t o = 0;
  while (*in && o + 1 < size) {
    const uint8_t* u = (const uint8_t*)in;
    const char* rep = nullptr; int skip = 0;
    if (u[0] == 0xE2 && u[1] == 0x80) {           // U+2010..U+203F
      skip = 3;
      switch (u[2]) {
        case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: rep = "-"; break;
        case 0x98: case 0x99: case 0x9A: rep = "'"; break;
        case 0x9C: case 0x9D: case 0x9E: rep = "\""; break;
        case 0xA6: rep = "..."; break;
        default: skip = 0;
      }
    } else if (u[0] == 0xC2 && u[1] == 0xA0) { rep = " "; skip = 2; }   // no-break space
    else if (u[0] == '\n' || u[0] == '\r' || u[0] == '\t') { rep = " "; skip = 1; }
    if (skip) {
      while (*rep && o + 1 < size) out[o++] = *rep++;
      in += skip;
      continue;
    }
    // copy one whole UTF-8 sequence or nothing
    int len = u[0] < 0x80 ? 1 : u[0] >= 0xF0 ? 4 : u[0] >= 0xE0 ? 3 : 2;
    if (o + len >= size) break;
    for (int i = 0; i < len && *in; i++) out[o++] = *in++;
  }
  out[o] = 0;
}

static bool sourceWanted(const char* id) {
  const char* s = WARN_SOURCES;
  while (*s) {
    const char* e = strchr(s, ',');
    size_t n = e ? (size_t)(e - s) : strlen(s);
    if (n && !strncmp(id, s, n)) return true;
    if (!e) break;
    s = e + 1;
  }
  return false;
}

bool warningsFetch() {
  char url[80];
  snprintf(url, sizeof url, "https://warnung.bund.de/api31/dashboard/%.5s0000000.json", place().ars);
  JsonDocument filter;
  filter[0]["id"] = true;
  filter[0]["payload"]["data"]["headline"] = true;
  filter[0]["payload"]["data"]["severity"] = true;
  filter[0]["payload"]["data"]["msgType"] = true;
  filter[0]["i18nTitle"]["de"] = true;
  filter[0]["onset"] = true;
  filter[0]["expires"] = true;
  filter[0]["sent"] = true;
  JsonDocument doc;
  int code = httpGetJson(url, doc, &filter);
  if (code != 200) {
    Serial.printf("[warn] request failed: %d\n", code);
    return false;
  }
  Warnings w;
  time_t now = time(nullptr);
  for (JsonObject item : doc.as<JsonArray>()) {
    const char* id = item["id"] | "";
    if (!sourceWanted(id)) continue;
    JsonObject d = item["payload"]["data"];
    if (!strcmp(d["msgType"] | "", "Cancel")) continue;
    time_t onset = parseIso(item["onset"] | (const char*)nullptr);
    time_t expires = parseIso(item["expires"] | (const char*)nullptr);
    if (onset && onset > now) continue;          // announced for later: shows once it starts
    if (expires && expires < now) continue;
    time_t sent = parseIso(item["sent"] | (const char*)nullptr);
    if (!expires && sent && now - sent > (time_t)WARN_NO_EXPIRY_S) continue;   // no expiry: drop a day after sending
    bool mowas = !strncmp(id, "mow.", 4);
    Warning x;
    x.key = hashOf(id);
    x.level = levelOf(d["severity"] | (const char*)nullptr, mowas);
    strlcpy(x.source, mowas ? "BBK" : "DWD", sizeof x.source);
    const char* head = item["i18nTitle"]["de"] | (const char*)nullptr;
    if (!head) head = d["headline"] | (const char*)nullptr;
    cleanText(x.text, sizeof x.text, head);
    // DWD lists the same warning more than once (e.g. Alert and Update with different ids): show it once
    bool dup = false;
    for (uint8_t i = 0; i < w.n && !dup; i++)
      if (!strcmp(w.w[i].text, x.text)) {
        dup = true;
        if (x.level > w.w[i].level) w.w[i].level = x.level;
      }
    if (dup) continue;
    // keep the most severe ones if there are more than WARN_MAX
    if (w.n < WARN_MAX) { w.w[w.n++] = x; continue; }
    uint8_t lo = 0;
    for (uint8_t i = 1; i < w.n; i++) if (w.w[i].level < w.w[lo].level) lo = i;
    if (x.level > w.w[lo].level) w.w[lo] = x;
  }
  // most severe first
  for (uint8_t i = 1; i < w.n; i++)
    for (uint8_t j = i; j > 0 && w.w[j].level > w.w[j - 1].level; j--) std::swap(w.w[j], w.w[j - 1]);
  w.fetchedAt = millis() ? millis() : 1;

  portENTER_CRITICAL(&mux);
  bool testing = testUntil && (int32_t)(testUntil - millis()) > 0;
  if (!testing) { testUntil = 0; data = w; }
  portEXIT_CRITICAL(&mux);
  Serial.printf("[warn] %u warning(s) of %u entries%s\n", w.n, doc.as<JsonArray>().size(), testing ? " (test active, kept)" : "");
  for (uint8_t i = 0; i < w.n; i++) Serial.printf("[warn]   %u %s %s\n", w.w[i].level, w.w[i].source, w.w[i].text);
  return true;
}

bool warningsGet(Warnings& w) {
  portENTER_CRITICAL(&mux);
  w = data;
  portEXIT_CRITICAL(&mux);
  bool fresh = w.fetchedAt && millis() - w.fetchedAt < (w.test ? 30UL * 60 * 1000 + 1000 : WARN_STALE_MS);
  if (!fresh) w.n = 0;
  return fresh;
}

uint8_t warningsMaxLevel() {
  Warnings w;
  warningsGet(w);
  return w.n ? w.w[0].level : 0;
}

void warningsTest(uint8_t level, const char* text) {
  Warning x;
  x.level = constrain(level, 1, 4);
  strlcpy(x.source, "TEST", sizeof x.source);
  cleanText(x.text, sizeof x.text, text && *text ? text : "Amtliche WARNUNG vor STURMB\xC3\x96" "EN");
  x.key = hashOf(x.text) ^ millis();
  portENTER_CRITICAL(&mux);
  if (!data.test) data.n = 0;
  if (data.n < WARN_MAX) data.w[data.n++] = x;
  for (uint8_t i = 1; i < data.n; i++)
    for (uint8_t j = i; j > 0 && data.w[j].level > data.w[j - 1].level; j--) std::swap(data.w[j], data.w[j - 1]);
  data.test = true;
  data.fetchedAt = millis() ? millis() : 1;
  testUntil = millis() + 30UL * 60 * 1000;
  portEXIT_CRITICAL(&mux);
}

void warningsTestOff() {
  portENTER_CRITICAL(&mux);
  testUntil = 0;
  data = Warnings();
  portEXIT_CRITICAL(&mux);
  fetchWarningsNow();
}

void warningsPrint() {
  Warnings w;
  bool fresh = warningsGet(w);
  if (!w.fetchedAt && !fresh) { Serial.println("[warn] none fetched yet"); return; }
  Serial.printf("[warn] %u active%s%s\n", w.n, w.test ? " (TEST)" : "", fresh ? "" : " (stale)");
  for (uint8_t i = 0; i < w.n; i++) Serial.printf("[warn]   level %u %s: %s\n", w.w[i].level, w.w[i].source, w.w[i].text);
}
