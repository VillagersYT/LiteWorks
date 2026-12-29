#!/usr/bin/env bash
# Les 6 mini-jeux de la v1.1 (Reversi, Code secret, Taquin, Pendu, Mémoire,
# Astéro) : ouverts depuis leur sous-dossier, menu, partie, pause / reprise.
# Captures dans output/minigames2-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/minigames2-test
cd output/minigames2-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Dossier Mini-jeux (5e tuile, après Maths, Temps, Python et Outils) : sous-dossiers Arcade (1), Cartes et plateau
# (2), Réflexion (3), Adresse (4). → (n - 1) fois puis OK ouvre le n-ième.
# game <sous-dossier> <rang> <nom> <actions après le lancement (temps relatifs)>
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
# Pause commune : Retour → carte Pause, OK → reprise.
pause() { echo "$1:back $(($1 + 400)):shot:$2-pause.bmp $(($1 + 500)):ok"; }

game 2 6 reversi "700:shot:reversi-2-debut.bmp 800:left 900:ok 1300:shot:reversi-3-coup.bmp 2600:shot:reversi-4-ordi.bmp 2700:down 2800:ok 4200:shot:reversi-5.bmp $(pause 4300 reversi) 5200:shot:reversi-6-repris.bmp"
game 3 5 code "500:1 600:2 700:3 800:4 900:shot:code-2-saisie.bmp 1000:ok 1600:shot:code-3-indices.bmp 1700:ans 1800:up 1900:ok 2000:5 2100:6 2200:7 2300:1 2400:ok 3000:shot:code-4.bmp $(pause 3100 code) 4000:shot:code-5-repris.bmp"
game 3 6 taquin "900:shot:taquin-2.bmp 1000:down 1150:right 1300:down 1450:right 1600:up 1800:shot:taquin-3-coups.bmp $(pause 1900 taquin) 2800:shot:taquin-4-repris.bmp"
game 3 7 pendu "600:shot:pendu-2.bmp 700:comma 850:exp 1000:sin 1150:pi 1300:ee 1450:right 1600:right 1700:ok 1850:down 2000:ok 2150:ok 2300:shot:pendu-3-lettres.bmp $(pause 2400 pendu) 3300:shot:pendu-4-repris.bmp 3400:sqrt 3550:tan 3700:div 3850:plus 4000:mul 4150:imag 4300:ln 4450:log 4600:cos 4750:square 5000:shot:pendu-5.bmp 6000:shot:pendu-6-fin.bmp"
game 4 3 memoire "900:shot:memoire-2.bmp 1000:ok 1150:right 1300:ok 1500:shot:memoire-3-paire.bmp 2700:down 2850:ok 3000:right 3150:ok 3400:shot:memoire-4.bmp $(pause 3500 memoire) 4400:shot:memoire-5-repris.bmp"
game 1 5 astero "300:shot:astero-2-vague.bmp 1500:ok 1700:ok 1900:left 2100:up 2500:ok 2700:shot:astero-3-jeu.bmp 3500:ok 4000:down 4300:shot:astero-4-saut.bmp $(pause 4400 astero) 5300:shot:astero-5-repris.bmp 9000:shot:astero-6.bmp"

# Tailles : Taquin 3x3 / 5x5 et Mémoire 6x6 (réglage au menu : ↓ puis →).
game 3 6 taquin3 "200:back 500:back 1200:down 1300:left 1400:up 1500:ok 2400:shot:taquin3-x.bmp"
game 3 6 taquin5 "200:back 500:back 1200:down 1300:right 1400:right 1500:up 1600:ok 2500:shot:taquin5-x.bmp"
game 4 3 memoire6 "200:back 500:back 1200:down 1300:right 1400:right 1500:up 1600:ok 2600:shot:memoire6-x.bmp 2700:ok 2900:right 3000:ok 3300:shot:memoire6-y.bmp"
