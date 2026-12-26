# Wolkenpost

![Wolkenpost](logo/wolkenpost_signatur_quer.png)

A 3D-printed cloud for the wall with an ESP32, a 32 × 8 LED display (4 × WS2812B 8 × 8 modules) and a halo of
26 LEDs around it. It shows time, weather and indoor temperature while someone is near, and interrupts only for
official weather and civil-protection warnings, personal messages, countdowns and a few moments that matter.
Family and friends send messages and countdowns through a Telegram bot; everything else is set in the cloud's own
web interface. It needs no server of its own and no MQTT at home. Greetings, birthdays and news feeds from a JSON
file on a server are planned (see Roadmap).

Made by [luchlabs.de](https://luchlabs.de). The first one was built as a gift for **24 December 2026**.

![Front](docs/images/vorschau.png)

More detail: firmware in [`firmware/README.md`](firmware/README.md), updates over the air in [`docs/ota.md`](docs/ota.md),
messages over Telegram in [`docs/telegram.md`](docs/telegram.md), colour calibration in
[`docs/calibration.md`](docs/calibration.md), wiring in [`docs/wiring.html`](docs/wiring.html), user manual for the recipient (German) in
[`docs/Wolkenpost-Bedienungsanleitung.docx`](docs/Wolkenpost-Bedienungsanleitung.docx) (Word or Pages).

## Status

| Part | State |
| --- | --- |
| Mechanics (front, base, grid, clamps, glued parts) | Front and base printed and joined with hot glue; the corrected frame and clamps are not in the STL files yet, see Open points |
| Schematic | Complete (KiCad, rev 4); no PCB, wired by hand |
| Firmware | Clock, date, indoor temperature, moon after sunset, presence, touch, New Year's Eve, welcome back, weather (Open-Meteo) with weather halo, official warnings (NINA), messages, period messages and countdowns over a Telegram bot. Web interface (http://wolkenpost.local) with all settings (location, brightness, times, colours, messages), colour calibration and signed updates from GitHub Releases on button press |
| Server side (JSON, feeds) | Concept only |

## Conventions

- Code, code comments, READMEs and docs are in English; only the user manual is German. Text shown on the display is German or English (the language setting of the web interface); NINA warnings are always German.
- Parts that are already printed (front and base) are not changed without asking first.
- No personal data of the recipient in the repository (name, town, location keys, name of the Telegram bot).
  Those live only in the flash of the cloud, set in the web interface.

## Hardware

| Part | Notes |
| --- | --- |
| ESP32 DevKit (ESP32-WROOM-32D), 52 × 28.8 mm | Controller, Wi-Fi; 4 MB flash, **no PSRAM** |
| 4 × WS2812B-64 (8 × 8) modules | 32 × 8 pixel display behind a 0.8 mm white window and a grey light grid |
| WS2812B strip, 26 LEDs | Halo, in a groove around the base |
| 74AHCT125 | Level shifter 3.3 V → 5 V for both LED data lines |
| AM312 PIR | Presence |
| GL5528 LDR + 10 kΩ | Ambient light |
| DS18B20 + 4.7 kΩ | Indoor temperature, on a short lead outside the cloud |
| TTP223 module | Touch spot behind the front |
| 5 V supply, 2 A, 5 A fuse, 1000 µF capacitor | Measured on the built cloud: 0.7 A at brightness 14, less than 1 A at 60. The firmware limits the LEDs to an estimated 2 A |

### Pin map (fixed)

| Function | GPIO | Notes |
| --- | --- | --- |
| Matrix data | 5 | through 74AHCT125 gate A and 330 Ω |
| Halo data | 18 | through 74AHCT125 gate B and 330 Ω |
| PIR AM312 | 27 | high while motion |
| LDR GL5528 | 34 | ADC1, LDR to 3.3 V, 10 kΩ to GND: brighter = higher |
| DS18B20 | 4 | single TO-92 part, 4.7 kΩ pull-up, on a lead outside the cloud |
| TTP223 | 32 | high while touched |

VIN = 5 V. The LEDs run from the separate 5 V supply. Never power them from USB: at full white the USB supply sags
and the ESP32 browns out.

Module layout of the built cloud: `MODULE_ORDER {3, 2, 1, 0}`, `MODULE_ROT {2, 2, 2, 2}` (90° steps), no mirror.

Full schematic: [`hardware/wolke_schaltplan.pdf`](hardware/wolke_schaltplan.pdf); wiring notes and parts list:
[`docs/wiring.html`](docs/wiring.html).

## Repository layout

```
3d/          wolke.scad (parametric OpenSCAD model) and the STL files to print, including the back cover
  glued/       blue touch ring, blue contour line, Wolkenpost sign (white/blue/grey)
hardware/    KiCad project (wolke.kicad_pro/.kicad_sch), PDF export wolke_schaltplan.pdf, gen_sch.py (generates the schematic)
firmware/    wolkenpost: main firmware; hardware_test: checks every LED and sensor, sets layout and calibration;
             matrix_test: early test for one 8 × 8 module; tools/gen_font.py: builds font.h;
             tools/release.sh: builds, signs and publishes a release
logo/        Wolkenpost logo as PNG (all rights reserved), gen_signatur.py, Nunito font (SIL OFL)
docs/        ota.md (updates and releases), telegram.md (messages over Telegram), calibration.md (colour calibration how-to),
             Wolkenpost-Bedienungsanleitung.docx (user manual, German), wiring page and images
calibration.txt  first calibration values of the built cloud (`p` and `x` lines, 18 Dec 2026), as an example
```

Not in the repository (see `.gitignore`): `3d/exports/`, `3d/slicer/`, `3d/tests/` (first-layer and display-window test prints),
`anycubic_slicer/` (slicer projects) and `dist/` (signed firmware images).

## Firmware

### Build

```sh
arduino-cli compile -b esp32:esp32:esp32:PartitionScheme=min_spiffs firmware/wolkenpost
arduino-cli upload  -b esp32:esp32:esp32:PartitionScheme=min_spiffs -p <port> firmware/wolkenpost
```

- Core arduino-esp32 4.0.0 (signed updates; `build_opt.h` defines `UPDATE_SIGN`). Libraries: Adafruit NeoPixel, OneWire, DallasTemperature, WiFiManager (tzapu), ArduinoJson 7.
- Partition scheme **min_spiffs** (two 1.9 MB app slots) is required: the firmware is about 1.5 MB, too large for the default scheme.
- Serial monitor 115200 baud, `h` lists the commands.

### Architecture (`firmware/wolkenpost`)

- The `.ino` holds only build notes; all code is in `.cpp`/`.h` with explicit prototypes.
- `main.cpp`: loop at 50 fps; presence (PIR/touch, 10 min timeout), 1 h pause, fade, touch gestures, serial console.
- `layers.cpp`: display layers in priority order. The first active layer draws the display; an interrupted layer keeps
  its state and resumes. The halo is asked separately in the same order; `main.cpp` crossfades it with the night light, which shows only
  while the display is off and it is dark.
  Order in the code, highest first: info, warning, New Year's Eve, end of a countdown (last minute and greeting),
  Telegram message, countdown, welcome back, base rotation (with Telegram period messages as a page). Still to come:
  birthday, special day, news. The numbers in the comments of `layers.h` are those of the feature concept, not this order.
- `display.cpp`: `fb[32*8]` and `halo[26]` are drawn at full intensity; `show(dispLevel, haloLevel)` applies the colour
  calibration, the levels and the current limit. Text: UTF-8 in, `BIG` 5 × 7 and `SMALL` 3 × 5 proportional fonts
  with ä ö ü ß °; other characters become `?` (`fontClean()` prepares outside text: plain quotes, no accents, no emojis). `Scroller` resumes without jumping.
- `sensors.cpp`: everything non-blocking (DS18B20 with `setWaitForConversion(false)`).
- `light.cpp`: brightness points and night threshold, LDR value to display and halo level (flash namespace `light`).
- `settings.cpp`: further settings from the web interface, times, thresholds, fades and colours (flash namespace `set`).
- `net.cpp`: WiFiManager in non-blocking mode, hotspot "Wolke-Setup"; NTP with `CET-1CEST,M3.5.0,M10.5.0/3`.
- `fetch.cpp`: web requests one after the other in a task on core 0; `weather.cpp` (Open-Meteo) and `warnings.cpp`
  (NINA) hand their results to the display under a spinlock.
- `telegram.cpp`: Telegram bot polled every 10 min from the fetch task; token and allowed chat IDs only in flash
  (namespace `tg`), set in the web interface. See [`docs/telegram.md`](docs/telegram.md).
- `place.cpp`: coordinates and regional key in flash (namespace `place`), set in the web interface or with the serial
  commands `loc` and `ars`.
- `calib.cpp`: calibration preview (test colour on selected modules, ends 5 min after the last request) and the
  command lines `p` / `x` shared with the hardware test, for the web interface and the serial console.
- `web.cpp`: web server in the main loop while online (stops while the setup hotspot uses port 80), mDNS `wolkenpost.local`.
- `ota.cpp`: update check in the fetch task, install on request only, signature check (`ota_key.h`), rollback unless
  the new image gets online within 10 min. Releases: `firmware/tools/release.sh --publish`, see `docs/ota.md`.
- Rules: nothing may block the loop for more than a few ms; HTTPS requests one after the other (no PSRAM);
  new tuning values go into `config.h`.

### Flash data shared with `hardware_test`

Preferences namespace `wolke`, written by `hardware_test` (`save`) and by the web interface (gains and colours,
never the layout), read by `display.cpp`. Keep the format compatible:

| Key | Content |
| --- | --- |
| `pix` | 768 bytes: R, G, B gain per LED, by chain index (255 = unchanged; gains only darken) |
| `pan` | 12 bytes: R, G, B gain per panel, by chain position; the set for the bright level |
| `pan_lo` | 12 bytes: the same for the dark level (web interface only, since 0.2.10; missing = copy of `pan`) |
| `callv` | 2 bytes: display level of the dark and the bright set (web interface only; missing = 12 and 120) |
| `order` | 4 bytes: chain position per place, left to right |
| `rot` | 4 bytes: rotation per place, 0..3 |
| `mirror` | bool |
| `col` | 12 bytes: R, G, B of the clock, date, moon and indoor temperature colours (web interface only; defaults `DEF_*` in `config.h`; 9 bytes without the indoor colour before 0.2.11 still load) |

Without saved data the firmware uses the layout defaults from `config.h` and no colour calibration.
How to calibrate: [`docs/calibration.md`](docs/calibration.md).

### Testing

- Serial commands simulate touch (`tap`, `dtap`, `hold3`, `hold10`), motion (`pir`, `away <h>`), time
  (`settime 2026-12-31 23:58:50`), weather (`wx test 95 18`) and warnings (`warn test 3 <text>`).
- Display code (`display.cpp`, `layers.cpp`) also builds on a PC with small stubs for Arduino, NeoPixel and Preferences,
  which is handy for rendering frames to images and checking layouts without hardware (the stubs are not in the
  repository yet).
- `firmware/tools/gen_font.py <Adafruit GFX src folder>` regenerates `font.h` (fonts are BSD-licensed, notices kept).

## Roadmap

1. ~~Updates over the air~~ done in 0.2.0 (web interface, GitHub Releases, signed, button press), in use on the
   cloud since 0.2.1; see [`docs/ota.md`](docs/ota.md). Next: test commands in the web interface.
2. ~~Weather (Open-Meteo)~~ done: weather page, halo colour by weather code, snow and thunderstorm effects, moon page
   after real sunset. Still open: sunrise and sunset fades.
3. Configuration JSON from the VPS (every 15 min, HTTPS with per-device token, `If-None-Match`/ETag, last valid copy in
   LittleFS): greetings, birthdays with automatic 7-day countdown, countdowns, special days, settings.
4. ~~Official warnings from the NINA dashboard~~ done (every 5 min, DWD and MoWaS, level 2 and higher interrupts,
   level 1 only as an icon, halo in the severity colour, dim and steady while nobody is present). Warnings never depend
   on the VPS. The regional key is set in the web interface (or over the serial console); later it can come from the JSON.
5. ~~Messages without a server~~ done in 0.2.11: Telegram bot, direct messages every few min until tapped, until 23:59 at most
   (sender gets „read“; per-chat prefix since 0.2.12),
   period messages as a page, countdowns about hourly with a greeting and fireworks at zero (0.2.16); see [`docs/telegram.md`](docs/telegram.md).
6. News headlines: the VPS condenses RSS feeds into `headlines`; the ESP limits them per feed and day.
7. VPS script: reads the source JSON, fetches feeds, derives district key and coordinates from the municipality key,
   writes the file the cloud downloads.

## Parts to print

| Part | File | Qty | Colour | Notes |
| --- | --- | --- | --- | --- |
| Front | `3d/front.stl` | 1 | white | 388 × 189 × 18 mm, needs a bed of at least 400 mm; visible face on the bed |
| Base | `3d/sockel.stl` | 1 | white | carries the halo strip and the two keyholes |
| Grid | `3d/gitter.stl` | 4 | grey | one per LED module; white lets light bleed into neighbouring cells |
| Clamp | `3d/klemme.stl` | 4 | any | one per LED module |
| Back cover | `3d/rueckdeckel.stl` | 1 | any | 359 × 160 × 11 mm, for the back of the base |
| Touch holder | `3d/touch_halter.stl` | 1 | any | holds the TTP223 module behind the touch spot |
| Touch ring | `3d/glued/einlage_ring.stl` | 1 | blue | glued flush into the recess at the touch spot |
| Contour line | `3d/glued/Wolkenpost-Kontur_3mm.stl` | 1 | blue | 0.6 mm thick, glued onto the front, about 5 mm inside the edge |
| Sign | `3d/glued/Wolkenpost-Schild_*.stl` | 1 set | white, blue, grey | load as one object with three parts; logo license applies |

Front, base, grid and clamp can be re-exported from `3d/wolke.scad` by setting `teil` (or using the Customizer).
For printers with a bed under 400 mm, set `geteilt = true`: front and base are split in halves joined with straps (`lasche`).

## Small parts

Electronic parts are listed in [`docs/wiring.html`](docs/wiring.html). In addition:

| Item | Qty | For |
| --- | --- | --- |
| Self-tapping screw M3 × 8 (or 2.5–3 mm plastic screw) | 8 | clamps into the screw bosses (core hole 2.6 mm, 8 mm deep) |
| Screw for the wall, shank ≤ 4.5 mm, head ≤ 9 mm, with wall plug | 2 | keyholes in the base |
| Cable tie, ≤ 3.6 mm wide | 2 | ESP32 on its supports |
| Wago 221 5-way | 2 | +5 V and GND star point |
| Wire 0.75 mm², 0.5 mm², 0.14–0.25 mm² | – | supply, modules and strip, data and sensors |
| Thin superglue or thin double-sided tape | – | touch ring, contour line, sign |
| Hot glue | – | PIR, LDR, TTP223 and DS18B20 lead |

## Assembly

1. Glue the blue ring into the recess at the touch spot and the contour line onto the front; add the sign if wanted.
2. Insert the four grids into the display pocket, then the LED modules, LEDs facing the grid.
   Centre each module over its grid and screw on the clamps.
3. Fit the PIR lens into its tube, the LDR into the blind hole and the TTP223 into its holder (sensor pad towards the front).
4. Fix the ESP32 on its two supports with cable ties, USB side towards the open end.
5. Wire as in [`docs/wiring.html`](docs/wiring.html): power in a star from the distribution block to every module and
   to both ends of the halo strip; data in series M1 OUT → M2 IN …; halo data at the start only.
6. Lay the halo strip into the groove of the base; strip, power lead and DS18B20 lead leave through the notch at the
   bottom. The DS18B20 hangs 10–15 cm below the cloud, away from the LED heat.
7. Hang the base on two screws, then fit the front onto the base flange.

## Open points

- **Front–base connection:** the base flange sits in a stepped stop inside the front; there are no clips or screws yet.
- **Power inlet:** connector or cable type through the notch in the base is not fixed yet.
- **Corrected front and clamps missing:** `3d/front.stl`, `3d/klemme.stl` and `3d/wolke.scad` are still the first version.
  On that front the ledges over the grid pocket had to be milled off. The correction shown in
  [`docs/images/klemme_schnitt.png`](docs/images/klemme_schnitt.png) (straight display-frame wall, clamps with centring
  fingers) is not in these files and has not been printed.
- **OpenSCAD model behind the STLs:** `3d/wolke.scad` does not yet contain the touch holder, the touch ring, the
  contour line, the sign or the back cover, and `3d/signatur_2d.scad` is not in the repository; those STLs cannot be
  regenerated from here yet.

## Regenerating files

| What | How |
| --- | --- |
| User manual as PDF | The .docx is the only source. Install `logo/fonts/Nunito-Regular.ttf` and `Nunito-Bold.ttf`, open it in Word or Pages, replace `@BOTNAME` by the name of the bot, export as PDF. Keep that copy and the PDF out of the repository |
| STL files | OpenSCAD 2021+: `openscad -o 3d/front.stl -D 'teil="front"' 3d/wolke.scad` |
| Schematic | `python3 hardware/gen_sch.py` (needs the KiCad symbol libraries; set `KICAD_SYMBOL_DIR` if not found) |
| Logo outlines for the sign | `pip install fonttools brotli shapely numpy`, then `python3 logo/gen_signatur.py` (writes `3d/signatur_2d.scad`) |
| Display font | `python3 firmware/tools/gen_font.py <Adafruit GFX src folder>` |

## License

MIT, see [`LICENSE`](LICENSE). This covers the code, the OpenSCAD model, the STL files, the schematic and the documentation.

Exceptions:
- **Wolkenpost name and logo:** all rights reserved, see [`logo/LICENSE.md`](logo/LICENSE.md). This includes the sign files
  `3d/signatur_2d.scad` and `3d/glued/Wolkenpost-Schild_*.stl`. If you build your own cloud, leave the sign off
  or make your own.
- **Nunito font** in `logo/fonts`: SIL Open Font License 1.1 (`logo/fonts/OFL.txt`).
- **Display fonts** in `firmware/wolkenpost/font.h`: from Adafruit GFX, BSD licence (notices in the file).
