#!/usr/bin/env bash
# Compilateur LiteScript C++ (src/script/compiler.cpp) contre le compilateur
# JS : bytecode identique, mêmes erreurs. Usage : bash scripts/lsc-compare-test.sh
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p output/lsc
g++ -std=c++17 -Isrc -Wall -Wextra -O1 -g -fno-exceptions -fno-rtti -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined scripts/lscpp.cpp src/script/compiler.cpp -o output/lsc/lscpp
node scripts/lsc-compare-test.js output/lsc/lscpp
