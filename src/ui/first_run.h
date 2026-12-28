#pragma once

#include "apps/app.h"
#include "core/canvas.h"
#include "core/input.h"
#include "core/mathx.h"
#include "core/theme.h"
#include "ui/settings_list.h"
#include "ui/time_editor.h"

namespace lw {

class Shell;

// Premier lancement : animation de démarrage (les tuiles des apps installées
// s'allument puis se rassemblent en logo, chargement par étapes), puis un
// assistant de personnalisation rapide : thème (aperçu en direct), heure sur
// l'accueil (et réglage de la date et de l'heure si la calculatrice n'en a
// pas), confort (animations, batterie, noms, veille), récapitulatif.
// Tout est appliqué au fur et à mesure ; le Shell enregistre à la fin.
class FirstRun {
 public:
  void start(Shell& shell);
  bool active() const { return m_active; }
  // true s'il faut redessiner. finished() passe à vrai à la toute fin.
  bool update(Shell& shell, const Input& in, uint32_t dtMs);
  bool finished() const { return m_finished; }
  void draw(Canvas& c, const Palette& p) const;
  bool usesXnt() const { return m_step == Step::Time; }

  // Logo LiteWorks (aussi dans À propos).
  static void drawLogo(Canvas& c, float cx, float cy, float size, uint8_t a);

 private:
  enum class Step : uint8_t { Boot, Welcome, Theme, Clock, Time, Comfort, Ready };
  static constexpr float kBootMs = 1750.0f;
  static constexpr float kStepInMs = 280.0f;
  static constexpr float kOutroMs = 360.0f;
  static constexpr int kMaxTiles = 12;

  void go(Step step, int direction);
  void next(Shell& shell);
  void back();
  int stepNumber() const;  // 1.. pour les points d'étape (0 : boot)
  int stepCount() const;

  void drawBoot(Canvas& c) const;
  void drawHeader(Canvas& c, const Palette& p, const char* title, const char* subtitle, float o) const;
  void drawFooter(Canvas& c, const Palette& p, const char* text, float o) const;
  void drawWelcome(Canvas& c, const Palette& p, float o) const;
  void drawTheme(Canvas& c, const Palette& p, float o) const;
  void drawClock(Canvas& c, const Palette& p, float o) const;
  void drawTime(Canvas& c, const Palette& p, float o) const;
  void drawComfort(Canvas& c, const Palette& p, float o) const;
  void drawReady(Canvas& c, const Palette& p, float o) const;

  Shell* m_shell = nullptr;
  bool m_active = false;
  bool m_finished = false;
  Step m_step = Step::Boot;
  int m_dir = 1;          // sens de l'arrivée de l'étape (glissement)
  float m_time = 0;       // temps total
  float m_stepMs = 0;     // depuis l'arrivée de l'étape
  float m_outroMs = -1;   // fondu final (-1 : pas encore)

  // Boot : tuiles des apps (teinte + icône), compteurs affichés.
  const App* m_tiles[kMaxTiles];
  int m_tileCount = 0;
  int m_themeCount = 0, m_extCount = 0, m_pluginCount = 0;

  // Thème : sélection (carrousel à ressort).
  int m_theme = 0;
  Spring m_themeScroll;
  // Heure : 0 oui, 1 non.
  int m_clockChoice = 1;
  Spring m_clockSel;
  TimeEditor m_editor;
  // Confort.
  SettingItem m_items[6];
  SettingsList m_list;
  char m_summary[3][40] = {};
};

}  // namespace lw
