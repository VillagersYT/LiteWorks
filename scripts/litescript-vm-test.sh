#!/usr/bin/env bash
# Tests de LiteScript : compilateur (Node) puis machine virtuelle, exécutée par
# le banc d'essai scripts/lsrun.cpp (compilé ici avec les sanitizers, hors
# Makefile). Usage : bash scripts/litescript-vm-test.sh
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p output/lsrun
g++ -std=c++17 -Isrc -Wall -Wextra -O1 -g -fno-exceptions -fno-rtti -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined \
  scripts/lsrun.cpp src/script/vm.cpp src/script/console_builtins.cpp src/script/console_help.cpp src/script/display_list.cpp \
  src/core/canvas.cpp src/core/font.cpp src/core/input.cpp src/ui/backdrop.cpp src/apps/app_arena.cpp \
  $(ls src/core/wallpaper.cpp 2>/dev/null || true) \
  -o output/lsrun/lsrun
node scripts/litescript-test.js output/lsrun/lsrun
