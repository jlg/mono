# 0009 — Target the Xteink X4 Classic (V2)

**Date** 2026-12-25 · **Status** Accepted

## Context

The X4 Classic has been ordered. [Spike 15](../spikes/xteink-x4-classic.md) identifies its ESP32-S3 and 480 × 800 portrait display.
The existing X3 build exercises startup and button polling. Its display and build checks use different hardware assumptions.

## Decision

Target the X4 Classic for handheld development and hardware validation.
This supersedes the X3 target in [ADR 0003](0003-shared-renderer.md).
Keep FreeInk, the shared renderer and one packed framebuffer.
Use the Classic's dimensions for the [desktop simulator](0002-desktop-simulator.md) and handheld.

## Consequences

The port can replace the X3 build without introducing device selection or maintaining two layouts.
Review both themes at 480 × 800. One frame needs 48,000 bytes.
Keep panel detection because Classic units ship with different controllers.
Verify recovery, memory and power on the ordered device. Earlier X3 results remain historical evidence.
