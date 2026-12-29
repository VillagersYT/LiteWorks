#pragma once

#include "apps/app.h"
#include "core/timers.h"
#include "ui/settings_list.h"
#include "ui/time_editor.h"

namespace lw {

// App unique « Temps » : un menu donne accès au Minuteur et au Chronomètre.
// Ils vivent dans le Shell : ils continuent quand on quitte l'app. Retour
// ramène au menu de l'app.
class TimeApp final : public App {
 public:
  const char* name() const override { return "Temps"; }
  const char* description() const override { return "Minuteur et chronomètre"; }
  Color tint() const override { return toColor(0xF59E0B); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  // Toutes les vues occupent l'app ; le menu est la vue d'accueil.
  enum class Mode : uint8_t { Menu = 0, Timer = 1, Stopwatch = 2 };
  // Actions du menu (même numérotation que les modes sauf Menu).
  static constexpr int kMenuTimer = 1, kMenuStopwatch = 2;

  void openMode(Shell& shell, Mode mode, bool keepCursor);
  void drawStopwatch(Canvas& c, const Palette& p) const;
  void drawTimer(Canvas& c, const Palette& p) const;

  Mode m_mode = Mode::Menu;
  float m_modeMs = 0;

  SettingsList m_menu;
  SettingItem m_menuItems[2];
  bool m_menuReady = false;

  // Services du Shell (posés à l'ouverture de l'app).
  Stopwatch* m_stopwatch = nullptr;
  CountdownTimer* m_timer = nullptr;

  TimeEditor m_editor;
  uint32_t m_now = 0;
};

}  // namespace lw
