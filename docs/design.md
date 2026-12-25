# mono — Product design

## Design principles

- Make the next appointment and today's weather easy to read at a glance.
- Keep physical controls consistent. Label only changing actions, directly above their buttons.
- Use icons when they improve readability. Avoid navigation hints for fixed controls.
- Minimize button presses, display refreshes, memory use and network traffic.
- Preserve the current screen during sleep. Keep cached information useful offline.
- **Keep the device on the local network.** Only the server contacts internet providers.
- Keep provider credentials and provider-specific logic on the server.
- Keep music independent of the assistant server. Use simple protocols and replaceable services.

## Key decisions

**mono is a handheld e-ink calendar, weather display and album remote.**

```text
Google Calendar + weather provider
                |
         Go server (LAN)
                |
        ESP32 handheld ─── MPD ─── moOde on Raspberry Pi
```

The [server](implementation-server.md) owns settings, time, provider access and data normalization.
The [device](implementation-device.md) owns rendering, input, sleep and music control.
Music must work when the assistant server is down.

### Screens

**Today → Weather → Agenda → Music → Today** forms a loop. Now Playing belongs to Music.

| Screen | Behaviour |
|---|---|
| Today | Show the current appointment until it ends, then the next one today. |
| Today | Include conditions, temperature range, rain chance and sunset. Show “All done for today” after the last appointment. |
| Weather | Show hourly conditions, temperature and rain chance. Scroll with Up and Down. |
| Agenda | List today's events chronologically. Separate all-day events and mark the active appointment. |
| Music | Offer three distinct random albums. Align three numbered play actions and a shuffle icon with the front buttons. |
| Now Playing | Show track, artist, album and artwork when available. Offer pause/resume and return to albums. |

The shuffle icon refreshes album suggestions. Playback order stays unchanged.

**Selecting an album replaces the moOde queue.** Play the entire album in order. Never offer individual tracks.

### Switchable themes

Select the theme on the server. Both themes share controls, information and behaviour.
These mockups show Today above Now Playing. The record represents placeholder artwork.

| Swiss | Retro |
|---|---|
| Bold sans-serif type, fine rules, outline icons | Pixel lettering, inverted highlights, heavier rules |
| ![Swiss dashboard and player](design/swiss.png) | ![Retro dashboard and player](design/retro.png) |

[Compare the simulator screens](design/simulator.png) with Swiss above Retro.
Each row shows Today, Weather, Agenda, Music and Now Playing.

### Navigation and sleep

| Trigger | Result |
|---|---|
| Short Power while awake | Advance immediately. Every additional short press advances again. |
| Up or Down within one second | Move one screen backward or forward. Each step restarts the one-second window. |
| Up or Down outside that window | Scroll within the screen. No effect without scrollable content. |
| Long Power | Power off. |
| 10 minutes without input | Sleep on the current screen. Add only a small moon in the corner. |
| Short Power while asleep | Wake and refresh the same screen. Consume the press without navigating. |
| One hour without input or 06:00 local time | Return to Today, whichever comes first. Leave playback alone. |

From Today, Power → Up → Up reaches Music. Three short Power presses also reach Music.
Only user input resets inactivity timers. Background updates never extend them.

**Settings are read-only on the handheld.** Sync after pairing, on cold startup and on manual refresh.
Ordinary wake-ups and morning resets keep the cached settings.

## Assumptions

- One trusted home network connects the handheld, server and moOde.
- Lisbon and Europe/Lisbon are the initial location and timezone.
- The display measures at least 3.5 inches.

## Suggestions

- Prefer the Xteink X3 for a finished handheld. The Waveshare ESP32-S3 ePaper 3.97″ remains the development-board favourite.
- Start with Swiss as the default theme.
- Test both themes and controls before delivery with the [desktop simulator](implementation-device.md#desktop-simulator).
  Share the handheld's renderer and application logic.

## TBD

- Confirm hardware availability, firmware access and battery life before choosing the final device.
- Test both themes at physical size. Check icon clarity and alignment with the front buttons.
