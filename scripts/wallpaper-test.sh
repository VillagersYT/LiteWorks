#!/usr/bin/env bash
# Décodeur BC1 des fonds d'écran : C (src/core/wallpaper.cpp) = JS
# (web/js/lib/image565.js) au bit près, entier / ligne par ligne / par
# rectangles / pixel par pixel. Usage : bash scripts/wallpaper-test.sh
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=output/wallpaper-test
mkdir -p "$OUT"
g++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -Isrc \
  scripts/wallpaper-test.cpp src/core/wallpaper.cpp src/core/canvas.cpp src/core/font.cpp -o "$OUT/wallpaper-test"
node scripts/wallpaper-test.js "$OUT/wallpaper-test" "$OUT"
