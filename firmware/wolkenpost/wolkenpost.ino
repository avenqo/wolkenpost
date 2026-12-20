/*
  Wolkenpost – main firmware (step 3: web interface and updates)
  ---------------------------------------------------------
  The code lives in the other tabs: main.cpp (setup and loop), layers.cpp (what the display
  shows), display.cpp (LEDs, text, calibration), sensors.cpp, light.cpp (brightness), net.cpp, fetch.cpp (web requests
  in a background task), weather.cpp (Open-Meteo), warnings.cpp (NINA), place.cpp (location in
  flash), web.cpp (web interface), ota.cpp (updates). Pins and tuning values are in config.h.

  Board:      ESP32 Dev Module (arduino-esp32 core 4.0.0; build_opt.h turns on signed updates)
  Partition:  Tools → Partition Scheme → "Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)"
              Two app slots for updates over the air (docs/ota.md), and room for a larger firmware.
              The partition table can only be changed over USB, so set it now.
  Libraries:  Adafruit NeoPixel, OneWire, DallasTemperature, WiFiManager (tzapu), ArduinoJson 7

  Calibration and module layout are read from flash (namespace "wolke"), as saved by
  firmware/hardware_test with "save". Location and regional key are set in the web interface
  (http://wolkenpost.local) or over the serial console ("loc", "ars") and kept in flash (namespace "place"). Serial monitor at 115200 baud, "h" lists
  the commands.
*/
