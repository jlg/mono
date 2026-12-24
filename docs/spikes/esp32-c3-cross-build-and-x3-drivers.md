# ESP32-C3 cross-build and display drivers

[Spike index](README.md) · 24 December 2026 · **No X3 required**

**Build passed.** The temporary project used FreeInk's [Xteink sample](https://github.com/Free-Ink/freeink-sdk/blob/4aee76c9d865acfadceb27cd3d44c725b46d9f57/platformio.sample.ini) with single buffering.
The target used Arduino ESP32 3.3.7 and the RISC-V GCC 14.2.0 toolchain.

- Ran `pio run -e xteink -j 4` after retrying interrupted toolchain downloads.
- Verified that PlatformIO produced both `firmware.bin` and `firmware.elf`.
- Inspected the ELF with `nm -C`. Found the shared drawing function, input handler and both display drivers.

| PlatformIO measurement | Used | Build limit |
|---|---:|---:|
| Static RAM | 17,504 bytes (5.3%) | 327,680 bytes |
| Flash | 519,740 bytes (39.7%) | 1,310,720 bytes |

**Static RAM excludes the heap-allocated framebuffer.** One X3 frame requires another 52,272 bytes.
The test omitted Wi-Fi, TLS, MPD and artwork decoding. The build limits reflect the sample board configuration.

## X3 driver tests

Both driver tests passed on the host. Run these from the pinned SDK root.

```sh
python3 libs/display/FreeInkDisplay/test/host/run_uc8253_power.py
python3 libs/display/FreeInkDisplay/test/host/run_uc8279.py
```

The tests covered UC8253 power handling and UC8279 waveform selection, cleanup and wake behaviour.

**Hardware untested.** No firmware was flashed or run on an X3.

## Test environment

- Linux Mint 21.3, G++ 11.4, SDL2 2.0.20, Python 3.11.18 and PlatformIO 6.2.0.
- [FreeInk SDK revision 4aee76c](https://github.com/Free-Ink/freeink-sdk/tree/4aee76c9d865acfadceb27cd3d44c725b46d9f57).
- Temporary test programs outside the repository. The commands in this report describe the checks performed.
- Only the SDK test commands run directly from a clean SDK checkout.
