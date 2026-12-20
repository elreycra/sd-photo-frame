#!/bin/bash
# Makes the files for the web installer: one image for each group of chips.
#
#   . ~/esp/esp-idf-v6.0.3/export.sh
#   firmware/tools/make-images.sh OUT
#
# One program cannot run on both groups of the ESP32-P4, so there are two:
#   photoframe-chip-v1.bin   chips below 3.0, such as 1.0 and 1.3
#   photoframe-chip-v3.bin   chips 3.0 and newer
# Each is written to offset 0x2000. It also clears the settings of the frame, as
# a new frame needs it. The files that end in -update.bin are for the card: they
# keep all settings.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
[ -n "$1" ] || { echo "Say where the files should go." >&2; exit 2; }
command -v idf.py >/dev/null || { echo "Load ESP-IDF first, see README.md" >&2; exit 2; }
case "$here" in *" "*) echo "ESP-IDF cannot build in a folder with a space in its path: $here" >&2; exit 2;; esac
mkdir -p "$1"
out=$(cd "$1" && pwd)
cd "$here"

one() {
    local name=$1 build="$here/build-$1" defaults=$2
    idf.py -B "$build" -DSDKCONFIG="$build/sdkconfig" -DSDKCONFIG_DEFAULTS="$defaults" -DIDF_TARGET=esp32p4 reconfigure >/dev/null
    ninja -C "$build" -j "${JOBS:-4}" >/dev/null
    # The first 0x2000 bytes of the flash are not used by this chip, so the image
    # starts behind them. Gaps are filled with 0xFF, which is empty flash.
    esptool --chip esp32p4 merge-bin --output "$out/photoframe-$name.bin" --target-offset 0x2000 \
        --flash-mode dio --flash-freq 80m --flash-size 16MB \
        0x2000 "$build/bootloader/bootloader.bin" 0x10000 "$build/partition_table/partition-table.bin" \
        0x17000 "$build/ota_data_initial.bin" 0x20000 "$build/photoframe.bin" >/dev/null
    cp "$build/photoframe.bin" "$out/photoframe-$name-update.bin"
}
one chip-v1 "sdkconfig.defaults;sdkconfig.rev1"
one chip-v3 "sdkconfig.defaults"
cd "$out"
ls -l photoframe-chip-v*.bin
shasum -a 256 photoframe-chip-v*.bin | tee SHA256SUMS
