#!/bin/sh
# Builds the release files into dist/:
#   firmware-esp32s3.bin                     the firmware; the stick's updater downloads this
#   RideToWooshHID-<version>-factory.bin     complete image for the first flash over USB (address 0x0)
#   notes.md                                 this version's section of CHANGELOG.md
# Needs PlatformIO. Usage: tools/make_release.sh
set -e
cd "$(dirname "$0")/.."

VERSION=$(sed -n 's/^#define FW_VERSION *"\(.*\)"/\1/p' RideToWooshHID/src/config.h)
[ -n "$VERSION" ] || { echo "no version in config.h"; exit 1; }

python3 tools/embed_web.py
pio run

BUILD=.pio/build/esp32-s3
BOOT_APP0="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
ESPTOOL="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages/tool-esptoolpy/esptool.py"

rm -rf dist && mkdir dist
cp "$BUILD/firmware.bin" dist/firmware-esp32s3.bin
python3 "$ESPTOOL" --chip esp32s3 merge_bin -o "dist/RideToWooshHID-$VERSION-factory.bin" \
  --flash_mode keep --flash_freq keep --flash_size 4MB \
  0x0 "$BUILD/bootloader.bin" 0x8000 "$BUILD/partitions.bin" \
  0xe000 "$BOOT_APP0" 0x10000 "$BUILD/firmware.bin" > /dev/null

# Release notes: everything between "## [version]" and the next "## [".
awk -v v="$VERSION" '
  /^## \[/ { on = index($0, "## [" v "]") == 1; next }
  /^\[[0-9]/ { on = 0 }
  on' CHANGELOG.md > dist/notes.md
[ -s dist/notes.md ] || { echo "CHANGELOG.md has no section for $VERSION"; exit 1; }

echo "release $VERSION:"
ls -l dist
