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

Target the [Xteink X4 Classic (V2)](adrs/0009-x4-classic.md) with a 480 × 800 portrait display.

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

The last screen in the navigation loop depends on playback.

- **Stopped** — Today → Weather → Agenda → Albums → Today.
- **Playing or paused** — Today → Weather → Agenda → Now Playing → Today.

Use the last known playback state when MPD is unreachable. Show album choices initially or when playback stops.
The Albums button opens suggestions without interrupting playback. From there, Next returns to Now Playing.
Another Next takes you to Today.

| Screen | Behaviour |
|---|---|
| Today | Show the current appointment until it ends, then the next one today. |
| Today | Include conditions, temperature range, rain chance and sunset. Show “All done for today” after the last appointment. |
| Weather | Show hourly conditions, temperature and rain chance. Scroll with Up and Down. |
| Agenda | List today's events chronologically. Separate all-day events and mark the active appointment. |
| Music | Offer three distinct random albums. Align three numbered play actions and a shuffle icon with the front buttons. |
| Now Playing | Show track, artist, album and artwork when available. Offer pause/resume and return to albums. |

Weather and Agenda show five rows per page. Down repeats the last row at the top of the next page.
Up returns to the previous page. The final page can be shorter.
Show one rectangle per page when scrolling is possible. Fill through the current page and use thin marks for later pages.
For example, `■■■▁▁▁` means page three of six.

The shuffle icon refreshes album suggestions. Playback order stays unchanged.

**Selecting an album replaces the moOde queue.** Play the entire album in order. Never offer individual tracks.

### Switchable themes

Select the theme on the server. Both themes share controls, information and behaviour.
These concept mockups show Today above Now Playing. The record represents placeholder artwork.

| Swiss | Retro |
|---|---|
| Bold sans-serif type, fine rules, outline icons | Pixel lettering, inverted highlights, heavier rules |
| ![Swiss dashboard and player](design/swiss.png) | ![Retro dashboard and player](design/retro.png) |

[Compare the simulator screens](design/simulator.png) with Swiss above Retro.
Each row shows Today, Weather, Agenda, Music and Now Playing.
Each screen uses the Classic’s 480 × 800 layout and synthetic data. Physical button alignment remains unverified.

### Navigation and sleep

| Trigger | Result |
|---|---|
| Short Power while awake | Advance immediately. Every additional short press advances again. |
| Up or Down within one second | Move one screen backward or forward. Each step restarts the one-second window. |
| Up or Down outside that window | Page through Weather or Agenda. Stop at the first and last pages. |
| Long Power | Power off. |
| 10 minutes without input | Sleep on the current screen. Add only a small moon in the corner. |
| Short Power while asleep | Wake and refresh the same screen. Consume the press without navigating. |
| One hour without input or 06:00 local time | Return to Today, whichever comes first. Leave playback alone. |

From Today, Power → Up → Up reaches Music. Three short Power presses also reach Music.
Only user input resets inactivity timers. Background updates never extend them.

### Manual refresh

Refresh only the visible provider. Use `R` in the connected simulator. A vigorous shake is planned for the Classic.
Agenda requests calendar updates. Weather requests forecasts. Ignore this action on Today, on music screens and during sleep.
Show a static arrow and “Refreshing” immediately. Keep the current rows and scroll position whenever possible.
On failure, mark usable cached data with the X-eyed face and “Stale”.

**Settings are read-only on the handheld.** Sync after pairing, on cold startup and on explicit settings sync.
Ordinary wake-ups and morning resets keep the cached settings.

## Assumptions

- One trusted home network connects the handheld, server and moOde.
- Lisbon and Europe/Lisbon are the initial location and timezone.

## Suggestions

- Start with Swiss as the default theme.
- Check both themes at 480 × 800 in the [desktop simulator](implementation-device.md#desktop-simulator) before hardware testing.

## TBD

- Verify firmware access and battery life on the ordered Classic.
- Test both themes at physical size. Check icon clarity and alignment with the front buttons.
