# 0004 — Versioned HTTPS and JSON

**Date** 2026-12-24 · **Status** Accepted

## Context

Short wake periods favour bounded requests. Both themes need the same data.
The server must support future features without breaking older devices.

## Decision

Pull compact, provider-independent JSON over local HTTPS. Start under `/api/v1`.
Authenticate requests with a revocable local key per device.
Combine dashboard data in one request. Fetch detailed views separately.
Ignore unknown optional fields. Use a new major version for incompatible changes.

## Consequences

Both targets can share examples and compatibility tests.
The device needs trusted server identity and time before validating certificates.
[Trust bootstrap](../spikes/local-settings-and-trust.md), pairing and endpoint details remain open.
