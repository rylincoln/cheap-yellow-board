# Shop panel for the 4.3" ESP32-S3 board: design

A new boot image, `apps/shop_panel` *(designer's call: the name)*, for the user's new Sunton ESP32-4827S043C board. It is a wall or bench screen with Home Assistant readings, a few controls and the wildlife camera's latest sighting **(user)**, laid out as option B of the mockups: everything on one screen, nothing to navigate **(user picked)**. The user handed the design to the designer and asked for an elegant style and quick, easy controls **(user)**.

Marks: **(user)** means the user said or confirmed it. *(designer's call)* means a choice made here, which the user can overrule. The user approved the playback in chat, including the guesses marked *(playback)*.

## Why

The user has three boards. Two 3.5" ESP32 boards run read-only dashboards (`apps/home_dashboard`, `apps/weather_dashboard`). The new board is bigger in every way that matters: an ESP32-S3 with 8 MB of PSRAM, a 16 MB flash and a capacitive touch panel. It can carry a real graphical UI, and the user wants one that both shows and controls, matching the dark dashboard they built for Home Assistant (served at `/local/dash/` on their HA, cards with battery rings, a heat pump card, a garage card).

The board lives in the shop *(playback)*: every control on it is a shop device. The panel is all about the shop: the shed is off it **(user, 2026-10-31, after the first build ran on the board)**, and the shop's battery card takes the shed's place.

## The board

Verified with esptool over its CH340 on 2026-10-31: ESP32-S3 (QFN56) rev v0.2, 8 MB embedded PSRAM (octal, AP 3.3 V), 16 MB quad flash, MAC `30:ed:a0:a7:34:04`, so its host name is `cyd-3404.local`. Module ESP32-S3-WROOM-1. It shipped with the LVGL widgets demo.

Wiring, from the community board definition (`rzeldent/platformio-espressif32-sunton`, `esp32-4827S043C.json`), to be confirmed on the board:

- **Panel:** 480x272 parallel RGB565 (ST7262 timing). HSYNC 39, VSYNC 41, DE 40, PCLK 42. Data pins, in the order that file lists them: 8, 3, 46, 9, 1 / 5, 6, 7, 15, 16, 4 / 45, 48, 47, 21, 14. The file labels the first group red and the last blue; esp_lcd wants blue in data 0-4, so check which is which by filling the screen red. Pixel clock about 8 MHz, PCLK active on the falling edge. HSYNC pulse 4, back porch 43, front porch 8; VSYNC pulse 4, back porch 12, front porch 8; sync and DE idle low.
- **Backlight:** GPIO 2, PWM.
- **Touch:** GT911 on I2C 0, SDA 19, SCL 20, 400 kHz, address 0x5D, reset 38, interrupt 18. Capacitive, so no calibration.
- **microSD:** CS 10, MOSI 11, SCLK 12, MISO 13. Not used.

## What the user sees

One screen, 480x272, dark, in the style of the user's HA dashboard. The mockup is `.superpowers/brainstorm/27652-1793473984/content/b-detail.html` **(user approved)**.

**Palette** *(designer's call, from the mockup)*: background `#0E1014`, cards `#1B1E25` with 9 px corners, primary text `#E8EAED`, secondary `#9AA0A6`, track and idle switch `#2A2E37`/`#3A3F4A`, green `#22C55E` (battery ring, switch on, good outlook), amber `#F59E0B` (solar, warnings, the armed garage button), blue `#3B82F6` (load), red `#EF4444` (critical). **Type:** Inter *(designer's call)*, regular and semibold, anti-aliased, in the handful of sizes the mockup uses. A small line-icon font for the glyphs (sun, bolt, fan, bulb, car, garage, camera, music note, Wi-Fi).

**Layout** (x, y, w, h in panel pixels, from the mockup):

| Area | Rect | Contents |
|---|---|---|
| Status bar | 0, 0, 480, 22 | Left: time and the outside temperature and conditions, `11:52 · 53° partly cloudy`. Right: a car chip, `80% · 257 mi` with a bolt while charging, then a connection dot (green when Wi-Fi and HA are fine, amber otherwise) |
| Shop | 8, 24, 298, 118 | Title, with `79% at dawn` on the right in the outlook's colour; a 76 px ring filled to the battery charge with the percent inside; beside it Solar and Load in watts, then the battery's direction (`Charging`, green, or `Draining`) with its power, and the hours left to the battery's reserve floor (`52 h`) |
| Last seen on camera | 8, 148, 298, 116 | The newest camera sighting's photo (132x82), its name large, camera and time; then `♪ Heard` and the newest bird with its time |
| Garage door | 312, 24, 160, 56 | `Garage door`, the state large (`Closed`, `Open`, `Opening…`, `Closing…`), and an `Open`/`Close` button |
| Door light | 312, 84, 160, 44 | Label and switch |
| Exhaust fan | 312, 132, 160, 44 | Label and switch |
| Heat pump | 312, 180, 160, 84 | `Heat pump · <mode>`, the inside temperature large, `Set 77°` |

**Formats** *(designer's call)*: watts as whole numbers with a thousands comma (`2,104 W`), `--` when unavailable. Percent whole. Temperatures whole degrees with `°` in the status bar, one decimal on the heat pump tile and sheet, as on the HA dashboard. HA's condition names become words (`partlycloudy` → `partly cloudy`, `clear-night` → `clear`).

**Outlook colour** *(designer's call)*: the `at dawn` line is green when the outlook sensor's state is `OK`, red when it is `Critical`, amber for anything else.

**Motion** *(designer's call)*: rings and numbers ease to new values over about 300 ms; switches animate; a new sighting cross-fades into its tile and carries a small amber dot for 10 minutes. Nothing moves when nothing changed.

## What a tap does

- **Garage door: two taps** *(playback)*. The first tap arms the button for 3 seconds: it turns amber, says `Tap again to open` (or close) and a bar runs down. A second tap within that time sends the command; otherwise it disarms. While the door moves, the tile says `Opening…` or `Closing…` from HA's cover state. If the obstruction sensor is on, the tile says `Blocked` in red and the button still works *(designer's call)*.
- **Door light, exhaust fan: one tap** *(playback)*. The switch moves at once and shows a faint pending state until HA reports the new state. If HA hasn't confirmed within 5 seconds, the switch goes back to what HA reports and the tile shakes once *(designer's call)*. The switch always ends up showing HA's state, never just the tap.
- **Heat pump: a full-screen sheet** *(playback)*. Inside temperature and humidity on the left, with the unit's own reading small (`unit reads 69°`). Big − and + buttons around the set point, one degree a tap, within the unit's min and max. The six modes as a segmented control: Off, Auto, Heat, Cool, Dry, Fan (HA's `off`, `heat_cool`, `heat`, `cool`, `dry`, `fan_only`). Set-point taps are sent once the user pauses for a second, so five quick taps make one call *(designer's call)*. `Done` closes it; so does 15 s untouched *(playback)*.
- **Sighting: the photo, full screen** *(playback)*. Shows the sighting's thumbnail at once, scaled up, then swaps in the full image when it has loaded and decoded *(designer's call)*. A caption gives name, camera, time and confidence. Swiping left and right moves through the recent sightings (the 12 the gallery returns). Tapping `♪ Heard` on the home screen instead opens the bird page: the bird's species photo and the list of recent birds, as the 3.5" dashboards show. A tap on `✕` or 60 s untouched returns home.
- **Long press on the status bar (1 s): settings sheet** *(designer's call)*. A brightness slider (saved to NVS `brightness`), a `Set up Wi-Fi and Home Assistant` button that starts phone setup, and board facts: host name, IP address, Wi-Fi signal, build version, HA status.

## Night

The screen is always on, at the brightness setting, day and night **(user, 2026-10-31: "it should always be on")**. There is no night dimming, so every touch acts.

## Freshness and failures

- The UI never waits on the network. Requests run on their own task; the screen keeps drawing and responding.
- If three HA requests in a row fail, the status dot turns amber and the status bar shows `HA offline`. The controls grey out and ignore taps until HA answers again. Readings keep their last values; any older than 5 minutes turn grey.
- If the camera gallery can't be reached, the camera tile says `Camera offline` in grey and keeps its last photo.
- Until Wi-Fi and HA first answer, the app shows its own connecting screen in the same style, with the messages the status page on the 3.5" dashboards uses (`no HA address`, `no HA token`, `HA 401 bad token`, `HA HTTP <code>`) and a `Set up` button.

## Where the data comes from

### Home Assistant: entities chosen by label *(designer's call)*

The board holds no entity IDs; the repo never contains any **(user, standing rule from the earlier dashboards)**. Each role is a Home Assistant label, and the user (or the designer, with the user's permission) puts that label on the entity that fills the role. To change what a tile shows, move the label in HA's UI; nothing on the board changes.

| Label ID | Entity | What is read |
|---|---|---|
| `cyd_shop_battery` | Shop battery charge, % | state |
| `cyd_shop_solar` | Shop solar power, W | state |
| `cyd_shop_load` | Shop load power, W | state |
| `cyd_shop_outlook` | Shop overnight-outlook sensor | state, and attribute `projected_dawn_soc` |
| `cyd_shop_battery_power` | Shop battery power, W (positive while charging; the shunt's reading) | state |
| `cyd_shop_runtime` | Shop battery hours to its reserve floor | state |
| `cyd_outside` | Outside temperature, °F | state |
| `cyd_forecast` | Weather entity | state (the condition) |
| `cyd_car_battery` | Ioniq battery level, % | state |
| `cyd_car_range` | Ioniq range, mi | state |
| `cyd_car_charging` | Ioniq charger power, W (charging above 50 W; see below) | state |
| `cyd_garage_door` | Garage door cover | state |
| `cyd_garage_obstruction` | Garage obstruction binary sensor | state |
| `cyd_door_light` | Door light switch | state |
| `cyd_exhaust_fan` | Exhaust fan switch | state |
| `cyd_heat_pump` | Heat pump climate entity | state (mode), `temperature`, `current_temperature`, `min_temp`, `max_temp` |
| `cyd_shop_inside` | Shop inside temperature, °F | state, attribute `humidity` |

Every label is optional: a missing one leaves its value at `--` (or hides its control), and the settings sheet lists the labels HA has no entity for. If a label is on several entities, the first is used.

**Set up and checked in HA on 2026-10-31** (the user allowed changes to HA that break nothing):
- All 17 labels exist, named `CYD <role>` with a description, and each is on one entity (19 until the shed roles left, the same day). The mapping lives only in HA. HA is 2026.10.4, so `label_entities()` and label targets work. Its time zone is America/Denver and its units °F.
- A draft of the template rendered every role in about 70 ms, with a 1.5 KB reply.
- **Heat pump:** six modes, exactly the six above. One set point in every mode: `supported_features` 425 has no temperature range, so `climate.set_temperature` takes `temperature`. 61-90°, step 1.
- **Inside humidity** is an attribute, but HA gives it as text, `"41 %"`. Parse the leading number wherever a value could carry a unit.
- **Door light and exhaust fan** are `switch.` entities. Use `homeassistant.turn_on` and `turn_off` anyway, so a `light.` or `fan.` entity works if the label moves *(designer's call)*.
- **Shop battery power** reads negative while draining: -614 W in the evening. Within 25 W of zero reads as resting.
- **The outlook sensor** has `projected_dawn_soc`; it was `OK`.
- **Car charging** is labelled on OpenEVSE's charging power, not the car's own charge flag, which lags behind the charger *(designer's call)*. Charging means above 50 W.
- **Trying templates from the Mac** needs no token. Use the logged-in Chrome tab's HA session (`hass.callApi('POST', 'template', …)`), as these checks did.

Readings: one `POST /api/template` every 5 s *(designer's call)*, whose template looks each label up with `label_entities()` and returns one JSON object with every value, each reading's `last_reported` age, `sun.sun`'s state, and HA's `now()` for the clock. The board has no time-zone setting; it keeps the clock ticking between replies. `/api/template` needs an admin user's token, which the 3.5" dashboards already use.

Controls: `POST /api/services/<domain>/<service>` with the label as the target (`{"label_id": "cyd_door_light"}`) or the entity ID the template returned; the builder picks. Services: `homeassistant.turn_on`/`turn_off`, `cover.open_cover`/`close_cover`, `climate.set_hvac_mode`, `climate.set_temperature`. After any control, the board asks for readings again at 0.5, 1.5 and 3 s, then returns to every 5 s.

### Wildlife camera

The gallery at NVS `wildlife_url` (repo `~/repos/wildlife-cam`): `GET /frame/wildlife` every 30 s *(designer's call)* returns `sighting`, `sightings` (up to 12, each with `label`, `camera`, `time`, `confidence`, `thumb_url`, `image_url`) and `birds` (each with `label`, `time`, `confidence`, `photo_url`). Images are JPEGs. Measure the size of `image_url` captures early; if the full image takes more than about 2 s to fetch and decode, scale it down while decoding, or stay on the thumbnail.

Measured on the board, 2026-10-31: the camera's photos are 3840x2160 JPEGs of 1.4 to 2.6 MB. One takes 2 to 3.5 s to fetch and about 5 s to decode at 1/8, the only scale at which the decoder skips its inverse transform. So the viewer shows the gallery's 320x180 thumbnail, scaled to the screen, within half a second, and swaps in the photo about 8 s later.

## Setup

Settings live in NVS namespace `cyd_config`, as on every other image: `wifi_ssid`, `wifi_pass`, `ha_url`, `ha_token`, `wildlife_url`, `brightness`, `update_key`. This board has no launcher (below), so the app runs phone setup itself. Phone setup moves from `launcher/main/phone_setup.c` into a shared component used by both the launcher and this app; the launcher's page doesn't change. On this board the page leaves out the dashboard sensor fields, which labels replace.

Phone setup starts by itself when no Wi-Fi network is saved, and from the settings sheet or the connecting screen's `Set up` button. The board then shows the access point's name and a QR code that joins it *(designer's call)*.

The board takes its first push key over the LAN, as the user chose for the 3.5" boards **(user, earlier)**.

## Boot, updates and releases

- **No launcher on this board** *(designer's call)*. It runs one app, so it boots the stock ESP-IDF bootloader with rollback, and the app sits in two OTA slots. 16 MB flash: `nvs`, `otadata`, `phy_init`, then two 4 MB app slots *(designer's call)*. Note the S3 bootloader goes at 0x0, not 0x1000.
- **Updates as on the other boards.** `cyd_update` in the app: Mac pushes with `pio run -t upload` (`CYD_HOST=cyd-3404.local`), the GitHub check at network-up and hourly, floors, and the 60 s good-start rule with rollback. `cyd_update` today assumes a board either has the launcher layout or runs from factory. It needs a third case: no factory partition, two OTA slots, no launcher release to check. The app calls `cyd_update_screen_drawn()` after its first frame is on the panel.
- **The UPDATING screen** uses the shared text screen, as on the other boards. It is plain but rare *(designer's call)*.
- **CI** builds `apps/shop_panel` with the other projects. It needs the ESP32-S3 build's own `firmware.bin` path and its own partition size check. Release notes gain a `chip: esp32s3` line. The ESP32 launcher skips releases whose notes name another chip, and treats notes without the line as `esp32`. An ESP32 board tapping an S3 image would erase its slot and then fail to verify it.
- **Wrong-chip images are refused before anything is erased** *(designer's call)*. Pushes, GitHub installs and the launcher's downloads read the image header's chip ID from the first bytes. If it isn't this chip, they refuse with a clear message and leave every slot as it was. This guards against a 3.5" dashboard pushed to this board, and the reverse.
- **A launcher pushed to this board** is refused: the reply says it has no launcher.
- **Release order.** One merge carries the launcher's chip filter, the chip check and the first `shop_panel` release. A 3.5" board still running the old launcher could list `shop_panel` until it updates its launcher, which it does at its next network-up or hourly check. Only the user would tap it there, so this window is accepted *(designer's call)*.

## How it is built

- **LVGL 9** for the UI. It draws straight into the panel's two frame buffers in PSRAM (direct mode), and swaps on the panel's vsync to avoid tearing *(designer's call)*. The glue that does this, and the GT911 driver, are small and written here rather than taken from `esp_lvgl_port` and `esp_lcd_touch_gt911`, whose support for ESP-IDF 6.1 is unproven *(designer's call)*. JPEGs decode with the tjpgd that LVGL bundles.
- **A host preview** renders the LVGL UI on the Mac into PNGs from fixed data, so the design can be checked and tuned without flashing *(designer's call)*.
- **`components/cyd_display` gains this board** *(designer's call)*. On an ESP32-S3 build it drives the RGB panel, the backlight and the GT911, and implements the same public API (fill, bitmap, pattern, text rows, touch, brightness), so shared screens such as the UPDATING screen work unchanged. It also hands the LVGL app the panel and touch handles. Text on this panel is 26 columns at 3x, 10 rows, centred vertically; `CYD_TEXT_MAX_COLUMNS` becomes 26. ESP32 builds behave exactly as before.
- **Picture stability.** The image must not shift, tear or flicker during Wi-Fi traffic or while an update writes flash. RGB panels on the S3 are known to do all three when PSRAM bandwidth runs short. Use bounce buffers and run code and read-only data from PSRAM, as Espressif's RGB panel guide recommends.
- **Fonts and icons** are generated into C with `lv_font_conv` (run with `pnpm dlx`), from Inter and an open-licensed icon set, keeping only the glyphs used. The pinned command is recorded beside the output, as `tools/make_bigfont.py` does for the bigfont.
- **Pure modules with host tests**, in the repo's style (plain C, `test/run.sh`): parsing the template reply and the gallery reply, the number formats, the garage arm-and-confirm timing, and the set-point debounce.

## Protecting the other two boards

The parents' 3.5" board (`cyd-f9fc`) and the user's (`cyd-e5d0`) install new launcher and dashboard builds from GitHub by themselves. CI republishes every image when `components/` changes, so the shared-code changes here (cyd_display, cyd_update, phone setup moving) reach both boards as soon as they land on main. Do the work on a branch. Before merging, put the rebuilt launcher, then the weather dashboard, then the home dashboard on the user's 3.5" board (`cyd-e5d0`), and check each one. Leave the home dashboard on it. Never push to the parents' board. The user decides when to merge.

## Goals

- The board shows the B screen with live data from HA and the camera, and the controls work, on the user's board, on their network.
- It feels quick: a tap answers visibly within 100 ms, and HA's confirmation shows within about a second.
- It looks finished: smooth fonts, aligned cards, and no flicker or tearing.
- It updates itself and takes pushes like the other boards.

## Non-goals

- Live camera video.
- The launcher, or any other app, on this board.
- Changing EV charging, battery or inverter settings from the board.
- The 2.8" board, or moving the 3.5" dashboards to LVGL.

## Anti-goals (a failure even if it works)

- The garage door opens from a brush or a stale tap.
- A control shows a state HA doesn't report.
- The UI freezes while the network is slow.
- The picture shifts or tears.
- The 3.5" boards break.
- Entity IDs, tokens or keys end up in the repo.

## Left to the builder

The exact LVGL refresh mode and buffer setup, the PSRAM and cache settings, the template text and JSON shape, label targets versus entity IDs in service calls, the JPEG decoder and scaling, the icon set, task priorities and stacks, the precise font sizes, and the order of work. The docs to update are `CLAUDE.md` (layout, hardware, flashing an S3 board over USB) and `docs/INSTALL.md`.

Start by confirming the panel's colour order and timing, touch and Wi-Fi on the board, before building on them.
