#!/usr/bin/env bash
# Aperçu des thèmes de la bibliothèque sur la calculatrice simulée : par lots
# de 4 (limite de 8 images), chaque thème appliqué puis l'accueil capturé.
# Captures dans output/library-test/ (planche.png). LW_LIB_SETTINGS=1 : capture
# aussi la liste des Paramètres (lisibilité du texte sur le verre).
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
OUT=output/library-test
rm -rf "$OUT" && mkdir -p "$OUT"
mapfile -t ALL < <(cd library/themes && ls -d */ | sed 's#/##' | grep -v '^_')
batch=0
for ((i = 0; i < ${#ALL[@]}; i += 4)); do
  dir="$OUT/lot$batch" && mkdir -p "$dir/themes"
  for t in "${ALL[@]:i:4}"; do cp -r "library/themes/$t" "$dir/themes/"; done
  n=$(ls "$dir/themes" | wc -l)
  node scripts/pack-themes.js "$dir/themes" "$dir/data.bin" >/dev/null
  # Paramètres = 7e tuile (touche 7, sans Horloge ni plugins) ; dans Paramètres, Thèmes
  # est la 1re ligne (OK l'ouvre) ; les thèmes de la bibliothèque suivent les
  # 5 intégrés.
  S=""
  T=1500
  for ((k = 0; k < n; k++)); do
    # 1er passage : 9 puis → glisse jusqu'à Paramètres ; ensuite on y est déjà.
    if ((k == 0)); then S+=" $T:8"; fi
    S+=" $((T + 2300)):ok $((T + 3400)):ok"
    T=$((T + 4400))
    # La liste s'ouvre sur le thème courant : on remonte en haut d'abord.
    for ((d = 0; d < 10; d++)); do S+=" $T:up"; T=$((T + 100)); done
    for ((d = 0; d < 5 + k; d++)); do S+=" $T:down"; T=$((T + 100)); done
    S+=" $T:ok $((T + 1300)):back"
    if [[ -n "${LW_LIB_SETTINGS:-}" ]]; then S+=" $((T + 2500)):shot:lot${batch}-$k-p.bmp"; T=$((T + 1300)); fi
    S+=" $((T + 1800)):back $((T + 3000)):shot:lot${batch}-$k.bmp"
    T=$((T + 3100))
  done
  S+=" $T:quit"
  (cd "$dir" && SDL_VIDEODRIVER=offscreen LW_THEMES=data.bin LW_STORAGE=storage.bin LW_SCRIPT="$S" \
    timeout 400 ../../sim/liteworks | grep -c Capture >/dev/null || true)
  mv "$dir"/*.bmp "$OUT/" 2>/dev/null || true
  batch=$((batch + 1))
done
node scripts/contact-sheet.js "$OUT" "$OUT/planche.png"
