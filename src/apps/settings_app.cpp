#include "apps/settings_app.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static const char* const kStyles[] = {"Numérique", "Analogique", "En lettres"};
static const char* const kFonts[] = {"Segments", "Lisse", "Points", "Pixel"};
static const char* const kSizes[] = {"Petite", "Moyenne", "Grande", "Géante"};
static const char* const kFormats[] = {"24 h", "12 h"};
static const char* const kSeconds[] = {"Masquées", "Petites", "Grandes"};
static const char* const kAnimations[] = {"Aucune", "Glissement", "Fondu"};
static const char* const kDates[] = {"Masquée", "Longue", "jj/mm/aaaa", "aaaa-mm-jj"};
static const char* const kColors[] = {"Accent", "Texte", "Perso"};
static const char* const kPanels[] = {"Thème", "Verre", "Noir"};
static const char* const kPositions[] = {"Centre", "Haut", "Bas"};
static const char* const kTicks[] = {"Heures + min.", "Heures", "Aucune"};
static const char* const kHands[] = {"Fluide", "Saccadée", "Masquée"};
// Extinction réelle : économe, écran vraiment noir, mais l'heure ne compte pas
// le temps éteint. Écran éteint : l'heure reste exacte, consomme davantage.
static const char* const kPowerModes[] = {"Extinction réelle", "Écran éteint"};
static const char* const kBatteryModes[] = {"Icône et %", "Icône seule", "Masquée"};
static const char* const kAnimSpeeds[] = {"Rapides", "Normales", "Douces"};

static constexpr int kPreviewHeight = 104;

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

  ClockSettings& s = shell.clockSettings();
  buildRoot();
  int n = 0;
  m_clockItems[n++] = SettingItem::header("Affichage");
  m_clockItems[n++] = SettingItem::choice("Style", &s.style, kStyles, 3);
  m_clockItems[n++] = SettingItem::choice("Police", &s.font, kFonts, 4);
  m_clockItems[n++] = SettingItem::choice("Taille", &s.size, kSizes, 4);
  m_clockItems[n++] = SettingItem::choice("Format", &s.format12, kFormats, 2);
  m_clockItems[n++] = SettingItem::toggle("Zéro initial", &s.leadingZero);
  m_clockItems[n++] = SettingItem::choice("Secondes", &s.seconds, kSeconds, 3);
  m_clockItems[n++] = SettingItem::toggle("Deux-points clignotants", &s.blink);
  m_clockItems[n++] = SettingItem::choice("Animation", &s.animation, kAnimations, 3);
  m_clockItems[n++] = SettingItem::choice("Date", &s.date, kDates, 4);
  m_clockItems[n++] = SettingItem::header("Couleurs et fond");
  m_clockItems[n++] = SettingItem::choice("Couleur", &s.color, kColors, 3);
  m_clockItems[n++] = SettingItem::colorPicker("Couleur perso", &s.customColor);
  m_clockItems[n++] = SettingItem::toggle("Segments éteints", &s.ghost);
  m_clockItems[n++] = SettingItem::toggle("Lueur", &s.glow);
  m_clockItems[n++] = SettingItem::choice("Fond", &s.panel, kPanels, 3);
  m_clockItems[n++] = SettingItem::choice("Position", &s.position, kPositions, 3);
  m_clockItems[n++] = SettingItem::header("Analogique");
  m_clockItems[n++] = SettingItem::choice("Graduations", &s.ticks, kTicks, 3);
  m_clockItems[n++] = SettingItem::choice("Trotteuse", &s.secondHand, kHands, 3);
  m_clockItems[n++] = SettingItem::toggle("Chiffres", &s.numerals);
  m_clockCount = n;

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
  if (shell.clockEnabled()) {
    m_rootItems[n++] = SettingItem::toggle("Heure dans la barre", &shell.clockSettings().statusBar);
  }
  m_rootItems[n++] = SettingItem::toggle("Nom des apps", &ui.showCaption);
  m_rootItems[n++] = SettingItem::toggle("Points de pagination", &ui.showDots);
  m_rootItems[n++] = SettingItem::header("Animations");
  m_rootItems[n++] = SettingItem::choice("Vitesse", &ui.animSpeed, kAnimSpeeds, 3);
  if (shell.clockEnabled()) {
    m_rootItems[n++] = SettingItem::header("Horloge");
    m_rootItems[n++] = SettingItem::button("Affichage de l'heure", kClockDisplay);
    m_rootItems[n++] = SettingItem::button("Date et heure", kDateTime);
  }
  m_rootItems[n++] = SettingItem::header("Système");
  m_rootItems[n++] = SettingItem::choice("Veille (ON/OFF)", &shell.powerMode(), kPowerModes, 2);
  ScreenSaverSettings& saver = shell.saverSettings();
  m_rootItems[n++] = SettingItem::header("Écran de veille");
  m_rootItems[n++] = SettingItem::choice("Après", &saver.delay, kSaverDelayNames, kSaverDelayCount);
  if (saver.delay > 0) {
    // Style Horloge proposé seulement si l'app Horloge est activée.
    int styles = shell.clockEnabled() ? 3 : 2;
    if (saver.style >= styles) saver.style = 0;
    m_rootItems[n++] = SettingItem::choice("Style", &saver.style, kSaverStyleNames, styles);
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

void SettingsApp::openClockDisplay() {
  m_screen = Screen::ClockDisplay;
  m_screenTime = 0;
  m_face.reset(m_shell->clock().now(), m_shell->clockSettings());
  m_clockList.setViewport(kPreviewHeight, 236);
  m_clockList.setItems(m_clockItems, m_clockCount);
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
      if (r.action == kClockDisplay) openClockDisplay();
      if (r.action == kDateTime) {
        m_editor.open(shell.clock().now(), true);
        m_screen = Screen::DateTime;
        m_screenTime = 0;
      }
      if (in.pressed(Key::Back) && !r.consumedBack) {
        finish(shell);
        return true;
      }
      return redraw || r.redraw || r.changed || r.action != 0;
    }
    case Screen::Extensions: {
      if (m_organizer.update(shell, in, dtMs, redraw)) {
        buildRoot();  // l'Horloge a pu être activée ou désactivée
        openRoot(true);
        return true;
      }
      return redraw;
    }
    case Screen::ClockDisplay: {
      SettingsList::Result r = m_clockList.update(in, dtMs);
      if (r.changed) m_face.reset(shell.clock().now(), shell.clockSettings());  // aperçu à jour
      if (in.pressed(Key::Back) && !r.consumedBack) {
        openRoot(true);
        return true;
      }
      bool face = m_face.update(shell.clock().now(), dtMs);
      return redraw || face || r.redraw || r.changed;
    }
    case Screen::DateTime: {
      TimeEditor::Result r = m_editor.update(in, dtMs, redraw);
      if (r == TimeEditor::Result::Validated) shell.clock().set(m_editor.value());
      if (r != TimeEditor::Result::None) {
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
    case Screen::ClockDisplay:
      drawBackdrop(c, p);
      m_face.draw(c, p, Rect{0, 0, kScreenWidth, kPreviewHeight}, true);
      m_clockList.draw(c, p, o);
      return;
    case Screen::DateTime: {
      drawBackdrop(c, p);
      c.drawText("Date et heure", 18, 14, 2, p.text);
      drawGlass(c, p, 14, 44, 292, 188, -1, o);
      int used = m_editor.draw(c, p, 160, 62, o);
      c.drawTextCentered("←→ case   ↑↓ valeur   0-9 saisir", 160, 62 + used + 8, 1, p.text, alpha(o));
      c.drawTextCentered("OK : valider   Retour : annuler", 160, 62 + used + 24, 1, p.textDim, alpha(o));
      return;
    }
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
