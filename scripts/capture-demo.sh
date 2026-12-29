#!/usr/bin/env bash
# Lance le simulateur sans fenêtre, joue un parcours scripté et enregistre des
# captures dans output/shots/. Usage : bash scripts/capture-demo.sh
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8
mkdir -p output/shots
cd output/shots
rm -f ./*.bmp ./*.png storage.bin
export LW_STORAGE=storage.bin LW_EXTENSIONS=31 LW_FLAT_HOME=1

# Extensions activées (LW_EXTENSIONS=31 LW_FLAT_HOME=1) : Maths, Temps, Snake,
# Échecs, Puissance 4, Paramètres, Quitter.
S="1500:shot:01-accueil.bmp"
# App Temps (touche 2 deux fois) > menu, Minuteur, retour à l'accueil.
S+=" 1600:2 2500:2 3300:shot:02-temps-menu.bmp 3400:ok 4200:shot:03-minuteur.bmp 4300:back 4450:back"
# Paramètres (touche 6 deux fois) > Thèmes : liste, éditeur, couleur, flou.
S+=" 5000:6 6000:6 6800:shot:04-parametres.bmp 6900:ok 7600:shot:05-themes.bmp"
S+=" 7700:right 8400:shot:06-editeur.bmp"
S+=" 8500:down 8600:down 8700:ok 8800:right 8900:right 9000:right 9400:shot:07-couleur.bmp"
S+=" 9500:back 9600:down 9700:down 9800:down 9900:right 10000:right 10050:right 10450:shot:08-flou.bmp"
S+=" 10550:back 10650:back 11000:back"
# Snake (touche 3 deux fois) : menu, compte à rebours, partie, mort contre le mur, fin.
S+=" 11500:3 12700:3 13500:shot:09-snake-menu.bmp 13600:ok 14200:shot:10-snake-decompte.bmp"
S+=" 15300:down 15850:shot:11-snake-jeu.bmp 16600:shot:12-snake-mort.bmp 17600:shot:13-snake-fin.bmp"
S+=" 17700:back 17800:back"
# Tuile Quitter (4 à droite depuis Snake) : confirmation, puis sortie.
S+=" 18500:right 18600:right 18700:right 18800:right 18950:ok 19450:shot:14-quitter.bmp"
S+=" 19550:right 19850:shot:15-quitter-choix.bmp 19950:ok 20950:shot:16-ne-doit-pas-exister.bmp 21000:quit"

SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_SCRIPT="$S" timeout 400 ../sim/liteworks
