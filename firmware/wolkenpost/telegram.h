// Wolkenpost – messages over a Telegram bot (docs/telegram.md).
// The fetch task asks Telegram every 10 minutes for new messages to the bot (getUpdates, no open port needed).
// Only allowed chat IDs are taken. Three kinds:
//   plain text                                   direct message: scrolls every few min until someone taps (until 23:59),
//                                                the sender gets "read"
//   /zeitraum 24.12. 18:00 - 26.12. 22:00 Text   period message: an extra page of the rotation within the period
//   /countdown 31.12. 23:59 Text                 countdown: "Text: 10 days to go", about once an hour
// Bot token and chat IDs are set in the web interface and kept only in flash (namespace "tg"); the token is never
// sent back to the web page and never printed.
#pragma once
#include "config.h"
#include <time.h>

enum TgType : uint8_t { TG_DIRECT = 1, TG_PERIOD = 2, TG_COUNTDOWN = 3 };

struct TgMsg {                // stored in flash as an array: keep the layout, only append at the end
  int64_t  chat;              // sender's chat (gets the "read" reply)
  uint32_t start, end;        // epoch seconds. Period: start and end. Countdown: target in end. Direct: arrival in start, expiry (23:59:59 that day) in end
  uint8_t  type;              // TgType
  uint8_t  num;               // 1..99, for /liste and /loeschen
  uint8_t  reserved[2];
  char     from[24];          // sender's first name
  char     text[120];         // display text, already cleaned for the fonts
};

struct TgStatus {
  bool     hasToken;
  char     bot[33];           // bot user name from getMe, "" until known
  time_t   tried, ok;         // last poll, last successful poll (0 = never)
  int      code;              // HTTP status of the last poll (401: token wrong)
  uint8_t  nChats;
  int64_t  chats[TG_MAX_CHATS];
  bool     namesSet;          // false until the prefixes were saved once: then the sender's first name is used
  char     names[TG_MAX_CHATS][TG_NAME_LEN];   // prefix per allowed chat, "" = none
  int64_t  unknownId;         // last chat that wrote without being allowed (0 = none)
  char     unknownName[24];
};

void     tgBegin();                        // loads token, chats and messages from flash
void     tgFetchTask(uint32_t now);        // fetch task only: polls, sends replies, drops expired messages
void     tgPollNow();
uint8_t  tgMessages(TgMsg* out);           // copy of all stored messages (room for TG_MAX_MSGS), oldest first
bool     tgAck(uint8_t num);               // a direct message was read on the cloud: remove it, tell the sender
bool     tgDelete(uint8_t num);            // from the web interface
TgStatus tgStatus();
bool     tgSetToken(const char* token);    // "" removes it; false if it does not look like a bot token
// Comma separated IDs and a prefix for each (names[i] for the i-th ID, "" = no prefix); false on a bad entry or
// too many
bool     tgSetChats(const char* list, const char* const* names, uint8_t nNames);
// What goes before a direct message: the chat's prefix, or the sender's first name while no prefixes were saved
void     tgPrefix(int64_t chat, const char* from, char* out, size_t size);
void     tgPrint();                        // serial "tg"

// Countdown text, e.g. "Silvester: noch 10 Tage" / "Silvester: 10 days to go"
void     tgCountdownText(const TgMsg& m, time_t now, char* out, size_t size);
// A countdown's text is "event|greeting" (greeting optional, then the event name is the greeting at zero)
void     tgCountdownParts(const TgMsg& m, char* event, size_t eventSize, char* greeting, size_t greetingSize);
// The built-in New Year show (31 Dec 23:59:00 to 1 Jan 00:10:00) covers this moment, so a countdown to it has no own end
bool     tgInNewYearShow(time_t e);
