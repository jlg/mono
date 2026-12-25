# Replace the X3 firmware target with the X4 Classic

**Planned · No firmware changes yet.** [ADR 0009](adrs/0009-x4-classic.md) selects the Xteink X4 Classic (V2).
The original X4 and X4 Pro are different devices. Keep one handheld build, one desktop simulator and native tests.

The [current build](development.md#firmware-builds) draws a startup image and polls keys.
The simulator already runs navigation, both themes and local fixtures.
First restore startup parity on the Classic. Then run the shared interface with synthetic data on hardware.
Keep provider integration, provisioning, real MPD playback and optional gestures separate.

## 1. Replace the build and startup path

Start a feature branch named `firmware/x4-classic-port`. Run the [existing checks](development.md#verification) and record baseline failures.

- Replace `xteink-x3` with `xteink-x4-classic` in [PlatformIO](../firmware/platformio.ini) and the [build helper](../tools/check_firmware.sh).
  Replace `src/x3/` with `src/device/`. Exclude device sources from both host builds and desktop sources from firmware.
  Remove C3 pin assignments, `setDisplayX3()` and X3 flags. Leave the SDK submodule intact.
- Follow the pinned [FreeInk x4c example](../firmware/vendor/freeink-sdk/platformio.sample.ini) and [board notes](../firmware/vendor/freeink-sdk/docs/xteink-x4c-support.md).
  Use `esp32-s3-devkitc1-n16r8`, Arduino, `BOARD_HAS_PSRAM`, `FREEINK_DEVICE_X4CLASSIC=1` and `USE_BLOCK_DEVICE_INTERFACE=1`.
  Keep single buffering. Record the resolved Xtensa compiler and confirm 16 MiB flash and octal PSRAM build settings.
- Replace the generic C3 partition layout with a build-only CSV matching the [inspected Classic image](spikes/xteink-x4-classic.md#desktop-inspection).
  Check both 8,257,536-byte app slots with the existing size checker. Record image length and margins.
  The SDK calls the filesystem `spiffs`. Licorice 20261124 labels it `littlefs`. Preserve the stock partition and its contents.
- Initialize power, controls and display through the Classic profile. Retain automatic SSD1677, UC8179 and UC8279 detection.
  Check the buffer and native 800 × 480 geometry before drawing. Report initialization failures over serial and skip unsafe transfers.

## 2. Port the shared renderer and simulator

Land steps 1 and 2 together. The startup image and desktop tests share [frame geometry](../firmware/src/frame.h).

- Test the new bounds first. Replace hardcoded edge samples such as `(527, 0)` and `(0, 791)` before running narrower frames.
  Check every sampled rectangle fits. Test corner pixels, bit order, byte boundaries and the centered startup logo.
- Set portrait width to 480 and height to 800. Keep the landscape buffer with a 100-byte stride and 48,000 bytes total.
  Use the same constants for FreeInkUI, SDL2 and tests. Leave simulator arguments and keyboard controls unchanged.
- Reflow [both themes](../firmware/src/screens.cpp) at native resolution. Derive right edges, artwork centering and four action positions from available width.
  Review the battery, moon, clock, wrapping, ellipses, weather columns and playback controls.
  Keep physical button meanings and unchanged-screen redraw suppression.
- Exercise all five screens in Swiss and Retro with accented text, long titles, empty data, stale data and sleep.
  Compare desktop readback against the packed frame. Check for clipping and overlap visually.
  Regenerate the simulator comparison with synthetic data and update its caption. Keep the original design mockups labelled as concepts.

**Before delivery:** Run the following from the repository root after updating the helper. These checks never flash hardware.

```sh
tools/check_firmware.sh
.venv/bin/python tools/check_integration.py
```

The helper must run native and desktop tests, both theme smoke tests, the S3 build and both slot checks.
Verify the following individual commands in [development setup](development.md#firmware-builds) when replacing the legacy commands.

```sh
.venv/bin/python -m platformio run -d firmware -e xteink-x4-classic -j 4
build=firmware/.pio/build/xteink-x4-classic
.venv/bin/python tools/check_firmware_size.py "$build/firmware.bin" "$build/partitions.bin" --slot app0 --slot app1
```

Confirm no active Mono build, source filter, test or helper requires the X3.
Preserve earlier measurements and append-only ADRs. Record the S3 results separately from M1.

## 3. Establish recovery before device testing

**M9 · Physical Classic required.** Follow [spike 15](spikes/xteink-x4-classic.md#checks-requiring-a-physical-x4-classic) and record findings in spike 11.

1. Identify the board, installed firmware, security settings and serial recovery path. Verify flash capacity and read the actual partition table.
2. Keep a private backup of the full flash. Verify the backup against a second read and document the stock recovery procedure.
3. Compare offsets, sizes, subtypes and active OTA metadata with the intended layout. Recheck the application against the actual slots.
   Stop before writing if recovery, security settings or partition compatibility remain uncertain.
4. Test an application-only installation using the verified OTA path. Preserve the bootloader, partition table, settings and filesystem.
   Verify startup orientation, controller selection and button events. Demonstrate return to stock before further device experiments.

## 4. Run the shared interface on the Classic

- Connect the device adapter to shared navigation, rendering and refresh state. Start with the simulator's standalone fixtures.
  Map side keys to Up and Down, lower buttons by physical position, and Power to short and long presses.
  Confirm the layout on hardware before finalizing action positions.
- Continue handling input during display transfers. Preserve the frame until completion and draw the latest requested destination.
  Test repeated presses during slow redraws. Never dispatch an album action against a different visible selection.
- Keep the [v1 protocol](../protocol/v1/README.md) and shared cache rules. Keep SDL2 and libcurl on the host.
  Measure internal RAM and PSRAM separately before moving large caches or artwork into external memory.
  Exercise allocation failure without losing the last usable screen.

**M10 · Physical validation.** Record panel and input results, power measurements and runtime memory in [spikes 12–14](spikes/README.md).
Verify sleep, timed wake and Power wake. Repeat peak memory tests as networking and artwork become available.
Track untested features explicitly. A successful build or simulated refresh cannot establish physical behaviour.
