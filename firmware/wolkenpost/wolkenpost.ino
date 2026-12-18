/*
  Wolkenpost – main firmware (step 2: weather and warnings)
  ---------------------------------------------------------
  The code lives in the other tabs: main.cpp (setup and loop), layers.cpp (what the display
  shows), display.cpp (LEDs, text, calibration), sensors.cpp, net.cpp, fetch.cpp (web requests
  in a background task), weather.cpp (Open-Meteo), warnings.cpp (NINA), place.cpp (location in
  flash). Pins and tuning values are in config.h.

  Board:      ESP32 Dev Module (arduino-esp32 core 3.x)
  Partition:  Tools → Partition Scheme → "Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)"
              Two app slots for updates over the air later, and room for a larger firmware.
              The partition table can only be changed over USB, so set it now.
  Libraries:  Adafruit NeoPixel, OneWire, DallasTemperature, WiFiManager (tzapu), ArduinoJson 7

  Calibration and module layout are read from flash (namespace "wolke"), as saved by
  firmware/hardware_test with "save". Location and regional key are set over the serial console
  ("loc", "ars") and kept in flash (namespace "place"). Serial monitor at 115200 baud, "h" lists
  the commands.
*/
