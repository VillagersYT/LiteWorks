#!/usr/bin/env bash
# Données externes installées sur la calculatrice (output/liteworks-data.bin) :
# thèmes de base (themes/) + thèmes choisis dans la bibliothèque, sans plugin.
# Usage : bash scripts/device-data.sh [identifiant-de-library/themes ...]
#   ex. bash scripts/device-data.sh moi-quand-je-me-reincarne-en-slime
set -euo pipefail
cd "$(dirname "$0")/.."
DIR=output/device-data
rm -rf "$DIR" && mkdir -p "$DIR/themes"
for t in themes/*/; do cp -r "$t" "$DIR/themes/"; done
for id in "$@"; do
  [ -f "library/themes/$id/theme.ini" ] || { echo "Thème inconnu : $id" >&2; exit 1; }
  cp -r "library/themes/$id" "$DIR/themes/"
done
node scripts/pack-themes.js "$DIR/themes" output/liteworks-data.bin
