#!/bin/sh
# Host checks of the channels heard on air and the names tried on them: tests/channels/names_check.sh (needs .pio/libdeps/m9)
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);LIB=$ROOT/.pio/libdeps/m9/Crypto;B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
python3 "$ROOT/tools/gen/channel_names.py" --check
INC="-I$ROOT/tools/ui_preview/shim -I$ROOT/src -I$ROOT/lib/MeshCore/src -isystem $LIB"
CXX="c++ -std=gnu++17 -O1 -DARDUINO=10819 -DMM_UI_PREVIEW=1 $SAN $INC"
for f in "$LIB/SHA256.cpp" "$LIB/Hash.cpp" "$LIB/Crypto.cpp" "$ROOT/lib/MeshCore/src/Utils.cpp";do $CXX -w -c "$f" -o "$B/$(basename "$f").o";done
$CXX -Wall -c "$ROOT/src/mesh/Channels.cpp" -o "$B/channels.o"
$CXX -Wall "$ROOT/tests/channels/names_check.cpp" "$B"/*.o -o "$B/names";"$B/names"
$CXX -Wall "$ROOT/tests/channels/onair_check.cpp" "$ROOT/src/mesh/OnAir.cpp" "$B"/*.o -o "$B/onair";"$B/onair"
