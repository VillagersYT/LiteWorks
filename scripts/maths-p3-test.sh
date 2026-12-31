#!/usr/bin/env bash
# App Maths, phase 3 : arithmétique, nombres complexes, matrices (saisie avec
# la boîte à outils, compte rendu, défilement). Captures dans output/maths-p3-test/.
# LW_SIM_BIN : autre binaire du simulateur (sinon make sim + output/sim).
set -euo pipefail
cd "$(dirname "$0")/.."
SIM=../sim/liteworks
if [ -n "${LW_SIM_BIN:-}" ]; then SIM="$LW_SIM_BIN"; else make sim -j8 >/dev/null; fi
mkdir -p output/maths-p3-test
cd output/maths-p3-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 "$SIM" | grep -E "Capture" || true; }

# k touche... : appuis espacés de 150 ms à partir de T.
k() { for a in "$@"; do S+=" $T:$a"; T=$((T + 150)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
# tool catégorie entrée (indices à partir de 0). Ici : catégorie 4 = Algèbre avancée.
tool() {
  k 1; w 800; k 1; w 900
  local category=$1 item=$2 j
  for ((j = 0; j < category; j++)); do k down; done
  k ok; w 300
  for ((j = 0; j < item; j++)); do k down; done
  k ok; w 400
}
# pal éditeur entrée taille : boîte à outils, entrée choisie (le choix est
# mémorisé par case de saisie : position courante dans la variable `éditeur`).
pal() {
  local cur=${!1:-0} n=$(( ($2 - ${!1:-0} + $3) % $3 ))
  k toolbox
  for _ in $(seq 1 $n); do k right; done
  k ok
  printf -v "$1" '%s' "$2"
  : "$cur"
}
start() { S=""; T=1500; A=0; B=0; C=0; }
end() { S+=" $T:quit"; run "$S"; }

# Arithmétique : boîte à outils = , mod [ ] = y ^-1 (7 entrées).
# --- PGCD, Bézout : 252,198 --------------------------------------------------
start; tool 4 0
shot 01-arith-vide
k 2 5 2; pal A 0 7; k 1 9 8; w 300; shot 02-arith-saisie
k exe; w 1100; shot 03-arith-pgcd
k down down down down; w 600; shot 04-arith-ppcm
k down down down down; w 600; shot 05-arith-bezout
k down down down down down down; w 600; shot 06-arith-bezout-fin
end

# --- 2^100 mod 7, puis 3x ≡ 4 [7] ------------------------------------------
start; tool 4 0
k 2 pow 1 0 0; pal A 1 7; k 7; w 300; shot 07-arith-mod-saisie
k exe; w 1100; shot 08-arith-mod
k back; for _ in $(seq 1 9); do k suppr; done
k 3 xnt; pal A 4 7; k 4; pal A 2 7; k 7; pal A 3 7; w 300; shot 09-arith-congruence-saisie
k exe; w 1100; shot 10-arith-congruence
end

# --- 6x + 4y = 10, puis 360 ---------------------------------------------------
start; tool 4 0
k 6 xnt plus 4; pal A 5 7; pal A 4 7; k 1 0; w 300; shot 11-arith-diophante-saisie
k exe; w 1100; shot 12-arith-diophante
k down down down down down; w 600; shot 13-arith-diophante-fin
k back; for _ in $(seq 1 8); do k suppr; done
k 3 6 0; k exe; w 1100; shot 14-arith-360
k down down down down down; w 600; shot 15-arith-360-diviseurs
end

# Nombres complexes : boîte à outils = i z = √ conj (5 entrées).
# --- (2+3i)(1-i) ------------------------------------------------------------
start; tool 4 1
shot 20-complexe-vide
k lparen 2 plus 3; pal A 0 5; k rparen lparen 1 minus; pal A 0 5; k rparen; w 300; shot 21-complexe-saisie
k exe; w 1100; shot 22-complexe-produit
k down down down down; w 600; shot 23-complexe-module
k down down down down; w 600; shot 24-complexe-formes
end

# --- (1+i)/(2-i), puis z² + 2z + 5 = 0 --------------------------------------
start; tool 4 1
k lparen 1 plus; pal A 0 5; k rparen div lparen 2 minus; pal A 0 5; k rparen; k exe; w 1100
shot 25-complexe-quotient
k back; for _ in $(seq 1 11); do k suppr; done
pal A 1 5; k pow 2 plus 2; pal A 1 5; k plus 5; pal A 2 5; k 0; w 300; shot 26-complexe-equation-saisie
k exe; w 1100; shot 27-complexe-equation
k down down down; w 600; shot 28-complexe-equation-fin
end

# --- (1+i)^8 (Moivre), z^3 = 1 ------------------------------------------------
start; tool 4 1
k lparen 1 plus; pal A 0 5; k rparen pow 8; k exe; w 1100; shot 29-complexe-puissance
k down down down; w 600; shot 30-complexe-moivre
k back; for _ in $(seq 1 7); do k suppr; done
pal A 1 5; k pow 3; pal A 2 5; k 1; k exe; w 1100; shot 31-complexe-racines
end

# Matrices : champs A, B (facultatif), Calcul (facultatif).
# Boîte à outils de A et B : [ ] , ; — du calcul : A B I det ^-1 AX=B stable.
# --- A = [1,2;3,4] : déterminant, inverse ---------------------------------------
start; tool 4 2
shot 40-matrices-vide
pal A 0 4; k 1; pal A 2 4; k 2; pal A 3 4; k 3; pal A 2 4; k 4; pal A 1 4; w 300; shot 41-matrices-saisie
k exe; w 1100; shot 42-matrices-det-inverse
k down down down; w 600; shot 43-matrices-inverse-fin
end

# --- AB (calcul saisi avec la boîte à outils du 3e champ) -----------------------
start; tool 4 2
k 1; pal A 2 4; k 2; pal A 3 4; k 3; pal A 2 4; k 4
k down; k 5; pal B 2 4; k 6; pal B 3 4; k 7; pal B 2 4; k 8
k down; pal C 0 7; pal C 1 7; w 300; shot 44-matrices-produit-saisie
k exe; w 1100; shot 45-matrices-produit
end

# --- Système 3 × 3 : AX = B ------------------------------------------------------
start; tool 4 2
k 2; pal A 2 4; k 1; pal A 2 4; k minus 1; pal A 3 4
k minus 3; pal A 2 4; k minus 1; pal A 2 4; k 2; pal A 3 4
k minus 2; pal A 2 4; k 1; pal A 2 4; k 2
k down 8; pal B 3 4; k minus 1 1; pal B 3 4; k minus 3; w 300; shot 46-matrices-systeme-saisie
k exe; w 1100; shot 47-matrices-systeme
k down down down down; w 600; shot 48-matrices-pivot
k down down down down; w 600; shot 49-matrices-remontee
end

# --- Chaîne de Markov : [0.7,0.3;0.4,0.6] -----------------------------------------
start; tool 4 2
k 0 dot 7; pal A 2 4; k 0 dot 3; pal A 3 4; k 0 dot 4; pal A 2 4; k 0 dot 6
k exe; w 1100; k down down down down down; w 600; shot 50-matrices-markov
end
