#!/bin/sh
# Builds and runs the tests on a PC (needs g++). Usage: test/run.sh
set -e
cd "$(dirname "$0")/.."
SRC=RideToWooshHID/src
OUT="${TMPDIR:-/tmp}/ridetowoosh-tests"
g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -g \
  test/test_main.cpp "$SRC/input/buttons.cpp" "$SRC/input/ride_protocol.cpp" \
  "$SRC/output/keymap.cpp" "$SRC/update/version.cpp" "$SRC/util/utf8.cpp" -o "$OUT"
"$OUT"
