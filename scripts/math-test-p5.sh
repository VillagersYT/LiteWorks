#!/usr/bin/env bash
# Banc d'essai de la console de commandes et de la phase 5 des maths sur le
# PC, avec ASan + UBSan. Compte rendu complet : output/math-test-p5.txt
set -uo pipefail
cd "$(dirname "$0")/.."
mkdir -p output
g++ -std=c++17 -Isrc -Wall -Wextra -g -O1 -fno-exceptions -fno-rtti \
  -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  src/math/*.cpp scripts/math-test-p5.cpp -o output/math-test-p5 || exit 1
./output/math-test-p5 > output/math-test-p5.txt 2>&1
status=$?
grep -E "ÉCHEC|runtime error|AddressSanitizer|texte trop long" output/math-test-p5.txt | head -60
tail -n 3 output/math-test-p5.txt
exit $status
