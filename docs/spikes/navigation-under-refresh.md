# 07 — Navigation during display refresh

[Spike index](README.md) · 24 December 2026 · **Partial pass · No X3 required**

A temporary C++17 model used SDL2 keyboard events and a simulated clock.
It recorded the latest requested screen while a refresh was pending.

## Verification

Run each sequence from Today with 200, 500, 1,000 and 2,000 ms display delays.

| Sequence | Gap | Expected final screen |
|---|---:|---|
| Power, Up, Up | 150 ms | Music |
| Power three times | 150 ms | Music |
| Power, Down, Down | 999 ms | Music |
| Power, Up | 1,000 ms | Weather |
| Power three times, Up | 999 ms | Agenda |

All 20 cases reached the expected screen. Each simulated wake press preserved that screen.
Power, Up, Up caused three refreshes at 200 ms and two at longer delays.

## Limits

The model assumed input processing continued during refresh. It used simulated sleep and no network.
[FreeInk's X3 display path](https://github.com/Free-Ink/freeink-sdk/blob/4aee76c9d865acfadceb27cd3d44c725b46d9f57/libs/display/FreeInkDisplay/src/FreeInkDisplay.cpp) can fall back to blocking refreshes.
Spike 12 must check missed presses and visible action alignment on both controller types where available.
