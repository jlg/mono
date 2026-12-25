# mono — Spike index

The [X4 Classic migration plan](../x4-classic-port.md) covers work before and after delivery.
Preserve X3 measurements as historical results. Record new measurements against the actual board and build.

## Before ordering · 24 December 2026

Spikes 01–10 required no physical reader. Partial results cover only the checks described in each report.

| Spike | Status | Evidence or dependency |
|---|---|---|
| 01 [SDL2 framebuffer and events](sdl2-framebuffer-and-events.md) | Passed | Exact pixel readback and event order |
| 02 [FreeInkUI desktop rendering](freeinkui-desktop-rendering.md) | Passed with workaround | Matching builds after relaxing a compiler warning |
| 03 [ESP32-C3 cross-build](esp32-c3-cross-build-and-x3-drivers.md) | Passed on host | Both X3 drivers linked |
| 04 MPD integration | Deferred | Live checks need moOde. A future `monod` adapter could handle indexing and artwork. |
| 05 [Memory budget](memory-budget.md) | Sample slot too small | 159.4 KiB estimated before runtime costs. Verify the partition layout. |
| 06 [Local settings and trust](local-settings-and-trust.md) | Partial | HTTPS, ETags, key rotation and clock checks |
| 07 [Navigation during refresh](navigation-under-refresh.md) | Partial | Synthetic SDL2 events across four simulated delays |
| 08 [Calendar and local time](calendar-local-time.md) | Partial | Lisbon clock changes verified. Live sync needs Google authorization. |
| 09 [Packed album artwork](packed-album-art.md) | Partial | Synthetic thumbnails and cover rendered correctly |
| 10 [Font coverage](font-coverage.md) | Partial | Portuguese text and clock font limits checked |

## After delivery · Physical [X4 Classic](../adrs/0009-x4-classic.md) required

**All pending.** Start with recovery. Keep direct MPD control as the baseline.

| Spike | Hardware checks |
|---|---|
| 11 Firmware recovery | Verify security settings, private backup, recovery and partition layout before writing. Confirm controller and stock restoration. |
| 12 Display and input | Measure refresh latency, ghosting, missed presses, label alignment and readability. |
| 13 Power management | Verify timed wake, Power wake, retained screens, standby current and Wi-Fi reconnect time. |
| 14 Runtime memory | Measure internal SRAM and PSRAM separately. Record minimum free bytes, largest blocks and task stack margins under load. |

Test cached settings and direct playback during an assistant server outage.

## Hardware evaluation · 25 December 2026

| Spike | Status | Evidence or dependency |
|---|---|---|
| 15 [Xteink X4 Classic (V2)](xteink-x4-classic.md) | Partial | Inspected stock firmware. Recovery, sensors, display and power checks require a physical X4 Classic. |
