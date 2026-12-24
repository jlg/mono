# mono

## Design principles

- Make information readable at a glance. Keep controls consistent and minimize redraws.
- Keep cached screens useful offline. Music control must work without the assistant server.
- **Keep the device on the local network.** Only the server contacts providers and holds their credentials.

## Workflow

- **Create a new, descriptively named branch for each milestone or feature.** Never implement directly on `main`.
- **Agents may commit each complete change without asking once relevant checks pass on the working branch.**
- Review the staged diff. Keep commits focused and exclude unrelated changes.
- Treat accepted [ADRs](docs/adrs/) as authoritative. Read the [design](docs/design.md) and relevant specification before changing behaviour.
- Update the affected specification and examples together. Separate assumptions, suggestions and open questions from decisions.
- Use plain English. Keep prose sentences under 20 words.
- Never commit credentials or expose secrets in logs, examples or exports. Keep private calendar details out of logs.

## Engineering and verification

- Choose the simplest design that meets current needs. Avoid speculative abstractions, unnecessary dependencies and premature optimization.
- Separate business rules from I/O. Use small interfaces where dependencies vary or tests need control.
- Test changed behaviour. Reproduce bugs with regression tests before fixing them.
- Use synthetic data by default. Keep live tests opt-in. Test clients and server against shared protocol examples.
- Add documented helpers under `tools/` when they simplify repeated work or prevent mistakes.
- Run relevant [development checks](docs/development.md#verification). Report failures and skipped checks. Distinguish simulations from hardware measurements.

### [Go server](docs/implementation-server.md#go-implementation)

- Isolate provider formats, propagate errors with context and make time and external services controllable in tests.

### [Device firmware](docs/implementation-device.md#desktop-simulator)

- Share application logic and rendering with the simulator. Bound memory use and keep input responsive during refreshes.

## Spikes

- Give every spike a separate, descriptive Markdown file under `docs/spikes/`.
- Record the question, environment, verification steps, results, uncertainties and workarounds. Include failures and partial results.
- Update the [spike index](docs/spikes/README.md) with the report link, status and hardware requirements.

## Architecture decision records

- Record each key design decision in a new, sequentially numbered ADR under `docs/adrs/`. Start with `0001-short-title.md`.
- Include title, date, status, context, decision and consequences.
- **Keep ADRs append-only.** Never edit, rename or delete existing records. Link each replacement to the record it supersedes.
