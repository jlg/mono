# mono — Roadmap

**Goal:** Validate the handheld experience on a workstation before testing physical hardware.
The [spikes](spikes/README.md) established feasibility. The [v1 contract](../protocol/v1/README.md) includes schemas, examples and initial response limits.

## Before hardware arrives

**M1 complete.** All three [build checks](development.md#firmware-builds) passed against the pinned dependencies.
**M4 complete.** The [fixture server](development.md#run-the-fixture-server) is ready for simulator integration.
**M2 complete.** The [interactive simulator](development.md#interactive-simulator) supports navigation, delayed refresh, sleep and wake.
**M3 complete.** [Swiss and Retro](design/simulator.png) render all five screens, including long titles and accented text.
**M5 complete.** The [connected simulator](development.md#connect-the-simulator) handles paginated data, outages and automatic recovery.
**Next is M6.** Integrate calendar and weather providers. Keep live checks opt-in.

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

Use synthetic data until trusted access works. Resolve server trust and clock initialization before live device pairing.
M7 can start independently. A music adapter remains optional.

## X4 Classic port · Before delivery

The ordered [X4 Classic (V2)](adrs/0009-x4-classic.md) is the handheld target. M1–M5 results cover the earlier builds.
Replace the startup build and size check with ESP32-S3 equivalents. Verify both themes and controls at 480 × 800.

## Physical X4 Classic required

**Do not flash the combined spike image.** It exceeds the [sample app slot](spikes/memory-budget.md) by 44,032 bytes.

| Milestone | Done when |
|---|---|
| M9 · Bring-up | Verify controller, backup, recovery and partition layout before flashing. Check the final image against actual slots. |
| M10 · Validation | Measure display latency, missed input, ghosting, sleep current, timed wake and peak heap under load. |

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
