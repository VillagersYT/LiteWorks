#!/usr/bin/env bash
# Teste la touche ON/OFF dans le simulateur. Captures dans output/power-test/.
#  A. Extinction réelle (défaut) réussie : l'app réapparaît en fondu.
#  C. Le système n'éteint pas (LW_SUSPEND_FAILS) : repli écran éteint, puis
#     rallumage sur l'app.
#  D. Le système « tue » l'app pendant l'extinction (LW_SUSPEND_KILLS) : le
#     lancement suivant repart normalement.
#  B. Mode « écran éteint » : appuis en boucle ; pair = visible, impair = noir.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/power-test
cd output/power-test
rm -f ./*.bmp storage*.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin LW_EXTENSIONS=31 LW_FLAT_HOME=1
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }
run "1500:onoff 2600:shot:A1-reel-visible.bmp 2700:quit"
LW_SUSPEND_FAILS=1 run "1500:onoff 2300:shot:C1-repli-noir.bmp 2400:onoff 3100:shot:C2-visible.bmp 3200:quit"
LW_SUSPEND_KILLS=1 run "1500:onoff 3000:quit"
run "2000:shot:D-relance-apres-menu.bmp 2100:quit"

# B : mode écran éteint (espace de fichiers séparé).
export LW_STORAGE=storage-b.bin
# Paramètres (5 à droite) > « Veille (ON/OFF) » (14 fois bas) > Écran éteint.
S="1000:right 1100:right 1200:right 1300:right 1400:right 1500:ok"
for i in $(seq 0 13); do S+=" $((2100 + i * 100)):down"; done
S+=" 4200:right 4600:shot:B0-reglage.bmp 4700:back 5000:back"
T=6000
S+=" $T:onoff $((T + 600)):shot:B1-noir.bmp"
S+=" $((T + 700)):onoff $((T + 790)):onoff $((T + 880)):onoff $((T + 1700)):shot:B2-visible.bmp"
for i in 0 1 2 3 4 5 6 7; do S+=" $((T + 1800 + i * 90)):onoff"; done
S+=" $((T + 3100)):shot:B3-visible.bmp"
for i in 0 1 2 3 4; do S+=" $((T + 3200 + i * 90)):onoff"; done
S+=" $((T + 4300)):shot:B4-noir.bmp $((T + 4400)):onoff $((T + 5100)):shot:B5-visible.bmp $((T + 5200)):quit"
run "$S"
