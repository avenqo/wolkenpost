# Firmware updates over the air (OTA)

Status: **design, not implemented yet.** The version that is given away must already contain the update check;
everything else can follow over the air, the update function itself cannot.

The cloud pulls new firmware from the giver's VPS. Nothing can push to it from outside, because it sits behind
the recipient's router (NAT, no port forwarding).

## Flow

1. **Build:** raise `FW_VERSION` in `firmware/wolkenpost/config.h`, then in the Arduino IDE
   Sketch → Export Compiled Binary (or `arduino-cli compile --output-dir build ...`). The result is `wolkenpost.ino.bin`.
2. **Publish:** copy the `.bin` to an HTTPS folder on the VPS. A small script there writes the manifest with
   version, size and SHA-256 (see below).
3. **Check:** the ESP reads the manifest
   - shortly after boot, once it is online,
   - once a day at a random minute (so a broken release does not hit at a fixed time),
   - on demand: info page (hold 10 s) or serial command `update`.
4. **Download:** if the manifest version is newer than `FW_VERSION`, the image streams over HTTPS into the
   inactive app slot (`Update.begin(size)`, `Update.write()` in chunks, SHA-256 computed on the way with mbedTLS).
   The display keeps running; the halo can show progress. On any error (`Update.abort()`) the running firmware stays.
5. **Switch:** only a complete image whose size and SHA-256 match becomes the boot slot (`Update.end(true)`).
   The restart waits until nobody is present (no motion for 10 min), or at most until 04:00.

## Manifest

`https://<vps>/wolkenpost/manifest.json`

```json
{
  "version": "0.2.0",
  "url": "https://<vps>/wolkenpost/wolkenpost-0.2.0.bin",
  "size": 1183744,
  "sha256": "<64 hex digits>",
  "notes": "weather page"
}
```

Versions are compared as three numbers (major.minor.patch). A manifest with an older version never downgrades;
a downgrade is done by publishing the old code with a higher version number.

## VPS side

- A static folder served over HTTPS (Let's Encrypt), e.g. `/var/www/wolkenpost/` → `https://<vps>/wolkenpost/`.
- Optional: the same per-device token in a request header as for the configuration JSON, so random visitors
  cannot download the image.
- Publish script (sketch):

  ```sh
  #!/bin/sh
  # usage: publish.sh <version> <path to wolkenpost.ino.bin>
  set -e
  v="$1"; bin="$2"; dir=/var/www/wolkenpost
  cp "$bin" "$dir/wolkenpost-$v.bin"
  size=$(stat -c %s "$dir/wolkenpost-$v.bin")
  sha=$(sha256sum "$dir/wolkenpost-$v.bin" | cut -d' ' -f1)
  printf '{ "version": "%s", "url": "https://<vps>/wolkenpost/wolkenpost-%s.bin", "size": %s, "sha256": "%s" }\n' \
    "$v" "$v" "$size" "$sha" > "$dir/manifest.json.tmp"
  mv "$dir/manifest.json.tmp" "$dir/manifest.json"   # atomic: the ESP never sees a half-written manifest
  ```

## Safeguards

| Risk | Safeguard |
| --- | --- |
| Someone serves a foreign image | Server certificate checked against the bundled ISRG Root X1 (Let's Encrypt root, valid to 2035); image checked against the manifest's SHA-256. Signing images with an own key is possible later; for a single gift HTTPS plus hash is enough |
| Download breaks off, power cut during the write | The image goes into the inactive slot; the boot slot changes only after a complete, verified write |
| New firmware boots but cannot fetch the next update (Wi-Fi code broken, crash loop) | Health check with rollback, see below. Without it only USB helps |
| Too large image | `Update.begin(size)` fails before anything is written; the app slot is 1.9 MB |
| Settings lost | NVS is not touched: colour calibration and module layout (`wolke`), Wi-Fi credentials, cached configuration all survive |

### Health check and rollback

A new image counts as good only after it has reached Wi-Fi **and** the VPS (manifest or configuration fetched).

- If that does not happen within 10 minutes, or the image restarts three times in a row before it is confirmed,
  the ESP boots the previous slot again.
- ESP-IDF has this built in (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`, `esp_ota_mark_app_valid_cancel_rollback()`,
  `esp_ota_mark_app_invalid_rollback_and_reboot()`). **To check:** whether the prebuilt Arduino bootloader of core 3.x
  has rollback enabled (`esp_ota_get_state_partition()` returns `ESP_OTA_IMG_PENDING_VERIFY` after an update if so).
- If not, the same with a small record in NVS: before switching, store `pending=1, tries=0`; at every boot of a pending
  image increase `tries`; at 3, or after 10 minutes without the health check passing, set the boot partition back to
  the other slot (`esp_ota_set_boot_partition(esp_ota_get_next_update_partition(NULL))`) and restart; after a passed
  check set `pending=0`.

## Partition scheme

Arduino IDE: Tools → Partition Scheme → **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)**
(`arduino-cli`: `esp32:esp32:esp32:PartitionScheme=min_spiffs`). Two app slots of 1.9 MB; NVS stays at 0x9000,
so calibration and Wi-Fi survive the change. The partition table can only be changed over USB.

## During development

`ArduinoOTA` allows uploads from the IDE over the home network. It is compiled in only with `-D DEV_OTA`
(or a `#define` in `config.h`) and is off in the version for the recipient.

## Test plan before Christmas

1. Publish 0.2.0, device on 0.1.x updates and confirms.
2. Pull the power during the download: device still runs the old version and retries later.
3. Publish an image with a wrong SHA-256 in the manifest: rejected, old version stays.
4. Publish a test image that never connects (a test build that skips `WiFi.begin()`): after 10 minutes the
   device is back on the previous version.
5. Publish an image that crashes at boot: after three restarts back on the previous version.
