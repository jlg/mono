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

- **Create a new branch before starting each milestone or feature.** Never implement either directly on `main`.
- Give each branch a descriptive name, such as `milestone/m1-builds` or `feature/hourly-forecast`.
- **Agents may commit each complete change to the working branch without asking once relevant checks pass.**
- Review the staged diff. Keep each commit focused, exclude unrelated edits and describe the change clearly.
- Read the [product design](docs/design.md) before changing behaviour.
- Follow the [server](docs/implementation-server.md) and [device](docs/implementation-device.md) specifications.
- Preserve key decisions. Record proposals, assumptions and open questions separately.
- Keep both themes functionally identical. Keep presentation out of the server protocol.
- Document behaviour changes alongside the affected specification. Keep examples consistent across documents.
- Use plain English. Keep prose sentences under 20 words.
- Never commit real credentials or include them in logs, examples or configuration exports.

## Shared engineering practices

- Give each module one clear responsibility. Keep business rules independent of I/O and platform details.
- Prefer simple functions and concrete types. Introduce abstractions where dependencies vary or tests need control.
- Add tests for changed behaviour. Reproduce bugs with regression tests before fixing them.
- Test both clients and server against shared protocol examples. Cover missing data, unknown fields and malformed responses.
- Use synthetic data by default. Keep live integration tests separate and opt-in.
- Add small helpers under `tools/` when they simplify repeated work or prevent mistakes.
- Document helper inputs and usage in [development setup](docs/development.md). Return a nonzero exit code on failure.
- Run relevant checks before handing off changes. Report failures and skipped checks.

## Go server — monod

- Wire dependencies at startup. Keep HTTP handlers focused on authentication, validation and response encoding.
- Keep provider formats inside adapters. Pass normalized data to application logic and API handlers.
- Define small interfaces where callers need them. Inject clocks, storage and provider clients for deterministic tests.
- Pass `context.Context` through I/O calls. Set deadlines and bound retries and response sizes.
- Give background workers explicit shutdown paths. Preserve the last successful data when a provider fails.
- Wrap errors with context. Exclude credentials and private calendar details from logs.
- Use table-driven tests for calendar and cache rules. Use `httptest` for HTTP behaviour.
- Format changed Go files with `gofmt`. Run `go test ./...` and `go vet ./...` from the server module.
- Run `go test -race ./...` on a supported host when changing concurrent code.

## Device firmware — C++ and PlatformIO

- Share C++17 application logic and FreeInkUI rendering across desktop and device builds.
- Keep Arduino, FreeInk hardware drivers and SDL2 inside their respective platform adapters.
- Separate input handling, state transitions and rendering. Keep network calls and filesystem access outside drawing code.
- Use explicit ownership and bounded buffers. Reuse storage and avoid repeated heap allocation during redraws.
- Preserve the framebuffer during transfers. Keep input responsive during slow display updates and network requests.
- Use simulated time and input for headless tests. Cover navigation boundaries, sleep, wake and interrupted synchronization.
- Exercise both themes in the desktop simulator. Cross-compile firmware changes for the X3.
- Run the [firmware size check](docs/development.md#firmware-size-check) after each cross-build.
- Verify peak memory, power use and display timing on hardware. Label estimates and simulated results clearly.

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
