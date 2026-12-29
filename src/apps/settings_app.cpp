#include "apps/settings_app.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

// Extinction réelle : économe, écran vraiment noir. Écran éteint : l'app reste
// active (consomme davantage).
static const char* const kPowerModes[] = {"Extinction réelle", "Écran éteint"};
static const char* const kBatteryModes[] = {"Icône et %", "Icône seule", "Masquée"};
static const char* const kAnimSpeeds[] = {"Rapides", "Normales", "Douces"};

void SettingsApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // Roue crantée.
  float r = size * 0.3f;
  for (int i = 0; i < 8; i++) {
    float a = (float)i * (kPi / 4.0f);
    c.fillCapsule(cx + fcos(a) * r, cy + fsin(a) * r, cx + fcos(a) * r * 1.42f, cy + fsin(a) * r * 1.42f,
                  size * 0.075f, 0xFFFF, alpha);
  }
  c.strokeCircle(cx, cy, r, size * 0.11f, 0xFFFF, alpha);
}

void SettingsApp::enter(Shell& shell) {
  m_shell = &shell;
  m_themes->embedIn(&m_childDone);
  m_about->embedIn(&m_childDone);
  buildRoot();
  openRoot(false);
}

void SettingsApp::buildRoot() {
  Shell& shell = *m_shell;
  UiSettings& ui = shell.uiSettings();
  int n = 0;
  m_rootItems[n++] = SettingItem::header("Apparence");
  m_rootItems[n++] = SettingItem::button("Thèmes", kThemes);
  if (shell.themes().hiddenMask()) {
    m_rootItems[n++] = SettingItem::button("Restaurer les thèmes supprimés", kRestoreThemes);
  }
  m_rootItems[n++] = SettingItem::button("Extensions et dossiers", kExtensions);
  m_rootItems[n++] = SettingItem::header("Accueil");
  m_rootItems[n++] = SettingItem::choice("Batterie", &ui.battery, kBatteryModes, 3);
  m_rootItems[n++] = SettingItem::toggle("Nom LiteWorks dans la barre", &ui.showName);
  m_rootItems[n++] = SettingItem::toggle("Nom des apps", &ui.showCaption);
  m_rootItems[n++] = SettingItem::toggle("Points de pagination", &ui.showDots);
  m_rootItems[n++] = SettingItem::header("Animations");
  m_rootItems[n++] = SettingItem::choice("Vitesse", &ui.animSpeed, kAnimSpeeds, 3);
  m_rootItems[n++] = SettingItem::header("Système");
  m_rootItems[n++] = SettingItem::choice("Veille (ON/OFF)", &shell.powerMode(), kPowerModes, 2);
  ScreenSaverSettings& saver = shell.saverSettings();
  m_rootItems[n++] = SettingItem::header("Écran de veille");
  m_rootItems[n++] = SettingItem::choice("Après", &saver.delay, kSaverDelayNames, kSaverDelayCount);
  if (saver.delay > 0) {
    if (saver.style < 0 || saver.style > 1) saver.style = 0;
    m_rootItems[n++] = SettingItem::choice("Style", &saver.style, kSaverStyleNames, 2);
    m_rootItems[n++] = SettingItem::slider("Luminosité", &saver.brightness, 0, 100, 10, "%");
    m_rootItems[n++] = SettingItem::choice("Éteindre l'écran après", &saver.offAfter, kSaverOffNames, kSaverOffCount);
    m_rootItems[n++] = SettingItem::button("Aperçu", kSaverPreview);
  }
  m_rootItems[n++] = SettingItem::header("Informations");
  m_rootItems[n++] = SettingItem::button("À propos", kAbout);
  m_rootCount = n;
}

// Extensions et dossiers : ordre de l'accueil, dossiers, activation (organiseur).
void SettingsApp::openExtensions() {
  m_organizer.open(*m_shell);
  m_screen = Screen::Extensions;
  m_screenTime = 0;
}

void SettingsApp::openRoot(bool keepCursor) {
  m_screen = Screen::Root;
  m_screenTime = 0;
  m_root.setViewport(40, 236);
  m_root.setItems(m_rootItems, m_rootCount, keepCursor);
}

void SettingsApp::openChild(Shell& shell, App* child, Screen screen) {
  m_childDone = false;
  child->enter(shell);
  m_screen = screen;
  m_screenTime = 0;
}

bool SettingsApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  bool redraw = m_screenTime < 250.0f;
  m_screenTime += (float)dtMs;
  switch (m_screen) {
    case Screen::Root: {
      SettingsList::Result r = m_root.update(in, dtMs);
      if (r.action == kThemes) openChild(shell, m_themes, Screen::Themes);
      if (r.action == kRestoreThemes) {
        shell.themes().restoreHidden();
        buildRoot();
        m_root.setItems(m_rootItems, m_rootCount, true);
      }
      if (r.action == kExtensions) openExtensions();
      if (r.action == kSaverPreview) shell.startScreensaver();
      if (r.changed) {
        // « Après : Désactivé » masque les autres réglages de l'écran de veille.
        int before = m_rootCount;
        buildRoot();
        if (m_rootCount != before) m_root.setItems(m_rootItems, m_rootCount, true);
      }
      if (r.action == kAbout) openChild(shell, m_about, Screen::About);
      if (in.pressed(Key::Back) && !r.consumedBack) {
        finish(shell);
        return true;
      }
      return redraw || r.redraw || r.changed || r.action != 0;
    }
    case Screen::Extensions: {
      if (m_organizer.update(shell, in, dtMs, redraw)) {
        buildRoot();
        openRoot(true);
        return true;
      }
      return redraw;
    }
    case Screen::Themes:
    case Screen::About: {
      App* child = m_screen == Screen::Themes ? m_themes : m_about;
      bool childRedraw = child->update(shell, in, dtMs);
      if (m_childDone) {
        buildRoot();  // un thème a pu être supprimé : bouton « Restaurer »
        openRoot(true);
        return true;
      }
      return redraw || childRedraw;
    }
  }
  return redraw;
}

void SettingsApp::draw(Canvas& c, const Palette& p) const {
  float o = saturate(m_screenTime / 200.0f);
  switch (m_screen) {
    case Screen::Themes:
      m_themes->draw(c, p);
      return;
    case Screen::About:
      m_about->draw(c, p);
      return;
    case Screen::Extensions:
      drawBackdrop(c, p);
      c.drawText("Extensions et dossiers", 18, 14, 2, p.text);
      m_organizer.draw(c, p, o);
      return;
    case Screen::Root:
      drawBackdrop(c, p);
      c.drawText("Paramètres", 18, 14, 2, p.text);
      m_root.draw(c, p, o);
      return;
  }
}

}  // namespace lw
