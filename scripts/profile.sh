#!/usr/bin/env bash
# Profil du rendu (valgrind/callgrind, en instructions exécutées : bon
# indicateur du coût relatif sur la calculatrice). Parcours : défilement de
# l'accueil, ouvertures / fermetures d'apps (transitions zoom), Snake.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
S="1200:right 1500:right 1800:left 2100:left"
S+=" 2400:ok 3400:back 4200:right 4300:ok 5300:back 6100:right 6200:ok 7200:back"
S+=" 8000:left 8100:ok 8900:ok 11000:quit"
rm -f output/callgrind.out
SDL_VIDEODRIVER=offscreen LW_THEMES=output/themes.bin LW_STORAGE=/tmp/profile-storage.bin LW_SCRIPT="$S" \
  valgrind --tool=callgrind --callgrind-out-file=output/callgrind.out \
  --toggle-collect='lw::Renderer::render*' output/sim/liteworks >/dev/null 2>&1
callgrind_annotate --inclusive=no output/callgrind.out 2>/dev/null | sed -n '/PROGRAM TOTALS/,$p' | head -n 22 | cut -c1-140
echo "=== inclusif"
callgrind_annotate --inclusive=yes output/callgrind.out 2>/dev/null | sed -n '/file:function/,$p' | grep -E "lw::" | head -n 25 | cut -c1-140
