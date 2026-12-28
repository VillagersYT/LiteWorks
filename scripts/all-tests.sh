#!/usr/bin/env bash
# Lance tous les scénarios du simulateur et fait une planche par scénario
# (output/<scénario>/planche.png).
set -uo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null || exit 1
echo "== chess-test (moteur d'échecs)"
bash scripts/chess-test.sh | tail -n 3
echo "== wallpaper-test (fonds d'écran BC1 : décodeur C = JS)"
bash scripts/wallpaper-test.sh | tail -n 3
for t in capture-demo save-test folders-test firstrun-test notes-test flashcards-test converter-test screensaver-test power-test time-test settings-test features-test utilities-test plugins-test battery-test maths-test games-test minigames-test minigames2-test arena-test; do
  echo "== $t"
  bash "scripts/$t.sh" | tail -n 3
  dir="output/$t"
  [ "$t" = capture-demo ] && dir=output/shots
  ls "$dir"/*.bmp >/dev/null 2>&1 && node scripts/contact-sheet.js "$dir" "$dir/planche.png" >/dev/null
done
