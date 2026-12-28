#pragma once

#include <stdint.h>

#include "core/color.h"

namespace lw {

// Fond d'écran 320x240 lu en place dans la mémoire flash (données externes),
// sous l'un des formats de la section THEM (docs/format-donnees.md).
enum ImageFormat : uint8_t {
  kImageRaw = 0,  // RGB565, 2 octets par pixel (153 600 octets)
  kImageBc1 = 1,  // blocs 4x4 compressés, 4 bits par pixel (38 400 octets)
};

// Taille en octets d'une image 320x240 dans ce format (0 : format inconnu).
uint32_t imageBytes(uint8_t format);

struct Image {
  const uint8_t* data = nullptr;
  uint8_t format = kImageRaw;

  explicit operator bool() const { return data != nullptr; }
  Color pixel(int x, int y) const;  // sans voile (miniatures)
};

// Décode le rectangle [x0, x1) x [y0, y1) de l'image BC1 `data` dans `out`
// (`stride` pixels entre deux lignes), avec le voile `veilA32` (0..32) du
// dégradé top -> bottom appliqué aux couleurs de chaque bloc. Identique au
// bit près à Image565.decodeBc1 (web/js/lib/image565.js).
void decodeBc1(const uint8_t* data, Rgb top, Rgb bottom, uint32_t veilA32, int x0, int y0, int x1, int y1,
               Color* out, int stride);

}  // namespace lw
