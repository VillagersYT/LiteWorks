#!/usr/bin/env bash
# Fiches de révision : paquet écrit dans le Bloc-notes (titre « Fiches ... »,
# cartes « question ? réponse » et question / réponse sur deux lignes) et
# paquet du site (section FICH ajoutée aux données externes) ; session
# (retourner, sue, ratée, bilan), progression gardée après relance.
# Captures dans output/flashcards-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/flashcards-test
cd output/flashcards-test
rm -f ./*.bmp storage.bin

# Données externes : thèmes de base + un paquet de fiches « du site ».
node -e '
const fs = require("fs");
const Lwpk = require("../../web/js/lib/lwpk.js");
const base = Lwpk.readPackage(new Uint8Array(fs.readFileSync("../themes.bin")));
const fich = Lwpk.buildDecks([{ name: "Chimie", cards: Lwpk.parseCards(
  "Symbole du sodium ? Na\nH2O = eau\nNombre d\x27Avogadro : 6,022E23 par mole\nQuel gaz rejette-t-on en respirant ?\nLe dioxyde de carbone (CO2)") }]);
const back = Lwpk.readDecks(fich);
if (back[0].cards.length !== 4 || back[0].cards[3].a !== "Le dioxyde de carbone (CO2)") throw new Error("FICH relu faux : " + JSON.stringify(back));
const sections = Object.entries(base.sections).filter(([t]) => t !== "FICH");
sections.push(["FICH", fich]);
fs.writeFileSync("data.bin", Lwpk.buildPackage(sections));
console.log("Paquet FICH : " + back[0].cards.length + " cartes");
'
export SDL_VIDEODRIVER=offscreen LW_THEMES=data.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

declare -A K=([a]=exp [b]=ln [c]=log [d]=imag [e]=comma [f]=pow [g]=sin [h]=cos [i]=tan [j]=pi [k]=sqrt
  [l]=square [m]=7 [n]=8 [o]=9 [p]=lparen [q]=rparen [r]=4 [s]=5 [t]=6 [u]=mul [v]=div [w]=1 [x]=2
  [y]=3 [z]=plus [" "]=0 [.]=dot ["'"]=ans)
S=""; T=0
key() { for k in "$@"; do S+=" $T:$k"; T=$((T + 130)); done; }
word() { local w=$1; for ((i = 0; i < ${#w}; i++)); do local ch="${w:$i:1}"; key "${K["$ch"]}"; done; }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }

# 1. Outils (4e tuile) > Bloc-notes (1re app) : note « Fiches capitales ». Palette : « ? » est le
#    16e symbole (2e ligne, 6e colonne), gardé sélectionné ensuite.
T=1500; key 4; T=2500; key 4; T=3500; key ok; T=4700
key ok; T=$((T + 400))
word "fiches capitales"; key exe
word "capitale de l'italie"; key toolbox down right right right right right ok; word " rome"; key exe
word "capitale de l'espagne"; key toolbox ok; word " madrid"; key exe
word "capitale du japon"; key toolbox ok; key exe; word "tokyo"
T=$((T + 200)); shot 01-note
key back; T=$((T + 400)); key back; T=$((T + 900))
# 2. Retour dans le dossier Outils : Fiches (3e app).
shot 02-outils
key right right ok; T=$((T + 1200)); shot 03-paquets
# Session sur « Fiches capitales » : 3 cartes, 6 tirages.
key ok; T=$((T + 600)); shot 04-question
key ok; T=$((T + 700)); shot 05-reponse
key right; T=$((T + 150)); shot 06-sue; T=$((T + 500))
key ok; T=$((T + 700)); key left; T=$((T + 700)); shot 07-apres-ratee
for n in 1 2 3 4; do key ok; T=$((T + 700)); key right; T=$((T + 700)); done
T=$((T + 400)); shot 08-bilan
key back; T=$((T + 600)); shot 09-paquets-progres
# Paquet du site (Chimie) : carte longue sur deux lignes.
key down ok; T=$((T + 600)); shot 10-chimie
key ok; T=$((T + 700)); shot 11-chimie-reponse
key back; T=$((T + 500)); key back; T=$((T + 500))
S+=" $((T + 300)):quit"
run "$S"

# Relance : progression conservée.
S=""; T=1500; key 4; T=2500; key 4; T=3700; key right right ok; T=$((T + 1200)); shot 12-relance
S+=" $((T + 300)):quit"
run "$S"
node ../../scripts/contact-sheet.js . planche.png >/dev/null
