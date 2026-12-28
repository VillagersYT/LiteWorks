#include "apps/about_app.h"

#include "ui/first_run.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static constexpr float kIntroMs = 1400.0f;

void AboutApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // « i » dans un cercle.
  float r = size * 0.42f;
  c.strokeRoundRect(cx - r, cy - r, 2 * r, 2 * r, r, size * 0.07f, 0xFFFF, alpha);
  c.fillCircle(cx, cy - size * 0.18f, size * 0.06f, 0xFFFF, alpha);
  c.fillRoundRect(cx - size * 0.05f, cy - size * 0.06f, size * 0.1f, size * 0.3f, size * 0.04f, 0xFFFF, alpha);
}

// Petit cœur rouge (deux cercles et une pointe), centré en (cx, cy).
static void drawHeart(Canvas& c, float cx, float cy, float s, uint8_t a) {
  Color red = rgb565(239, 68, 68);
  float r = s * 0.28f;
  c.fillCircle(cx - r * 0.95f, cy - r * 0.35f, r, red, a);
  c.fillCircle(cx + r * 0.95f, cy - r * 0.35f, r, red, a);
  for (int i = 0; i < 4; i++) {
    float t = (float)i / 3.0f;
    c.fillCapsule(cx - r * 1.7f * (1.0f - t), cy - r * 0.1f + r * 0.6f * t, cx, cy + s * 0.55f, r * 0.45f, red, a);
    c.fillCapsule(cx + r * 1.7f * (1.0f - t), cy - r * 0.1f + r * 0.6f * t, cx, cy + s * 0.55f, r * 0.45f, red, a);
  }
}

void AboutApp::enter(Shell& shell) {
  m_elapsed = 0;
  m_shell = &shell;
}

bool AboutApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  if (in.pressed(Key::Back) || in.confirm()) {
    finish(shell);
    return true;
  }
  // Le cœur bat doucement : redessin continu (écran simple).
  m_elapsed += (float)dtMs;
  return true;
}

void AboutApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  drawGlass(c, p, 24, 30, 272, 180, -1, saturate(m_elapsed / 300.0f));

  // Logo, nom, trait.
  float logo = easeOutBack(m_elapsed / 450.0f);
  FirstRun::drawLogo(c, 160, 58 + (1.0f - logo) * 10, 40 * max(0.0f, logo), alpha(m_elapsed / 200.0f));
  float title = easeOutBack((m_elapsed - 120.0f) / 500.0f);
  c.drawTextCentered("LiteWorks", 160, (int)(86 + (1.0f - title) * 20), 3, p.text, alpha((m_elapsed - 120.0f) / 250.0f));
  float bar = easeOutCubic((m_elapsed - 300.0f) / 500.0f);
  c.fillRoundRect(160 - 60 * bar, 114, 120 * bar, 4, 2, p.accent);

  static const char* const kLines[] = {
      "Version 1.0",
      "Interface custom pour NumWorks",
      "Fluide, animée, personnalisable.",
  };
  for (int i = 0; i < 3; i++) {
    float t = easeOutCubic((m_elapsed - 400.0f - (float)i * 80.0f) / 380.0f);
    c.drawTextCentered(kLines[i], 160, 126 + i * 15 + (int)((1.0f - t) * 12), 1, i == 0 ? p.accent : p.text,
                       alpha(t));
  }
  // Développeurs, avec un cœur rouge qui bat.
  float d = easeOutCubic((m_elapsed - 660.0f) / 420.0f);
  const char* before = "Développé avec ";
  const char* after = " par VillagersYT & Claude";
  int wb = Canvas::textWidth(before, 1), wa = Canvas::textWidth(after, 1);
  int x = 160 - (wb + 10 + wa) / 2, y = 176 + (int)((1.0f - d) * 12);
  c.drawText(before, x, y, 1, p.text, alpha(d));
  float beat = m_elapsed > kIntroMs ? 1.0f + 0.12f * max(0.0f, fsin(m_elapsed * 0.006f)) : 1.0f;
  drawHeart(c, (float)(x + wb + 5), (float)y + 3.5f, 8.0f * beat * easeOutBack(d), alpha(d));
  c.drawText(after, x + wb + 10, y, 1, p.text, alpha(d));
  float t = easeOutCubic((m_elapsed - 740.0f) / 380.0f);
  c.drawTextCentered("Retour : revenir", 160, 194, 1, p.textDim, alpha(t));
}

}  // namespace lw
