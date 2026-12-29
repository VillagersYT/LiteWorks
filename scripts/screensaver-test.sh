#!/usr/bin/env bash
# Écran de veille : déclenché après 2 min sans appui (réglage par défaut),
# quitté par une touche (non transmise à l'app) ; styles Logo et Bulles,
# réglages dans Paramètres > Écran de veille, aperçu ; écran noir au bout de
# « Éteindre l'écran après » (15 min). Captures dans output/screensaver-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/screensaver-test
cd output/screensaver-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# 1. Accueil par défaut : logo qui rebondit ; une touche revient à l'accueil.
run "1500:shot:01-accueil.bmp 121600:shot:02-veille-logo.bmp 126000:shot:03-veille-logo-2.bmp 126100:right 126600:shot:04-retour.bmp 126700:quit"

# 2. Style par défaut (Logo) ; puis écran noir après 15 min de veille.
run "121600:shot:05-veille-logo.bmp 130000:shot:06-veille-logo-2.bmp 1022000:shot:07-ecran-noir.bmp 1022100:ok 1022600:shot:08-retour.bmp 1022700:quit"

# 3. Paramètres (6e tuile) > Écran de veille : style Bulles, aperçu, retour.
#    Lignes : Thèmes, Extensions, Batterie, Nom, Nom des apps, Points, Vitesse,
#    Veille, Après, Style (10e), Luminosité, Éteindre, Aperçu.
S="1500:6 2500:6 3300:shot:09-parametres.bmp"
T=3400
for i in $(seq 1 9); do S+=" $T:down"; T=$((T + 110)); done
S+=" $T:right"; T=$((T + 300)); S+=" $T:shot:10-reglages-veille.bmp"; T=$((T + 100))
for i in $(seq 1 3); do S+=" $T:down"; T=$((T + 110)); done
S+=" $T:ok"; T=$((T + 1500)); S+=" $T:shot:11-apercu-bulles.bmp"; T=$((T + 2000)); S+=" $T:shot:12-apercu-bulles-2.bmp"
T=$((T + 100)); S+=" $T:back"; T=$((T + 500)); S+=" $T:shot:13-retour-parametres.bmp"; T=$((T + 100))
# Style Logo : ↑↑↑ Style, → Logo, ↓↓↓ Aperçu.
for i in $(seq 1 3); do S+=" $T:up"; T=$((T + 110)); done
S+=" $T:right"; T=$((T + 300))
for i in $(seq 1 3); do S+=" $T:down"; T=$((T + 110)); done
S+=" $T:ok"; T=$((T + 2500)); S+=" $T:shot:14-apercu-logo.bmp"; T=$((T + 100)); S+=" $T:back"; T=$((T + 300)); S+=" $T:quit"
run "$S"
node ../../scripts/contact-sheet.js . planche.png >/dev/null
