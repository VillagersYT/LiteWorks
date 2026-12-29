#pragma once

#include "apps/app.h"
#include "ui/home_organizer.h"
#include "ui/settings_list.h"

namespace lw {

// Tous les réglages de LiteWorks (ceux des jeux restent dans les jeux) :
// thèmes, extensions, accueil, animations, veille, à propos.
class SettingsApp final : public App {
 public:
  // Thèmes et À propos s'ouvrent à l'intérieur de Paramètres.
  SettingsApp(App* themes, App* about) : m_themes(themes), m_about(about) {}

  const char* name() const override { return "Paramètres"; }
  const char* description() const override { return "Thèmes, extensions, système"; }
  Color tint() const override { return toColor(0x64748B); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool usesXnt() const override { return m_screen == Screen::Extensions && m_organizer.usesXnt(); }

 private:
  enum class Screen : uint8_t { Root, Themes, About, Extensions };
  enum Action { kThemes = 1, kAbout, kRestoreThemes, kExtensions, kSaverPreview };
  static constexpr int kMaxItems = 40;

  void buildRoot();
  void openExtensions();
  void openRoot(bool keepCursor);
  void openChild(Shell& shell, App* child, Screen screen);

  App* m_themes;
  App* m_about;
  Shell* m_shell = nullptr;
  Screen m_screen = Screen::Root;
  float m_screenTime = 0;
  bool m_childDone = false;

  SettingItem m_rootItems[kMaxItems];
  int m_rootCount = 0;
  SettingsList m_root;
  HomeOrganizer m_organizer;  // Extensions et dossiers
};

}  // namespace lw
