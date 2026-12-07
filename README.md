# Wolkenpost

![Wolkenpost](logo/wolkenpost_signatur_quer.png)

A 3D-printed cloud for the wall with a 32 × 8 LED display and a halo of light around it. It shows time,
weather and indoor temperature while someone is near, and interrupts only for official weather and
civil-protection warnings, personal greetings, countdowns and a few moments that matter.
Greetings, countdowns and news feeds are maintained remotely in a JSON file on a server, so the cloud
needs no app and no MQTT at home.

Made by [luchlabs.de](https://luchlabs.de).

![Front](docs/images/vorschau.png)

## Status

| Part | State |
| --- | --- |
| Mechanics (front, base, grid, clamps, glued parts) | First front printed; frame and clamps corrected since, see Open points |
| Schematic | Complete (KiCad, rev 5); no PCB, wired by hand |
| Firmware | Test sketch for one LED module only; main firmware not written yet |
| Server side (JSON, feeds) | Concept only |

## Hardware

| Part | Notes |
| --- | --- |
| ESP32 DevKit (ESP32-WROOM-32D), 52 × 28.8 mm | Controller, Wi-Fi |
| 4 × WS2812B-64 (8 × 8) modules | 32 × 8 pixel display behind a 0.8 mm white window and a grey light grid |
| WS2812B strip, 53 LEDs (≈ 89 cm, 60/m) | Halo, in a groove around the base |
| 74AHCT125 | Level shifter 3.3 V → 5 V for both LED data lines |
| AM312 PIR | Presence |
| GL5528 LDR + 10 kΩ | Ambient light |
| DS18B20 + 4.7 kΩ | Indoor temperature, on a short lead outside the cloud |
| TTP223 module | Touch spot behind the front |
| 5 V supply, 4–6 A, 5 A fuse, 1000 µF capacitor | Firmware limits LED current to 3 A |

Pin map: GPIO5 matrix data, GPIO18 halo data, GPIO27 PIR, GPIO34 LDR, GPIO4 DS18B20, GPIO32 TTP223,
VIN = 5 V. Full schematic and wiring notes: [`hardware/wolkenpost_schematic.pdf`](hardware/wolkenpost_schematic.pdf)
and [`docs/wiring.html`](docs/wiring.html).

## Repository layout

```
hardware/    KiCad project (wolkenpost.kicad_pro/.kicad_sch), PDF export, gen_sch.py (generates the schematic)
mechanics/   wolke.scad (parametric OpenSCAD model), signatur_2d.scad (logo outlines), STL exports, print tests
  stl/         front, sockel (base), gitter (grid, 4×), klemme (clamp, 4×)
  stl/glued/   blue touch ring, blue contour line, Wolkenpost sign (white/blue/grey)
  tests/       first-layer and display-window test prints
logo/        Wolkenpost logo as PNG (all rights reserved), gen_signatur.py, Nunito font (SIL OFL)
firmware/    matrix_test: Arduino sketch to test one 8 × 8 module
docs/        wiring page and images
```

## Parts to print

| Part | File | Qty | Colour | Notes |
| --- | --- | --- | --- | --- |
| Front | `stl/front.stl` | 1 | white | 388 × 189 × 18 mm, needs a bed of at least 400 mm; visible face on the bed |
| Base | `stl/sockel.stl` | 1 | white | carries the halo strip and the two keyholes |
| Grid | `stl/gitter.stl` | 4 | grey | one per LED module; white lets light bleed into neighbouring cells |
| Clamp | `stl/klemme.stl` | 4 | any | one per LED module |
| Touch ring | `stl/glued/einlage_ring.stl` | 1 | blue | glued flush into the recess at the touch spot |
| Contour line | `stl/glued/aufkleber_kontur.stl` | 1 | blue | glued onto the front, 6 mm inside the edge |
| Sign | `stl/glued/schild_*.stl` | 1 set | white, blue, grey | load as one object with three parts; logo license applies |
| Print tests | `tests/*.stl` | – | – | optional: first layer and display window |

Each part can be re-exported from `mechanics/wolke.scad` by setting `teil` (or using the Customizer).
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
   Screw on the clamps; their ribs centre each module over its grid.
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
- **Untested:** the corrected front (straight display-frame wall) and the clamps with centring ribs have not been
  printed yet. On the first front the ledges over the grid pocket had to be milled off.

## Regenerating files

| What | How |
| --- | --- |
| STL files | OpenSCAD 2021+: `openscad -o stl/front.stl -D 'teil="front"' wolke.scad` |
| Schematic | `python3 hardware/gen_sch.py` (needs the KiCad symbol libraries; set `KICAD_SYMBOL_DIR` if not found) |
| Logo outlines for the sign | `pip install fonttools brotli shapely numpy`, then `python3 logo/gen_signatur.py` |

## License

MIT, see [`LICENSE`](LICENSE). This covers the code, the OpenSCAD model, the STL files, the schematic and the documentation.

Exceptions:
- **Wolkenpost name and logo:** all rights reserved, see [`logo/LICENSE.md`](logo/LICENSE.md). This includes the sign files
  `mechanics/signatur_2d.scad` and `mechanics/stl/glued/schild_*.stl`. If you build your own cloud, leave the sign off
  or make your own.
- **Nunito font** in `logo/fonts`: SIL Open Font License 1.1 (`logo/fonts/OFL.txt`).
