#!/usr/bin/env bash
# Dossier Mini-jeux et ses sous-dossiers, puis chacun des 10 mini-jeux (menu, partie lancée, quelques actions). Captures dans
# output/minigames-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/minigames-test
cd output/minigames-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Dossier Mini-jeux (5e tuile, après Maths, Temps, Python et Outils) : sous-dossiers Arcade (1), Cartes et plateau
# (2), Réflexion (3), Adresse (4). Dans un dossier, le curseur part du 1er
# élément : → (n - 1) fois puis OK ouvre le n-ième.
# game <sous-dossier> <rang dans le sous-dossier> <nom> <actions après le lancement (temps relatifs)>
game() {
  local sub=$1 idx=$2 name=$3 extra=$4 t=3300 k
  S="1300:5 2300:5"
  for ((k = 1; k < sub; k++)); do S+=" $t:right"; t=$((t + 150)); done
  S+=" $t:ok"; t=$((t + 1000))
  for ((k = 1; k < idx; k++)); do S+=" $t:right"; t=$((t + 150)); done
  S+=" $((t - 100)):shot:$name-0-dossier.bmp $t:ok"; t=$((t + 900))
  S+=" $t:shot:$name-1-menu.bmp $((t + 100)):ok"
  local base=$((t + 100))
  for a in $extra; do S+=" $((base + ${a%%:*})):${a#*:}"; done
  S+=" $((base + 20000)):quit"
  run "$S"
}

# Dossier Mini-jeux puis sous-dossier Réflexion.
run "1300:5 2300:5 3000:shot:00-mini-jeux.bmp 3100:right 3500:shot:00-mini-jeux-selection.bmp 3600:right 3800:ok 4800:shot:00-reflexion.bmp 4900:quit"

game 3 3 sudoku "1500:shot:sudoku-2-grille.bmp 1600:right 1700:5 1800:down 1900:ok 2000:3 2100:7 2300:shot:sudoku-3-saisie.bmp 2400:toolbox 2800:shot:sudoku-4-indice.bmp"
game 3 4 morpion "600:ok 900:shot:morpion-2-coup.bmp 2200:shot:morpion-3-ordi.bmp 2300:1 3400:9 4600:shot:morpion-4.bmp"
game 1 2 blocs "800:shot:blocs-2.bmp 900:left 1000:left 1100:up 1200:ok 1600:right 1700:ok 2100:ok 2500:ok 3500:shot:blocs-3.bmp 3600:back 3900:shot:blocs-4-pause.bmp"
game 1 3 casse "600:shot:casse-2.bmp 700:ok 2000:shot:casse-3.bmp 4000:shot:casse-4.bmp"
game 1 4 pong "1500:shot:pong-2.bmp 3000:shot:pong-3.bmp"
game 4 1 envol "500:shot:envol-2-pret.bmp 600:ok 1000:ok 1400:ok 1800:ok 2000:shot:envol-3.bmp 6000:shot:envol-4-fin.bmp"
game 4 2 esquive "1500:shot:esquive-2.bmp 1600:left 3000:shot:esquive-3.bmp 9000:shot:esquive-4.bmp"
game 2 3 solitaire "600:shot:solitaire-2-donne.bmp 700:ok 1100:ok 1500:shot:solitaire-3-tirage.bmp 1600:right 1700:ok 1800:down 2000:shot:solitaire-4-tenue.bmp"
game 2 4 dames "600:shot:dames-2.bmp 700:ok 900:shot:dames-3-choix.bmp 1000:up 1100:right 1200:ok 2500:shot:dames-4-coup.bmp 5500:shot:dames-5-ordi.bmp"
game 2 5 navale "700:shot:navale-2-flotte.bmp 800:ok 1300:ok 1600:shot:navale-3-tir.bmp 3000:right 3100:ok 4500:shot:navale-4.bmp"
