# Wolkenpost firmware

| Folder | Purpose |
| --- | --- |
| `hardware_test/` | Checks every LED and sensor of the assembled cloud; sets and saves the module layout and the colour calibration; runs the maximum load test (`max`) |
| `wolkenpost/` | Main firmware |
| `matrix_test/` | Early test for a single 8 × 8 module |
| `tools/gen_font.py` | Builds `wolkenpost/font.h` from the fonts in Adafruit GFX |
| `tools/release.sh` | Builds and signs the main firmware, with `--publish` also releases it on GitHub ([`../docs/ota.md`](../docs/ota.md)) |

## Build settings

| Setting | Value |
| --- | --- |
| Board | ESP32 Dev Module, arduino-esp32 core **4.0.0** (needed for signed updates; `build_opt.h` turns them on) |
| Partition Scheme | **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)** (`PartitionScheme=min_spiffs`) |
| Libraries | Adafruit NeoPixel, OneWire, DallasTemperature, WiFiManager (tzapu), ArduinoJson 7 |

```sh
arduino-cli compile -b esp32:esp32:esp32:PartitionScheme=min_spiffs firmware/wolkenpost
```

The main firmware is about 1.5 MB (0.2.17), too large for the 1.25 MB app slot of the default scheme. The scheme above has
two 1.9 MB slots, which leaves room for the features still to come and for updates over the air. The partition table
can only be changed over USB. Calibration and layout in flash survive the change, because the NVS partition keeps its place;
only "Erase All Flash Before Sketch Upload" would delete them.

## Hardware test

`hardware_test/` needs only Adafruit NeoPixel, OneWire and DallasTemperature. Type `h` in the serial monitor
(115200 baud) for the commands; the full list is at the top of `hardware_test.ino`, the calibration how-to is in
[`../docs/calibration.md`](../docs/calibration.md).

### Maximum load

`max` lights all 256 matrix LEDs and all 26 halo LEDs in plain white and lets the current limit choose the brightness,
exactly like the main firmware: the estimate stays at the 2 A budget (`MAX_MA`, 3 A before 0.2.17), the upper limit
for the LEDs of the finished cloud. Calibration gains are ignored, so it is the true worst case at that budget. Use it to
check the supply, the 5 A fuse, the wiring (warm leads or connectors, voltage drop at the far module) and the heat
inside the cloud, and to tune the current estimate.

| Command | Action |
| --- | --- |
| `max` | All LEDs full white at the firmware budget of 2000 mA (brightness 57/255 with `MA_PER_CH` 9) |
| `max 4000` | The same with another budget, 500–4500 mA; above 2000 mA it warns, because the main firmware never goes there. With the 2 A supply do not go above 3000, which already draws 1.9 A |
| `0`, any test, touch | End it early; it switches itself off after 60 s |

The serial monitor prints the brightness and the estimated LED current. To tune the estimate, measure at the 5 V
supply once with `max` and once with `0` (all off), then set `MA_PER_CH` in `wolkenpost/config.h` and in
`hardware_test.ino` to `MA_PER_CH × (max − off) / (estimate − idle)`; the printout gives the factor and the divisor.
Measured on the built cloud (Dec 2026, `MA_PER_CH` 20 then): 1.34 A with `max` at brightness 40, 0.18 A all off
(Wi-Fi off), so 1.16 A for 2654 mA estimated: 8.7 mA per channel, set to 9. With 9, `max 3000`
(brightness 91) draws 1.9 A instead of the estimated 3 A, probably because of voltage drop. The main firmware adds about
0.1 A average for Wi-Fi, so the budget was lowered to 2000 mA to leave a reserve on the 2 A supply; the draw at that
budget has not been measured yet. In normal use the cloud draws 0.7 A at brightness 14 and less than 1 A at 60. There
is no mode without a limit on purpose: all 282 LEDs at full white would draw about 7.5 A by this measurement (17 A by the
datasheet), beyond the supply and the fuse.

Always run it on the 5 V supply, never on USB alone.

## Main firmware

Works without a server of our own. Time (NTP), weather (Open-Meteo) and official warnings (NINA) come straight from
public services, so every feature that needs them waits until the cloud is online.

| Feature | Behaviour |
| --- | --- |
| Base rotation | Clock 8 s, date 4 s, weather 4 s now plus 3 s today's min/max, indoor temperature 4 s, moon phase 4 s between sunset and sunrise (17:00–07:00 until the first weather arrives). The seconds per page are set in the web interface (section „Seitenwechsel“, 0–60 s, 0 = page off) and kept in flash (Preferences namespace `pages`); `PAGE_SECS_DEFAULT` in `config.h` holds the defaults |
| Weather | Open-Meteo every 15 min, no key. Page: animated icon (sun or moon, partly cloudy, cloudy, fog, rain, snow, thunderstorm) with the current temperature, then today's minimum and maximum. Hidden when older than 2 h |
| Weather halo | Day and night the halo shows the weather: warm for sun, grey for clouds, slowly breathing blue for rain, blue-white slowly drifting towards white for snow, violet with flashes for thunderstorms. This runs whenever the display is on, also in the dark (then dim, at the night halo level, and without thunder flashes); without weather data the halo stays dark while the display is on |
| Warnings | NINA dashboard every 5 min (`warnung.bund.de/api31/dashboard/<district>0000000.json`), DWD and MoWaS only. Level 2 (orange) and higher interrupts and scrolls the headlines twice in the severity colour; afterwards a small triangle in the severity colour stays at the top right of the clock. The halo shows the severity colour as long as the warning is valid, pulsing while the text runs, and dim and steady while nobody is present. Level 1 (yellow): only the triangle. Tap acknowledges, double tap shows all current warnings again. Warnings without an expiry date (some MoWaS messages) are dropped 24 h after they were sent |
| Soft changes | Page and message changes fade the old content out and the new one in (`PAGE_FADE_MS`, 0.6 s); when another layer takes over the halo, its colours crossfade (`HALO_FADE_MS`, 1.2 s) |
| Presence | Display and halo fade in on motion or touch and fade out 10 min after the last one (web interface, tab „Seitenwechsel und Zeiten“). While the display is off and it is dark, the halo is a warm night light instead (crossfaded with the display fade); a weather warning while away takes precedence; during the 1 h pause everything stays off |
| Welcome back | First motion after 16 h without motion: „Willkommen zurück!“ with a warm halo; the hours (0 = off) are set in the web interface |
| New Year's Eve | 31 Dec 23:59: seconds countdown, halo fills up; at 00:00 fireworks and „Frohes neues Jahr“ until 00:10. Only warnings and the info page interrupt it; Telegram messages wait until it is over |
| Full moon | Slow silver halo while the moon page shows, about ±1 day around full moon |
| Indoor temperature | DS18B20 every 60 s, rounded to 0.5 °C. A correction (web interface section „Raumtemperatur“ or `toff`) is added to the reading and kept in flash (Preferences namespace `sens`); the page shows the raw and the corrected value |
| Light | Four brightness points map the smoothed LDR value (0–4095) to a level for the matrix and one for the halo, linear in between; below the night threshold (with hysteresis) the halo uses the night level and shows no thunder flashes, and while the display is off it is a warm night light. Set in the web interface (section „Helligkeit“, with the live sensor value and a „jetzt“ button per point) and kept in flash (Preferences namespace `light`); `config.h` only holds the defaults |
| Touch | Tap: acknowledge the message, or next page. Double tap: show the last message again. Hold 3 s: everything off for 1 h, settable in the web interface (a tap ends it). Hold 10 s: info page (Wi-Fi, IP, version, whether location and regional key are set). A bar on the bottom row shows how long the touch has been held. After power-on the IP address scrolls by twice as soon as the Wi-Fi is connected |
| Wi-Fi | First start opens the hotspot „Wolke-Setup“ for choosing the network. Without a connection for 3 min the hotspot opens again for 5 min, then the saved network is tried again |
| Messages (Telegram) | A Telegram bot, polled every 10 min: plain text scrolls every few minutes (web interface) until tapped while it runs, until 23:59 that day (31 Dec: 00:59 the next morning; the sender gets „read“), with a prefix per chat, `/zeitraum` adds a page to the rotation for a period, `/countdown` shows „noch N Tage“ about hourly, more often at the end, the last minute in seconds and at zero a greeting with fireworks. Token and allowed chat IDs are set in the web interface and kept only in flash. Details: [`../docs/telegram.md`](../docs/telegram.md) |
| Calibration | Module layout and colour calibration come from flash, as saved by `hardware_test` or (gains and colours) in the web interface; how-to in [`../docs/calibration.md`](../docs/calibration.md) |
| Current limit | 2 A (estimated) for matrix and halo together, after calibration |

Brightness is tuned on the finished cloud in the web interface (see above). Further values to tune are in `config.h`,
marked "tune", such as the current per LED channel. The serial command `s` prints the LDR value, the levels and the
current estimate; `light` prints the brightness points.

### Serial commands (115200 baud)

| Command | Action |
| --- | --- |
| `h` | Help |
| `s` / `log` | Status once / every 2 s |
| `tap`, `dtap`, `hold3`, `hold10` | Touch gestures without touching |
| `pir` | Pretend motion |
| `away <h>` | Pretend the last motion was h hours ago; with `pir` afterwards this tests the welcome |
| `settime 2026-12-31 23:58:50` | Set the clock by hand, e.g. to test New Year's Eve; NTP corrects it within the hour |
| `loc 52.520 13.405` | Location for the weather (decimal degrees), kept in flash |
| `ars 110000000000` | Regional key (ARS) for the warnings, kept in flash; only the district part (first 5 digits) is used |
| `place`, `place clear` | Show or erase location and regional key |
| `wx` | Show the weather and fetch it again |
| `wx test 71 -2.5`, `wx test off` | Pretend a weather (WMO code, temperature) for 30 min: 0 clear, 2 partly cloudy, 3 cloudy, 45 fog, 61 rain, 71 snow, 95 thunderstorm |
| `warn` | Show the warnings and fetch them again |
| `warn test 3 <text>`, `warn test off` | Pretend a warning of level 1–4 for 30 min (repeat to add more) |
| `light` | Print the brightness points and the night threshold |
| `tg` | Telegram: token set or not (never the token itself), allowed chats, stored messages; asks Telegram at once |
| `toff 1.0` | Temperature correction in °C (−10 to 10), added to the DS18B20 reading and kept in flash |
| `p 2 165 210 210`, `p a b-10`, `x 5 3 200 255 255` | Calibration gains as in the hardware test, in RAM until `cal save`; `x 5 3` marks the pixel for the web preview |
| `cal`, `cal save`, `cal revert`, `cal reset` | Print the calibration, save it to flash, load it from flash again, reset gains and colours |
| `update`, `update install` | Show the update state and ask GitHub again; install the newer version |
| `wifi` | Open the setup hotspot now |
| `wifireset` | Forget the saved network and restart |
| `matrix off` / `matrix on` | Diagnostics: keep the matrix dark while the halo keeps running |
| `halo <r> <g> <b>` / `halo off` | Diagnostics: steady halo colour at full level, e.g. `halo 0 0 255`; `halo off` returns to normal |
| `restart` | Restart |

### Code layout

| File | Content |
| --- | --- |
| `config.h` | Pins, timing, tuning values, colours |
| `main.cpp` | Setup and loop: presence, pause, fading, touch gestures, serial commands |
| `layers.cpp` | What the display shows; layers in priority order, a higher one interrupts a lower one, which then resumes |
| `display.cpp` | Frame buffers, text with umlauts, calibration, current limit |
| `sensors.cpp` | PIR, LDR, DS18B20 (non-blocking), touch gestures |
| `light.cpp` | Brightness points and night threshold: levels from the LDR value, kept in flash |
| `settings.cpp` | Further settings from the web interface, kept in flash (Preferences namespace `set`): display-on time after motion, welcome-back threshold (0 = off), pause length, temperature colour thresholds indoor/outdoor, fade times, how Telegram messages show (run-throughs, repeat, countdown interval, seconds), colours of night light, text, cold/warm, messages and the weather halo. Defaults (`DEF_*`) in `config.h`; stored as arrays to which new entries are only appended. The web section „Feste Werte“ shows the fixed `config.h` values (warnings, intervals, current limit, time zone, hotspot, touch timings) read-only |
| `net.cpp` | Wi-Fi with setup hotspot, time zone and NTP |
| `place.cpp` | Location and regional key in flash |
| `telegram.cpp` | Telegram bot: polling, commands, replies, stored messages (Preferences namespace `tg`); see `docs/telegram.md` |
| `fetch.cpp` | Background task for web requests, HTTPS and JSON |
| `ota.cpp` | Update check against GitHub Releases, signed install, browser upload, rollback |
| `calib.cpp` | Calibration preview and the `p` / `x` command lines (web interface and serial console) |
| `web.cpp` | Web interface http://wolkenpost.local in tabs, each reachable by address (`#msg`, `#pages`, `#light`, `#temp`, `#cal`, `#place`, `#info`): overview (status, update, restart), Telegram messages, page rotation and times, brightness and colours, temperature, calibration, location, fixed values. The settings of `settings.cpp` are split over the tabs in boxes (`SN_GROUPS`/`SC_GROUPS` name the box); each box saves all settings. After an update or a restart (firmware version changed or uptime went down) the page reloads itself, and if GitHub was not checked since the start it asks for a check at once. English by default, switchable to German (top right; kept in flash, Preferences namespace `web`). The page is written in German and an English table in its script translates it, including the firmware's German error messages; new German text needs an entry there. Lists from the firmware are drawn only after `/api/status` has brought the language. The same setting (`uiEnglish()`) picks the display texts in `layers.cpp` (weekdays, welcome, New Year, Wi-Fi and info lines, decimal point); NINA warnings stay German |
| `weather.cpp` | Open-Meteo: current weather, today's min/max, sunrise and sunset |
| `warnings.cpp` | NINA dashboard: DWD and MoWaS warnings, severity levels, headlines cleaned for the font |
| `font.h` | Generated by `tools/gen_font.py`: 5 × 7 and 3 × 5 font with ä ö ü ß ° |

`setup()` and `loop()` are in `main.cpp`; the `.ino` only holds the build notes.

### Location

Location and regional key are personal data of the recipient, so they are not in the repository. Set them once over
the web interface or the serial monitor before the cloud is given away; they stay in flash (Preferences namespace `place`, separate from the
calibration in `wolke`). The regional key (Amtlicher Regionalschlüssel, 12 digits) of a municipality is listed by
Destatis (Gemeindeverzeichnis); the first 5 digits are the district, which is what the NINA dashboard uses.
Later the configuration JSON from the VPS can set both.

### Web requests

`fetch.cpp` runs the requests one after the other in a FreeRTOS task on core 0, so the display loop never waits for
the network. HTTPS uses the root CA bundle of ESP-IDF when the core links it in; otherwise it falls back to HTTPS
without a certificate check and says so at start-up (`[fetch] HTTPS ...`). JSON is parsed from the stream with an
ArduinoJson filter, so the NINA answer needs only a few kB of RAM.

## Updates over the air

The cloud checks GitHub Releases once a day and shows a new version in its web interface (http://wolkenpost.local)
and as a blue pixel on the clock page. It installs only when someone presses the button there. Images must be signed;
a new image that does not get online within 10 minutes rolls back. How to release a version, the signing key and the
test plan: [`../docs/ota.md`](../docs/ota.md).

## Next steps

1. Test commands in the web interface
2. Configuration from the VPS: greetings, birthdays, countdowns, special days, location
3. News headlines
