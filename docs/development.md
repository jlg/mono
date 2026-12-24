# mono — Development setup

**Current scope:** Setup, protocol fixtures and firmware size checks. The [roadmap](roadmap.md) tracks application builds.

## Linux Mint 21.3

Run from the repository root. Install Python 3.11 with venv support first.
Keep the local Python environment in `.venv` at the repository root. Git ignores this directory.
Development scripts live in `tools/`.

```sh
sudo apt install build-essential pkg-config libsdl2-dev git
test -x .venv/bin/python || python3.11 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
.venv/bin/python -m pip check
.venv/bin/python -m platformio --version
g++ -dumpfullversion
pkg-config --modversion sdl2
go version
```

Install Go separately for server work. Set `SDL_VIDEODRIVER=dummy` for headless rendering tests.
Allow several gigabytes for PlatformIO downloads. The temporary combined build cache reached 7.1 GB.

## Dependency pins

Use these exact versions when creating build environments. The CLI pin lives in [requirements-dev.txt](../requirements-dev.txt).
The table records project pins until M1 adds build manifests.

| Dependency | Pin |
|---|---|
| PlatformIO Core | 6.2.0 |
| PlatformIO native | `native@1.2.1` |
| PioArduino ESP32 platform | [55.03.37 archive](https://github.com/pioarduino/platform-espressif32/releases/download/55.03.37/platform-espressif32.zip) |
| Arduino ESP32 / RISC-V GCC | 3.3.7 / 14.2.0+20251107, supplied by the platform |
| [FreeInk SDK and UI](https://github.com/Free-Ink/freeink-sdk/tree/4aee76c9d865acfadceb27cd3d44c725b46d9f57) | `4aee76c9d865acfadceb27cd3d44c725b46d9f57` |
| SdFat | `greiman/SdFat@2.3.1` |
| ArduinoJson | `bblanchon/ArduinoJson@7.4.2` |

Tested host versions were Python 3.11.18, G++ 11.4, SDL2 2.0.20 and Go 1.27.1.
The [desktop spike](spikes/freeinkui-desktop-rendering.md) documents a compiler warning and its test-only workaround.

## Verification

Apply these checks as the corresponding [build targets](roadmap.md) become available.

- **Go:** Format changed files with `gofmt`. Run `go test ./...` and `go vet ./...` from the server module.
  Run `go test -race ./...` on a supported host after concurrency changes.
- **Firmware:** Run headless tests, exercise both themes in the simulator and cross-compile for the X3.
  Follow the [device validation plan](implementation-device.md#validation-plan) and check each image below.
- **Protocol:** Test clients and server with shared examples covering missing data, unknown fields and malformed responses.
- **Helpers:** Document inputs and usage here. Return a nonzero exit code on failure.

## Protocol check

The checker lives at [tools/check_protocol.py](../tools/check_protocol.py).
Run it from the repository root using the Python interpreter in `.venv`.

```sh
.venv/bin/python tools/check_protocol.py
```

The offline check validates the [schema](../protocol/v1/schema.json), positive examples, optional fields and compact body sizes.
It also checks that malformed fixtures fail. Use the definition name before the first dot in each filename.
Keep valid fixtures under `protocol/v1/examples/` and rejected bodies under `protocol/v1/invalid/`.

## Firmware size check

Run after each cross-build. Pass the final application image and the intended binary partition table.

```sh
python3 tools/check_firmware_size.py firmware.bin partitions.bin
```

The check compares file length against every application slot. Use repeated `--slot` options to select specific labels.
Exit codes are 0 for fit, 1 for overflow and 2 for input errors.
Keep the size check separate from runtime RAM measurements.

**A successful check covers size only.** Confirm the device layout and recovery procedure before flashing.
The [combined spike](spikes/memory-budget.md) exceeded the sample slot despite a successful build.
