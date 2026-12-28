#pragma once

#include "apps/app.h"
#include "core/clock.h"
#include "core/timers.h"
#include "ui/time_editor.h"

namespace lw {

// Chronomètre : OK démarre / met en pause, → enregistre un tour, Suppr remet
// à zéro (à l'arrêt). Il continue de tourner quand on quitte l'app.
class StopwatchApp final : public App {
 public:
  const char* name() const override { return "Chronomètre"; }
  const char* description() const override { return "Tours et temps au centième"; }
  Color tint() const override { return toColor(0x0EA5E9); }
  const char* defaultFolder() const override { return "Outils"; }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  Stopwatch* m_watch = nullptr;
  uint32_t m_now = 0;
  float m_elapsed = 0;
};

// Minuteur : durée réglée en cases, OK lance / met en pause, Suppr revient au
// réglage. Il continue en fond ; la fin s'affiche partout dans LiteWorks.
class TimerApp final : public App {
 public:
  const char* name() const override { return "Minuteur"; }
  const char* description() const override { return "Une alarme au bout du temps"; }
  Color tint() const override { return toColor(0xF97316); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  CountdownTimer* m_timer = nullptr;
  TimeEditor m_editor;
  uint32_t m_now = 0;
  float m_elapsed = 0;
};

// Compte à rebours jusqu'à une date : OK choisit la date, ←→ change le nom.
class CountdownApp final : public App {
 public:
  const char* name() const override { return "Compte à rebours"; }
  const char* description() const override { return "Jusqu'à un examen, des vacances..."; }
  Color tint() const override { return toColor(0xEC4899); }
  const char* defaultFolder() const override { return "Outils"; }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  CountdownSettings* m_settings = nullptr;
  const Clock* m_clock = nullptr;
  bool m_clockTrusted = false;
  bool m_editing = false;
  TimeEditor m_editor;
  int64_t m_nowMs = 0;
  int m_lastSecond = -1;
  float m_elapsed = 0;
};

}  // namespace lw
