# mono — Server

## Design principles

**Only the server contacts internet providers.** Keep secrets here and responses small.
Serve cached data quickly. Keep the [device](implementation-device.md) independent of provider formats.
Follow the [product design](design.md).

## Key decisions

- Run the Go service `monod` on a Raspberry Pi or local workstation.
- Manage location, timezone, Google calendars and provider credentials on the server.
- Normalize calendar, weather and time data. Leave rendering and icon selection to the handheld.
- Keep moOde outside this service. The handheld connects directly through MPD.
- Use one reusable, revocable local API key per device. Keep provider keys and OAuth tokens off the device.

### Data and failure handling

| Source | Server responsibility |
|---|---|
| Google Calendar | Expand recurrences, exclude cancelled and declined events, and resolve local dates and overlaps. |
| Weather | Supply daily conditions, highs, lows, rain probability, sunrise, sunset and hourly forecasts. |
| Clock | Supply local time, timezone and daylight-saving transitions without requiring public time services on the device. |

Refresh each provider independently. Keep the last successful result and its timestamp.
Distinguish empty, unavailable and stale data. A failed calendar request must never imply a free day.

### Live provider refresh

Follow [ADR 0010](adrs/0010-provider-refresh.md). Run each enabled provider independently from startup.
Return cached data immediately, including during refresh. Publish only complete results.
Keep same-day results in memory until local midnight. Restart with empty caches.
Refresh calendars every 15 minutes and weather hourly. Limit attempts to 15 seconds and retry failures after one minute.
For example, a calendar timeout leaves yesterday’s events unavailable and today's successful weather unchanged.

### Manual provider refresh

Follow [ADR 0011](adrs/0011-screen-provider-refresh.md) and the [refresh endpoints](../protocol/v1/README.md#manual-provider-refresh).
Mark the selected cache pending and wake its worker before returning 202. Combine requests while pending.
Expire that provider’s existing snapshots under the same lock when it becomes pending.
Ignore a scheduled result if a manual request arrived during that attempt. Run the requested fetch next.
Clear pending when that attempt finishes. A failure keeps same-day data stale until recovery.
Schedule the next refresh from the new attempt. Local fixtures regenerate on the next read.

### Calendar

Enable [Google Calendar](development.md#live-google-calendar) with read-only event access.
Request [expanded instances](https://developers.google.com/workspace/calendar/api/v3/reference/events/list) between consecutive Lisbon midnights. Use each instance's actual times after exceptions.
Exclude cancellations and the owner's declined invitations. Keep all-day dates separate with exclusive ends.
Show “Busy” for unnamed appointments. Combine configured calendars in one refresh.
Reject the refresh if any calendar or page fails. Limit each calendar to 16 provider pages.
Check that the combined agenda fits the [device's 16-page limit](../firmware/src/snapshot.cpp) before publication.

### Weather

Enable [Open-Meteo](development.md#live-weather) explicitly. Default to Lisbon coordinates and Europe/Lisbon time.
Request two forecast days with Unix timestamps. Use today's daily temperature range, maximum precipitation probability, conditions, sunrise and sunset.
Convert the current hour and next 23 hours by instant. Round Celsius values to whole degrees.
Map unsupported weather codes to `unknown`. Reject incomplete forecasts before replacing the cache.

### Settings

**The server is the sole editor.** Support configuration uploads without reflashing the handheld.
Store theme, navigation timing, sleep delay, both dashboard resets and the local MPD address per device.
Track desired and applied revisions separately. Show pending changes until the device confirms adoption.
Never export secrets with ordinary settings.

## Go implementation

- Wire dependencies at startup. Keep HTTP handlers focused on authentication, validation and response encoding.
- Normalize provider data inside adapters. Define small interfaces where callers need them.
- Pass `context.Context` through I/O calls. Set deadlines, bound retries and stop background workers on shutdown.
- Wrap errors with operational context. Keep credentials and calendar details out of logs.
- [Report refresh failures](development.md#provider-logs) using local labels and HTTP status codes. Omit provider messages, URLs and response bodies.
- Use controlled clocks, storage and provider clients to test cache expiry and calendar boundaries.
- Exercise HTTP behaviour with `httptest`. Follow the [development checks](development.md#verification).

### M4 fixture server

[Run monod locally](development.md#run-the-fixture-server) with one synthetic device and a preconfigured certificate.
The server listens on IPv4 loopback. Restart with a new key to revoke the old key.
Settings match the [shared example](../protocol/v1/examples/settings.json). Applied revisions, snapshots and provider caches live in memory.

Use the host clock in Europe/Lisbon. Generate appointments for the local day and 24 hourly forecasts.
Refresh on demand after 15 minutes for calendar data and one hour for weather.
Retry failed fixtures on the next request. Discard yesterday's results at local midnight.
Stale mode seeds a successful result at startup, then simulates failed refreshes.
Unavailable mode starts without a cached result. Empty mode simulates a successful calendar with no events.

Keep up to 32 paginated snapshots for five minutes each.
Expired or evicted cursors return HTTP 410.
Pairing and persistent settings recovery belong to M8.

## Assumptions

- The host has an accurate clock and internet access for provider updates.
- The owner can authorize read-only Google Calendar access from a browser.

## Local protocol

Use versioned HTTPS and compact JSON. Authenticate with `Authorization: Bearer <local-key>`.
Keep the API on the LAN. Identify the device from its credential.
Follow [ADR 0004](adrs/0004-local-protocol.md) and [ADR 0005](adrs/0005-server-settings.md).
Return an ETag with device settings. Reply with HTTP 304 when the supplied `If-None-Match` value matches.

Use the [v1 messages and limits](../protocol/v1/README.md) for endpoints, authentication, settings acknowledgements and errors.
Test independent provider failures with the shared synthetic examples.

## Suggestions

### Pairing and key rotation

1. Provision server trust during Wi-Fi setup. Discover the server through local mDNS or a configured LAN address.
2. Display a short-lived code on the handheld. Require approval through an authenticated local admin page.
3. Bind approval to a private pairing session. Rate-limit attempts and expire the code after five minutes.
4. Deliver the device key over verified HTTPS. Keep keys out of URLs and logs.

For routine rotation, keep the old key active until the replacement authenticates successfully.
Persist pending rotation across restarts. Allow delivery during normal sync, independently of settings downloads.
For loss or compromise, revoke all device keys immediately. Require fresh pairing.

### Operations

Consider SQLite and a systemd service.
Use the [desktop simulator](implementation-device.md#desktop-simulator) to test the same local API as the handheld.
Test partial outages, expired credentials, interrupted rotation, configuration rollback and older clients.

## TBD

### Devices and provisioning (M8)

- Should one server support multiple handhelds? Which provider data can they share?
- How should the handheld establish server trust and initialize its clock before validating certificates?
- How should the server recover desired and applied settings revisions after a restart?
- How should administrators authenticate and recover devices after server replacement?

### Deployment

- Verify response budgets on hardware. Confirm provider quotas and deployment targets.
