#!/bin/sh
# How a command line matches the table of core/Commands.h (executeCommand in core/App.cpp).
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd);B=$(mktemp -d);trap 'rm -rf "$B"' EXIT
c++ -std=gnu++17 -O1 $SAN -Wall -Wextra -DMM_UI_PREVIEW=1 -I"$ROOT/tools/ui_preview/shim" -I"$ROOT/src" "$ROOT/tests/core/commands_check.cpp" -o "$B/commands";"$B/commands"
