#!/usr/bin/env bash
# Bloc-notes : liste vide, nouvelle note tapée au clavier (lettres comme en
# mode Alpha, majuscule auto, chiffres, symbole de la palette), retour à la
# liste, relance (note conservée), suppression. Captures dans output/notes-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/notes-test
cd output/notes-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Touches des lettres (mode Alpha de la calculatrice).
declare -A K=([a]=exp [b]=ln [c]=log [d]=imag [e]=comma [f]=pow [g]=sin [h]=cos [i]=tan [j]=pi [k]=sqrt
  [l]=square [m]=7 [n]=8 [o]=9 [p]=lparen [q]=rparen [r]=4 [s]=5 [t]=6 [u]=mul [v]=div [w]=1 [x]=2
  [y]=3 [z]=plus [" "]=0 [.]=dot)
S=""; T=0
key() { for k in "$@"; do S+=" $T:$k"; T=$((T + 130)); done; }
word() { local w=$1; for ((i = 0; i < ${#w}; i++)); do local ch="${w:$i:1}"; key "${K["$ch"]}"; done; }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }

# Accueil : Minuteur, Maths, Python, Outils (4) ; Bloc-notes = 1re app d'Outils.
T=1500; key 4; T=2500; key 4; T=3500; key ok; T=4700; shot 01-liste-vide
key ok; T=$((T + 400)); shot 02-note-vide
word "liste de courses"; shot 03-titre
key exe; word "pain "; key alpha alpha 2 alpha; word " baguettes"; key exe
word "fromage"; key exe; word "cafe"; key suppr toolbox; T=$((T + 300)); shot 04-palette
key right ok; word ". merci"; T=$((T + 200)); shot 05-note
key back; T=$((T + 500)); shot 06-liste
S+=" $((T + 300)):quit"
run "$S"

# Relance : la note est toujours là ; ouverture puis suppression.
S=""; T=1500; key 4; T=2500; key 4; T=3500; key ok; T=4700; shot 07-relance
key down ok; T=$((T + 400)); shot 08-note-relue
key back; T=$((T + 400)); key suppr; T=$((T + 300)); shot 09-confirmer
key ok; T=$((T + 400)); shot 10-supprimee
S+=" $((T + 300)):quit"
run "$S"
node ../../scripts/contact-sheet.js . planche.png >/dev/null
