#include "calib.h"
#include "display.h"
#include "settings.h"

static CalView  view = CV_OFF;
static uint8_t  mask = 0x0F;
static uint8_t  level = 80;
static uint32_t lastRequest = 0;
static int8_t   markX = -1, markY = -1;
static uint32_t markQuietUntil = 0;   // the marked pixel shows its colour (no blinking) until then

static const char* const NAMES[CV_COUNT] = { "off", "clock", "date", "moon", "temp", "cold", "hot", "white", "red", "green", "blue" };

const char* calViewName(CalView v) { return NAMES[v < CV_COUNT ? v : 0]; }

CalView calViewFromName(const char* n) {
  for (uint8_t i = 0; i < CV_COUNT; i++) if (!strcmp(n, NAMES[i])) return (CalView)i;
  return CV_OFF;
}

void calPreview(CalView v, uint8_t placeMask, uint8_t lvl) {
  view = v;
  mask = placeMask & 0x0F;
  level = lvl ? lvl : 1;
  lastRequest = millis();
}

void calKeepAlive() { lastRequest = millis(); }

bool calMarked(uint8_t& x, uint8_t& y) {
  if (markX < 0) return false;
  x = markX; y = markY;
  return true;
}
CalView calView() { return view; }
uint8_t calPlaceMask() { return mask; }
uint8_t calLevel() { return level; }

bool calPreviewDraw(uint32_t now, uint8_t& lvl) {
  if (view == CV_OFF) return false;
  // signed: a web request in this loop pass sets lastRequest after "now" was taken
  if ((int32_t)(now - lastRequest) > (int32_t)CAL_PREVIEW_MS) {
    view = CV_OFF;
    Serial.println("[cal] preview ended (no request for a while)");
    return false;
  }
  RGB c;
  switch (view) {
    case CV_CLOCK: c = C_CLOCK; break;
    case CV_DATE:  c = C_DATE; break;
    case CV_MOON:  c = C_MOON; break;
    case CV_TEMP:  c = setCol(SC_TEXT); break;   // temperatures in the normal range (and scrolling text)
    case CV_COLD:  c = setCol(SC_COLD); break;
    case CV_HOT:   c = setCol(SC_HOT); break;
    case CV_RED:   c = {255, 0, 0}; break;
    case CV_GREEN: c = {0, 255, 0}; break;
    case CV_BLUE:  c = {0, 0, 255}; break;
    default:       c = {255, 255, 255}; break;
  }
  for (uint8_t x = 0; x < W; x++)
    if (mask & (1 << (x / 8)))
      for (uint8_t y = 0; y < H; y++) setPx(x, y, c);
  if (markX >= 0 && (int32_t)(now - markQuietUntil) >= 0 && (now / 400) % 2) setPx(markX, markY, C_BLACK);   // marked pixel blinks
  lvl = level;
  return true;
}

// ---------- command lines ----------
static uint8_t numbers(const char* s, long* v, uint8_t max) {   // integers separated by spaces; 255 if anything else
  uint8_t n = 0;
  while (*s && n < max) {
    while (*s == ' ' || *s == '\t' || *s == ',') s++;
    if (!*s) break;
    char* end;
    long x = strtol(s, &end, 10);
    if (end == s) return 255;                         // not a number
    v[n++] = x;
    s = end;
  }
  while (*s == ' ' || *s == '\t') s++;
  return *s ? 255 : n;
}

static bool gainsOk(const long* v) {
  for (uint8_t i = 0; i < 3; i++) if (v[i] < 0 || v[i] > 255) return false;
  return true;
}

static bool applyLine(const char* line, String& err) {
  char c = line[0];
  if (c == 'p' && line[1] == ' ') {
    const char* t = line + 2;
    while (*t == ' ') t++;
    uint8_t from, to;
    if (*t == 'a') { from = 0; to = MODULES - 1; }
    else if (*t >= '1' && *t <= '0' + MODULES) from = to = *t - '1';
    else { err = "Modul 1 bis 4 oder a"; return false; }
    t++;
    if (*t && *t != ' ') { err = "Modul 1 bis 4 oder a"; return false; }
    char rest[64];
    strlcpy(rest, t, sizeof rest);
    long v[3];
    if (numbers(rest, v, 3) == 3) {                    // absolute: p 2 165 210 210
      if (!gainsOk(v)) { err = "Werte 0 bis 255"; return false; }
      for (uint8_t p = from; p <= to; p++) calSetPanel(p, { uint8_t(v[0]), uint8_t(v[1]), uint8_t(v[2]) });
      return true;
    }
    // steps: p 2 b-20 g+10
    int delta[3] = {0, 0, 0};
    bool any = false;
    for (char* tok = strtok(rest, " \t"); tok; tok = strtok(nullptr, " \t")) {
      int ch = tok[0] == 'r' ? 0 : tok[0] == 'g' ? 1 : tok[0] == 'b' ? 2 : -1;
      int sign = tok[1] == '+' ? 1 : tok[1] == '-' ? -1 : 0;
      if (ch < 0 || !sign) { err = "Schritte wie r-10, g+5, b-20"; return false; }
      delta[ch] += sign * (tok[2] ? atoi(tok + 2) : 10);
      any = true;
    }
    if (!any) { err = "p <Modul> <r> <g> <b> oder p <Modul> b-10"; return false; }
    for (uint8_t p = from; p <= to; p++) {
      RGB g = calPanel(p);
      g.r = constrain(g.r + delta[0], 0, 255);
      g.g = constrain(g.g + delta[1], 0, 255);
      g.b = constrain(g.b + delta[2], 0, 255);
      calSetPanel(p, g);
    }
    return true;
  }
  if (c == 'x' && (!line[1] || line[1] == ' ')) {
    long v[5];
    uint8_t n = numbers(line + 1, v, 5);
    if (n == 0) { markX = markY = -1; return true; }                 // "x" alone: unmark
    if (n != 2 && n != 5) { err = "x <x> <y> <r> <g> <b> oder x <x> <y> zum Markieren"; return false; }
    if (v[0] < 0 || v[0] >= W || v[1] < 0 || v[1] >= H) { err = "x 0 bis 31, y 0 bis 7"; return false; }
    if (n == 2) { markX = v[0]; markY = v[1]; return true; }         // mark: blinks in the preview
    if (!gainsOk(v + 2)) { err = "Werte 0 bis 255"; return false; }
    calSetPixel(v[0], v[1], { uint8_t(v[2]), uint8_t(v[3]), uint8_t(v[4]) });
    if (markX == v[0] && markY == v[1]) markQuietUntil = millis() + CAL_MARK_QUIET_MS;   // set: steady while it is being adjusted, then it blinks again
    return true;
  }
  err = "unbekannter Befehl (p oder x)";
  return false;
}

uint16_t calCommands(const char* text, String& errors) {
  uint16_t applied = 0;
  char line[80];
  while (*text) {
    const char* nl = strchr(text, '\n');
    size_t len = nl ? (size_t)(nl - text) : strlen(text);
    size_t n = min(len, sizeof line - 1);
    memcpy(line, text, n);
    line[n] = 0;
    text += nl ? len + 1 : len;
    String s(line);
    s.trim();
    if (!s.length() || s[0] == '#') continue;
    String err;
    if (applyLine(s.c_str(), err)) applied++;
    else errors += s + ": " + err + "\n";
  }
  return applied;
}

String calExport() {
  String out;
  char buf[32];
  for (uint8_t p = 0; p < MODULES; p++) {
    RGB g = calPanel(p);
    snprintf(buf, sizeof buf, "p %u %u %u %u\n", p + 1, g.r, g.g, g.b);
    out += buf;
  }
  for (uint8_t y = 0; y < H; y++)
    for (uint8_t x = 0; x < W; x++) {
      RGB g = calPixel(x, y);
      if (g.r == 255 && g.g == 255 && g.b == 255) continue;
      snprintf(buf, sizeof buf, "x %u %u %u %u %u\n", x, y, g.r, g.g, g.b);
      out += buf;
    }
  return out;
}
