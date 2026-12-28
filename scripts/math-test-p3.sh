#!/usr/bin/env bash
# Banc d'essai de la phase 3 des maths (arithmétique, complexes, matrices) sur
# le PC, avec ASan + UBSan. Compte rendu complet : output/math-test-p3.txt
set -uo pipefail
cd "$(dirname "$0")/.."
mkdir -p output
g++ -std=c++17 -Isrc -Wall -Wextra -g -O1 -fno-exceptions -fno-rtti \
  -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  src/math/*.cpp scripts/math-test-p3.cpp -o output/math-test-p3 || exit 1
./output/math-test-p3 > output/math-test-p3.txt 2>&1
status=$?
grep -E "ÉCHEC|runtime error|AddressSanitizer|texte trop long" output/math-test-p3.txt | head -40
tail -n 3 output/math-test-p3.txt
exit $status
