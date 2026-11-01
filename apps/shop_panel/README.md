# Shop panel for the 4.3" board

An ESP-IDF app for the Sunton ESP32-4827S043C: an ESP32-S3 with a 4.3" 480x272 RGB panel, GT911 capacitive touch, 16 MB of flash and 8 MB of PSRAM. It is a dark, single-screen dashboard for the shop, drawn with LVGL 9 and fed by Home Assistant and the wildlife camera. It runs alone on its board, without the launcher. The [install guide](../../docs/INSTALL.md#the-43-board) covers flashing it.

## What it shows

- **Status bar.** The time and the outside temperature and conditions on the left. On the right, the car's charge and range, with a bolt while it charges, and a dot that is green when Wi-Fi and Home Assistant are fine and amber otherwise. Hold the status bar for a second to open settings.
- **Shop.** A ring filled to the shop battery's charge, and the forecast charge at dawn in the outlook's colour: green when the outlook is `OK`, red when `Critical`, amber otherwise. Beside the ring are solar and load in watts, the battery's power with `Charging`, `Draining` or `Resting` (within 25 W of zero), and the time left to its reserve floor (`45 min`, `52 h`, `5 days`).
- **Last seen on camera.** The newest sighting's photo, name, camera and time, and under it the newest bird heard. Tap the sighting to see its photo full screen and swipe through the 12 most recent. The gallery's thumbnail shows at once, and the full photo replaces it when it has loaded, about 8 s for the camera's 4K frames. Tap `♪ Heard` for the bird page.
- **Garage door.** Its state and an `Open` or `Close` button. The first tap arms the button for 3 seconds and a second tap sends it. The second tap counts only from 0.4 seconds after the first, and only a short press that stays put is a tap, so a brush, a wipe or a touch glitch can't move the door. A call that couldn't go out within 3 seconds of its tap is dropped. `Blocked` in red means the obstruction sensor is on.
- **Door light and exhaust fan.** One tap each. If Home Assistant hasn't confirmed within 5 seconds, the switch returns to what Home Assistant reports and the tile shakes. A switch without its label, or one Home Assistant reports as unavailable, shows `--` and takes no taps.
- **Heat pump.** The mode, the shop's inside temperature and the set point. A tap opens a sheet with − and +, one degree a tap, sent once the taps pause for a second, and the six modes.

The screen is always on, at the brightness set on the settings sheet. If three Home Assistant requests in a row fail, the status bar says `HA offline` and the controls grey out until it answers again. Any reading older than 5 minutes turns grey. Until Wi-Fi and Home Assistant first answer, a connecting screen shows the network, Home Assistant's state and a `Set up` button.

## Home Assistant labels

The board holds no entity IDs. Each tile reads the entity that carries its label in Home Assistant, so to change what a tile shows, move the label there. Every label is optional: a reading or switch without one shows `--`, the garage shows `Not linked`, and the car chip hides without the car. The settings sheet lists the labels Home Assistant has no entity for. If a label is on several entities, the first is used.

| Label ID | Entity | What is read |
|---|---|---|
| `cyd_shop_battery` | Shop battery charge, % | state |
| `cyd_shop_solar` | Shop solar power, W | state |
| `cyd_shop_load` | Shop load power, W | state |
| `cyd_shop_battery_power` | Shop battery power, W, positive while charging | state |
| `cyd_shop_runtime` | Hours until the shop battery reaches its reserve floor | state |
| `cyd_shop_outlook` | Shop overnight-outlook sensor | state, and attribute `projected_dawn_soc` |
| `cyd_outside` | Outside temperature, °F | state |
| `cyd_forecast` | Weather entity | state (the condition) |
| `cyd_car_battery` | Car battery level, % | state |
| `cyd_car_range` | Car range, mi | state |
| `cyd_car_charging` | Car charger power, W: charging above 50 W | state |
| `cyd_garage_door` | Garage door cover | state |
| `cyd_garage_obstruction` | Garage obstruction binary sensor | state |
| `cyd_door_light` | Door light: a switch, light or fan | state |
| `cyd_exhaust_fan` | Exhaust fan: a switch, light or fan | state |
| `cyd_heat_pump` | Heat pump climate entity | mode, `temperature`, `current_temperature`, `min_temp`, `max_temp` |
| `cyd_shop_inside` | Shop inside temperature, °F | state, and attribute `humidity` |

The board asks for every reading with one `POST /api/template` every 5 seconds, and once more 0.5, 1.5 and 3 seconds after a control. It needs Home Assistant 2024.4 or newer for label templates, and an admin user's long-lived token, because `/api/template` is admin-only. The controls call `cover.open_cover` and `close_cover`, `homeassistant.turn_on` and `turn_off`, `climate.set_hvac_mode` and `climate.set_temperature`, each aimed at the label.

## Settings

Like every image in this repository, the app reads its settings from NVS namespace `cyd_config`: `wifi_ssid`, `wifi_pass`, `ha_url`, `ha_token`, `wildlife_url`, `brightness` and `update_key`. No binary carries credentials.

The app runs phone setup itself. It starts on its own when no Wi-Fi network is saved: the board becomes an open access point named `CYD-Setup-XXXX` and shows its name and a QR code that joins it. When Wi-Fi is saved but Home Assistant isn't, setup opens on the board's own network at its IP address. Otherwise, start it with `Set up Wi-Fi and Home Assistant` on the settings sheet or `Set up` on the connecting screen. The page takes the Wi-Fi network, the Home Assistant address and token, the `Wildlife camera server` and the update key; labels replace the 3.5" dashboards' sensor fields. Saving restarts the board.

## Build, push and preview

```sh
cd apps/shop_panel
USERPROFILE="$HOME" ~/.platformio/penv/bin/pio run
CYD_HOST=cyd-xxxx.local USERPROFILE="$HOME" ~/.platformio/penv/bin/pio run -t upload
```

The board names itself `cyd-xxxx.local` after the last four hex digits of its MAC address; settings shows the name and IP address. Name the board on every push when you have more than one. A pushed build is on trial for its first 60 seconds, as on the other boards, and an image built for another chip is refused before anything is erased.

The pure modules (the reply parser, formats and tap rules, in `main/model/`) have host tests in `test/`, run by `sh test/run.sh` from the repository root. To see the screens without a board, run `sh tools/panel_preview/build.sh`, or name scenes such as `home`, `viewer` or `heat_pump_sheet`. It renders them with the UI's own code into `build/panel-preview/*.png`. It uses the LVGL that `pio run` fetches, so build the app once first. `GET /screen.bmp` on the board returns what is on its screen now. It asks for no key, so anyone on your network can see the screen, camera photos included.
