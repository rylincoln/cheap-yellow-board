/* A real reply of the shop panel's template, shared by the model's tests and
   the panel preview. */
#pragma once

/* The template's reply, captured from the user's Home Assistant on
   2026-10-31 at 18:04, with each entity ID replaced by x.<role>. tojson
   sorts the keys and writes attributes as numbers where HA holds numbers. */
static const char PANEL_REPLY[] =
    "{\"car_battery\": {\"age\": 1688, \"e\": \"x.car_battery\", \"s\": \"75\"}, "
    "\"car_charging\": {\"age\": 2, \"e\": \"x.car_charging\", \"s\": \"0.0\"}, "
    "\"car_range\": {\"age\": 1688, \"e\": \"x.car_range\", \"s\": \"243\"}, "
    "\"door_light\": {\"age\": 56, \"e\": \"x.door_light\", \"s\": \"off\"}, "
    "\"exhaust_fan\": {\"age\": 56, \"e\": \"x.exhaust_fan\", \"s\": \"off\"}, "
    "\"forecast\": {\"age\": 2089, \"e\": \"x.forecast\", \"s\": \"partlycloudy\"}, "
    "\"garage_door\": {\"age\": 4437, \"e\": \"x.garage_door\", \"s\": \"closed\"}, "
    "\"garage_obstruction\": {\"age\": 4455, \"e\": \"x.garage_obstruction\", \"s\": \"off\"}, "
    "\"heat_pump\": {\"act\": \"off\", \"age\": 267, \"cur\": 71, \"e\": \"x.heat_pump\", \"max\": 90, \"min\": 61, \"s\": \"off\", \"t\": 77}, "
    "\"now\": \"2026-10-31T18:04:56.134264-06:00\", "
    "\"outside\": {\"age\": 52, \"e\": \"x.outside\", \"s\": \"48.7\"}, "
    "\"shop_battery\": {\"age\": 74, \"e\": \"x.shop_battery\", \"s\": \"97.0\"}, "
    "\"shop_battery_power\": {\"age\": 0, \"e\": \"x.shop_battery_power\", \"s\": \"-614\"}, "
    "\"shop_inside\": {\"age\": 472, \"e\": \"x.shop_inside\", \"hum\": \"45 %\", \"s\": \"67.5\"}, "
    "\"shop_load\": {\"age\": 8, \"e\": \"x.shop_load\", \"s\": \"687\"}, "
    "\"shop_outlook\": {\"age\": 115, \"dawn\": 76, \"e\": \"x.shop_outlook\", \"s\": \"OK\"}, "
    "\"shop_runtime\": {\"age\": 47, \"e\": \"x.shop_runtime\", \"s\": \"51.7\"}, "
    "\"shop_solar\": {\"age\": 8, \"e\": \"x.shop_solar\", \"s\": \"29\"}, "
    "\"sun\": \"above_horizon\"}";
