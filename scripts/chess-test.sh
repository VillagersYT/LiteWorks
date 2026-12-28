#!/usr/bin/env bash
# Banc d'essai du moteur d'échecs (src/games/chess.*) sur le PC, avec ASan +
# UBSan : perft, règles, notation, parties bot contre bot.
# Compte rendu complet : output/chess-test.txt
set -uo pipefail
cd "$(dirname "$0")/.."
mkdir -p output
g++ -std=c++17 -Isrc -Wall -Wextra -g -O2 -fno-exceptions -fno-rtti \
  -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  src/games/chess.cpp scripts/chess-test.cpp -o output/chess-test || exit 1
./output/chess-test > output/chess-test.txt 2>&1
status=$?
grep -E "ÉCHEC|runtime error|AddressSanitizer" output/chess-test.txt | head -40
cat output/chess-test.txt | tail -n 30
exit $status
