#!/usr/bin/env bash
# Obfuscation du .nwa (objet relocalisable) : renomme tous les symboles DEFINIS
# en noms opaques. Les relocations referencent les symboles par index, on ne peut
# donc pas les supprimer sans casser l'edition de liens finale par nwlink ; on les
# rend juste illisibles. Conserves tels quels :
#   - main, eadk_app_name, eadk_app_icon, eadk_api_level (exiges par nwlink)
#   - les imports eadk_* (symboles INDEFINIS, apparies par nom au firmware)
# A verifier ensuite avec `make verify-nwa` (nwa-elf).
set -euo pipefail

NWA="${1:?usage: obfuscate-nwa.sh <fichier.nwa>}"
NM="${NM:-arm-none-eabi-nm}"
OBJCOPY="${OBJCOPY:-arm-none-eabi-objcopy}"
STRIP="${STRIP:-arm-none-eabi-strip}"

KEEP='^(main|eadk_app_name|eadk_app_icon|eadk_api_level)$'
MAP="$(mktemp)"
trap 'rm -f "$MAP"' EXIT

# --defined-only : ne touche jamais aux imports eadk_* (symboles U, indefinis).
"$NM" --defined-only "$NWA" | awk '{print $NF}' \
  | grep -vE "$KEEP" | grep -v '^eadk_' | sort -u \
  | awk '{printf "%s z%x\n", $0, NR-1}' > "$MAP"

N=$(wc -l < "$MAP" | tr -d ' ')

"$OBJCOPY" --redefine-syms="$MAP" "$NWA"
# Retire le DWARF eventuel et les symboles non requis par les relocations.
"$STRIP" --strip-debug --strip-unneeded \
  -K main -K eadk_app_name -K eadk_app_icon -K eadk_api_level "$NWA"

echo "OBFUSC  $NWA : $N symboles renommes en noms opaques"
