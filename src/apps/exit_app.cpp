#include "apps/exit_app.h"

namespace lw {

void ExitApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // Porte entrouverte et flèche qui en sort.
  float w = size * 0.42f, h = size * 0.72f, x = cx - size * 0.36f, y = cy - h * 0.5f;
  c.strokeRoundRect(x, y, w, h, size * 0.05f, size * 0.07f, 0xFFFF, alpha);
  c.fillCircle(x + w * 0.72f, cy + size * 0.03f, size * 0.045f, 0xFFFF, alpha);
  float ax = cx - size * 0.02f, bx = cx + size * 0.4f, t = size * 0.05f;
  c.fillCapsule(ax, cy, bx, cy, t, 0xFFFF, alpha);
  c.fillCapsule(bx, cy, bx - size * 0.15f, cy - size * 0.15f, t, 0xFFFF, alpha);
  c.fillCapsule(bx, cy, bx - size * 0.15f, cy + size * 0.15f, t, 0xFFFF, alpha);
}

}  // namespace lw
