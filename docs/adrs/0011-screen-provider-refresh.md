# 0011 — Manual provider refresh by screen

**Date** 2026-12-25 · **Status** Accepted

## Context

A user may change an appointment while the server still considers its calendar fresh.
Reading the cache cannot force a new provider check. A successful check may return identical data within the same second.
An earlier request or unfinished page sequence could clear a refresh indicator too soon.

## Decision

Use an authenticated, empty POST for the provider shown on Agenda or Weather.
Keep this gesture separate from [manual settings sync](0005-server-settings.md). Leave Today, music and sleep alone.

Under the cache lock, mark the provider pending before acknowledging with HTTP 202.
Keep usable data stale and missing data unavailable until the worker succeeds.
Merge duplicate requests while pending. A scheduled fetch already in progress cannot satisfy a new manual request.
Keep the [independent workers](0010-provider-refresh.md) and existing retry rules.

Show “Refreshing” immediately without changing cached status before the response.
Discard earlier reads covering that provider. After acceptance, start a new detail snapshot without a cursor.
Only a complete, validated fresh snapshot finishes the refresh successfully.
Use the [existing freshness states](0008-device-cache-consistency.md) without comparing timestamps or adding request identifiers.

## Consequences

All readers sharing that cache see the pending provider as stale when usable data exists.
Clients cannot distinguish a slow attempt from a failed attempt through status alone.
Bound accelerated polling and keep cached data visible during recovery.
