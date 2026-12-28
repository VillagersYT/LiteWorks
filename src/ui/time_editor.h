#pragma once

#include "core/canvas.h"
#include "core/clock.h"
#include "core/input.h"
#include "core/mathx.h"
#include "core/theme.h"

namespace lw {

// Réglage de la date et de l'heure en cases : ←→ choisir la case, ↑↓ changer
// la valeur (en boucle), chiffres pour taper directement (on passe à la case
// suivante une fois remplie), OK valider, Retour annuler.
class TimeEditor {
 public:
  enum class Result : uint8_t { None, Validated, Cancelled };

  void open(const DateTime& value, bool withDate);
  Result update(const Input& in, uint32_t dtMs, bool& redraw);
  DateTime value() const;
  // Lignes de cases centrées en cx, à partir de y. Renvoie la hauteur occupée.
  int draw(Canvas& c, const Palette& p, int cx, int y, float opacity) const;

 private:
  enum Field { Day, Month, Year, Hour, Minute, Second, kFieldCount };

  int first() const { return m_withDate ? Day : Hour; }
  int minOf(int f) const;
  int maxOf(int f) const;
  int digitsOf(int f) const { return f == Year ? 4 : 2; }
  void move(int direction);
  void change(int direction);
  void type(int digit);
  void clampDay();
  RectF fieldRect(int f, int cx, int y) const;

  int m_values[kFieldCount] = {};
  bool m_withDate = false;
  int m_field = Hour;
  int m_typed = 0;      // chiffres déjà tapés dans la case courante
  int m_typedValue = 0;
  Spring m_highlight;   // position animée de la case surlignée
};

}  // namespace lw
