#!/usr/bin/env bash
# App Maths, console « style KhiCAS » : historique, ans, catalogue, étapes,
# erreurs, effacement. Captures dans output/maths-console-test/.
# LW_SIM_BIN : autre binaire du simulateur (sinon make sim + output/sim).
set -euo pipefail
cd "$(dirname "$0")/.."
SIM=../sim/liteworks
if [ -n "${LW_SIM_BIN:-}" ]; then SIM="$LW_SIM_BIN"; else make sim -j8 >/dev/null; fi
mkdir -p output/maths-console-test
cd output/maths-console-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 "$SIM" | grep -E "Capture" || true; }

k() { for a in "$@"; do S+=" $T:$a"; T=$((T + 150)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
# Console = 1re entrée du menu Maths (accueil : Maths = touche 1 deux fois).
console() { k 1; w 800; k 1; w 900; k ok; w 500; }
# Lettres (alpha verrouillé) : al mot.
declare -A L=([a]=exp [b]=ln [c]=log [d]=imag [e]=comma [f]=pow [g]=sin [h]=cos [i]=tan [j]=pi
  [k]=sqrt [l]=square [m]=7 [n]=8 [o]=9 [p]=lparen [q]=rparen [r]=4 [s]=5 [t]=6 [u]=mul [v]=div
  [w]=1 [x]=2 [y]=3 [z]=plus)
al() { k alpha alpha; local wd=$1; for ((q = 0; q < ${#wd}; q++)); do k "${L[${wd:q:1}]}"; done; k alpha; }
start() { S=""; T=1500; }
end() { S+=" $T:quit"; run "$S"; }

# --- 1 : calculs, ans, catalogue, erreur -------------------------------------
start
k 1; w 800; k 1; w 900; shot 01-menu
k ok; w 500; shot 02-console-vide
k 2 div 3 plus 1 div 4; w 300; shot 03-saisie
k exe; w 600; shot 04-fraction
# Opérateur sur saisie vide : « ans » ; puis × 6.
k mul 6; w 300; shot 05-ans-saisie
k exe; w 600; shot 06-ans
# Catalogue : catégories, commandes, insertion.
k toolbox; w 500; shot 07-catalogue
k down; w 300; shot 08-catalogue-bas
k up ok; w 500; shot 09-commandes
k down; w 300; shot 10-commande-2
k ok; w 400; shot 11-insere
k xnt square minus 4 rparen exe; w 600; shot 12-factor
# Erreur.
k 2 plus mul exe; w 600; shot 13-erreur
# Commande tapée en lettres : expand((x+1)^3).
al expand; k lparen lparen xnt plus 1 rparen pow 3 rparen; w 300; shot 14-lettres
k exe; w 600; shot 15-expand
end

# --- 2 : historique (sélection, copies, étapes, suppression) ----------------
start; console
k 2 div 3 plus 1 div 4 exe; w 400
al solve; k lparen xnt square minus 5 xnt plus 6 var ok 0 rparen exe; w 600; shot 20-solve
al tabvar; k lparen xnt pow 3 minus 3 xnt rparen exe; w 600
al factor; k lparen xnt square minus 9 rparen exe; w 600; shot 21-historique
k up; w 400; shot 22-selection
k up; w 400; shot 23-selection-2
k exe; w 1100; shot 24-etapes
k down down down; w 600; shot 25-etapes-defile
k down down down; w 600; shot 26-etapes-tableau
k back; w 500; shot 27-retour-console
k up up up; w 400; k right; w 400; shot 28-copie-reponse
k plus 1 exe; w 600; shot 29-copie-calcul
k up up; w 300; k ok; w 400; shot 30-copie-saisie
k back up suppr; w 500; shot 31-suppression
# Catalogue : → insère l'exemple de la commande (Algèbre > expand).
k toolbox ok right; w 400; shot 32-exemple
k exe; w 600; shot 33-exemple-resultat
# Effacer l'historique : dernière ligne du catalogue (↑ depuis la 1re).
k toolbox; w 300; k left; w 300; k up; w 400; shot 34-effacer
k ok; w 500; shot 35-vide
# Retour (saisie vide) : menu.
k back; w 500; shot 36-menu
end
