#!/usr/bin/env bash
# Mesure le rendu du simulateur : ms par image et part de l'écran réellement
# envoyée. Parcours : accueil (défilement), horloge, Snake.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
S="1200:right 1500:left 1800:right 2100:left 2400:right 2700:left 3000:left"
S+=" 3100:ok 6000:back 6500:right 6600:ok 7200:ok 12000:quit"
SDL_VIDEODRIVER=offscreen LW_STATS=1 LW_THEMES=output/themes.bin LW_SCRIPT="$S" timeout 400 output/sim/liteworks
