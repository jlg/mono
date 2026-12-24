# SDL2 display and event queue

[Spike index](README.md) · 24 December 2026 · **No X3 required**

**Passed.** A headless C test packed a known pattern into a 52,272-byte monochrome buffer.

1. Expand the 528 × 792 image into an SDL2 texture using the dummy video driver.
2. Read back the rendered pixels with `SDL_RenderReadPixels`. Compare against the expanded source using `memcmp`.
3. Push seven numbered synthetic events. Poll the queue and check their order.

All 418,176 pixels matched. All seven events arrived in order.
Physical buttons, keyboard mappings and navigation timing remain untested.

## Test environment

Linux Mint 21.3, GCC 11.4 and SDL2 2.0.20. The temporary C test ran outside the repository.
