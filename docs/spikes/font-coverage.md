# 10 — Font coverage and layout

[Spike index](README.md) · 24 December 2026 · **Partial pass · No X3 required**

FreeInk's font generator accepted U+0020 through U+00FF at 28 and 44 pixels.
Both 112-pixel fonts exceeded the 16-bit glyph offset limit.
Restricting the clock to U+0030 through U+003A fixed generation.

## Verification

A C++17 FreeInkUI test compared “Reunião São João” with its unaccented version.
The bitmaps differed for all four fonts.
It also rendered “Reunião de planeamento em São João” inside a 468 × 68 pixel box.

| DejaVu bold font | Size | Short width | Long width |
|---|---:|---:|---:|
| Sans | 28 px | 274 px | 598 px |
| Sans Mono | 28 px | 272 px | 578 px |
| Sans | 44 px | 429 px | 938 px |
| Sans Mono | 44 px | 416 px | 884 px |

All long titles produced visible ink within the box. No pixels escaped its bounds.
Every long title exceeded one line. Review wrapping, truncation and unsupported glyphs separately.
Confirm physical legibility in spike 12.
