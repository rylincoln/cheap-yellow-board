# Parents' panel for the 4.3" board

An ESP-IDF app for the Sunton ESP32-4827S043C: an ESP32-S3 with a 4.3" 480x272 RGB panel, GT911 capacitive touch, 16 MB of flash and 8 MB of PSRAM. It shows the user's parents how their off-grid house's power is doing: the battery, the solar, what the house is using, and whether the power will last the night. It is drawn with LVGL 9 for readers over 70: few things, each large, in plain words, and it never changes its layout. It runs alone on its board, without the launcher. The [install guide](../../docs/INSTALL.md#the-43-board) covers flashing it, and the [design](../../docs/superpowers/specs/2026-11-29-parents-panel-design.md) says why it looks as it does.

## What it shows

- **Battery**, on the left: the charge in 110 px digits, a battery-shaped bar filled to it, and what the battery is doing. The bar is green above 50%, amber down to 10 points above the inverter's cut-off, and red below that. Under it, `Charging` with an up arrow above +20 W into the battery, `Powering the house` with a down arrow below −20 W, otherwise `Full` at 99% and up, or `Resting`.
- **Solar** and **House using**, on the right, in whole watts: `2,152 W`, `28 W`. Solar is amber; the house is white.
- **The update age**, top right in small grey, for the user: `Updated just now`, `Updated 4 min ago`, or `Updated at 9:41` past an hour. It is the battery reading's age, as Home Assistant last heard it, plus the time since the board asked.
- **The forecast band**, along the bottom, from Home Assistant's overnight outlook:

  | State | Icon, tint | Headline | Second line |
  |---|---|---|---|
  | `OK` | ✓, green | Power will last the night | About 78% at sunrise |
  | `Marginal` | ⚠, amber | Go easy on power tonight | About 25% at sunrise |
  | `Critical` | ✕, red | Power may run out tonight | Turn off what you can |
  | Fewer than 3 nights learned | as its verdict | as its verdict | adds `· still learning` |
  | No verdict | none, grey | Tonight's forecast isn't ready | |
  | Not updating | !, grey | Not updating | Numbers from 9:41 · no Wi-Fi |

**When the numbers stop.** The board remembers each reading's last value. It is not updating when, first match naming the cause, Wi-Fi is down (`no Wi-Fi`), three Home Assistant requests in a row have failed (`HA offline`), the inverter's cloud status isn't `normal` or the battery reads unavailable (`inverter offline`), or the battery's data is more than 10 minutes old (`no new data`). Then every reading turns grey and keeps its last value, and the band hides the forecast and says `Not updating` with the time of the last good numbers. `--` shows only for a reading never known since the board started, or whose label is on no entity; never 0.

The screen is always on, at the brightness set on the settings sheet. Hold the forecast band for 2 seconds to open settings: brightness, phone setup, and the board's name, address, Wi-Fi, version, Home Assistant's state and any missing labels. It goes back to the home screen after a minute untouched. Until Wi-Fi and Home Assistant first answer, a connecting screen shows the network, Home Assistant's state and a `Set up` button.

## Home Assistant labels

The board holds no entity IDs. Each reading comes from the entity that carries its label in Home Assistant, so to change what it shows, move the label. The settings sheet lists the labels Home Assistant has no entity for. If a label is on several entities, the first is used.

| Label ID | Entity | What is read |
|---|---|---|
| `cyd_parents_battery` | Battery state of charge, % | state |
| `cyd_parents_solar` | Total solar power, W | state |
| `cyd_parents_load` | Total house load, W | state |
| `cyd_parents_battery_power` | Battery power, W, positive while charging | state |
| `cyd_parents_outlook` | The parents' overnight outlook | state (`OK`, `Marginal` or `Critical`), and attributes `projected_dawn_soc`, `nights_recorded` and `reserve_floor` |
| `cyd_parents_cloud` | The inverter's cloud status | state: `normal` is online |

The board asks for every reading with one `POST /api/template` every 15 seconds; the inverter reaches Home Assistant through EG4's cloud about once a minute, so faster would show nothing new. It needs Home Assistant 2024.4 or newer for label templates, and an admin user's long-lived token, because `/api/template` is admin-only. The forecast itself, which learns each night's drain, lives in Home Assistant's own configuration, not in this repository.

## Settings

Like every image in this repository, the app reads its settings from NVS namespace `cyd_config`: `wifi_ssid`, `wifi_pass`, `ha_url`, `ha_token`, `brightness` and `update_key`. No binary carries credentials.

The app runs phone setup itself. It starts on its own when no Wi-Fi network is saved: the board becomes an open access point named `CYD-Setup-XXXX` and shows its name and a QR code that joins it. When Wi-Fi is saved but Home Assistant isn't, setup opens on the board's own network at its IP address. Otherwise, start it with `Set up Wi-Fi and Home Assistant` on the settings sheet or `Set up` on the connecting screen. The page takes the Wi-Fi network, the Home Assistant address and token, and the update key; it also offers the shared page's `Wildlife camera server`, which this panel ignores. Saving restarts the board.

## Build, push and preview

```sh
cd apps/parents_panel
USERPROFILE="$HOME" ~/.platformio/penv/bin/pio run
CYD_HOST=cyd-xxxx.local USERPROFILE="$HOME" ~/.platformio/penv/bin/pio run -t upload
```

The board names itself `cyd-xxxx.local` after the last four hex digits of its MAC address; settings shows the name and IP address. Name the board on every push when you have more than one. A pushed build is on trial for its first 60 seconds, as on the other boards, and an image built for another chip is refused before anything is erased.

The pure modules (the reply parser, the board's memory and the cause of a stop, the formats and the band's words, in `main/model/`) have host tests in `test/`, run by `sh test/run.sh` from the repository root. To see the screens without a board, run `sh tools/panel_preview/build.sh`, or name scenes such as `home`, `night`, `critical`, `stale`, `no_wifi`, `never_known` or `full`. It renders them with the UI's own code into `build/panel-preview/*.png`. It uses the LVGL that `pio run` fetches, so build the app once first. `GET /screen.bmp` on the board returns what is on its screen now. It asks for no key, so anyone on your network can see the screen.
