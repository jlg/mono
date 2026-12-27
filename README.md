# mono

mono is a pocket-sized e-ink assistant targeting the [Xteink X4 Classic (V2)](docs/adrs/0009-x4-classic.md).
The goal is to check your day and choose music without reaching for your phone.

- See your current or next Google Calendar appointment at a glance.
- Check the hourly forecast and sunset time.
- Pick from three random albums in your collection and play one through moOde.

The handheld stays on your home network. A local server fetches calendar and weather updates.

## Status

The X4 Classic is on order. The ESP32-S3 startup build draws a logo and polls buttons.
[Recovery and hardware testing](docs/x4-classic-port.md#3-establish-recovery-before-device-testing) are pending. Do not flash the build.

The [desktop simulator](docs/development.md#interactive-simulator) runs [both themes](docs/design/simulator.png) at 480 × 800.
Run [`tools/dev.sh`](docs/development.md#start-the-server-and-simulator) to start the server and connected simulator together.
Use `tools/dev.sh --live` after Google setup to try both providers.

Provider access is opt-in. Enable [Open-Meteo](docs/development.md#live-weather) and [Google Calendar](docs/development.md#live-google-calendar) independently.
Both providers work with live data. The simulator also passed [integration tests](docs/development.md#integration-check) with synthetic responses.

[Product design](docs/design.md) · [Roadmap](docs/roadmap.md) · [Developer setup](docs/development.md)
