#!/usr/bin/env bash
# Build, sign and (with --publish) release the main firmware on GitHub. See docs/ota.md.
#
#   firmware/tools/release.sh              build and sign → dist/wolkenpost-<version>.bin
#   firmware/tools/release.sh --publish    the same, then create the GitHub release v<version> with that file
#
# Environment:
#   ARDUINO_CLI      arduino-cli to use (default: arduino-cli on PATH, else the one inside a running Arduino IDE)
#   WOLKENPOST_KEY   private signing key (default: ~/.config/wolkenpost/ota_private_key.pem)
#   NOTES            release notes for --publish (default: asks gh to open an editor)
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
sketch="$root/firmware/wolkenpost"
key=${WOLKENPOST_KEY:-$HOME/.config/wolkenpost/ota_private_key.pem}
fqbn="esp32:esp32:esp32:PartitionScheme=min_spiffs"

cli=${ARDUINO_CLI:-}
if [ -z "$cli" ]; then
  cli=$(command -v arduino-cli || true)
  [ -n "$cli" ] || cli=$(ls /tmp/.mount_arduin*/resources/app/lib/backend/resources/arduino-cli 2>/dev/null | head -1 || true)
fi
[ -x "$cli" ] || { echo "arduino-cli not found: set ARDUINO_CLI (or start the Arduino IDE once)"; exit 1; }
[ -f "$key" ] || { echo "signing key not found: $key (see docs/ota.md, 'Signing key')"; exit 1; }

version=$(sed -n 's/^#define FW_VERSION "\(.*\)"/\1/p' "$sketch/config.h")
[ -n "$version" ] || { echo "FW_VERSION not found in config.h"; exit 1; }
tag="v$version"

signer=$(ls "$HOME"/.arduino15/packages/esp32/hardware/esp32/*/tools/bin_signing.py 2>/dev/null | sort -V | tail -1)
[ -n "$signer" ] || { echo "bin_signing.py of the ESP32 core not found"; exit 1; }

if [ "${1:-}" = "--publish" ]; then
  if ! git -C "$root" diff --quiet HEAD -- firmware/wolkenpost; then
    echo "firmware/wolkenpost has uncommitted changes: commit first, so the release matches the code"; exit 1
  fi
  if gh release view "$tag" -R avenqo/wolkenpost >/dev/null 2>&1; then
    echo "release $tag exists already: raise FW_VERSION in config.h first"; exit 1
  fi
fi

build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
echo "== compiling $version"
"$cli" compile -b "$fqbn" --output-dir "$build" "$sketch"

mkdir -p "$root/dist"
out="$root/dist/wolkenpost-$version.bin"
echo "== signing with $key"
python3 "$signer" --bin "$build/wolkenpost.ino.bin" --key "$key" --out "$out" >/dev/null
python3 "$signer" --verify "$out" --pubkey <(openssl pkey -in "$key" -pubout) | tail -1
echo "== $out ($(stat -c %s "$out") bytes)"

if [ "${1:-}" = "--publish" ]; then
  git -C "$root" push origin HEAD
  args=(--title "Wolkenpost $version" --target "$(git -C "$root" rev-parse HEAD)")
  if [ -n "${NOTES:-}" ]; then args+=(--notes "$NOTES"); fi
  gh release create "$tag" "$out" -R avenqo/wolkenpost "${args[@]}"
  echo "== published $tag: the clouds show the update within a day, or at once with 'Jetzt prüfen'"
fi
