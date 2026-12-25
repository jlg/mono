# mono — Roadmap

**Goal:** Validate the handheld experience on a workstation before testing physical hardware.
The [spikes](spikes/README.md) established feasibility. The [v1 contract](../protocol/v1/README.md) includes schemas, examples and initial response limits.

## Progress before delivery

**Handheld work:** [S1–S4](#shared-application) are complete. [M9 recovery checks](x4-classic-port.md#3-establish-recovery-before-device-testing) come first when the Classic arrives.
The M1–M5 results below predate the hardware change.

**M1 complete.** All three [build checks](development.md#firmware-builds) passed against the pinned dependencies.
**M2 complete.** The [interactive simulator](development.md#interactive-simulator) supports navigation, delayed refresh, sleep and wake.
**M3 complete.** [Swiss and Retro](design/simulator.png) render all five screens, including long titles and accented text.
**M4 complete.** The [fixture server](development.md#run-the-fixture-server) serves synthetic data.
**M5 complete.** The [connected simulator](development.md#connect-the-simulator) handles paginated data, outages and automatic recovery.
**M6 implemented.** The [connected simulator](development.md#integration-check) passed with synthetic provider responses. [Live checks](development.md#opt-in-provider-checks) remain pending.

| Milestone | Done when |
|---|---|
| M1 · Builds | Desktop, native tests and X3 cross-build run with [pinned tools](development.md). Report image size against the selected test layout. |
| M2 · Simulator | Keyboard controls navigate fixture screens. Tests cover chained presses, slow refresh, sleep and wake. |
| M3 · Themes | Both themes render every [planned screen](design.md#screens), including long titles and accented text. |
| M4 · Go server | Local fixture providers serve valid responses. Cache tests distinguish stale, empty and unavailable data. |
| M5 · Integration | The simulator reads the local API and survives outages. Unknown optional fields remain compatible. |
| M6 · Providers | Authorized calendar and weather sync handle recurrence, Lisbon clock changes and independent failures. |
| M7 · Music | An isolated MPD queue plays whole albums in order. Controls work while `monod` is offline. |
| M8 · Provisioning | Pairing, rotation, revocation and settings recovery pass interrupted-sync tests. Ordinary wake-ups retain cached settings. |

### M6 · Provider integration

| Stage | Workstation result |
|---|---|
| M6.1 · Refresh | Independent workers passed timeout, stale cache, midnight, retry and cancellation tests. |
| M6.2 · Weather | [Open-Meteo](development.md#live-weather) normalization preserved 24 consecutive hours across both Lisbon clock changes. |
| M6.3 · Calendar | [Google Calendar](development.md#live-google-calendar) tests covered authorization, token refresh, expanded instances, cancellations and declined invitations. |
| M6.4 · Integration | Both themes passed with simulated providers, a failed calendar page and recovery to an empty agenda. |

### Manual provider refresh

**M6 follow-up · Planned.** Press `R` in the connected simulator or shake the awake Classic vigorously to request a refresh.
Have `monod` fetch calendar and weather immediately, even when its caches are fresh. Keep routine polling and wake behaviour unchanged.

Keep the current view visible and mark its cached data stale immediately.
Clear each stale marker only after the device receives and validates the corresponding successful refresh.
An earlier cached response cannot clear the marker. Keep it after a failure, even if the other provider succeeds.

For example, press `R` on Today with fresh caches. Simulate a calendar timeout and a successful weather update.
Weather should become fresh while the cached appointment stays stale until calendar recovery.
Test both themes, then [verify shake detection](spikes/xteink-x4-classic.md#motion-and-connectivity) on hardware.

**Open protocol questions.** Use a dedicated authenticated endpoint or an HTTP request header?
How should the device identify completion without waiting on provider calls in the HTTP handler?

### Work that can continue before delivery

- **M6 verification.** Confirm live forecasts and recurring appointments with an authorized test account. Keep live checks opt-in.
- **M7 comes next.** Replace the fixed album sets and test [direct MPD playback](adrs/0006-direct-mpd.md) against an isolated queue.
  A server adapter for suggestions or artwork remains optional.
- **M8** covers pairing and [settings recovery](adrs/0005-server-settings.md). Resolve server trust and clock initialization before live device pairing.

## X4 Classic port · Before delivery

**Complete on the workstation.** The [ESP32-S3 startup image](development.md#classic-startup-build) fits both provisional slots.
Both themes passed desktop readback checks across [all five screens](design/simulator.png).
Native tests and connected fixture checks passed. Physical display and input checks remain open.

### Shared application

| Stage | Completed work |
|---|---|
| S1 · Synchronization | [Sync](../firmware/src/sync.cpp) runs against a transport interface. Native tests use synthetic responses without SDL2 or libcurl. |
| S2 · Application | The [controller](../firmware/src/application.cpp) coordinates input, timers, synchronization and frame transfers. |
| S3 · Rendering | [Standalone fixtures](../firmware/src/fixtures.cpp) and connected responses use the same calendar and weather rendering code. |
| S4 · Classic build | The [fixture link check](development.md#classic-fixture-link-check) includes both themes and fits both provisional slots. |

The normal firmware draws the startup logo and polls buttons. The fixture check never runs the application on hardware.

## Physical X4 Classic required

Use only Classic images. The [inspected stock layout](spikes/xteink-x4-classic.md#desktop-inspection) remains provisional until checked against the delivered device.

| Milestone | Done when |
|---|---|
| M9 · Bring-up | Verify recovery and actual slots before writing. Confirm panel orientation, startup, buttons and stock restoration. |
| M10 · Validation | Run shared screens on the Classic. Measure latency, missed input, ghosting, sleep current, wake behaviour and both memory pools. |

### Shared application follow-ups

- **S5 · After M9.** [Connect the Classic adapter](x4-classic-port.md#4-run-the-shared-interface-on-the-classic) to the shared controller using standalone fixtures.
  Map physical buttons and report actual transfer completion before reusing the frame.
- **S6 · During M10.** Repeat the simulator’s rapid presses and album selection tests on hardware.
  Measure input latency, display quality, power and memory. Repeat under network and artwork load when available.

Record results under [spikes 11–14](spikes/README.md). Revisit memory and battery tradeoffs using measured results.

## Architecture decisions

- [0001 · Local handheld and Go server](adrs/0001-local-first.md)
- [0002 · PlatformIO and SDL2 simulator](adrs/0002-desktop-simulator.md)
- [0003 · FreeInk and shared rendering](adrs/0003-shared-renderer.md)
- [0004 · Versioned local protocol](adrs/0004-local-protocol.md)
- [0005 · Server-managed settings](adrs/0005-server-settings.md)
- [0006 · Direct MPD playback](adrs/0006-direct-mpd.md)
- [0007 · Bounded local API messages](adrs/0007-local-api-messages.md)
- [0008 · Device cache and snapshot consistency](adrs/0008-device-cache-consistency.md)
- [0009 · X4 Classic target](adrs/0009-x4-classic.md)
- [0010 · Independent provider refresh](adrs/0010-provider-refresh.md)
