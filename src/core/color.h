#pragma once

#include <stdint.h>

#include "core/mathx.h"

namespace lw {

// Écran NumWorks : RGB565.
using Color = uint16_t;
// Couleur « haute précision » 0xRRGGBB, utilisée pour les thèmes et dégradés.
using Rgb = uint32_t;

constexpr Color toColor(Rgb c) {
  return (Color)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c & 0xFF) >> 3));
}

constexpr Color rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (Color)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Mélange src sur dst. a32 : 0 (dst) .. 32 (src).
inline Color blend(Color dst, Color src, uint32_t a32) {
  uint32_t fg = (src | ((uint32_t)src << 16)) & 0x07E0F81Fu;
  uint32_t bg = (dst | ((uint32_t)dst << 16)) & 0x07E0F81Fu;
  uint32_t r = ((((fg - bg) * a32) >> 5) + bg) & 0x07E0F81Fu;
  return (Color)(r | (r >> 16));
}

inline Color mix(Color a, Color b, float t) {
  return blend(a, b, (uint32_t)(saturate(t) * 32.0f + 0.5f));
}

inline Rgb mixRgb(Rgb a, Rgb b, float t) {
  t = saturate(t);
  Rgb out = 0;
  for (int shift = 0; shift <= 16; shift += 8) {
    float ca = (float)((a >> shift) & 0xFF);
    float cb = (float)((b >> shift) & 0xFF);
    out |= (Rgb)(ca + (cb - ca) * t + 0.5f) << shift;
  }
  return out;
}

// Alpha 0..255 depuis une opacité flottante.
inline uint8_t alpha(float t) { return (uint8_t)(saturate(t) * 255.0f + 0.5f); }

inline Rgb makeRgb(int r, int g, int b) {
  return (Rgb)((clamp(r, 0, 255) << 16) | (clamp(g, 0, 255) << 8) | clamp(b, 0, 255));
}

// Teinte en degrés [0, 360), saturation et valeur dans [0, 1].
struct Hsv {
  float h, s, v;
};

inline Rgb hsvToRgb(Hsv c) {
  float h = c.h - 360.0f * (float)ifloor(c.h / 360.0f);
  float s = saturate(c.s), v = saturate(c.v);
  float sector = h / 60.0f;
  int i = ifloor(sector);
  float f = sector - (float)i;
  float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  float r, g, b;
  switch (i % 6) {
    case 0: r = v, g = t, b = p; break;
    case 1: r = q, g = v, b = p; break;
    case 2: r = p, g = v, b = t; break;
    case 3: r = p, g = q, b = v; break;
    case 4: r = t, g = p, b = v; break;
    default: r = v, g = p, b = q; break;
  }
  return makeRgb((int)(r * 255 + 0.5f), (int)(g * 255 + 0.5f), (int)(b * 255 + 0.5f));
}

inline Hsv rgbToHsv(Rgb c) {
  float r = ((c >> 16) & 0xFF) / 255.0f, g = ((c >> 8) & 0xFF) / 255.0f, b = (c & 0xFF) / 255.0f;
  float mx = max(r, max(g, b)), mn = min(r, min(g, b)), d = mx - mn;
  float h = 0;
  if (d > 0) {
    if (mx == r) h = 60.0f * ((g - b) / d);
    else if (mx == g) h = 60.0f * ((b - r) / d + 2.0f);
    else h = 60.0f * ((r - g) / d + 4.0f);
    if (h < 0) h += 360.0f;
  }
  return Hsv{h, mx > 0 ? d / mx : 0.0f, mx};
}

}  // namespace lw
