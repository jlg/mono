# 08 — Calendar and local time

[Spike index](README.md) · 24 December 2026 · **Partial pass · No X3 required**

## Verification

A temporary Go test advanced 06:00 by one calendar day using `AddDate` in `Europe/Lisbon`.
It checked both the local hour and elapsed time.

| Start | Next local reset | Elapsed |
|---|---|---:|
| 28 March 2026 | 29 March, 06:00 | 23 hours |
| 24 October 2026 | 25 October, 06:00 | 25 hours |

Both cases passed. Schedule morning resets by local date. Adding 24 hours would shift the reset.

## Synthetic agenda

Four checks passed on 29 March 2026 using mixed UTC and Lisbon timestamps.
An overnight event remained active across the clock change. One all-day event stayed separate throughout.
The fixture excluded cancelled and declined entries.

| Lisbon time | Expected current appointment | Next |
|---|---|---|
| 02:10 | Overnight event | Earlier meeting |
| 09:30 | Earlier meeting during overlap | None |
| 10:00 | Later meeting after the earlier meeting ended | None |
| 10:30 | None | None |

The fixture assumed the earliest active meeting takes priority. It treated end times as exclusive.

## Remaining work

Check recurring series and exceptions against provider responses.
Live Google Calendar validation requires an authorized test account. No account data was accessed.
