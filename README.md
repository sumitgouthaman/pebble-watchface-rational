# Rational — Custom Pebble Watchface

A structured, high-contrast grid watchface built for **Pebble Time 2** (`emery`, 200×228, 64-color) and **Pebble 2 Duo** (`flint`, 144×168, 1-bit B&W) using the modern **Pebble SDK 4.44+ Plugin System** (`manifestVersion: 2`).

## Screenshots

### Pebble Time 2 (`emery` — 200×228, 64-color)

| Dark Mode (Day / Rain / Sunset) | Light Mode (Night / Snow / Sunrise) | Timeline Quick View |
| :---: | :---: | :---: |
| ![Pebble Time 2 Dark](screenshots/pebble-time-2-dark.png) | ![Pebble Time 2 Light](screenshots/pebble-time-2-light.png) | ![Pebble Time 2 Quick View](screenshots/pebble-time-2-quickview.png) |

| Wrist-Flick Page 1: Calendar | Wrist-Flick Page 2: Detailed Weather |
| :---: | :---: |
| ![Pebble Time 2 Calendar](screenshots/pebble-time-2-calendar-dark.png) | ![Pebble Time 2 Detailed Weather](screenshots/pebble-time-2-weather-dark.png) |

### Pebble 2 Duo (`flint` — 144×168, 1-bit B&W)

| Dark Mode | Light Mode | Calendar Page | Detailed Weather Page |
| :---: | :---: | :---: | :---: |
| ![Pebble 2 Duo Dark](screenshots/pebble-2-duo-dark.png) | ![Pebble 2 Duo Light](screenshots/pebble-2-duo-light.png) | ![Pebble 2 Duo Calendar](screenshots/pebble-2-duo-calendar-dark.png) | ![Pebble 2 Duo Detailed Weather](screenshots/pebble-2-duo-weather-dark.png) |

## Layout

1. **Header**: Date (`FRI, 25 DEC`), unboxed **Phone Battery** (via `phone/phone_state` plugin), and **Watch Battery** (via `BatteryStateService`), with charging bolt indicators and low-battery color accents.
2. **Main Clock**: Tall, sharp-cornered condensed boxy 12-hour clock (`4:25 PM`) drawn procedurally to maximize vertical height and stay razor-sharp on both color and 1-bit e-paper displays.
3. **Secondary Clocks & Solar Event**: **UTC** (24h default), **IST / India** (12h default) computed natively on-watch, plus next upcoming **Sunset / Sunrise** time.
4. **Weather Row**:
   - **Temperature**: Custom condition icon (including crescent moon at night), current temperature, Feels Like (`FL`), and High/Low (`▲` / `▼`).
   - **Precipitation**: Chance % + peak upcoming hour (`At 6p` / `Now` / `Dry`), automatically switching between `RAIN` (raindrop) and `SNOW` (snowflake) when snow is in the forecast.
   - **UV Index**: Current UV index + WHO risk tier (`LOW`, `MOD`, `HIGH`, `V.HI`, `EXT`), color-coded on Time 2.

## Features

- **Pebble Plugin System**: Subscribes directly to `phone/phone_state`, `weather/location`, `preferences/units` (°F/°C and wind speed), `preferences/weather_location`, and optionally `calendar/event` — no external API keys or Internet permissions required.
- **Optional Sleep Mode (Off by Default)**: Replaces the bottom two rows during your scheduled bedtime window (single daily schedule or per-weekday bedtime nights with individual on/off toggles) with a full-width, oversized clock (AM/PM omitted) and a single bottom bar showing your next watch alarm (`ALARM` / weekday if >24h away / `OFF`), a crescent moon `SLEEP` indicator, and the next upcoming sunrise. Wrist-flick peeks at the full watchface and auto-returns.
- **Optional Wrist-Flick Pages (Off by Default)**: Enable **Calendar** (`TODAY` & `LATER` upcoming events) and/or **Detailed Weather** (city, condition, humidity, wind, sunrise & sunset, hourly forecast, and 3-day outlook) in Settings with configurable **Double Flick (default) / Single Flick** activation and auto-return timeout (`6–20s`). Both pages share a mini boxy clock header and bottom page-indicator dots, and zero accelerometer or Calendar overhead is used when disabled.
- **Auto Day/Night & Reverse Themes**: Defaults to **Auto Reverse** (Dark during daytime, Light at night), switching automatically at local sunrise/sunset. Configurable in settings to Auto (Light day / Dark night), Always Dark, or Always Light.
- **Bundled Live Settings (`config.html`)**: Instant live updates for Theme Mode, saved Weather Location selector, customizable Row 3 timezone labels/zones/formats, optional Bluetooth disconnect vibration, and optional Pebble Time 2 color shading (all off by default: Row 3 / Main Clock AM–PM or Night 6p–6a cell shading, and theme-matched WHO UV cell background tinting).
- **Quick View & Offline Persistence**: Smoothly hides the weather row and resizes the clock band when Timeline Quick View opens; persists settings and last weather/solar data to watch flash storage.

## Build & Install

```bash
export PATH="$PATH:$HOME/.local/bin"

# Build for Pebble Time 2 (emery) and Pebble 2 Duo (flint)
pebble build

# Install to watch over Developer Connection
pebble install --phone <PHONE_IP>

# Stream watch & PKJS logs
pebble logs --phone <PHONE_IP>

# Preview in emulators
pebble install --emulator emery
pebble install --emulator flint
```
