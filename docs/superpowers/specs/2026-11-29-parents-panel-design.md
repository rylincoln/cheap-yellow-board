# Parents' panel for the 4.3" board: design

The 4.3" ESP32-S3 board (`cyd-3404`) leaves the shop and goes to the user's parents' house, where it shows their solar system **(user)**. The shop dashboard on it is replaced; the shop panel is retired, not kept beside it **(user)**. The app becomes `apps/parents_panel` *(designer's call: the name)*.

Marks: **(user)** means the user said or confirmed it. *(designer's call)* means a choice made here, which the user can overrule. The user handed the screen's design to the designer: "use expert design skills to make it easy to read and understand for someone over 70 years old" **(user)**.

## Why

The parents' house runs on its own EG4 SNA-US 15K inverter and battery, and is entirely on it, so no loads are moving between it and the shed **(user, 2026-11-29)**. It is **off-grid**: the inverter reports no grid and no generator, and it cuts the house's power when the battery falls to its off-grid cut-off, 15% today (checked in HA, 2026-11-29). The system is new: HA added it on 2026-11-29 through the `eg4_web_monitor` integration in cloud mode, and it has 6.4 kWh of lifetime use.

So the parents' real question is "will the lights stay on tonight?". They want to see, in this order: battery charge, solar coming in, what the house is using, and a forecast of whether the battery makes it through the night, one that learns the system over time **(user)**. Both parents are over 70 **(user)**, so the screen has to make sense at a glance without anyone explaining it.

## Where it sits

The board will be at the parents' house on the same network as Home Assistant, through Wi-Fi extenders with a strong signal there **(user, told the HA session)**. Its Wi-Fi, HA address and admin token are already in its NVS, so it needs no setup when it moves. The designer assumes they glance at it from 1 to 2 m, as on a kitchen counter or a wall by a door *(playback, not corrected)*. That distance sets the type sizes below.

## Goals

- From across a room, the parents can tell the battery's charge and whether the power will last the night.
- Up close, they can read solar and house use in watts.
- The forecast learns from each real night and is honest while it is still learning.
- Old or missing data never looks like live data: a dash for an unknown value, never 0; grey numbers and a plain message when readings stop.
- The screen never freezes on the network and reconnects by itself.
- Fixing the learner also fixes the shop and shed forecasts, which share its code. The shed's forecast shows on the parents' 3.5" weather board.

## Non-goals

- Controls of any kind. The parents never need to touch it.
- Tomorrow's forecast, history graphs, energy totals, battery voltage.
- Alerts or notifications for the parents' system. The shop and shed have critical-outlook automations; the parents' site can gain one later.
- Learning the solar side (how much a clear day adds). Only the night drain is learned for now; see the forecast section.
- Local polling of the inverter's Wi-Fi dongle. The HA session suggested it for faster updates. It is the HA integration's business, and the board works with either.
- Keeping the shop panel's screens. They remain in git history.

## Anti-goals (a failure even if it works)

- The screen says the power will last when the forecast has no basis for it.
- A number looks current when it is stale, or shows 0 when it is unknown.
- A parent has to read anything small, or tell two states apart by colour alone.
- The words alarm them without telling them what to do.
- Changes to HA break the shop's or shed's automations, dashboards or the 3.5" boards.
- Entity IDs, the inverter's serial number, tokens or keys end up in the repo.

## Approaches

**The forecast.** Three ways were considered:

1. **In HA, fixed and shared (picked by the user).** HA already runs this forecast for the shop and the shed. Its learner is broken (below). Fix it, then add the parents' inverter as a third site; the board shows the verdict. HA has the history, the weather forecast and the alerts, and the learning survives a reflash or a new board.
2. On the board. It would learn only while it is on and connected, lose its memory when erased, and have no weather forecast.
3. The board learns from HA's history each evening. Large downloads for a small board, and HA keeps only 10 days of history.

**The app.** Replace the shop panel in place **(user)**, renamed `apps/parents_panel` *(designer's call)*. A sibling app sharing the S3 plumbing was ruled out by the user retiring the shop panel. A second screen inside the shop app was ruled out for the same reason.

## What the parents see

### Principles for older eyes *(designer's call)*

- **Few things, each large.** Four readings and one forecast line. Nothing else a parent needs to read.
- **Size.** Anything a parent reads is at least 22 px tall on this 480x272 panel, about 4.4 mm. The battery's percent is the biggest thing on the screen, about 110 px (22 mm), readable across a room. Solar and house use are about 48 px. Only the update age and maintenance text go smaller.
- **Weight and contrast.** Semibold and bold only, no light or regular weights for readings. Every text a parent reads has a contrast of at least 7:1 against what is behind it. White or near-white on near-black, as the shop panel's dark theme does. A dark screen also suits an always-on panel in a dark room, and hides the panel's narrow viewing angle.
- **Colour never alone.** Every state has a word and an icon shape as well as a colour: a tick, a triangle with `!`, a circle with `✕`. Green against red alone fails for many men.
- **No blue for anything that matters.** Ageing lenses yellow and dim blue. Solar is amber; the house is white.
- **Plain words.** "Charging", "Powering the house", "Power will last the night", "About 78% at sunrise". No "SOC", "kW", "HA", "load", "inverter" or "cloud" in anything a parent reads; technical causes go on a small second line, for the user.
- **Whole watts with a thousands comma**, `2,152 W` and `28 W`. Mixing `kW` and `W` would make 2.2 look smaller than 28.
- **Stillness.** Values change in place, without animation. Nothing blinks or moves unless something changed.
- **The same layout always.** Problems replace the forecast line's words, never rearrange the screen.

### Layout *(designer's call; the builder tunes the numbers with the preview)*

```
┌────────────────────────────────┬───────────────────┐
│ Battery                        │  Updated 1 min ago│
│                                │ ☀ Solar           │
│  87%                           │   2,152 W         │
│ ▕████████████████████░░░░░▏    │ ⌂ House using     │
│ ▲ Charging                     │   28 W            │
├────────────────────────────────┴───────────────────┤
│ ✓  Power will last the night                       │
│    About 78% at sunrise                            │
└────────────────────────────────────────────────────┘
```

- **Battery** (left, about 280 px wide, the top 190 px): the label, the percent huge with the `%` at about half the digits' size (so `100%` fits the column), a battery-shaped bar filled to the charge, and the flow word with an arrow. The bar is green above 50%, amber from 50% down to 10 points above the cut-off, red below that. The flow word comes from the battery's power: `Charging` above +20 W, `Powering the house` below −20 W, otherwise `Full` at 99% and up and `Resting` below. The 20 W band is the designer's guess; the parents' house draws about 30 W at night, so the builder checks what the inverter reports then.
- **Solar and House using** (right column): an icon, the label and the watts, each value about 48 px.
- **The forecast band** (the bottom 70 px, full width): an icon and a headline of about 30 px, and under it a line of about 22 px. The band is tinted by state: green, amber or red, dark enough that white text keeps 7:1.
- **The update age** sits at the top right, above Solar, at about 16 px in grey. It is mostly for the user; the parents get the same news from the band when it matters. It moved out of the band because the band's second line needs the full width (measured by the builder check: Inter SemiBold at 22 px leaves about 416 px for a line).

### The forecast band's states

Each second line fits in 416 px at 22 px, with `· still learning` added (measured at 376 to 377 px).

| State | Icon, tint | Headline | Second line |
|---|---|---|---|
| Will last | ✓, green | Power will last the night | About 78% at sunrise |
| Might run low | !, amber | Go easy on power tonight | About 25% at sunrise |
| Will run out | ✕, red | Power may run out tonight | Turn off what you can |
| Still learning | as its verdict | as its verdict | adds `· still learning` until the forecast has 3 real nights |
| No forecast | none, grey | Tonight's forecast isn't ready | (empty) |
| Not updating | !, grey | Not updating | Numbers from 9:41 · no Wi-Fi |

The three verdicts are HA's `OK`, `Marginal` and `Critical`. `Marginal` means the typical night ends above the cut-off but the worst one doesn't. At night the projection runs from now to an hour after sunrise; by day it runs from the expected charge at sunset *(existing HA model)*. Wording is the designer's and is listed for the user to review.

### When readings stop *(designer's call, settled after the builder check)*

**Fresh** means the battery reading was known in a reply, and HA had heard from the integration within the last 10 minutes (the reading's `last_reported` age). In cloud mode, `last_reported` measures HA's polls of the EG4 cloud, not the inverter's reports to it. So the inverter's own silence shows only through `cloud_status`, which the integration sets from the cloud. That is the best signal cloud mode offers; local polling would make the age exact.

**The board remembers** each reading's last known value and the time it was last fresh. A reading that turns `unavailable` or `unknown` after being known keeps its last value, in grey. `--` is only for a reading never known since boot, or whose label is on no entity. So an outage never blanks the screen to dashes, and never shows 0.

**Not updating.** The screen is not updating when any of these holds, and the first one that holds names the cause:

1. Wi-Fi is down: `no Wi-Fi`.
2. HA is unreachable (3 failed requests in a row, as now): `HA offline`.
3. `cloud_status` isn't `normal`, or the battery reading is `unavailable` or `unknown`: `inverter offline`.
4. The battery reading's data is older than 10 minutes: `no new data`.

When not updating:
- every reading turns grey, keeping its last value;
- the band turns grey with a `!`, the headline `Not updating`, and `Numbers from 9:41 · <cause>`, the time being when the battery reading was last fresh;
- the forecast is hidden until fresh data returns, because a forecast built on old data could mislead.

The cause words are for the user. The parents need only `Not updating` and the time.

**The update age** is the battery reading's data age: its `last_reported` age at the last good reply, plus the time since that reply. It reads `Updated just now` (under a minute), `Updated 4 min ago`, or `Updated at 9:41` past an hour.

### Other screens *(designer's call)*

- **Connecting** (before the first good reply): the shop panel's connecting screen and its `Set up` button, with its text at the large sizes above.
- **Phone setup**: unchanged, wildlife camera field included *(builder's call)*. The page is the shared `components/phone_setup`, and changing it would republish the 3.5" boards' images for no gain; the panel ignores the field.
- **Settings**: a 2-second hold on the forecast band opens the existing settings sheet (brightness, phone setup, board facts). It is for the user, not the parents. It closes itself after 60 s untouched, so an accidental hold doesn't leave it up.
- The screen is always on at the saved brightness, with no night dimming **(user, standing rule)**.

## The forecast in HA

**Status: done and live on 2026-11-29 at about 09:26**, ahead of the board work, so that night was recorded **(user: "do the HA fix first so tonight gets recorded")**. The details below are as built. Entity IDs, backups and rollback steps are in the ignored `.superpowers/sdd/2026-11-29-parents-panel/ha-changes.md`.

### What exists

The shop and shed each have, in HA's YAML:

- a **night recorder**: a trigger-based template sensor that notes the battery's charge at sunset and an hour after sunrise, and computes the night's drain in percent per hour. It skips a night when a charger ran after dark, or when the rate is 0.2 %/h or less;
- two **statistics helpers**, the median and the 90th percentile over 14 samples of the recorder;
- an **outlook**: a template sensor that runs a shared Jinja macro in `custom_templates/overnight.jinja`. It projects the charge at sunset and at dawn from the drain rates, a clear-day solar gain (an `input_number`), the Met.no cloud forecast and the sky observed now. Its state is `OK`, `Marginal` or `Critical` against a reserve floor (an `input_number`). Its attributes include `projected_dawn_soc` and `nights_recorded`;
- a runtime-to-reserve sensor and a critical-outlook automation.

### Why it isn't learning (found 2026-11-29)

1. **Every night is skipped.** The recorder keeps `charged_overnight` as an attribute rendered from a template. HA stores the result `false` as the text `"false"`, and `not "false"` is false in Jinja, so the "a charger ran" branch is taken every dawn. The nights are logged in the attributes (Nov 22: 93.7% to 74.3% over 14.8 h, 1.31 %/h) but the rate stays at 1.488 %/h, its value since at least Nov 17. Checked with a template: the attribute is a string and `not` of it is false, for the shop and the shed.
2. **The statistics count re-writes, not nights.** The 14-sample buffers are full but span about a day (`age_coverage_ratio` 0.03 to 0.06 of 30 days): every trigger that re-writes the recorder adds a sample. So the median and the 90th percentile are 14 copies of one value (shop 1.49 and 1.49, shed 2.53 and 2.53), and `nights_recorded` counts samples.

### The fix *(designer's call)*

- **Flags as text.** Wherever the recorder reads one of its own flags, it compares the text (`| string | lower == 'true'`), so it works whether HA stores a boolean or a string.
- **The recorder keeps its own nights.** Each site's recorder keeps an attribute holding its last 14 counted nights: date, start and end charge, hours and rate. At dawn it appends the night if it counts and drops the oldest past 14. The outlook macro computes the median, the 90th percentile (linear interpolation) and `nights_recorded` from that list. An event, `overnight_nights_seed`, can replace a site's list. The statistics helpers are no longer read. They stay in HA, frozen, until the user agrees to remove them: a legacy Lovelace export still names them.
- **A zero rate can't break the outlook.** The runtime-to-reserve figure divides by the median rate, which can be 0 on the parents' site. It divides by at least 0.01 %/h.
- **A per-site minimum rate.** The 0.2 %/h floor stays for the shop and shed, whose shunts can miss a charger. The parents' site accepts any rate of 0 or more: a quiet night on a large bank can drain less than 0.2 %/h, and the cloud reports whole percents.
- **The macro's outputs keep their names and meanings**, so the outlook's attributes, the critical automations, the React dashboard and the 3.5" weather board read them as before. `nights_recorded` becomes the true count.
- **Seed the shop and shed.** The recorder logged each night's start, end and hours in its attributes, and HA's recorder still holds the last 10 days of them. Each list was seeded from those nights by the same rules as at dawn: 11 valid nights each, Nov 19 to 29. Shop: median 1.42 %/h, worst 1.65. Shed: median 2.59 %/h, worst 2.69. Before, both used a value frozen since Nov 17 (1.49 and 2.53).

### The parents' site *(designer's call)*

A third copy of the recorder and outlook, beside the shop and shed:

- **Charge**: the inverter's state of charge from the EG4 cloud, in whole percents.
- **A charger ran**: the battery's power above +300 W for 5 minutes while the sun is down. The house has no grid or generator today; this covers one added later.
- **Floor**: the inverter's own off-grid cut-off setting, so the forecast follows the inverter if someone changes it. The outlook also exposes the floor as an attribute, for the band's `it cuts off at 15%`.
- **Clear-day gain**: an `input_number` as for the other sites, set to 100 points. The morning of 2026-11-29 charged about 14 %/h at about 2.1 kW, which points to a bank of about 15 kWh, and a clear November day on that array is more than a full bank.
- **Fallback rates** until 3 nights are recorded: 0.5 %/h typical and 1.0 %/h worst, about 2 to 5 times the 30 W the house drew on 2026-11-29. With no nights at all the outlook still gives a verdict from the fallback, and the band adds `· still learning`.
- **Same sky.** The parents' house is on the same property, so the Met.no forecast and the observed sky the other sites use apply.
- The integration has an `import_historical_data` service. If it can bring back earlier nights from the EG4 cloud, seed the parents' list from them too; otherwise learning starts on the first night.

### Working on the live HA *(designer's call)*

HA is a household's live system (its own `CLAUDE.md` says so). Through the Claude Code add-on's terminal **(user)**:

- Back up `configuration.yaml` and `custom_templates/overnight.jinja` with a dated suffix before the first edit. There is no git there.
- Run `ha core check` before applying anything. Reload templates, which needs no restart, where possible. If removing the statistics helpers needs a full restart, say so first.
- Before removing the statistics helpers, search `/homeassistant` (YAML, `custom_templates`, `react-dashboard`, `www/dash`, `.storage` dashboards) for every reference to them.
- Exact entity IDs and YAML stay in HA and in the ignored `.superpowers/` folder, never in this repo.

### Labels for the board

The board reads the parents' site by label, as the shop panel did *(designer's call: names)*. Adding the labels in HA is allowed **(user, option 1)**.

| Label ID | Entity | What is read |
|---|---|---|
| `cyd_parents_battery` | Battery state of charge, % | state |
| `cyd_parents_solar` | Total solar power, W | state |
| `cyd_parents_load` | Total house load, W | state |
| `cyd_parents_battery_power` | Battery power, W, positive while charging | state |
| `cyd_parents_outlook` | The parents' overnight outlook | state, and attributes `projected_dawn_soc`, `nights_recorded` and the reserve floor |
| `cyd_parents_cloud` | Inverter cloud status | state |

The shop's `cyd_*` labels stay in HA, unused, unless the user asks to remove them.

## The board

### What changes *(designer's call)*

- **Renamed** `apps/shop_panel` to `apps/parents_panel`. The CMake `project()` name, the build directory and every reference move with it: `CLAUDE.md`, `docs/INSTALL.md`, the README, `test/run.sh`, `tools/panel_preview/` and `tools/make_panel_fonts.sh`. CI finds apps by folder and needs no change. The `shop_panel` branch work was never merged, so there is no `shop_panel` release to retire.
- **Removed**: the garage, light, fan and heat pump controls and sheet, the car chip, the camera tile and photo viewer, `wildlife_link`, the JPEG decoder and scaler and their tests, the tap rules only those used, the outside weather, and the `wildlife` component dependency. The `wildlife_url` setting stays, as phone setup still offers it.
- **Kept**: `lvgl_port`, the screenshot endpoint (`GET /screen.bmp`), `ha_link` (polling only; service calls go), the link-health rule (3 failures means HA offline), phone setup, the connecting and settings screens, `cyd_update`, pushes and rollback.
- **Polling**: one `POST /api/template` every 15 s *(designer's call)*. HA's values change every 1 to 2 minutes, so 15 s costs nothing and still notices an outage within about 45 s.
- **The template**: the same label lookup, for the six roles above plus `now` and `sun`. The outlook role brings `dawn`, `nights` and `floor`.
- **Pure modules, host-tested** in the repo's style: parsing the reply, the formats (watts, percent, the age line), the flow word, the bar colour, the forecast band's state and words, and the stale and cause rules.
- **Fonts**: Inter at the new large sizes, digits and `%`/`W` only for the biggest, from `tools/make_panel_fonts.sh`. Sizes no screen uses any longer go.
- **Preview scenes** in `tools/panel_preview`: every band state, stale with each cause, unknown values, connecting, settings. The user sees these renders before the board is pushed.

### Deploying

Push with `CYD_HOST=cyd-3404.local pio run -t upload` from `apps/parents_panel`. The board keeps its NVS (Wi-Fi, HA, token, key, brightness) and, from then on, checks the `parents_panel` release. Never push to `cyd-f9fc` (the parents' 3.5" board) or `cyd-e5d0`. Work on branch `parents-panel`, off `shop-panel`; the user decides when to merge.

## Left to the builder

Exact pixel positions and font sizes (tuned on the preview, keeping the minimums above), the exact tints, icon choices from Lucide, the YAML layout of the fix, the fallback rates and clear-day gain for the parents' site, how the seeding is run, and the order of work. Do the HA fix first, so a real night is being recorded while the screen is built.
