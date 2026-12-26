# Messages over Telegram

Family and friends can write to the cloud through a Telegram bot. The cloud asks Telegram for new messages itself
(every 10 minutes, `getUpdates` over HTTPS), so there is no server of our own and no port to open on the router.

## Setting it up

1. In Telegram, write `/newbot` to [@BotFather](https://t.me/BotFather), choose a name and a user name ending in `bot`.
   BotFather answers with a token like `123456789:AAH…`.
   The repository is public, so the bot's user name stays out of it: the user manual
   (`Wolkenpost-Bedienungsanleitung.docx`) says `@BOTNAME`, and only the printed copy for the recipient carries the real name.
2. Open the web interface (http://wolkenpost.local), tab „Nachrichten“, section „Nachrichten (Telegram)“, paste the token and press
   „Speichern“. The status line then shows the bot's name. „Jetzt abrufen“ asks Telegram at once instead of waiting.
3. Everyone who should be able to write sends any message to the bot. The bot answers with their chat ID, and the
   web interface shows the last unknown sender with a „Freigeben“ button, which adds a row with the chat ID and the
   sender's Telegram first name as prefix. „Chat hinzufügen“ adds an empty row to type an ID (at most 6 chats). A group
   chat works too (its ID is negative); add the bot to the group.
4. The prefix of each chat is what scrolls before its direct messages („Oma: Schönen Abend!“), so the recipient can
   tell senders apart. An empty prefix shows the text alone. Prefixes are kept in flash (key `names`, same order as
   `chats`); until they are saved the first time (clouds updated from 0.2.11), the sender's Telegram first name is shown.

The token and the chat IDs are kept only in the cloud's flash (Preferences namespace `tg`): not in the code, not in this
repository, and updates over the air leave them alone. The web interface never shows the token again; „Token löschen“
removes it. Messages from chats that are not allowed are never shown; the sender gets one reply with their chat ID.

## Writing to the cloud

| Message to the bot | What the cloud does |
| --- | --- |
| Any text, e.g. `Schönen Abend!` | **Direct message.** Scrolls „Laufschrift: Durchläufe pro Anzeige“ times (default 2) as „Oma: Schönen Abend!“ (the chat's prefix) in the message colour while the halo breathes in the same colour, then again every 5 minutes, with as many run-throughs („Ungelesene Nachricht läuft alle“ in the web interface, 1–60 min). A tap while it scrolls marks it read: the sender gets „Gelesen um 19:42“. A tap while it waits between two runs shows it at once (still unread). Unread, it expires at 23:59 of the day it reached the cloud (local time; on 31 Dec at 00:59 the next morning, because the New Year show holds it back) and the sender gets „Bis Tagesende nicht gelesen“. A new message starts a run at once; a run shows all waiting messages one after the other (at most 4 waiting). Double tap shows the last read message once more |
| `/zeitraum 24.12. 18:00 - 26.12. 22:00 Frohe Weihnachten!` (`/period` works too) | **Period message.** Within the period the text is an extra page of the normal rotation between clock, date and weather. A text that fits the display stays „Zeitraum-Nachricht ohne Laufschrift: Dauer“ seconds (web interface, default 15 s); a longer text scrolls through „Laufschrift: Durchläufe pro Anzeige“ times (default 2). Without a time the whole day counts (`/zeitraum 24.12. - 26.12. …`), a single date means only that day. Several period messages take turns |
| `/countdown 24.12. 18:00 Weihnachten \| Frohe Weihnachten!` | **Countdown.** Scrolls „Weihnachten: noch 7 Tage“ (as many run-throughs as above) about every 60 minutes (web interface „Intervall Countdown-Anzeige (ca.)“, at random up to a quarter earlier or later), on the last day „noch 5 Std. 20 Min.“; in the last hour every 10 minutes, in the last 10 minutes every minute. A new countdown shows about 10 s after it arrived. In the last minute the seconds count down large while the halo fills up; at zero the greeting after the `\|` (without one: the event name) runs between fireworks, with the halo flashing, for about a minute of display time. A tap ends it earlier (a tap in the last minute only hides the seconds). Then the countdown is deleted. If nobody is there at zero, the greeting waits for someone, up to 12 hours. A countdown to 31 Dec 23:59 – 1 Jan 00:10 has no own end: the built-in New Year show runs. Stored as „event\|greeting“ in the text; countdowns from before 0.2.16 have no greeting |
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

From highest to lowest: info page, official warnings, New Year's Eve (23:59 to 00:10), the end of a countdown (last minute
and greeting), direct messages, countdown texts, welcome back, base rotation. Period messages are a page of the base
rotation. A higher one interrupts a lower one, which then continues.

So only a warning or the info page cuts into the New Year show or the end of a countdown; a direct message waits and
runs right after it. A tap during the show ends it and does not fetch a waiting message.

While nobody is present the display is dark and messages wait; they show when someone comes. A tap that only wakes the
dark display does not acknowledge the message.

## Implementation

- `telegram.cpp`: polling in the fetch task (`getUpdates` with an `offset` kept in flash, so nothing comes twice after
  a restart; at most 5 × 20 updates per poll), command parsing, replies (`sendMessage`, queued, sent by the fetch task
  as soon as possible, up to 5 tries), the stored messages (`msgs` blob in namespace `tg`, an array of `TgMsg`; keep its
  layout), and expiry of direct messages, period messages and countdowns.
- `layers.cpp`: `CountdownEndLayer` (last minute and greeting, right after New Year's Eve), `MessageLayer`,
  `CountdownLayer` (the „noch 7 Tage“ texts), and the page `MSG` in the base rotation for period messages.
- `display.cpp`: `fontClean()` turns any UTF-8 text into what the fonts can draw.
- `settings.cpp`: `msgsecs`, `cdmin`, `msgrep`, `msgpass` and the colour `msg` (appended to the stored arrays).
- Serial command `tg`: token set or not, allowed chats, stored messages; asks Telegram at once. The token is never
  printed.
- Telegram keeps updates for 24 hours. If the cloud is offline longer, older messages are lost.
