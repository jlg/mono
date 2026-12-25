# Xteink X4 Classic (V2) hardware evaluation

[Spike index](README.md) · 25 December 2026 · **Partial — physical hardware verification pending**

Could the X4 Classic run Mono and support wrist navigation and shake-to-refresh?

**Recommendation:** Test an X4 Classic purchased directly from [Xteink EU](https://eu.xteink.com/products/xteink-x4-classic-pocket-ereader) first.
Its extra memory and larger battery make it the preferred candidate for evaluation.
The [design](../design.md) still favours the X3. No hardware decision has changed.

## Hardware comparison

| Feature | X3 | Original X4 | X4 Classic (V2) |
|---|---|---|---|
| Processor | ESP32-C3 | ESP32-C3 | ESP32-S3 |
| Architecture | RISC-V RV32IMC | RISC-V RV32IMC | Xtensa LX7 |
| Cores × maximum clock | 1 × 160 MHz | 1 × 160 MHz | 2 × 240 MHz |
| Internal SRAM | 400 KiB | 400 KiB | 512 KiB |
| External PSRAM | None | None | 8 MiB |
| Flash assumed by FreeInk builds | 16 MiB | 16 MiB | 16 MiB |
| Screen | 3.7″, 259 ppi | 4.3″, 220 ppi | 4.3″, 219 ppi |
| Portrait pixels | 528 × 792 | 480 × 800 | 480 × 800 |
| One packed frame | 52,272 bytes | 48,000 bytes | 48,000 bytes |
| Battery | 650 mAh | 650 mAh | 920 mAh |
| Input | Buttons | Buttons | Buttons |

Sources include Xteink's [X3](https://www.xteink.com/products/xteink-x3) and [Classic](https://www.xteink.com/products/xteink-x4-classic-pocket-ereader) listings and an [original X4 review](https://gbatemp.net/review/xteink-x4.2718/).
Check the [FreeInk build profiles](../../firmware/vendor/freeink-sdk/platformio.sample.ini) and [Classic board notes](../../firmware/vendor/freeink-sdk/docs/xteink-x4c-support.md) for memory assumptions.
These figures describe published specifications and build targets. We measured no devices.

The [S3](https://documentation.espressif.com/esp32_s3_datasheet_en.pdf) adds hardware single-precision arithmetic and vector instructions over the [C3](https://documentation.espressif.com/ESP32-C3_Datasheet_en.pdf).
Optimized image processing could benefit.
Battery capacity alone cannot predict runtime.

## What extra memory changes for Mono

**Proposal** — Try the simulator's existing data model on the Classic before designing smaller device-specific representations.
Spend extra memory on validated data and artwork first. Keep the [single framebuffer](../adrs/0003-shared-renderer.md) and redraw only visible changes.

The [C3 estimate](memory-budget.md) left 159.4 KiB before runtime costs. The Classic's 8 MiB of PSRAM is a separate memory pool.
Measure internal SRAM and PSRAM separately. Keep room in internal memory for task stacks, networking and driver allocations.
Confirm that large allocations actually use PSRAM.

### Refreshes and offline use

- Keep the last complete agenda or forecast visible while building its replacement in PSRAM.
  Decode one page at a time. Swap only after validating the complete snapshot.
  Discard an incomplete replacement on allocation failure and mark the previous data stale.
- Keep the [v1 limits](../../protocol/v1/README.md) and try the simulator's 16-page cap first.
  Sixteen maximum-size agenda pages carry 64 KiB of input. Decoded strings and containers have different costs.
- Use PSRAM for quick navigation while awake. Persist essential offline data separately so recovery never depends on RAM retention.

### Music and artwork

Start M7 with [direct MPD access](../adrs/0006-direct-mpd.md). Test local artwork conversion before adding an image service to `monod`.
Keep a bounded album index in memory when it fits. Use microSD for larger libraries and avoid loading every cover.

| Illustrative working set | Bytes |
|---|---:|
| One packed Classic frame | 48,000 |
| Three packed 120 × 120 thumbnails | 5,400 |
| One packed 320 × 320 cover | 12,800 |
| Optional 320 × 320 RGB888 conversion buffer | 307,200 |
| Total with conversion buffer | 373,400 |

These are pixel counts multiplied by storage per pixel, using the [artwork spike](packed-album-art.md) dimensions.
The total excludes decoder workspace, source images, application state and network buffers.
Bound source dimensions before decoding. Reuse conversion storage and discard optional artwork first under pressure.
Fall back to the record icon without interrupting playback.

### What still needs measurement

Repeat a large agenda refresh, Wi-Fi reconnect and cover conversion together. Record minimum free bytes and largest free block per pool.
Measure button latency and energy use. Repeat with failed PSRAM allocations to check cached screens and direct playback.
Consider server-side artwork only if local conversion proves too expensive.

Flash capacity is independent of working memory. Extra PSRAM cannot fix the C3 sample slot overflow.
Compare the complete S3 binary against the actual device's application slot before flashing.

## Firmware access and recovery

Xteink guarantees unrestricted third-party firmware for direct website purchases.
Its warranty excludes problems caused by unofficial firmware.
[Community reports](https://github.com/crosspoint-reader/crosspoint-reader/discussions/3769) describe USB restrictions on Chinese-market Classics.

### Desktop inspection

1. Select X4 Classic in [XT-Cloud](https://xtcloud.xteink.com/firmware). Check model `ESP32S3_X4_CLA` in the [full-package listing](https://api-prod.xteink.cc/api/v2/public/firmware/full-packages/latest?model_code=ESP32S3_X4_CLA&lang=en).
2. Inspect the [web flasher](https://xtcloud.xteink.com/assets/FirmwareFlashView-1KNddJly.js). Its full-flash path requests `eraseAll: true` and writes from address zero.
3. Read the [Licorice 20261124 full image](https://overseas-cdn-file.xteink.com/admin_uploads/firmware/full/202611/24/51f9576c-a41e-4ffd-926c-90d47dba9b03/Licorice%2020261124-X4CLA-PROD-1124_135235_full-29A80203.bin) offline. The download contained 6,608,864 bytes.
4. Check the ESP32-S3 header and bootloader strings at the start. Decode 32-byte [partition entries](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/partition-tables.html) from `0x8000`.

| Offset | Region | Reserved size |
|---|---|---:|
| `0x000000` | Second-stage bootloader | 32 KiB |
| `0x008000` | Partition table | 4 KiB |
| `0x009000` | NVS settings | 20 KiB |
| `0x00E000` | OTA metadata | 8 KiB |
| `0x010000` | app0 | 7.875 MiB |
| `0x7F0000` | app1 | 7.875 MiB |
| `0xFD0000` | LittleFS | 80 KiB |
| `0xFE4000` | Core dump | 112 KiB |

**Full flashing replaces the second-stage bootloader and erases saved settings.** The package covers only part of the 16 MiB address space.
The [first-stage loader](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/startup.html) lives in permanent ROM.
Full flashing leaves security eFuses unchanged. The image cannot establish a unit's Secure Boot or flash encryption settings.
[CrossPoint Escape Hatch](https://github.com/crosspoint-reader/escape-hatch/blob/main/src/main.cpp) checks bootloader access and serial recovery separately.
We found no independent inspection of this exact release. We flashed no device.

## Mono and the simulator

The [desktop simulator](../adrs/0002-desktop-simulator.md) runs native C++ and SDL2. Switching processor architectures requires a separate firmware build.
Keep the [shared renderer](../adrs/0003-shared-renderer.md), navigation and server protocol.
Use FreeInk's `x4c` build as a reference with `FREEINK_DEVICE_X4CLASSIC=1`.
The SDK detects SSD1677, UC8179 or UC8279 panels at startup.

Both commands passed from `firmware/` using the existing desktop binary.

```sh
SDL_VIDEODRIVER=dummy .pio/build/desktop/program --once --theme swiss
SDL_VIDEODRIVER=dummy .pio/build/desktop/program --once --theme retro
```

These smoke tests used the [fixed X3 geometry](../../firmware/src/frame.h). We did not build Mono for the S3.
Proposed simulator profiles would select either geometry. The Classic loses 48 horizontal pixels and gains eight vertical pixels.
Check text wrapping, artwork and bottom button alignment in both themes.

## Motion and connectivity

FreeInk documents a QMI8658 three-axis accelerometer and three-axis gyroscope at I²C address `0x6B`.
The 400 kHz bus uses GPIO39 for SDA and GPIO38 for SCL.
Xteink advertises shake-to-flip. FreeInk reports no wired IMU interrupt, so direct motion wake appears unavailable.

**Proposed gestures:** Poll only while awake. Test short left and right wrist rotations for adjacent screens.
Require a return to neutral before repeating. Try a double shake for manual refresh.
Keep buttons available. Test sensitivity and cooldown with synthetic samples, then measure accidental triggers during normal handling.

All three models advertise 2.4 GHz Wi-Fi and Bluetooth.
The [Classic guide](https://cdn.shopify.com/s/files/1/0759/9344/8689/files/X4_Classic_User_Guide_0914.pdf?v=1789369505) shows Bluetooth on page 6.
The S3 supports BLE. Pairing and simultaneous Wi-Fi operation remain unverified.
FreeInk lists no NFC controller. An [independent reviewer](https://www.joshualowcock.com/xteink/xteink-x4c-aka-x4-v2-the-new-xteink-x4) could not detect NFC.
Leave NFC out of the design assumptions.

## Checks requiring a physical X4 Classic

1. Read [security settings](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/advanced-commands.html) with `esptool get-security-info`. Confirm serial recovery, flash size and partition layout before writing.
2. Back up the entire flash privately. Verify the backup and stock recovery path before testing Mono.
3. Prefer an application-only test preserving the stock loader and partition table. Confirm the active OTA slot first.
4. Verify PSRAM capacity, minimum free heap and largest allocation during artwork decoding and network refresh.
5. Identify the panel. Measure refresh latency, ghosting, missed presses and gesture reliability.
6. Test BLE alongside Wi-Fi. Compare awake current with polling enabled and disabled. Measure sleep current and verify timer and Power wake.
