# mono local API v1

Use HTTPS on the LAN under `/api/v1`. Every request requires a device key.
Send UTF-8 JSON with `Content-Type: application/json` when a body exists.
Use the named [JSON Schema](schema.json) definition for each message, such as `#/$defs/dashboard`.
Enable date and date-time format checks. Ignore unknown optional fields, including nested fields.
Change the major version for incompatible changes.

## Integer encoding

Encode every schema-defined integer as a plain decimal JSON number.
Reject decimal points and exponents, even when the value is mathematically integral.
For example, accept [7](examples/ack.json) and reject [7.0](invalid/ack.decimal.json) and [7e0](invalid/ack.exponent.json).
Check the original number syntax during decoding. JSON Schema alone cannot enforce this rule.

## Messages and limits

| Request | Success | Definition and example | Maximum body bytes |
|---|---|---|---:|
| GET /dashboard | 200 | [dashboard](examples/dashboard.json) | 2048 |
| GET /calendar/today | 200 | [agenda](examples/agenda.json) | 4096 |
| GET /weather/hourly | 200 | [hourly](examples/hourly.json) | 2048 |
| POST /calendar/refresh | 202 | [Calendar refresh](#manual-provider-refresh) | 0 request, 0 response |
| POST /weather/refresh | 202 | [Weather refresh](#manual-provider-refresh) | 0 request, 0 response |
| GET /device/config | 200 or 304 | [settings](examples/settings.json) | 1024 or 0 |
| POST /device/config/ack | 204 | [ack](examples/ack.json) request | 128 request, 0 response |
| Any failure | See below | [error](examples/error.unauthorized.json) | 256 |

These initial budgets cover the complete uncompressed body, including optional fields and whitespace.
Examples use indentation for reading. Minify them for transmission.
Bound reads even without Content-Length. Reject oversized or malformed responses and retain the last usable cache.
Decode pages incrementally. Measure both memory pools during [Classic hardware testing](../../docs/spikes/README.md).

## Authentication and settings

The [auth](examples/auth.json) definition models the normalized authorization header with a synthetic value.
Use a single Bearer header. Identify the device from its key before processing conditional requests.
Keep keys out of URLs, logs and settings. Never follow redirects to external services.

```http
GET /api/v1/device/config HTTP/1.1
Host: mono.local
Authorization: Bearer synthetic-example
If-None-Match: "7"
```

Return the desired settings with a strong ETag containing the quoted revision.
A matching tag returns 304 with the same ETag and no body.
Only send a tag for a saved, usable configuration.
Sync after pairing, on cold startup and on explicit settings sync. Keep settings across ordinary wakes and morning resets.

Validate the complete revision before saving settings and ETag together.
Check that MPD resolves locally and restrict connections to LAN destinations.
Measure inactivity from the last input. Use local calendar time for `resetLocal`.
Keep the previous configuration on failure.
After persistence and successful application, POST the applied revision. Retry lost acknowledgements on the next sync, including after 304.
Accept duplicate acknowledgements. Never let a delayed acknowledgement regress the applied revision or clear a newer pending change.
Assign increasing per-device revisions, including for rollbacks.

## Time and data

Use RFC 3339 timestamps with whole seconds and explicit offsets.
Supply the IANA zone and local time in `clock`.
Give the next offset change at its instant with the new offset. Use null when none exists.
Compare instants across offset changes. The [hourly example](examples/hourly.json) shows two distinct Lisbon hours.
Schedule morning resets by local date. The [calendar spike](../../docs/spikes/calendar-local-time.md) found 23-hour and 25-hour intervals.

Return HTTP 200 for individual provider outages. Treat calendar and weather independently.

- `fresh` means a successful, unexpired result. `updatedAt` records the last successful refresh.
- `stale` preserves that timestamp and usable data during manual refresh, after expiry or after failure. Mark cached information visibly.
- `unavailable` means no usable result for the requested period. Omit timestamps and payload fields for that source.
  Preserve usable device data as stale. Never infer a free day from a [failure](examples/dashboard.partial.json).

Include timed events intersecting the local day. Keep original boundaries, with inclusive starts and exclusive ends.
Sort by start, then end, then title. Select the first active appointment as `current`.
Select the first future start today as `next`. Use null for absent appointments.
Two nulls mean no remaining timed appointments. An [empty agenda](examples/agenda.empty.json) has two empty lists.
Keep all-day titles separate. Cap titles at 96 Unicode code points. Omit descriptions, guests and provider identifiers.

Use whole degrees Celsius and integer rain percentages. Map unsupported conditions to `unknown`.
Daily weather covers the dashboard's local date. Sort hourly forecasts by instant.

## Manual provider refresh

Send an authenticated POST with no query parameters and an empty body.
Use `/calendar/refresh` for Agenda and `/weather/refresh` for Weather. Keep settings sync separate.

```http
POST /api/v1/calendar/refresh HTTP/1.1
Host: mono.local
Authorization: Bearer synthetic-example
Content-Length: 0

```

Return `202 Accepted` with an empty body after marking only that provider pending.
Combine overlapping manual requests for the same provider. A scheduled attempt already running cannot satisfy the request.
While pending, new reads return `stale` with the last usable data or `unavailable` without it.
Only a successful provider check can restore `fresh`. A fast check may finish before the first read.

When a provider becomes pending, the server expires its existing cursors for all readers.
For example, a calendar refresh makes older agenda cursors return HTTP 410. Weather cursors remain valid.
Discard older requests and cursors for that provider. After acceptance, read the corresponding detail endpoint from page one.
For example, `GET /api/v1/calendar/today` may return a [stale page](examples/agenda.stale.json).
Retry without its cursor. Accept a complete [fresh agenda](examples/agenda.json), including a [successful empty result](examples/agenda.empty.json).
The forecast uses `GET /api/v1/weather/hourly` with the same rules.
Validate every page before replacing cached rows. Values and `updatedAt` may remain unchanged after success.

## Pagination

Start without a cursor. Send `?cursor=page_2` for the [example continuation](examples/agenda.stale.json).
Keep cursors opaque and scoped to the device, endpoint and snapshot.
Send up to eight all-day titles and eight timed events per agenda page, or twelve hourly entries.
Stop earlier to respect byte limits. Each continuation must advance through the same ordered snapshot.
Omit `nextCursor` on the last page. Restart after expiry and discard incomplete pages from the previous snapshot.

## Errors

| HTTP status | Error code | Action |
|---|---|---|
| 400 | bad_request | Correct the request |
| 401 | unauthorized | Check the device key. Missing, invalid and revoked keys receive the same response |
| 409 | unknown_revision | Fetch settings again during the next sync |
| 410 | expired_cursor | Restart pagination |
| 503 | unavailable | Keep cached data and retry later |

Include `WWW-Authenticate: Bearer` on 401. Never return private details in errors.

## Open questions

Trust bootstrap, first-boot time, pairing and key rotation remain open.
The [trust spike](../../docs/spikes/local-settings-and-trust.md) used preconfigured trust.
Capability discovery remains optional. Music control goes directly to MPD.
