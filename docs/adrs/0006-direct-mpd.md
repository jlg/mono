# 0006 — Direct album playback through MPD

**Date** 2026-12-24 · **Status** Accepted

## Context

The handheld should control moOde during assistant server outages.
Large libraries and artwork may exceed device resources.

## Decision

Send playback commands directly to moOde through local MPD.
Offer up to three random albums. Validate the selected release before replacing the queue.
Play in disc and track order. Keep pause, resume and current track queries independent of `monod`.

## Consequences

The device needs LAN access to MPD.
An optional `monod` adapter could prepare suggestions or [packed artwork](../spikes/packed-album-art.md).
Defer that choice until library measurements justify it. Preserve direct playback if the adapter becomes unavailable.
