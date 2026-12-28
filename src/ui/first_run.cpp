#include "ui/first_run.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

namespace {

const char* const kAnimSpeeds[] = {"Rapides", "Normales", "Douces"};
const char* const kBatteryModes[] = {"Icône et %", "Icône seule", "Masquée"};
const char* const kPowerModes[] = {"Extinction réelle", "Écran éteint"};
enum { kActContinue = 1 };

constexpr Rgb kBootTop = 0x0B1020, kBootBottom = 0x241a4f;
constexpr Color kBootAccent = toColor(0x8B5CF6);
constexpr Color kBootAccent2 = toColor(0x22D3EE);

void appendText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}
void appendInt(char*& q, int v) {
  char d[8];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 7);
  while (n > 0) *q++ = d[--n];
}

// Progression lissée d'une phase [start, start + duration] du temps t.
float phase(float t, float start, float duration) { return saturate((t - start) / duration); }

}  // namespace

// --- Démarrage ------------------------------------------------------------------

void FirstRun::start(Shell& shell) {
  m_shell = &shell;
  m_active = true;
  m_finished = false;
  m_step = Step::Boot;
  m_time = m_stepMs = 0;
  m_outroMs = -1;
  // Tuiles du démarrage : les apps installées (activées d'abord).
  m_tileCount = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < shell.extensionCount() && m_tileCount < kMaxTiles; i++) {
      if (!shell.extensionInstalled(i) || shell.extensionEnabled(i) != (pass == 0)) continue;
      m_tiles[m_tileCount++] = shell.extension(i);
    }
  }
  m_extCount = 0;
  for (int i = 0; i < shell.extensionCount(); i++) m_extCount += shell.extensionInstalled(i) ? 1 : 0;
  m_themeCount = shell.themes().count();
  m_pluginCount = shell.package().pluginCount();
  m_theme = shell.themes().index();
  m_themeScroll.snap((float)m_theme);
  m_clockChoice = shell.clockEnabled() ? 0 : 1;
  m_clockSel.snap((float)m_clockChoice);
}

void FirstRun::go(Step step, int direction) {
  m_step = step;
  m_dir = direction;
  m_stepMs = 0;
  Shell& shell = *m_shell;
  if (step == Step::Time) m_editor.open(shell.clock().now(), true);
  if (step == Step::Comfort) {
    UiSettings& ui = shell.uiSettings();
    int n = 0;
    m_items[n++] = SettingItem::choice("Animations", &ui.animSpeed, kAnimSpeeds, 3);
    m_items[n++] = SettingItem::choice("Batterie", &ui.battery, kBatteryModes, 3);
    m_items[n++] = SettingItem::toggle("Nom des apps sur l'accueil", &ui.showCaption);
    m_items[n++] = SettingItem::choice("Touche ON/OFF", &shell.powerMode(), kPowerModes, 2);
    m_items[n++] = SettingItem::button("Continuer", kActContinue);
    m_list.setViewport(70, 200);
    m_list.setItems(m_items, n);
  }
  if (step == Step::Ready) {
    // Récapitulatif.
    char* q = m_summary[0];
    appendText(q, "Thème : ");
    appendText(q, shell.themes().theme(shell.themes().index()).name);
    *q = 0;
    q = m_summary[1];
    appendText(q, "Autres apps : Paramètres > Extensions");
    *q = 0;
    q = m_summary[2];
    appendText(q, "Animations ");
    static const char* const kLower[3] = {"rapides", "normales", "douces"};
    appendText(q, kLower[clamp(shell.uiSettings().animSpeed, 0, 2)]);
    *q = 0;
  }
}

void FirstRun::next(Shell& shell) {
  switch (m_step) {
    case Step::Boot: go(Step::Welcome, 1); break;
    case Step::Welcome: go(Step::Theme, 1); break;
    // Plus de question sur l'Horloge (désactivée par défaut, comme le Compte
    // à rebours : à activer dans Paramètres > Extensions).
    case Step::Theme: go(Step::Comfort, 1); break;
    case Step::Clock:
      shell.setExtensionEnabled(0, m_clockChoice == 0);
      // Sans horloge matérielle (calculatrice), l'heure est à régler.
      go(m_clockChoice == 0 && !shell.clock().hasWallClock() ? Step::Time : Step::Comfort, 1);
      break;
    case Step::Time: go(Step::Comfort, 1); break;
    case Step::Comfort: go(Step::Ready, 1); break;
    case Step::Ready: m_outroMs = 0; break;
  }
}

void FirstRun::back() {
  switch (m_step) {
    case Step::Theme: go(Step::Welcome, -1); break;
    case Step::Clock: go(Step::Theme, -1); break;
    case Step::Time: go(Step::Clock, -1); break;
    case Step::Comfort: go(Step::Theme, -1); break;
    case Step::Ready: go(Step::Comfort, -1); break;
    default: break;
  }
}

int FirstRun::stepCount() const { return 4; }

int FirstRun::stepNumber() const {
  switch (m_step) {
    case Step::Welcome: return 1;
    case Step::Theme: return 2;
    case Step::Comfort: return 3;
    case Step::Ready: return 4;
    default: return 0;
  }
}

bool FirstRun::update(Shell& shell, const Input& in, uint32_t dtMs) {
  if (!m_active) return false;
  float dt = (float)dtMs;
  m_time += dt;
  m_stepMs += dt;
  bool redraw = in.any() || m_stepMs < kStepInMs + 40.0f;

  if (m_outroMs >= 0) {
    m_outroMs += dt;
    if (m_outroMs >= kOutroMs) {
      m_active = false;
      m_finished = true;
    }
    return true;
  }

  switch (m_step) {
    case Step::Boot:
      // Une touche abrège l'animation (après un court instant).
      if (m_stepMs >= kBootMs || (m_stepMs > 300.0f && in.any())) next(shell);
      return true;
    case Step::Welcome:
      if (in.confirm()) next(shell);
      redraw |= true;  // logo animé
      break;
    case Step::Theme: {
      int n = shell.themes().count();
      int before = m_theme;
      if (in.pressed(Key::Left)) m_theme = (m_theme + n - 1) % n;
      if (in.pressed(Key::Right)) m_theme = (m_theme + 1) % n;
      if (m_theme != before) shell.themes().select(m_theme);  // aperçu en direct (fondu)
      if (in.confirm()) next(shell);
      if (in.pressed(Key::Back)) back();
      break;
    }
    case Step::Clock:
      if (in.pressed(Key::Left)) m_clockChoice = 0;
      if (in.pressed(Key::Right)) m_clockChoice = 1;
      if (in.confirm()) next(shell);
      if (in.pressed(Key::Back)) back();
      break;
    case Step::Time: {
      bool r = false;
      TimeEditor::Result res = m_editor.update(in, dtMs, r);
      redraw |= r;
      if (res == TimeEditor::Result::Validated) {
        shell.clock().set(m_editor.value());
        next(shell);
      } else if (res == TimeEditor::Result::Cancelled) {
        back();
      }
      break;
    }
    case Step::Comfort: {
      SettingsList::Result r = m_list.update(in, dtMs);
      redraw |= r.redraw || r.changed;
      if (r.action == kActContinue) {
        next(shell);
      } else if (in.pressed(Key::Back) && !r.consumedBack) {
        back();
      }
      break;
    }
    case Step::Ready:
      if (in.confirm()) next(shell);
      if (in.pressed(Key::Back)) back();
      redraw |= m_stepMs < 900.0f;  // coche animée
      break;
  }
  if (shell.themes().update(dtMs)) redraw = true;
  float s = dt * 0.001f;
  m_themeScroll.target = (float)m_theme;
  m_clockSel.target = (float)m_clockChoice;
  if (m_themeScroll.step(s)) redraw = true;
  if (m_clockSel.step(s)) redraw = true;
  return redraw;
}

// --- Dessin -----------------------------------------------------------------------

void FirstRun::drawLogo(Canvas& c, float cx, float cy, float size, uint8_t a) {
  // Carré arrondi en dégradé, « L » blanc et un point lumineux.
  float h = size / 2;
  c.fillRoundRect(cx - h + 2, cy - h + 3, size, size, size * 0.26f, 0x0000, (uint8_t)(a * 0.35f));
  c.fillRoundRect(cx - h, cy - h, size, size, size * 0.26f, kBootAccent, a);
  c.fillRoundRect(cx - h, cy - h, size, size * 0.55f, size * 0.26f, kBootAccent2, (uint8_t)(a * 0.45f));
  float w = size * 0.075f;
  c.fillCapsule(cx - size * 0.16f, cy - size * 0.24f, cx - size * 0.16f, cy + size * 0.2f, w, 0xFFFF, a);
  c.fillCapsule(cx - size * 0.16f, cy + size * 0.2f, cx + size * 0.18f, cy + size * 0.2f, w, 0xFFFF, a);
  c.fillCircle(cx + size * 0.2f, cy - size * 0.2f, size * 0.07f, 0xFFFF, a);
}

void FirstRun::drawBoot(Canvas& c) const {
  float t = m_stepMs;
  c.verticalGradient(0, 0, kScreenWidth, kScreenHeight, kBootTop, kBootBottom);
  float out = phase(t, kBootMs - 280.0f, 280.0f);  // sortie : tout monte et s'efface
  float lift = easeInOutCubic(out) * 26.0f;
  uint8_t fade = alpha(1.0f - out);

  // 1. Les tuiles des apps s'allument en vague (grille 4 x 3), puis se
  //    rassemblent au centre pour former le logo.
  const float tile = 30, gap = 8;
  float gather = easeInOutCubic(phase(t, 650.0f, 380.0f));
  for (int i = 0; i < m_tileCount; i++) {
    int col = i % 4, row = i / 4;
    float gx = 160 + (col - 1.5f) * (tile + gap), gy = 100 + (row - 1.0f) * (tile + gap);
    float pop = easeOutBack(phase(t, 60.0f + i * 38.0f, 240.0f));
    float x = lerp(gx, 160.0f, gather), y = lerp(gy, 96.0f, gather) - lift;
    float s = tile * pop * (1.0f - gather * 0.85f);
    if (s < 1.0f) continue;
    uint8_t a = alpha((1.0f - gather) * (1.0f - out));
    if (!c.intersects((int)(x - s), (int)(y - s), (int)(s * 2), (int)(s * 2))) continue;
    c.fillRoundRect(x - s / 2, y - s / 2, s, s, s * 0.26f, m_tiles[i]->tint(), a);
    m_tiles[i]->drawIcon(c, x, y, s * 0.6f, a);
  }

  // 2. Logo et nom, lettre par lettre.
  float logo = easeOutBack(phase(t, 900.0f, 320.0f));
  if (logo > 0.01f) {
    float glow = 0.5f + 0.5f * fsin(t * 0.008f);
    c.fillCircle(160, 96 - lift, 44 * logo, kBootAccent, (uint8_t)(fade * 0.12f * glow));
    drawLogo(c, 160, 96 - lift, 58 * logo, fade);
  }
  static const char kName[] = "LiteWorks";
  int letters = (int)(phase(t, 1050.0f, 330.0f) * 9.0f + 0.5f);
  if (letters > 0) {
    char shown[10];
    for (int k = 0; k < letters; k++) shown[k] = kName[k];
    shown[letters] = 0;
    int x0 = 160 - Canvas::textWidth(kName, 3) / 2;
    c.drawText(shown, x0, (int)(140 - lift), 3, 0xFFFF, fade);
  }

  // 3. Chargement par étapes (ce que fait vraiment le démarrage).
  float prog = easeInOutCubic(phase(t, 150.0f, 1350.0f));
  float bw = 150, bx = 160 - bw / 2, by = 188 - lift;
  c.fillRoundRect(bx, by, bw, 4, 2, 0xFFFF, (uint8_t)(fade * 0.15f));
  c.fillRoundRect(bx, by, bw * prog, 4, 2, kBootAccent2, fade);
  char label[48];
  char* q = label;
  if (prog < 0.3f) {
    appendText(q, "Thèmes : ");
    appendInt(q, m_themeCount);
  } else if (prog < 0.6f) {
    appendText(q, "Extensions : ");
    appendInt(q, m_extCount);
    if (m_pluginCount) {
      appendText(q, " (");
      appendInt(q, m_pluginCount);
      appendText(q, " plugins)");
    }
  } else if (prog < 0.85f) {
    appendText(q, "Sauvegarde");
  } else {
    appendText(q, "Prêt");
  }
  *q = 0;
  c.drawTextCentered(label, 160, (int)(198 - lift), 1, toColor(0xA5B4FC), fade);
}

void FirstRun::drawHeader(Canvas& c, const Palette& p, const char* title, const char* subtitle, float o) const {
  // Points d'étape.
  int n = stepCount(), cur = stepNumber();
  for (int i = 1; i <= n; i++) {
    float x = 160 + (i - (n + 1) / 2.0f) * 12.0f;
    bool on = i == cur;
    c.fillRoundRect(x - (on ? 6 : 2.5f), 9, on ? 12 : 5, 5, 2.5f, on ? p.accent : p.textDim, alpha(o * (on ? 1.0f : 0.6f)));
  }
  int scale = Canvas::textWidth(title, 2) <= 300 ? 2 : 1;
  c.drawTextCentered(title, 160, 24, scale, p.text, alpha(o));
  if (subtitle) c.drawTextCentered(subtitle, 160, 46, 1, p.textDim, alpha(o));
}

void FirstRun::drawFooter(Canvas& c, const Palette& p, const char* text, float o) const {
  c.drawTextCentered(text, 160, 226, 1, p.textDim, alpha(o));
}

void FirstRun::drawWelcome(Canvas& c, const Palette& p, float o) const {
  float bob = fsin(m_time * 0.004f) * 2.0f;
  drawLogo(c, 160, 70 + bob, 56, alpha(o));
  c.drawTextCentered("Bienvenue !", 160, 112, 3, p.text, alpha(o));
  c.drawTextCentered("Réglons l'essentiel en quelques secondes.", 160, 146, 1, p.text, alpha(o));
  c.drawTextCentered("Tout reste modifiable dans Paramètres.", 160, 160, 1, p.textDim, alpha(o));
  float pulse = 0.85f + 0.15f * fsin(m_time * 0.006f);
  // Bouton à la taille de son texte (marge de 14 px de chaque côté).
  float bw = (float)Canvas::textWidth("Commencer", 1) + 28;
  c.fillRoundRect(160 - bw / 2, 182, bw, 26, 13, p.accent, alpha(o * pulse));
  c.drawTextCentered("Commencer", 160, 191, 1, 0xFFFF, alpha(o));
}

void FirstRun::drawTheme(Canvas& c, const Palette& p, float o) const {
  drawHeader(c, p, "Choisissez un thème", "Aperçu en direct sur tout l'écran", o);
  const ThemeManager& tm = m_shell->themes();
  int n = tm.count();
  for (int i = 0; i < n; i++) {
    float d = (float)i - m_themeScroll.value;
    if (absf(d) > 2.2f) continue;
    float k = 1.0f - min(absf(d), 1.0f) * 0.28f;
    float w = 132 * k, h = 92 * k, cx = 160 + d * 112, cy = 118;
    float x = cx - w / 2, y = cy - h / 2;
    const Theme& t = tm.theme(i);
    uint8_t a = alpha(o * (1.0f - min(absf(d), 2.0f) * 0.35f));
    c.fillRoundRect(x + 2, y + 3, w, h, 12 * k, 0x0000, (uint8_t)(a * 0.35f));
    // Mini aperçu : dégradé du thème, panneau, accent.
    Rect saved = c.clip();
    c.setClip(Rect{(int)x, (int)y, (int)w, (int)h}.intersected(saved));
    c.verticalGradient((int)x, (int)y, (int)w + 1, (int)h + 1, t.bgTop, t.bgBottom);
    c.setClip(saved);
    c.fillRoundRect(x + w * 0.12f, y + h * 0.18f, w * 0.76f, h * 0.36f, 8 * k, toColor(t.surface), (uint8_t)(a * 0.85f));
    c.fillRoundRect(x + w * 0.2f, y + h * 0.28f, w * 0.3f, h * 0.06f + 2, 2, toColor(t.text), a);
    c.fillRoundRect(x + w * 0.2f, y + h * 0.4f, w * 0.45f, h * 0.04f + 1, 2, toColor(t.textDim), a);
    c.fillCircle(x + w * 0.3f, y + h * 0.74f, 7 * k, toColor(t.accent), a);
    c.fillCircle(x + w * 0.5f, y + h * 0.74f, 7 * k, toColor(t.accent), (uint8_t)(a * 0.6f));
    c.fillCircle(x + w * 0.7f, y + h * 0.74f, 7 * k, toColor(t.accent), (uint8_t)(a * 0.3f));
    if (i == m_theme) {
      c.strokeRoundRect(x - 3, y - 3, w + 6, h + 6, 14 * k, 2.0f, 0xFFFF, alpha(o));
    } else {
      c.fillRoundRect(x, y, w, h, 12 * k, 0x0000, (uint8_t)(a * 0.25f));
    }
  }
  const Theme& cur = tm.theme(m_theme);
  c.drawTextCentered(cur.name, 160, 176, 2, p.text, alpha(o));
  char idx[12];
  char* q = idx;
  appendInt(q, m_theme + 1);
  *q++ = '/';
  appendInt(q, n);
  *q = 0;
  c.drawTextCentered(idx, 160, 196, 1, p.textDim, alpha(o));
  drawFooter(c, p, "←→ changer   OK : valider   Retour : précédent", o);
}

void FirstRun::drawClock(Canvas& c, const Palette& p, float o) const {
  drawHeader(c, p, "L'heure sur l'accueil ?", nullptr, o);
  const char* lines[2] = {"Horloge, heure dans la barre d'état,", "rappel si l'heure est à vérifier."};
  c.drawTextCentered(lines[0], 160, 48, 1, p.textDim, alpha(o));
  c.drawTextCentered(lines[1], 160, 60, 1, p.textDim, alpha(o));
  const char* labels[2] = {"Oui", "Non"};
  for (int i = 0; i < 2; i++) {
    float x = 60 + i * 110, y = 86, w = 90, h = 90;
    float sel = 1.0f - saturate(absf(m_clockSel.value - (float)i));
    float grow = sel * 4.0f;
    drawGlass(c, p, x - grow, y - grow, w + grow * 2, h + grow * 2, 16, o);
    if (i == m_clockChoice) c.strokeRoundRect(x - grow, y - grow, w + grow * 2, h + grow * 2, 16, 2.0f, p.accent, alpha(o));
    float cx = x + w / 2, cy = y + 36;
    if (i == 0) {
      // Petite horloge.
      c.strokeCircle(cx, cy, 18, 3.0f, p.text, alpha(o));
      float a = m_time * 0.002f;
      c.fillCapsule(cx, cy, cx + fsin(a) * 12, cy - fcos(a) * 12, 1.6f, p.accent, alpha(o));
      c.fillCapsule(cx, cy, cx + 8, cy, 2.0f, p.text, alpha(o));
    } else {
      c.strokeCircle(cx, cy, 18, 3.0f, p.textDim, alpha(o));
      c.fillCapsule(cx - 12, cy + 12, cx + 12, cy - 12, 2.0f, p.textDim, alpha(o));
    }
    c.drawTextCentered(labels[i], (int)cx, (int)(y + 66), 2, i == m_clockChoice ? p.text : p.textDim, alpha(o));
  }
  bool needsTime = m_clockChoice == 0 && !m_shell->clock().hasWallClock();
  c.drawTextCentered(needsTime ? "La calculatrice n'a pas d'horloge : réglons-la." : "Modifiable plus tard dans Paramètres.", 160,
                     196, 1, p.textDim, alpha(o));
  drawFooter(c, p, "←→ choisir   OK : valider   Retour : précédent", o);
}

void FirstRun::drawTime(Canvas& c, const Palette& p, float o) const {
  drawHeader(c, p, "Date et heure", "Pour une heure juste sur l'accueil", o);
  drawGlass(c, p, 20, 62, 280, 152, 16, o);
  m_editor.draw(c, p, 160, 72, o);
  drawFooter(c, p, "←→ case   ↑↓ valeur   0-9   OK : valider", o);
}

void FirstRun::drawComfort(Canvas& c, const Palette& p, float o) const {
  drawHeader(c, p, "Confort", "Animations, accueil et veille", o);
  m_list.draw(c, p, o);
  drawFooter(c, p, "↑↓ choisir   ←→ régler   Retour : précédent", o);
}

void FirstRun::drawReady(Canvas& c, const Palette& p, float o) const {
  // Coche qui se trace dans un cercle.
  float k = easeOutBack(phase(m_stepMs, 60.0f, 380.0f));
  float cx = 160, cy = 64;
  c.fillCircle(cx, cy, 26 * k, p.accent, alpha(o));
  float t1 = easeOutCubic(phase(m_stepMs, 300.0f, 160.0f)), t2 = easeOutCubic(phase(m_stepMs, 440.0f, 220.0f));
  if (t1 > 0) c.fillCapsule(cx - 11, cy + 1, cx - 11 + 7 * t1, cy + 1 + 7 * t1, 2.6f, 0xFFFF, alpha(o));
  if (t2 > 0) c.fillCapsule(cx - 4, cy + 8, cx - 4 + 16 * t2, cy + 8 - 17 * t2, 2.6f, 0xFFFF, alpha(o));
  c.drawTextCentered("Tout est prêt !", 160, 102, 3, p.text, alpha(o));
  drawGlass(c, p, 26, 134, 268, 58, 12, o);
  for (int i = 0; i < 3; i++) c.drawTextCentered(m_summary[i], 160, 141 + i * 16, 1, i ? p.textDim : p.text, alpha(o));
  float pulse = 0.85f + 0.15f * fsin(m_time * 0.006f);
  const char* label = "OK : découvrir LiteWorks";
  float bw = (float)Canvas::textWidth(label, 1) + 28;
  c.fillRoundRect(160 - bw / 2, 200, bw, 22, 11, p.accent, alpha(o * pulse));
  c.drawTextCentered(label, 160, 207, 1, 0xFFFF, alpha(o));
}

void FirstRun::draw(Canvas& c, const Palette& p) const {
  if (!m_active && !m_finished) return;
  if (m_step == Step::Boot) {
    drawBoot(c);
    return;
  }
  drawBackdrop(c, p);
  float in = easeOutCubic(m_stepMs / kStepInMs);
  float o = in * (m_outroMs >= 0 ? 1.0f - saturate(m_outroMs / kOutroMs) : 1.0f);
  switch (m_step) {
    case Step::Welcome: drawWelcome(c, p, o); break;
    case Step::Theme: drawTheme(c, p, o); break;
    case Step::Clock: drawClock(c, p, o); break;
    case Step::Time: drawTime(c, p, o); break;
    case Step::Comfort: drawComfort(c, p, o); break;
    case Step::Ready: drawReady(c, p, o); break;
    default: break;
  }
  // Fondu d'arrivée depuis le démarrage (premier écran).
  if (m_step == Step::Welcome && m_stepMs < 400.0f) {
    float k = 1.0f - easeOutCubic(m_stepMs / 400.0f);
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, toColor(kBootBottom), alpha(k));
  }
}

}  // namespace lw
