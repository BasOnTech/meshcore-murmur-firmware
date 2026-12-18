#!/bin/sh
# Host check of the radio areas and presets: tests/radio/area_check.sh
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);B=$(mktemp -d)
c++ -std=gnu++17 -O1 $SAN -Wall -Wextra -DMM_UI_PREVIEW=1 -I"$ROOT/tools/ui_preview/shim" -I"$ROOT/src" "$ROOT/tests/radio/area_check.cpp" -o "$B/area"
"$B/area";rc=$?;rm -rf "$B";exit $rc
