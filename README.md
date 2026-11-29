# Nightscout ESPHome Display

A bedside glucose display for a cheap 3.5" ESP32 touch screen. It reads your
[Nightscout](https://nightscout.github.io/) site and shows the current value, trend, a bar chart of the last
hours and 24-hour statistics. Firmware built with [ESPHome](https://esphome.io/), flashable from the browser.

> **Not a medical device.** Readings can be late, missing or wrong. Do not use this display for treatment
> decisions and keep the alarms of your sensor app. See [DISCLAIMER.md](DISCLAIMER.md).

> **Status: early release, tested on one board.** Display, touch, browser flashing, WiFi setup over USB and the
> settings page work on a Sunton ESP32-3248S035C. The fallback WiFi setup from a phone is not tested yet.

| In range | Last 24 hours |
|---|---|
| ![In range](docs/screenshots/in-range.png) | ![24 hours](docs/screenshots/in-range-24h.png) |
| **Low: the whole screen turns red** | **Old data: greyed out, age in orange** |
| ![Low](docs/screenshots/low.png) | ![Old data](docs/screenshots/old-data.png) |

Screenshots from the emulator with synthetic data (`tests/fake_nightscout.py`).

## Features

- Value, trend arrow, delta, minutes since the last reading. English with mmol/L or Italian with mg/dL.
- Band scale and 15-minute bars: each bar shows the *worst* reading of its window, so a short low never
  disappears in an average; a red mark below the axis flags any low. Gaps stay gaps.
- Touch the chart to switch 3 h → 6 h → 24 h.
- Icons in the top bar:
  - **bulb**, tap: brightness low → medium → high (15/50/100%). The dots show the manual level; it lasts
    until the next day/night change, then the automatic brightness is back;
  - **globe**, hold 1 s: English (mmol/L) ↔ Italian (mg/dL);
  - **rotation**, hold 1 s: turn the screen 180° (e.g. with the USB cable on the other side).
- 24 h statistics: time in range, mean, min-max, sensor age (when Nightscout has a "Sensor Start").
- Low (fresh reading below your threshold): solid red screen. Old data (> 15 min): grey and orange.
- Dimmed backlight at night (22:00-7:00).
- Firmware version: shown for 3 s at power-on and on a double tap on the value, and on the settings page
  ("Firmware").
- Settings on the device web page, saved in flash: Nightscout URL and token, thresholds, time zone.
  Language, rotation and the brightness level are set on the screen.
  No Home Assistant, no cloud, no account: the display talks only to the Nightscout API.

## What you need

| Item | Notes |
|---|---|
| Sunton **ESP32-3248S035C** | 3.5" 480x320, **capacitive** touch (the "C"; the resistive "R" is not supported) |
| USB data cable | Not a charge-only cable: the browser must see the board |
| 5 V USB power supply, 1 A | The listing states about 120 mA; not measured yet |
| A Nightscout site | Yours, or the [starter kit](server/README.md) in this repository |
| Optional: a stand or case | Search Printables/Thingiverse for "ESP32-3248S035" |

## Install

1. **Read-only token.** In Nightscout: menu → *Admin Tools* → *Subjects* → *Add new Subject*, role
   **readable**, then copy its *Access Token*. Never give the display your `API_SECRET`.
   (Step by step: [server/README.md](server/README.md#3-create-a-read-only-token-for-the-display).)
2. **Flash.** Open the installer page <https://manumaiden.github.io/nightscout-esphome-display/> in Chrome or
   Edge on a computer, connect the board over USB and press *Install*.
3. **WiFi.** The installer asks for your WiFi. If you skip it, join the `Nightscout Display` WiFi from your
   phone and choose your network there. That network only appears while no WiFi is saved; to change WiFi
   later, connect over USB and use *Change Wi-Fi* on the installer page.
4. **Settings.** Open `http://nightscout-display.local/` (or the IP shown by the installer) and set, in this
   order, the **Nightscout URL** and then the **token**; then time zone and thresholds. The display starts in
   English (mmol/L): hold the globe icon for Italian (mg/dL).
   If `.local` does not open (common when the display is on a separate IoT network or VLAN), use the IP
   address: the installer shows it, and so does your router's list of connected devices.

### Security notes

- The settings page has no password: anyone on your LAN can change the settings. The token is write-only
  (it cannot be read back) and any change of the URL clears it, so it cannot be redirected to another server.
  The page does not accept firmware uploads (a foreign firmware could read the saved token): to update,
  use the installer page over USB again; the settings are kept.
  If you build the firmware yourself you can add `auth:` to `web_server:` in `firmware/network.yaml`.
- The token travels in an HTTP header. Over `http://` it is readable on the network: fine on your own LAN, but
  use `https://` for a Nightscout reachable from the internet (certificates are verified).
- The token only allows reading glucose data. Still, glucose data is health data: keep Nightscout's
  `AUTH_DEFAULT_ROLES=denied`.

## No Nightscout yet?

[`server/`](server/README.md) is a Docker Compose starter kit: Nightscout + MongoDB + a LibreLinkUp bridge
(FreeStyle Libre via the LibreLinkUp follower app). It is optional and independent of the firmware.

## Build from source

```bash
python3.12 -m venv .venv && .venv/bin/pip install -r firmware/requirements.txt
cd firmware
../.venv/bin/esphome run boards/sunton-3248s035c.yaml      # build + flash over USB, then logs
```

### Emulator on the PC

The same screen in a 480x320 window (tested on Linux; needs the SDL2 development files; the mouse is the touch):

```bash
python3 tests/fake_nightscout.py in-range &                # or: low, stale, no-sensor
cd firmware
../.venv/bin/esphome -s ns_url http://localhost:1338 -s ns_token synthetic run emulator.yaml
```

Point `ns_url` at your own Nightscout and put a readable token in `firmware/secrets.yaml`
(from `secrets.yaml.example`) to see real data.

### Tests

```bash
g++ -std=c++17 -Wall -Wextra -Ifirmware tests/test_glucose.cpp -o /tmp/test_glucose && /tmp/test_glucose
python3 tests/check_tz_options.py
```

`tests/emulator_settings.py` checks settings and persistence against a running emulator (see its header).

## Layout

| Path | Content |
|---|---|
| `firmware/common.yaml` | Shared logic: Nightscout fetch, settings, fonts, display and touch hooks |
| `firmware/glucose.h` | Streaming JSON parser, bands, statistics, bars (plain C++, unit tested) |
| `firmware/ui.h` | Screen drawing |
| `firmware/tz.h` | Time zone presets |
| `firmware/network.yaml` | WiFi, captive portal, Improv, settings web page (real boards only) |
| `firmware/boards/` | One file per board |
| `firmware/emulator.yaml` | PC emulator |
| `server/` | Optional Nightscout starter kit |
| `docs/index.html` | Browser installer page (published by the release workflow) |

## Limits

- One board for now. The ESP32 has no PSRAM, so the screen is drawn in 8 strips (37.5 KB buffer).
- Time zones from a fixed list (ESPHome converts time zones only at build time). Missing yours? Open an issue.
- Sensor age needs a "Sensor Start" treatment in Nightscout; many uploaders, including the starter kit
  bridge, do not write one. Then the field is hidden.

## License

[MIT](LICENSE). Fonts: Archivo Narrow, SIL Open Font License 1.1; icons: Material Design Icons (Pictogrammers),
Apache 2.0, reduced to 3 symbols ([firmware/fonts/](firmware/fonts/README.md)).
Firmware binaries also contain ESPHome (GPLv3 for its C++ runtime) and ESP-IDF (Apache 2.0): the corresponding
source of a release binary is this repository at that tag plus the ESPHome version pinned in
`firmware/requirements.txt` ([github.com/esphome/esphome](https://github.com/esphome/esphome)).
The installer page ships [ESP Web Tools](https://github.com/esphome/esp-web-tools) (Apache 2.0, license file
published next to it).
