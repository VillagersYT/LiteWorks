#!/usr/bin/env bash
# Réserve commune des grosses apps (core/app_arena.h) : Maths, Échecs, un
# mini-jeu et la console Python se la passent tour à tour. Rien ne doit être
# abîmé : historique de la console Maths gardé (hors réserve), partie d'échecs
# reprise depuis la sauvegarde, console Python gardée tant que personne ne
# reprend la réserve, repartie à neuf sinon. Captures dans output/arena-test/.
# LW_SIM_BIN : autre binaire du simulateur (sinon make sim + output/sim).
set -euo pipefail
cd "$(dirname "$0")/.."
SIM=../sim/liteworks
if [ -n "${LW_SIM_BIN:-}" ]; then SIM="$LW_SIM_BIN"; else make sim -j8 >/dev/null; fi
mkdir -p output/arena-test
cd output/arena-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 "$SIM" | grep -E "Capture" || true; }

k() { for a in "$@"; do S+=" $T:$a"; T=$((T + 150)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
start() { S=""; T=1500; }
end() { S+=" $T:quit"; run "$S"; }

# Accueil : 1 Minuteur, 2 Maths, 3 Python, 4 Outils, 5 Mini-jeux,
# 6 Paramètres, 7 Quitter.
maths() { k 2; w 800; k 2; w 900; }
python() { k 3; w 800; k 3; w 900; }
# Échecs : Mini-jeux > Cartes et plateau (2e sous-dossier) > 1re tuile.
chess() { k 5; w 800; k 5; w 1000; k right; w 200; k ok; w 1000; k ok; w 1000; }
# Sudoku : Mini-jeux > Réflexion (3e sous-dossier) > 3e tuile.
sudoku() { k 5; w 800; k 5; w 1000; k right right; w 200; k ok; w 1000; k right right; w 200; k ok; w 1000; }
home() { k home; w 1000; }

start
shot 00-accueil
# 1. Maths : console, deux calculs (historique + ans).
maths; k ok; w 500
k 2 div 3 plus 1 div 4 exe; w 600
k mul 6 exe; w 600; shot 01-maths-console
home
# 2. Python : un calcul ; HOME puis retour direct : la session est gardée.
python; k 2 plus 3 exe; w 600; shot 02-python
home; k 3; w 900; shot 03-python-garde  # curseur déjà sur Python : 3 ouvre
home
# 3. Échecs : nouvelle partie, e2-e4, réponse de l'ordi, pause puis HOME.
chess; shot 04-echecs-menu
k ok; w 1200; shot 05-echecs-debut
k ok up up ok; w 4000; shot 06-echecs-coup
k back; w 600; shot 07-echecs-pause
home
# 4. Mini-jeu (Sudoku) : une grille, pause, HOME.
sudoku; shot 08-sudoku-menu
k ok; w 1500; shot 09-sudoku-grille
k back; w 600; home
# 5. Python : la réserve a été reprise, session neuve (sans erreur).
python; shot 10-python-neuf
k 7 mul 6 exe; w 600; shot 11-python-calcul
home
# 6. Maths : app reconstruite, historique de la console intact.
maths; shot 12-maths-menu
k ok; w 600; shot 13-maths-historique
k mul 2 exe; w 600; shot 14-maths-ans
home
# 7. Échecs : « Continuer la partie », même position.
chess; shot 15-echecs-reprise-menu
k ok; w 1200; shot 16-echecs-reprise
k back; w 600; home
# 8. Mini-jeu puis Maths puis Échecs, sans rien entre : tout reste cohérent.
sudoku; k ok; w 1500; shot 17-sudoku-2
k back; w 600; home
maths; shot 18-maths-apres-sudoku
home
shot 19-accueil-fin
end

# Relance : historique Maths perdu (mémoire vive), partie d'échecs gardée.
start
chess; shot 20-relance-echecs-menu
k ok; w 1200; shot 21-relance-echecs
end

node ../../scripts/contact-sheet.js . planche.png >/dev/null
ls ./*.bmp | wc -l | xargs echo "captures :"
