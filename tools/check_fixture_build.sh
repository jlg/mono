#!/bin/sh
# Link the shared application without changing or flashing the startup image.
set -eu
cd "$(dirname "$0")/.."

export PLATFORMIO_BUILD_DIR="$PWD/firmware/.pio/fixture-check"
export PLATFORMIO_BUILD_FLAGS="-Wl,--require-defined=mono_fixture_check"
.venv/bin/python -m platformio run -d firmware -e xteink-x4-classic -j 4
build="$PLATFORMIO_BUILD_DIR/xteink-x4-classic"
.venv/bin/python tools/check_firmware_size.py "$build/firmware.bin" "$build/partitions.bin" --slot app0 --slot app1
