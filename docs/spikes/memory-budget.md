# 05 — ESP32-C3 memory budget

[Spike index](README.md) · 24 December 2026 · **Build measured · No X3 required**

**The combined image exceeds the sample app slot by 44,032 bytes.**
The estimated RAM margin after one frame is **159.4 KiB** before runtime costs.
Neither result establishes the actual X3 limits.

## What changed

The [baseline](esp32-c3-cross-build-and-x3-drivers.md) linked FreeInkUI, display drivers and input.
The combined test used the same SDK revision and the [updated fonts](font-coverage.md).
It called Wi-Fi, HTTPS GET, ArduinoJson 7.4.2 stream parsing, SD initialization and a TCP status request for MPD.

The temporary program used dummy credentials and a placeholder certificate. It was never flashed.
It omitted full music logic, image decoding, pairing and production screens.

## Measurements in bytes

| Measurement | Baseline | Combined |
|---|---:|---:|
| PlatformIO static RAM | 17,504 | 40,756 |
| Linked RAM code, data and alignment before heap | 75,872 | 105,792 |
| One packed framebuffer | 52,272 | 52,272 |
| Estimated remaining linker region after one frame | 193,152 | 163,232 |
| PlatformIO flash usage | 519,740 | 1,309,637 |
| Actual firmware.bin size | 549,056 | 1,354,752 |

Static RAM is included in the linked footprint. Never add those rows together.

## Verification

1. Built the temporary test with `pio run -e xteink -j 4` using the toolchain from spike 03.
2. Inspected `firmware.elf` with `nm -C` and `size -A`. Confirmed linked networking, JSON, storage and drawing functions.
3. Read the RAM origin and length from `firmware.map`. Both builds used 321,296 bytes starting at `0x3fc80000`.
4. Read `_heap_start` with `nm`. The combined address was `0x3fc99d40`. Subtracting the origin gives 105,792 bytes.
5. Subtracted that footprint and one 528 × 792 one-bit frame from the region length.
6. Compared the binary file length with both app entries decoded from `partitions.bin`.

## Flash check before ordering

PlatformIO reported 99.9% usage. The complete binary exceeded both 1,310,720-byte sample slots.
The build used a generic ESP32-C3 board profile and emitted a 4 MB flash setting.

[CrossPoint's partition table](https://github.com/crosspoint-reader/crosspoint-reader/blob/develop/partitions.csv) defines 6,553,600-byte application slots.
This image would occupy 20.7% of one such slot.
Confirm the actual device layout and recovery procedure in spike 11. Never assume the sample partition table matches.

## Runtime uncertainty

The estimate excludes startup allocations, task stacks, Wi-Fi buffers, TLS handshakes, JSON storage and fragmentation.
The build configuration lists an 8 KiB Arduino loop stack and a 4 KiB TCP/IP task stack.
The actual heap may span different regions. A build cannot predict its largest contiguous allocation.

Spike 14 should measure minimum free heap and largest block throughout reconnection, TLS, parsing and artwork display.
