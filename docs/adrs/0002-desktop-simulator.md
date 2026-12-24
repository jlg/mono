# 0002 — PlatformIO and an independent SDL2 simulator

**Date** 2026-12-24 · **Status** Accepted

## Context

We need to test interactions before hardware arrives.
CrossPoint's simulator expects interfaces specific to its reader firmware.

## Decision

Use PlatformIO for desktop, headless test and ESP32 builds.
Keep shared application code compatible with C++17.
Use SDL2 for desktop display and input. Isolate time, power, storage and networking behind platform interfaces.

## Consequences

[Desktop tests](../spikes/navigation-under-refresh.md) can vary timing without a physical display.
Cross-compile regularly to catch toolchain and resource differences.
Measure latency, power consumption and actual button behaviour on hardware.
