#!/bin/sh
# Host check of the pieces of chess records: tests/chess/sync_check.sh (needs .pio/libdeps/m9: pio run -e m9 first)
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);LIB=$ROOT/.pio/libdeps/m9;ED=$ROOT/lib/MeshCore/src/ed25519;B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
SRC=${SRC:-$ROOT/src/games/chess/ChessSync.cpp} # another version of the receiver, to see the check fail on it
SAN=${SAN--g -fsanitize=address,undefined -fno-sanitize-recover=all}
DEF="-DARDUINO=10819 -DMM_UI_PREVIEW=1 -DARDUINOJSON_ENABLE_PROGMEM=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_STD_STRING=0 -DARDUINOJSON_ENABLE_STD_STREAM=0"
for f in "$ED"/*.c;do cc -c -O2 -w -DED25519_NO_SEED "$f" -o "$B/$(basename "$f" .c).o";done
for f in SHA256 Hash Crypto;do c++ -std=gnu++17 -O1 -w -DMM_HOST_CHECK -I"$ROOT/tools/ui_preview/shim" -c "$LIB/Crypto/$f.cpp" -o "$B/crypto-$f.o";done
c++ -std=gnu++17 -O1 -w $SAN $DEF -I"$ROOT/tools/ui_preview/shim" -I"$ROOT/src" -I"$ED" -isystem "$LIB/Crypto" -isystem "$LIB/ArduinoJson/src" \
 "$SRC" "$ROOT/src/games/chess/ChessRating.cpp" "$ROOT/tests/chess/sync_check.cpp" "$B"/*.o -o "$B/sync"
ASAN_OPTIONS=detect_leaks=0 "$B/sync" # Linux: the radio placeholder of the preview shim drops its Module
