# Messages over Telegram

Family and friends can write to the cloud through a Telegram bot. The cloud asks Telegram for new messages itself
(every 10 minutes, `getUpdates` over HTTPS), so there is no server of our own and no port to open on the router.

## Setting it up

1. In Telegram, write `/newbot` to [@BotFather](https://t.me/BotFather), choose a name and a user name ending in `bot`.
   BotFather answers with a token like `123456789:AAH…`.
   The repository is public, so the bot's user name stays out of it: the user manual says `@BOTNAME`, and only
   the printed copy for the recipient carries the real name.
2. Open the web interface (http://wolkenpost.local), section „Nachrichten (Telegram)“, paste the token and press
   „Speichern“. The status line then shows the bot's name. „Jetzt abrufen“ asks Telegram at once instead of waiting.
3. Everyone who should be able to write sends any message to the bot. The bot answers with their chat ID, and the
   web interface shows the last unknown sender with a „Freigeben“ button. Allowed chat IDs can also be typed into the
   field, separated by commas (at most 6). A group chat works too (its ID is negative); add the bot to the group.

The token and the chat IDs are kept only in the cloud's flash (Preferences namespace `tg`): not in the code, not in this
repository, and updates over the air leave them alone. The web interface never shows the token again; „Token löschen“
removes it. Messages from chats that are not allowed are never shown; the sender gets one reply with their chat ID.

## Writing to the cloud

| Message to the bot | What the cloud does |
| --- | --- |
| Any text, e.g. `Schönen Abend!` | **Direct message.** Scrolls as „Heiko: Schönen Abend!“ in the message colour while the halo breathes in the same colour, until someone taps the touch spot. Then the sender gets „Gelesen um 19:42“. Several messages come one after the other (at most 4 waiting). Double tap shows the last read message once more |
| `/zeitraum 24.12. 18:00 - 26.12. 22:00 Frohe Weihnachten!` (`/period` works too) | **Period message.** Within the period the text is an extra page of the normal rotation between clock, date and weather. It stays „Zeitraum-Nachricht: Dauer pro Runde“ seconds (web interface, default 15 s); a text too long for the display scrolls through at least once. Without a time the whole day counts (`/zeitraum 24.12. - 26.12. …`), a single date means only that day. Several period messages take turns |
| `/countdown 31.12. 23:59 Silvester` | **Countdown.** Scrolls „Silvester: noch 7 Tage“ about every 60 minutes (web interface „Countdown: etwa alle“, at random up to a quarter earlier or later), on the last day „noch 5 Std. 20 Min.“. A new countdown shows about 10 s after it arrived. It disappears when the time is reached |
| `/liste` (`/list`) | Lists everything stored, with numbers |
| `/loeschen 2` (`/delete 2`), `/loeschen alle` | Deletes number 2, or everything |
| `/hilfe`, `/help`, `/start`, anything unknown | Explains the commands and tells the chat ID |

Dates are `day.month.` with an optional year (`24.12.2027` or `24.12.27`) and an optional time `18:00`. Without a year
the next such date counts. `bis`, `to` or a dash separate start and end.

The display has only plain Latin letters, digits, punctuation and ä ö ü ß °. Typographic quotes and dashes become plain
ones, other accents lose them (é → e), emojis and other characters are left out. A message of only emojis is refused
with a reply. Texts are cut at 119 bytes.

Replies of the bot (confirmations, `/liste`) come with the next poll, so up to 10 minutes later; the „read“ reply goes
out as soon as someone taps. The bot answers in the language set in the web interface.

Everything stored is in flash, so it survives a restart. Up to 8 entries fit (direct, period and countdown together).
The web interface lists them with a „Löschen“ button each.

## Priorities

Direct messages come right after official warnings: a warning interrupts a message, then the message continues.
New Year's Eve (23:59 to 00:10) comes before countdowns, so nothing cuts into the last minute. Period messages are a
page of the base rotation. While nobody is present the display is dark and messages wait; they show when someone
comes. A tap that only wakes the dark display does not acknowledge the message.

## Implementation

- `telegram.cpp`: polling in the fetch task (`getUpdates` with an `offset` kept in flash, so nothing comes twice after
  a restart; at most 5 × 20 updates per poll), command parsing, replies (`sendMessage`, queued, sent by the fetch task
  as soon as possible, up to 5 tries), the stored messages (`msgs` blob in namespace `tg`, an array of `TgMsg`; keep its
  layout), and expiry of period messages and countdowns.
- `layers.cpp`: `MessageLayer` (priority 2), `CountdownLayer` (after New Year's Eve), and the page `MSG` in the base
  rotation for period messages.
- `display.cpp`: `fontClean()` turns any UTF-8 text into what the fonts can draw.
- `settings.cpp`: `msgsecs`, `cdmin` and the colour `msg` (appended to the stored arrays).
- Serial command `tg`: token set or not, allowed chats, stored messages; asks Telegram at once. The token is never
  printed.
- Telegram keeps updates for 24 hours. If the cloud is offline longer, older messages are lost.
