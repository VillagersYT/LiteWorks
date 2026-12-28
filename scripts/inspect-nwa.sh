#!/usr/bin/env bash
# Vérifie le .nwa : symboles requis, imports EADK, taille des sections.
set -uo pipefail
cd "$(dirname "$0")/.."
NWA=output/device/liteworks.nwa
echo "== Symboles requis"
arm-none-eabi-nm "$NWA" | grep -E " (main|eadk_app_name|eadk_app_icon|eadk_api_level)$"
echo "== Symboles non résolus (fournis par le système)"
arm-none-eabi-nm -u "$NWA"
echo "== Sections"
arm-none-eabi-size -A "$NWA" | grep -vE "^\.(comment|ARM\.attributes|debug)" | awk 'NF==3 && $2>0'
echo "== Constructeurs globaux (doit être vide)"
arm-none-eabi-readelf -S "$NWA" | grep -E "init_array|ctors" || echo "aucun"
