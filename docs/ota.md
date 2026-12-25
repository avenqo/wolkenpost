# Firmware updates and web interface

Status: **implemented in 0.2.0, in use on the cloud since the update to 0.2.1 (19 Dec 2026).** Every cloud that is given
away needs at least 0.2.0; everything else can follow over the air, the update function itself cannot.

## How it works

The cloud has a small web page in the recipient's home network: **http://wolkenpost.local**, or the IP address that
the info page shows (hold the touch spot for 10 s). Its tab **Übersicht** offers:

- **Status:** Wi-Fi, IP, uptime, indoor temperature, whether weather data is there and whether a regional key for the
  warnings is set.
- **Firmware:** installed version, newest version on GitHub, release notes, buttons *Jetzt prüfen* and
  *Update installieren*, and *Firmware-Datei hochladen* as a fallback.
- **Neu starten** at the end.

The tab **Standort** holds the coordinates for the weather and the regional key (ARS) for the warnings (the same as
the serial commands `loc` and `ars`).

The cloud asks GitHub for the latest release of `avenqo/wolkenpost` one minute after the clock is set, then once a day
(at a random minute within an hour, so not all at the same time). If the release is newer than the running firmware
and has a `.bin` attached:

- the web page shows *Neue Version … verfügbar* with the release notes,
- the clock page shows **one blue pixel in the bottom right corner**,
- the info page says `neu: v…`.

Nothing is installed until someone presses *Update installieren* (or types `update install` in the serial monitor).
Then the cloud downloads the file over HTTPS into the inactive app slot. The display shows `Update` with a progress
bar; the running firmware keeps working, and on any error it simply stays. After a complete download the signature is
checked; only then the new slot becomes the boot slot and the cloud restarts.

There is no way to push an update from outside: the cloud sits behind the recipient's router. The recipient (or a
visitor in that Wi-Fi) has to press the button.

## Releasing a new version

Once per computer: the signing key must be at `~/.config/wolkenpost/ota_private_key.pem` (see below), `gh` must be
logged in (`gh auth status`), and the Arduino IDE (or `arduino-cli` on the PATH) must be installed.

1. Raise `FW_VERSION` in `firmware/wolkenpost/config.h` (three numbers, e.g. `0.2.1`), commit.
2. Build, sign and publish:

   ```sh
   NOTES="Was ist neu, ein bis zwei Sätze (zeigt die Wolke an)" firmware/tools/release.sh --publish
   ```

   The script compiles with the min_spiffs scheme, signs the image, checks the signature, pushes the current branch and
   creates the GitHub release `v<version>` with `dist/wolkenpost-<version>.bin` attached. Without `--publish` it only
   builds and signs into `dist/` (not in git), e.g. for an upload in the browser.

   On a Mac the script does not find the `arduino-cli` inside the Arduino IDE by itself; name it:

   ```sh
   ARDUINO_CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli" \
     NOTES="…" firmware/tools/release.sh --publish
   ```

   By hand instead: `firmware/tools/release.sh`, then on GitHub *Releases → Draft a new release*, tag `v0.2.1`,
   attach `dist/wolkenpost-0.2.1.bin`, write the notes, *Publish release*.

3. Test it on your own cloud first: open http://wolkenpost.local, press *Jetzt prüfen*, then *Update installieren*.

Rules the firmware relies on:

- The tag is the version, with or without a leading `v`. Only a higher version counts as an update; there are no
  downgrades over GitHub. To go back, publish the old code with a higher version number (or upload an older signed
  file in the browser, which is allowed).
- The first asset whose name ends in `.bin` is installed. Attach only the signed file.
- Drafts and pre-releases are ignored (GitHub's "latest release" skips them), so a pre-release is a safe place to
  stage a file.
- Unsigned files or files signed with another key are rejected after the download (`Abgelehnt: Signature
  verification failed`); the cloud keeps running the old version.

## Signing key

Every image must be signed with ECDSA P-256. The public key is compiled in (`firmware/wolkenpost/ota_key.h`); the
private key is **not** in the repository. It lives at `~/.config/wolkenpost/ota_private_key.pem` on the computer that
was used to set this up.

- **Back it up** (password manager or an encrypted USB stick). Without it no cloud accepts an update over the air any
  more; only USB helps then.
- Anyone who has it can make firmware the clouds accept, so do not share it and never commit it.
- A new key pair means: new `ota_key.h`, and every cloud needs one update signed with the old key (or USB) to learn it.

  ```sh
  T=~/.arduino15/packages/esp32/hardware/esp32/4.0.0/tools/bin_signing.py
  python3 $T --generate-key ecdsa-p256 --out ~/.config/wolkenpost/ota_private_key.pem
  python3 $T --extract-pubkey ~/.config/wolkenpost/ota_private_key.pem --out ~/.config/wolkenpost/ota_public_key.pem
  ```

  then copy the PEM lines into `ota_key.h`.

The check is done by the core's `Update` library (`Update.installSignature()` with `UpdaterECDSAVerifier`). It is
compiled in only when `UPDATE_SIGN` is defined; `firmware/wolkenpost/build_opt.h` does that for the sketch and the
libraries. The core appends the signature as a 512-byte block at the end of the file (`bin_signing.py`), so a signed
file is 512 bytes larger than the compiled one. This needs arduino-esp32 4.0.0 (the build stops with an error if the
signing support is missing).

## Safeguards

| Risk | Safeguard |
| --- | --- |
| Someone offers a foreign image (on GitHub, in the browser, through a fake server) | Signature check with the compiled-in public key; the image is rejected before it can boot |
| Download breaks off, power cut during the write | The image goes into the inactive slot; the boot slot changes only after a complete, verified write |
| New firmware boots but cannot get online, or crashes | Rollback, see below |
| Image too large | `Update.begin(size)` fails before anything is written; the app slot is 1.9 MB |
| Settings lost | NVS is not touched: calibration and layout (`wolke`), location (`place`), Telegram token and messages (`tg`), all other settings and Wi-Fi survive |
| Someone in the recipient's Wi-Fi opens the web page | They can change all settings including the location, the Telegram token and the allowed chats, delete messages, restart, or install a *signed* update. The page never shows the Telegram token. There is no password; the page is not reachable from the internet |

### Rollback

The bootloader of core 4.0.0 has app rollback enabled. The firmware tells the core it confirms a new image itself
(`verifyRollbackLater()` returns true) and does so only when it is online **and** has the time from NTP, i.e. the
internet answers:

- online within 10 minutes (`OTA_CONFIRM_MS`) → confirmed, `[ota] new firmware confirmed`;
- not online within 10 minutes → it marks itself invalid and the previous version boots;
- restart before it is confirmed (crash, power cut) → the bootloader boots the previous version.

A side effect: if the recipient's router is off right after an update, the cloud goes back to the old version. It then
shows the update as available again and can simply be installed once more.

## Serial commands

| Command | Effect |
| --- | --- |
| `update` | show the state and ask GitHub again now |
| `update install` | install the newer version from GitHub |

## Partition scheme

Arduino IDE: Tools → Partition Scheme → **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)**
(`arduino-cli`: `esp32:esp32:esp32:PartitionScheme=min_spiffs`). Two app slots of 1.9 MB; NVS stays at 0x9000,
so calibration and Wi-Fi survive the change. The partition table can only be changed over USB.

## First test, step by step

This walks through the whole thing once on your own cloud: back up the key, flash 0.2.0 over USB, publish 0.2.1 and
install it over the air. The version numbers are those of the first run in December 2026; for a new cloud take the
current version and the next one. The button names are those of the German page (language switch at the top right; a new
cloud starts in English). Allow about an hour. Commands are for Linux in a terminal opened in the repository folder
(`cd ~/git/wolkenpost`).

### 0. Preparations

1. Start the Arduino IDE once and leave it open. The script and the commands below use the `arduino-cli` inside it.
   For the commands in this guide, make it available under a short name:

   ```sh
   export CLI=$(ls /tmp/.mount_arduin*/resources/app/lib/backend/resources/arduino-cli | head -1)
   $CLI version
   ```

   The last line must print a version (1.5.1 or later). If it says "No such file", the IDE is not running.
2. Check that the GitHub CLI is logged in:

   ```sh
   gh auth status
   ```

   It must say `Logged in to github.com account avenqo`. If not: `gh auth login`.

### 1. Back up the signing key

The key is a small text file. Without it no cloud accepts an update over the air any more.

1. Show it:

   ```sh
   cat ~/.config/wolkenpost/ota_private_key.pem
   ```

   It starts with `-----BEGIN PRIVATE KEY-----` and ends with `-----END PRIVATE KEY-----`.
2. Store it in at least one safe place, for example:
   - **Password manager:** new secure note "Wolkenpost OTA-Schlüssel", paste all lines including the BEGIN and END lines.
   - **USB stick** (kept in a drawer, not on the desk): `cp ~/.config/wolkenpost/ota_private_key.pem /media/$USER/<stick>/`
3. Never put it into the repository, an e-mail or a chat.

To restore it on a new computer:

```sh
mkdir -p ~/.config/wolkenpost
nano ~/.config/wolkenpost/ota_private_key.pem      # paste the lines, save with Ctrl+O, Enter, Ctrl+X
chmod 600 ~/.config/wolkenpost/ota_private_key.pem
```

### 2. Flash 0.2.0 over USB

1. Connect the cloud by USB. Find its port:

   ```sh
   $CLI board list
   ```

   Usually `/dev/ttyUSB0` (or `/dev/ttyACM0`). Close the serial monitor in the IDE, it blocks the port.
2. Compile and upload (replace the port if needed):

   ```sh
   $CLI compile --upload -p /dev/ttyUSB0 -b esp32:esp32:esp32:PartitionScheme=min_spiffs firmware/wolkenpost
   ```

   In the IDE instead: Tools → Board "ESP32 Dev Module", Tools → Partition Scheme **"Minimal SPIFFS (1.9MB APP with
   OTA/128KB SPIFFS)"**, then Upload. Do not tick "Erase All Flash Before Sketch Upload": that deletes calibration,
   location and Wi-Fi.
3. Open the serial monitor (IDE: Tools → Serial Monitor, 115200 baud). After the restart it shows, among others:

   ```
   Wolkenpost 0.2.0
   [ota] running from app0          (or app1)
   [net] online: 192.168.x.y, ... dBm
   [web] http://wolkenpost.local or http://192.168.x.y
   ```

   If `[net]` never says online, the cloud opens the hotspot "Wolke-Setup" after 3 minutes; connect with the phone
   and pick your Wi-Fi.

### 3. Open the web interface

1. In the browser of a computer or phone **in the same Wi-Fi**: http://wolkenpost.local
   If that does not load (some Android phones and Windows PCs do not know `.local` names), use the IP from the serial
   monitor or from the info page (hold the touch spot for 10 s), e.g. http://192.168.178.57
2. In the tab **Standort** enter latitude, longitude and the regional key, press *Speichern*. *Gespeichert* appears; after a
   minute the status line shows "Wetter: ok".
3. Under **Firmware** it says *Installiert: 0.2.0* and *Noch keine Version auf GitHub gefunden* (as long as there is no
   release yet).

### 4. Publish 0.2.1

1. Check the version: `firmware/wolkenpost/config.h` must say

   ```c
   #define FW_VERSION "0.2.1"
   ```

   The 0.2.1 bug fix commit raised it already. Do **not** flash this over USB; the cloud must stay on 0.2.0 for
   the test.
2. Check that the fixes are committed:

   ```sh
   git log --oneline -3
   ```

   The top line should read `... Version 0.2.1: fix double tap, pause fade-out and New Year's fireworks`.
   (`release.sh --publish` refuses to run while `firmware/wolkenpost` has uncommitted changes, so you do not
   need to check that by hand: it tells you if something is missing.)

3. Build, sign and publish. This pushes your branch to GitHub and creates the release `v0.2.1`:

   ```sh
   NOTES="Fehlerbehebungen: Doppeltippen, Ausblenden nach Pause, Silvester-Feuerwerk" firmware/tools/release.sh --publish
   ```

   Expected at the end:

   ```
   ✓ Signature verification SUCCESSFUL!
   == .../dist/wolkenpost-0.2.1.bin (... bytes)
   https://github.com/avenqo/wolkenpost/releases/tag/v0.2.1
   == published v0.2.1 ...
   ```

   Check in the browser that the release page lists the file `wolkenpost-0.2.1.bin`.

### 5. Install the update over the air

1. In the web interface press **Jetzt prüfen**. Within a few seconds: *Neue Version v0.2.1 verfügbar* with the notes.
   On the cloud's clock page the pixel in the bottom right corner turns blue.
2. Press **Update installieren** and confirm. The progress bar runs (about 30 to 60 seconds); the cloud shows `Update`
   with a bar on the bottom row.
3. The page says *Version v0.2.1 installiert, Neustart …*, the cloud restarts. Since 0.2.13 the page then
   reloads itself, before that reload it after about 20 seconds:
   *Installiert: 0.2.1*, *aktuell*, no blue pixel.
4. In the serial monitor:

   ```
   Wolkenpost 0.2.1
   [ota] new firmware 0.2.1 on app1, not confirmed yet ...
   [net] online: ...
   [ota] new firmware confirmed
   ```

   Only after "confirmed" the new version stays for good.

If something fails, the page shows the reason in red (e.g. *Download fehlgeschlagen (-1)* or *Abgelehnt: …*) and the
cloud keeps running 0.2.0. Press *Update installieren* again, or note the message and the serial output.

### 6. Check the safeguards (10 minutes)

1. **Unsigned file is refused:** under *Firmware-Datei hochladen* pick the unsigned
   `firmware/wolkenpost/build/esp32.esp32.esp32/wolkenpost.ino.bin` (made by the IDE with Sketch → Export Compiled
   Binary) and press *Hochladen und installieren*. Expected: *Abgelehnt: Signature verification failed*, no restart.
2. **Signed file in the browser:** pick `dist/wolkenpost-0.2.1.bin`. Expected: *Datei installiert, Neustart …*, the
   cloud restarts and still shows 0.2.1.
3. **Power cut during a download** (optional): publish 0.2.2 the same way, press *Update installieren* and pull the
   USB/power plug in the middle of the progress bar. After plugging in, the cloud runs 0.2.1 and offers 0.2.2 again.

### 7. Afterwards

- Keep the releases; the next real release simply gets a higher number (0.2.2, 0.3.0, ...).
- Before giving the cloud away: install the newest release, set the recipient's location and the language (German for
  the German manual; a new cloud starts in English) in the web interface, and tell the
  recipient the address http://wolkenpost.local and what the blue pixel means.

## Test plan (December 2026)

The update from 0.2.0 to 0.2.1 over the air (steps 1 to 3) worked on 19 Dec 2026. No results are recorded for steps 4 to 7.

1. Flash 0.2.0 over USB, open http://wolkenpost.local, set location and regional key there.
2. Publish 0.2.1 as described above: within a minute after *Jetzt prüfen* the page shows it, and the blue pixel appears.
3. *Update installieren*: progress on the page and the display, restart, page shows 0.2.1, serial shows
   `[ota] new firmware confirmed`.
4. Upload the plain, unsigned `firmware/wolkenpost/build/esp32.esp32.esp32/wolkenpost.ino.bin` in the browser: rejected, old version stays.
5. Upload `dist/wolkenpost-0.2.1.bin` in the browser: accepted (same version is fine over upload).
6. Pull the power during a download: the old version still runs.
7. Optional: a test build that never calls `WiFi.begin()`, signed and uploaded: after 10 minutes it is back on the
   previous version.
