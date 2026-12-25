# mono

mono is a pocket-sized e-ink assistant targeting the [Xteink X4 Classic (V2)](docs/adrs/0009-x4-classic.md).
The goal is to check your day and choose music without reaching for your phone.

- See your current or next Google Calendar appointment at a glance.
- Check the hourly forecast and sunset time.
- Pick from three random albums in your collection and play one through moOde.

The handheld stays on your home network. A local server fetches calendar and weather updates.

## Status

The X4 Classic is on order. The [firmware migration plan](docs/x4-classic-port.md) covers the ESP32-S3 build and 480 × 800 layout.
The existing handheld build targets the X3. Never flash it to the Classic.

The [desktop simulator](docs/development.md#interactive-simulator) runs both themes at the earlier resolution.
Use the [fixture server](docs/development.md#run-the-fixture-server) to [test connected mode](docs/development.md#connect-the-simulator).

[Product design](docs/design.md) · [Roadmap](docs/roadmap.md) · [Developer setup](docs/development.md)
