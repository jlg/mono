# mono — Development setup

The [roadmap](roadmap.md) tracks simulator, firmware and server milestones.

## Linux Mint 21.3

Run from the repository root. Install Python 3.11 with venv support first.
Keep the local Python environment in `.venv` at the repository root. Git ignores this directory.
Development scripts live in `tools/`.

```sh
sudo apt install build-essential pkg-config libsdl2-dev libcurl4-openssl-dev git
git submodule update --init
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
The [PlatformIO manifest](../firmware/platformio.ini) selects dependencies. Git pins the FreeInk SDK submodule.

| Dependency | Pin |
|---|---|
| PlatformIO Core | 6.2.0 |
| PlatformIO native | `native@1.2.1` |
| Unity (native tests) | `throwtheswitch/Unity@2.6.1` |
| PioArduino ESP32 platform | [55.03.37 archive](https://github.com/pioarduino/platform-espressif32/releases/download/55.03.37/platform-espressif32.zip) |
| Arduino ESP32 / Xtensa GCC | 3.3.7 / 14.2.0+20251107, supplied by the platform |
| [FreeInk SDK and UI](https://github.com/Free-Ink/freeink-sdk/tree/4aee76c9d865acfadceb27cd3d44c725b46d9f57) | `4aee76c9d865acfadceb27cd3d44c725b46d9f57` |
| SdFat | `greiman/SdFat@2.3.1` |
| ArduinoJson | `bblanchon/ArduinoJson@7.4.2` |

Tested host versions were Python 3.11.18, G++ 11.4, SDL2 2.0.20 and Go 1.27.1.
The [desktop spike](spikes/freeinkui-desktop-rendering.md) documents a compiler warning and its test-only workaround.

## Firmware builds

**Build only.** The simulator uses 480 × 800. The handheld build targets the ESP32-S3 Classic.
Do not flash these artifacts. [Verify recovery and the actual layout](x4-classic-port.md#3-establish-recovery-before-device-testing) before any writes.

Run `tools/check_firmware.sh` after setup. Run [the fixture check](#classic-fixture-link-check) after shared application changes.
The firmware helper takes no arguments and stops on the first failure.
Allow network access for the first build. PlatformIO caches packages under `~/.platformio`.
Refresh the SDK with `git submodule update --init` after changing branches or pulling new pins.

For individual checks, run these commands from the repository root.

```sh
.venv/bin/python -m platformio test -d firmware -e native
SDL_VIDEODRIVER=dummy .venv/bin/python -m platformio test -d firmware -e desktop
.venv/bin/python -m platformio run -d firmware -e desktop
SDL_VIDEODRIVER=dummy firmware/.pio/build/desktop/program --once --theme swiss
SDL_VIDEODRIVER=dummy firmware/.pio/build/desktop/program --once --theme retro
.venv/bin/python -m platformio run -d firmware -e xteink-x4-classic -j 4
build=firmware/.pio/build/xteink-x4-classic
.venv/bin/python tools/check_firmware_size.py "$build/firmware.bin" "$build/partitions.bin" --slot app0 --slot app1
```

### Interactive simulator

Run the desktop program from the repository root. Add a delay to simulate slow e-ink transfers.

```sh
firmware/.pio/build/desktop/program
firmware/.pio/build/desktop/program --theme retro --refresh-ms 2000
```

Swiss is the default. Use `--theme swiss` or `--theme retro` to preview either theme.
This desktop option leaves device settings unchanged. [Compare all ten renders](design/simulator.png).

| Key | Action |
|---|---|
| Space | Short Power. Advance or wake on the same screen. |
| Up / Down | Navigate within one second of a step. Otherwise move four rows through Weather or Agenda. |
| 1 / 2 / 3 | Select the corresponding album on Music. |
| 4 | Shuffle album suggestions on Music or return from Now Playing. |
| 1 on Now Playing | Pause or resume simulated playback. |
| F1 / F2 / F3 | Advance ten minutes, one hour or to the next 06:00. |
| R | Force a calendar refresh on Agenda or a forecast refresh on Weather in connected mode. |
| P | Simulate long Power and exit. |
| Escape or window close | Quit. |

The local simulation starts at 09:00 and uses fixed 24-hour days.
Time jumps advance inactivity and pending transfers. They never count as user input.
Standalone data stays fixed. Today shows the condition and temperature range.
On Weather, wait one second before pressing Down. The ten sample hours appear as rows 1–5, 5–9 and 9–10.
The filled rectangles show progress through the pages. Press Up to go back one page.
The shuffle icon alternates between two synthetic album sets. No server or MPD connection is required.

With a two-second delay, press Space, Up, Up about 150 ms apart. Music should appear after Weather, skipping the intermediate Today frame.
Press F1 and wait for the moon. Space should remove it without leaving Music.
Press F2 and wait for Today. With a delay, wait for visible labels before selecting an album.

Check the long Portuguese appointment in Agenda. On Music, press 4 then 3 for a long track title.
Press 1 to pause and check the play icon. Press Space four times to return to the same paused album.
Press 4 to browse albums without stopping playback. Press Space once to return to Now Playing, then again for Today.
Repeat with both themes.

The headless `--once` check draws Today and exits.
Native tests replay the [navigation cases](spikes/navigation-under-refresh.md) across four simulated display delays.
SDL tests verify keyboard input and window restoration during transfers.

### Regenerate theme fonts

Normal builds use the checked-in [bitmap fonts](../firmware/src/fonts/themes.h).
Only font changes require [the generator](../tools/build_fonts.py).
It accepts the directory containing DejaVu Sans Bold and DejaVu Sans Mono Bold.
It overwrites `firmware/src/fonts/themes.h` and fails if a bitmap exceeds FreeInkUI's offset limit.

The checked-in output used DejaVu 2.37, Pillow 9.0.1 and FreeType 2.11.1 on Linux Mint 21.3.
Rasterization can vary with library versions. Keep the [font notice](../firmware/src/fonts/LICENSE.txt) with derived fonts.

```sh
python3 tools/build_fonts.py /usr/share/fonts/truetype/dejavu
tools/check_firmware.sh
```

### Classic startup build

The `esp32-s3-devkitc1-n16r8` profile specifies 16 MiB flash and 8 MiB octal PSRAM (`qio_opi`).
PlatformIO reported 26,100 bytes of static RAM. The driver allocates one 48,000-byte frame at runtime.
The ELF includes SSD1677, UC8179 and UC8279 drivers. Startup draws the logo and polls buttons.
The original port measured 456,672 bytes before the shared application changes.

| Application image | Slot | Capacity in bytes | Remaining bytes |
|---|---|---:|---:|
| 457,632 bytes | app0 | 8,257,536 | 7,799,904 |
| 457,632 bytes | app1 | 8,257,536 | 7,799,904 |

The [build-only CSV](../firmware/x4-classic.csv) produced a partition table matching the [Licorice 20261124 image](spikes/xteink-x4-classic.md#desktop-inspection).
The SDK notes name the filesystem `spiffs`. The stock image uses `littlefs` with subtype `0x83`.
Preserve the device’s existing partition table and filesystem. These results establish neither hardware compatibility nor runtime memory use.

### Classic fixture link check

Run `tools/check_fixture_build.sh` from the repository root. It takes no arguments and never flashes hardware.
It reuses the Classic environment and writes to `firmware/.pio/fixture-check/xteink-x4-classic/`.
The linker keeps [`mono_fixture_check`](../firmware/src/device/fixture_check.cpp) and the application code it calls.
Missing symbols, build failures or slot overflow fail the check.
Neither startup nor button polling calls this function. The normal image omits it.

The fixture image measured **650,912 bytes**, leaving **7,606,624 bytes** in each provisional slot.
PlatformIO reported 27,268 bytes of static RAM. These figures exclude runtime allocations.
The ELF contained the application controller, navigation, both themes, fixtures, sync, snapshot validation and decoder.
It included neither SDL2 nor libcurl. Device networking and physical display transfers still need validation.

### M1 baseline

**Historical X3 results.** The generic ESP32-C3 board used Arduino's `default.csv` test layout.

The startup screen used one 52,272-byte framebuffer. PlatformIO reported 16,384 bytes of static RAM, excluding that frame.
The ELF contained the shared renderer, input handler and both UC8253 and UC8279d drivers.

| Application image | Slot | Capacity in bytes | Remaining bytes |
|---|---|---:|---:|
| 393,984 bytes | app0 | 1,310,720 | 916,736 |
| 393,984 bytes | app1 | 1,310,720 | 916,736 |

This build omitted production fonts, networking and storage operations.
The [combined spike](spikes/memory-budget.md) exceeded those sample slots. Neither measurement predicts Classic memory use.

## Start the server and simulator

After [setup](#linux-mint-213), run the Bash launcher from the repository root. It also needs OpenSSL and curl.

```sh
tools/dev.sh                         # Synthetic calendar and weather
tools/dev.sh --live                  # Google Calendar and Open-Meteo
tools/dev.sh --live --no-build       # Quick restart with existing binaries
tools/dev.sh --theme retro --refresh-ms 500
```

The launcher builds both programs, creates temporary TLS credentials and generates a new device key.
It selects a free loopback port and verifies the local API before opening the simulator.
Server logs stay in the terminal. Close the window or press Ctrl+C to stop both programs and remove temporary files.

Use `--google` or `--weather` to enable one provider. The other stays synthetic.
Google requires [one-time authorization](#live-google-calendar). Stop other Google syncs using the same token before starting.
Open-Meteo uses the Lisbon defaults. Live data may take a few seconds to arrive.

Run `tools/dev.sh --help` for options. Check startup without a display using synthetic data.

```sh
SDL_VIDEODRIVER=dummy tools/dev.sh --once
```

## Run the fixture server

Use Go 1.27.1, OpenSSL and curl. Start at the repository root.
Create a short-lived test certificate once. Keep the private key under the ignored `server/data/` directory.

```sh
cd server
mkdir -p data
openssl req -x509 -newkey rsa:2048 -nodes -days 7 -subj /CN=localhost \
  -addext 'subjectAltName=IP:127.0.0.1' -keyout data/server.key -out data/cert.pem
go build .
export MONO_DEVICE_KEY="$(openssl rand -hex 32)"
./monod &
server_pid=$!
```

Use the same shell after startup. Pass the device key through standard input.

```sh
printf 'Authorization: Bearer %s\n' "$MONO_DEVICE_KEY" | \
  curl --fail --cacert data/cert.pem --header @- https://127.0.0.1:8443/api/v1/dashboard
kill "$server_pid"
unset MONO_DEVICE_KEY
```

Both providers default to `fresh`. For a partial outage, add `-calendar unavailable -weather stale` to the startup command.
Both accept `fresh`, `stale` and `unavailable`. Calendar also accepts `empty`.
See [fixture behaviour](implementation-server.md#m4-fixture-server) and [v1 requests](../protocol/v1/README.md).
The server uses synthetic data and needs no provider accounts.

## Live weather

Follow the [fixture setup](#run-the-fixture-server) through device key creation. Replace the server command with this one.

```sh
./monod -weather open-meteo -latitude 38.7223 -longitude -9.1393
```

This sends coordinates to [Open-Meteo](https://open-meteo.com/en/docs). The example uses the Lisbon defaults.
The calendar stays synthetic. Allow the initial refresh to finish before checking Today and Weather.
Keep the server running for the [connected simulator](#connect-the-simulator).

## Live Google Calendar

Use a test account. Follow the [fixture setup](#run-the-fixture-server) through device key creation.
Enable the Google Calendar API and create a [desktop OAuth client](https://developers.google.com/identity/protocols/oauth2/native-app).
Save its downloaded JSON as `server/data/credentials.json`. Run these commands from `server/`.

```sh
chmod 700 data
chmod 600 data/credentials.json
./monod -authorize-google
```

Open the printed link on the same computer within five minutes. Approve read-only event access.
The temporary callback listens on IPv4 loopback. A successful exchange saves `data/google-token.json` with owner-only permissions.
Keep both files private. Repeat authorization after revocation, then restart the server.

```sh
./monod -calendar google -weather open-meteo
```

The example uses the primary calendar and Lisbon weather.
Set `MONO_GOOGLE_CALENDARS` to comma-separated calendar IDs to combine calendars from the same account.
For example, use `primary,shared@example.invalid` with your own shared calendar ID.
Omit `-weather open-meteo` for synthetic weather. Check Today and Agenda in the [connected simulator](#connect-the-simulator).
Avoid recording screen contents or printing live dashboard responses.

### Provider logs

`monod` writes to standard error. Look in the launching terminal unless you redirected output.
To keep a log, run this from `server/` after setup.

```sh
./monod -calendar google 2>>data/monod.log
```

For example, `calendar refresh failed (HTTP 403, API disabled)` means Google rejected the Calendar API request.
[Enable Google Calendar API](https://console.cloud.google.com/apis/library/calendar-json.googleapis.com) in the project that issued `data/credentials.json`.
Leave the server running for its next one-minute retry or run the standalone check below.

### Opt-in provider checks

Run either command from `server/` to make a single live request sequence without starting the local API.
Open-Meteo uses the Lisbon defaults. Google requires prior authorization and uses your configured test calendars.
The checks report failures without printing response data. Stop any running Google sync before testing the same token.

```sh
go test -count=1 -run '^TestLiveProvider$' . -args -live-provider=open-meteo
go test -count=1 -run '^TestLiveProvider$' . -args -live-provider=google
```

For manual Google checks, use a recurring test appointment. Move one instance and cancel another.
Compare the affected dates against the authorized calendar. Confirm that declined invitations disappear.

## Verification

Apply these checks as the corresponding [build targets](roadmap.md) become available.

- **Go:** Format changed files with `gofmt`. Run `go test ./...` and `go vet ./...` from the server module.
  Run `go test -race ./...` on a supported host after concurrency changes.
- **Firmware:** Run `tools/check_firmware.sh`. Repeat the [integration check](#integration-check) after simulator or shared behaviour changes.
  Run [the fixture link check](#classic-fixture-link-check) after shared application changes.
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
It enforces [integer encoding](../protocol/v1/README.md#integer-encoding) and checks that malformed fixtures fail. Use the definition name before the first dot in each filename.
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
For the Classic, compare the [stock image layout](spikes/xteink-x4-classic.md#desktop-inspection) with the actual device during M9.

## Connect the simulator

Install the libcurl development headers before building. Start [the fixture server](#run-the-fixture-server).
Keep the server running and the key exported. Run these commands from the repository root in that shell.

```sh
firmware/.pio/build/desktop/program --connect server/data/cert.pem
SDL_VIDEODRIVER=dummy firmware/.pio/build/desktop/program --connect server/data/cert.pem --theme retro --once
```

Connected mode uses verified HTTPS on 127.0.0.1:8443 by default. Proxies and redirects are disabled.
For another loopback port, pass `-port 9443` to `monod` and `--port 9443` to the simulator.
The certificate must cover that IP address. Keep the synthetic key in the environment.
The connected `--once` check returns failure when the dashboard request fails.
On Agenda or Weather, press `R` to refresh only that provider. Sleep cancels pending requests. Wake performs ordinary reads.
For example, add `-calendar stale` to the [fixture server](#run-the-fixture-server) command. Press Space twice to reach Agenda.
Press `R`. Check that “Refreshing” appears immediately over the same list, then returns to “Stale” after 20 seconds.
Weather should stay fresh. Repeat with `-weather stale` on the server and `--theme retro` on the simulator. Press `R` on Weather.
Music remains simulated. Without `--connect`, all screens retain their standalone fixtures.

### Integration check

Run `.venv/bin/python tools/check_integration.py` from the repository root.
It requires the desktop build dependencies, Go, OpenSSL and loopback access. It takes no arguments.
The helper uses a temporary certificate, random key, ephemeral port and SDL dummy driver.
It builds the desktop tests and restores the simulator executable afterwards.

The helper runs one session with fixtures and another with synthetic [provider responses](../server/testdata/).
It also tests the OAuth callback over loopback with a simulated token exchange.
Each client reads all 24 forecast hours and forces each provider independently.
Allow up to 20 seconds per refresh for retries while the provider finishes.
The client then survives shutdown and two restarts.
The provider session fails the second calendar page while weather stays fresh.
Check stale data, partial recovery, a successful empty calendar, rejected credentials and missing trust.
A stalled loopback listener tests navigation and sleep cancellation. No provider accounts or hardware are involved.
