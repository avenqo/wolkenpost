# Firmware updates and web interface

Status: **implemented in 0.2.0, not yet tested on the cloud.** The version that is given away must already contain
this; everything else can follow over the air, the update function itself cannot.

## How it works

The cloud has a small web page in the recipient's home network: **http://wolkenpost.local**, or the IP address that
the info page shows (hold the touch spot for 10 s). It offers:

- **Status:** Wi-Fi, IP, uptime, indoor temperature, whether weather and warnings work.
- **Firmware:** installed version, newest version on GitHub, release notes, buttons *Jetzt prüfen* and
  *Update installieren*, and *Firmware-Datei hochladen* as a fallback.
- **Standort:** coordinates for the weather and the regional key (ARS) for the warnings (the same as the serial
  commands `loc` and `ars`).
- **Neu starten.**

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
| Settings lost | NVS is not touched: calibration and layout (`wolke`), location (`place`), Wi-Fi all survive |
| Someone in the recipient's Wi-Fi opens the web page | They can change the location, restart, or install a *signed* update. There is no password; the page is not reachable from the internet |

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

## Test plan before Christmas

1. Flash 0.2.0 over USB, open http://wolkenpost.local, set location and regional key there.
2. Publish 0.2.1 as described above: within a minute after *Jetzt prüfen* the page shows it, and the blue pixel appears.
3. *Update installieren*: progress on the page and the display, restart, page shows 0.2.1, serial shows
   `[ota] new firmware confirmed`.
4. Upload the plain `build/wolkenpost.ino.bin` (unsigned) in the browser: rejected, old version stays.
5. Upload `dist/wolkenpost-0.2.1.bin` in the browser: accepted (same version is fine over upload).
6. Pull the power during a download: the old version still runs.
7. Optional: a test build that never calls `WiFi.begin()`, signed and uploaded: after 10 minutes it is back on the
   previous version.
