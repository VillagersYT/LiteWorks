#include "apps/time_app.h"

#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

// --- Outils communs ---------------------------------------------------------

static void put2(char*& q, uint32_t v) {
  *q++ = (char)('0' + v / 10 % 10);
  *q++ = (char)('0' + v % 10);
}

static void putInt(char*& q, uint32_t v) {
  char d[10];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0);
  while (n > 0) *q++ = d[--n];
}

static void putText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}

// « 1:02:03 » ou « 02:03 » (sans les heures si nulles).
static void formatDuration(char* out, uint32_t ms, bool forceHours) {
  uint32_t s = ms / 1000, h = s / 3600, m = s / 60 % 60;
  char* q = out;
  if (h > 0 || forceHours) {
    putInt(q, h);
    *q++ = ':';
  }
  put2(q, m);
  *q++ = ':';
  put2(q, s % 60);
  *q = 0;
}

// « 02:03.45 » (temps de tour).
static void formatHundredths(char* out, uint32_t ms) {
  formatDuration(out, ms, false);
  char* q = out;
  while (*q) q++;
  *q++ = '.';
  put2(q, ms / 10 % 100);
  *q = 0;
}

// Gros chiffres lisses centrés, avec un complément plus petit à droite.
static void drawBigTime(Canvas& c, const Palette& p, const char* main, const char* small, int y, Color color) {
  FontStyle font = c.font();
  c.setFont(FontStyle::Smooth);
  int scale = Canvas::textWidth(main, 6) + (small ? Canvas::textWidth(small, 3) + 6 : 0) > 280 ? 5 : 6;
  int w = Canvas::textWidth(main, scale), ws = small ? Canvas::textWidth(small, scale / 2) + 6 : 0;
  int x = 160 - (w + ws) / 2;
  c.drawText(main, x, y, scale, color);
  if (small) c.drawText(small, x + w + 6, y + 7 * scale - 7 * (scale / 2), scale / 2, p.textDim);
  c.setFont(font);
}

static void drawHints(Canvas& c, const Palette& p, const char* line1, const char* line2) {
  c.drawTextCentered(line1, 160, 208, 1, p.text, 220);
  if (line2) c.drawTextCentered(line2, 160, 222, 1, p.textDim);
}

// --- App --------------------------------------------------------------------

void TimeApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  float r = size * 0.42f;
  c.strokeCircle(cx, cy, r, size * 0.07f, 0xFFFF, alpha);
  c.fillCapsule(cx, cy, cx, cy - r * 0.62f, size * 0.045f, 0xFFFF, alpha);
  c.fillCapsule(cx, cy, cx + r * 0.45f, cy + r * 0.2f, size * 0.045f, 0xFFFF, alpha);
  c.fillCircle(cx, cy, size * 0.06f, 0xFFFF, alpha);
}

void TimeApp::enter(Shell& shell) {
  m_stopwatch = &shell.stopwatch();
  m_timer = &shell.countdownTimer();
  if (!m_menuReady) {
    m_menuItems[0] = SettingItem::button("Minuteur", kMenuTimer);
    m_menuItems[1] = SettingItem::button("Chronomètre", kMenuStopwatch);
    m_menu.setViewport(40, 204);
    m_menuReady = true;
  }
  openMode(shell, Mode::Menu, false);
}

void TimeApp::openMode(Shell& shell, Mode mode, bool keepCursor) {
  (void)shell;
  m_mode = mode;
  m_modeMs = 0;
  switch (mode) {
    case Mode::Menu:
      m_menu.setItems(m_menuItems, 2, keepCursor);
      break;
    case Mode::Timer: {
      TimeValue t;
      uint32_t s = m_timer->duration() / 1000;
      t.hour = (int)(s / 3600);
      t.minute = (int)(s / 60 % 60);
      t.second = (int)(s % 60);
      m_editor.open(t);
      m_now = platform::millis();
      break;
    }
    case Mode::Stopwatch:
      m_now = platform::millis();
      break;
  }
}

bool TimeApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  bool redraw = m_modeMs < 400.0f;
  m_modeMs += (float)dtMs;
  switch (m_mode) {
    case Mode::Menu: {
      SettingsList::Result r = m_menu.update(in, dtMs);
      if (r.action >= kMenuTimer && r.action <= kMenuStopwatch) {
        openMode(shell, (Mode)r.action, true);
        return true;
      }
      if (in.pressed(Key::Back) && !r.consumedBack) {
        finish(shell);
        return true;
      }
      return redraw || r.redraw;
    }
    case Mode::Timer: {
      m_now = platform::millis();
      if (m_timer->state() == CountdownTimer::State::Idle) {
        TimeEditor::Result r = m_editor.update(in, dtMs, redraw);
        if (r == TimeEditor::Result::Validated) {
          TimeValue t = m_editor.value();
          m_timer->start(m_now, (uint32_t)(t.hour * 3600 + t.minute * 60 + t.second) * 1000);
          return true;
        }
        if (r == TimeEditor::Result::Cancelled) {
          openMode(shell, Mode::Menu, true);
          return true;
        }
        return redraw;
      }
      if (in.pressed(Key::Back)) {
        openMode(shell, Mode::Menu, true);  // continue en fond
        return true;
      }
      if (in.confirm()) m_timer->togglePause(m_now);
      if (in.pressed(Key::Backspace)) m_timer->reset();
      return true;  // compte qui défile
    }
    case Mode::Stopwatch: {
      m_now = platform::millis();
      if (in.pressed(Key::Back)) {
        openMode(shell, Mode::Menu, true);
        return true;
      }
      if (in.confirm()) m_stopwatch->toggle(m_now);
      if (in.pressed(Key::Right)) m_stopwatch->lap(m_now);
      if ((in.pressed(Key::Backspace) || in.pressed(Key::Left)) && !m_stopwatch->running()) m_stopwatch->reset();
      return m_stopwatch->running() || in.any() || redraw;
    }
  }
  return redraw;
}

void TimeApp::draw(Canvas& c, const Palette& p) const {
  switch (m_mode) {
    case Mode::Menu: {
      drawBackdrop(c, p);
      float o = saturate(m_modeMs / 220.0f);
      c.drawText("Temps", 18, 14, 2, p.text, alpha(o));
      m_menu.draw(c, p, o);
      c.drawTextCentered("↑↓ choisir   OK ouvrir   Retour : quitter", 160, 222, 1, p.textDim, alpha(o * 0.9f));
      return;
    }
    case Mode::Timer:
      drawTimer(c, p);
      return;
    case Mode::Stopwatch:
      drawStopwatch(c, p);
      return;
  }
}

// --- Chronomètre ------------------------------------------------------------

void TimeApp::drawStopwatch(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  c.drawText("Chronomètre", 18, 14, 2, p.text);
  uint32_t ms = m_stopwatch->elapsed(m_now);
  float o = saturate(m_modeMs / 250.0f);
  drawGlass(c, p, 20, 44, 280, 82, -1, o);
  char main[16], small[4];
  formatDuration(main, ms, false);
  char* q = small;
  *q++ = '.';
  put2(q, ms / 10 % 100);
  *q = 0;
  drawBigTime(c, p, main, small, 64, m_stopwatch->running() ? p.accent : p.text);

  // Derniers tours : temps total et écart avec le précédent.
  int count = m_stopwatch->lapCount();
  for (int k = 0; k < 4 && k < count; k++) {
    int i = count - 1 - k;
    uint32_t total = m_stopwatch->lapTime(i), split = total - (i > 0 ? m_stopwatch->lapTime(i - 1) : 0);
    char line[48], a[16], b[16];
    formatHundredths(a, total);
    formatHundredths(b, split);
    q = line;
    putText(q, "Tour ");
    putInt(q, (uint32_t)(i + 1));
    putText(q, "   ");
    putText(q, a);
    putText(q, "   +");
    putText(q, b);
    *q = 0;
    c.drawTextCentered(line, 160, 136 + k * 16, 1, k == 0 ? p.text : p.textDim);
  }
  if (count == 0) c.drawTextCentered(m_stopwatch->running() ? "→ : enregistrer un tour" : "", 160, 150, 1, p.textDim);
  drawHints(c, p, m_stopwatch->running() ? "OK : pause   → : tour" : "OK : démarrer   Suppr : remise à zéro",
            "Il continue quand vous quittez l'app.");
}

// --- Minuteur ---------------------------------------------------------------

void TimeApp::drawTimer(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  c.drawText("Minuteur", 18, 14, 2, p.text);
  float o = saturate(m_modeMs / 250.0f);
  CountdownTimer::State state = m_timer->state();
  if (state == CountdownTimer::State::Idle) {
    drawGlass(c, p, 14, 44, 292, 150, -1, o);
    c.drawTextCentered("Durée", 160, 54, 1, p.textDim, alpha(o));
    m_editor.draw(c, p, 160, 70, o);
    drawHints(c, p, "←→ case   ↑↓ valeur   0-9 saisir", "OK : lancer   Retour : menu");
    return;
  }

  // Cadran de 60 graduations qui s'éteignent avec le temps restant.
  uint32_t left = m_timer->remaining(m_now), total = m_timer->duration();
  float fraction = total > 0 ? (float)left / (float)total : 0.0f;
  float cx = 160, cy = 112, R = 74;
  drawGlass(c, p, cx - R - 12, cy - R - 12, 2 * R + 24, 2 * R + 24, R + 12, o);
  int lit = (int)(fraction * 60.0f + 0.999f);
  for (int i = 0; i < 60; i++) {
    float a = (float)i * (kPi / 30.0f), sx = fsin(a), sy = -fcos(a);
    bool on = i < lit;
    c.fillCapsule(cx + sx * R * 0.86f, cy + sy * R * 0.86f, cx + sx * R, cy + sy * R, i % 5 == 0 ? 1.6f : 1.1f,
                  on ? p.accent : p.textDim, on ? 255 : 70);
  }
  char text[16];
  formatDuration(text, left + 999, false);  // arrondi à la seconde supérieure
  FontStyle font = c.font();
  c.setFont(FontStyle::Smooth);
  int scale = Canvas::textWidth(text, 4) > 2 * R * 0.8f ? 3 : 4;
  c.drawTextCentered(text, (int)cx, (int)cy - 4 * scale, scale, state == CountdownTimer::State::Paused ? p.textDim : p.text);
  c.setFont(font);
  if (state == CountdownTimer::State::Paused) c.drawTextCentered("En pause", (int)cx, (int)cy + 22, 1, p.accent);
  drawHints(c, p, state == CountdownTimer::State::Paused ? "OK : reprendre   Suppr : annuler"
                                                         : "OK : pause   Suppr : annuler",
            "Il continue quand vous quittez l'app.");
}

}  // namespace lw
