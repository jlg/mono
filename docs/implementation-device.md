# mono — Device

## Design principles

**Use local services only.** Keep every screen readable while offline.
Minimize redraws and preserve physical button meanings. Follow the [product design](design.md).

## Key decisions

### Startup and configuration

- Keep Wi-Fi details, server trust and the local key separate from ordinary settings.
- Load the last working settings first. Use built-in defaults on first startup.
- Fetch settings from the [Go server](implementation-server.md) after pairing, on cold startup and on manual sync.
- **Never fetch settings on a sleep wake-up, scheduled data refresh or morning reset.**
- Validate before replacing cached settings. Retain the previous copy after failures.
- Show read-only settings, applied revision, last successful sync and a contextual Sync action.
- Use local time from the server. Never query external APIs, public DNS or internet time services.

### Input and rendering

Use the [navigation and sleep rules](design.md#navigation-and-sleep) for both themes.
Keep navigation state independent of display refreshes. Render the latest destination after rapid presses.
Keep actions bound to visible content. Never play a different album during a redraw.

Use the side inputs for Up and Down. Align changing actions with the four lower press positions.
Leave unused positions blank and inactive. Hide fixed navigation hints.
Render Swiss and Retro from the same data. Map shared weather conditions to theme-specific icons.

### Power and offline behaviour

Retain the screen, selection and last input time across sleep.
Schedule dashboard resets independently of background data updates.
Use cached appointments for local transitions. Mark stale information after failed refreshes.

**Sleeping on Now Playing keeps the last song and moon icon.**
Suspend MPD polling. Do not wake for track changes.
One short Power press fetches the current song without changing screens.
Returning to Today never changes playback.

### Music

- Connect directly to moOde over LAN MPD, even when the assistant server is unavailable.
- Sample distinct albums equally. Exclude streams, loose tracks and single-track entries.
- Keep compilations and multidisc releases together. Offer fewer choices when fewer albums qualify.
- Resolve and validate the selection before replacing the queue. Order tracks by disc and track number.
- Disable shuffle, repeat, single and consume. Start the first track and verify playback.
- Offer three fresh suggestions, pause/resume and return to albums. Never expose a track picker.

## Assumptions

- The X3 provides a 528 × 792 portrait display, six navigation inputs and separate Power.
- moOde accepts MPD connections from the handheld. Album tags or folders identify complete releases.
- The hardware can retain state and wake on a timer or Power press.

## Investigation findings

- [CrossPoint Simulator](https://github.com/crosspoint-reader/crosspoint-simulator/blob/main/FORKING.md) replaces CrossPoint's hardware layer. Its interfaces must match the reader firmware.
- The MIT-licensed [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) provides display, input, battery and microSD libraries.
  Its [driver references](https://github.com/Free-Ink/freeink-sdk/blob/main/docs/display-driver-references.md) cover both X3 controllers, UC8253 and UC8279d.
- [FreeInkUI](https://github.com/Free-Ink/freeink-sdk/blob/main/docs/freeink-ui.md) documents a portable C++17 renderer with bitmap fonts and one-bit output.

**Verified:** Both desktop builds rendered identical samples. The same renderer cross-compiled for ESP32-C3 with both X3 display drivers.
See the [spike results](spikes/README.md) for test methods, previews, memory figures and the compiler warning workaround.
Physical X3 behaviour remains unverified.
The [combined build](spikes/memory-budget.md) exceeded the sample app slot. Verify the actual flash layout before flashing.

## Suggestions

### Desktop simulator

**Prefer Option C.** Build a small SDL2 simulator. Use CrossPoint as a reference.
Evaluate FreeInkUI before choosing the renderer. Start from [FreeInk's PlatformIO example](https://github.com/Free-Ink/freeink-sdk/blob/main/platformio.sample.ini).

| PlatformIO environment | Purpose |
|---|---|
| `desktop` | Native C++17 executable with SDL2, keyboard input, local files, host networking and a controllable clock |
| `native` | Headless tests with simulated time, power and network failures |
| `xteink-x3` | ESP32-C3 firmware using Arduino and FreeInk hardware drivers |

Share navigation, themes, rendering and protocol logic across targets.
Isolate display, input, storage, network, clock and power behind small interfaces.
Keep Arduino and SDL2 out of shared code.

One packed 528 × 792 frame needs **52,272 bytes**. Two need 104,544 bytes.
Prefer drawing directly into the driver's buffer. Account for the panel's landscape orientation.
Expand pixels for SDL2 only on the desktop.

### Storage

- Cache agenda, forecasts and artwork separately. Decode bounded responses incrementally.
- Store settings and their ETag together. Acknowledge revisions only after successful application.
- Use a compact album index on microSD. Refresh it after MPD library updates.
- Use monochrome thumbnails and a record icon when artwork is missing.

## Validation plan

1. **Desktop:** Extend the sample layouts to cover icons, accented characters and long titles.
2. **Firmware:** Compare each complete image with its target slot. Measure runtime heap on the X3.
3. **Interaction:** Simulate slow refreshes, chained presses, sleep and wake. Test settings sync and direct MPD access during server outages.

## TBD

- Confirm FreeInkUI supports both themes within the ESP32-C3 memory budget.
- Verify the actual X3 controller, firmware recovery, wake latency and standby current on hardware.
- Measure peak RAM during HTTPS and artwork decoding. Check redraw speed and ghosting with both themes.
- Confirm button alignment, access to Settings and long-press timing on real hardware.
- Test rapid navigation, failed syncs, interrupted queue replacement and offline music control.
