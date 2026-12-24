#!/bin/sh
# The order of the radar's list: steady under noisy readings, held while a signal is being picked.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
c++ -std=gnu++17 -O1 $SAN -Wall -Wextra -DARDUINO=10819 -DMM_UI_PREVIEW=1 -DARDUINOJSON_ENABLE_PROGMEM=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -I"$ROOT/tools/ui_preview/shim" -I"$ROOT/src" -isystem "$ROOT/.pio/libdeps/m9/ArduinoJson/src" "$ROOT/tests/radar/order_check.cpp" "$ROOT/src/apps/RadarModel.cpp" -o "$B/order"
"$B/order"
