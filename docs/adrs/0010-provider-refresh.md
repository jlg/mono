# 0010 — Independent provider refresh

**Date** 2026-12-25 · **Status** Accepted

## Context

The fixture server generates data during requests. Network calls there could block unrelated screens and settings.
[ADR 0008](0008-device-cache-consistency.md) requires independent freshness and complete snapshots.

## Decision

Run one background worker per enabled provider. Fetch immediately and publish complete results under a short lock.
Refresh today's calendar every 15 minutes and weather hourly. Supply today's weather and 24 hours from the current hour.
Refresh both at local midnight. Bound each attempt to 15 seconds and retry failures after one minute.

Keep provider results in memory. Serve previous same-day data as stale after expiry or failure.
Report unavailable before the first success, after local midnight or after restart until new results arrive.

## Consequences

Requests never wait for internet access. Startup can briefly show unavailable data.
An outage across restart relies on the handheld cache. Private appointments need no server-side disk storage.
Synthetic fixtures remain synchronous for deterministic tests.
