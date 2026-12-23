#include "telegram.h"
#include "fetch.h"
#include "net.h"
#include "web.h"
#include "display.h"
#include <Preferences.h>
#include <freertos/semphr.h>

// ---------- state; the mutex guards everything below (fetch task, display loop and web server use it) ----------
static SemaphoreHandle_t mtx;
static char     token[64] = "";
static int64_t  chats[TG_MAX_CHATS];
static uint8_t  nChats = 0;
static char     names[TG_MAX_CHATS][TG_NAME_LEN];   // prefix per allowed chat (flash key "names", same order)
static bool     namesSet = false;                   // "names" was saved at least once
static TgMsg    msgs[TG_MAX_MSGS];
static uint8_t  nMsgs = 0;
static TgStatus st = {};
static int64_t  offset = 0;                       // next update_id to ask for (kept in flash)

struct Lock { Lock() { xSemaphoreTake(mtx, portMAX_DELAY); } ~Lock() { xSemaphoreGive(mtx); } };

// Outgoing replies, sent by the fetch task as soon as possible (not only every 10 minutes)
struct Out { int64_t chat; uint8_t tries; char text[960]; };
static Out      outQ[6];
static uint8_t  nOut = 0;
static uint32_t nextSend = 0;

static volatile bool wantPoll = false, wantMe = false;

static const char* tr(const char* de, const char* en) { return uiEnglish() ? en : de; }

static void queueReply(int64_t chat, const char* text) {   // caller holds the lock
  if (nOut >= sizeof outQ / sizeof outQ[0]) { Serial.println("[tg] reply queue full, reply dropped"); return; }
  Out& o = outQ[nOut++];
  o.chat = chat; o.tries = 0;
  strlcpy(o.text, text, sizeof o.text);
}

// ---------- flash ----------
static void saveMsgs() {                           // caller holds the lock (flash writes are short)
  Preferences p;
  if (!p.begin("tg", false)) return;
  if (nMsgs) p.putBytes("msgs", msgs, nMsgs * sizeof msgs[0]);
  else p.remove("msgs");
  p.end();
}

static void saveOffset() {
  Preferences p;
  if (p.begin("tg", false)) { p.putLong64("off", offset); p.end(); }
}

void tgBegin() {
  mtx = xSemaphoreCreateMutex();
  Preferences p;
  if (!p.begin("tg", true)) { Serial.println("[tg] no bot token"); return; }   // fails when nothing was ever saved
  String t = p.getString("token", "");
  strlcpy(token, t.c_str(), sizeof token);
  size_t len = p.getBytes("chats", chats, sizeof chats);
  nChats = len / sizeof chats[0];
  len = p.getBytesLength("names");                  // missing before 0.2.12: then the sender's first name is shown
  if (len == sizeof names) namesSet = p.getBytes("names", names, sizeof names) == sizeof names;
  len = p.getBytesLength("msgs");
  if (len && len % sizeof msgs[0] == 0 && len <= sizeof msgs) nMsgs = p.getBytes("msgs", msgs, len) / sizeof msgs[0];
  offset = p.getLong64("off", 0);
  p.end();
  st.hasToken = token[0];
  Serial.printf("[tg] %s, %u allowed chats, %u messages stored\n", token[0] ? "bot token set" : "no bot token", nChats, nMsgs);
}

// ---------- messages ----------
static uint8_t freeNum() {
  for (uint8_t n = 1; n < 100; n++) {
    bool used = false;
    for (uint8_t i = 0; i < nMsgs; i++) used |= msgs[i].num == n;
    if (!used) return n;
  }
  return 0;
}

static int8_t findNum(uint8_t num) {
  for (uint8_t i = 0; i < nMsgs; i++) if (msgs[i].num == num) return i;
  return -1;
}

static void removeAt(uint8_t i) {
  memmove(&msgs[i], &msgs[i + 1], (nMsgs - i - 1) * sizeof msgs[0]);
  nMsgs--;
}

uint8_t tgMessages(TgMsg* out) {
  if (!mtx) return 0;
  Lock l;
  memcpy(out, msgs, nMsgs * sizeof msgs[0]);
  return nMsgs;
}

bool tgAck(uint8_t num) {
  Lock l;
  int8_t i = findNum(num);
  if (i < 0 || msgs[i].type != TG_DIRECT) return false;
  struct tm t;
  char hm[8] = "";
  if (localNow(t)) strftime(hm, sizeof hm, "%H:%M", &t);
  char buf[200];
  snprintf(buf, sizeof buf, tr("\xE2\x9C\x85 Gelesen um %s: \xE2\x80\x9E%s\xE2\x80\x9C", "\xE2\x9C\x85 Read at %s: \xE2\x80\x9C%s\xE2\x80\x9D"),
           hm, msgs[i].text);
  queueReply(msgs[i].chat, buf);
  Serial.printf("[tg] message %u read\n", num);
  removeAt(i);
  saveMsgs();
  return true;
}

bool tgDelete(uint8_t num) {
  Lock l;
  int8_t i = findNum(num);
  if (i < 0) return false;
  removeAt(i);
  saveMsgs();
  return true;
}

// ---------- dates ----------
struct When { int d = 0, m = 0, y = 0, hh = 0, mm = 0; bool hasYear = false, hasTime = false; };

// "24.12." "24.12" "24.12.2026" "24.12.26", optionally followed by " 18:00" (or " 18:00 Uhr"); returns the rest
static const char* parseWhen(const char* p, When& w) {
  while (*p == ' ') p++;
  char* e;
  long d = strtol(p, &e, 10);
  if (e == p || *e != '.' || !isdigit((uint8_t)e[1])) return nullptr;
  p = e + 1;
  long m = strtol(p, &e, 10);
  p = e;
  w = When();
  if (*p == '.') {
    p++;
    if (isdigit((uint8_t)*p)) {
      long y = strtol(p, &e, 10);
      if (e - p != 2 && e - p != 4) return nullptr;
      w.y = y < 100 ? 2000 + y : y;
      w.hasYear = true;
      p = e;
    }
  }
  if (d < 1 || d > 31 || m < 1 || m > 12) return nullptr;
  w.d = d; w.m = m;
  const char* q = p;
  while (*q == ' ') q++;
  if (isdigit((uint8_t)*q)) {
    long hh = strtol(q, &e, 10);
    if (*e == ':' && isdigit((uint8_t)e[1])) {
      long mm = strtol(e + 1, &e, 10);
      if (hh > 23 || mm > 59) return nullptr;
      w.hh = hh; w.mm = mm; w.hasTime = true;
      p = e;
      if (!strncasecmp(p, " Uhr", 4)) p += 4;
    }
  }
  return p;
}

// Local time to epoch seconds; without a time the day starts at 0:00 (or ends at 23:59:59). 0 if the date does not exist.
static time_t toEpoch(const When& w, int year, bool endOfDay) {
  struct tm t = {};
  t.tm_year = year - 1900; t.tm_mon = w.m - 1; t.tm_mday = w.d;
  if (w.hasTime) { t.tm_hour = w.hh; t.tm_min = w.mm; }
  else if (endOfDay) { t.tm_hour = 23; t.tm_min = 59; t.tm_sec = 59; }
  t.tm_isdst = -1;
  time_t e = mktime(&t);
  return t.tm_mday == w.d ? e : 0;                 // 31.2. would roll over into March
}

static bool newYearsEve(time_t e) {
  struct tm t;
  localtime_r(&e, &t);
  return t.tm_mon == 11 && t.tm_mday == 31;
}

bool tgInNewYearShow(time_t e) {
  struct tm t;
  localtime_r(&e, &t);
  return (t.tm_mon == 11 && t.tm_mday == 31 && t.tm_hour == 23 && t.tm_min == 59) ||
         (t.tm_mon == 0 && t.tm_mday == 1 && t.tm_hour == 0 && t.tm_min < 10);
}

void tgCountdownParts(const TgMsg& m, char* event, size_t eventSize, char* greeting, size_t greetingSize) {
  const char* bar = strchr(m.text, '|');
  size_t n = bar ? (size_t)(bar - m.text) : strlen(m.text);
  if (n >= eventSize) n = eventSize - 1;
  memcpy(event, m.text, n);
  event[n] = 0;
  strlcpy(greeting, bar && bar[1] ? bar + 1 : event, greetingSize);
}

// When an unread direct message expires: 23:59:59 local time of that day. On New Year's Eve 00:59:59 of the
// next day instead, because the New Year show (23:59 to 00:10) holds messages back; afterwards they still run.
static time_t dayEnd(time_t e) {
  struct tm t;
  localtime_r(&e, &t);
  t.tm_hour = 23; t.tm_min = 59; t.tm_sec = 59; t.tm_isdst = -1;
  if (newYearsEve(e)) { t.tm_mday++; t.tm_hour = 0; }   // mktime normalises 32.12. to 1.1. of the next year
  return mktime(&t);
}

static void fmtWhen(time_t e, char* out, size_t size) {   // "24.12. 18:00"
  struct tm t;
  localtime_r(&e, &t);
  strftime(out, size, "%d.%m. %H:%M", &t);
}

static const char* skipSpaces(const char* p) { while (*p == ' ') p++; return p; }

// ---------- commands ----------
static const char* help(int64_t chat) {
  static char buf[960];
  snprintf(buf, sizeof buf, tr(
    "Wolkenpost \xE2\x80\x93 so geht's:\n"
    "\xE2\x80\xA2 Einfach Text schicken: l\xC3\xA4uft bis 23:59 immer wieder auf der Wolke, bis jemand auf den Ring tippt. Dann kommt hier \xE2\x80\x9EGelesen\xE2\x80\x9C.\n"
    "\xE2\x80\xA2 /zeitraum 24.12. 18:00 - 26.12. 22:00 Frohe Weihnachten!\n"
    "  zeigt den Text in diesem Zeitraum zwischen Uhrzeit und Wetter. Ohne Uhrzeit gilt der ganze Tag, ein Datum allein nur dieser Tag.\n"
    "\xE2\x80\xA2 /countdown 24.12. 18:00 Weihnachten | Frohe Weihnachten!\n"
    "  zeigt etwa st\xC3\xBCndlich \xE2\x80\x9EWeihnachten: noch 10 Tage\xE2\x80\x9C, zuletzt \xC3\xB6" "fter und die Sekunden. Bei null l\xC3\xA4uft der Gru\xC3\x9F mit Feuerwerk.\n"
    "\xE2\x80\xA2 /liste \xE2\x80\x93 alles Gespeicherte mit Nummer\n"
    "\xE2\x80\xA2 /loeschen 2 \xE2\x80\x93 Nummer 2 l\xC3\xB6schen (/loeschen alle)\n"
    "Die Wolke schaut alle 10 Minuten nach, Antworten kommen also mit Verz\xC3\xB6gerung. Emojis kann sie nicht anzeigen.\n"
    "Deine Chat-ID: %lld",
    "Wolkenpost \xE2\x80\x93 how it works:\n"
    "\xE2\x80\xA2 Just send text: it scrolls on the cloud again and again until 23:59 or until someone taps the ring. Then you get \xE2\x80\x9CRead\xE2\x80\x9D here.\n"
    "\xE2\x80\xA2 /period 24.12. 18:00 - 26.12. 22:00 Merry Christmas!\n"
    "  shows the text in this period between clock and weather. Without a time the whole day counts, a single date means only that day.\n"
    "\xE2\x80\xA2 /countdown 24.12. 18:00 Christmas | Merry Christmas!\n"
    "  shows \xE2\x80\x9C" "Christmas: 10 days to go\xE2\x80\x9D about once an hour, more often at the end, then the seconds. At zero the greeting runs with fireworks.\n"
    "\xE2\x80\xA2 /list \xE2\x80\x93 everything stored, with numbers\n"
    "\xE2\x80\xA2 /delete 2 \xE2\x80\x93 delete number 2 (/delete all)\n"
    "The cloud checks every 10 minutes, so replies come with a delay. It cannot show emojis.\n"
    "Your chat ID: %lld"), (long long)chat);
  return buf;
}

static bool room(int64_t chat, bool direct) {          // caller holds the lock
  uint8_t nDirect = 0;
  for (uint8_t i = 0; i < nMsgs; i++) nDirect += msgs[i].type == TG_DIRECT;
  if (nMsgs < TG_MAX_MSGS && (!direct || nDirect < TG_MAX_DIRECT)) return true;
  char buf[160];
  snprintf(buf, sizeof buf, tr("Der Speicher ist voll (%u Eintr\xC3\xA4ge, davon h\xC3\xB6" "chstens %u wartende Nachrichten). /liste zeigt, was drin ist, /loeschen macht Platz.",
                               "The memory is full (%u entries, at most %u of them waiting messages). /list shows what is stored, /delete makes room."),
           TG_MAX_MSGS, TG_MAX_DIRECT);
  queueReply(chat, buf);
  return false;
}

static TgMsg* add(int64_t chat, const char* from, TgType type, const char* text) {   // caller holds the lock
  TgMsg& m = msgs[nMsgs];
  m = TgMsg();
  m.chat = chat; m.type = type; m.num = freeNum();
  fontClean(from, m.from, sizeof m.from);
  fontClean(text, m.text, sizeof m.text);
  nMsgs++;
  return &m;
}

static void cmdDirect(int64_t chat, const char* from, const char* text) {
  char clean[sizeof TgMsg::text];
  fontClean(text, clean, sizeof clean);
  if (!clean[0]) {
    queueReply(chat, tr("Darin ist nichts, was die Wolke anzeigen kann (Emojis und Bilder gehen nicht).",
                        "There is nothing in it the cloud can show (emojis and pictures do not work)."));
    return;
  }
  if (!room(chat, true)) return;
  TgMsg* m = add(chat, from, TG_DIRECT, text);
  m->start = time(nullptr);
  m->end = dayEnd(m->start);
  saveMsgs();
  char buf[200];
  if (newYearsEve(m->start))
    snprintf(buf, sizeof buf, tr("\xF0\x9F\x93\xA8 Angekommen (Nr. %u). L\xC3\xA4uft bis 1:00 Uhr nachts immer wieder auf der Wolke, bis jemand auf den Ring tippt. Von 23:59 bis 0:10 hat das Silvester-Feuerwerk Vorrang.",
                                 "\xF0\x9F\x93\xA8 Delivered (no. %u). Scrolls on the cloud again and again until 1:00 at night or until someone taps the ring. From 23:59 to 0:10 the New Year show comes first."), m->num);
  else
    snprintf(buf, sizeof buf, tr("\xF0\x9F\x93\xA8 Angekommen (Nr. %u). L\xC3\xA4uft bis heute 23:59 immer wieder auf der Wolke, bis jemand auf den Ring tippt.",
                                 "\xF0\x9F\x93\xA8 Delivered (no. %u). Scrolls on the cloud again and again until 23:59 today or until someone taps the ring."), m->num);
  queueReply(chat, buf);
}

static void cmdPeriod(int64_t chat, const char* from, const char* args) {
  const char* fmt = tr("So geht's: /zeitraum 24.12. 18:00 - 26.12. 22:00 Frohe Weihnachten!",
                       "Like this: /period 24.12. 18:00 - 26.12. 22:00 Merry Christmas!");
  When a, b;
  const char* p = parseWhen(args, a);
  if (!p) return queueReply(chat, fmt);
  p = skipSpaces(p);
  bool two = false;
  if (*p == '-') { p++; two = true; }
  else if (!strncmp(p, "\xE2\x80\x93", 3)) { p += 3; two = true; }   // –
  else if (!strncasecmp(p, "bis ", 4)) { p += 4; two = true; }
  else if (!strncasecmp(p, "to ", 3)) { p += 3; two = true; }
  else if (!strncasecmp(p, "until ", 6)) { p += 6; two = true; }
  if (two) { p = parseWhen(p, b); if (!p) return queueReply(chat, fmt); }
  else { b = a; b.hasTime = false; }
  const char* text = skipSpaces(p);
  char clean[sizeof TgMsg::text];
  fontClean(text, clean, sizeof clean);
  if (!clean[0]) return queueReply(chat, fmt);

  struct tm now;
  if (!localNow(now)) return;
  time_t t = time(nullptr);
  int ya = a.hasYear ? a.y : now.tm_year + 1900;
  int yb = b.hasYear ? b.y : ya;
  time_t s = toEpoch(a, ya, false), e = toEpoch(b, yb, true);
  if (!b.hasYear && s && e && e <= s) e = toEpoch(b, ++yb, true);            // 30.12. - 2.1.
  if (!a.hasYear && !b.hasYear && e && e <= t) { s = toEpoch(a, ++ya, false); e = toEpoch(b, ++yb, true); }   // next year's
  if (!s || !e) return queueReply(chat, tr("Dieses Datum gibt es nicht.", "That date does not exist."));
  if (e <= s) return queueReply(chat, tr("Das Ende liegt vor dem Anfang.", "The end is before the start."));
  if (e <= t) return queueReply(chat, tr("Dieser Zeitraum ist schon vorbei.", "This period is already over."));
  if (!room(chat, false)) return;
  TgMsg* m = add(chat, from, TG_PERIOD, text);
  m->start = s; m->end = e;
  saveMsgs();
  char a1[16], a2[16], buf[260];
  fmtWhen(s, a1, sizeof a1); fmtWhen(e, a2, sizeof a2);
  snprintf(buf, sizeof buf, tr("\xF0\x9F\x97\x93 Nr. %u gespeichert: %s bis %s \xE2\x80\x9E%s\xE2\x80\x9C",
                               "\xF0\x9F\x97\x93 No. %u saved: %s to %s \xE2\x80\x9C%s\xE2\x80\x9D"), m->num, a1, a2, m->text);
  queueReply(chat, buf);
}

static void cmdCountdown(int64_t chat, const char* from, const char* args) {
  const char* fmt = tr("So geht's: /countdown 24.12. 18:00 Weihnachten | Frohe Weihnachten!",
                       "Like this: /countdown 24.12. 18:00 Christmas | Merry Christmas!");
  When a;
  const char* p = parseWhen(args, a);
  if (!p) return queueReply(chat, fmt);
  const char* text = skipSpaces(p);
  // "event | greeting": both cleaned for the fonts, stored as "event|greeting"
  char raw[sizeof TgMsg::text], clean[sizeof TgMsg::text], greet[sizeof TgMsg::text] = "";
  strlcpy(raw, text, sizeof raw);
  char* bar = strchr(raw, '|');
  if (bar) { *bar = 0; fontClean(bar + 1, greet, sizeof greet); }
  fontClean(raw, clean, sizeof clean);
  for (size_t n = strlen(clean); n && clean[n - 1] == ' '; ) clean[--n] = 0;
  for (size_t n = strlen(greet); n && greet[n - 1] == ' '; ) greet[--n] = 0;
  if (!clean[0]) return queueReply(chat, fmt);
  if (greet[0]) { strlcat(clean, "|", sizeof clean); strlcat(clean, greet, sizeof clean); }
  struct tm now;
  if (!localNow(now)) return;
  time_t t = time(nullptr);
  int y = a.hasYear ? a.y : now.tm_year + 1900;
  time_t e = toEpoch(a, y, false);
  if (!a.hasYear && e && e <= t) e = toEpoch(a, y + 1, false);
  if (!e) return queueReply(chat, tr("Dieses Datum gibt es nicht.", "That date does not exist."));
  if (e <= t) return queueReply(chat, tr("Dieser Zeitpunkt ist schon vorbei.", "That time has already passed."));
  if (!room(chat, false)) return;
  TgMsg* m = add(chat, from, TG_COUNTDOWN, text);
  m->start = t; m->end = e;
  saveMsgs();
  char a1[16], now1[64], buf[420];
  fmtWhen(e, a1, sizeof a1);
  tgCountdownText(*m, t, now1, sizeof now1);
  char ev[sizeof TgMsg::text], gr[sizeof TgMsg::text];
  tgCountdownParts(*m, ev, sizeof ev, gr, sizeof gr);
  if (tgInNewYearShow(e))
    snprintf(buf, sizeof buf, tr("\xE2\x8F\xB3 Nr. %u gespeichert: Countdown bis %s. Auf der Wolke steht jetzt: \xE2\x80\x9E%s\xE2\x80\x9C. Um Mitternacht kommt die eingebaute Silvester-Show.",
                                 "\xE2\x8F\xB3 No. %u saved: countdown to %s. The cloud now shows: \xE2\x80\x9C%s\xE2\x80\x9D. At midnight the built-in New Year show runs."), m->num, a1, now1);
  else
    snprintf(buf, sizeof buf, tr("\xE2\x8F\xB3 Nr. %u gespeichert: Countdown bis %s. Auf der Wolke steht jetzt: \xE2\x80\x9E%s\xE2\x80\x9C. Bei null: \xE2\x80\x9E%s\xE2\x80\x9C mit Feuerwerk.",
                                 "\xE2\x8F\xB3 No. %u saved: countdown to %s. The cloud now shows: \xE2\x80\x9C%s\xE2\x80\x9D. At zero: \xE2\x80\x9C%s\xE2\x80\x9D with fireworks."), m->num, a1, now1, gr);
  queueReply(chat, buf);
}

static void cmdList(int64_t chat) {
  char buf[700];
  if (!nMsgs) { queueReply(chat, tr("Nichts gespeichert.", "Nothing stored.")); return; }
  strlcpy(buf, tr("Gespeichert:", "Stored:"), sizeof buf);
  for (uint8_t i = 0; i < nMsgs; i++) {
    const TgMsg& m = msgs[i];
    char line[220], a1[16], a2[16];
    fmtWhen(m.start, a1, sizeof a1); fmtWhen(m.end, a2, sizeof a2);
    if (m.type == TG_DIRECT)
      snprintf(line, sizeof line, tr("\n%u \xC2\xB7 wartet (von %s): %s", "\n%u \xC2\xB7 waiting (from %s): %s"), m.num, m.from, m.text);
    else if (m.type == TG_PERIOD)
      snprintf(line, sizeof line, tr("\n%u \xC2\xB7 %s bis %s: %s", "\n%u \xC2\xB7 %s to %s: %s"), m.num, a1, a2, m.text);
    else
      snprintf(line, sizeof line, tr("\n%u \xC2\xB7 Countdown bis %s: %s", "\n%u \xC2\xB7 countdown to %s: %s"), m.num, a2, m.text);
    if (strlen(buf) + strlen(line) >= sizeof buf) break;
    strlcat(buf, line, sizeof buf);
  }
  queueReply(chat, buf);
}

static void cmdDelete(int64_t chat, const char* args) {
  args = skipSpaces(args);
  if (!strncasecmp(args, "alle", 4) || !strncasecmp(args, "all", 3)) {
    nMsgs = 0;
    saveMsgs();
    queueReply(chat, tr("Alles gel\xC3\xB6scht.", "Everything deleted."));
    return;
  }
  int n = atoi(args);
  int8_t i = n > 0 && n < 100 ? findNum(n) : -1;
  if (i < 0) { queueReply(chat, tr("Diese Nummer gibt es nicht. /liste zeigt die Nummern.", "There is no such number. /list shows the numbers.")); return; }
  removeAt(i);
  saveMsgs();
  char buf[60];
  snprintf(buf, sizeof buf, tr("Nr. %d gel\xC3\xB6scht.", "No. %d deleted."), n);
  queueReply(chat, buf);
}

static bool allowed(int64_t chat) {
  for (uint8_t i = 0; i < nChats; i++) if (chats[i] == chat) return true;
  return false;
}

static void handleMessage(JsonObjectConst m) {      // caller holds the lock
  int64_t chat = m["chat"]["id"] | (int64_t)0;
  const char* text = m["text"] | "";
  const char* from = m["from"]["first_name"] | "";
  if (!chat) return;
  char cmd[16] = "";
  const char* args = "";
  if (text[0] == '/') {                               // "/cmd@BotName args"
    size_t n = strcspn(text + 1, " @\n");
    strlcpy(cmd, text + 1, min(n + 1, sizeof cmd));
    for (char* c = cmd; *c; c++) *c = tolower(*c);
    args = text + 1 + n;
    if (*args == '@') args += strcspn(args, " \n");
    args = skipSpaces(args);
  }
  if (!allowed(chat)) {
    bool first = st.unknownId != chat;
    st.unknownId = chat;
    fontClean(from, st.unknownName, sizeof st.unknownName);
    Serial.printf("[tg] message from chat %lld, not allowed\n", (long long)chat);
    if (first || !strcmp(cmd, "start")) {
      char buf[260];
      snprintf(buf, sizeof buf, tr("Diese Wolke kennt dich noch nicht. Deine Chat-ID ist %lld. Wer die Wolke eingerichtet hat, kann sie im Web-Interface unter \xE2\x80\x9ENachrichten\xE2\x80\x9C freigeben.",
                                   "This cloud does not know you yet. Your chat ID is %lld. Whoever set up the cloud can allow it in the web interface under \xE2\x80\x9CMessages\xE2\x80\x9D."),
               (long long)chat);
      queueReply(chat, buf);
    }
    return;
  }
  Serial.printf("[tg] message from chat %lld: %s\n", (long long)chat, cmd[0] ? cmd : "text");
  if (!text[0]) queueReply(chat, tr("Die Wolke kann nur Text anzeigen.", "The cloud can only show text."));
  else if (!cmd[0]) cmdDirect(chat, from, text);
  else if (!strcmp(cmd, "zeitraum") || !strcmp(cmd, "period")) cmdPeriod(chat, from, args);
  else if (!strcmp(cmd, "countdown")) cmdCountdown(chat, from, args);
  else if (!strcmp(cmd, "liste") || !strcmp(cmd, "list")) cmdList(chat);
  else if (!strcmp(cmd, "loeschen") || !strcmp(cmd, "l\xC3\xB6schen") || !strcmp(cmd, "delete")) cmdDelete(chat, args);
  else queueReply(chat, help(chat));                  // /start, /hilfe, /help and anything unknown
}

// ---------- requests (fetch task) ----------
static String apiUrl(const char* method) {
  char t[sizeof token];
  { Lock l; strlcpy(t, token, sizeof t); }
  return String("https://api.telegram.org/bot") + t + "/" + method;
}

static String urlEncode(const char* s) {
  String o;
  o.reserve(strlen(s) * 3);
  for (; *s; s++) {
    uint8_t c = *s;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { char h[4]; snprintf(h, sizeof h, "%%%02X", c); o += h; }
  }
  return o;
}

static void getMe() {
  JsonDocument doc, filter;
  filter["ok"] = true; filter["result"]["username"] = true;
  int code = httpGetJson(apiUrl("getMe").c_str(), doc, &filter);
  Lock l;
  if (code == 200 && doc["ok"].as<bool>()) strlcpy(st.bot, doc["result"]["username"] | "", sizeof st.bot);
  st.code = code;
}

static bool poll() {
  JsonDocument filter;
  JsonObject u = filter["result"].add<JsonObject>();
  u["update_id"] = true;
  u["message"]["chat"]["id"] = true;
  u["message"]["from"]["first_name"] = true;
  u["message"]["text"] = true;
  filter["ok"] = true;
  int64_t startOffset = offset;
  bool ok = false;
  for (uint8_t round = 0; round < 5; round++) {        // up to 100 updates per poll
    String url = apiUrl("getUpdates") + "?limit=20&timeout=0&allowed_updates=%5B%22message%22%5D&offset=" + String((long long)offset);
    JsonDocument doc;
    int code = httpGetJson(url.c_str(), doc, &filter);
    Lock l;
    st.tried = time(nullptr);
    st.code = code;
    ok = code == 200 && doc["ok"].as<bool>();
    if (!ok) { Serial.printf("[tg] poll failed (%d)\n", code); break; }
    st.ok = st.tried;
    JsonArrayConst r = doc["result"];
    for (JsonObjectConst x : r) {
      int64_t id = x["update_id"] | (int64_t)0;
      if (id >= offset) offset = id + 1;
      if (x["message"].is<JsonObjectConst>()) handleMessage(x["message"]);
    }
    if (r.size() < 20) break;
  }
  if (offset != startOffset) saveOffset();
  return ok;
}

static void sendReplies(uint32_t now) {
  if (!nOut || (int32_t)(now - nextSend) < 0) return;
  Out o;
  { Lock l; o = outQ[0]; }
  String url = apiUrl("sendMessage") + "?chat_id=" + String((long long)o.chat) + "&text=" + urlEncode(o.text);
  JsonDocument doc, filter;
  filter["ok"] = true;
  int code = httpGetJson(url.c_str(), doc, &filter);
  bool done = code == 200 || (code >= 400 && code < 500);     // 4xx: blocked bot, bad chat: retrying does not help
  if (code != 200) Serial.printf("[tg] reply to %lld failed (%d)\n", (long long)o.chat, code);
  Lock l;
  if (!done && ++outQ[0].tries < 5) { nextSend = millis() + 60000; return; }
  memmove(&outQ[0], &outQ[1], (nOut - 1) * sizeof outQ[0]);
  nOut--;
}

static void dropExpired() {
  time_t t = time(nullptr);
  Lock l;
  bool changed = false;
  for (uint8_t i = 0; i < nMsgs;) {
    const TgMsg& m = msgs[i];
    time_t until = m.end ? (time_t)m.end : dayEnd(m.start);   // stored by 0.2.11 without an end
    bool unread = m.type == TG_DIRECT && m.start && until <= t;
    if (unread) {
      char buf[200];
      snprintf(buf, sizeof buf, tr("\xE2\x8C\x9B Bis Tagesende nicht gelesen, abgelaufen: \xE2\x80\x9E%s\xE2\x80\x9C",
                                   "\xE2\x8C\x9B Not read by the end of the day, expired: \xE2\x80\x9C%s\xE2\x80\x9D"), m.text);
      queueReply(m.chat, buf);
    }
    // a countdown stays past zero until its greeting ran (layers.cpp deletes it), at most TG_CD_GREET_KEEP_S
    time_t over = m.type == TG_COUNTDOWN && !tgInNewYearShow(m.end) ? (time_t)m.end + TG_CD_GREET_KEEP_S : (time_t)m.end;
    if (unread || (m.type != TG_DIRECT && over <= t)) {
      Serial.printf("[tg] no. %u over, removed\n", m.num);
      removeAt(i);
      changed = true;
    } else i++;
  }
  if (changed) saveMsgs();
}

void tgFetchTask(uint32_t now) {
  static uint32_t nextPoll = 0, lastHouse = 0;
  static bool scheduled = false;
  if (!mtx || !timeValid()) return;
  if (now - lastHouse > 30000) { lastHouse = now; dropExpired(); }
  if (!token[0]) { scheduled = false; return; }
  if (!scheduled) { scheduled = true; nextPoll = now + TG_FIRST_POLL_MS; }
  if (wantMe || !st.bot[0]) {                      // bot name for the web interface, once per token
    static uint32_t lastMe = 0;
    if (wantMe || !lastMe || now - lastMe > 3600000UL) { wantMe = false; lastMe = now; getMe(); }
  }
  if (wantPoll || (int32_t)(now - nextPoll) >= 0) {
    wantPoll = false;
    bool ok = poll();
    nextPoll = millis() + (ok ? TG_POLL_MS : FETCH_RETRY_MS);
  }
  sendReplies(millis());
}

void tgPollNow() { wantPoll = true; }

// ---------- web interface ----------
TgStatus tgStatus() {
  Lock l;
  TgStatus s = st;
  s.hasToken = token[0];
  s.nChats = nChats;
  memcpy(s.chats, chats, sizeof chats);
  s.namesSet = namesSet;
  memcpy(s.names, names, sizeof names);
  return s;
}

bool tgSetToken(const char* t) {
  if (t[0]) {                                       // "123456789:AA…" from @BotFather
    const char* c = strchr(t, ':');
    if (!c || c == t || strlen(t) >= sizeof token || strlen(c + 1) < 30) return false;
    for (const char* p = t; p < c; p++) if (!isdigit((uint8_t)*p)) return false;
    for (const char* p = c + 1; *p; p++) if (!isalnum((uint8_t)*p) && *p != '_' && *p != '-') return false;
  }
  Preferences p;
  if (!p.begin("tg", false)) return false;
  bool ok = t[0] ? p.putString("token", t) > 0 : (p.remove("token"), true);
  p.putLong64("off", 0);                          // update ids count per bot
  p.end();
  if (!ok) return false;
  Lock l;
  strlcpy(token, t, sizeof token);
  offset = 0;
  st.bot[0] = 0; st.tried = st.ok = 0; st.code = 0;
  st.hasToken = token[0];
  wantMe = token[0];
  wantPoll = token[0];
  Serial.printf("[tg] bot token %s\n", token[0] ? "set" : "removed");
  return true;
}

void tgPrefix(int64_t chat, const char* from, char* out, size_t size) {
  Lock l;
  if (namesSet)
    for (uint8_t i = 0; i < nChats; i++)
      if (chats[i] == chat) { strlcpy(out, names[i], size); return; }
  strlcpy(out, from, size);
}

bool tgSetChats(const char* list, const char* const* nm, uint8_t nNames) {
  int64_t c[TG_MAX_CHATS];
  char na[TG_MAX_CHATS][TG_NAME_LEN] = {};
  uint8_t n = 0;
  const char* p = list;
  for (;;) {
    while (*p == ' ' || *p == ',' || *p == ';' || *p == '\n') p++;
    if (!*p) break;
    char* e;
    long long v = strtoll(p, &e, 10);
    if (e == p || !v || (*e && !strchr(" ,;\n", *e)) || n >= TG_MAX_CHATS) return false;
    if (n < nNames && nm[n]) fontClean(nm[n], na[n], sizeof na[n]);
    c[n++] = v;
    p = e;
  }
  Preferences pr;
  if (!pr.begin("tg", false)) return false;
  bool ok = n ? pr.putBytes("chats", c, n * sizeof c[0]) == n * sizeof c[0] : (pr.remove("chats"), true);
  ok = ok && pr.putBytes("names", na, sizeof na) == sizeof na;
  pr.end();
  if (!ok) return false;
  Lock l;
  memcpy(chats, c, n * sizeof c[0]);
  memcpy(names, na, sizeof na);
  nChats = n;
  namesSet = true;
  if (allowed(st.unknownId)) { st.unknownId = 0; st.unknownName[0] = 0; }
  return true;
}

void tgPrint() {
  TgStatus s = tgStatus();
  Serial.printf("[tg] token %s, bot %s, %u allowed chats, last poll %ld (HTTP %d), last ok %ld\n",
                s.hasToken ? "set" : "missing", s.bot[0] ? s.bot : "-", s.nChats, (long)s.tried, s.code, (long)s.ok);
  TgMsg m[TG_MAX_MSGS];
  uint8_t n = tgMessages(m);
  for (uint8_t i = 0; i < n; i++)
    Serial.printf("  %u type %u from %s, %lu..%lu: %s\n", m[i].num, m[i].type, m[i].from,
                  (unsigned long)m[i].start, (unsigned long)m[i].end, m[i].text);
}

// ---------- countdown text ----------
void tgCountdownText(const TgMsg& m, time_t now, char* out, size_t size) {
  char ev[sizeof TgMsg::text], gr[4];
  tgCountdownParts(m, ev, sizeof ev, gr, sizeof gr);
  long left = (long)m.end - (long)now;
  if (left < 0) left = 0;
  if (left < 24L * 3600) {
    long h = left / 3600, mi = (left % 3600 + 59) / 60;   // round minutes up: "noch 1 Min." until it is there
    if (mi == 60) { h++; mi = 0; }
    if (h) snprintf(out, size, tr("%s: noch %ld Std. %ld Min.", "%s: %ld h %ld min to go"), ev, h, mi);
    else   snprintf(out, size, tr("%s: noch %ld Min.", "%s: %ld min to go"), ev, mi);
    return;
  }
  struct tm a, b;                                   // calendar days between today and the target day
  time_t tt = m.end;
  localtime_r(&now, &a); localtime_r(&tt, &b);
  a.tm_hour = b.tm_hour = 12; a.tm_min = b.tm_min = a.tm_sec = b.tm_sec = 0; a.tm_isdst = b.tm_isdst = -1;
  long days = lround(difftime(mktime(&b), mktime(&a)) / 86400.0);
  if (days == 1) snprintf(out, size, tr("%s: noch 1 Tag", "%s: 1 day to go"), ev);
  else snprintf(out, size, tr("%s: noch %ld Tage", "%s: %ld days to go"), ev, days);
}
