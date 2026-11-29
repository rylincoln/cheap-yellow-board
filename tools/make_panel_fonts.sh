#!/bin/sh
# Regenerates the parents' panel's LVGL fonts in apps/parents_panel/main/fonts/:
# Inter 4.1 (regular and semibold, Inter Display for the large numerals and
# the band's headline) and the Lucide icons the panel uses, from
# lucide-static 0.460.0.
#
#   sh tools/make_panel_fonts.sh
#
# Needs curl, unzip, python3 and pnpm; lv_font_conv runs as
# `pnpm dlx lv_font_conv@1.5.3`. Running it twice changes nothing.
set -e
cd "$(dirname "$0")/.."

SRC=build/fonts
OUT=apps/parents_panel/main/fonts
INTER_URL=https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip
LUCIDE_URL=https://registry.npmjs.org/lucide-static/-/lucide-static-0.460.0.tgz
# Printable ASCII, degree, middle dot, ellipsis, minus, single angle quotes.
TEXT_RANGE=0x20-0x7E,0xB0,0xB7,0x2026,0x2212,0x2039,0x203A
# The battery's digits, and the watt values with the battery's %.
DIGIT_RANGE=0x2D,0x30-0x39
VALUE_RANGE=0x20,0x25,0x2C,0x2D,0x30-0x39,0x57
# Lucide icon name and the macro panel_fonts.h gives it.
ICONS="sun:SUN house:HOUSE wifi:WIFI x:X triangle-alert:TRIANGLE_ALERT
battery-charging:BATTERY_CHARGING battery-medium:BATTERY_MEDIUM
circle-check:CIRCLE_CHECK circle-x:CIRCLE_X circle-alert:CIRCLE_ALERT
arrow-up:ARROW_UP arrow-down:ARROW_DOWN"

mkdir -p "$SRC" "$OUT"
if [ ! -f "$SRC/inter/extras/ttf/Inter-Regular.ttf" ]; then
    curl -sSL -o "$SRC/Inter-4.1.zip" "$INTER_URL"
    unzip -o -q "$SRC/Inter-4.1.zip" -d "$SRC/inter"
fi
if [ ! -f "$SRC/lucide/package/font/lucide.ttf" ]; then
    curl -sSL -o "$SRC/lucide.tgz" "$LUCIDE_URL"
    mkdir -p "$SRC/lucide"
    tar -xzf "$SRC/lucide.tgz" -C "$SRC/lucide"
fi
TTF=$SRC/inter/extras/ttf
LUCIDE=$SRC/lucide/package/font

# name, font file, size, and the range (the text range if none)
text_font() {
    pnpm dlx lv_font_conv@1.5.3 --font "$2" -r "${4:-$TEXT_RANGE}" --size "$3" --bpp 4 \
        --format lvgl --no-compress --lv-include lvgl.h --lv-font-name "$1" -o "$OUT/$1.c" >/dev/null
}

# Settings, connecting and setup: read by the user.
text_font inter_12 "$TTF/Inter-Regular.ttf" 12
text_font inter_14 "$TTF/Inter-Regular.ttf" 14
text_font inter_semibold_14 "$TTF/Inter-SemiBold.ttf" 14
text_font inter_semibold_16 "$TTF/Inter-SemiBold.ttf" 16
text_font inter_semibold_20 "$TTF/Inter-SemiBold.ttf" 20
# The home screen: read by the parents, so 22 px and up, apart from the
# update age, which is for the user.
text_font inter_16 "$TTF/Inter-Regular.ttf" 16
text_font inter_semibold_22 "$TTF/Inter-SemiBold.ttf" 22
text_font inter_semibold_30 "$TTF/InterDisplay-SemiBold.ttf" 30
text_font inter_semibold_48 "$TTF/InterDisplay-SemiBold.ttf" 48 "$VALUE_RANGE"
text_font inter_bold_110 "$TTF/InterDisplay-Bold.ttf" 110 "$DIGIT_RANGE"

# The icons' code points, and their #defines, from Lucide's own table.
ICON_RANGE=$(python3 - "$LUCIDE/info.json" $ICONS <<'EOF'
import json, sys
info = json.load(open(sys.argv[1]))
points = [int(info[pair.split(":")[0]]["encodedCode"].lstrip("\\"), 16) for pair in sys.argv[2:]]
print(",".join("0x%X" % p for p in sorted(points)))
EOF
)
# Lucide draws each icon in a square that stands on the baseline, so beside
# text it rides high. Each icon font moves its glyphs down to centre them on
# the cap height of the text it sits in, about 0.14 of the size down:
# icons_12 beside 12 px text, icons_14 beside 14-16 px, icons_20 beside
# 20 px, icons_22 beside 22 px and icons_30 beside 30 px. size:shift
for pair in 12:-2 14:-2 20:-3 22:-3 30:-4; do
    size=${pair%%:*}
    pnpm dlx lv_font_conv@1.5.3 --font "$LUCIDE/lucide.ttf" -r "$ICON_RANGE" --size "$size" --bpp 4 \
        --format lvgl --no-compress --lv-include lvgl.h --lv-font-name "icons_$size" \
        -o "$OUT/icons_$size.c" >/dev/null
    python3 - "$OUT/icons_$size.c" "${pair#*:}" <<'PY'
import re, sys
path, shift = sys.argv[1], int(sys.argv[2])
text = open(path).read()
def move(m):
    return m.group(1) + str(int(m.group(2)) + shift) + "}"
# every glyph but the reserved first one
text = re.sub(r"(\.bitmap_index = (?!0, \.adv_w = 0)[^}]*\.ofs_y = )(-?\d+)\}", move, text)
open(path, "w").write(text)
PY
done

python3 - "$LUCIDE/info.json" $ICONS > "$OUT/panel_fonts.h" <<'EOF'
import json, sys
info = json.load(open(sys.argv[1]))
print("/* Written by tools/make_panel_fonts.sh; run it again rather than editing. */")
print("#pragma once")
print()
print('#include "lvgl.h"')
print()
for name in ["inter_12", "inter_14", "inter_semibold_14", "inter_semibold_16", "inter_semibold_20",
             "inter_16", "inter_semibold_22", "inter_semibold_30", "inter_semibold_48",
             "inter_bold_110", "icons_12", "icons_14", "icons_20", "icons_22", "icons_30"]:
    print("LV_FONT_DECLARE(%s)" % name)
print()
print("/* Lucide icons, as UTF-8, for the icons_ fonts. */")
for pair in sys.argv[2:]:
    lucide, macro = pair.split(":")
    point = int(info[lucide]["encodedCode"].lstrip("\\"), 16)
    utf8 = "".join("\\x%02X" % b for b in chr(point).encode("utf-8"))
    print('#define ICON_%s "%s" /* %s */' % (macro, utf8, lucide))
EOF
echo "Fonts written to $OUT"
