#include "apps/clock_app.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

void ClockApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  float r = size * 0.42f;
  c.strokeCircle(cx, cy, r, size * 0.07f, 0xFFFF, alpha);
  c.fillCapsule(cx, cy, cx, cy - r * 0.62f, size * 0.045f, 0xFFFF, alpha);
  c.fillCapsule(cx, cy, cx + r * 0.45f, cy + r * 0.2f, size * 0.045f, 0xFFFF, alpha);
  c.fillCircle(cx, cy, size * 0.06f, 0xFFFF, alpha);
}

void ClockApp::enter(Shell& shell) {
  m_settings = &shell.clockSettings();
  m_face.reset(shell.clock().now(), *m_settings);
}

bool ClockApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  if (in.confirm() || in.pressed(Key::Back)) {
    shell.closeApp();
    return true;
  }
  return m_face.update(shell.clock().now(), dtMs);
}

void ClockApp::draw(Canvas& c, const Palette& p) const {
  if (m_settings->panel == 2) {
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000);
  } else {
    drawBackdrop(c, p);
  }
  m_face.draw(c, p, kScreenRect, false);
}

}  // namespace lw
