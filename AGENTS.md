# mono

## Design principles

- Make the next appointment and today's weather easy to read at a glance.
- Keep physical controls consistent. Label only changing actions, directly above their buttons.
- Use icons when they improve readability. Avoid navigation hints for fixed controls.
- Minimize button presses, display refreshes, memory use and network traffic.
- Preserve the current screen during sleep. Keep cached information useful offline.
- **Keep the device on the local network.** Only the server contacts internet providers.
- Keep provider credentials and provider-specific logic on the server.
- Keep music independent of the assistant server. Use simple protocols and replaceable services.

## Working agreements

- Read the [product design](docs/design.md) before changing behaviour.
- Follow the [server](docs/implementation-server.md) and [device](docs/implementation-device.md) specifications.
- Preserve key decisions. Record proposals, assumptions and open questions separately.
- Keep both themes functionally identical. Keep presentation out of the server protocol.
- Document behaviour changes alongside the affected specification. Keep examples consistent across documents.
- Use plain English. Keep prose sentences under 20 words.
- Never commit real credentials or include them in logs, examples or configuration exports.

## Spikes

- Document every spike in a separate, descriptively named Markdown file under `docs/spikes/`.
- Include the question, test environment, verification steps, results and remaining uncertainties.
- Record failed and partial results, including any workarounds.
- Link the report from the [spike index](docs/spikes/README.md). Update its status and hardware requirements.

## Architecture decision records

- Record every new key design decision in a separate architecture decision record (ADR) under `docs/adrs/`.
- Number files sequentially, starting with `0001-short-title.md`.
- Include a title, date, status, context, decision and consequences.
- **Keep ADRs append-only.** Never edit, rename or delete an existing ADR.
- When a decision changes, add a new ADR linking to the record it supersedes.
