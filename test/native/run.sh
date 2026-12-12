#!/bin/sh
# Builds and runs the unit tests for the portable timing logic on a PC.
# Needs g++ and git. Fetches ArduinoJson (header-only) on first run.
set -e
cd "$(dirname "$0")/../.."
DEPS=.pio/native-deps
if [ ! -f "$DEPS/ArduinoJson/src/ArduinoJson.h" ]; then
  mkdir -p "$DEPS"
  git clone -q --depth 1 --branch v7.4.2 https://github.com/bblanchon/ArduinoJson "$DEPS/ArduinoJson"
fi
mkdir -p .pio/native
g++ -std=c++17 -Wall -Wextra -Wno-maybe-uninitialized -O1 -g -fsanitize=address,undefined \
  -I lib/core -isystem "$DEPS/ArduinoJson/src" \
  test/native/test_core.cpp lib/core/Brain.cpp -o .pio/native/test_core
./.pio/native/test_core
