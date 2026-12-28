#include "apps/converter_app.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

namespace {

// Valeur dans l'unité de base = valeur × factor + offset (offset : seulement
// pour les températures).
struct Unit {
  const char* symbol;
  const char* name;
  double factor;
  double offset;
};

struct Category {
  const char* name;
  const char* example;  // sous le nom, sur la case
  uint32_t tint;
  const Unit* units;
  int count;
};

const Unit kLength[] = {
    {"nm", "nanomètre", 1e-9, 0},      {"µm", "micromètre", 1e-6, 0},    {"mm", "millimètre", 1e-3, 0},
    {"cm", "centimètre", 1e-2, 0},     {"dm", "décimètre", 1e-1, 0},     {"m", "mètre", 1, 0},
    {"km", "kilomètre", 1e3, 0},       {"in", "pouce", 0.0254, 0},       {"ft", "pied", 0.3048, 0},
    {"yd", "yard", 0.9144, 0},         {"mi", "mile", 1609.344, 0},      {"M", "mille marin", 1852, 0},
    {"UA", "unité astronomique", 1.495978707e11, 0}, {"al", "année-lumière", 9.4607304725808e15, 0},
};
const Unit kArea[] = {
    {"mm²", "millimètre carré", 1e-6, 0}, {"cm²", "centimètre carré", 1e-4, 0}, {"m²", "mètre carré", 1, 0},
    {"a", "are", 100, 0},                 {"ha", "hectare", 1e4, 0},           {"km²", "kilomètre carré", 1e6, 0},
    {"ft²", "pied carré", 0.09290304, 0}, {"acre", "acre", 4046.8564224, 0},
};
const Unit kVolume[] = {
    {"mL", "millilitre", 1e-6, 0}, {"cL", "centilitre", 1e-5, 0}, {"dL", "décilitre", 1e-4, 0},
    {"L", "litre", 1e-3, 0},       {"cm³", "centimètre cube", 1e-6, 0}, {"dm³", "décimètre cube", 1e-3, 0},
    {"m³", "mètre cube", 1, 0},    {"gal", "gallon US", 3.785411784e-3, 0},
};
const Unit kMass[] = {
    {"µg", "microgramme", 1e-9, 0}, {"mg", "milligramme", 1e-6, 0}, {"g", "gramme", 1e-3, 0},
    {"kg", "kilogramme", 1, 0},     {"t", "tonne", 1e3, 0},         {"ct", "carat", 2e-4, 0},
    {"oz", "once", 0.028349523125, 0}, {"lb", "livre (lb)", 0.45359237, 0},
};
const Unit kTime[] = {
    {"ms", "milliseconde", 1e-3, 0}, {"s", "seconde", 1, 0},       {"min", "minute", 60, 0},
    {"h", "heure", 3600, 0},         {"j", "jour", 86400, 0},      {"sem.", "semaine", 604800, 0},
    {"an", "année (365,25 j)", 31557600, 0},
};
const Unit kSpeed[] = {
    {"m/s", "mètre par seconde", 1, 0},    {"km/h", "kilomètre par heure", 1 / 3.6, 0},
    {"km/s", "kilomètre par seconde", 1e3, 0}, {"mi/h", "mile par heure", 0.44704, 0},
    {"nd", "nœud", 1852.0 / 3600.0, 0},    {"c", "vitesse de la lumière", 299792458, 0},
};
const Unit kTemperature[] = {
    {"°C", "degré Celsius", 1, 273.15},
    {"K", "kelvin", 1, 0},
    {"°F", "degré Fahrenheit", 5.0 / 9.0, 273.15 - 32.0 * 5.0 / 9.0},
};
const Unit kEnergy[] = {
    {"J", "joule", 1, 0},       {"kJ", "kilojoule", 1e3, 0},          {"MJ", "mégajoule", 1e6, 0},
    {"Wh", "wattheure", 3600, 0}, {"kWh", "kilowattheure", 3.6e6, 0}, {"cal", "calorie", 4.184, 0},
    {"kcal", "kilocalorie", 4184, 0}, {"eV", "électronvolt", 1.602176634e-19, 0},
    {"BTU", "British thermal unit", 1055.05585, 0},
};
const Unit kPower[] = {
    {"mW", "milliwatt", 1e-3, 0}, {"W", "watt", 1, 0},          {"kW", "kilowatt", 1e3, 0},
    {"MW", "mégawatt", 1e6, 0},   {"ch", "cheval-vapeur", 735.49875, 0}, {"hp", "horsepower", 745.69987158, 0},
};
const Unit kPressure[] = {
    {"Pa", "pascal", 1, 0},     {"hPa", "hectopascal", 100, 0}, {"kPa", "kilopascal", 1e3, 0},
    {"bar", "bar", 1e5, 0},     {"atm", "atmosphère", 101325, 0}, {"mmHg", "millimètre de mercure", 133.322387415, 0},
    {"psi", "livre par pouce carré", 6894.757293168, 0},
};
const Unit kAngle[] = {
    {"°", "degré", 3.14159265358979323846 / 180.0, 0},
    {"rad", "radian", 1, 0},
    {"gr", "grade", 3.14159265358979323846 / 200.0, 0},
    {"tr", "tour", 2 * 3.14159265358979323846, 0},
    {"'", "minute d'angle", 3.14159265358979323846 / 10800.0, 0},
};
const Unit kData[] = {
    {"bit", "bit", 0.125, 0},     {"o", "octet", 1, 0},          {"Ko", "kilooctet", 1e3, 0},
    {"Mo", "mégaoctet", 1e6, 0},  {"Go", "gigaoctet", 1e9, 0},  {"To", "téraoctet", 1e12, 0},
    {"Kio", "kibioctet", 1024, 0}, {"Mio", "mébioctet", 1048576, 0}, {"Gio", "gibioctet", 1073741824, 0},
};
const Unit kPrefixes[] = {
    {"p", "pico (10^-12)", 1e-12, 0}, {"n", "nano (10^-9)", 1e-9, 0}, {"µ", "micro (10^-6)", 1e-6, 0},
    {"m", "milli (10^-3)", 1e-3, 0},  {"c", "centi (10^-2)", 1e-2, 0}, {"d", "déci (10^-1)", 1e-1, 0},
    {"", "sans préfixe", 1, 0},             {"da", "déca (10^1)", 1e1, 0},   {"h", "hecto (10^2)", 1e2, 0},
    {"k", "kilo (10^3)", 1e3, 0},     {"M", "méga (10^6)", 1e6, 0},    {"G", "giga (10^9)", 1e9, 0},
    {"T", "téra (10^12)", 1e12, 0},
};

#define LW_UNITS(a) a, (int)(sizeof(a) / sizeof(a[0]))
const Category kCategories[] = {
    {"Longueur", "m km mi", 0x3B82F6, LW_UNITS(kLength)},
    {"Aire", "m² ha", 0x22C55E, LW_UNITS(kArea)},
    {"Volume", "L m³", 0x06B6D4, LW_UNITS(kVolume)},
    {"Masse", "g kg lb", 0xA855F7, LW_UNITS(kMass)},
    {"Durée", "s min h", 0xF59E0B, LW_UNITS(kTime)},
    {"Vitesse", "m/s km/h", 0xEF4444, LW_UNITS(kSpeed)},
    {"Température", "°C K °F", 0xF97316, LW_UNITS(kTemperature)},
    {"Énergie", "J kWh cal", 0xEAB308, LW_UNITS(kEnergy)},
    {"Puissance", "W kW ch", 0x84CC16, LW_UNITS(kPower)},
    {"Pression", "Pa bar atm", 0x0EA5E9, LW_UNITS(kPressure)},
    {"Angle", "° rad", 0xEC4899, LW_UNITS(kAngle)},
    {"Données", "o Ko Go", 0x64748B, LW_UNITS(kData)},
    {"Préfixes", "m k M µ", 0x14B8A6, LW_UNITS(kPrefixes)},
};
#undef LW_UNITS
constexpr int kCategoryCount = (int)(sizeof(kCategories) / sizeof(kCategories[0]));
constexpr int kCols = 3;
// Unité source par défaut de chaque catégorie (mètre, m², litre...).
const uint8_t kDefaultFrom[kCategoryCount] = {6, 2, 3, 3, 2, 1, 0, 4, 2, 4, 0, 3, 9};
const uint8_t kDefaultTo[kCategoryCount] = {5, 4, 6, 2, 3, 0, 2, 0, 1, 3, 1, 2, 6};

float tileX(int i) { return 8.0f + (float)(i % kCols) * 102.0f; }
float tileY(int i) { return 36.0f + (float)(i / kCols) * 35.0f; }

void appendText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}

}  // namespace

// --- Nombres ------------------------------------------------------------------

bool ConverterApp::parse(const char* s, double& out) {
  bool neg = false;
  if (*s == '-') {
    neg = true;
    s++;
  }
  double m = 0;
  int digits = 0, exp10 = 0;
  while (*s >= '0' && *s <= '9') {
    m = m * 10 + (*s++ - '0');
    digits++;
  }
  if (*s == '.') {
    s++;
    while (*s >= '0' && *s <= '9') {
      m = m * 10 + (*s++ - '0');
      exp10--;
      digits++;
    }
  }
  if (digits == 0) return false;
  if (*s == 'E') {
    s++;
    bool eneg = false;
    if (*s == '-') {
      eneg = true;
      s++;
    }
    int e = 0, ed = 0;
    while (*s >= '0' && *s <= '9') {
      if (e < 400) e = e * 10 + (*s - '0');
      s++;
      ed++;
    }
    if (ed == 0) return false;
    exp10 += eneg ? -e : e;
  }
  if (*s) return false;
  if (exp10 > 330) return false;
  while (exp10 > 0) {
    m *= 10;
    exp10--;
  }
  while (exp10 < 0) {
    m /= 10;
    exp10++;
  }
  out = neg ? -m : m;
  return true;
}

void ConverterApp::format(double v, int sig, char* out, bool group) {
  char* q = out;
  if (v != v || v > 1e300 || v < -1e300) {
    appendText(q, "trop grand");
    *q = 0;
    return;
  }
  if (v < 0) {
    *q++ = '-';
    v = -v;
  }
  if (v < 1e-300) {
    *q++ = '0';
    *q = 0;
    return;
  }
  // v = m × 10^e, 1 <= m < 10.
  int e = 0;
  double m = v;
  while (m >= 10) {
    m /= 10;
    e++;
  }
  while (m < 1) {
    m *= 10;
    e--;
  }
  // `sig` chiffres arrondis (au plus 17).
  if (sig > 17) sig = 17;
  double scale = 1;
  for (int i = 1; i < sig; i++) scale *= 10;
  uint64_t n = (uint64_t)(m * scale + 0.5);
  if ((double)n >= scale * 10) {
    n /= 10;
    e++;
  }
  char d[20] = {};
  for (int i = sig - 1; i >= 0; i--) {
    d[i] = (char)('0' + n % 10);
    n /= 10;
  }
  int last = sig - 1;  // dernier chiffre non nul
  while (last > 0 && d[last] == '0') last--;

  if (e >= -5 && e < 12) {
    if (e < 0) {
      *q++ = '0';
      *q++ = '.';
      for (int i = 0; i < -e - 1; i++) *q++ = '0';
      for (int i = 0; i <= last; i++) *q++ = d[i];
    } else {
      // Partie entière (groupée par 3 avec des espaces au-delà de 4 chiffres).
      int intDigits = e + 1;
      for (int i = 0; i < intDigits; i++) {
        if (group && intDigits > 4 && i > 0 && (intDigits - i) % 3 == 0) *q++ = ' ';
        *q++ = i < sig ? d[i] : '0';
      }
      if (last >= intDigits) {
        *q++ = '.';
        for (int i = intDigits; i <= last; i++) *q++ = d[i];
      }
    }
  } else {
    *q++ = d[0];
    if (last > 0) {
      *q++ = '.';
      for (int i = 1; i <= last; i++) *q++ = d[i];
    }
    *q++ = 'E';
    if (e < 0) {
      *q++ = '-';
      e = -e;
    }
    char t[4];
    int k = 0;
    do {
      t[k++] = (char)('0' + e % 10);
      e /= 10;
    } while (e > 0 && k < 3);
    while (k > 0) *q++ = t[--k];
  }
  *q = 0;
}

// --- Icône --------------------------------------------------------------------

void ConverterApp::drawIcon(Canvas& c, float cx, float cy, float s, uint8_t a) const {
  // Deux flèches opposées (⇄) et une règle graduée.
  float w = s * 0.25f, r = s * 0.05f;
  float y1 = cy - s * 0.16f, y2 = cy + s * 0.16f;
  c.fillCapsule(cx - w, y1, cx + w, y1, r, 0xFFFF, a);
  c.fillCapsule(cx + w, y1, cx + w - s * 0.12f, y1 - s * 0.11f, r, 0xFFFF, a);
  c.fillCapsule(cx + w, y1, cx + w - s * 0.12f, y1 + s * 0.11f, r, 0xFFFF, a);
  c.fillCapsule(cx - w, y2, cx + w, y2, r, 0xFFFF, a);
  c.fillCapsule(cx - w, y2, cx - w + s * 0.12f, y2 - s * 0.11f, r, 0xFFFF, a);
  c.fillCapsule(cx - w, y2, cx - w + s * 0.12f, y2 + s * 0.11f, r, 0xFFFF, a);
}

// --- Logique ----------------------------------------------------------------------

void ConverterApp::enter(Shell&) {
  m_screenMs = 0;
  m_hlX.snap(tileX(m_cat));
  m_hlY.snap(tileY(m_cat));
}

void ConverterApp::openCategory(int cat) {
  m_cat = cat;
  if (!m_seen[cat]) {
    m_seen[cat] = true;
    m_from[cat] = kDefaultFrom[cat];
    m_sel[cat] = kDefaultTo[cat];
  }
  m_input[0] = '1';
  m_input[1] = 0;
  m_fresh = true;
  m_screen = Screen::Convert;
  m_screenMs = 0;
  m_rowHl.snap((float)m_sel[cat]);
  float top = (float)max(0, m_sel[cat] - kVisibleRows / 2);
  int n = kCategories[cat].count;
  m_scroll.snap(min(top, (float)max(0, n - kVisibleRows)));
  m_fromAnim.snap(0);
}

double ConverterApp::baseValue(bool& ok) const {
  double v = 0;
  ok = parse(m_input, v);
  const Unit& u = kCategories[m_cat].units[m_from[m_cat]];
  return v * u.factor + u.offset;
}

double ConverterApp::valueIn(int unit, double base) const {
  const Unit& u = kCategories[m_cat].units[unit];
  return (base - u.offset) / u.factor;
}

void ConverterApp::typeKey(const Input& in) {
  static const Key kDigitKeys[10] = {Key::Zero, Key::One, Key::Two,   Key::Three, Key::Four,
                                     Key::Five, Key::Six, Key::Seven, Key::Eight, Key::Nine};
  int len = 0;
  while (m_input[len]) len++;
  auto hasChar = [this](char ch) {
    for (const char* s = m_input; *s; s++) {
      if (*s == ch) return true;
    }
    return false;
  };
  auto push = [&](char ch) {
    if (len < kMaxInput) {
      m_input[len++] = ch;
      m_input[len] = 0;
    }
  };
  auto startFresh = [&]() {
    if (m_fresh) {
      len = 0;
      m_input[0] = 0;
      m_fresh = false;
    }
  };
  for (int d = 0; d < 10; d++) {
    if (!in.pressed(kDigitKeys[d])) continue;
    startFresh();
    if (len == 1 && m_input[0] == '0') len = 0;  // pas de zéro en tête
    else if (len == 2 && m_input[0] == '-' && m_input[1] == '0') len = 1;
    push((char)('0' + d));
  }
  if (in.pressed(Key::Dot)) {
    startFresh();
    if (!hasChar('.') && !hasChar('E')) {
      if (len == 0 || m_input[len - 1] == '-') push('0');
      push('.');
    }
  }
  if (in.pressed(Key::EE) || in.pressed(Key::Power)) {
    m_fresh = false;
    if (!hasChar('E') && len > 0 && m_input[len - 1] >= '0' && m_input[len - 1] <= '9') push('E');
  }
  if (in.pressed(Key::Minus)) {
    if (m_fresh) {  // nouvelle saisie négative
      startFresh();
      push('-');
    } else if (len > 0 && m_input[len - 1] == 'E') {
      push('-');
    } else if (m_input[0] == '-') {
      for (int i = 0; i < len; i++) m_input[i] = m_input[i + 1];
      len--;
    } else if (len < kMaxInput) {
      for (int i = len; i >= 0; i--) m_input[i + 1] = m_input[i];
      m_input[0] = '-';
      len++;
    }
  }
  if (in.pressed(Key::Backspace)) {
    m_fresh = false;
    if (len > 0) m_input[--len] = 0;
  }
}

bool ConverterApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_screenMs += dt;
  m_blinkMs += dt;
  bool redraw = in.any() || m_screenMs < 400.0f;

  if (m_screen == Screen::Categories) {
    int n = kCategoryCount, rows = (n + kCols - 1) / kCols;
    int col = m_cat % kCols, row = m_cat / kCols;
    if (in.pressed(Key::Left)) m_cat = (m_cat + n - 1) % n;
    if (in.pressed(Key::Right)) m_cat = (m_cat + 1) % n;
    if (in.pressed(Key::Up)) {
      row = (row + rows - 1) % rows;
      m_cat = min(row * kCols + col, n - 1);
    }
    if (in.pressed(Key::Down)) {
      row = (row + 1) % rows;
      m_cat = min(row * kCols + col, n - 1);
    }
    m_hlX.target = tileX(m_cat);
    m_hlY.target = tileY(m_cat);
    if (in.confirm()) {
      openCategory(m_cat);
    } else if (in.pressed(Key::Back)) {
      finish(shell);
      return true;
    }
  } else {
    const Category& cat = kCategories[m_cat];
    int n = cat.count;
    uint8_t& from = m_from[m_cat];
    uint8_t& sel = m_sel[m_cat];
    if (in.pressed(Key::Back)) {
      m_screen = Screen::Categories;
      m_screenMs = 0;
      m_hlX.snap(tileX(m_cat));
      m_hlY.snap(tileY(m_cat));
      return true;
    }
    if (in.pressed(Key::Left)) {
      from = (uint8_t)((from + n - 1) % n);
      m_fromAnim.value = -1;
      m_fromAnim.target = 0;
    }
    if (in.pressed(Key::Right)) {
      from = (uint8_t)((from + 1) % n);
      m_fromAnim.value = 1;
      m_fromAnim.target = 0;
    }
    if (in.pressed(Key::Up)) sel = (uint8_t)((sel + n - 1) % n);
    if (in.pressed(Key::Down)) sel = (uint8_t)((sel + 1) % n);
    if (in.confirm() && sel != from) {
      // La ligne choisie devient l'unité de départ, avec sa valeur convertie.
      bool ok;
      double base = baseValue(ok);
      if (ok) {
        char text[40];
        format(valueIn(sel, base), 10, text, false);
        int k = 0;
        while (text[k] && k < kMaxInput) {
          m_input[k] = text[k];
          k++;
        }
        m_input[k] = 0;
      }
      uint8_t old = from;
      from = sel;
      sel = old;
      m_fresh = true;
      m_fromAnim.value = 1;
      m_fromAnim.target = 0;
    }
    typeKey(in);
    if (in.any()) m_blinkMs = 0;
    m_rowHl.target = (float)sel;
    float top = m_scroll.target;
    if (sel < top) top = (float)sel;
    if (sel > top + kVisibleRows - 1) top = (float)(sel - kVisibleRows + 1);
    m_scroll.target = max(0.0f, top);
    if ((int)(m_blinkMs / 500.0f) != (int)((m_blinkMs - dt) / 500.0f)) redraw = true;
  }
  float s = dt * 0.001f;
  if (m_hlX.step(s)) redraw = true;
  if (m_hlY.step(s)) redraw = true;
  if (m_rowHl.step(s)) redraw = true;
  if (m_scroll.step(s)) redraw = true;
  if (m_fromAnim.step(s)) redraw = true;
  return redraw;
}

// --- Dessin --------------------------------------------------------------------------

void ConverterApp::drawCategories(Canvas& c, const Palette& p) const {
  float intro = easeOutCubic(m_screenMs / 350.0f);
  c.drawText("Convertisseur", 12, 10, 2, p.text, alpha(intro));
  c.drawTextRight("OK : ouvrir", 310, 16, 1, p.textDim, alpha(intro));
  for (int i = 0; i < kCategoryCount; i++) {
    float x = tileX(i), y = tileY(i);
    // Arrivée en cascade.
    float k = easeOutCubic((m_screenMs - (float)i * 18.0f) / 300.0f);
    if (k <= 0) continue;
    y += (1 - k) * 14;
    if (!c.intersects((int)x - 2, (int)y - 2, 102, 35)) continue;
    const Category& cat = kCategories[i];
    drawGlass(c, p, x, y, 98, 31, 8, k);
    c.fillRoundRect(x + 5, y + 6, 3, 19, 1.5f, toColor(cat.tint), alpha(k));
    c.drawText(cat.name, (int)x + 13, (int)y + 6, 1, p.text, alpha(k));
    c.drawText(cat.example, (int)x + 13, (int)y + 18, 1, p.textDim, alpha(k));
  }
  float hx = m_hlX.value, hy = m_hlY.value;
  if (c.intersects((int)hx - 4, (int)hy - 4, 106, 39)) {
    c.strokeRoundRect(hx - 2, hy - 2, 102, 35, 10, 2.0f, p.accent, alpha(intro));
  }
  const Category& cur = kCategories[m_cat];
  char line[48];
  char* q = line;
  appendText(q, cur.name);
  appendText(q, " : ");
  char count[8];
  format((double)cur.count, 3, count, false);
  appendText(q, count);
  appendText(q, " unités");
  *q = 0;
  c.drawTextCentered(line, 160, 222, 1, p.textDim, alpha(intro));
}

void ConverterApp::drawConvert(Canvas& c, const Palette& p) const {
  const Category& cat = kCategories[m_cat];
  float intro = easeOutCubic(m_screenMs / 300.0f);
  Color tint = toColor(cat.tint);
  bool ok;
  double base = baseValue(ok);
  int from = m_from[m_cat];
  const Unit& src = cat.units[from];

  // En-tête.
  if (c.intersects(0, 0, kScreenWidth, 30)) {
    c.fillRoundRect(12, 9, 4, 16, 2, tint, alpha(intro));
    c.drawText(cat.name, 22, 10, 2, p.text, alpha(intro));
  }

  // Saisie.
  float boxY = 32 + (1 - intro) * 10;
  if (c.intersects(0, (int)boxY - 2, kScreenWidth, 44)) {
    drawGlass(c, p, 8, boxY, 304, 40, 10, intro);
    c.strokeRoundRect(8, boxY, 304, 40, 10, 1.5f, tint, alpha(intro * 0.9f));
    const char* shown = m_input[0] ? m_input : "0";
    c.drawText(shown, 18, (int)boxY + 6, 2, ok || !m_input[0] ? p.text : toColor(0xF87171), alpha(intro));
    int w = Canvas::textWidth(shown, 2);
    if ((int)(m_blinkMs / 500.0f) % 2 == 0 && !m_fresh) {
      c.fillRect(19 + w, (int)boxY + 5, 2, 16, p.accent, alpha(intro));
    }
    if (m_fresh) c.fillRect(18, (int)boxY + 23, w, 1, p.accent, alpha(intro * 0.6f));
    float shift = m_fromAnim.value * 14.0f;
    float k = 1.0f - min(1.0f, m_fromAnim.value < 0 ? -m_fromAnim.value : m_fromAnim.value);
    c.drawTextRight(src.symbol, (int)(300 + shift), (int)boxY + 6, 2, tint, alpha(intro * (0.4f + 0.6f * k)));
    char hint[48];
    char* q = hint;
    appendText(q, "\xE2\x86\x90 ");  // ←
    appendText(q, src.name);
    appendText(q, " \xE2\x86\x92");  // →
    *q = 0;
    c.drawText(hint, 18, (int)boxY + 27, 1, p.textDim, alpha(intro));
  }

  // Liste des unités.
  const float top = (float)kListTop;
  const int n = cat.count;
  float listH = (float)(kRowH * kVisibleRows);
  if (c.intersects(0, (int)top - 4, kScreenWidth, (int)listH + 8)) {
    drawGlass(c, p, 8, top - 3, 304, listH + 6, 10, intro);
    Rect saved = c.clip();
    c.setClip(Rect{8, (int)top - 2, 304, (int)listH + 4}.intersected(saved));
    float hy = top + (m_rowHl.value - m_scroll.value) * kRowH;
    c.fillRoundRect(12, hy, 296, kRowH, 6, p.accent, alpha(intro * 0.28f));
    for (int i = 0; i < n; i++) {
      float y = top + ((float)i - m_scroll.value) * kRowH;
      if (y < top - kRowH || y > top + listH) continue;
      if (!c.intersects(0, (int)y, kScreenWidth, kRowH)) continue;
      const Unit& u = cat.units[i];
      bool isFrom = i == from;
      if (isFrom) c.fillRoundRect(14, y + 4, 3, kRowH - 8, 1.5f, tint, alpha(intro));
      c.drawText(u.name, 22, (int)y + 5, 1, isFrom ? tint : p.textDim, alpha(intro));
      char value[48];
      if (ok) format(valueIn(i, base), 7, value, true);
      else {
        value[0] = '-';
        value[1] = 0;
      }
      int sw = Canvas::textWidth(u.symbol, 1);
      int right = 302 - max(sw, 24);
      c.drawTextRight(value, right - 6, (int)y + 5, 1, p.text, alpha(intro));
      c.drawText(u.symbol, right, (int)y + 5, 1, isFrom ? tint : p.text, alpha(intro));
    }
    c.setClip(saved);
    // Barre de défilement.
    if (n > kVisibleRows) {
      float h = listH * (float)kVisibleRows / (float)n;
      float y = top + (listH - h) * m_scroll.value / (float)(n - kVisibleRows);
      c.fillRoundRect(309, y, 2, h, 1, p.textDim, alpha(intro * 0.5f));
    }
  }

  if (c.intersects(0, 204, kScreenWidth, 36)) {
    c.drawTextCentered("Chiffres . E - : valeur   Suppr : effacer", 160, 208, 1, p.textDim, alpha(intro));
    c.drawTextCentered("\xE2\x86\x90\xE2\x86\x92 unité   \xE2\x86\x91\xE2\x86\x93 choisir   OK : partir de", 160, 222,
                       1, p.textDim, alpha(intro));
  }
}

void ConverterApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_screen == Screen::Categories) drawCategories(c, p);
  else drawConvert(c, p);
}

}  // namespace lw
