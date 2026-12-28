#!/usr/bin/env bash
# Premier lancement : animation de démarrage, assistant (bienvenue, thème,
# confort, récapitulatif ; plus de question sur l'Horloge), accueil.
# Assistant interrompu (sortie en plein milieu) : à la relance, animation et
# assistant reprennent depuis le début. Une fois terminé : plus d'assistant.
# Captures dans output/firstrun-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/firstrun-test
cd output/firstrun-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_FIRSTRUN=1 LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# 1. Démarrage puis assistant abandonné à l'étape « Confort » (thème changé).
S="100:shot:01-boot-tuiles.bmp 500:shot:02-boot-vague.bmp 900:shot:03-boot-logo.bmp 1300:shot:04-boot-nom.bmp"
S+=" 1650:shot:05-boot-fin.bmp 2400:shot:06-bienvenue.bmp"
S+=" 2500:ok 3000:shot:07-theme.bmp 3100:right 3300:right 3900:shot:08-theme-change.bmp"
S+=" 4000:ok 4600:shot:09-confort.bmp 4700:quit"
run "$S"

# 2. Relance : de nouveau l'animation puis l'assistant depuis le début.
S="500:shot:10-relance-boot.bmp 2400:shot:11-relance-bienvenue.bmp"
S+=" 2500:ok 3000:ok 3600:shot:12-confort.bmp 3700:right"
S+=" 3900:down 4000:down 4100:down 4200:down 4600:ok 5400:shot:13-pret.bmp"
S+=" 5500:ok 6600:shot:14-accueil.bmp 6700:quit"
run "$S"

# 3. Relance : directement l'accueil, réglages conservés.
run "1200:shot:15-relance-accueil.bmp 1300:quit"
node ../../scripts/contact-sheet.js . planche.png >/dev/null
