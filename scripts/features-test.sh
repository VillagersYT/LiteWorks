#!/usr/bin/env bash
# Nouveautés v0.5 : touches 1-9 de l'accueil, suppression / restauration de
# thème, À propos épuré, logos. Captures dans output/features-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/features-test
cd output/features-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Touche 2 : glisse jusqu'à Maths (sans ouvrir) ; 6 deux fois : ouvre Paramètres.
S="1500:2 2100:shot:01-touche-2-maths.bmp 2200:6 3200:6 4100:shot:02-parametres.bmp"
# Paramètres > Thèmes ; Suppr sur Apothicaire ; Supprimer.
S+=" 4200:ok 5000:shot:03-themes.bmp 5100:suppr 5500:shot:04-confirmation.bmp"
S+=" 5600:right 5800:shot:05-choix-supprimer.bmp 5900:ok 6500:shot:06-supprime.bmp"
# Retour : bouton « Restaurer les thèmes supprimés » dans Paramètres.
S+=" 6600:back 7200:shot:07-restaurer.bmp 7300:down 7400:ok 8000:shot:08-restaure.bmp"
# À propos (tout en bas).
for i in $(seq 0 25); do S+=" $((8100 + i * 100)):down"; done
S+=" 9800:ok 11200:shot:09-apropos.bmp 11300:back 11600:back"
# HOME : retour à la 1re app.
S+=" 12200:home 12800:shot:10-home.bmp 12900:quit"
run "$S"
