#!/usr/bin/env bash
# Utilitaires : accueil sans Horloge par défaut (ni heure dans la barre),
# Chronomètre et Compte à rebours (dossier Outils ; le Compte à rebours est
# désactivé par défaut, activé ici par LW_ENABLE_EXT), Minuteur (fin affichée
# partout), Paramètres > Extensions. Captures dans output/utilities-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/utilities-test
cd output/utilities-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin LW_ENABLE_EXT=16
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }
S=""; T=0
k() { for x in "$@"; do S+=" $T:$x"; T=$((T + 130)); done; }
w() { T=$((T + $1)); }
shot() { S+=" $T:shot:$1.bmp"; T=$((T + 100)); }
# Tuile n de l'accueil (1er appui : glisse, 2e : ouvre).
tile() { k "$1"; w 900; k "$1"; w 900; }

# Accueil : Minuteur, Maths, Python, Outils (Bloc-notes, Chronomètre, Compte à
# rebours, Fiches, Convertisseur), Mini-jeux, Paramètres, Quitter.
T=1500; shot 01-accueil
# Chronomètre (Outils, 2e app) : départ, deux tours, pause ; Retour x2 = accueil.
tile 4; k right; w 300; k ok; w 800; shot 02-chrono
k ok; w 600; k right; w 300; k right; w 300; shot 03-chrono-tours
k ok; w 200; shot 04-chrono-pause
k back; w 800; k back; w 900
# Minuteur (1re tuile) : 00:00:03, lancé, on quitte ; la fin s'affiche sur l'accueil.
tile 1; shot 05-minuteur-reglage
k 0 0 0 0 0 3; w 100; k ok; w 900; shot 06-minuteur-lance
k back; w 2400; shot 07-minuteur-termine
k ok; w 400; shot 08-arrete
# Compte à rebours (Outils, 3e app) : date 25/12/2027 12:00:00, puis nom « Examen ».
w 400; tile 4; k right; w 200; k right; w 300; k ok; w 800; shot 09-compte-vide
k ok; w 400; shot 10-compte-date
k 2 5 1 2 2 0 2 7 1 2 0 0 0 0; k ok; w 500; shot 11-compte
k right; w 400; shot 12-compte-examen
k back; w 800; k back; w 900
# Paramètres (6e tuile) > Extensions et dossiers : activer l'Horloge (1re
# ligne), désactiver Snake (13e ligne : 1re du sous-dossier Mini-jeux / Arcade).
tile 6; shot 13-parametres
k down; w 100; k ok; w 500; k ok; w 100
for i in $(seq 1 12); do k down; done
w 100; k ok; w 200; shot 14-extensions
# Retour à l'accueil (Retour deux fois) : Horloge en 1re tuile, heure à vérifier proposée.
k back; w 400; k back; w 900; shot 15-heure-a-verifier
k back; w 500; shot 16-accueil-horloge
S+=" $T:quit"
run "$S"

# Relance : extensions et compte à rebours conservés (Outils = 5e tuile avec l'Horloge).
S=""; T=1500; shot 17-relance-accueil
k back; w 500; tile 5; k right; w 200; k right; w 300; k ok; w 800; shot 18-relance-compte
S+=" $T:quit"
run "$S"
