#!/usr/bin/env bash
# Dossiers de l'accueil : dossier Mini-jeux par défaut, Paramètres >
# Extensions et dossiers (déplacer Maths dans Outils, créer et nommer un
# dossier « Perso », le déplacer dans Mini-jeux puis le ressortir), accueil
# après, relance (sauvegarde). Captures dans output/folders-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/folders-test
cd output/folders-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
S=""; T=0
key() { for x in "$@"; do S+=" $T:$x"; T=$((T + 140)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }

# Accueil : Maths, Temps, Python, Outils, Mini-jeux, Paramètres, Quitter.
T=1500; shot 01-accueil
key 5; w 900; key 5; w 900; shot 02-mini-jeux
key back; w 700
key 6; w 900; key 6; w 900
key down; w 150; key ok; w 800; shot 03-organiseur
# Maths (1re ligne) : EXE, ↓↓↓ entre dans Outils (devant Bloc-notes), OK pose.
key exe; w 300; key down; w 150; key down; w 150; key down; w 200
shot 04-maths-deplace
key ok; w 700
# Réouverture de l'organiseur : curseur sur Temps (1re ligne) ; ↑ = « Nouveau dossier ».
key back; w 500; key ok; w 800; key up; w 200; shot 05-nouveau
key ok; w 400
key lparen comma 4 5 9; w 400; shot 06-nom
key ok; w 700; shot 07-perso
# Perso : EXE, ↑ entre dans Mini-jeux (juste avant), ← en ressort, OK.
key exe; w 300; key up; w 500; shot 08-perso-dans
key left; w 400; shot 09-perso-sorti
key ok; w 700
key back; w 500; key back; w 800; shot 10-accueil-apres
S+=" $T:quit"
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }
run "$S"

# Relance : l'organisation est conservée.
# (Maths est dans Outils : accueil = Temps, Python, Outils, Mini-jeux, Paramètres, Quitter ;
#  Outils = 3e tuile, Paramètres = 5e.)
S=""; T=1500; shot 11-relance-accueil
key 3; w 900; key 3; w 900; shot 12-relance-outils
key back; w 700
key 5; w 900; key 5; w 900
key down; w 150; key ok; w 800; shot 13-relance-organiseur
S+=" $T:quit"
run "$S"
node ../../scripts/contact-sheet.js . planche.png >/dev/null
