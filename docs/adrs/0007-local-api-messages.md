# 0007 — Bounded local API messages

**Date** 2026-12-24 · **Status** Accepted

## Context

[ADR 0004](0004-local-protocol.md) requires compact responses and independent clients.
The [memory estimate](../spikes/memory-budget.md) excludes TLS and parser allocations.
A failed calendar update must never imply an empty day.

## Decision

Use the [v1 schemas and examples](../../protocol/v1/README.md) for both targets and the server.
Limit dashboard and hourly responses to 2 KiB each, agenda pages to 4 KiB and settings to 1 KiB.
Paginate detail views using snapshot cursors. Report availability and freshness separately for each provider.

## Consequences

Clients can bound reads and preserve working data across partial outages.
Servers must respect byte limits even when titles contain multibyte characters.
Verify these budgets against runtime memory on hardware.
