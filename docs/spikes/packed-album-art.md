# 09 — Packed album artwork

[Spike index](README.md) · 24 December 2026 · **Partial pass · No X3 required**

| One-bit image | Packed bytes |
|---|---:|
| One 120 × 120 thumbnail | 1,800 |
| Three thumbnails | 5,400 |
| One 320 × 320 cover | 12,800 |

## Verification

A temporary FreeInkUI host test generated deterministic byte patterns.
It drew three thumbnails, then tested one larger cover on a fresh frame.
Both cases used a 792 × 528 buffer in portrait orientation.

All 418,176 pixels matched the expected pattern and background in each case.
The test reused a 12,800-byte scratch array. The table shows payload sizes only.

## Remaining work

Check conversion, dithering and cache behaviour with representative artwork.
If decoding costs too much memory, consider preparing packed images in `monod`.
