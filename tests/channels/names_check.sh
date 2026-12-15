#!/bin/sh
# Host check of the names tried on channels heard on air: tests/channels/names_check.sh (needs .pio/libdeps/m9)
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);LIB=$ROOT/.pio/libdeps/m9/Crypto;B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
python3 "$ROOT/tools/gen/channel_names.py" --check
INC="-I$ROOT/tools/ui_preview/shim -I$ROOT/src -I$LIB"
for f in SHA256 Hash Crypto;do c++ -std=gnu++17 -O1 -w -DARDUINO=10819 -DMM_UI_PREVIEW=1 $INC -c "$LIB/$f.cpp" -o "$B/$f.o";done
c++ -std=gnu++17 -O1 -Wall -DARDUINO=10819 -DMM_UI_PREVIEW=1 $INC "$ROOT/tests/channels/names_check.cpp" "$ROOT/src/mesh/Channels.cpp" "$B"/*.o -o "$B/names"
"$B/names"
