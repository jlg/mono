# X4 Classic firmware port

**Stages 1 and 2 complete on the workstation.** [ADR 0009](adrs/0009-x4-classic.md) selects the Xteink X4 Classic (V2).
The original X4 and X4 Pro are different devices. Keep one handheld build, one desktop simulator and native tests.

## 1. Replace the build and startup path

The previous build passed the native, desktop, theme, slot and connected checks before migration.
The [Classic build](development.md#classic-startup-build) uses the pinned FreeInk SDK and the ESP32-S3 N16R8 board profile.
[Startup](../firmware/src/device/main.cpp) holds the power rail, initializes buttons and probes the display before drawing the logo.
It checks the controller, buffer, dimensions and stride before transferring the frame.
The loop polls buttons. Navigation and fixture screens currently run only in the simulator.

## 2. Port the shared renderer and simulator

The [shared frame](../firmware/src/frame.h) maps 480 × 800 portrait pixels onto 800 × 480 native storage.
The [simulator comparison](design/simulator.png) shows all five screens in Swiss and Retro.
Desktop tests compare SDL pixels with the packed frame, including sleep, empty lists and stale data.
Visual review covered accented text, long titles, both album selections and playback controls.
The four action positions assume equal spacing until hardware testing.

The simulator runs the [shared application](../firmware/src/application.cpp) with a fixed cache or a local server.
The [fixture build check](development.md#classic-fixture-link-check) links that application for the Classic without running it.

Run the [firmware checks](development.md#firmware-builds) and [integration check](development.md#integration-check) from the repository root.
These commands never flash hardware.

```sh
tools/check_firmware.sh
tools/check_fixture_build.sh
.venv/bin/python tools/check_integration.py
```

Keep provider integration, provisioning, real MPD playback and optional gestures separate.

## 3. Establish recovery before device testing

**M9 · Physical Classic required.** Follow [spike 15](spikes/xteink-x4-classic.md#checks-requiring-a-physical-x4-classic) and record findings in spike 11.

1. Identify the board, installed firmware, security settings and serial recovery path. Verify flash capacity and read the actual partition table.
2. Keep a private backup of the full flash. Verify the backup against a second read and document the stock recovery procedure.
3. Compare offsets, sizes, subtypes and active OTA metadata with the intended layout. Recheck the application against the actual slots.
   Stop before writing if recovery, security settings or partition compatibility remain uncertain.
4. Test an application-only installation using the verified OTA path. Preserve the bootloader, partition table, settings and filesystem.
   Verify startup orientation, controller selection and button events. Demonstrate return to stock before further device experiments.

## 4. Run the shared interface on the Classic

- Connect the device adapter to `Application` using the standalone fixtures.
  Pass logical buttons and elapsed time to `update`. Call `finishFrame` only after the actual panel transfer completes.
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
