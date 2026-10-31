/* A real reply of the shop panel's template, shared by the model's tests and
   the panel preview. */
#pragma once

/* The template's reply, captured from the user's Home Assistant on
   2026-10-31 at 17:04, with each entity ID replaced by x.<role>. */
static const char PANEL_REPLY[] =
    "{\"shop_battery\":{\"e\":\"x.shop_battery\",\"s\":\"99.3\",\"age\":9091},"
    "\"shop_solar\":{\"e\":\"x.shop_solar\",\"s\":\"599\",\"age\":10},"
    "\"shop_load\":{\"e\":\"x.shop_load\",\"s\":\"599\",\"age\":10},"
    "\"shop_outlook\":{\"e\":\"x.shop_outlook\",\"s\":\"OK\",\"age\":43,\"dawn\":77},"
    "\"shed_battery\":{\"e\":\"x.shed_battery\",\"s\":\"100.0\",\"age\":2974},"
    "\"shed_solar\":{\"e\":\"x.shed_solar\",\"s\":\"196.4\",\"age\":0},"
    "\"shed_charging\":{\"e\":\"x.shed_charging\",\"s\":\"-26\",\"age\":3},"
    "\"shed_outlook\":{\"e\":\"x.shed_outlook\",\"s\":\"OK\",\"age\":43,\"dawn\":62},"
    "\"outside\":{\"e\":\"x.outside\",\"s\":\"55.2\",\"age\":39},"
    "\"forecast\":{\"e\":\"x.forecast\",\"s\":\"partlycloudy\",\"age\":1957},"
    "\"car_battery\":{\"e\":\"x.car_battery\",\"s\":\"76\",\"age\":1675},"
    "\"car_range\":{\"e\":\"x.car_range\",\"s\":\"247\",\"age\":1675},"
    "\"car_charging\":{\"e\":\"x.car_charging\",\"s\":\"0.0\",\"age\":11},"
    "\"garage_door\":{\"e\":\"x.garage_door\",\"s\":\"closed\",\"age\":825},"
    "\"garage_obstruction\":{\"e\":\"x.garage_obstruction\",\"s\":\"off\",\"age\":843},"
    "\"door_light\":{\"e\":\"x.door_light\",\"s\":\"off\",\"age\":43},"
    "\"exhaust_fan\":{\"e\":\"x.exhaust_fan\",\"s\":\"off\",\"age\":43},"
    "\"heat_pump\":{\"e\":\"x.heat_pump\",\"s\":\"off\",\"age\":617,\"t\":77,\"cur\":77,"
    "\"min\":61,\"max\":90,\"act\":\"off\"},"
    "\"shop_inside\":{\"e\":\"x.shop_inside\",\"s\":\"68.5\",\"age\":39,\"hum\":\"41 %\"},"
    "\"now\":\"2026-10-31T17:04:43.556265-06:00\",\"sun\":\"above_horizon\"}";
