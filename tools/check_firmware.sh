#!/bin/sh
# Run from any directory after following docs/development.md.
set -eu
cd "$(dirname "$0")/.."

if [ ! -f firmware/vendor/freeink-sdk/libs/ui/FreeInkUI/library.json ]; then
    echo "Missing FreeInk SDK. Run git submodule update --init from the repository root." >&2
    exit 1
fi

.venv/bin/python -m platformio test -d firmware -e native
SDL_VIDEODRIVER=dummy .venv/bin/python -m platformio test -d firmware -e desktop
.venv/bin/python -m platformio run -d firmware -e desktop
for theme in swiss retro; do
    SDL_VIDEODRIVER=dummy firmware/.pio/build/desktop/program --once --theme "$theme"
done
.venv/bin/python -m platformio run -d firmware -e xteink-x4-classic -j 4
build=firmware/.pio/build/xteink-x4-classic
.venv/bin/python tools/check_firmware_size.py "$build/firmware.bin" "$build/partitions.bin" --slot app0 --slot app1
