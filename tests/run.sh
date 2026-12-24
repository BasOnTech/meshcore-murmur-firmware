#!/bin/sh
# Every check that runs on this computer alone: tests/run.sh (needs .pio/libdeps/m9: pio run -e m9 first).
# tests/web/*_check.cjs need data from a board (a history dump, .mmmap files) and the tools/hw/ checks need the boards.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd);B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
# Every check runs under the address and undefined-behaviour sanitizers: a bad read or overflow fails it. SAN= turns them off.
export SAN="${SAN--g -fsanitize=address,undefined -fno-sanitize-recover=all}"
export ASAN_OPTIONS="${ASAN_OPTIONS-detect_leaks=0}" # the preview's modules live as long as the program, as on the board
sh "$ROOT/tests/chess/rules_check.sh"
sh "$ROOT/tests/radio/area_check.sh"
sh "$ROOT/tests/core/commands_check.sh"
sh "$ROOT/tests/core/config_check.sh"
sh "$ROOT/tests/channels/names_check.sh"
sh "$ROOT/tests/ui/theme_check.sh"
sh "$ROOT/tests/radar/order_check.sh"
python3 "$ROOT/tests/time/zone_check.py"
python3 "$ROOT/tests/shared/text_check.py" # needs node
sh "$ROOT/tests/chess/rating_check.sh"
sh "$ROOT/tests/chess/sync_check.sh"
# The screens of both boards, with the checks in their scenarios; the list of screens is shown only when one fails.
for board in m9 heltec;do
 KEEP="$B/$board" sh "$ROOT/tools/ui_preview/build.sh" $board "$B/preview-$board" en >"$B/log"||{ tail -n 20 "$B/log";echo "FAIL the $board screens";exit 1; }
 echo "PASS the $board screens"
done
python3 "$ROOT/tests/duel_check.py" "$B/m9" --games 4
python3 "$ROOT/tests/dice_check.py" "$B/m9"
python3 "$ROOT/tests/companion_check.py" # builds the real MeshRadio and MeshCore core (tests/companion)
echo "PASS all host checks"
