#!/usr/bin/env bash
# Banc d'essai du moteur de calcul (src/math/) sur le PC, avec ASan + UBSan.
# Compte rendu complet : output/math-test.txt
set -uo pipefail
cd "$(dirname "$0")/.."
mkdir -p output
g++ -std=c++17 -Isrc -Wall -Wextra -g -O1 -fno-exceptions -fno-rtti \
  -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  src/math/*.cpp scripts/math-test.cpp -o output/math-test || exit 1
./output/math-test > output/math-test.txt 2>&1
status=$?
grep -E "ÉCHEC|runtime error|AddressSanitizer|texte trop long" output/math-test.txt | head -40
tail -n 4 output/math-test.txt
exit $status
