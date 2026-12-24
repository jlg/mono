# 0001 — Local handheld and Go server

**Date** 2026-12-24 · **Status** Accepted

## Context

The handheld needs calendar and weather data without storing provider credentials.
Provider changes should require no firmware update.

## Decision

Run `monod` in Go on a Raspberry Pi or workstation.
Only the server contacts internet providers. It normalizes and caches calendar, weather and local time.
The handheld contacts local services only. It caches the last usable data and renders each screen.

## Consequences

The server keeps provider credentials. The device holds its own local credential.
Show stale data during outages. Never interpret a failed calendar request as an empty day.
Music remains independent under [ADR 0006](0006-direct-mpd.md).
