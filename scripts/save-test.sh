#!/usr/bin/env bash
# Teste la sauvegarde dans le simulateur : 1re session sur un espace de
# fichiers vierge (sauvegarde active d'office, réglages modifiés, sortie par
# la tuile Quitter), 2e session qui doit retrouver ces réglages.
# Captures dans output/save-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/save-test
cd output/save-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin LW_EXTENSIONS=31 LW_FLAT_HOME=1

# Session 1. Paramètres (5 à droite) > « Nom des apps » (4 fois bas) éteint.
S="1000:right 1100:right 1200:right 1300:right 1400:right 1500:ok"
for i in $(seq 0 3); do S+=" $((2100 + i * 100)):down"; done
S+=" 2500:ok 3100:shot:1-parametres.bmp"
# Remonter à Thèmes (4 fois haut) et l'ouvrir : Océan (2 fois haut depuis Nuit).
for i in $(seq 0 3); do S+=" $((3200 + i * 100)):up"; done
S+=" 3600:ok"
S+=" 6000:ok 6800:up 6900:up 7200:ok 7800:back 8100:back 9000:back"
# Snake (3 à gauche depuis Paramètres) : vitesse Rapide. Puis tuile Quitter (5 à droite).
S+=" 9600:left 9700:left 9800:left 10000:ok 10700:down 10800:right 11000:back"
S+=" 11600:right 11700:right 11800:right 11900:right 12000:right 12100:ok 12600:right 12700:ok 13300:quit"
LW_SCRIPT="$S" timeout 400 ../sim/liteworks
echo "Session 1 terminée, $(stat -c %s storage.bin) octets d'espace de fichiers"

# Session 2 : accueil (thème Océan, noms des apps masqués ?), Snake (vitesse Rapide ?),
# Temps (minuteur accessible ?).
S="1500:shot:2-accueil-relance.bmp 1600:right 1700:right 1800:ok 2500:shot:3-snake-relance.bmp"
S+=" 2600:back 3200:left 3300:ok 4100:ok 4900:shot:4-temps-relance.bmp 5000:quit"
LW_SCRIPT="$S" timeout 400 ../sim/liteworks
