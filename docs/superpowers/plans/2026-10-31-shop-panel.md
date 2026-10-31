# Shop Panel Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The ESP32-4827S043C (ESP32-S3, 4.3" 480x272 RGB panel, GT911 touch) runs `apps/shop_panel`. It is a one-screen LVGL dashboard of Home Assistant readings, shop controls and the wildlife camera's latest sighting. It updates itself like the other boards, and nothing changes for the 3.5" boards.

**Architecture:** `components/cyd_display` gains an ESP32-S3 backend for this board, chosen at build time, so shared screens (the UPDATING screen) work unchanged. The app splits in three:
- **Pure C:** model and logic, parsing HA's template reply and the gallery reply, the formats and the tap rules. Host-tested.
- **LVGL UI:** draws a `panel_state_t` and emits `ui_action_t`. It is rendered on the Mac by a host preview tool for design iteration.
- **Device glue:** the LVGL port on the RGB frame buffers, the HA and gallery tasks, and the update hooks.

The shared update, phone setup and launcher code learn about a second chip.

**Tech Stack:** ESP-IDF 6.1 (PlatformIO `espressif32@7.1.3`), C11, LVGL 9.2.2 from the component registry (with its bundled tjpgd), the esp_lcd RGB panel driver, the new I2C master driver, `lv_font_conv` 1.5.3 via `pnpm dlx`, Inter 4.1 and Lucide icons (lucide-static 0.460.0).

**Spec:** `docs/superpowers/specs/2026-10-31-shop-panel-design.md`. Read it first; the plan argues from it and doesn't repeat it. The approved mockup is `.superpowers/brainstorm/27652-1793473984/content/b-detail.html`.

## Global Constraints

- The CMake `project()` name equals the folder name: `shop_panel`.
- No entity IDs, tokens, keys or Wi-Fi details in the repo. The board finds entities only through the `cyd_*` labels in the spec's table.
- ESP32 builds of the launcher, `home_dashboard` and `weather_dashboard` behave exactly as before. Each task that touches shared code ends with all four projects building.
- Build with `USERPROFILE="$HOME" ~/.platformio/penv/bin/pio run`. After changing a project's `sdkconfig.defaults` or adding an `idf_component.yml` or sources under `components/`, delete that project's generated `sdkconfig.<env>`.
- Run serial commands (esptool, monitor) with the Bash sandbox disabled. The S3 board is on `/dev/cu.usbserial-110` (CH340); its bootloader goes at 0x0.
- Node tools use `pnpm dlx` with exact versions, never npx. Python tools use `uv run --no-project --with <pinned>`.
- Work on branch `shop-panel`. Never push to `cyd-f9fc` (the parents' board). Never merge to main; the user decides.
- Commits carry no AI attribution.
- Palette: `#0E1014` background, `#1B1E25` cards with 9 px corners, `#E8EAED` text, `#9AA0A6` secondary, `#2A2E37` track, `#3A3F4A` idle switch, `#22C55E` green, `#F59E0B` amber, `#3B82F6` blue, `#EF4444` red.
- Timing values: HA poll every 5 s; after a control, re-poll at 0.5, 1.5 and 3 s. Gallery poll every 30 s. Garage arm 3000 ms. Toggle confirmation 5000 ms. Set point sent 1000 ms after the last tap. Heat pump sheet closes after 15 s untouched. Viewer closes after 60 s. Settings opens on a 1 s press of the status bar. Night backlight 10%. A wake lasts 60 s. A reading is stale after 300 s. HA is offline after 3 failed polls. The new-sighting dot lasts 10 min. Value animations take 300 ms.

## Review Focus

1. **A reading that isn't a plain number:** `unavailable`, `unknown`, `""` or `"41 %"`. Expect `--` for the first three and 41 for the last, never 0. Pinned in Task 4 (`test_model_odd_values`).
2. **A label with no entity, or an entity that disappears:** its role is missing from the reply. Expect the value to show `--`, its control to be hidden, and the role listed as missing. Pinned in Task 4 (`test_model_missing_roles`).
3. **HA stops answering mid-control:** expect the switch to return to HA's last state at 5 s, and after 3 failed polls the controls to disable, with the garage disarmed. Pinned in Task 4 (`test_toggle_revert`, `test_link_offline_disarms`).
4. **Long names:** "Black-capped Chickadee", or a 30-character camera name. Expect one line cut with an ellipsis, never wrapping over other text. Pinned in Task 5 (preview scene `long_names`).
5. **No clock yet** (HA unreachable since boot), and midnight. Expect an empty time, not `0:00`, and `12:05` after midnight, not `0:05`. Pinned in Task 4 (`test_format_clock`).

---

### Task 1: The S3 board in cyd_display, and a bring-up app

**Files:**
- Create: `components/cyd_display/cyd_font.c`, `components/cyd_display/cyd_font.h` (private), `components/cyd_display/cyd_display_rgb.c`, `components/cyd_display/gt911.c`, `components/cyd_display/gt911.h` (private), `components/cyd_display/include/cyd_display_rgb.h`, `test/test_cyd_font.c`
- Create: `apps/shop_panel/platformio.ini`, `CMakeLists.txt`, `sdkconfig.defaults`, `partitions.csv`, `README.md`, `main/CMakeLists.txt`, `main/main.c`
- Modify: `components/cyd_display/cyd_display.c` (use `cyd_font_glyph`, drop its own table), `components/cyd_display/CMakeLists.txt`, `components/cyd_display/include/cyd_display.h`, `test/run.sh`

**Interfaces:**
- Produces, in `cyd_display.h`: `CYD_TEXT_MAX_COLUMNS` = 26. A board line in the header comment: `ESP32-4827S043C 4.3" RGB 480x272 text 26x10 at 3x`. New: `esp_err_t cyd_set_backlight_level(int percent);`, 0-100 with no 20% floor, not saved, for night dimming; `cyd_get_brightness()` still reports the saved slider level.
- Produces, in `cyd_display_rgb.h` (S3 only): `esp_lcd_panel_handle_t cyd_rgb_panel(void);` and `void cyd_rgb_frame_buffers(void **fb0, void **fb1);`.
- Produces, in `cyd_font.h`: `const uint8_t *cyd_font_glyph(char c);` (5 bytes, a column each, LSB at the top). `void cyd_font_render_cells(uint16_t *pixels, int width, int scale, int columns, const char *text, const uint16_t *fg, const uint16_t *bg);` renders one text row, row-major, `width` x `8*scale` pixels, with the same cell rules as `cyd_draw_cells`: glyph at y offset 1, the last pixel row black, and pixels right of the last cell taking its colours.

Board facts (spec, "The board"): 480x272, PCLK about 8 MHz on the falling edge, HSYNC 4/43/8, VSYNC 4/12/8, 16 data bits, HSYNC 39, VSYNC 41, DE 40, PCLK 42, backlight GPIO 2 (LEDC low speed, 5 kHz, 10 bit). GT911: I2C 0, SDA 19, SCL 20, 400 kHz, RST 38, INT 18, address 0x5D. Two frame buffers in PSRAM, bounce buffer of 10 lines, `CONFIG_LCD_RGB_RESTART_IN_VSYNC`. On the S3, text is 26 columns at scale 3: rows are 24 px, starting at y = 16.

- [ ] **Step 1: Write `test/test_cyd_font.c`.** `test_glyph_A`: `cyd_font_glyph('A')` equals `{0x7E,0x11,0x11,0x11,0x7E}`; a character outside the table gives the `'?'` glyph, as `glyph_for` does today. `test_render_cell`: render `"A"` at scale 3, 26 columns, width 480, fg white, bg `0x2945`. Then pixels (0,0) and (0,1) are bg (bit 0 of `0x7E` is clear), (0,4) is white (glyph row 1 at y = 1 + 1*3), (0,23) is `0x0000` (the black bottom row) and (479,10) is bg (past the last cell, so it takes cell 25's colours).
- [ ] **Step 2: Add the test to `test/run.sh`** (sources: `components/cyd_display/cyd_font.c`) and run `sh test/run.sh`. Expected: compile failure, no `cyd_font.h`.
- [ ] **Step 3: Move the 5x7 table into `cyd_font.c`, add `cyd_font_render_cells`, and point `cyd_display.c` at `cyd_font_glyph`.** The ESP32 column-major path keeps its own loop, so its output doesn't change.
- [ ] **Step 4: Run `sh test/run.sh`.** Expected: `host tests passed`.
- [ ] **Step 5: Make `components/cyd_display/CMakeLists.txt` choose by target.** With `IDF_TARGET` esp32s3: `cyd_display_rgb.c gt911.c cyd_font.c`, requiring `esp_lcd esp_driver_i2c esp_driver_gpio esp_driver_ledc esp_psram nvs_flash`. Otherwise: `cyd_display.c cyd_font.c` with today's requirements.
- [ ] **Step 6: Implement `gt911.c`.** `esp_err_t gt911_init(i2c_master_bus_handle_t bus, gpio_num_t rst, gpio_num_t intr);` resets with INT low for address 0x5D. `bool gt911_read(int16_t *x, int16_t *y);` reads status 0x814E and the first point at 0x8150, then writes 0 to 0x814E. Log the product ID (0x8140) at init.
- [ ] **Step 7: Implement `cyd_display_rgb.c`, the whole public API of `cyd_display.h`:**
  - `cyd_display_init` creates the RGB panel, clears it black and starts the backlight at the saved brightness. Board name `ESP32-4827S043C 4.3" RGB 480x272`.
  - Fill, bitmap and pattern go through `esp_lcd_panel_draw_bitmap`. Pattern and fill build rows in a PSRAM scratch buffer.
  - `cyd_draw_cells` renders with `cyd_font_render_cells` at y = 16 + row * 24.
  - `cyd_touch_init`, `cyd_touch_read` and `cyd_touch_start` use GT911 coordinates as they are, clamped to the panel. The calibration functions accept and ignore their arguments, and the default is the identity.
- [ ] **Step 8: Create the `apps/shop_panel` project:**
  - `platformio.ini`: env `esp32s3`, `board = esp32-s3-devkitc-1`, `board_upload.flash_size = 16MB`, `board_build.partitions = partitions.csv`, `build_dir = ${sysenv.USERPROFILE}/.platformio/cyd-shop-panel-build`, and the custom upload through `tools/cyd_push.py`.
  - `sdkconfig.defaults`: target esp32s3; 16 MB QIO 80 MHz flash; octal PSRAM at 80 MHz with `CONFIG_SPIRAM_XIP_FROM_PSRAM=y` and `CONFIG_SPIRAM_USE_MALLOC=y`; 240 MHz CPU; data cache 64 KB with 64 B lines; `CONFIG_LCD_RGB_ISR_IRAM_SAFE=y`; `CONFIG_LCD_RGB_RESTART_IN_VSYNC=y`; custom partitions; rollback on; `CONFIG_HTTPD_MAX_REQ_HDR_LEN=2048`; `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`.
  - `partitions.csv`: `nvs 0x9000 0x6000`, `otadata 0xf000 0x2000`, `phy_init 0x11000 0x1000`, `ota_0 0x20000 0x400000`, `ota_1 0x420000 0x400000`.
  - `main.c` (bring-up only): fills red, green, blue and white for 1 s each, logging which. Then it writes the board name and `tap anywhere` as text rows, and shows the last touch's coordinates on row 9.
- [ ] **Step 9: Build all four projects.** Expected: each `pio run` ends `[SUCCESS]`.
- [ ] **Step 10: Flash the board over USB and check, unsandboxed.** Run `erase_flash`, then `write_flash 0x0 bootloader.bin 0x8000 partitions.bin 0xf000 ota_data_initial.bin 0x20000 firmware.bin` from `~/.platformio/cyd-shop-panel-build/esp32s3`, then the monitor. Expected:
  - The panel shows red, then green, then blue as logged. If red and blue swap, swap the two 5-pin groups in the data pin table.
  - The text is crisp and level, with no rolling or shimmer.
  - The log shows GT911 product ID `911`.
  - Taps at the four corners report about (0,0), (479,0), (0,271) and (479,271). Fix any swapped or mirrored axis in `gt911_read`.
- [ ] **Step 11: Commit:** `git commit -m "Drive the 4.3\" ESP32-S3 board from cyd_display"`.

### Task 2: Phone setup as a shared component

**Files:**
- Move: `launcher/main/phone_setup.{c,h}` and `launcher/main/form_check.{c,h}` → `components/phone_setup/` (public headers in `include/`)
- Create: `components/phone_setup/CMakeLists.txt`
- Modify: `launcher/main/CMakeLists.txt`, `launcher/main/main.c` (sets the new flag), `test/run.sh` (form_check path)

**Interfaces:**
- Produces: `phone_setup_config_t` gains `bool ha_sensor_fields;`. When it is false, the page leaves out the dashboard sensor fields and saving leaves `settings->ha_sensors` empty. The launcher passes `true`. Everything else in `phone_setup.h` is unchanged.

- [ ] **Step 1: `git mv` the four files and write the component's CMakeLists.** Requirements: `esp_http_server esp_netif esp_wifi lwip log esp_mac`.
- [ ] **Step 2: Add `ha_sensor_fields`.** `send_form` skips the sensor block and `save_post` skips the sensor fields when it is false.
- [ ] **Step 3: Update the launcher's CMakeLists** (drop the moved sources, add `PRIV_REQUIRES phone_setup`) and set `.ha_sensor_fields = true` where the launcher fills the config.
- [ ] **Step 4: Run `sh test/run.sh`, then build the launcher.** Delete `launcher/sdkconfig.esp32dev` first. Expected: `host tests passed`, `[SUCCESS]`.
- [ ] **Step 5: Commit:** `git commit -m "Share phone setup between the launcher and apps"`.

### Task 3: Updates on a board without a launcher, and wrong-chip images

**Files:**
- Modify: `components/cyd_update/image_desc.{c,h}`, `install.c`, `push_server.c`, `github_check.c`, `include/cyd_update.h`, `test/test_image_desc.c`
- Modify: `apps/shop_panel/main/main.c`, `main/CMakeLists.txt` (bring-up gains Wi-Fi, phone setup and updates)

**Interfaces:**
- Produces: `image_desc_t` gains `uint16_t chip_id;`, read little-endian from bytes 12-13 (ESP32 = 0x0000, ESP32-S3 = 0x0009).
- Produces: `install_begin` returns `ESP_ERR_NOT_SUPPORTED` when `desc->chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID`, before any partition is looked up or erased. A launcher image on a board with no factory partition gets `ESP_ERR_NOT_FOUND` as today.
- Produces: push replies. `ESP_ERR_NOT_SUPPORTED` → HTTP 400 `image is for another chip`. A launcher with `ESP_ERR_NOT_FOUND` → HTTP 409 `this board has no launcher`.
- Produces: `github_check` checks the launcher release only when a factory partition exists and the board isn't running from it.
- Produces: `httpd_handle_t cyd_update_http_server(void);` in `cyd_update.h`, the push server's handle once it runs (NULL before), so an app can add read-only handlers.

- [ ] **Step 1: Extend `test/test_image_desc.c`.** `build()` writes `0x09, 0x00` at bytes 12-13; check `desc.chip_id == 0x0009`. A second image with `0x00, 0x00` gives `chip_id == 0`.
- [ ] **Step 2: Run `sh test/run.sh`.** Expected: FAIL, `chip_id` is not a member.
- [ ] **Step 3: Read `chip_id` in `image_desc_read`.**
- [ ] **Step 4: Run `sh test/run.sh`.** Expected: `host tests passed`.
- [ ] **Step 5: Add the chip test to `install_begin`, the push replies, the launcher rule in `github_check` and `cyd_update_http_server`.**
- [ ] **Step 6: Wire Wi-Fi, phone setup and updates into the bring-up app:**
  - Init NVS, read `cyd_config`, then `cyd_update_init(&(cyd_update_config_t){ .label = "panel", .screen_task = <main task>, .screen_bit = BIT0 })`.
  - With no `wifi_ssid`: start phone setup with `.ha_sensor_fields = false`, and show the access point name and address in text rows.
  - Otherwise: `board_wifi_start(ssid, pass, true, task, BIT1)`.
  - `cyd_update_screen_drawn()` once the test screen is up. Lend the screen when notified.
  - PRIV_REQUIRES `cyd_update ha_glance phone_setup nvs_flash esp_wifi`.
- [ ] **Step 7: Build all four projects.** Expected: `[SUCCESS]` each.
- [ ] **Step 8: Flash over USB, then hand off to the user for phone setup.** Ask the user to join `CYD-Setup-3404` and enter Wi-Fi, the HA address, an admin HA token and the wildlife gallery address. Claude must not type their passwords or tokens. Expected log: an address, then `cyd_update` network-up.
- [ ] **Step 9: Check pushes, unsandboxed where serial is needed.**
  - `CYD_HOST=cyd-3404.local pio run -t upload` in `apps/shop_panel`. Expected: the board takes the key, installs, reboots into the new build, and keeps it after 60 s.
  - Push `home_dashboard`'s `firmware.bin` to cyd-3404 with `tools/cyd_push.py`. Expected: HTTP 400 `image is for another chip`, and the running build is untouched.
  - Push the launcher to cyd-3404. Expected: 409 `this board has no launcher`.
- [ ] **Step 10: Commit:** `git commit -m "Update a board without a launcher; refuse other chips' images"`.

### Task 4: The panel's pure logic

**Files:**
- Create: `apps/shop_panel/main/model/panel_model.{c,h}`, `panel_format.{c,h}`, `panel_logic.{c,h}`
- Modify: `components/wildlife/wildlife.c`, `components/wildlife/include/wildlife.h`
- Create: `test/test_panel_model.c`, `test/test_panel_format.c`, `test/test_panel_logic.c`; modify `test/test_wildlife.c`, `test/run.sh`

**Interfaces:**
- Produces (`panel_model.h`): the role list as a macro, `PANEL_ROLES(X)`, so the template and the parser share one list of the 19 role names (`shop_battery` … `shop_inside`).
  ```c
  typedef struct { bool known; double value; int age_s; } panel_number_t;
  typedef enum { DOOR_UNKNOWN, DOOR_CLOSED, DOOR_OPEN, DOOR_OPENING, DOOR_CLOSING } door_state_t;
  typedef enum { OUTLOOK_UNKNOWN, OUTLOOK_OK, OUTLOOK_CRITICAL, OUTLOOK_OTHER } outlook_t;
  typedef enum { HVAC_UNKNOWN = -1, HVAC_OFF, HVAC_AUTO, HVAC_HEAT, HVAC_COOL, HVAC_DRY, HVAC_FAN } hvac_mode_t;
  typedef struct { bool present; bool on; } panel_switch_t;
  typedef struct {
      panel_number_t shop_battery, shop_solar, shop_load, shop_dawn;   outlook_t shop_outlook;
      panel_number_t shed_battery, shed_solar, shed_charging, shed_dawn; outlook_t shed_outlook;
      panel_number_t outside; char condition[24];
      panel_number_t car_battery, car_range, car_charging_w;
      bool garage_present; door_state_t garage; bool obstructed;
      panel_switch_t door_light, exhaust_fan;
      bool heat_pump_present; hvac_mode_t hvac; panel_number_t target, unit_temp; int min_temp, max_temp;
      panel_number_t inside, humidity;
      bool sun_up; bool have_clock; int64_t now_epoch; int utc_offset_s;
      uint32_t missing; /* bit i set: role i (PANEL_ROLES order) has no entity */
  } panel_state_t;
  bool panel_model_parse(const char *json, size_t length, panel_state_t *state);
  const char *panel_role_name(int index);
  const char *panel_hvac_service_name(hvac_mode_t mode); /* "off","heat_cool","heat","cool","dry","fan_only" */
  ```
  Reply shape (the template in Task 6 produces it): `{"<role>": {"e": "<entity_id>", "s": "<state>", "age": <s>, ...extras}, ..., "now": "<ISO with offset>", "sun": "above_horizon"}`. Extras: outlooks `dawn`; `shop_inside` `hum`; `heat_pump` `t`, `cur`, `min`, `max`. A role is missing when its key is absent.
- Produces (`panel_format.h`), each writing at most `size` bytes:
  `void format_watts(const panel_number_t *n, char *out, size_t size);` gives `2,104 W` or `--`.
  `void format_percent(const panel_number_t *n, char *out, size_t size);` gives `79%` or `--`.
  `void format_degrees(const panel_number_t *n, int decimals, char *out, size_t size);` gives `53°` or `66.6°` (UTF-8 °) or `--`.
  `void format_condition(const char *ha, char *out, size_t size);` maps `partlycloudy`→`partly cloudy`, `clear-night`→`clear`, `lightning-rainy`→`storms`, `snowy-rainy`→`sleet`, `windy-variant`→`windy`, `exceptional`→`alert`; other names pass through with `-` as a space.
  `void format_clock(const panel_state_t *s, int64_t since_ms, char *out, size_t size);` gives a 12-hour `h:mm`, empty without a clock.
  `void format_car(const panel_state_t *s, char *out, size_t size);` gives `80% · 257 mi` (U+00B7) or `--`.
- Produces (`panel_logic.h`), all times in ms:
  ```c
  typedef enum { GARAGE_TAP_ARMED, GARAGE_TAP_SEND, GARAGE_TAP_IGNORED } garage_tap_t;
  typedef struct { int64_t armed_until; } garage_arm_t;
  garage_tap_t garage_arm_tap(garage_arm_t *g, int64_t now, bool enabled);
  bool garage_arm_armed(const garage_arm_t *g, int64_t now);
  float garage_arm_left(const garage_arm_t *g, int64_t now);      /* 1.0 just armed .. 0.0 */
  void garage_arm_cancel(garage_arm_t *g);

  typedef struct { bool pending; bool wanted; int64_t deadline; } toggle_t;
  void toggle_tap(toggle_t *t, bool ha_on, int64_t now);           /* wanted = !ha_on */
  bool toggle_shown(toggle_t *t, bool ha_on, int64_t now, bool *reverted);

  typedef struct { int value; bool pending; int64_t send_at; } setpoint_t;
  void setpoint_follow(setpoint_t *s, int ha_value);               /* only when not pending */
  void setpoint_step(setpoint_t *s, int delta, int min, int max, int64_t now);
  bool setpoint_due(setpoint_t *s, int64_t now, int *send);        /* true once per burst */

  typedef struct { int64_t awake_until; } dimmer_t;
  bool dimmer_touch(dimmer_t *d, bool sun_up, int64_t now);        /* true: swallow this touch */
  int dimmer_level(const dimmer_t *d, bool sun_up, int day_percent, int64_t now);

  typedef struct { int failures; int64_t last_ok; } link_health_t;
  void link_health_result(link_health_t *l, bool ok, int64_t now);
  bool link_health_offline(const link_health_t *l);                /* failures >= 3 */
  bool panel_stale(const panel_number_t *n, int64_t since_reply_ms); /* age_s + since/1000 > 300 */
  ```
- Produces (`wildlife.h`): `typedef struct { char label[48], camera[32], time[24], confidence[8], thumb_url[128], image_url[128]; } wildlife_sighting_t;` and `int wildlife_parse_sightings(const char *json, size_t length, wildlife_sighting_t *out, int max);`, which reads the reply's `sightings` array newest first, returns how many it stored, or -1 when malformed.

- [ ] **Step 1: Write `test/test_panel_model.c`** around a fixture: the real reply captured on 2026-10-31, with entity IDs replaced by `x.<role>`. Cases:
  - `test_model_full`: shop_battery 99.4, shop_dawn 79 with outlook OK, heat_pump present with hvac OFF, target 77, unit_temp 69, min 61, max 90; humidity 41; garage CLOSED; door_light present and off; sun_up true; have_clock true with utc_offset_s -21600.
  - `test_model_odd_values`: `"unavailable"`, `"unknown"` and `""` give `known == false`; `"41 %"` gives 41; `"Critical"` gives OUTLOOK_CRITICAL; `"Low"` gives OUTLOOK_OTHER; cover `"opening"` gives DOOR_OPENING.
  - `test_model_missing_roles`: a reply without `door_light` and `outside` sets those two `missing` bits, `door_light.present == false` and `outside.known == false`.
  - `test_model_bad_json`: truncated input returns false and leaves `*state` as it was.
- [ ] **Step 2: Write `test/test_panel_format.c`:**
  - `format_watts` gives `0 W`, `999 W`, `1,000 W`, `12,345 W`, `-1,430 W` and `--`.
  - `format_percent` gives `99.4` → `99%`, `99.6` → `100%`.
  - `format_degrees(53.6, 0)` gives `54°`; `(66.65, 1)` gives `66.7°`.
  - `format_condition` covers the table above.
  - `test_format_clock`: no clock gives `""`; 13:31:05 at -06:00 gives `1:31`; 00:05 gives `12:05`; 13:31:05 plus 60,000 ms gives `1:32`.
  - `format_car` gives `80% · 257 mi`, or `--` when the battery is unknown.
- [ ] **Step 3: Write `test/test_panel_logic.c`:**
  - `test_garage_two_taps`: tap at 0 is ARMED; at 2999 it is SEND; then a tap at 3000 is ARMED again.
  - `test_garage_expires`: tap at 0, tap at 3001 is ARMED (re-armed, not sent).
  - `test_garage_disabled`: with enabled false it is IGNORED.
  - `test_toggle_confirm`: tap with HA off; shown on at 100; HA on at 900 shows on and clears pending.
  - `test_toggle_revert`: tap with HA off; at 5001 still off, so shown off with `reverted == true` once.
  - `test_setpoint_burst`: 5 steps of +1 from 77 at 0, 200, 400, 600 and 800 with max 90; not due at 1799; due at 1800 with 82, once; follow is ignored while pending.
  - `test_setpoint_clamp`: from 89, +1 three times stays 90.
  - `test_dimmer`: sun down at 0, touch swallowed, level 100 at 59,999; at 60,000 level 10; a touch while awake isn't swallowed and extends the wake; sun up gives the day level and swallows nothing.
  - `test_link_offline_disarms`: 3 failures make it offline. `garage_arm_tap` with enabled = !offline is IGNORED. One success clears it.
  - `panel_stale`: age 290 plus 9,000 ms isn't stale; plus 11,000 ms is.
- [ ] **Step 4: Extend `test/test_wildlife.c`** with `test_sightings`: a two-sighting reply parses both, the first `label` is `Mule Deer`, `camera` is `back yard`, and `thumb_url` starts with `/thumb/`. A reply without `sightings` gives -1.
- [ ] **Step 5: Add the tests to `test/run.sh`** (model and format link `components/json_scan/json_scan.c`) and run them. Expected: compile failures.
- [ ] **Step 6: Implement `panel_model.c`, `panel_format.c` and `panel_logic.c` with `json_scan`, and `wildlife_parse_sightings` in `wildlife.c`.** Numbers parse with `strtod` on the leading part of a string, so `"41 %"` works.
- [ ] **Step 7: Run `sh test/run.sh`.** Expected: `host tests passed`.
- [ ] **Step 8: Commit:** `git commit -m "Model, formats and tap rules for the shop panel"`.

### Task 5: Fonts, the LVGL UI and a host preview

**Files:**
- Create: `tools/make_panel_fonts.sh`, `apps/shop_panel/main/fonts/*.c`, `apps/shop_panel/main/fonts/panel_fonts.h`
- Create: `apps/shop_panel/main/ui/ui.h`, `ui_theme.{c,h}`, `ui_home.c`, `ui_heatpump.c`, `ui_viewer.c`, `ui_settings.c`, `ui_connect.c`, `ui_internal.h`
- Create: `apps/shop_panel/main/idf_component.yml` (`lvgl/lvgl: "==9.2.2"`), `tools/panel_preview/preview.c`, `tools/panel_preview/lv_conf.h`, `tools/panel_preview/build.sh`
- Modify: `apps/shop_panel/sdkconfig.defaults` (LVGL settings: 16-bit colour, `LV_USE_TJPGD`, `LV_USE_QRCODE`, `LV_USE_CLIB_MALLOC`, `LV_USE_SNAPSHOT`)

**Interfaces:**
- Consumes: Task 4's `panel_state_t`, formats and logic types, and `wildlife_sighting_t`.
- Produces (`panel_fonts.h`): `extern const lv_font_t inter_12, inter_14, inter_semibold_14, inter_semibold_16, inter_semibold_20, inter_semibold_28, inter_semibold_36, icons_14, icons_20;`. Icon code points are `#define`d as UTF-8 strings named after the Lucide icon: `ICON_SUN`, `ICON_ZAP` (load), `ICON_BATTERY_CHARGING`, `ICON_HOUSE` (shop), `ICON_WAREHOUSE` (shed), `ICON_CAR`, `ICON_CAMERA`, `ICON_MUSIC` (heard), `ICON_WIFI`, `ICON_LIGHTBULB`, `ICON_FAN`, `ICON_THERMOMETER`, `ICON_X`, `ICON_MINUS`, `ICON_PLUS`, `ICON_SUNRISE` (at dawn), `ICON_TRIANGLE_ALERT`.
- Produces (`ui.h`):
  ```c
  typedef enum { UI_GARAGE, UI_DOOR_LIGHT, UI_EXHAUST_FAN, UI_HVAC_MODE, UI_SETPOINT,
                 UI_OPEN_SETUP, UI_BRIGHTNESS, UI_VIEW_SIGHTING, UI_VIEW_BIRDS } ui_action_kind_t;
  typedef struct { ui_action_kind_t kind; int value; } ui_action_t;   /* value: mode, degrees, percent, index */
  typedef void (*ui_action_fn)(const ui_action_t *action);
  typedef struct { bool wifi_ok, ha_ok, camera_ok; char host[24], ip[16], version[32], wifi_note[32]; int rssi; } ui_link_t;
  void ui_init(ui_action_fn on_action);
  void ui_show_panel(const panel_state_t *s, const ui_link_t *link, int64_t now_ms);   /* home, refreshed in place */
  void ui_show_connecting(const char *wifi_line, const char *ha_line, bool offer_setup);
  void ui_show_setup(const char *network_name, const char *address);
  void ui_set_sightings(const wildlife_sighting_t *s, int count, const wildlife_bird_t *birds, int bird_count, bool camera_ok);
  void ui_set_photo(int sighting_index, bool full, const lv_image_dsc_t *image);   /* thumb or full */
  void ui_tick(int64_t now_ms);   /* arming bars, toggle timeouts, sheet and viewer idle timers, dimming wake */
  ```
  The UI owns the `garage_arm_t`, `toggle_t`, `setpoint_t` and `dimmer_t` state, and emits `UI_GARAGE` only on GARAGE_TAP_SEND. The value is 1 to open and 0 to close, chosen from the door's state when armed. A touch that `dimmer_touch` swallows never reaches a widget: use an `LV_EVENT_PRESSED` handler on the top layer.

- [ ] **Step 1: Write `tools/make_panel_fonts.sh`.**
  - It downloads Inter 4.1 (`https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip`) and `lucide-static@0.460.0` into `build/fonts/`, then runs `pnpm dlx lv_font_conv@1.5.3` per font. Glyph ranges: Inter `0x20-0x7E,0xB0,0xB7,0x2026,0x2212`; icons only the code points used.
  - It writes `apps/shop_panel/main/fonts/`, with the pinned command in a header comment.
  - Run it. Expected: the `.c` files and `panel_fonts.h` exist, and a second run changes nothing (`git diff --stat` empty).
- [ ] **Step 2: Build `ui_theme`:** palette constants, one style each for card, title, value, secondary, chip and switch.
- [ ] **Step 3: Build `ui_home.c` to the rects of the spec's layout table.**
  - The status bar takes a long press of 1000 ms → settings.
  - Rings are `lv_arc` (60 px, 6 px wide, track `#2A2E37`, indicator green, or amber at 20% and under). The percent inside is `inter_semibold_16`.
  - Watts lines are `inter_12` secondary with icons.
  - The dawn line is coloured by outlook.
  - The camera tile has a 132x82 image, the label in `inter_semibold_16` (one line, `LV_LABEL_LONG_DOT`), the camera and time in `inter_12`, then `♪ Heard` and the bird.
  - The controls column: the garage button, `lv_switch` rows and the heat pump tile.
  - Values animate with `lv_anim` over 300 ms.
  - Disabled controls drop to 40% opacity.
  - The status bar: the time, `·`, the outside temperature and condition words on the left; on the right the car chip (`ICON_CAR`, `format_car`, `ICON_ZAP` while `car_charging_w` > 50) and the connection dot (green when Wi-Fi and HA are ok, amber otherwise, with `HA offline` beside it when offline).
  - The garage tile shows `Blocked` in red with `ICON_TRIANGLE_ALERT` while obstructed. Armed, it is amber with `Tap again to open` (or close) and a bar shrinking with `garage_arm_left`.
  - A switch that reverts shakes its row once (±4 px, 300 ms).
  - A new sighting (a different `thumb_url` at index 0) cross-fades in over 300 ms and shows an amber dot for 10 minutes.
  - The camera tile says `Camera offline` in secondary text when `camera_ok` is false, and keeps the last photo.
- [ ] **Step 4: Build `ui_heatpump.c`** (full-screen sheet: `Inside`, the inside temperature in `inter_semibold_36`, the humidity and `unit reads 69°` in `inter_12`; 44 px round − and + buttons around the set point in `inter_semibold_36`; a 6-segment button matrix Off, Auto, Heat, Cool, Dry, Fan; `Done`), **`ui_viewer.c`** (full-screen image; caption gradient; swipe left and right through sightings; the bird page with the species photo and list; `✕`), **`ui_settings.c`** (brightness slider 20-100 in steps of 20, `Set up Wi-Fi and Home Assistant`, the facts from `ui_link_t`, and missing labels as `cyd_<role>`), and **`ui_connect.c`** (the connecting lines and `Set up` button; the setup screen with `lv_qrcode` for `WIFI:T:nopass;S:<name>;;` and the address).
- [ ] **Step 5: Write the host preview.** `tools/panel_preview/build.sh` compiles LVGL from `apps/shop_panel/managed_components/lvgl__lvgl/src` (run one `pio run` first to fetch it), the UI, model and fonts, with `lv_conf.h` matching the sdkconfig LVGL settings. It writes objects to `build/panel-preview/`.
  - `preview.c` renders 480x272 to memory for each scene and writes `build/panel-preview/<scene>.bmp`, then `.png` via `sips -s format png`.
  - Scenes: `home` (fixture from Task 4, with a fake photo gradient), `garage_armed` (time 1200 ms into the arm), `door_light_pending`, `heat_pump_sheet`, `viewer`, `birds`, `settings`, `connecting`, `setup`, `offline` (link offline, readings 6 min old), `long_names` (`Black-capped Chickadee`, camera `north fence by the old cottonwood`), `critical` (shed outlook Critical, battery 18%).
- [ ] **Step 6: Run `sh tools/panel_preview/build.sh` and look at every PNG.**
  - Compare `home` with the mockup's `b-detail.html` frame side by side, and fix spacing, sizes and alignment until it reads as the mockup does, or better.
  - Check `long_names`: one line each, ellipsis, nothing overlapping.
  - Check `offline`: grey values, the `HA offline` pill and dimmed controls.
- [ ] **Step 7: Build `apps/shop_panel`** (the UI compiles in, still unused by main). Expected: `[SUCCESS]`.
- [ ] **Step 8: Commit:** `git commit -m "Shop panel UI in LVGL, with fonts and a host preview"`. Include the preview tool. PNGs stay in `build/`, which git ignores.

### Task 6: The panel running on the board

**Files:**
- Create: `apps/shop_panel/main/lvgl_port.{c,h}`, `ha_link.{c,h}`, `panel_template.h`, `wildlife_link.{c,h}`, `jpeg_decode.{c,h}`, `screenshot.{c,h}`
- Modify: `apps/shop_panel/main/main.c` (replace bring-up), `main/CMakeLists.txt`
- Modify: `components/ha_glance/ha_client.c`, `include/ha_client.h`; `components/ha_glance/board_status.c`, `include/board_status.h`

**Interfaces:**
- Consumes: Task 1's `cyd_rgb_panel`, `cyd_rgb_frame_buffers`, `cyd_touch_read` and `cyd_set_backlight_level`; Task 3's `cyd_update_http_server`; Tasks 4 and 5's model, logic and UI.
- Produces (`ha_client.h`): `esp_err_t ha_call_service(const char *base_url, const char *token, const char *domain, const char *service, const char *body_json, int *http_status);` (POST, 5 s timeout, ESP_OK on 200).
- Produces (`board_status.h`): `void board_status_lines(char *wifi, size_t wifi_size, char *ha, size_t ha_size);`, the current Wi-Fi and HA status texts.
- Produces (`lvgl_port.h`):
  - `esp_err_t lvgl_port_start(void);` runs LVGL in direct mode on both RGB frame buffers. The flush on the last area hands the buffer to `esp_lcd_panel_draw_bitmap` and waits for the panel's vsync (`on_vsync` → semaphore). Touch is an `LV_INDEV_TYPE_POINTER` reading `cyd_touch_read`.
  - `void lvgl_port_lock(void); void lvgl_port_unlock(void);` (recursive mutex). The LVGL task runs `lv_timer_handler`, handles `cyd_update` screen lending (after a lend that drew, `lv_obj_invalidate(lv_screen_active())`), and calls `ui_tick`.
- Produces (`panel_template.h`): `extern const char PANEL_TEMPLATE_BODY[];`, the JSON body `{"template": "..."}` with the Jinja from the spec checks, extended to every role and extra in Task 4's reply shape, built from `PANEL_ROLES`.

- [ ] **Step 1: Add `ha_call_service` and `board_status_lines`, and build `home_dashboard`.** Expected: `[SUCCESS]`.
- [ ] **Step 2: Write `panel_template.h` and check it against HA.** Paste the Jinja into the logged-in Chrome tab's `hass.callApi('POST', 'template', {template})`. Expected: `panel_model_parse` (add the reply as a second fixture to `test_panel_model.c`) reads all 19 roles; `sh test/run.sh` passes.
- [ ] **Step 3: Write `lvgl_port.c`, and `main.c` showing the `home` preview fixture on the panel.** Flash by push. Expected: the panel matches `home.png`, with no tearing as a ring animates (temporarily force a value to change every second) and no shift while `curl` pulls a large file over Wi-Fi from the board's push server.
- [ ] **Step 4: Write `ha_link.c`.** A task polls every 5 s with `ha_fetch(…, PANEL_TEMPLATE_BODY, …)` into a 4 KB PSRAM buffer, then `panel_model_parse`, `link_health_result`, and `ui_show_panel` under the LVGL lock.
  - Actions arrive on a queue from `ui_action_fn`:
    - `UI_GARAGE` → `cover.open_cover` or `close_cover`
    - toggles → `homeassistant.toggle`
    - `UI_HVAC_MODE` → `climate.set_hvac_mode` with `{"label_id":"cyd_heat_pump","hvac_mode":"<panel_hvac_service_name>"}`
    - `UI_SETPOINT` → `climate.set_temperature` with `temperature`
    - `UI_BRIGHTNESS` → `cyd_set_brightness` and save to NVS `brightness`
    - `UI_OPEN_SETUP` → phone setup
  - Every service call targets `{"label_id":"cyd_<role>"}`. After a call, poll at 0.5, 1.5 and 3 s.
  - Before the first good reply, show `ui_show_connecting` with `board_status_lines`.
- [ ] **Step 5: Write `jpeg_decode.c` and `wildlife_link.c`.**
  - `esp_err_t jpeg_decode_rgb565(const uint8_t *jpeg, size_t length, int max_w, int max_h, lv_image_dsc_t *out);` uses LVGL's bundled tjpgd, picks the largest scale (1, 1/2, 1/4, 1/8) whose output covers `max_w` x `max_h`, decodes into PSRAM, and frees the previous buffer in `out`.
  - A task polls `<wildlife_url>/frame/wildlife` every 30 s, then `wildlife_parse_sightings`, `wildlife_parse_birds` and `ui_set_sightings`. It fetches the newest sighting's thumbnail for the tile.
  - On `UI_VIEW_SIGHTING` it fetches that sighting's thumbnail, then its `image_url` (limit 1.5 MB, else stay on the thumbnail), and logs each fetch and decode time.
  - On failure it sets `camera_ok` false and keeps the last image.
- [ ] **Step 6: Write `screenshot.c`:** `GET /screen.bmp` on `cyd_update_http_server()`. It copies the displayed frame buffer under the LVGL lock and streams a 480x272 16-bit BMP (BI_BITFIELDS 565).
- [ ] **Step 7: Wire it up in `main.c`:**
  - NVS, display, LVGL, UI, `cyd_update_init`, Wi-Fi or phone setup, `ha_link` and `wildlife_link`.
  - `cyd_update_screen_drawn()` after the first flush.
  - `cyd_update_set_interruptible(true)` while the home screen shows; false while a sheet or the viewer is open.
  - Dimming from `dimmer_level` with `sun_up`, through `cyd_set_backlight_level`.
- [ ] **Step 8: Build and push** (`CYD_HOST=cyd-3404.local`), then check on the board:
  - `curl -s http://cyd-3404.local/screen.bmp -o build/screen.bmp && sips -s format png build/screen.bmp --out build/screen.png`, and view it. The readings match HA's dashboard tab.
  - **Door light:** toggle on the board. The HA dashboard tab shows it on within 1 s; toggle back.
  - **Exhaust fan:** the same.
  - **Heat pump:** open the sheet, press + three times, and see one `set_temperature` in HA's logbook. Restore 77° and Off.
  - **Garage:** arm only, and let it expire. Don't open the door unless the user is present and says so.
  - **Camera:** a sighting shows, and tapping it opens the photo. Note the fetch and decode times in the log.
  - **HA offline:** push a test build whose `ha_link` adds 1 to the URL's port. `HA offline` shows within 15 s and the controls grey out. Push the normal build back and it clears within 5 s.
  - **Night:** push a test build that forces `sun_up` false. The backlight drops to 10%. The first touch only wakes it (a switch under the finger doesn't change). A second touch acts. After 60 s untouched, it dims again. Push the normal build back.
- [ ] **Step 9: Push a second build and confirm** the UPDATING screen shows and the panel comes back drawn in full. Wait out the 60 s, then reset: the new build stays.
- [ ] **Step 10: Commit:** `git commit -m "Run the shop panel on the 4.3\" board"`.

### Task 7: Releases, the launcher's chip filter, docs, and the 3.5" boards

**Files:**
- Create: `launcher/main/release_notes.{c,h}`, `test/test_release_notes.c`
- Modify: `launcher/main/main.c` (list filter; chip check before erasing a slot), `launcher/main/CMakeLists.txt`, `.github/workflows/build.yml`, `test/run.sh`, `CLAUDE.md`, `docs/INSTALL.md`, `apps/shop_panel/README.md`

**Interfaces:**
- Produces: `bool release_notes_chip_ok(const char *notes, size_t length, const char *chip);` in `release_notes.h`. `notes` is the raw JSON string content of a release's `body`, with lines split by a real newline or the two characters `\n`. A `chip: <name>` line must equal `chip`. No such line means `esp32`.

- [ ] **Step 1: Write `test/test_release_notes.c`.**
  - Notes `"Boot image for apps/x.\\n\\ncommit: abc\\ncommit-time: 1\\nchip: esp32s3"` (escaped form) are ok for `esp32s3` and not for `esp32`.
  - The same with real newlines behave the same.
  - Notes without a chip line are ok for `esp32` only.
  - `chip: esp32s3x` isn't ok for `esp32s3`.
- [ ] **Step 2: Run `sh test/run.sh`.** Expected: compile failure.
- [ ] **Step 3: Implement `release_notes.c`; in `fetch_release_images`, skip any release whose `body` fails `release_notes_chip_ok(…, CONFIG_IDF_TARGET)`.** In the slot download, read the first 256 bytes before `esp_ota_begin`. If byte 0 isn't 0xE9 or bytes 12-13 aren't `CONFIG_IDF_FIRMWARE_CHIP_ID`, show `wrong chip` and leave the slot untouched. Then write those bytes as the first chunk.
- [ ] **Step 4: Run `sh test/run.sh`.** Expected: `host tests passed`.
- [ ] **Step 5: Change `build.yml`:**
  - The firmware path is `fw=$(ls build/*/firmware.bin)`.
  - The size limit is the `factory` size in `launcher/partitions.csv` for the launcher. For an app, it is the `ota_0` size in the app's own `partitions.csv` if it has one, else the `ota_0` size in `launcher/partitions.csv`. Parse the hex with awk.
  - The notes gain `chip: <CONFIG_IDF_TARGET from the project's sdkconfig.defaults>`.
  - Check the YAML with `uv run --no-project --with pyyaml==6.0.3 python -c 'import yaml,sys;yaml.safe_load(open(sys.argv[1]))' .github/workflows/build.yml`.
- [ ] **Step 6: Update the docs:**
  - `CLAUDE.md`: layout (`apps/shop_panel`, `components/phone_setup`); hardware (the S3 board verified); USB flashing of an S3 board (0x0 bootloader, the partition offsets from Task 1); `cyd_display`'s S3 backend; labels as the panel's settings.
  - `docs/INSTALL.md`: a section for the 4.3" board, with flashing, phone setup, the `cyd_*` labels and pushes with `CYD_HOST=cyd-3404.local`.
  - `apps/shop_panel/README.md`: what it shows, the label table and the preview tool.
- [ ] **Step 7: Rebuild everything clean.** Delete each project's `sdkconfig.<env>`, run `sh test/run.sh`, then `pio run` in `launcher`, `apps/home_dashboard`, `apps/weather_dashboard` and `apps/shop_panel`. Expected: `host tests passed` and four `[SUCCESS]`.
- [ ] **Step 8: Check the 3.5" boards' code on the user's board** (`cyd-e5d0` only; `~/.config/cyd/host` points at it):
  - Push the launcher. It runs at the next power-on, so ask the user to power-cycle the board, or check by USB if it's on the Mac. Its menu still lists `home_dashboard` and `weather_dashboard`, and wouldn't list an S3 release.
  - Push `weather_dashboard`: it runs and shows readings.
  - Push `home_dashboard`: it runs and shows readings, and it stays on the board.
- [ ] **Step 9: Commit:** `git commit -m "Publish the shop panel; keep other chips' images off the ESP32 launcher"`.
