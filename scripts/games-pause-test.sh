#!/usr/bin/env bash
# Parties protégées : pour Snake, Échecs, Puissance 4, 2048 et Démineur,
# Retour met en pause (OK reprend), HOME est ignoré pendant la partie, ON/OFF
# met en pause (pas d'extinction), et Retour depuis la pause = menu du jeu.
# Captures dans output/games-pause-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/games-pause-test
cd output/games-pause-test
rm -f ./*.bmp storage.bin
# Accueil à plat : Snake 1, Chronomètre 2, Minuteur 3, Compte à rebours 4,
# Maths 5, Échecs 6, Puissance 4 7, 2048 8, Démineur 9 (touche N : aller à
# l'app, puis OK : l'ouvrir).
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin LW_FLAT_HOME=1
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }
# later D "t:action ..." : décale les temps de D ms.
later() { echo "$2" | awk -v d="$1" '{for(i=1;i<=NF;i++){split($i,a,":"); sub(/^[0-9]+/, a[1]+d, $i)} print}'; }
open() { echo "1200:$1 2000:ok"; }

# Scénario commun à partir de T (partie lancée) :
# Retour -> pause, OK -> reprise, HOME -> rien, ON/OFF -> pause, Retour -> menu.
protect() {  # $1 préfixe, $2 instant de départ, $3 action de jeu après la reprise
  later "$2" "0:shot:$1-a-jeu.bmp 100:back 600:shot:$1-b-pause-retour.bmp 700:ok 1300:$3 1400:shot:$1-c-reprise.bmp \
1500:home 2300:shot:$1-d-home-ignore.bmp 2400:onoff 3000:shot:$1-e-pause-onoff.bmp 3100:back 3800:shot:$1-f-menu.bmp \
3900:back 4800:shot:$1-g-sortie.bmp 4900:quit"
}

# Snake : Jouer, compte à rebours, partie (OK met aussi en pause dans Snake).
# Snake est déjà la tuile choisie : 1 l ouvrirait directement, OK suffit.
run "1000:shot:00-accueil.bmp 2000:ok 3400:ok $(protect 10 5400 up)"
# Échecs : Nouvelle partie (Blancs contre l'ordi), e2-e4 puis protection pendant que l ordi réfléchit.
run "$(open 6) 3400:ok 4000:ok 4100:up 4200:up 4300:ok $(protect 20 4700 right)"
# Puissance 4 : Jouer, un jeton.
run "$(open 7) 3400:ok 4000:ok $(protect 30 5000 left)"
# 2048 : Nouvelle partie, un coup.
run "$(open 8) 3400:ok 4000:left $(protect 40 5000 right)"
# Démineur : Jouer, ouverture au centre (chrono lancé).
run "$(open 9) 3400:ok 4000:ok $(protect 50 5000 left)"
