#!/usr/bin/env bash
# Host-side checks; hardware APIs are simulated, not a real CAN or LCD test.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cxx="${CXX:-g++}"
"$cxx" -std=gnu++17 -fsyntax-only -DLV_CONF_INCLUDE_SIMPLE -Itests_host -Iinclude -Ilib/NMEA2000/src -Ilib/lvgl src/main.cpp src/n2k_twai.cpp
echo "PASS: application syntax with actual LVGL/NMEA2000 headers (hardware stubs)"
"$cxx" -std=gnu++17 -O0 -Itests_host -Ilib/NMEA2000/src -include tests_host/Arduino.h tests_host/test_twai.cpp src/n2k_twai.cpp lib/NMEA2000/src/*.cpp -o "$tmp/test_twai"
"$tmp/test_twai"
"$cxx" -std=gnu++17 -O0 -Itests_host -Ilib/NMEA2000/src -Isrc -include tests_host/Arduino.h tests_host/test_track.cpp src/track_waypoint.cpp lib/NMEA2000/src/*.cpp -o "$tmp/test_track"
"$tmp/test_track"
"$cxx" -std=gnu++17 -O2 -Isrc tests_host/test_wind_data.cpp -o "$tmp/test_wind_data"
"$tmp/test_wind_data"
