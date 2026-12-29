#!/usr/bin/env bash
# Pause des mini-jeux : pendant une partie, Retour et ON/OFF mettent en pause
# (pas d'extinction), HOME est ignoré ; depuis la pause, OK reprend et
# Retour revient au menu du jeu. Captures dans output/minigames-pause-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/minigames-pause-test
cd output/minigames-pause-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Accueil : 5e tuile = Mini-jeux (après Maths, Temps, Python et Outils). Dans un dossier, le curseur part du 1er
# élément : → (n - 1) fois puis OK ouvre le n-ième.
# open <sous-dossier> <rang du jeu> → S = étapes jusqu'au menu du jeu, T = temps atteint.
open() {
  local sub=$1 idx=$2 t=3300 k
  S="1300:5 2300:5"
  for ((k = 1; k < sub; k++)); do S+=" $t:right"; t=$((t + 150)); done
  S+=" $t:ok"; t=$((t + 1000))
  for ((k = 1; k < idx; k++)); do S+=" $t:right"; t=$((t + 150)); done
  S+=" $t:ok"; t=$((t + 1000))
  T=$t
}
# add "<délai>:<action> ..." : étapes relatives à T.
add() {
  local a
  for a in $1; do S+=" $((T + ${a%%:*})):${a#*:}"; done
}

# Parcours commun une fois la partie lancée (préfixe des captures : $1).
# Retour → pause ; OK → reprise ; HOME → reste dans le jeu ; ON/OFF → pause
# (pas d'extinction, chrono figé : 2 captures à 2 s d'écart) ; Retour → menu
# du jeu ; Retour → sortie du jeu.
common() {
  local n=$1
  add "800:shot:$n-1-jeu.bmp 900:back 1300:shot:$n-2-pause-retour.bmp 1400:ok 1900:shot:$n-3-reprise.bmp"
  add "2000:home 2600:shot:$n-4-home-ignore.bmp 2700:onoff 3200:shot:$n-5-pause-onoff.bmp"
  add "5200:shot:$n-6-pause-2s-plus-tard.bmp 5300:back 5900:shot:$n-7-menu.bmp 6000:back 6800:shot:$n-8-sortie.bmp 7000:quit"
}

# Arcade : Blocs (2e de « Arcade », 1er sous-dossier).
open 1 2
add "0:ok"
T=$((T + 200))
common blocs
run "$S"

# Avec chrono : Sudoku (3e de « Réflexion », 3e sous-dossier). La grille se
# génère sur quelques images après « Nouvelle grille ».
open 3 3
add "0:ok"
T=$((T + 1500))
common sudoku
run "$S"

# Envol : l'état « Prêt » (avant le premier battement) compte comme partie.
open 4 1
add "0:ok 700:shot:envol-1-pret.bmp 800:back 1200:shot:envol-2-pause-pret.bmp 1300:ok 1700:shot:envol-3-pret-repris.bmp"
add "1800:ok 2100:ok 2400:back 2800:shot:envol-4-pause-vol.bmp 4800:shot:envol-5-pause-2s.bmp 4900:ok 5000:ok 5200:shot:envol-6-vol-repris.bmp"
# Battements réguliers pour rester en vol (sinon la chute finit la partie).
add "5300:home 5400:ok 5600:shot:envol-7-home-ignore.bmp 5700:ok 5800:onoff 6200:shot:envol-8-pause-onoff.bmp 6300:back 6900:shot:envol-9-menu.bmp 7000:quit"
run "$S"

# Tour par tour avec ordi : Dames (4e de « Cartes et plateau », 2e sous-dossier).
# Un coup puis Retour pendant que l'ordi joue : la pause fige l'ordi.
open 2 4
add "0:ok"
T=$((T + 200))
common dames
run "$S"
open 2 4
add "0:ok 700:ok 900:up 1000:right 1100:ok 1250:back 1700:shot:dames-b1-pause-ordi.bmp 4700:shot:dames-b2-pause-3s.bmp"
add "4800:ok 7500:shot:dames-b3-ordi-a-joue.bmp 7600:quit"
run "$S"

# Bataille navale (5e de « Cartes et plateau ») : placement (pas encore la
# partie : Retour = menu), puis combat.
open 2 5
add "0:ok 700:shot:navale-0-placement.bmp 800:ok"
T=$((T + 1000))
common navale
run "$S"

# Morpion et Solitaire : parcours commun.
open 3 4
add "0:ok"
T=$((T + 200))
common morpion
run "$S"
open 2 3
add "0:ok"
T=$((T + 200))
common solitaire
run "$S"
# Pong, Casse-briques, Esquive (arcade et adresse avec pause d'origine).
open 1 4
add "0:ok"
T=$((T + 200))
common pong
run "$S"
open 1 3
add "0:ok 300:ok"
T=$((T + 600))
common casse
run "$S"
open 4 2
add "0:ok"
T=$((T + 200))
common esquive
run "$S"
