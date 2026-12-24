# 06 — Local settings and trust

[Spike index](README.md) · 24 December 2026 · **Partial pass · No X3 required**

A temporary Go 1.27.1 test used a loopback HTTPS server, synthetic credentials and in-memory state.

## Verification

- A valid credential fetched the sample settings with HTTP 200.
- Sending the matching ETag returned HTTP 304 with an empty body.
- The previous credential worked until the replacement authenticated. Subsequent requests with the previous credential returned HTTP 401.
- Revocation rejected the replacement too.

The default Go test certificate starts at the Unix epoch. A clock set to that instant passed verification.
One second earlier, TLS rejected the certificate as expected.

## Remaining work

Plan trusted time at first boot before relying on HTTPS for clock updates.
Test actual pairing, server restarts, interrupted rotation and device-side certificate checks.
The fixture used preconfigured trust. It did not establish first contact.
