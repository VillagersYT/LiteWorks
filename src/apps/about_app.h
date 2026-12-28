#pragma once

#include "apps/app.h"

namespace lw {

// Présentation de LiteWorks (ouverte depuis Paramètres).
class AboutApp final : public App {
 public:
  const char* name() const override { return "À propos"; }
  const char* description() const override { return "Version de LiteWorks"; }
  Color tint() const override { return toColor(0x2F9BFF); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  float m_elapsed = 0;
  Shell* m_shell = nullptr;
};

}  // namespace lw
