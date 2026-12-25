# 0008 — Device cache and snapshot consistency

**Date** 2026-12-25 · **Status** Accepted

## Context

[ADR 0007](0007-local-api-messages.md) defines provider freshness and paginated responses.
The device fetches the dashboard and detail views separately. They can describe different versions of the same day.
An older dashboard can still list an appointment that a newer agenda has removed.

## Decision

Cache calendar and weather independently. Keep usable data after a failed refresh and mark it stale.
Show unavailable when no usable data remains. A successful empty result replaces earlier data.

Keep the previous detail view until every page of the replacement snapshot passes validation.
If a cursor expires, discard the incomplete snapshot and restart from the first page.

Use the dashboard calendar while fresh. Otherwise, prefer a complete agenda for the same local day.
Its last successful update must be at least as recent as the dashboard calendar’s.
If that agenda has no remaining timed appointments, show “All done for today”.
Never fall back to an older appointment in that case.

Advance time locally between requests. Expire daily data at local midnight and each forecast hour when it ends.
Apply these rules before drawing Today during a sleeping reset, without contacting the server.
Redraw only when visible information changes.

## Consequences

The [device](../implementation-device.md#connected-mode) can keep screens useful during outages without showing partial lists or restoring cancelled appointments.
Repeated stale responses leave the display unchanged.
Keeping the previous snapshot during validation requires space for both versions. Verify peak memory on hardware.
