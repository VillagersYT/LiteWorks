#pragma once

#include <stdint.h>

#include "apps/app.h"
#include "core/mathx.h"

namespace lw {

// Convertisseur d'unités : catégories (longueur, masse, énergie, vitesse,
// température, préfixes...), saisie d'une valeur dans une unité, toutes les
// unités de la catégorie converties en direct.
class ConverterApp final : public App {
 public:
  const char* name() const override { return "Convertisseur"; }
  const char* description() const override { return "Unités : longueurs, masses, énergie..."; }
  Color tint() const override { return toColor(0x14B8A6); }
  const char* defaultFolder() const override { return "Outils"; }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

  // Mise en forme d'un nombre (`sig` chiffres significatifs, notation
  // scientifique « E » si très grand ou très petit). Publique pour les tests.
  static void format(double v, int sig, char* out, bool group);
  static bool parse(const char* s, double& out);

 private:
  static constexpr int kMaxInput = 18;
  static constexpr int kRowH = 17, kListTop = 80, kVisibleRows = 7;

  enum class Screen : uint8_t { Categories, Convert };

  void openCategory(int cat);
  void typeKey(const Input& in);
  double baseValue(bool& ok) const;  // valeur saisie, dans l'unité de base
  double valueIn(int unit, double base) const;

  void drawCategories(Canvas& c, const Palette& p) const;
  void drawConvert(Canvas& c, const Palette& p) const;

  Screen m_screen = Screen::Categories;
  float m_screenMs = 0;
  int m_cat = 0;
  Spring m_hlX, m_hlY;  // case surlignée (animée)

  // Unité source et sélection, gardées par catégorie pendant la session.
  uint8_t m_from[16] = {};
  uint8_t m_sel[16] = {};
  bool m_seen[16] = {};
  char m_input[kMaxInput + 1] = "1";
  bool m_fresh = true;  // le prochain chiffre remplace la saisie
  Spring m_rowHl, m_scroll, m_fromAnim;
  float m_blinkMs = 0;
};

}  // namespace lw
