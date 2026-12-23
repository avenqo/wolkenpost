# Calibrating the display

WS2812B modules from different batches, and even single LEDs on one module, differ in brightness and tint.
Behind the white window this shows as one module looking bluer or brighter than its neighbour, or a single
cell that stands out. The main firmware applies correction gains from flash to every frame.

Gains go from 0 to 255; 255 leaves a channel unchanged. **Gains can only darken**, so the dimmest module or the
most strongly tinted one sets the reference and the others are brought down to it.

Everything is stored in the Preferences namespace `wolke` (format in the [README](../README.md#flash-data-shared-with-hardware_test)).
There are two ways to set the gains; both use the same data.

## In the web interface (main firmware)

Open http://wolkenpost.local (or the IP from the info page), tab "Kalibrierung" (direct link: http://wolkenpost.local/#cal).
Switching to any other tab ends the preview.

1. **Vorschau**: pick a test colour (Uhrzeit, Datum, Mond, Raumtemperatur, Weiß, Rot, Grün, Blau). The four display colours
   are set under "Farben der Anzeige" further down; Raumtemperatur is the indoor temperature between the cold and warm thresholds. The cloud shows it on the
   ticked modules instead of the normal pages, and goes back to normal 5 minutes after the last change, or with "Aus".
2. **Module in der Vorschau**: tick two neighbours to compare them (method as in section 3 below: one channel at a time).
3. **Helligkeit**: the main firmware runs at about 24–160 by day and 4 at night; judge at 60–100.
4. **Modulwerte gelten für: Dunkel / Hell**: the modules shift colour differently with brightness, so the module gains
   exist twice, for display level 12 (`CAL_LEVEL_DARK`) and 120 (`CAL_LEVEL_BRIGHT`). The firmware interpolates between
   the two sets by the current level (below 12 the dark set, above 120 the bright set). Picking a set jumps the preview to
   its level; match the modules there, then do the other set.
   The two levels (default 12 and 120) can be changed next to the set buttons ("Stufe dunkel", "Stufe hell"); dark must
   stay below bright, and they are saved with the calibration.
   A calibration from before 0.2.10 becomes the bright set and
   the dark set starts as a copy of it. Pixel gains are one set for all levels. `p` lines and the export show the chosen set.
   The export and hardware_test's `save` cover only one set: export both sets for a backup, and match the dark set again
   after saving from the hardware test.
5. **Modul 1–4, R/G/B**: the sliders change the module gains live. "Uhrzeit" and "Mond" show the colours the
   cloud actually uses, which is where differences between modules are easiest to see (the moon sits on modules 2 and 3).
6. **Farben der Anzeige**: the clock, date, moon and indoor temperature colours themselves can be changed here.
7. **Einzelne Pixel**: a 32 × 8 grid as seen from the front. Tapping a cell marks that pixel (it blinks on the cloud;
   the preview turns on for it) and shows three sliders (R, G, B, 255 = unchanged) for it. Moving a slider applies the
   gain at once; the pixel stays marked but glows steadily in the set colour while sliding (it blinks again 3 s after the
   last change), so it can be compared with its neighbours. Slider changes go out one request at a time. "Pixel zurücksetzen" sets it back to 255 255 255. Cells that already have their own gains are drawn in
   that colour. Below, a read-only field lists every adjusted pixel as `x <column> <row> <r> <g> <b>` lines, to copy
   as a backup (pasting them back goes through step 8).
8. **Alle Werte als Befehle** (folded): the same `p` and `x` lines as in the hardware test for all gains. The field
   shows the current values, so it doubles as an export; paste old notes and press "Übernehmen".
9. **Speichern** writes gains and colours to flash. Until then every change is lost at the next restart;
   "Verwerfen" goes back to what is in flash, "Alles zurücksetzen" sets all gains to 255 and the default colours.

The serial console of the main firmware understands the same lines (`p 2 165 210 210`, `x 5 3 200 255 255`; `x 5 3` alone marks the pixel for the web preview) plus
`cal` (print), `cal save`, `cal revert` and `cal reset`.

## With the hardware test

The hardware test can also write the gains, together with the module layout. Every command is one line in the
serial monitor: type it including its numbers or letters, separated by spaces, then press Enter. `c w` means c,
space, w, Enter, not two separate inputs.

### What you need

- The assembled cloud with the front on, hanging or standing in the place and light where it will be used.
- The LEDs on the 5 V supply (not USB), the ESP32 on USB.
- Arduino IDE or `arduino-cli`, serial monitor at 115200 baud with line ending "Newline".

### 1. Flash the hardware test

```sh
arduino-cli compile -b esp32:esp32:esp32:PartitionScheme=min_spiffs firmware/hardware_test
arduino-cli upload  -b esp32:esp32:esp32:PartitionScheme=min_spiffs -p <port> firmware/hardware_test
arduino-cli monitor -p <port> -c baudrate=115200
```

Use the same partition scheme as the main firmware. The flash data survive uploading either sketch; only
"Erase All Flash Before Sketch Upload" deletes them.

At start the test loads what is already saved (`[INFO] layout and calibration loaded from flash`), so you can
continue an earlier calibration.

### 2. Check the layout

1. Type `2`. Expected: "1 2 3 4" readable from left to right and a red pixel in the top-left corner of every module.
2. If not: `1` shows the chain order; then `o 2143` (the numbers from test 1, left to right), `r` / `r 3` to rotate,
   `m` to mirror. The built cloud uses order `{3, 2, 1, 0}` (shown as `o 4321`), rotation 2 for every module, no mirror.

### 3. Find the lever: compare two modules channel by channel

A tint is hard to judge, the brightness of one pure colour is easy. So compare the modules one colour at a time,
two at a time, and the channel that differs is the one to correct.

1. `clear` (start without corrections), then `v 23`: only the modules at places 2 and 3 light up.
2. `c r`: both modules red. Which one is brighter, or are they equal? Then the same with `c g` and `c b`.
   Write it down, e.g. "red equal, green equal, blue: 2 clearly brighter".
3. Gains only darken, so the dimmer module is the reference for that channel. Lower the same channel on the
   brighter module until both look equal, still in that colour: e.g. in `c b` type `p 2 b-10` and repeat.
4. Repeat for every channel where they differ, then the next pair: `v 12`, `v 34`. Finish with `v` (all four).
5. Only now look at `c w` and `c k`: if all four match in red, green and blue, they also match in white.

If one channel differs a lot *inside* a module (single pixels much brighter in one colour), that is LED scatter,
not a module difference; see section 5 (single pixels) or accept it.

### 4. Match the modules by tint (shortcut)

You do not need to work out numbers. Start from a preset, then nudge one colour at a time and look.
The place counts 1–4 from left to right as seen from the front; `a` means all four modules.

1. Type `c`. All 256 pixels show the same white with the current gains applied.
2. Set a realistic brightness with `+` / `-`. The main firmware runs at about 24–160 by day and 4 at night;
   judge at a mid level, about 60–100, and check again at a low one.
3. **Less blue for all modules.** WS2812B white is bluish. Start with `p a 255 235 190`, then step with
   `p a b-10` or `p a b+10` until the white looks neutral to slightly warm.
4. **Match each module to its neighbours.** Look at one module at a time and step only that one:

   | The module looks … | Type (example for module 3) |
   | --- | --- |
   | bluer than the others | `p 3 b-10` |
   | greener or more cyan | `p 3 g-10` |
   | pinker or more violet | `p 3 r-10` (or `b-10` if it is violet) |
   | yellower or warmer | `p 3 b+10` (if blue is below 255), otherwise lower `r` and `g` a little: `p 3 r-5 g-5` |
   | brighter overall | `p 3 r-10 g-10 b-10` |

   Several steps fit in one line, e.g. `p 3 g-10 b-20`. Without a number the step is 10. Each command prints the new
   values. `p 3` alone shows them.
5. Look from a few metres away; the eye judges tint better than a phone camera, which adds its own white balance.
6. Check the colours the cloud actually uses: `c k` (warm clock colour) and `c t` (text colour). Each is one line:
   c, space, letter, Enter. Warm white matters most, because the clock is shown most of the time.
7. Absolute values also work: `p 2 255 230 200` sets module 2, `p a 255 235 190` all modules.

The gains follow the module, not the place: if you change the order with `o` afterwards, each module keeps its gain.

### 5. Single pixels (optional)

Only needed if one cell stands out against its neighbours.

1. `x <x> <y>` marks a pixel: it blinks in the calibration view. `x` counts 0–31 from the left, `y` 0–7 from the top.
   Move the mark until it sits on the cell you mean.
2. `x <x> <y> <r> <g> <b>` sets its gain, e.g. `x 17 4 220 235 255`. The mark stops blinking.
3. Pixel gains multiply with the module gain. On start the firmware moves whatever all 64 pixels of a module share into the module gain (the brightest pixel per channel becomes 255), so the module sliders always show the real module dimming and the pixel list only real single-pixel corrections; the light itself does not change.

### 6. Save and check

1. `s` prints the layout and all gains. Copy the output into a note: it is the only backup besides the flash.
2. `save` writes everything to flash. Expected: `[ OK ] layout and calibration saved`.
3. Flash the main firmware (`firmware/wolkenpost`). Its serial log at start shows
   `[disp] from flash: pixel gains yes, module gains yes` and the gains of each module.
4. Look at clock and date by day and at night. If something is off, flash the hardware test again, adjust, `save`.

## Other commands

| Command | Effect |
| --- | --- |
| `load` | Reload layout and gains from flash, dropping unsaved changes |
| `clear` | All gains back to 255 in RAM; `save` afterwards makes it permanent |
| `0`–`9` | Leave the calibration view for one of the hardware tests (the touch spot does the same) |

## Restore from a note

Set the layout as in step 2 (for the built cloud: `o 4321`, rotation 2 on every module). Then type the `p …` and
`x …` lines printed by `s` back in as they are, and `save`.
