#!/bin/sh
# The radio area and flood region a board starts with, from what NVS holds (Config::load in core/Config.cpp).
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
c++ -std=gnu++17 -O1 $SAN -Wall -Wextra -DMM_UI_PREVIEW=1 -I"$ROOT/tests/core/stub" -I"$ROOT/tools/ui_preview/shim" -I"$ROOT/src" -isystem "$ROOT/.pio/libdeps/m9/ArduinoJson/src" "$ROOT/tests/core/config_check.cpp" -o "$B/config"
for c in new elecrow eu typed;do "$B/config" $c;done
echo "PASS config: area and region at the first start"
