#!/usr/bin/env bash
# Utilitaires : app Temps (minuteur et chronomètre), accueil par défaut
# (Maths en tête, Temps juste après), minuteur en fond, Paramètres >
# Extensions. Captures dans output/utilities-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/utilities-test
cd output/utilities-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }
S=""; T=0
k() { for x in "$@"; do S+=" $T:$x"; T=$((T + 130)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
# Tuile n de l'accueil (1er appui : glisse, 2e : ouvre).
tile() { k "$1"; w 900; k "$1"; w 900; }

# Accueil : Maths, Temps, Python, Outils, Mini-jeux, Paramètres, Quitter.
T=1500; shot 01-accueil
# App Temps : menu Minuteur / Chronomètre.
tile 2; shot 02-menu
# Minuteur : 00:00:03, lancé, retour au menu ; la fin s'affiche partout.
k ok; w 800; shot 03-minuteur-reglage
k 0 0 0 0 0 3; w 100; k ok; w 900; shot 04-minuteur-lance
k back; w 2400; shot 05-minuteur-termine
k ok; w 400
# Chronomètre : départ, deux tours, pause, retour au menu.
k down; w 150; k ok; w 800; shot 06-chrono
k ok; w 600; k right; w 300; k right; w 300; shot 07-chrono-tours
k ok; w 200; shot 08-chrono-pause
k back; w 400; k back; w 900
# Paramètres > Extensions et dossiers : Temps (2e ligne) désactivée puis réactivée.
tile 6; shot 09-parametres
k down; w 100; k ok; w 600; shot 10-extensions
k down; w 200; k ok; w 400; shot 11-temps-desactive
k ok; w 400; shot 12-temps-reactive
k back; w 400; k back; w 900; shot 13-accueil
S+=" $T:quit"
run "$S"

# Relance : Temps toujours là ; menu et chronomètre accessibles.
S=""; T=1500; shot 14-relance-accueil
tile 2; shot 15-relance-menu
k down; w 150; k ok; w 800; shot 16-relance-chrono
S+=" $T:quit"
run "$S"
