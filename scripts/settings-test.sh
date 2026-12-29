#!/usr/bin/env bash
# Paramètres et règles de l'accueil : accueil par défaut (Maths en tête),
# Paramètres > Extensions (Temps désactivé puis réactivé), app Temps (menu
# Minuteur / Chronomètre), tuile Quitter. Captures dans output/settings-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/settings-test
cd output/settings-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
S=""; T=0
k() { for x in "$@"; do S+=" $T:$x"; T=$((T + 130)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
tile() { k "$1"; w 900; k "$1"; w 900; }

# Accueil : Maths, Temps, Python, Outils, Mini-jeux, Paramètres, Quitter.
T=1500; shot 01-accueil
# Paramètres (6e tuile) : Extensions et dossiers, Temps désactivé puis réactivé.
tile 6; shot 02-parametres
k down; w 100; k ok; w 600; shot 03-extensions
k down; w 200; k ok; w 400; shot 04-temps-desactive
k ok; w 400; shot 05-temps-reactive
k back; w 400
k back; w 900; shot 06-home
# App Temps : menu Minuteur / Chronomètre.
tile 2; w 600; shot 07-temps-menu
k back; w 400; w 500
# Tuile Quitter (7e) : confirmation ; HOME annule, puis Quitter.
tile 7; w 300; shot 08-quitter
k home; w 500; shot 09-home-annule
tile 7; w 300; k right; w 300; shot 10-quitter-choix
k ok; w 1200
S+=" $T:quit"
LW_SCRIPT="$S" timeout 400 ../sim/liteworks | grep -E "Capture" || true
