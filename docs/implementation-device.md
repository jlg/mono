# mono — Device

The [X4 Classic migration plan](x4-classic-port.md) tracks the gap between this specification and current builds.
The handheld target is the ESP32-S3 Classic. Keep one shared 480 × 800 portrait layout.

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
Swiss and Retro must offer identical actions and behaviour. Map shared weather conditions to theme-specific icons.
Keep input handling, state transitions and rendering separate. Drawing code must never access the network or filesystem.
Keep input responsive during network requests and display transfers. Preserve the framebuffer until each transfer finishes.

### Theme rendering

Pass the theme separately from navigation state. Use [the simulator switch](development.md#interactive-simulator) to preview each theme.
Both themes render the same fixtures, sleep indicator and button positions.
Swiss uses DejaVu Sans Bold. Long headings and album suggestions use body text when the title font would truncate them. Retro uses DejaVu Sans Mono Bold.
Render small Retro labels and body text at native resolution for readability.
Use 2× pixels for Retro titles and 8× pixels for the clock.
Text fonts include Latin-1 letters. Clock fonts contain digits and a colon.
Agenda titles wrap to two lines. Other titles use one line. Truncate overflow with an ellipsis.
The record stands in for missing album artwork.

### Power and offline behaviour

Retain the screen, selection and last input time across sleep.
Schedule dashboard resets independently of background data updates.
Follow the [v1 response limits and cache rules](../protocol/v1/README.md).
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

- The Classic provides two side keys, four lower buttons and separate Power.
- moOde accepts MPD connections from the handheld. Album tags or folders identify complete releases.
- The hardware can retain state and wake on a timer or Power press.

## Classic hardware

Use the [pinned FreeInk Classic profile](../firmware/vendor/freeink-sdk/docs/xteink-x4c-support.md) for board power, digital buttons and panel selection.
Keep SSD1677, UC8179 and UC8279 detection. Verify panel orientation and lower button order on the delivered unit.
The [hardware evaluation](spikes/xteink-x4-classic.md) reports 16 MiB flash and 8 MiB PSRAM. Confirm both during bring-up.
Keep essential data recoverable across sleep. Treat optional artwork as disposable under memory pressure.

## Investigation findings

The following results describe the original X3 investigation.

- [CrossPoint Simulator](https://github.com/crosspoint-reader/crosspoint-simulator/blob/main/FORKING.md) replaces CrossPoint's hardware layer. Its interfaces must match the reader firmware.
- The MIT-licensed [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) provides display, input, battery and microSD libraries.
  Its [driver references](https://github.com/Free-Ink/freeink-sdk/blob/main/docs/display-driver-references.md) cover both X3 controllers, UC8253 and UC8279d.
- [FreeInkUI](https://github.com/Free-Ink/freeink-sdk/blob/main/docs/freeink-ui.md) documents a portable C++17 renderer with bitmap fonts and one-bit output.

**Verified:** Both desktop builds rendered identical samples. The same renderer cross-compiled for ESP32-C3 with both X3 display drivers.
See the [spike results](spikes/README.md) for test methods, previews, memory figures and the compiler warning workaround.
The [combined build](spikes/memory-budget.md) exceeded the C3 sample app slot. That result applies only to the sample layout.

## Build decisions

[ADR 0009](adrs/0009-x4-classic.md) selects the X4 Classic (V2). The ESP32-S3 startup build and simulator share the Classic geometry.

### Desktop simulator

Keep the [independent SDL2 simulator](adrs/0002-desktop-simulator.md) and [shared FreeInkUI renderer](adrs/0003-shared-renderer.md).
Follow the [development setup and image checks](development.md).

| PlatformIO environment | Purpose |
|---|---|
| `desktop` | Native C++17 executable with SDL2, keyboard input, local files, host networking and a controllable clock |
| `native` | Headless tests with simulated time, power and network failures |
| `xteink-x4-classic` | ESP32-S3 startup logo and button polling. Connect shared navigation after M9 recovery checks. |

The [simulator](development.md#interactive-simulator) renders the same cache format in standalone and connected modes.
[Standalone fixtures](../firmware/src/fixtures.cpp) provide a fixed dashboard, agenda and forecast without a server.
The application derives scroll limits from the active cache. Only connected sessions update it during navigation.
Music still uses two fixed sets of synthetic albums.
The simulator assumes playback starts on selection. Preserve the selected album and pause state across screen changes and resets.
Entering Music through navigation reopens Now Playing while playing or paused. Albums opens suggestions directly.
During playback, forward navigation from Albums returns to Now Playing. Backward navigation still reaches Agenda.
At exactly 1,000 ms, the default navigation window has closed.
A wake press leaves that window closed. Now Playing occupies Music's position in the loop.
During transfers, keep the visible actions separate from the requested screen.
Ignore front buttons when the visible screen differs from the destination.
Use the visible album choices during a redraw.

Share navigation, themes, rendering and protocol logic across targets.
Isolate display, input, storage, network, clock and power behind small interfaces.
Keep Arduino, FreeInk hardware drivers and SDL2 inside platform adapters.

The shared [application](../firmware/src/application.h) accepts elapsed milliseconds, logical buttons and manual refresh requests.
The adapter supplies one monotonic timeline and reports completed transfers before dispatching input.
Call `beginFrame` after updates. A true result starts a transfer.
Keep the frame unchanged until the adapter calls `finishFrame`. The next draw uses the latest destination.
SDL2 handles time jumps, simulated delays and window exposure.

Use one packed frame on the Classic and simulator.
The native 800 × 480 buffer uses 100 bytes per row and **48,000 bytes** total.
Prefer drawing directly into the driver's buffer. Account for the panel's landscape orientation.
Make buffer ownership explicit. Reuse bounded storage across redraws.
Expand pixels for SDL2 only on the desktop.

## Suggestions

### Storage

- Cache agenda, forecasts and artwork separately. Decode bounded responses incrementally.
- Store settings and their ETag together. Acknowledge revisions only after successful application.
- Use a compact album index on microSD. Refresh it after MPD library updates.
- Use monochrome thumbnails and a record icon when artwork is missing.

## Validation plan

1. **Headless:** Simulate time and input. Test navigation timeout boundaries, chained presses, sleep, wake and interrupted synchronization.
2. **Desktop:** Check both themes with icons, accented characters and long titles. Simulate slow refreshes and server outages.
3. **Firmware:** Check the [startup image](development.md#classic-startup-build) and [fixture build](development.md#classic-fixture-link-check) against both provisional slots.
4. **Hardware:** Measure peak memory, power use and display timing on the Classic. Record results in the [spike index](spikes/README.md).

## TBD

- Verify both themes on the physical panel during [S6](roadmap.md#shared-application-follow-ups). Measure internal SRAM and PSRAM separately.
- Verify the actual Classic controller, firmware recovery, wake latency and standby current on hardware.
- Check peak RAM during HTTPS and artwork decoding. Inspect both themes for ghosting.
- Confirm button alignment, access to Settings and long-press timing on real hardware.
- During M7, test interrupted queue replacement and direct MPD playback while the assistant server is offline.

## M5 · Simulator integration

### Shared data decoder

Both builds compile the same ArduinoJson decoder for dashboard, agenda and hourly responses.
Check the complete body limit before parsing. Validate each candidate before replacing usable data.
Compare appointment and forecast instants using their explicit offsets. Preserve local times for display.

Native tests use the shared [v1 examples](../protocol/v1/README.md) and invalid responses.
A 4,096-byte agenda test used eight all-day titles and eight events with 96-character titles.
Peak requested JSON storage was 6,214 bytes on the desktop, with a 32 KiB allocation limit.
This excludes allocator overhead, input, decoded objects, stack and networking.
Measure decoder allocations on the Classic with networking active. The startup build alone cannot establish runtime costs.

### Detail screens

Fetch Agenda and Weather on demand. Decode each response before requesting the next cursor.
Keep the previous view until the new snapshot completes. Restart once after cursor expiry.
Reject repeated cursors, inconsistent snapshots and reversed times. Limit each snapshot to 16 pages.
Keep all-day titles ahead of timed appointments. Count both kinds of appointment in the same list.
Display pages span five rows and advance by four, independently of API pagination.
Count only pages that add a new row. Clamp to the last page when a snapshot shrinks.
Compress the rectangle spacing to fit long lists. Hide the indicator for empty and single-page lists.

### Connected mode

The shared [sync logic](../firmware/src/sync.cpp) schedules requests, validates snapshots and decides when to redraw.
The [transport](../firmware/src/transport.h) starts, polls and cancels one request at a time.
Native tests use synthetic responses without SDL2 or libcurl.

The [desktop client](development.md#connect-the-simulator) polls libcurl without waiting for network traffic.
Use one verified loopback connection at a time. Limit each request to four seconds.
Read the dashboard every minute while awake. Refresh visible details every minute.
Retry failed or stale reads after ten seconds. Sleep cancels the active transfer. Wake requests fresh data.
Settings and pairing remain outside this simulation.

Cache validated responses in memory for the session. Preserve each usable source independently during failures.
Show a 48 × 48 X-eyed face beside “Stale” on Agenda and Weather.
On Today, mark each stale section separately. For example, a calendar outage leaves fresh weather unmarked.
Show unavailable when a source has no usable data.
The [enlarged preview](design/stale.png) shows Swiss on the left and Retro on the right.

Advance server time locally using the supplied offset transition. Recalculate the next 06:00 reset in local time.
A sleeping reset advances cached time and expires old data before drawing Today. It makes no requests.
A successful response anchors the simulated clock to server time again.

Use a complete same-day agenda when the dashboard calendar is stale and the agenda is at least as recent.
An empty or exhausted agenda means no remaining appointments. Never restore an older appointment in that case.
Remove each forecast hour when it ends. Keep the previous first hour visible when possible.
For example, after one hour expires, the row at offset eight moves to seven. Show the page starting at four.
Redraw only when visible data changes. Repeated stale responses leave the display alone.

### Manual provider refresh

Use the [screen-specific action](design.md#manual-refresh) only when the visible screen matches the requested screen.
Ignore repeat input for two seconds and while that provider is refreshing.
Count accepted gestures as input. Keep separate timers for Agenda and Weather.

Show the same arrow during the POST and subsequent reads. Cancel any older dashboard or matching detail request.
Discard incomplete pages. When the POST completes or times out, mark the matching detail and summary stale if usable.
For example, a failed Weather POST leaves fresh calendar data unchanged on Today.
After [acceptance](../protocol/v1/README.md#manual-provider-refresh), read the first page after one second.
Wait two seconds before retrying, then four seconds between further attempts.
Skip stale continuations. Keep polling after navigation while awake. Sleep cancels the transfer and resets the polling schedule.

Stop accelerated polling after 20 seconds, a transport error or an invalid snapshot. Preserve cached rows and resume normal retries.
On success, replace the complete detail and reread the cached dashboard. Only the selected provider receives a forced request.

The [integration check](development.md#integration-check) verifies recovery with synthetic providers and a stalled connection.
