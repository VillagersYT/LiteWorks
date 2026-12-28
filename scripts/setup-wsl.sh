#!/usr/bin/env bash
# Installe la chaîne de compilation LiteWorks dans WSL Ubuntu.
# Usage (dans WSL) : bash scripts/setup-wsl.sh
set -euo pipefail

sudo apt-get update
sudo apt-get install -y \
  build-essential \
  gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib \
  libsdl2-dev \
  imagemagick \
  nodejs npm

echo
echo "Versions :"
arm-none-eabi-gcc --version | head -n1
g++ --version | head -n1
sdl2-config --version
node --version
echo
echo "Prêt. Depuis /mnt/f/LiteWorks : make sim && make run-sim  (simulateur), make (calculatrice)."
