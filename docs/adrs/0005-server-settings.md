# 0005 — Server-managed device settings

**Date** 2026-12-24 · **Status** Accepted

## Context

Users need to change themes and timers without flashing firmware.
Sleep wake-ups should remain predictable.

## Decision

Edit or upload settings on `monod`. Keep the device view read-only.
Sync after pairing, on cold startup and on manual refresh only.
Use ETags to avoid downloading unchanged settings.
Validate and persist changes before acknowledging the applied revision.
Keep network setup, pairing and recovery credentials separate.

## Consequences

The server shows pending changes until the device confirms adoption.
Routine wake-ups and morning resets preserve the saved configuration.
Invalid updates and server outages leave the last working settings available.
