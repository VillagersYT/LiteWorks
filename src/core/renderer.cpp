#include "core/renderer.h"

#include "platform/platform.h"

namespace lw {

static Color s_strip[kScreenWidth * Renderer::kStripHeight];

void Renderer::render(Drawable& scene, const Rect& dirty) {
  Rect area = dirty.intersected(kScreenRect);
  if (area.empty()) return;
  for (int y = area.y; y < area.y + area.h; y += kStripHeight) {
    Rect strip{area.x, y, area.w, min(kStripHeight, area.y + area.h - y)};
    Canvas canvas(s_strip, strip);
    scene.draw(canvas);
    if (strip.x == 0 && strip.w == kScreenWidth) {
      pushChanged(strip, s_strip);
    } else {
      platform::pushRect(strip, s_strip);
    }
  }
  m_valid = area.x == 0 && area.y == 0 && area.w == kScreenWidth && area.h == kScreenHeight ? true : m_valid;
}

// Empreinte FNV-1a d'un segment de ligne, deux pixels par mot de 32 bits.
static uint32_t hashSegment(const Color* pixels) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < Renderer::kSegmentWidth; i += 2) {
    h ^= pixels[i] | ((uint32_t)pixels[i + 1] << 16);
    h *= 16777619u;
  }
  return h;
}

void Renderer::pushChanged(const Rect& strip, const Color* pixels) {
  // Segments modifiés de chaque ligne : de first à last inclus (-1 si aucun).
  int first[kStripHeight], last[kStripHeight];
  for (int row = 0; row < strip.h; row++) {
    first[row] = last[row] = -1;
    const Color* line = pixels + row * kScreenWidth;
    uint32_t* stored = m_hashes[strip.y + row];
    for (int s = 0; s < kSegments; s++) {
      uint32_t h = hashSegment(line + s * kSegmentWidth);
      if (m_valid && h == stored[s]) continue;
      stored[s] = h;
      if (first[row] < 0) first[row] = s;
      last[row] = s;
    }
  }

  // Lignes consécutives entièrement modifiées : un seul envoi (le tampon est
  // contigu). Sinon, envoi ligne par ligne de la plage modifiée.
  int row = 0;
  while (row < strip.h) {
    if (first[row] < 0) {
      row++;
      continue;
    }
    if (first[row] == 0 && last[row] == kSegments - 1) {
      int end = row + 1;
      while (end < strip.h && first[end] == 0 && last[end] == kSegments - 1) end++;
      platform::pushRect(Rect{0, strip.y + row, kScreenWidth, end - row}, pixels + row * kScreenWidth);
      row = end;
      continue;
    }
    int x = first[row] * kSegmentWidth, w = (last[row] - first[row] + 1) * kSegmentWidth;
    platform::pushRect(Rect{x, strip.y + row, w, 1}, pixels + row * kScreenWidth + x);
    row++;
  }
}

}  // namespace lw
