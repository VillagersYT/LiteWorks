#!/usr/bin/env bash
# Planche des icônes des jeux : output/icon-sheet.png (pages dans output/icon-sheet-dir/).
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
objs=$(find output/sim/src -name '*.o' ! -path '*/main.o' ! -name 'platform_sdl.o')
g++ -std=c++17 -Isrc -g -O0 -fno-exceptions -fno-rtti -fno-threadsafe-statics scripts/icon-sheet.cpp \
  $objs src/platform/platform_sdl.cpp $(sdl2-config --cflags --libs) -o output/icon-sheet
rm -rf output/icon-sheet-dir && mkdir -p output/icon-sheet-dir
./output/icon-sheet
node scripts/contact-sheet.js output/icon-sheet-dir output/icon-sheet.png >/dev/null
