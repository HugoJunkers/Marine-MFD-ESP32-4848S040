#!/usr/bin/env bash
# Real LVGL headless layout test, using the supplied font data and LVGL config.
# No display/controller hardware required. Compiles LVGL in a temporary directory.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
export CC="${CC:-gcc}"
flags=(-std=gnu11 -O0 -DLV_CONF_INCLUDE_SIMPLE -I"$PWD/include" -I"$PWD/tests_host/lvgl_stub" -I"$PWD/lib/lvgl" -ffunction-sections -fdata-sections)
export SRC_ROOT="$PWD" OBJ_PATH="$tmp"
printf '%s\n' "${flags[@]}" > "$tmp/flags"
compile() {
    mapfile -t args < "$OBJ_PATH/flags"
    local f="$1"; local out="${f//\//_}"
    "$CC" "${args[@]}" -c "$f" -o "$OBJ_PATH/$out.o"
}
export -f compile
{ find lib/lvgl/src -name '*.c'; printf '%s\n' src/montserrat_{18,36,48,72,120,240_bold_numeric}.c src/aux_numeric_font.c; } |
    xargs -P 4 -I {} bash -c 'compile "$1"' _ {}
"${CXX:-g++}" -std=gnu++17 -O0 -DLV_CONF_INCLUDE_SIMPLE -Iinclude -Itests_host/lvgl_stub -Ilib/lvgl -Ilib/NMEA2000/src -Isrc tests_host/test_track_display.cpp src/track_display.cpp "$tmp"/*.o -Wl,--gc-sections -lm -o "$tmp/display"
"$tmp/display"
"${CXX:-g++}" -std=gnu++17 -O0 -DLV_CONF_INCLUDE_SIMPLE -Iinclude -Itests_host/lvgl_stub -Ilib/lvgl -Isrc tests_host/test_wind_rose.cpp src/wind_rose.cpp "$tmp"/*.o -Wl,--gc-sections -lm -o "$tmp/wind"
"$tmp/wind"
"${CXX:-g++}" -std=gnu++17 -O0 -DLV_CONF_INCLUDE_SIMPLE -Iinclude -Itests_host/lvgl_stub -Ilib/lvgl -Isrc tests_host/test_combined_wind.cpp src/combined_wind.cpp src/aux_tiles.cpp src/wind_rose.cpp "$tmp"/*.o -Wl,--gc-sections -lm -o "$tmp/combined"
if [[ -n "${WIND_PREVIEW_DIR:-}" ]]; then
    mkdir -p "$WIND_PREVIEW_DIR"
    "$tmp/combined" "$WIND_PREVIEW_DIR/app.ppm" "$WIND_PREVIEW_DIR/true.ppm" "$WIND_PREVIEW_DIR/na.ppm"
else
    "$tmp/combined"
fi

# Actual application pages and PGN parser, with a copy-semantics snapshot queue.
"${CXX:-g++}" -std=gnu++17 -O0 -ffunction-sections -fdata-sections -DHOST_SNAPSHOT_QUEUE -DLV_CONF_INCLUDE_SIMPLE -Iinclude -Itests_host -Ilib/lvgl -Ilib/NMEA2000/src -Isrc -include tests_host/Arduino.h tests_host/test_heading_views.cpp src/{combined_wind,aux_tiles,wind_rose,n2k_twai,track_waypoint,track_display}.cpp lib/NMEA2000/src/*.cpp "$tmp"/*.o -Wl,--gc-sections -lm -o "$tmp/heading_views"
if [[ -n "${WIND_PREVIEW_DIR:-}" ]]; then
    "$tmp/heading_views" "$WIND_PREVIEW_DIR"
else
    "$tmp/heading_views"
fi
