#!/bin/sh
# Contrast of every screen theme (src/ui/themes/).
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
c++ -std=gnu++20 $SAN -Wall -Wextra -I"$ROOT/src" "$ROOT/tests/ui/theme_check.cpp" -o "$B/theme";"$B/theme"
