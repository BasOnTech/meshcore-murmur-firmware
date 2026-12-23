#!/bin/sh
# Builds the companion check's host program: tests/companion/build.sh OUT
# The real src/mesh/MeshRadio.cpp (with Companion.inc), the vendored MeshCore core and the modules it calls, on this
# computer: tests/companion/shim stands in for the transceiver and ESP-IDF, host.cpp for the hardware, the screen and
# the server roles. SAN: the sanitizers of tests/run.sh. Needs .pio/libdeps/m9 (pio run -e m9 or pio pkg install).
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
LIB=$ROOT/.pio/libdeps/m9
OUT=${1:?OUT}
DEF="-DARDUINO=10819 -DMM_UI_PREVIEW=1 -DMAX_CONTACTS=192 -DMAX_GROUP_CHANNELS=8 -DENV_INCLUDE_GPS=1 -DFILESYSTEM=PreviewLittleFs \
 -DARDUINOJSON_ENABLE_PROGMEM=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 \
 -DARDUINOJSON_ENABLE_STD_STRING=0 -DARDUINOJSON_ENABLE_STD_STREAM=0 $SAN"
INC="-I$ROOT/tests/companion/shim -I$ROOT/tools/ui_preview/shim -I$ROOT/src -isystem $LIB/ArduinoJson/src -I$ROOT/lib/MeshCore/src \
 -I$ROOT/lib/MeshCore/src/ed25519 -isystem $LIB/Crypto -I$ROOT/lib/CayenneLPP/src"
export CPATH="$LIB/Adafruit GFX Library/src:$LIB/U8g2_for_Adafruit_GFX/src" # Hardware.h draws: folders with spaces
B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
cxx(){ c++ -std=gnu++17 -O1 -w $DEF $INC -include LittleFS.h -c "$1" -o "$B/$(echo "$1" | tr '/ ' '__').o"; }
for f in src/mesh/MeshRadio.cpp src/mesh/History.cpp src/mesh/HistoryStorage.cpp src/mesh/HistoryReply.cpp src/mesh/Channels.cpp \
 src/mesh/Regions.cpp src/mesh/OnAir.cpp src/mesh/Blocklist.cpp src/mesh/Aliases.cpp src/mesh/ChatSound.cpp src/mesh/PacketLog.cpp \
 src/mesh/ChannelPolicy.cpp src/mesh/Airtime.cpp src/ui/Notifications.cpp src/core/Clock.cpp src/i18n/I18n.cpp \
 tests/companion/host.cpp; do cxx "$ROOT/$f"; done
for f in Dispatcher Identity Mesh Packet Utils helpers/BaseChatMesh helpers/StaticPoolPacketManager helpers/TransportKeyStore \
 helpers/AdvertDataHelpers helpers/TxtDataHelpers;do cxx "$ROOT/lib/MeshCore/src/$f.cpp";done
for f in AES128 AESCommon BlockCipher SHA256 SHA512 Hash Crypto;do cxx "$LIB/Crypto/$f.cpp";done
# The drawing library the board object carries (as tools/ui_preview/build.sh).
cc -O1 -w $SAN -c "$LIB/U8g2_for_Adafruit_GFX/src/u8g2_fonts.c" -o "$B/fonts.o"
cxx "$LIB/Adafruit GFX Library/src/Adafruit_GFX.cpp"
cxx "$LIB/U8g2_for_Adafruit_GFX/src/U8g2_for_Adafruit_GFX.cpp"
# The reference ed25519 code shifts negative numbers left (arithmetic on every compiler, undefined in C): vendored
# as upstream has it, so only that check is off for it.
NOSHIFT=;[ -n "$SAN" ] && NOSHIFT=-fno-sanitize=shift-base
for f in "$ROOT"/lib/MeshCore/src/ed25519/*.c;do cc -O1 -w $SAN $NOSHIFT -c "$f" -o "$B/ed-$(basename "$f").o";done
c++ "$B"/*.o $SAN -o "$OUT"
