# Calibrating the display

WS2812B modules from different batches, and even single LEDs on one module, differ in brightness and tint.
Behind the white window this shows as one module looking bluer or brighter than its neighbour, or a single
cell that stands out. The hardware test can store correction gains in flash; the main firmware applies them
to every frame.

Everything is stored in the Preferences namespace `wolke` (format in the [README](../README.md#flash-data-shared-with-hardware_test)).
Every command is one line in the serial monitor: type it including its numbers or letters, separated by spaces,
then press Enter. `c w` means c, space, w, Enter, not two separate inputs.

Gains go from 0 to 255; 255 leaves a channel unchanged. **Gains can only darken**, so the dimmest module or the
most strongly tinted one sets the reference and the others are brought down to it.

## What you need

- The assembled cloud with the front on, hanging or standing in the place and light where it will be used.
- The LEDs on the 5 V supply (not USB), the ESP32 on USB.
- Arduino IDE or `arduino-cli`, serial monitor at 115200 baud with line ending "Newline".

## 1. Flash the hardware test

```sh
arduino-cli compile -b esp32:esp32:esp32:PartitionScheme=min_spiffs firmware/hardware_test
arduino-cli upload  -b esp32:esp32:esp32:PartitionScheme=min_spiffs -p <port> firmware/hardware_test
arduino-cli monitor -p <port> -c baudrate=115200
```

Use the same partition scheme as the main firmware. The flash data survive uploading either sketch; only
"Erase All Flash Before Sketch Upload" deletes them.

At start the test loads what is already saved (`[INFO] layout and calibration loaded from flash`), so you can
continue an earlier calibration.

## 2. Check the layout

1. Type `2`. Expected: "1 2 3 4" readable from left to right and a red pixel in the top-left corner of every module.
2. If not: `1` shows the chain order; then `o 2143` (the numbers from test 1, left to right), `r` / `r 3` to rotate,
   `m` to mirror. The built cloud uses order `{3, 2, 1, 0}` (shown as `o 4321`), rotation 2 for every module, no mirror.

## 3. Match the modules

1. Type `c` (or `c w`). All 256 pixels show the same white with the current gains applied.
2. Set a realistic brightness with `+` / `-`. The main firmware runs at about 24–160 by day and 4 at night;
   judge at a mid level, about 60–100, and check again at a low one.
3. Compare the four modules and pick the reference: the one that is dimmest, or whose tint you like best.
4. Lower the other modules with `p <place> <r> <g> <b>`. The place counts 1–4 from left to right as seen from the front.
   Examples:
   - module 2 is too blue: `p 2 255 255 225`
   - module 4 is brighter overall: `p 4 230 230 230`
   - `p 2` alone prints the current gain of place 2.
5. Change in small steps (10–20) and look from a few metres away; the eye judges tint better than numbers.
6. Check the colours the cloud actually uses: `c k` (warm clock colour) and `c t` (text colour), then `c r`, `c g`, `c b`.
   Each is one line: c, space, letter, Enter.
   Warm white matters most, because the clock is shown most of the time.

The gains follow the module, not the place: if you change the order with `o` afterwards, each module keeps its gain.

## 4. Single pixels (optional)

Only needed if one cell stands out against its neighbours.

1. `x <x> <y>` marks a pixel: it blinks in the calibration view. `x` counts 0–31 from the left, `y` 0–7 from the top.
   Move the mark until it sits on the cell you mean.
2. `x <x> <y> <r> <g> <b>` sets its gain, e.g. `x 17 4 220 235 255`. The mark stops blinking.
3. Pixel gains multiply with the module gain.

## 5. Save and check

1. `s` prints the layout and all gains. Copy the output into a note: it is the only backup besides the flash.
2. `save` writes everything to flash. Expected: `[ OK ] layout and calibration saved`.
3. Flash the main firmware (`firmware/wolkenpost`). Its serial log at start shows
   `[disp] calibration and layout loaded from flash`.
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
