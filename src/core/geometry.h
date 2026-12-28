#pragma once

#include "core/mathx.h"

namespace lw {

constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 240;

struct Rect {
  int x, y, w, h;

  bool empty() const { return w <= 0 || h <= 0; }

  bool contains(const Rect& o) const {
    return o.x >= x && o.y >= y && o.x + o.w <= x + w && o.y + o.h <= y + h;
  }
  Rect intersected(const Rect& o) const {
    int x0 = max(x, o.x), y0 = max(y, o.y);
    int x1 = min(x + w, o.x + o.w), y1 = min(y + h, o.y + o.h);
    return Rect{x0, y0, x1 - x0, y1 - y0};
  }
};

constexpr Rect kScreenRect{0, 0, kScreenWidth, kScreenHeight};

// `area` privée de `hole` : jusqu'à 4 rectangles (haut, bas, gauche, droite)
// écrits dans out ; renvoie leur nombre. Trou vide : `area` seule.
inline int subtractRect(const Rect& area, const Rect& hole, Rect out[4]) {
  Rect h = hole.intersected(area);
  if (h.empty()) {
    out[0] = area;
    return area.empty() ? 0 : 1;
  }
  int n = 0;
  Rect parts[4] = {
      {area.x, area.y, area.w, h.y - area.y},                                   // haut
      {area.x, h.y + h.h, area.w, area.y + area.h - (h.y + h.h)},               // bas
      {area.x, h.y, h.x - area.x, h.h},                                         // gauche
      {h.x + h.w, h.y, area.x + area.w - (h.x + h.w), h.h},                     // droite
  };
  for (const Rect& r : parts) {
    if (!r.empty()) out[n++] = r;
  }
  return n;
}

struct RectF {
  float x, y, w, h;
};

inline RectF lerp(const RectF& a, const RectF& b, float t) {
  return RectF{lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.w, b.w, t), lerp(a.h, b.h, t)};
}

}  // namespace lw
