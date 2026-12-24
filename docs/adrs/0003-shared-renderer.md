# 0003 — FreeInk and a shared monochrome renderer

**Date** 2026-12-24 · **Status** Accepted

## Context

Swiss and Retro need identical behaviour on both targets.
The [rendering spike](../spikes/freeinkui-desktop-rendering.md) demonstrated portable drawing with custom fonts.

## Decision

Use FreeInkUI for shared rendering and FreeInk drivers for the X3 target.
Draw into one packed, one-bit framebuffer. Expand pixels for SDL2 only on the desktop.
Keep theme selection separate from application state.

## Consequences

One 528 × 792 frame costs 52,272 bytes.
Preserve the visible frame during refresh. Keep pending input separate from the pixels being transferred.
[Cross-compilation](../spikes/esp32-c3-cross-build-and-x3-drivers.md) verified linkage. Controller detection and runtime memory still need hardware tests.
