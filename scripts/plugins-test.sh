#!/usr/bin/env bash
# Bibliothèque + plugins : données externes LWPK avec 4 thèmes de library/ et
# les plugins d'exemple, comme le site les produit. Accueil, plugins,
# Paramètres > Extensions, thème de la bibliothèque appliqué.
# Captures dans output/plugins-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
OUT=output/plugins-test
rm -rf "$OUT" && mkdir -p "$OUT/themes"
for t in arcane spy-x-family le-voyage-de-chihiro your-name; do cp -r "library/themes/$t" "$OUT/themes/"; done
node scripts/pack-themes.js "$OUT/themes" "$OUT/themes.bin" >/dev/null
node scripts/pack-plugins.js "$OUT/data.bin" "$OUT/themes.bin" plugins/exemples/*.lsc >/dev/null
cd "$OUT"
export SDL_VIDEODRIVER=offscreen LW_THEMES=data.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Accueil : Minuteur, Maths, Python, Outils, Mini-jeux, 4 plugins, Paramètres, Quitter.
S="1500:shot:01-accueil.bmp"
# Plugins 6 à 9 (touche 6, puis →) : capture de chacun.
S+=" 1600:6 3000:6 4200:shot:02-plugin-1.bmp 4300:back"
S+=" 5000:right 6300:ok 7500:shot:03-plugin-2.bmp 7600:ok 8000:right 8600:shot:04-plugin-2-jeu.bmp 8700:back 9000:back 9300:back"
S+=" 10000:right 11300:ok 12500:shot:05-plugin-3.bmp 12600:ok 13200:shot:06-plugin-3-ok.bmp 13300:back 13900:back"
S+=" 14500:right 15300:ok 16500:shot:07-plugin-4.bmp 16600:back"
# Paramètres (10e tuile : → depuis le plugin 4, OK) > Extensions ; puis Thèmes.
S+=" 17300:right 18600:ok 19600:shot:08-parametres.bmp 19700:down 19800:ok"
# Les plugins sont en fin de liste : ↑ depuis la 1re ligne.
for i in $(seq 0 4); do S+=" $((20300 + i * 100)):up"; done
S+=" 21700:shot:09-extensions-plugins.bmp 21800:back"
for i in $(seq 0 2); do S+=" $((22300 + i * 100)):up"; done
S+=" 22700:ok 23500:shot:10-themes.bmp 23600:down 23700:ok 24900:shot:11-theme-applique.bmp 25000:back 25500:back"
S+=" 26500:shot:12-accueil-theme.bmp 26600:quit"
run "$S"
