#pragma once

#include "apps/app.h"
#include "ui/clock_face.h"

namespace lw {

// Horloge plein écran. Son apparence se règle dans Paramètres ; ici, OK ou
// Retour ramènent à la liste des apps.
class ClockApp final : public App {
 public:
  const char* name() const override { return "Horloge"; }
  const char* description() const override { return "L'heure, à votre façon"; }
  Color tint() const override { return toColor(0xF59E0B); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  const ClockSettings* m_settings = nullptr;
  ClockFace m_face;
};

}  // namespace lw
