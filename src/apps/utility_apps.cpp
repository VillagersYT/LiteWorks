#include "apps/utility_apps.h"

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

// --- Chronomètre ------------------------------------------------------------

void StopwatchApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  float r = size * 0.36f, y = cy + size * 0.06f;
  c.strokeCircle(cx, y, r, size * 0.07f, 0xFFFF, alpha);
  c.fillRoundRect(cx - size * 0.07f, y - r - size * 0.17f, size * 0.14f, size * 0.1f, size * 0.03f, 0xFFFF, alpha);
  c.fillCapsule(cx + r * 0.75f, y - r * 0.75f, cx + r * 0.95f, y - r * 0.95f, size * 0.04f, 0xFFFF, alpha);
  c.fillCapsule(cx, y, cx + r * 0.45f, y - r * 0.55f, size * 0.045f, 0xFFFF, alpha);
  c.fillCircle(cx, y, size * 0.055f, 0xFFFF, alpha);
}

void StopwatchApp::enter(Shell& shell) {
  m_watch = &shell.stopwatch();
  m_now = platform::millis();
  m_elapsed = 0;
}

bool StopwatchApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  m_now = platform::millis();
  m_elapsed += (float)dtMs;
  if (in.pressed(Key::Back)) {
    finish(shell);
    return true;
  }
  if (in.confirm()) m_watch->toggle(m_now);
  if (in.pressed(Key::Right)) m_watch->lap(m_now);
  if ((in.pressed(Key::Backspace) || in.pressed(Key::Left)) && !m_watch->running()) m_watch->reset();
  return m_watch->running() || in.any() || m_elapsed < 400.0f;
}

void StopwatchApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  c.drawText("Chronomètre", 18, 14, 2, p.text);
  uint32_t ms = m_watch->elapsed(m_now);
  float o = saturate(m_elapsed / 250.0f);
  drawGlass(c, p, 20, 44, 280, 82, -1, o);
  char main[16], small[4];
  formatDuration(main, ms, false);
  char* q = small;
  *q++ = '.';
  put2(q, ms / 10 % 100);
  *q = 0;
  drawBigTime(c, p, main, small, 64, m_watch->running() ? p.accent : p.text);

  // Derniers tours : temps total et écart avec le précédent.
  int count = m_watch->lapCount();
  for (int k = 0; k < 4 && k < count; k++) {
    int i = count - 1 - k;
    uint32_t total = m_watch->lapTime(i), split = total - (i > 0 ? m_watch->lapTime(i - 1) : 0);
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
  if (count == 0) c.drawTextCentered(m_watch->running() ? "→ : enregistrer un tour" : "", 160, 150, 1, p.textDim);
  drawHints(c, p, m_watch->running() ? "OK : pause   → : tour" : "OK : démarrer   Suppr : remise à zéro",
            "Il continue quand vous quittez l'app.");
}

// --- Minuteur ---------------------------------------------------------------

void TimerApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // Sablier.
  float w = size * 0.32f, h = size * 0.38f;
  c.fillRoundRect(cx - w - size * 0.04f, cy - h - size * 0.06f, 2 * w + size * 0.08f, size * 0.07f, size * 0.03f,
                  0xFFFF, alpha);
  c.fillRoundRect(cx - w - size * 0.04f, cy + h - size * 0.01f, 2 * w + size * 0.08f, size * 0.07f, size * 0.03f,
                  0xFFFF, alpha);
  float t = size * 0.05f;
  c.fillCapsule(cx - w, cy - h, cx, cy, t, 0xFFFF, alpha);
  c.fillCapsule(cx + w, cy - h, cx, cy, t, 0xFFFF, alpha);
  c.fillCapsule(cx - w, cy + h, cx, cy, t, 0xFFFF, alpha);
  c.fillCapsule(cx + w, cy + h, cx, cy, t, 0xFFFF, alpha);
  c.fillCircle(cx, cy + h * 0.65f, size * 0.12f, 0xFFFF, (uint8_t)(alpha * 0.8f));  // sable
}

void TimerApp::enter(Shell& shell) {
  m_timer = &shell.countdownTimer();
  m_now = platform::millis();
  m_elapsed = 0;
  DateTime t{};
  uint32_t s = m_timer->duration() / 1000;
  t.hour = (int)(s / 3600);
  t.minute = (int)(s / 60 % 60);
  t.second = (int)(s % 60);
  m_editor.open(t, false);
}

bool TimerApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  m_now = platform::millis();
  m_elapsed += (float)dtMs;
  bool redraw = m_elapsed < 400.0f;
  CountdownTimer::State state = m_timer->state();
  if (state == CountdownTimer::State::Idle) {
    TimeEditor::Result r = m_editor.update(in, dtMs, redraw);
    if (r == TimeEditor::Result::Validated) {
      DateTime t = m_editor.value();
      m_timer->start(m_now, (uint32_t)(t.hour * 3600 + t.minute * 60 + t.second) * 1000);
      return true;
    }
    if (r == TimeEditor::Result::Cancelled) {
      finish(shell);
      return true;
    }
    return redraw;
  }
  if (in.pressed(Key::Back)) {
    finish(shell);  // continue en fond
    return true;
  }
  if (in.confirm()) m_timer->togglePause(m_now);
  if (in.pressed(Key::Backspace)) m_timer->reset();
  return true;  // compte qui défile
}

void TimerApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  c.drawText("Minuteur", 18, 14, 2, p.text);
  float o = saturate(m_elapsed / 250.0f);
  CountdownTimer::State state = m_timer->state();
  if (state == CountdownTimer::State::Idle) {
    drawGlass(c, p, 14, 44, 292, 150, -1, o);
    c.drawTextCentered("Durée", 160, 54, 1, p.textDim, alpha(o));
    int used = m_editor.draw(c, p, 160, 70, o);
    drawHints(c, p, "←→ case   ↑↓ valeur   0-9 saisir", "OK : lancer   Retour : quitter");
    (void)used;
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
  c.drawTextCentered(text, (int)cx, (int)cy - 4 * scale, scale,
                     state == CountdownTimer::State::Paused ? p.textDim : p.text);
  c.setFont(font);
  if (state == CountdownTimer::State::Paused) c.drawTextCentered("En pause", (int)cx, (int)cy + 22, 1, p.accent);
  drawHints(c, p, state == CountdownTimer::State::Paused ? "OK : reprendre   Suppr : annuler"
                                                         : "OK : pause   Suppr : annuler",
            "Il continue quand vous quittez l'app.");
}

// --- Compte à rebours ---------------------------------------------------------

static const char* const kLabels[] = {"Événement", "Examen", "Bac", "Brevet", "Vacances", "Anniversaire", "Voyage",
                                      "Concert"};
static constexpr int kLabelCount = (int)(sizeof(kLabels) / sizeof(kLabels[0]));

void CountdownApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // Calendrier : reliures, en-tête plein, grille de jours.
  float w = size * 0.7f, h = size * 0.62f, x = cx - w * 0.5f, y = cy - h * 0.42f;
  c.strokeRoundRect(x, y, w, h, size * 0.08f, size * 0.06f, 0xFFFF, alpha);
  c.fillRoundRect(x, y, w, h * 0.28f, size * 0.08f, 0xFFFF, alpha);
  c.fillCapsule(x + w * 0.28f, y - size * 0.07f, x + w * 0.28f, y + size * 0.05f, size * 0.035f, 0xFFFF, alpha);
  c.fillCapsule(x + w * 0.72f, y - size * 0.07f, x + w * 0.72f, y + size * 0.05f, size * 0.035f, 0xFFFF, alpha);
  for (int r = 0; r < 2; r++) {
    for (int k = 0; k < 3; k++) {
      c.fillCircle(x + w * (0.25f + 0.25f * k), y + h * (0.52f + 0.24f * r), size * 0.04f, 0xFFFF,
                   (uint8_t)(alpha * (r == 1 && k == 2 ? 1.0f : 0.7f)));
    }
  }
}

void CountdownApp::enter(Shell& shell) {
  m_settings = &shell.countdownSettings();
  m_clock = &shell.clock();
  m_clockTrusted = shell.clockEnabled() && !shell.clock().stale();
  m_editing = false;
  m_elapsed = 0;
  m_nowMs = m_clock->epochMs();
}

bool CountdownApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  m_elapsed += (float)dtMs;
  m_nowMs = m_clock->epochMs();
  m_clockTrusted = shell.clockEnabled() && !shell.clock().stale();
  bool redraw = m_elapsed < 400.0f;
  if (m_editing) {
    TimeEditor::Result r = m_editor.update(in, dtMs, redraw);
    if (r == TimeEditor::Result::Validated) {
      DateTime t = m_editor.value();
      int64_t ms = (daysFromCivil(t.year, t.month, t.day) * 86400 + t.hour * 3600 + t.minute * 60 + t.second) * 1000;
      m_settings->targetLow = (uint32_t)(ms & 0xFFFFFFFF);
      m_settings->targetHigh = (uint32_t)((uint64_t)ms >> 32);
    }
    if (r != TimeEditor::Result::None) m_editing = false;
    return true;
  }
  if (in.pressed(Key::Back)) {
    finish(shell);
    return true;
  }
  if (in.confirm()) {
    int64_t target = (int64_t)(((uint64_t)m_settings->targetHigh << 32) | m_settings->targetLow);
    DateTime start = m_clock->now();
    if (target > 0) {
      // Pré-remplit avec la date déjà choisie.
      int64_t days = target / 86400000;
      int64_t rest = target - days * 86400000;
      civilFromDays(days, start.year, start.month, start.day);
      start.hour = (int)(rest / 3600000);
      start.minute = (int)(rest / 60000 % 60);
      start.second = (int)(rest / 1000 % 60);
    }
    m_editor.open(start, true);
    m_editing = true;
    return true;
  }
  if (in.pressed(Key::Left)) m_settings->label = (m_settings->label + kLabelCount - 1) % kLabelCount;
  if (in.pressed(Key::Right)) m_settings->label = (m_settings->label + 1) % kLabelCount;
  int second = (int)(m_nowMs / 1000 % 60);
  if (second != m_lastSecond) {
    m_lastSecond = second;
    redraw = true;
  }
  return redraw || in.any();
}

void CountdownApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  float o = saturate(m_elapsed / 250.0f);
  if (m_editing) {
    c.drawText("Date visée", 18, 14, 2, p.text);
    drawGlass(c, p, 14, 44, 292, 188, -1, o);
    int used = m_editor.draw(c, p, 160, 62, o);
    c.drawTextCentered("←→ case   ↑↓ valeur   0-9 saisir", 160, 62 + used + 8, 1, p.text);
    c.drawTextCentered("OK : valider   Retour : annuler", 160, 62 + used + 24, 1, p.textDim);
    return;
  }

  const char* label = kLabels[clamp((int)m_settings->label, 0, kLabelCount - 1)];
  c.drawTextCentered(label, 160, 16, 2, p.text);
  c.drawTextCentered("< ← →  changer le nom >", 160, 36, 1, p.textDim);
  drawGlass(c, p, 20, 54, 280, 120, -1, o);

  int64_t target = (int64_t)(((uint64_t)m_settings->targetHigh << 32) | m_settings->targetLow);
  if (target == 0) {
    c.drawTextCentered("Aucune date choisie", 160, 98, 2, p.textDim);
    drawHints(c, p, "OK : choisir la date", nullptr);
    return;
  }
  char date[48];
  DateTime t{};
  int64_t days = target / 86400000;
  civilFromDays(days, t.year, t.month, t.day);
  t.weekday = (int)((days % 7 + 11) % 7);
  formatDate(date, sizeof(date), t, 1);
  char line[64];
  char* q = line;
  putText(q, date);
  putText(q, " ");
  putInt(q, (uint32_t)t.year);
  *q = 0;
  c.drawTextCentered(line, 160, 64, 1, p.textDim);

  int64_t diff = target - m_nowMs;
  bool past = diff < 0;
  uint64_t left = (uint64_t)(past ? -diff : diff) / 1000;
  uint32_t d = (uint32_t)(left / 86400), h = (uint32_t)(left / 3600 % 24), m = (uint32_t)(left / 60 % 60),
           s = (uint32_t)(left % 60);
  char big[16];
  q = big;
  putInt(q, d);
  putText(q, d > 1 ? " jours" : " jour");
  *q = 0;
  FontStyle font = c.font();
  c.setFont(FontStyle::Smooth);
  c.drawTextCentered(big, 160, 86, Canvas::textWidth(big, 4) > 260 ? 3 : 4, past ? p.textDim : p.accent);
  c.setFont(font);
  q = line;
  put2(q, h);
  putText(q, " h  ");
  put2(q, m);
  putText(q, " min  ");
  put2(q, s);
  putText(q, " s");
  *q = 0;
  c.drawTextCentered(line, 160, 128, 2, p.text);
  c.drawTextCentered(past ? "C'est passé : temps écoulé depuis." : "restants", 160, 152, 1, p.textDim);
  if (!m_clockTrusted) {
    c.drawTextCentered("Heure non réglée : activez l'Horloge", 160, 184, 1, p.accent);
    c.drawTextCentered("dans Paramètres > Extensions.", 160, 194, 1, p.accent);
  }
  drawHints(c, p, "OK : changer la date", nullptr);
}

}  // namespace lw
