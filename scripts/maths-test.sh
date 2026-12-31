#!/usr/bin/env bash
# App Maths : menu, saisie (touches de calcul, alpha, boîte à outils),
# compte rendu (défilement, tableaux de signes et de variations).
# Captures dans output/maths-test/.
# LW_SIM_BIN : autre binaire du simulateur (sinon make sim + output/sim).
set -euo pipefail
cd "$(dirname "$0")/.."
SIM=../sim/liteworks
if [ -n "${LW_SIM_BIN:-}" ]; then SIM="$LW_SIM_BIN"; else make sim -j8 >/dev/null; fi
mkdir -p output/maths-test
cd output/maths-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 "$SIM" | grep -E "Capture" || true; }

# k touche... : appuis espacés de 150 ms à partir de T.
k() { for a in "$@"; do S+=" $T:$a"; T=$((T + 150)); done; }
# w ms : attendre.
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
# Shift et Suppr au même instant : efface la ligne sans toucher à l'historique.
clearLine() { S+=" $T:shift $T:suppr"; T=$((T + 150)); }
# tool catégorie entrée (indices à partir de 0), depuis l'accueil.
# 0 = Console, 1 = Calculs et équations, 2 = Fonctions,
# 3 = Géométrie, 4 = Algèbre avancée.
tool() {
  k 1; w 800; k 1; w 900
  local category=$1 item=$2 j
  for ((j = 0; j < category; j++)); do k down; done
  k ok; w 300
  for ((j = 0; j < item; j++)); do k down; done
  k ok; w 400
}

# --- 1er passage : Développer, Factoriser, Équation / inéquation -----------
# Accueil par défaut : Maths (1), Temps (2), Python (3), Outils (4), Mini-jeux (5),
# Paramètres (6), Quitter (7). Maths = touche 1 deux fois.
S=""; T=1500
k 1; w 800; k 1; w 900; shot 01-menu
# Développer et réduire : (2x+1)(x-3), dans Calculs et équations.
k down ok ok; w 400; shot 02-developper-vide
k lparen 2 xnt plus 1 rparen lparen xnt minus 3 rparen; w 300; shot 03-developper-saisie
k exe; w 1100; shot 04-developper-resultat
k down down down; w 600; shot 05-developper-defile
k back; w 300; k left left left; w 300; shot 06-curseur
# alpha : une lettre (badge), alpha deux fois : verrouillé.
k alpha; w 200; shot 07-alpha
k exp; k alpha alpha; w 200; shot 08-alpha-verrouille
k ln log; k alpha; k suppr suppr suppr; w 300
k back; w 300
# Factoriser : x²-9.
k down ok; w 300; k xnt square minus 9; w 300; shot 09-factoriser-saisie
k exe; w 1100; shot 10-factoriser-resultat
k back back; w 300
# Équation : x²-5x+6=0 (« = » par la boîte à outils).
k down ok; w 300; k xnt square minus 5 xnt plus 6 toolbox; w 400; shot 11-boite-a-outils
k ok 0; w 300; shot 12-equation-saisie
k exe; w 1100; shot 13-equation-resultat
k down down down; w 600; shot 14-equation-defile
# Inéquation : x²-5x+6 ≤ 0 (on remplace « =0 »).
k back suppr suppr toolbox right right right ok 0; w 300; shot 15-inequation-saisie
k exe; w 1100; shot 16-inequation-resultat
k down down down; w 600; shot 17-inequation-tableau
k down down down down down; w 600; shot 18-inequation-fin
S+=" $T:quit"
run "$S"

# --- Second degré -----------------------------------------------------------
S=""; T=1500; tool 1 3
k 2 xnt square minus 4 xnt minus 6; w 300; shot 20-second-degre-saisie
k exe; w 1100; shot 21-second-degre-resultat
k down down down; w 600; shot 22-second-degre-defile
k down down down; w 600; shot 23-second-degre-tableaux
k down down down; w 600; shot 24-second-degre-variations
k down down down down down down; w 600; shot 25-second-degre-fin
S+=" $T:quit"; run "$S"

# --- Pourcentages : appliquer un taux (80, +15 %), puis autres types --------
S=""; T=1500; tool 1 4
shot 29-pourcentages-vide
k 8 0 down 1 5; w 300; shot 30-pourcentages-saisie
k exe; w 1100; shot 31-pourcentages-resultat
k back up up; w 300; shot 32-pourcentages-type
k right; w 300; shot 33-pourcentages-type-2
k exe; w 1100; shot 34-pourcentages-resultat-2
k back left; k right right right right; w 300; shot 35-pourcentages-reciproque
k down; k exe; w 1100; shot 36-pourcentages-resultat-3
# x,n,t ne bascule pas le compteur ms/image pendant la saisie ; HOME = accueil.
k back home; w 900; shot 37-accueil
S+=" $T:quit"; run "$S"

# --- 3e passage : inéquation produit (tableau de signes à plusieurs lignes) --
S=""; T=1500; tool 1 2
k lparen 2 xnt plus 1 rparen lparen xnt minus 3 rparen toolbox right right ok 0; w 300; shot 40-produit-saisie
k exe; w 1100; shot 41-produit-resultat
k down down down; w 600; shot 42-produit-tableau
k down down down; w 600; shot 43-produit-fin
S+=" $T:quit"
run "$S"

# --- Fonctions : un passage par outil ---------------------------------------
# Catégorie 2 : 0 = limite, 1 = dérivée, 2 = tangente, 3 = primitive,
# 4 = équation différentielle.

# Dérivée : (x²+1)e^(-x) (touche e^x → « e^( »), tableaux de signes et de variations.
S=""; T=1500; tool 2 1
k lparen xnt square plus 1 rparen exp minus xnt rparen; w 300; shot 50-derivee-saisie
k exe; w 1100; shot 51-derivee-resultat
k down down down; w 600; shot 52-derivee-defile
k down down down; w 600; shot 53-derivee-tableaux
k down down down; w 600; shot 54-derivee-variations
S+=" $T:quit"; run "$S"

# Dérivée : (2x+1)/(x-3) (valeur interdite, double barre).
S=""; T=1500; tool 2 1
k lparen 2 xnt plus 1 rparen div lparen xnt minus 3 rparen; k exe; w 1100
k down down down down down; w 600; shot 55-derivee-quotient-tableaux
k down down down; w 600; shot 56-derivee-quotient-variations
S+=" $T:quit"; run "$S"

# Dérivée : ln(x)/x (touche ln, domaine ]0 ; +∞[, extremum en e).
S=""; T=1500; tool 2 1
k ln xnt rparen div xnt; w 300; shot 57-derivee-ln-saisie
k exe; w 1100; k down down down down down; w 600; shot 58-derivee-ln-tableaux
k down down down; w 600; shot 59-derivee-ln-variations
S+=" $T:quit"; run "$S"

# Tangente : f(x) = x³ - 2x en a = 1 (deux champs).
S=""; T=1500; tool 2 2
k xnt pow 3 minus 2 xnt down 1; w 300; shot 60-tangente-saisie
k exe; w 1100; shot 61-tangente-resultat
S+=" $T:quit"; run "$S"

# Limites : e^x/x³ en +∞ (boîte à outils du 2e champ : +∞), puis 1/(x-2) en 2.
S=""; T=1500; tool 2 0
k exp xnt rparen div xnt pow 3 down toolbox; w 400; shot 62-limite-boite
k ok; w 300; shot 63-limite-saisie
k exe; w 1100; shot 64-limite-resultat
S+=" $T:quit"; run "$S"
S=""; T=1500; tool 2 0
k 1 div lparen xnt minus 2 rparen down 2; k exe; w 1100; shot 65-limite-point
S+=" $T:quit"; run "$S"

# Primitive et intégrale : 2xe^(x²) de 0 à 1 (trois champs).
S=""; T=1500; tool 2 3
k 2 xnt exp xnt square rparen down 0 down 1; w 300; shot 66-primitive-saisie
k exe; w 1100; shot 67-primitive-resultat
k down down down; w 600; shot 68-primitive-integrale
S+=" $T:quit"; run "$S"

# Équations exp et ln via l'entrée unique Résoudre : e^(2x) - 3e^x + 2 = 0,
# puis ln(x) < 1 (« = » et « < » : boîte à outils, e^x et ln : touches dédiées).
S=""; T=1500; tool 1 2
k exp 2 xnt rparen minus 3 exp xnt rparen plus 2 toolbox; w 400; shot 69-expln-boite
k ok 0; w 300; shot 70-expln-saisie
k exe; w 1100; shot 71-expln-resultat
k down down down down down; w 600; shot 72-expln-fin
S+=" $T:quit"; run "$S"
S=""; T=1500; tool 1 2
k ln xnt rparen toolbox right ok 1; k exe; w 1100; shot 73-expln-inequation
S+=" $T:quit"; run "$S"

# Équation différentielle : y' = -y + 3 avec y(0) = 1 (y' et y : boîte à outils,
# qui garde le dernier choix : y' (1er), = (3e), puis y (2e) = une case à gauche).
S=""; T=1500; tool 2 4
k toolbox ok toolbox right right ok minus toolbox left ok plus 3; w 300; shot 74-diff-saisie
k down 0 down 1; w 300; shot 75-diff-champs
k exe; w 1100; shot 76-diff-resultat
k down down down; w 600; shot 77-diff-condition
S+=" $T:quit"; run "$S"

# --- Relation par défaut : x²-5x+6 sans « = 0 » ------------------------------
S=""; T=1500; tool 1 2
k xnt square minus 5 xnt plus 6; w 300; shot 80-sans-relation-saisie
k exe; w 1100; shot 81-sans-relation-resultat
k back; w 300; shot 82-sans-relation-ajoute
S+=" $T:quit"; run "$S"

# --- Navigation : catégories, retours et curseur racine ----------------------
S=""; T=1500
k 1; w 800; k 1; w 900; shot 90-menu-racine
k down ok; w 300; shot 91-calculs-equations
k back; w 300; k down ok; w 300; shot 92-fonctions
k back; w 300; k down ok; w 300; shot 93-geometrie
k back; w 300; k down ok; w 300; shot 94-algebre-avancee
k back; w 300; k up up up up; w 300; shot 95-console-selected
k ok; w 500; shot 96-console
k back; w 300; shot 97-retour-menu-racine
k back; w 900; shot 98-retour-accueil
S+=" $T:quit"; run "$S"

# --- Parenthèses en fin de saisie et Shift+Suppr dans un outil guidé ---------
S=""; T=1500; tool 1 0
k lparen xnt plus 1 rparen lparen xnt minus 2; w 300; shot 100-parenthese-avant
k exe; w 1100; shot 101-parenthese-resultat
k back; w 300; shot 102-parenthese-corrigee
clearLine; w 300; shot 103-ligne-effacee
k lparen xnt plus 1 rparen lparen xnt minus 2 rparen rparen; w 300; shot 104-fermante-avant
k exe; w 1100; shot 105-fermante-resultat
k back; w 300; shot 106-fermante-corrigee
S+=" $T:quit"; run "$S"