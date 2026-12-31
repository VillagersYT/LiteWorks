#!/usr/bin/env bash
# App Maths, phase 4 : Triangles, Trigonométrie, Vecteurs et droites.
# Captures dans output/maths-p4-test/ (planche : planche.png).
# LW_SIM_BIN : autre binaire du simulateur (sinon make sim + output/sim).
set -euo pipefail
cd "$(dirname "$0")/.."
SIM=../sim/liteworks
if [ -n "${LW_SIM_BIN:-}" ]; then SIM="$LW_SIM_BIN"; else make sim -j8 >/dev/null; fi
mkdir -p output/maths-p4-test
cd output/maths-p4-test
rm -f ./*.bmp ./*.png storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 "$SIM" | grep -E "Capture" || true; }

k() { for a in "$@"; do S+=" $T:$a"; T=$((T + 150)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
# tool catégorie entrée (indices à partir de 0). Ici : catégorie 3 = Géométrie.
tool() {
  k 1; w 800; k 1; w 900
  local category=$1 item=$2 j
  for ((j = 0; j < category; j++)); do k down; done
  k ok; w 300
  for ((j = 0; j < item; j++)); do k down; done
  k ok; w 400
}
# Boîte à outils : choix n° $1 (0 = 1er) depuis le choix courant $2, puis OK.
pick() { k toolbox; local d=$(($1 - $2)); while [ $d -gt 0 ]; do k right; d=$((d - 1)); done;
  while [ $d -lt 0 ]; do k left; d=$((d + 1)); done; k ok; }

# --- Triangles : Pythagore (côtés 3 ; 5 ; ?, angle droit en C) ---------------
S=""; T=1500; tool 3 0
shot 01-triangle-vide
k 3; pick 0 0; k 5; pick 0 0
k down; pick 0 0; pick 0 0; k toolbox; w 300; shot 02-triangle-boite
k right right ok; w 300; shot 03-triangle-saisie
k exe; w 1100; shot 04-triangle-pythagore
k down down down; w 600; shot 05-triangle-angles
k down down down down; w 600; shot 06-triangle-fin
S+=" $T:quit"; run "$S"

# --- Triangles : 4 ; 5 ; 6 (réciproque, Al-Kashi, Héron) --------------------
S=""; T=1500; tool 3 0
k 4; pick 0 0; k 5; pick 0 0; k 6
k exe; w 1100; shot 07-triangle-quelconque
k down down down down; w 600; shot 08-triangle-alkashi
k down down down down down; w 600; shot 09-triangle-heron
S+=" $T:quit"; run "$S"

# --- Triangles : Thalès 2 ; 5 ; 3 ; ? ; 4 ; ? -------------------------------
S=""; T=1500; tool 3 0
k down down 2; pick 0 0; k 5; pick 0 0; k 3; pick 0 0; pick 1 0; pick 0 1; k 4; pick 0 0
w 300; shot 10-thales-saisie
k exe; w 1100; shot 11-thales-resultat
S+=" $T:quit"; run "$S"

# --- Trigonométrie : 5π/6 (π : boîte à outils) ------------------------------
S=""; T=1500; tool 3 1
shot 12-trigo-vide
k 5; pick 0 0; k div 6; w 300; shot 13-trigo-saisie
k exe; w 1100; shot 14-trigo-resultat
k down down down; w 600; shot 15-trigo-valeurs
k down down down; w 600; shot 16-trigo-fin
S+=" $T:quit"; run "$S"

# --- Trigonométrie : 17π/3 (mesure principale) ------------------------------
S=""; T=1500; tool 3 1
k 1 7; pick 0 0; k div 3; k exe; w 1100; shot 17-trigo-mesure-principale
k down down down down; w 600; shot 18-trigo-mesure-principale-fin
S+=" $T:quit"; run "$S"

# --- Trigonométrie : cos(x) = 1/2 (touche cos, = : boîte à outils) ----------
S=""; T=1500; tool 3 1
k cos xnt rparen; pick 1 0; k 1 div 2; w 300; shot 19-trigo-equation-saisie
k exe; w 1100; shot 20-trigo-equation
k down down down; w 600; shot 21-trigo-equation-fin
S+=" $T:quit"; run "$S"

# --- Trigonométrie : 2sin(x) + 1 = 0 -----------------------------------------
S=""; T=1500; tool 3 1
k 2 sin xnt rparen plus 1; pick 1 0; k 0; k exe; w 1100; shot 22-trigo-equation-sin
S+=" $T:quit"; run "$S"

# --- Vecteurs : A(1 ; 2), B(4 ; 6) ------------------------------------------
S=""; T=1500; tool 3 2
shot 23-vecteurs-vide
k 1; pick 0 0; k 2 down 4; pick 0 0; k 6; w 300; shot 24-vecteurs-saisie
k exe; w 1100; shot 25-vecteurs-resultat
k down down down; w 600; shot 26-vecteurs-droite
k down down down down; w 600; shot 27-vecteurs-cercle
S+=" $T:quit"; run "$S"

# --- Vecteurs : A(0 ; 0), B(4 ; 0), C(0 ; 3) (colinéarité, produit scalaire) -
S=""; T=1500; tool 3 2
k 0; pick 0 0; k 0 down 4; pick 0 0; k 0 down 0; pick 0 0; k 3
k exe; w 1100; k down down down down down down; w 600; shot 28-vecteurs-trois-points
k down down down down down; w 600; shot 29-vecteurs-produit-scalaire
S+=" $T:quit"; run "$S"

# --- Droites : 2x + y - 5 = 0 et y = x - 1 (y et = : boîte à outils) ---------
S=""; T=1500; tool 3 2
k 2 xnt plus; pick 2 0; k minus 5; pick 1 2; k 0
k down; pick 2 0; pick 1 2; k xnt minus 1; w 300; shot 30-droites-saisie
k exe; w 1100; shot 31-droites-resultat
k down down down down; w 600; shot 32-droites-intersection
S+=" $T:quit"; run "$S"

node ../../scripts/contact-sheet.js . planche.png >/dev/null 2>&1 || true
ls ./*.bmp | wc -l
