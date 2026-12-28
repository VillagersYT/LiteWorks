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

# Toutes les extensions activées (LW_EXTENSIONS=31 LW_FLAT_HOME=1) : Horloge, Snake,
# Chronomètre, Minuteur, Compte à rebours, Paramètres, Quitter. Heure simulée : 10:09:30.
S="1500:shot:01-accueil.bmp"
S+=" 1600:ok 2600:shot:02-horloge.bmp 2700:back"
# Paramètres (touche 6 deux fois) > Affichage de l'heure : styles et police avec aperçu.
S+=" 3300:6 4300:6 5100:shot:03-parametres.bmp"
for i in $(seq 0 11); do S+=" $((5200 + i * 100)):down"; done
S+=" 6400:ok 6900:shot:04-affichage.bmp"
S+=" 7000:right 7500:shot:05-analogique.bmp 7600:right 8100:shot:06-lettres.bmp"
S+=" 8200:right 8300:down 8400:right 8800:shot:07-police-lisse.bmp 8900:back 9100:back"
# Snake (touche 2 deux fois) : menu, compte à rebours, partie, mort contre le mur, fin.
S+=" 9700:2 10900:2 11700:shot:08-snake-menu.bmp 11800:ok 12400:shot:09-snake-decompte.bmp"
S+=" 13500:down 14050:shot:10-snake-jeu.bmp 14800:shot:11-snake-mort.bmp 15800:shot:12-snake-fin.bmp"
S+=" 15900:back 16000:back"
# Paramètres > Thèmes : liste, éditeur, couleur, flou.
S+=" 16600:6 17800:6 18500:ok 19300:shot:13-themes.bmp 19400:right 20100:shot:14-editeur.bmp"
S+=" 20200:down 20300:down 20400:ok 20500:right 20600:right 20700:right 21100:shot:15-couleur.bmp"
S+=" 21200:back 21300:down 21400:down 21500:down 21600:right 21700:right 21800:right 22300:shot:16-flou.bmp"
S+=" 22400:back 22500:back 22800:back"
# Tuile Quitter : confirmation, puis sortie.
S+=" 23400:right 23500:ok 24000:shot:17-quitter.bmp 24100:right 24400:shot:18-quitter-choix.bmp"
S+=" 24500:ok 25500:shot:19-ne-doit-pas-exister.bmp 25600:quit"

SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_SCRIPT="$S" timeout 400 ../sim/liteworks
