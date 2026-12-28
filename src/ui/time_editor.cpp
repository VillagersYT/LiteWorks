#include "ui/time_editor.h"

namespace lw {

static constexpr int kScale = 3;              // chiffres de 15 x 21 px
static constexpr int kDigitW = 6 * kScale;    // avance d'un chiffre
static constexpr int kBoxPad = 7;
static constexpr int kBoxH = 7 * kScale + 2 * kBoxPad + 2;
static constexpr int kSepW = 16;              // « : » ou « / » entre deux cases
static constexpr int kRowGap = 22;            // place pour les chevrons entre les lignes

static const char* const kNames[] = {"Jour", "Mois", "Année", "Heures", "Minutes", "Secondes"};

static constexpr Key kDigitKeys[10] = {Key::Zero, Key::One, Key::Two,   Key::Three, Key::Four,
                                       Key::Five, Key::Six, Key::Seven, Key::Eight, Key::Nine};

void TimeEditor::open(const DateTime& t, bool withDate) {
  m_values[Day] = t.day;
  m_values[Month] = t.month;
  m_values[Year] = t.year;
  m_values[Hour] = t.hour;
  m_values[Minute] = t.minute;
  m_values[Second] = t.second;
  m_withDate = withDate;
  m_field = withDate ? Day : Hour;
  m_typed = 0;
  m_highlight.snap((float)m_field);
}

DateTime TimeEditor::value() const {
  DateTime t{};
  t.day = m_values[Day];
  t.month = m_values[Month];
  t.year = m_values[Year];
  t.hour = m_values[Hour];
  t.minute = m_values[Minute];
  t.second = m_values[Second];
  return t;
}

int TimeEditor::minOf(int f) const {
  switch (f) {
    case Day: case Month: return 1;
    case Year: return 2000;
    default: return 0;
  }
}

int TimeEditor::maxOf(int f) const {
  switch (f) {
    case Day: return daysInMonth(m_values[Year], m_values[Month]);
    case Month: return 12;
    case Year: return 2099;
    case Hour: return 23;
    default: return 59;
  }
}

void TimeEditor::clampDay() { m_values[Day] = clamp(m_values[Day], 1, maxOf(Day)); }

void TimeEditor::move(int direction) {
  m_typed = 0;
  int count = kFieldCount - first();
  m_field = first() + ((m_field - first() + direction) % count + count) % count;
}

void TimeEditor::change(int direction) {
  m_typed = 0;
  int lo = minOf(m_field), hi = maxOf(m_field), span = hi - lo + 1;
  m_values[m_field] = lo + ((m_values[m_field] - lo + direction) % span + span) % span;
  clampDay();
}

void TimeEditor::type(int digit) {
  m_typedValue = m_typed == 0 ? digit : m_typedValue * 10 + digit;
  m_typed++;
  int lo = minOf(m_field), hi = maxOf(m_field);
  if (m_typed >= digitsOf(m_field)) {
    m_values[m_field] = clamp(m_typedValue, lo, hi);
    clampDay();
    m_typed = 0;
    if (m_field < kFieldCount - 1) m_field++;  // case suivante
  } else {
    // Un seul chiffre tapé : on l'affiche déjà, plafonné.
    m_values[m_field] = clamp(m_typedValue, lo, hi);
  }
}

TimeEditor::Result TimeEditor::update(const Input& in, uint32_t dtMs, bool& redraw) {
  if (in.confirm()) {
    clampDay();
    return Result::Validated;
  }
  if (in.pressed(Key::Back)) return Result::Cancelled;
  if (in.pressed(Key::Left)) move(-1);
  if (in.pressed(Key::Right)) move(1);
  if (in.pressed(Key::Up)) change(1);
  if (in.pressed(Key::Down)) change(-1);
  for (int d = 0; d < 10; d++) {
    if (in.pressed(kDigitKeys[d])) type(d);
  }
  if (in.any()) redraw = true;
  m_highlight.target = (float)m_field;
  if (m_highlight.step((float)dtMs * 0.001f)) redraw = true;
  return Result::None;
}

// Ligne des cases d'un champ : ligne de la date ou de l'heure.
RectF TimeEditor::fieldRect(int f, int cx, int y) const {
  bool dateRow = f <= Year;
  int start = dateRow ? Day : Hour;
  int rowY = y + ((m_withDate && !dateRow) ? kBoxH + kRowGap : 0);
  int total = 0;
  for (int k = start; k < start + 3; k++) total += digitsOf(k) * kDigitW + 2 * kBoxPad;
  total += 2 * kSepW;
  int x = cx - total / 2;
  for (int k = start; k < f; k++) x += digitsOf(k) * kDigitW + 2 * kBoxPad + kSepW;
  return RectF{(float)x, (float)rowY, (float)(digitsOf(f) * kDigitW + 2 * kBoxPad), (float)kBoxH};
}

int TimeEditor::draw(Canvas& c, const Palette& p, int cx, int y, float opacity) const {
  uint8_t a = alpha(opacity);
  y += 10;  // place pour le chevron du haut
  FontStyle font = c.font();
  c.setFont(FontStyle::Smooth);

  // Case surlignée : glisse d'une case à l'autre.
  float h = m_highlight.value;
  int f0 = clamp(ifloor(h), first(), kFieldCount - 1), f1 = min(f0 + 1, kFieldCount - 1);
  RectF hl = lerp(fieldRect(f0, cx, y), fieldRect(f1, cx, y), saturate(h - (float)f0));
  c.fillRoundRect(hl.x, hl.y, hl.w, hl.h, 9, p.accent, alpha(opacity * 0.22f));
  c.strokeRoundRect(hl.x, hl.y, hl.w, hl.h, 9, 2, p.accent, a);
  // Chevrons ▲ ▼ : ↑↓ changent la valeur.
  float mx = hl.x + hl.w * 0.5f;
  c.fillCapsule(mx - 5, hl.y - 4, mx, hl.y - 9, 1.2f, p.accent, a);
  c.fillCapsule(mx, hl.y - 9, mx + 5, hl.y - 4, 1.2f, p.accent, a);
  c.fillCapsule(mx - 5, hl.y + hl.h + 4, mx, hl.y + hl.h + 9, 1.2f, p.accent, a);
  c.fillCapsule(mx, hl.y + hl.h + 9, mx + 5, hl.y + hl.h + 4, 1.2f, p.accent, a);

  for (int f = first(); f < kFieldCount; f++) {
    RectF r = fieldRect(f, cx, y);
    bool selected = f == m_field;
    if (!selected) c.strokeRoundRect(r.x, r.y, r.w, r.h, 9, 1, p.textDim, (uint8_t)(a * 0.45f));
    char text[6];
    int digits = digitsOf(f), v = m_values[f];
    for (int k = digits - 1; k >= 0; k--, v /= 10) text[k] = (char)('0' + v % 10);
    if (selected && m_typed > 0) {
      // Saisie en cours : chiffres tapés, puis « _ ».
      int tv = m_typedValue;
      for (int k = m_typed - 1; k >= 0; k--, tv /= 10) text[k] = (char)('0' + tv % 10);
      for (int k = m_typed; k < digits; k++) text[k] = '_';
    }
    text[digits] = 0;
    c.drawText(text, (int)r.x + kBoxPad + 1, (int)r.y + kBoxPad + 1, kScale, selected ? p.text : p.textDim, a);
    if (f != Year && f != Second) {
      const char* sep = f <= Year ? "/" : ":";
      c.drawText(sep, (int)(r.x + r.w) + kSepW / 2 - 7, (int)r.y + kBoxPad + 1, kScale, p.textDim, a);
    }
  }
  c.setFont(font);

  int height = 10 + kBoxH + (m_withDate ? kRowGap + kBoxH : 0) + 14;
  c.drawTextCentered(kNames[m_field], cx, y - 10 + height - 2, 1, p.accent, a);
  return height + 10;
}

}  // namespace lw
