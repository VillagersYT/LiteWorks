#pragma once

#include "apps/app.h"

namespace lw {

// Tuile « Quitter » : la seule façon de sortir de LiteWorks. L'ouvrir affiche
// la confirmation (gérée par le Shell) ; elle n'a pas d'écran propre.
class ExitApp final : public App {
 public:
  const char* name() const override { return "Quitter"; }
  const char* description() const override { return "Revenir au menu NumWorks"; }
  Color tint() const override { return toColor(0xE5484D); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  bool exitsLiteWorks() const override { return true; }
  bool update(Shell&, const Input&, uint32_t) override { return false; }
  void draw(Canvas&, const Palette&) const override {}
};

}  // namespace lw
