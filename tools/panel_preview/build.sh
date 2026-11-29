#!/bin/sh
# Renders the parents' panel's screens on the Mac, with the UI's own code and
# LVGL, into build/panel-preview/<scene>.png. LVGL comes from the panel's
# managed components: run `pio run` in apps/parents_panel once first.
#   sh tools/panel_preview/build.sh            every scene
#   sh tools/panel_preview/build.sh home       one
set -e
cd "$(dirname "$0")/../.."
LVGL=apps/parents_panel/managed_components/lvgl__lvgl
MAIN=apps/parents_panel/main
OUT=build/panel-preview
if [ ! -d "$LVGL/src" ]; then
    echo "No LVGL at $LVGL: run pio run in apps/parents_panel once." >&2
    exit 1
fi
mkdir -p "$OUT/lvgl"

# LVGL, compiled once and again only when its settings change.
if [ tools/panel_preview/lv_conf.h -nt "$OUT/lvgl/.stamp" ]; then
    rm -f "$OUT"/lvgl/*.o
fi
CFLAGS="-std=gnu11 -O1 -g -DLV_CONF_INCLUDE_SIMPLE -Itools/panel_preview -I$LVGL"
find "$LVGL/src" -name '*.c' | xargs -P 8 -I{} sh -c '
    o="$0/lvgl/$(echo "$2" | tr / _).o"
    [ "$o" -nt "$2" ] || cc $1 -w -c "$2" -o "$o"' "$OUT" "$CFLAGS" {}
touch "$OUT/lvgl/.stamp"

cc $CFLAGS -Wall -Wextra -Werror -Wno-unused-parameter \
    -I$MAIN/ui -I$MAIN/fonts -I$MAIN/model \
    -Icomponents/json_scan/include -Itest \
    tools/panel_preview/preview.c $MAIN/ui/*.c $MAIN/fonts/*.c $MAIN/model/*.c \
    components/json_scan/json_scan.c "$OUT"/lvgl/*.o -lm -o "$OUT/preview"

SCENES="${*:-home night marginal critical learning no_forecast stale no_wifi ha_offline inverter_offline solar_unavailable never_known full settings short_hold connecting setup setup_closed}"
for scene in $SCENES; do
    echo "$scene"
    "$OUT/preview" "$scene" "$OUT/$scene.bmp"
    sips -s format png "$OUT/$scene.bmp" --out "$OUT/$scene.png" >/dev/null
done
