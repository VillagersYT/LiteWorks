#!/usr/bin/env bash
# Dossiers de l'accueil : dossier Mini-jeux par défaut, Paramètres >
# Extensions et dossiers (déplacer Maths dans Mini-jeux, créer et nommer un
# dossier « Outils », le déplacer), accueil et dossier, relance (sauvegarde).
# Captures dans output/folders-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/folders-test
cd output/folders-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Accueil : Minuteur, Maths, Python, Outils, Mini-jeux, Paramètres, Quitter.
S="1500:shot:01-accueil.bmp 1600:5 2600:5 3400:shot:02-mini-jeux.bmp 3500:back"
# Paramètres (6) > Extensions et dossiers.
S+=" 4200:6 5200:6 5800:down 5900:ok 6600:shot:03-organiseur.bmp"
# Maths (3e ligne) : EXE, ↓ passe sous Python, ↓ entre dans Outils, ↓ passe sous Bloc-notes, OK pose.
S+=" 6700:down 6800:down 7300:exe 7550:down 7700:down 7850:down 7950:shot:04-maths-deplace.bmp 8050:ok"
# Nouveau dossier (dernière ligne) : nom « Perso ».
S+=" 8200:up 8300:up 8400:up 8500:up 8600:up 8700:up 8800:up 8950:up 9100:shot:05-nouveau.bmp 9200:ok"
S+=" 9600:lparen 9700:comma 9800:4 9900:5 10000:9 10400:shot:06-nom.bmp 10500:ok 11000:shot:07-perso.bmp"
# Perso : EXE, ↑ entre dans Mini-jeux (juste avant), ← en ressort, OK.
S+=" 11100:exe 11400:up 11800:shot:08-perso-dans.bmp 11900:left 12300:shot:09-perso-sorti.bmp 12400:ok"
# Chronomètre dans Perso : ligne 1, EXE, ↓↓↓… jusqu'au dossier.
S+=" 12600:up 12700:up 12800:up 12900:up 13000:up 13100:up 13200:up 13300:up"
S+=" 13700:shot:10-avant-chrono.bmp"
S+=" 14000:back 14600:back 15400:shot:11-accueil-apres.bmp 15500:quit"
run "$S"

# Relance : l'organisation est conservée.
# (Maths est maintenant dans Outils : Outils 3e tuile, Mini-jeux 4e.)
S="1500:shot:12-relance-accueil.bmp 1600:4 2600:4 3400:shot:13-relance-mini-jeux.bmp 3500:back 4300:3 5300:3 6100:shot:14-relance-outils.bmp 6200:quit"
run "$S"
node ../../scripts/contact-sheet.js . planche.png >/dev/null
