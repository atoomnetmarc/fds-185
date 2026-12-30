#!/bin/sh
# Build the browser demo in demo/dist. Set PIO to use another PlatformIO command.
set -eu

EMULATOR_VERSION=1.7.0
EMULATOR_SHA256=de48ea776db8b91761fbb6391e6da060d19b20170d7da05eba759cfac81702b1
FIRMWARE_ENV=lolin_s2_mini-serial-release

cd "$(dirname "$0")"
mkdir -p build

# Firmware
PLATFORMIO_BUILD_DIR="$PWD/build/pio" "${PIO:-pio}" run -d .. -e $FIRMWARE_ENV

# Emulator
archive=build/esp-emu-$EMULATOR_VERSION-wasm.tar.gz
[ -f "$archive" ] || curl -fsSL -o "$archive" \
  "https://github.com/espressif/esp-emulator/releases/download/v$EMULATOR_VERSION/$(basename "$archive")"
echo "$EMULATOR_SHA256  $archive" | sha256sum -c -
tar xzf "$archive" -C build

# Site
rm -rf dist
cp -r www dist
mkdir dist/emulator
emulator=build/esp-emu-$EMULATOR_VERSION-wasm/www
cp -r "$emulator/pkg" "$emulator/cosim.js" dist/emulator/
rm dist/emulator/pkg/.gitignore
cp build/pio/$FIRMWARE_ENV/firmware.factory.bin dist/firmware.bin

echo "Done. Start the demo with: python3 -m http.server -d ESP32-S2/demo/dist"
