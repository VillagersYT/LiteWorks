#!/usr/bin/env bash
# Console Python : compilateur C++ en mode console + machine virtuelle,
# entrées enchaînées dans une session (avec les sanitizers).
# Usage : bash scripts/python-console-test.sh
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p output/python-console
g++ -std=c++17 -Isrc -Wall -Wextra -O1 -g -fno-exceptions -fno-rtti -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined \
  scripts/python-console-test.cpp src/script/repl.cpp src/script/compiler.cpp src/script/vm.cpp \
  src/script/console_builtins.cpp src/script/console_help.cpp src/script/display_list.cpp \
  src/core/canvas.cpp src/core/font.cpp src/core/input.cpp src/ui/backdrop.cpp src/apps/app_arena.cpp \
  $(ls src/core/wallpaper.cpp 2>/dev/null || true) \
  -o output/python-console/test
output/python-console/test
