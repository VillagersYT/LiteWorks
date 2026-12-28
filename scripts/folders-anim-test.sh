#!/usr/bin/env bash
# Animations des dossiers : cadre de sélection qui glisse, zoom à l'ouverture
# d'un sous-dossier et d'un jeu, puis au retour. Captures en pleine
# transition dans output/folders-anim-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
OUT=output/folders-anim-test
mkdir -p "$OUT" && cd "$OUT" && rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
# Accueil : Chrono, Minuteur, Compte, Maths, Python, Bloc-notes, Mini-jeux (7e tuile).
S="1500:5 2500:5 3300:shot:01-mini-jeux.bmp"
S+=" 3400:right 3480:shot:02-glisse.bmp 3800:shot:03-glisse-fin.bmp"
S+=" 3900:ok 4030:shot:04-zoom-sous-dossier.bmp 4200:shot:05-zoom-fin.bmp 4800:shot:06-sous-dossier.bmp"
S+=" 4900:ok 5030:shot:07-zoom-jeu.bmp 5250:shot:08-voile.bmp 5900:shot:09-jeu.bmp"
S+=" 6000:back 6100:shot:10-retour-voile.bmp 6300:shot:11-retour-zoom.bmp 6900:shot:12-retour-grille.bmp"
S+=" 7000:back 7200:shot:13-retour-dossier.bmp 7800:quit"
LW_SCRIPT="$S" timeout 100 ../sim/liteworks | grep -c Capture
node ../../scripts/contact-sheet.js . planche.png
