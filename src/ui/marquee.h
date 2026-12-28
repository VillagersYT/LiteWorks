#pragma once

#include "core/canvas.h"
#include "core/mathx.h"

namespace lw {

// Texte sur une largeur limitée, centré en cx. S'il dépasse : arrêt au début,
// défilement jusqu'à la fin, arrêt, retour au début, et ainsi de suite
// (`ms` : temps écoulé depuis l'affichage du texte). Le texte est découpé à
// la largeur donnée.
inline void drawMarquee(Canvas& c, const char* text, float cx, int y, int width, int scale, Color color,
                        uint8_t a, float ms) {
  int w = Canvas::textWidth(text, scale);
  if (w <= width) {
    c.drawTextCentered(text, (int)cx, y, scale, color, a);
    return;
  }
  const float pause = 1300.0f, speed = 0.028f * (float)scale;  // px par ms
  float over = (float)(w - width) + 2.0f;
  float scroll = over / speed, cycle = pause + scroll + pause;
  float t = ms - (float)ifloor(ms / cycle) * cycle;
  float off = t < pause ? 0.0f : (t < pause + scroll ? (t - pause) * speed : over);
  int x0 = (int)(cx - (float)width / 2.0f);
  Rect saved = c.clip();
  c.setClip(Rect{x0, y - 2, width, 8 * scale + 4}.intersected(saved));
  c.drawText(text, x0 - (int)off, y, scale, color, a);
  c.setClip(saved);
}

}  // namespace lw
