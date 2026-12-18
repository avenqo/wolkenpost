# Wall cloud (Wolkenpost) – KiCad schematic

- `wolke.kicad_pro` / `wolke.kicad_sch`: KiCad project, schematic rev 4 (2026-11-23). Opens in KiCad 7 or newer;
  all symbols are embedded in the schematic, no extra libraries needed. Footprints are not assigned (no PCB).
- `wolke_schaltplan.pdf`: PDF export of the same schematic.
- `gen_sch.py`: Python script that generates `wolke.kicad_sch`. Edit it and run `python3 gen_sch.py` to regenerate (needs the KiCad symbol libraries; set `KICAD_SYMBOL_DIR` if they are not in `/usr/share/kicad/symbols`).

Contents: ESP32 DevKit (WROOM-32D), 74AHCT125 level shifter, 4× WS2812B-64 modules, WS2812B halo strip (53 LEDs),
AM312 PIR, GL5528 LDR, DS18B20, TTP223, 5 V supply with fuse and 1000 µF capacitor.
Pins: GPIO5 matrix, GPIO18 halo, GPIO27 PIR, GPIO34 LDR, GPIO4 DS18B20, GPIO32 TTP223.
