#!/usr/bin/env bash
# Convertisseur : mise en forme des nombres (contrôle exact), puis parcours :
# catégories, longueur (saisie, changement d'unité, « partir de »),
# température (-40 °C = -40 °F), énergie (notation E), préfixes.
# Captures dans output/converter-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/converter-test
cd output/converter-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }
S=""; T=0
key() { for k in "$@"; do S+=" $T:$k"; T=$((T + 130)); done; }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }

# Outils (4e tuile) > Convertisseur (4e).
T=1500; key 4; T=2500; key 4; T=3700; key right right right ok; T=$((T + 1200)); shot 01-categories
key ok; T=$((T + 600)); shot 02-longueur
key 4 2 dot 1 9 5; T=$((T + 200)); shot 03-saisie
key right right; T=$((T + 400)); shot 04-unite-mile
key down down down down; key ok; T=$((T + 500)); shot 05-partir-de
key back; T=$((T + 400)); key down down; T=$((T + 400)); shot 06-temperature-choisie
key ok; T=$((T + 500)); key minus 4 0; T=$((T + 300)); shot 07-moins-40
key back; T=$((T + 400)); key right; key ok; T=$((T + 500)); key 2 5 0 0; T=$((T + 300)); shot 08-energie
key ee 3; T=$((T + 300)); shot 09-energie-E
key back; T=$((T + 400)); key down down; T=$((T + 400)); key ok; T=$((T + 500)); shot 10-prefixes
S+=" $((T + 300)):quit"
run "$S"
node ../../scripts/contact-sheet.js . planche.png >/dev/null
