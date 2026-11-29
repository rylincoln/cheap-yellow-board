/* A real reply of the parents' panel's template, shared by the model's tests
   and the panel preview. */
#pragma once

/* The template's reply, captured from the user's Home Assistant on
   2026-11-29 at 09:35, with each entity ID replaced by x.<role>. tojson
   sorts the keys and writes attributes as numbers where HA holds numbers. */
static const char PANEL_REPLY[] =
    "{\"now\": \"2026-11-29T09:35:12.556437-07:00\", "
    "\"parents_battery\": {\"age\": 39, \"e\": \"x.parents_battery\", \"s\": \"99\"}, "
    "\"parents_battery_power\": {\"age\": 39, \"e\": \"x.parents_battery_power\", \"s\": \"1103\"}, "
    "\"parents_cloud\": {\"age\": 39, \"e\": \"x.parents_cloud\", \"s\": \"normal\"}, "
    "\"parents_load\": {\"age\": 39, \"e\": \"x.parents_load\", \"s\": \"31\"}, "
    "\"parents_outlook\": {\"age\": 12, \"dawn\": 93, \"e\": \"x.parents_outlook\", \"floor\": 15, \"nights\": 0, \"s\": \"OK\"}, "
    "\"parents_solar\": {\"age\": 39, \"e\": \"x.parents_solar\", \"s\": \"1214\"}, "
    "\"sun\": \"above_horizon\"}";
