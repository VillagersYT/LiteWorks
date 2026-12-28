#pragma once

#include "apps/app.h"
#include "core/battery.h"
#include "core/clock.h"
#include "core/persistence.h"
#include "core/geometry.h"
#include "core/mathx.h"

namespace lw {

class Shell;

// Écran d'accueil : carrousel horizontal de tuiles, façon console de jeu.
class Launcher {
 public:
  static constexpr float kTileRadiusRatio = 0.24f;

  void init(App* const* apps, int count, const Clock* clock, const ClockSettings* clockSettings,
            const UiSettings* ui, BatteryMonitor* battery);
  // Liste des tuiles (extensions activées) ; `keep` : tuile à sélectionner,
  // -1 pour garder la sélection actuelle (ramenée dans la liste).
  void setApps(App* const* apps, int count, int keep);
  void setClockEnabled(bool on) { m_clockOn = on; }
  bool update(const Input& in, uint32_t dtMs, Shell& shell);
  void draw(Canvas& c, const Palette& p) const;

  int selected() const { return m_selected; }
  void goToFirst() { m_selected = 0; }  // HOME sur l'accueil
  RectF tileRect(int index) const;

 private:
  struct TileGeometry {
    float cx, cy, size, focus, opacity;
  };

  TileGeometry geometry(int index) const;
  float introProgress(int index) const;
  void drawTile(Canvas& c, const Palette& p, int index) const;
  void drawStatusBar(Canvas& c, const Palette& p) const;
  void drawCaption(Canvas& c, const Palette& p) const;
  void drawPageDots(Canvas& c, const Palette& p) const;
  void refreshBattery();

  App* const* m_apps = nullptr;
  int m_count = 0;
  const Clock* m_clock = nullptr;
  const ClockSettings* m_clockSettings = nullptr;
  const UiSettings* m_ui = nullptr;
  int m_lastMinute = -1;
  bool m_clockOn = false;
  int m_selected = 0;
  Spring m_scroll;
  float m_introMs = 0;
  BatteryMonitor* m_batteryMonitor = nullptr;
  int m_battery = 100;
  bool m_charging = false;
};

}  // namespace lw
