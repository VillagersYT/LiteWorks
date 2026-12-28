#pragma once

#include "core/canvas.h"
#include "core/clock.h"
#include "core/theme.h"

namespace lw {

// Affichage de l'heure selon les ClockSettings (numérique avec chiffres
// animés, analogique, en lettres). Utilisé par l'app Horloge et par l'aperçu
// de Paramètres.
class ClockFace {
 public:
  void reset(const DateTime& now, const ClockSettings& settings);
  // Renvoie true s'il faut redessiner.
  bool update(const DateTime& now, uint32_t dtMs);
  // preview : zone réduite (la position haut / bas est ignorée).
  void draw(Canvas& c, const Palette& p, const Rect& region, bool preview) const;

 private:
  static constexpr int kMaxChars = 12;
  static constexpr float kDigitAnimMs = 380.0f;

  int buildMain(char* out) const;
  Color clockColor(const Palette& p) const;
  void drawGlyph(Canvas& c, uint32_t ch, int x, int y, int scale, Color color, uint8_t a) const;
  void drawDigital(Canvas& c, const Palette& p, const Rect& region, bool preview) const;
  void drawAnalog(Canvas& c, const Palette& p, const Rect& region) const;
  void drawWords(Canvas& c, const Palette& p, const Rect& region, bool preview) const;

  const ClockSettings* m_settings = nullptr;
  DateTime m_now{};
  int m_lastSecond = -1;
  float m_time = 0;
  char m_shown[kMaxChars] = {};
  char m_previous[kMaxChars] = {};
  float m_changedAt[kMaxChars] = {};
};

}  // namespace lw
