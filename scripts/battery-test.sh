#!/usr/bin/env bash
# Batterie simulée bruitée (LW_BATTERY_SIM) : sur batterie avec creux de
# tension (0-30 s), branchée en charge (30-90 s), charge terminée (> 90 s).
# Le pourcentage de la barre d'état doit rester stable, ne pas sauter à 100 %
# au branchement, puis monter doucement. Captures dans output/battery-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/battery-test
cd output/battery-test
rm -f ./*.bmp storage.bin
S=""
# Deux appuis à 60 s (étapes dans l'ordre chronologique) : sans eux, l'écran
# de veille (2 min sans appui) masquerait la dernière capture.
for t in 5 10 17 24 29 33 45 70 89 95 105 125; do
  [ "$t" = 70 ] && S+=" 60000:right 60600:left"
  S+=" $((t * 1000)):shot:t$(printf '%03d' $t).bmp"
done
S+=" 126000:quit"
SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin LW_BATTERY_SIM=1 LW_SCRIPT="$S" \
  timeout 400 ../sim/liteworks | grep -c Capture
