# Parents' Panel Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The 4.3" board (`cyd-3404`) runs `apps/parents_panel`: a screen people over 70 can read at a glance, showing the parents' battery %, solar and house watts, and HA's "will the power last the night" forecast, honest about stale data.

**Architecture:** Rename `apps/shop_panel` and strip it to one home screen. Pure C modules in `main/model/` decide everything a test can check: parsing the reply, remembering last values, the cause of a problem, the band's words, the flow word and the bar level. LVGL in `main/ui/` only lays out what they return. `ha_link` polls one label-driven `POST /api/template` every 15 s.

**Tech Stack:** ESP-IDF via PlatformIO (env `esp32s3`), LVGL 9.2.2, plain-C host tests (`test/run.sh`), the LVGL host preview (`tools/panel_preview`), Home Assistant labels.

**Spec:** `docs/superpowers/specs/2026-11-29-parents-panel-design.md`. Read it first; the plan argues from it and doesn't repeat its reasons. The HA side is already done and live (spec, "The forecast in HA"). Entity IDs for it are in the ignored `.superpowers/sdd/2026-11-29-parents-panel/ha-changes.md`.

## Global Constraints

- No entity IDs, the inverter's serial, tokens or keys in the repo. Test fixtures replace entity IDs with `x.<role>`.
- The CMake `project()` name equals the folder name: `parents_panel`.
- Build: `cd apps/parents_panel && USERPROFILE="$HOME" ~/.platformio/penv/bin/pio run`. After adding or removing source files, delete `apps/parents_panel/sdkconfig.esp32s3` first, so CMake runs again.
- Push only with `CYD_HOST=cyd-3404.local` set: `~/.config/cyd/host` names the user's own board. Never push to `cyd-f9fc` or `cyd-e5d0`.
- Branch `parents-panel`. Never merge; the user decides.
- Anything a parent reads is at least 22 px font. Readings use semibold or bold only. Text a parent reads keeps at least 7:1 contrast. No state is shown by colour alone. No blue for anything that matters.
- Watts are whole numbers with a thousands comma: `2,152 W`, `28 W`. An unknown reading is `--`, never 0.
- The screen is always on: no dimming, sleep or wake layer.
- The phone setup page stays as it is, wildlife field included. It is the shared `components/phone_setup`, and changing it republishes the 3.5" boards' images. This changes the spec's "minus the wildlife camera field"; Task 8 corrects the spec.
- Commit messages carry no AI attribution.

## Review Focus

1. **A reply where the battery role is present but `unavailable` from boot.** The reading shows `--`, the band reads `Not updating` / `No numbers yet · inverter offline`, and nothing crashes on a never-set data time. Test in Task 3.
2. **No HA clock in the reply** (`now` missing). The age falls back to `Updated 2 h ago`, never `at 0:00`, and the band's time is empty, not `0:00`. Tests in Task 3.
3. **`100%` and the widest values.** `100%`, `12,345 W` and `Powering the house` fit their columns at full size without clipping. Preview scene `full` in Task 6.
4. **Battery power exactly at ±20 W, and 99% vs 98.9%.** These boundaries pick the flow word. Tests in Task 4.
5. **`nights_recorded` missing, `None`, or a string.** No learning suffix, no garbage. Test in Task 2.

---

### Task 1: Rename the app and add the board's labels in HA

**Files:**
- Move: `apps/shop_panel/` to `apps/parents_panel/` (`git mv`)
- Modify: `apps/parents_panel/CMakeLists.txt` (`project(parents_panel)`)
- Modify: `apps/parents_panel/platformio.ini` (`build_dir = ${sysenv.USERPROFILE}/.platformio/cyd-parents-panel-build`)
- Modify: `apps/parents_panel/main/main.c` (`TAG = "parents_panel"`)
- Modify: `test/run.sh`, `tools/panel_preview/build.sh`, `tools/make_panel_fonts.sh` (paths)

**Interfaces:**
- Produces: the path `apps/parents_panel/` for every later task; six HA labels, `cyd_parents_battery`, `cyd_parents_solar`, `cyd_parents_load`, `cyd_parents_battery_power`, `cyd_parents_outlook` and `cyd_parents_cloud`, each on exactly one entity.

- [ ] **Step 1: Move and rename.** `git mv apps/shop_panel apps/parents_panel`. Then set the project name, build dir and TAG above, and replace `apps/shop_panel` with `apps/parents_panel` in the three scripts.
- [ ] **Step 2: Build, test, preview.** Run `sh test/run.sh`. Expected: `host tests passed`. Run `rm -f apps/parents_panel/sdkconfig.esp32s3`, then the build. Expected: `[SUCCESS]`, with the image under `~/.platformio/cyd-parents-panel-build/esp32s3/`. Run `sh tools/panel_preview/build.sh home`. Expected: `build/panel-preview/home.png`.
- [ ] **Step 3: Create the labels in HA.** Use the logged-in Chrome tab's `hass.callWS`, as `.superpowers/.../ha-changes.md` describes. Call `config/label_registry/create` with names `CYD parents_battery` and so on, and check that each returned `label_id` is `cyd_parents_<role>`. Then add each label with `config/entity_registry/update`, appending to the entity's existing `labels`. The entities, from ha-changes.md, are:

  | Label | Entity |
  |---|---|
  | `cyd_parents_battery` | the 15K's state of charge |
  | `cyd_parents_solar` | the 15K's PV total power |
  | `cyd_parents_load` | the 15K's total load power |
  | `cyd_parents_battery_power` | the 15K's battery power |
  | `cyd_parents_outlook` | the parents' overnight outlook (the HA template sensor added 2026-11-29) |
  | `cyd_parents_cloud` | the 15K's cloud status |

  Verify: `{{ label_entities('cyd_parents_battery') }}` and the rest each render a one-item list.
- [ ] **Step 4: Commit.** `git commit -m "Rename the shop panel to the parents' panel"`

### Task 2: Model: the parents' roles and reply

**Files:**
- Modify: `apps/parents_panel/main/model/panel_model.{h,c}`
- Modify: `apps/parents_panel/main/panel_template.h`
- Replace: `test/panel_reply.h` (a real reply of the new template)
- Modify: `test/test_panel_model.c`

**Interfaces:**
- Produces (`panel_model.h`):
  ```c
  #define PANEL_ROLES(X) X(parents_battery) X(parents_solar) X(parents_load) \
      X(parents_battery_power) X(parents_outlook) X(parents_cloud)
  typedef enum { OUTLOOK_UNKNOWN, OUTLOOK_OK, OUTLOOK_MARGINAL, OUTLOOK_CRITICAL } outlook_t;
  typedef struct {
      panel_number_t battery, solar, load;
      panel_number_t battery_w;   /* into the battery: + charging */
      outlook_t outlook;
      panel_number_t dawn;        /* % expected an hour after sunrise */
      panel_number_t floor;       /* the inverter's cut-off, % */
      int nights;                 /* nights the forecast has learned from; -1 unknown */
      bool cloud_known, cloud_ok; /* cloud status read; and it is "normal" */
      bool sun_up, have_clock;
      int64_t now_epoch;
      int utc_offset_s;
      uint32_t missing;
  } panel_state_t;
  bool panel_model_parse(const char *json, size_t length, panel_state_t *state);
  const char *panel_role_name(int index);
  ```
  `panel_number_t` is unchanged. Garage, switch, hvac and car types go.
- Produces (`panel_template.h`): the same template, with extras `{'parents_outlook': {'dawn': 'projected_dawn_soc', 'nights': 'nights_recorded', 'floor': 'reserve_floor'}}`.

- [ ] **Step 1: Capture the fixture.** Render `PANEL_TEMPLATE_BODY`'s template, with the new roles and extras, through `/api/template` from the Chrome tab. Replace each `"e"` value with `x.<role>`, and write it to `test/panel_reply.h` as `PANEL_REPLY`, with a comment giving the capture time.
- [ ] **Step 2: Write the failing tests** in `test/test_panel_model.c`. Replace the shop tests and keep the helpers `parse`, `remove_member` and `role_index`.
  - `test_model_full`: every reading known, with the fixture's values; `outlook` matches the fixture's state; `nights` and `floor` equal the fixture's; `cloud_known && cloud_ok`; `have_clock`; `missing == 0`.
  - `test_model_unavailable_battery`: fixture with `parents_battery`'s `"s"` set to `"unavailable"`. `!s.battery.known`, and `s.battery.value == 0`.
  - `test_model_missing_role`: `remove_member(..., "parents_cloud")`. `missing` has that role's bit set, and `!s.cloud_known`.
  - `test_model_outlook_words`: `"OK"`, `"Marginal"`, `"Critical"`, `"unknown"` and `"Banana"` give `OUTLOOK_OK`, `OUTLOOK_MARGINAL`, `OUTLOOK_CRITICAL`, `OUTLOOK_UNKNOWN`, `OUTLOOK_UNKNOWN`.
  - `test_model_nights_odd` (Review Focus 5): `"nights": null`, `"nights": "None"`, and no `nights` key each give `nights == -1`. `"nights": 11` and `"nights": "2"` give 11 and 2.
  - `test_model_cloud`: `"normal"` is known and ok; `"offline"` is known, not ok; `"unavailable"` is not known.
  - `test_template_roles`: `PANEL_TEMPLATE_BODY` contains `'parents_outlook': {'dawn': 'projected_dawn_soc'` and every role name.
- [ ] **Step 3: Run them.** `sh test/run.sh`. Expected: they fail to compile, because the new fields don't exist yet.
- [ ] **Step 4: Implement** the header above and `read_role` for the six roles. `nights` comes from `member_number(...,"nights",...)`, rounded, or -1 when not known. `cloud_known` means the state is neither `unavailable`, `unknown` nor empty; `cloud_ok` means it is `normal`. Remove `read_switch`, `read_door`, `read_hvac` and `panel_hvac_service_name`. `ui/` and `ha_link.c` won't compile until Tasks 6 and 7; the host tests don't build them.
- [ ] **Step 5: Run.** `sh test/run.sh`. Expected: `panel_model` passes. (`panel_format`, `panel_logic` and `jpeg_scale` are reworked in Tasks 3 and 4; until then, comment their lines out of `run.sh`, and put them back as each task lands.)
- [ ] **Step 6: Commit.** `git commit -m "Read the parents' inverter and forecast from HA labels"`

### Task 3: Status: remembered values, the cause, and the age

**Files:**
- Create: `apps/parents_panel/main/model/panel_status.{h,c}`
- Modify: `apps/parents_panel/main/model/panel_format.{h,c}`
- Modify: `apps/parents_panel/main/model/panel_logic.{h,c}` (keep only `link_health_*`; garage, toggle, setpoint, `tap_still` and `panel_stale` go)
- Create: `test/test_panel_status.c`
- Modify: `test/test_panel_format.c`, `test/test_panel_logic.c`, `test/run.sh`

**Interfaces:**
- Consumes: `panel_state_t` (Task 2).
- Produces (`panel_status.h`):
  ```c
  #define PANEL_STALE_MS 600000
  typedef enum { CAUSE_NONE, CAUSE_NO_WIFI, CAUSE_HA_OFFLINE, CAUSE_INVERTER, CAUSE_NO_NEW_DATA } panel_cause_t;
  typedef struct {
      panel_number_t battery, solar, load, battery_w; /* last known; .known stays once seen */
      bool have_data;     /* the battery has been known at least once */
      int64_t data_ms;    /* when the battery's data was fresh, on the now_ms clock */
      int64_t data_epoch; /* that moment on HA's clock; 0 without a clock */
      int utc_offset_s;
  } panel_memory_t;
  void panel_memory_update(panel_memory_t *m, const panel_state_t *s, int64_t reply_ms);
  panel_cause_t panel_cause(const panel_memory_t *m, const panel_state_t *s,
                            bool wifi_ok, bool ha_ok, int64_t now_ms);
  const char *panel_cause_words(panel_cause_t c); /* "no Wi-Fi", "HA offline", "inverter offline", "no new data", "" */
  ```
- Produces (`panel_format.h`, beside the kept `format_watts`):
  ```c
  void format_whole(const panel_number_t *n, char *out, size_t size);       /* "87", "--" */
  void format_age(const panel_memory_t *m, int64_t now_ms, char *out, size_t size);
  void format_data_time(const panel_memory_t *m, char *out, size_t size);  /* "9:41", "" */
  ```
  `format_percent`, `format_degrees`, `format_hours`, `battery_flow_word`, `format_condition`, `format_clock` and `format_car` go, with their tests.

- [ ] **Step 1: Write the failing tests** (`test/test_panel_status.c`, plus new cases in `test_panel_format.c`):
  - `test_memory_keeps_last`: a reply with the battery at 87, then one with it unknown. The memory still holds 87, known.
  - `test_memory_data_time`: a reply at `reply_ms = 100000` with battery age 30. `data_ms == 70000`, and `data_epoch == now_epoch - 30`.
  - `test_cause_order`: no Wi-Fi beats HA offline, which beats inverter, which beats no new data. Check each alone, then all at once, which gives `CAUSE_NO_WIFI`.
  - `test_cause_inverter`: `cloud_known && !cloud_ok` gives `CAUSE_INVERTER`; the battery unknown in this reply gives `CAUSE_INVERTER`; a missing cloud role with a known battery gives `CAUSE_NONE`.
  - `test_cause_stale`: `now_ms - data_ms == 600000` gives `CAUSE_NONE`, and 600001 gives `CAUSE_NO_NEW_DATA`.
  - `test_cause_never_known` (Review Focus 1): no data yet and the battery unknown give `CAUSE_INVERTER`, and `format_data_time` gives `""`.
  - `format_age`: 59 s old, `"Updated just now"`; 60 s, `"Updated 1 min ago"`; 59 min, `"Updated 59 min ago"`; 60 min with a clock whose data time is 9:41 local, `"Updated at 9:41"`; 2 h without a clock, `"Updated 2 h ago"` (Review Focus 2); before any data, `""`.
  - `format_data_time`: 21:05 local gives `"9:05"`, and 0:30 gives `"12:30"`. Without a clock, `""`.
  - `format_whole`: 86.6 gives `"87"`, 100 gives `"100"`, unknown gives `"--"`.
- [ ] **Step 2: Run** `sh test/run.sh` (add `panel_status`, built with `panel_status.c` and `panel_model.c`). Expected: FAIL, undefined functions.
- [ ] **Step 3: Implement.** For `panel_memory_update`, each known reading in `s` overwrites the memory's. When the battery is known, `data_ms = reply_ms - age_s * 1000`, `data_epoch = have_clock ? now_epoch - age_s : 0`, and `have_data = true`. The cause's "battery unknown" test reads `s`, this reply, not the memory. The clock is 12-hour, without leading zeros, local by `utc_offset_s`.
- [ ] **Step 4: Run.** Expected: `host tests passed`.
- [ ] **Step 5: Commit.** `git commit -m "Remember the last readings and say why they stopped"`

### Task 4: View: the flow word, the bar level and the forecast band

**Files:**
- Create: `apps/parents_panel/main/model/panel_view.{h,c}`
- Create: `test/test_panel_view.c`
- Modify: `test/run.sh`

**Interfaces:**
- Consumes: `panel_state_t` (Task 2), `panel_cause_t` and `panel_cause_words` (Task 3).
- Produces:
  ```c
  #define FLOW_IDLE_W 20
  #define BATTERY_FULL_PCT 99
  #define DEFAULT_FLOOR_PCT 15
  typedef enum { FLOW_UNKNOWN, FLOW_CHARGING, FLOW_POWERING, FLOW_FULL, FLOW_RESTING } flow_t;
  flow_t battery_flow(const panel_number_t *battery_w, const panel_number_t *battery);
  const char *flow_word(flow_t f); /* "Charging", "Powering the house", "Full", "Resting", "" */
  typedef enum { LEVEL_GOOD, LEVEL_LOW, LEVEL_CRITICAL } level_t;
  level_t battery_level(double percent, const panel_number_t *floor);
  typedef enum { BAND_OK, BAND_MARGINAL, BAND_CRITICAL, BAND_NO_FORECAST, BAND_NOT_UPDATING } band_kind_t;
  typedef struct { band_kind_t kind; char headline[40]; char line[64]; } panel_band_t;
  void panel_band(const panel_state_t *s, panel_cause_t cause, const char *since, panel_band_t *out);
  ```

- [ ] **Step 1: Write the failing tests** (`test/test_panel_view.c`). The exact copy comes from the spec's table, and `·` is U+00B7 (`"\xC2\xB7"`):
  - `battery_flow`: +21 W is `FLOW_CHARGING`; +20 W at 50% is `FLOW_RESTING`; −20 W at 50% is `FLOW_RESTING`; −21 W is `FLOW_POWERING`; 0 W at 99% is `FLOW_FULL`; 0 W at 98.9% is `FLOW_RESTING`; unknown watts is `FLOW_UNKNOWN`. Same for the flow words (Review Focus 4).
  - `battery_level` with floor 15: 51 is `LEVEL_GOOD`; 50 and 25.1 are `LEVEL_LOW`; 25 is `LEVEL_CRITICAL`. With the floor unknown, the same answers (`DEFAULT_FLOOR_PCT`).
  - `panel_band`:
    - OK, dawn 78, nights 11, `CAUSE_NONE`: `BAND_OK`, `"Power will last the night"`, `"About 78% at sunrise"`.
    - Marginal, dawn 25: `"Go easy on power tonight"`, `"About 25% at sunrise"`.
    - Critical: `"Power may run out tonight"`, `"Turn off what you can"`.
    - OK with nights 0: `"About 93% at sunrise · still learning"`. Critical with nights 2: `"Turn off what you can · still learning"`. OK with nights −1: no suffix.
    - OK with dawn unknown and nights 0: line `"Still learning"`. With nights 11: line `""`.
    - Outlook unknown: `BAND_NO_FORECAST`, `"Tonight's forecast isn't ready"`, `""`.
    - Any outlook with `CAUSE_NO_WIFI` and since `"9:41"`: `BAND_NOT_UPDATING`, `"Not updating"`, `"Numbers from 9:41 · no Wi-Fi"`. With since `""` and `CAUSE_INVERTER`: `"No numbers yet · inverter offline"`.
- [ ] **Step 2: Run.** Expected: FAIL, undefined.
- [ ] **Step 3: Implement.** The dawn % is rounded to whole.
- [ ] **Step 4: Run.** Expected: `host tests passed`.
- [ ] **Step 5: Commit.** `git commit -m "Words and levels for the parents' screen"`

### Task 5: Fonts for older eyes

**Files:**
- Modify: `tools/make_panel_fonts.sh`
- Regenerate: `apps/parents_panel/main/fonts/*.c`, `panel_fonts.h`
- Modify: `apps/parents_panel/main/CMakeLists.txt` (font sources)

**Interfaces:**
- Produces fonts:

  | Font | Source | Size | Range | Use |
  |---|---|---|---|---|
  | `inter_bold_96` | InterDisplay-Bold | 96 | `0-9` and `-` | battery digits |
  | `inter_semibold_48` | InterDisplay-SemiBold | 48 | `0-9 , - % W` and space | watt values, and the battery's `%` |
  | `inter_semibold_30` | InterDisplay-SemiBold | 30 | TEXT_RANGE | band headline |
  | `inter_semibold_22` | Inter-SemiBold | 22 | TEXT_RANGE | labels, band line, flow word |
  | `inter_16` | Inter-Regular | 16 | TEXT_RANGE | update age |
  | `icons_22` | Lucide | 22 | below | beside 22 px text |
  | `icons_30` | Lucide | 30 | below | beside the headline |

  Keep `inter_12`, `inter_14`, `inter_semibold_14`, `inter_semibold_16`, `inter_semibold_20`, `icons_12`, `icons_14` and `icons_20` for settings, connecting and setup. Drop `inter_semibold_28` and `inter_semibold_36` if Task 6 leaves them unused.
- Icons (Lucide 0.460.0): keep `sun`, `house`, `wifi`, `x`, `triangle-alert`, `battery-charging`, `battery-medium`. Add `circle-check`, `circle-x`, `arrow-up`, `arrow-down`, `circle-alert`. Drop `car`, `camera`, `music`, `lightbulb`, `fan`, `thermometer`, `minus`, `plus`, `sunrise`, `hourglass`, `chevron-left`, `chevron-right`, `zap` unless still used. Find each icon font's shift the way the script does now: centred on the cap height of the text it sits beside.

- [ ] **Step 1: Edit the script** for the table above, then run `sh tools/make_panel_fonts.sh`. Expected: the `.c` files and `panel_fonts.h` with the new `ICON_*` defines, a second run changes nothing (`git status` is clean after it), and `lv_font_conv` runs through `pnpm dlx`.
- [ ] **Step 2: Commit.** `git commit -m "Large fonts and status icons for the parents' panel"`

### Task 6: The screen

**Files:**
- Rewrite: `apps/parents_panel/main/ui/ui_home.c`
- Modify: `ui/ui.h`, `ui/ui.c`, `ui/ui_internal.h`, `ui/ui_theme.{h,c}`, `ui/ui_connect.c`, `ui/ui_settings.c`
- Delete: `ui/ui_heatpump.c`, `ui/ui_viewer.c`
- Modify: `tools/panel_preview/preview.c`, `tools/panel_preview/build.sh` (scenes; drop `-Icomponents/wildlife/include`)

**Interfaces:**
- Consumes: Tasks 2 to 5.
- Produces (`ui.h`):
  ```c
  typedef enum { UI_OPEN_SETUP, UI_BRIGHTNESS, UI_BACKLIGHT, UI_CLOSE_SETUP } ui_action_kind_t;
  typedef struct { bool wifi_ok, ha_ok; char host[24], ip[16], version[32], wifi_note[32]; int rssi; int64_t last_reply_ms; } ui_link_t;
  void ui_init(ui_action_fn on_action, int brightness);
  void ui_show_panel(const panel_state_t *s, const panel_memory_t *m, const ui_link_t *link, int64_t now_ms);
  bool ui_interruptible(void);
  void ui_show_connecting(const char *wifi_line, const char *ha_line, bool offer_setup);
  void ui_show_setup(const char *network_name, const char *address, bool cancel);
  void ui_tick(int64_t now_ms);
  ```
  `ui_action_t`, `ui_action_fn`, `UI_SETTINGS_IDLE_MS` (60000) and settings stay as they are. Sightings, photos and every control go.

**Layout, starting values** (x, y, w, h in panel pixels; tune on the preview, keeping the Global Constraints):
- Battery column, `16, 6, 272, 190`:
  - `Battery` at 22 px, `UI_SECONDARY`;
  - the digits (`inter_bold_96`) and a `%` (`inter_semibold_48`) on one baseline, as `ui_span_t`;
  - a battery-shaped bar 256 by 26 with a 6 px nub, filled to the percent in the level's colour;
  - the flow arrow (`ICON_ARROW_UP` green for charging, `ICON_ARROW_DOWN` white for powering, none otherwise) and the flow word at 22 px.
- Right column, `304, 6, 160, 190`:
  - the age at 16 px `UI_SECONDARY`, right-aligned;
  - `☀ Solar` at 22 px, then the value at 48 px in amber `#FBBF24` with ` W` in the 48 font's space and W;
  - `⌂ House using`, then the value at 48 px in `UI_TEXT`.
- Band, `0, 200, 480, 72`, the radius only on top:
  - the icon at 30 px at `16, 8`;
  - the headline at 30 px at `56, 6`;
  - the line at 22 px at `56, 40`.

**Colours** (`ui_theme.h`; the tints keep white text at 7:1 or more):
- Band tints: OK `#14532D`, Marginal `#713F12`, Critical `#7F1D1D`, no forecast or not updating `#2A2E37`.
- Band icons: `#4ADE80`, `#FBBF24`, `#F87171`, `#9AA0A6`.
- Band text `#FFFFFF`.
- Bar: good `#22C55E`, low `#F59E0B`, critical `#EF4444`; the track is `UI_TRACK`.
- Grey for stale readings: `#9AA0A6` (7:1 on `#0E1014`), not `UI_STALE`.

**Behaviour:**
- `ui_home_refresh` computes `panel_cause(m, s, link->wifi_ok, link->ha_ok, now_ms)`, `panel_band(s, cause, since, &band)` with `since` from `format_data_time(m, since, sizeof(since))`, the flow, the level and the age.
- Values change in place, with no animation: no easing, fades or shakes on the home screen (`UI_ANIM_MS` only for screen changes). Labels are set with `ui_set_text`, so unchanged text doesn't redraw.
- The readings show the memory's values. They are grey when the cause isn't `CAUSE_NONE`, and `--` when never known.
- A 2-second hold on the band opens settings: `UI_SETTINGS_PRESS_MS` becomes 2000, and `ui_add_settings_press` is added to the band.
- The connecting screen's title is `House power`, its lines are at 22 px, and its `Set up` button text is at 22 px.

- [ ] **Step 1: Rewrite the UI** to the interface, layout and behaviour above. Remove the heat pump, viewer, birds and controls from `ui.c`, `ui_internal.h` and `ui_tick`.
- [ ] **Step 2: Preview scenes** in `preview.c`, each a fixed `panel_state_t` and `panel_memory_t`, with `build.sh`'s `SCENES` listing:
  - `home`: the fixture, OK, charging;
  - `night`: powering, OK, dawn 81;
  - `marginal`;
  - `critical`, battery 22%;
  - `learning`: nights 0;
  - `no_forecast`;
  - `stale`: `CAUSE_NO_NEW_DATA`, data from 9:41;
  - `no_wifi`;
  - `ha_offline`;
  - `inverter_offline`;
  - `never_known`: battery unknown since boot;
  - `full`: 100%, solar 12,345 W, load 1,234 W, powering (Review Focus 3);
  - `settings`: the 2 s hold;
  - `connecting`;
  - `setup`.
- [ ] **Step 3: Render and check.** Run `sh tools/panel_preview/build.sh`. Expected: 15 PNGs in `build/panel-preview/`. Read each one:
  - nothing overlaps or clips (`full` especially);
  - every text a parent reads is 22 px or more;
  - each state reads correctly without colour.

  Fix the layout until all pass.
- [ ] **Step 4: Show the user.** Show `home`, `night`, `critical`, `stale` and `full` before pushing anything. Adjust what they ask.
- [ ] **Step 5: Commit.** `git commit -m "The parents' screen: big battery, plain words, honest when stale"`

### Task 7: Wiring: poll every 15 s, remember, drop the camera and the controls

**Files:**
- Modify: `apps/parents_panel/main/ha_link.{c,h}`, `main.c`, `main/CMakeLists.txt`
- Delete: `wildlife_link.{c,h}`, `jpeg_decode.{c,h}`, `model/jpeg_scale.{c,h}`, `test/test_jpeg_scale.c` (and its `run.sh` lines)

**Interfaces:**
- Consumes: `ui_show_panel` (Task 6), `panel_memory_update` (Task 3).
- Produces: `esp_err_t ha_link_start(const char *ha_url, const char *ha_token, const char *ssid);` (`ha_link_send` goes).

- [ ] **Step 1: Change `ha_link.c`.**
  - `POLL_MS 15000`; no action queue, `call()` or follow-ups.
  - A `static panel_memory_t memory`, updated with `panel_memory_update(&memory, &state, now_ms())` after each parse.
  - `show()` passes `&memory`.
  - `fill_link` drops `camera_ok`.
- [ ] **Step 2: Change `main.c`.**
  - Drop `wildlife_url`, `wildlife_link_start` and the camera and control cases in `on_action`.
  - Keep loading the other settings, phone setup, `cyd_update` and the screenshot endpoint.
  - The header comment says what the app is.
- [ ] **Step 3: Update `main/CMakeLists.txt`.**
  - Sources: drop the deleted files; add `model/panel_status.c`, `model/panel_view.c` and the new fonts.
  - `PRIV_REQUIRES`: drop `wildlife`, keep `phone_setup` (its page still carries the field).
  - If nothing uses TJPGD any more, turn off `LV_USE_TJPGD` in `sdkconfig.defaults`.
- [ ] **Step 4: Build.** Run `rm -f apps/parents_panel/sdkconfig.esp32s3`, then the build. Expected: `[SUCCESS]` with no warnings from `main/`. Run `sh test/run.sh`. Expected: `host tests passed`. Run `sh tools/panel_preview/build.sh`. Expected: all scenes.
- [ ] **Step 5: Commit.** `git commit -m "Poll the parents' labels every 15 s; drop the camera and controls"`

### Task 8: On the board, then the docs

**Files:**
- Modify: `CLAUDE.md`, `docs/INSTALL.md`, `apps/parents_panel/README.md` (rewrite), `docs/superpowers/specs/2026-11-29-parents-panel-design.md` (phone setup keeps its page)

- [ ] **Step 1: Push.** `cd apps/parents_panel && CYD_HOST=cyd-3404.local USERPROFILE="$HOME" ~/.platformio/penv/bin/pio run -t upload`. Expected: the push succeeds. Wait 70 s; don't reset the board during its 60 s trial.
- [ ] **Step 2: Check on the board.**
  - `curl -s -o build/board.bmp http://192.168.1.81/screen.bmp`, convert it with `sips`, and look: live values match HA's states for the six labels, the band shows the outlook's verdict, and the age reads `Updated … ago`.
  - After the trial, reset the board over the network or wait for its update check; it stays on `parents_panel`.
  - Hold the band for 2 s on the board itself, which needs the user, or skip this check and say so.
- [ ] **Step 3: Docs.**
  - `CLAUDE.md`:
    - the layout paragraph: `apps/parents_panel`, what it shows, `main/model/` and `main/ui/`;
    - the USB flashing block's `cyd-parents-panel-build` path;
    - "Shop panel settings" becomes "Parents' panel settings": NVS keys, labels `cyd_parents_*`, and one `POST /api/template` every 15 s.
  - `docs/INSTALL.md`: the apps table and the 4.3" section.
  - `README.md`: what the screen shows, the band's states, the label table from the spec, settings, build, push and preview.
  - The spec: phone setup keeps its wildlife field (the Global Constraints say why).
- [ ] **Step 4: Run everything.** `sh test/run.sh` and a clean build. Expected: `host tests passed` and `[SUCCESS]`.
- [ ] **Step 5: Commit.** `git commit -m "Document the parents' panel"`
- [ ] **Step 6: Tomorrow after 08:05 MST:** check in HA that the parents' recorder holds one night and the shop and shed hold 12 each. Check what the 15K's battery power reads at night with the house's ~30 W, and adjust `FLOW_IDLE_W` if it can't tell powering from resting.
