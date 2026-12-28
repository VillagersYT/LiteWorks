#!/usr/bin/env bash
# Teste l'« heure à vérifier » dans le simulateur, privé d'horloge comme la
# calculatrice. Captures dans output/time-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/time-test
cd output/time-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin LW_NO_WALLCLOCK=1 LW_EXTENSIONS=31 LW_FLAT_HOME=1
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# 1er lancement : heure de compilation => fenêtre ouverte. Heures +1 (↑), case
# minutes (→) +2 (↑↑), case secondes (→) tapée « 30 ». OK.
# Puis ON/OFF (extinction simulée) => fenêtre rouverte ; Retour = plus tard => « ? ».
S="1500:shot:T1-lancement.bmp 1600:up 1700:right 1800:up 1900:up 2000:right 2100:3 2200:0"
S+=" 2300:shot:T2-regle.bmp"
S+=" 2400:ok 3000:shot:T3-accueil-ok.bmp 3100:onoff 4200:shot:T4-apres-extinction.bmp"
S+=" 4300:back 4900:shot:T5-accueil-a-verifier.bmp 6000:quit"
run "$S"
# Relance : l'heure était encore à vérifier => fenêtre de nouveau ouverte.
run "1500:shot:T6-relance.bmp 1600:quit"
