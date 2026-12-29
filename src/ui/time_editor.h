#pragma once

#include "core/canvas.h"
#include "core/input.h"
#include "core/mathx.h"
#include "core/theme.h"

namespace lw {

// Valeur d'une durée : heures, minutes, secondes.
struct TimeValue {
  int hour = 0, minute = 0, second = 0;
};

// Réglage d'une durée en cases : ←→ choisir la case, ↑↓ changer la valeur
// (en boucle), chiffres pour taper directement (on passe à la case suivante
// une fois remplie), OK valider, Retour annuler.
class TimeEditor {
 public:
  enum class Result : uint8_t { None, Validated, Cancelled };

  void open(const TimeValue& value);
  Result update(const Input& in, uint32_t dtMs, bool& redraw);
  TimeValue value() const;
  // Lignes de cases centrées en cx, à partir de y. Renvoie la hauteur occupée.
  int draw(Canvas& c, const Palette& p, int cx, int y, float opacity) const;

 private:
  enum Field { Hour, Minute, Second, kFieldCount };

  int minOf(int f) const;
  int maxOf(int f) const;
  int digitsOf(int) const { return 2; }
  void move(int direction);
  void change(int direction);
  void type(int digit);
  RectF fieldRect(int f, int cx, int y) const;

  int m_values[kFieldCount] = {};
  int m_field = Hour;
  int m_typed = 0;      // chiffres déjà tapés dans la case courante
  int m_typedValue = 0;
  Spring m_highlight;   // position animée de la case surlignée
};

}  // namespace lw
