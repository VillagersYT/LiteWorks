#include "apps/arena_app.h"

#include "ui/backdrop.h"

namespace lw {

void ArenaApp::enter(Shell& shell) {
  if (!live()) m_app = m_info.create(AppArena::acquire(this));
  m_done = false;
  m_app->embedIn(&m_done);
  m_app->enter(shell);
}

bool ArenaApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  if (!live()) return false;
  bool r = m_app->update(shell, in, dtMs);
  if (m_done) {
    // L'app a fini (Retour depuis son menu) : elle reste dans la réserve, et
    // se dessine encore pendant la fermeture.
    m_done = false;
    finish(shell);
    return true;
  }
  return r;
}

void ArenaApp::draw(Canvas& c, const Palette& p) const {
  if (live()) {
    m_app->draw(c, p);
  } else {
    drawBackdrop(c, p);
  }
}

}  // namespace lw
