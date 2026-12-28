// Fonctions intégrées de la console Python (mode console de la machine
// virtuelle, voir Vm::setConsole). Calculs en double précision sans libm,
// résultats rangés en décimaux 32 bits comme le reste de LiteScript.
#include "core/mathx.h"
#include "platform/platform.h"
#include "script/console_help.h"
#include "script/vm.h"
#include "script/vm_internal.h"

namespace lw::script {

namespace {

// --- Maths en double précision (sans libm) ----------------------------------------

constexpr double kPiD = 3.14159265358979323846;
constexpr double kLn2Hi = 6.93147180369123816490e-01, kLn2Lo = 1.90821492927058770002e-10;
constexpr double kLn10 = 2.30258509299404568402;

double dabs(double x) { return x < 0 ? -x : x; }
bool dnan(double x) { return x != x; }
double dinf() { return __builtin_inf(); }

uint64_t dbits(double d) {
  uint64_t u;
  __builtin_memcpy(&u, &d, 8);
  return u;
}
double bitsd(uint64_t u) {
  double d;
  __builtin_memcpy(&d, &u, 8);
  return d;
}

double dnearest(double v) { return (double)(int64_t)(v < 0 ? v - 0.5 : v + 0.5); }

double dfloor(double x) {
  if (!(dabs(x) < 4.5e15)) return x;
  double d = (double)(int64_t)x;
  return d > x ? d - 1 : d;
}

double dsqrt(double x) {
  if (!(x > 0)) return 0;
  if (x == dinf()) return x;
  // Estimation par l'exposant, puis Newton.
  double r = bitsd((dbits(x) >> 1) + (1023ull << 51));
  for (int i = 0; i < 6; i++) r = 0.5 * (r + x / r);
  return r;
}

// 2^k (k entier).
double dscale(double x, int k) {
  while (k > 1000) {
    x *= bitsd((uint64_t)(1023 + 1000) << 52);
    k -= 1000;
  }
  while (k < -1000) {
    x *= bitsd((uint64_t)(1023 - 1000) << 52);
    k += 1000;
  }
  return x * bitsd((uint64_t)(1023 + k) << 52);
}

double dexp(double x) {
  if (dnan(x)) return x;
  if (x > 709.78) return dinf();
  if (x < -745.2) return 0;
  double k = dnearest(x / 0.69314718055994530942);
  double r = (x - k * kLn2Hi) - k * kLn2Lo;
  double term = 1, sum = 1;
  for (int i = 1; i <= 16; i++) {
    term *= r / i;
    sum += term;
  }
  return dscale(sum, (int)k);
}

double dlog(double x) {
  if (!(x > 0)) return -dinf();
  if (x == dinf()) return x;
  int e = 0;
  if (x < 2.2250738585072014e-308) {
    x *= 18014398509481984.0;  // 2^54
    e = -54;
  }
  uint64_t u = dbits(x);
  e += (int)((u >> 52) & 0x7FF) - 1023;
  double m = bitsd((u & 0x000FFFFFFFFFFFFFull) | (1023ull << 52));
  if (m > 1.41421356237309504880) {
    m *= 0.5;
    e++;
  }
  double s = (m - 1) / (m + 1), s2 = s * s, term = s, sum = 0;
  for (int i = 1; i <= 23; i += 2) {
    sum += term / i;
    term *= s2;
  }
  return 2 * sum + e * kLn2Hi + e * kLn2Lo;
}

// sin et cos sur [-pi/4, pi/4].
double sinPoly(double r) {
  double r2 = r * r, term = r, sum = r;
  for (int i = 1; i <= 9; i++) {
    term *= -r2 / ((2 * i) * (2 * i + 1));
    sum += term;
  }
  return sum;
}
double cosPoly(double r) {
  double r2 = r * r, term = 1, sum = 1;
  for (int i = 1; i <= 9; i++) {
    term *= -r2 / ((2 * i - 1) * (2 * i));
    sum += term;
  }
  return sum;
}
// Réduction : x = k pi/2 + r.
double dsincos(double x, bool cosine) {
  double k = dnearest(x * 0.63661977236758134308);
  double r = ((x - k * 1.57079632673412561417) - k * 6.07710050650619224932e-11) - k * 2.02226624879595063154e-21;
  int q = (int)((int64_t)k & 3) + (cosine ? 1 : 0);
  switch (q & 3) {
    case 0: return sinPoly(r);
    case 1: return cosPoly(r);
    case 2: return -sinPoly(r);
    default: return -cosPoly(r);
  }
}

double datan(double x) {
  if (dnan(x)) return x;
  bool neg = x < 0;
  if (neg) x = -x;
  double base = 0;
  bool inverted = false;
  if (x > 1) {
    x = 1 / x;
    inverted = true;
  }
  if (x > 0.26794919243112270647) {  // tan(15°)
    const double s3 = 1.73205080756887729353;
    x = (x * s3 - 1) / (s3 + x);
    base = kPiD / 6;
  }
  double x2 = x * x, term = x, sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += (i & 1 ? -term : term) / (2 * i + 1);
    term *= x2;
  }
  double r = base + sum;
  if (inverted) r = kPiD / 2 - r;
  return neg ? -r : r;
}

double datan2(double y, double x) {
  if (x == 0) return y > 0 ? kPiD / 2 : y < 0 ? -kPiD / 2 : 0;
  double a = datan(y / x);
  if (x < 0) a += y < 0 ? -kPiD : kPiD;
  return a;
}

}  // namespace

double consolePow(double x, double y, bool& ok) {
  ok = true;
  if (y == dfloor(y) && dabs(y) < 1e9) {
    int64_t n = (int64_t)y;
    uint64_t e = n < 0 ? (uint64_t)(-n) : (uint64_t)n;
    double r = 1, b = x;
    for (; e; e >>= 1) {
      if (e & 1) r *= b;
      b *= b;
    }
    return n < 0 ? 1 / r : r;
  }
  if (x < 0) {
    ok = false;
    return 0;
  }
  if (x == 0) return 0;
  return dexp(y * dlog(x));
}

namespace {

float toF(double d) {
  if (dnan(d)) return __builtin_nanf("");
  if (d > 3.4028235677973366e38) return __builtin_inff();
  if (d < -3.4028235677973366e38) return -__builtin_inff();
  return (float)d;
}

// Entier si la valeur tient sur 32 bits, sinon décimal.
Value intOrFloat(int64_t v) {
  if (v >= -2147483647ll - 1 && v <= 2147483647ll) return makeInt((int32_t)v);
  return makeFloat(toF((double)v));
}
Value intOrFloatD(double v) {
  if (v == dfloor(v) && v >= -2147483648.0 && v <= 2147483647.0) return makeInt((int32_t)(int64_t)v);
  return makeFloat(toF(v));
}

// Nombre d'arguments des fonctions de la console (contrôle de sûreté).
struct Arity {
  uint8_t min, max;
};
const Arity kArity[kConsoleEnd - kConsoleFirst] = {
    {0, 8},  // print
    {1, 1},  // echo
    {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 2}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {2, 2},  // tan..hypot
    {2, 8}, {2, 8}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {2, 2}, {2, 2},                          // gcd..perm
    {1, 1}, {1, 1}, {1, 1}, {2, 2},                                                          // bin..int base
    {2, 2}, {1, 1}, {2, 2}, {1, 1},                                                          // hasard
    {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 3},                  // sum..range
    {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 2}, {2, 2}, {3, 3}, {2, 2}, {2, 2}, {2, 2},  // upper..index
    {2, 2}, {2, 2}, {3, 3}, {2, 2}, {1, 1}, {1, 1},                                          // startswith..reverse
    {3, 3}, {2, 2},                                                                          // slice, contains
    {3, 3}, {1, 1}, {1, 1}, {0, 0}, {0, 1}, {1, 1}, {2, 2}, {1, 1}, {2, 2},                  // convert..pow
};

const char* consoleName(uint8_t id) {
  static const char* const kNames[kConsoleEnd - kConsoleFirst] = {
      "print",  "echo",    "tan",     "asin",     "acos",    "atan",   "exp",        "log",      "log10",
      "ceil",   "degrees", "radians", "hypot",    "gcd",     "lcm",    "isprime",    "factor",   "divisors",
      "fact",   "comb",    "perm",    "bin",      "hex",     "oct",    "int",        "randint",  "choice",
      "uniform", "shuffle", "sum",    "sorted",   "mean",    "median", "variance",   "stdev",    "reversed",
      "list",   "range",   "upper",   "lower",    "ord",     "chr",    "strip",      "split",    "join",
      "replace", "find",   "count",   "index",    "startswith", "endswith", "insert", "remove",  "sort",
      "reverse", "slice",  "in",      "convert",  "c2f",     "f2c",    "time",       "help",     "type",
      "round",  "bool",    "pow"};
  if (id >= kConsoleFirst && id < kConsoleEnd) return kNames[id - kConsoleFirst];
  switch (id) {
    case BSin: return "sin";
    case BCos: return "cos";
    case BAtan2: return "atan2";
    case BStr: return "str";
    case BFloat: return "float";
    default: return "?";
  }
}

// Unités de convert().
struct UnitInfo {
  const char* name;
  uint8_t dim;
  double factor;  // vers l'unité de base de la grandeur
};
enum : uint8_t { DLength, DMass, DTime, DSpeed, DArea, DVolume, DEnergy, DPressure, DAngle, DData, DTemp };
const char* const kDims[] = {"une longueur", "une masse",   "une durée", "une vitesse", "une aire",      "un volume",
                             "une énergie",  "une pression", "un angle", "une taille de données", "une température"};
const UnitInfo kUnits[] = {
    {"m", DLength, 1},          {"km", DLength, 1e3},        {"dm", DLength, 0.1},        {"cm", DLength, 0.01},
    {"mm", DLength, 1e-3},      {"um", DLength, 1e-6},       {"µm", DLength, 1e-6},       {"nm", DLength, 1e-9},
    {"mi", DLength, 1609.344},  {"yd", DLength, 0.9144},     {"ft", DLength, 0.3048},     {"in", DLength, 0.0254},
    {"nmi", DLength, 1852},     {"ua", DLength, 1.495978707e11}, {"al", DLength, 9.4607304725808e15},
    {"kg", DMass, 1},           {"g", DMass, 1e-3},          {"mg", DMass, 1e-6},         {"t", DMass, 1e3},
    {"lb", DMass, 0.45359237},  {"oz", DMass, 0.028349523125},
    {"s", DTime, 1},            {"ms", DTime, 1e-3},         {"min", DTime, 60},          {"h", DTime, 3600},
    {"j", DTime, 86400},        {"d", DTime, 86400},         {"sem", DTime, 604800},      {"an", DTime, 31557600},
    {"m/s", DSpeed, 1},         {"km/h", DSpeed, 1 / 3.6},   {"kmh", DSpeed, 1 / 3.6},    {"mph", DSpeed, 0.44704},
    {"kn", DSpeed, 1852.0 / 3600},
    {"m2", DArea, 1},           {"km2", DArea, 1e6},         {"cm2", DArea, 1e-4},        {"mm2", DArea, 1e-6},
    {"ha", DArea, 1e4},         {"a", DArea, 100},           {"ft2", DArea, 0.09290304},
    {"m3", DVolume, 1},         {"L", DVolume, 1e-3},        {"l", DVolume, 1e-3},        {"dL", DVolume, 1e-4},
    {"cL", DVolume, 1e-5},      {"mL", DVolume, 1e-6},       {"ml", DVolume, 1e-6},       {"cm3", DVolume, 1e-6},
    {"dm3", DVolume, 1e-3},     {"gal", DVolume, 0.003785411784},
    {"J", DEnergy, 1},          {"kJ", DEnergy, 1e3},        {"cal", DEnergy, 4.184},     {"kcal", DEnergy, 4184},
    {"Wh", DEnergy, 3600},      {"kWh", DEnergy, 3.6e6},     {"eV", DEnergy, 1.602176634e-19},
    {"Pa", DPressure, 1},       {"hPa", DPressure, 100},     {"kPa", DPressure, 1e3},     {"bar", DPressure, 1e5},
    {"atm", DPressure, 101325}, {"mmHg", DPressure, 133.322387415}, {"psi", DPressure, 6894.757293168},
    {"rad", DAngle, 1},         {"deg", DAngle, kPiD / 180}, {"grad", DAngle, kPiD / 200}, {"tr", DAngle, 2 * kPiD},
    {"o", DData, 1},            {"B", DData, 1},             {"bit", DData, 0.125},       {"ko", DData, 1e3},
    {"Mo", DData, 1e6},         {"Go", DData, 1e9},          {"To", DData, 1e12},         {"Kio", DData, 1024},
    {"Mio", DData, 1048576},    {"Gio", DData, 1073741824.0},
    {"C", DTemp, 0},            {"°C", DTemp, 0},            {"F", DTemp, 1},             {"°F", DTemp, 1},
    {"K", DTemp, 2},
};

const UnitInfo* findUnit(const char* s, int n) {
  for (const UnitInfo& u : kUnits) {
    int k = 0;
    while (k < n && u.name[k] == s[k]) k++;
    if (k == n && u.name[k] == 0) return &u;
  }
  return nullptr;
}

int slen(const char* s) {
  int n = 0;
  while (s[n]) n++;
  return n;
}

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n'; }

int utf8Length(uint8_t b) { return b < 0x80 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4; }

// Majuscule / minuscule : ASCII et lettres latines accentuées (U+00C0-U+00FE).
void changeCase(char* d, int n, bool upper) {
  for (int i = 0; i < n; i++) {
    uint8_t c = (uint8_t)d[i];
    if (upper && c >= 'a' && c <= 'z') d[i] = (char)(c - 32);
    else if (!upper && c >= 'A' && c <= 'Z') d[i] = (char)(c + 32);
    else if (c == 0xC3 && i + 1 < n) {
      uint8_t x = (uint8_t)d[i + 1];
      if (upper && x >= 0xA0 && x <= 0xBE && x != 0xB7) d[i + 1] = (char)(x - 0x20);
      else if (!upper && x >= 0x80 && x <= 0x9E && x != 0x97) d[i + 1] = (char)(x + 0x20);
      i++;
    }
  }
}

// Décimal : 7 chiffres significatifs bien arrondis (calcul en double), zéros
// finaux retirés, notation scientifique hors de [1e-4, 1e9[.
void putDouble(Writer& w, float f) {
  double v = f;
  if (dnan(v)) return w.put("nan");
  if (v < 0 || (v == 0 && 1.0f / f < 0)) {
    w.put('-');
    v = -v;
  }
  if (v == dinf()) return w.put("inf");
  if (v == 0) return w.put("0.0");
  int e10 = 0;
  double m = v;
  while (m >= 10) m /= 10, e10++;
  while (m < 1) m *= 10, e10--;
  // 7 chiffres (entier de 1000000 à 9999999) ; 6 si cette écriture plus
  // courte désigne le même décimal 32 bits, ou son voisin immédiat (évite
  // 0.9999999 pour log(e)).
  int64_t digits = (int64_t)(m * 1e6 + 0.5);
  if (digits >= 10000000) {
    digits /= 10;
    e10++;
  }
  int64_t six = (int64_t)(m * 1e5 + 0.5);
  {
    double back = (double)six / 1e5;
    for (int k = 0; k < (e10 < 0 ? -e10 : e10); k++) back = e10 < 0 ? back / 10 : back * 10;
    float b = (float)back, a = (float)v;
    uint32_t ub, ua;
    __builtin_memcpy(&ub, &b, 4);
    __builtin_memcpy(&ua, &a, 4);
    uint32_t gap = ub > ua ? ub - ua : ua - ub;
    if (gap <= 1) {
      digits = six * 10;
      if (digits >= 10000000) {
        digits /= 10;
        e10++;
      }
    }
  }
  char d[8];
  for (int i = 6; i >= 0; i--) {
    d[i] = (char)('0' + digits % 10);
    digits /= 10;
  }
  int last = 6;
  bool scientific = e10 >= 9 || e10 < -4;
  int point = scientific ? 0 : e10;  // chiffre après lequel vient la virgule
  while (last > 0 && last > point && d[last] == '0') last--;
  if (point < 0) {
    w.put("0.");
    for (int i = 0; i < -point - 1; i++) w.put('0');
    for (int i = 0; i <= last; i++) w.put(d[i]);
    return;
  }
  for (int i = 0; i <= point || i <= last; i++) {
    w.put(i <= 6 ? d[i] : '0');
    if (i == point) w.put('.');
  }
  if (point >= last) w.put('0');
  if (scientific) {
    w.put('e');
    w.put(e10 < 0 ? '-' : '+');
    int a = e10 < 0 ? -e10 : e10;
    w.put((char)('0' + a / 10));
    w.put((char)('0' + a % 10));
  }
}

}  // namespace

// --- Arithmétique de la console ---------------------------------------------------------

bool Vm::consoleArithmetic(uint8_t op, const Value& a, const Value& b, Value& out) {
  bool ints = isIntLike(a) && isIntLike(b);
  if (ints && op != OpDiv) {
    int64_t x = a.i, y = b.i;
    switch (op) {
      case OpAdd: out = intOrFloat(x + y); return true;
      case OpSub: out = intOrFloat(x - y); return true;
      case OpMul: out = intOrFloat(x * y); return true;
      case OpFloorDiv:
      case OpMod: {
        if (y == 0) return fail(op == OpMod ? "Division par zéro (modulo 0)." : "Division par zéro.");
        int64_t q = x / y, r = x % y;
        if (r != 0 && ((r < 0) != (y < 0))) {
          q--;
          r += y;
        }
        out = intOrFloat(op == OpMod ? r : q);
        return true;
      }
      case OpPow: {
        if (y < 0) {
          if (x == 0) return fail("Division par zéro (0 à une puissance négative).");
          bool ok;
          out = makeFloat(toF(consolePow((double)x, (double)y, ok)));
          return true;
        }
        // Entier tant que le résultat tient sur 32 bits.
        int64_t r = 1, base = x;
        bool big = false;
        for (int64_t e = y; e; e >>= 1) {
          if (e & 1) {
            r *= base;
            if (r > 2147483647ll || r < -2147483648ll) {
              big = true;
              break;
            }
          }
          if (e > 1) {
            base *= base;
            if (base > 2147483647ll || base < -2147483648ll) {
              big = true;
              break;
            }
          }
        }
        if (!big) {
          out = makeInt((int32_t)r);
        } else {
          bool ok;
          out = makeFloat(toF(consolePow((double)x, (double)y, ok)));
        }
        return true;
      }
      default: break;
    }
  }
  double fa = a.type == Type::Float ? (double)a.f : (double)a.i;
  double fb = b.type == Type::Float ? (double)b.f : (double)b.i;
  switch (op) {
    case OpAdd: out = makeFloat(toF(fa + fb)); return true;
    case OpSub: out = makeFloat(toF(fa - fb)); return true;
    case OpMul: out = makeFloat(toF(fa * fb)); return true;
    case OpDiv:
      if (fb == 0) return fail("Division par zéro.");
      out = makeFloat(toF(fa / fb));
      return true;
    case OpFloorDiv:
      if (fb == 0) return fail("Division par zéro.");
      out = makeFloat(toF(dfloor(fa / fb)));
      return true;
    case OpMod:
      if (fb == 0) return fail("Division par zéro (modulo 0).");
      out = makeFloat(toF(fa - fb * dfloor(fa / fb)));
      return true;
    default: {
      if (fa == 0 && fb < 0) return fail("Division par zéro (0 à une puissance négative).");
      bool ok;
      double r = consolePow(fa, fb, ok);
      if (!ok) return fail("Puissance non entière d'un nombre négatif.");
      out = makeFloat(toF(r));
      return true;
    }
  }
}

// --- Textes des valeurs ---------------------------------------------------------------

int Vm::format(const Value& v, char* out, int capacity, bool repr) {
  Writer w{out, capacity, 0};
  out[0] = 0;
  // Parcours itératif des listes imbriquées (profondeur 4 au plus).
  struct Level {
    uint32_t list;
    int index;
  };
  Level stack[4];
  int depth = 0;
  Value cur = v;
  bool quote = repr;
  for (;;) {
    // Écrit cur.
    if (cur.type == Type::List) {
      if (depth >= 4) {
        w.put("[...]");
      } else {
        w.put('[');
        stack[depth++] = Level{cur.ref, 0};
        cur.type = Type::Undefined;  // rien à écrire de plus pour l'instant
      }
    } else if (isString(cur)) {
      const char* d;
      int n;
      stringOf(cur, d, n);
      if (quote) {
        w.put('\'');
        for (int i = 0; i < n && !w.full(); i++) {
          char c = d[i];
          if (c == '\'' || c == '\\') {
            w.put('\\');
            w.put(c);
          } else if (c == '\n') {
            w.put("\\n");
          } else if (c == '\t') {
            w.put("\\t");
          } else {
            w.put(c);
          }
        }
        w.put('\'');
      } else {
        w.put(d, n);
      }
    } else if (cur.type != Type::Undefined) {
      switch (cur.type) {
        case Type::None: w.put("None"); break;
        case Type::Bool: w.put(cur.i ? "True" : "False"); break;
        case Type::Int: w.putInt(cur.i); break;
        case Type::Float: putDouble(w, cur.f); break;
        default: w.put("?"); break;
      }
    }
    quote = true;  // éléments des listes : textes entre guillemets
    // Élément suivant.
    bool next = false;
    while (depth > 0 && !w.full()) {
      Level& l = stack[depth - 1];
      int length = object(l.list)->length;
      if (l.index < length) {
        if (l.index > 0) w.put(", ");
        cur = items(l.list)[l.index++];
        next = true;
        break;
      }
      w.put(']');
      depth--;
    }
    if (!next || w.full()) break;
  }
  if (w.full()) {
    // Ne coupe pas un caractère UTF-8 ; marque la coupure.
    int n = w.length;
    if (n > 3) n -= 3;
    while (n > 0 && ((uint8_t)out[n] & 0xC0) == 0x80) n--;
    out[n++] = (char)0xE2;
    out[n++] = (char)0x80;
    out[n++] = (char)0xA6;
    out[n] = 0;
    w.length = n;
  }
  return w.length;
}

// --- Listes -----------------------------------------------------------------------------

bool Vm::consoleList(int length, Value& out) { return newList(length, length < 4 ? 4 : length, out); }

// Tri par insertion dichotomique (stable). Échoue si deux éléments ne se
// comparent pas.
bool Vm::sortItems(uint32_t listRef) {
  int n = object(listRef)->length;
  Value* v = items(listRef);
  uint32_t cost = 0;
  for (int i = 1; i < n; i++) {
    Value x = v[i];
    int lo = 0, hi = i;
    while (lo < hi) {
      int mid = (lo + hi) / 2;
      bool less;
      if (!compare(OpLt, x, v[mid], less)) return false;
      cost++;
      if (less) hi = mid;
      else lo = mid + 1;
    }
    for (int k = i; k > lo; k--) v[k] = v[k - 1];
    v[lo] = x;
    cost += (uint32_t)(i - lo) / 8;
  }
  if (cost > m_budget) return fail("Interrompu : trop long (boucle sans fin ?)");
  m_budget -= cost;
  return true;
}

// --- Fonctions ---------------------------------------------------------------------------

bool Vm::consoleBuiltin(uint8_t id, int argc) {
  if (id >= kConsoleFirst) {
    if (id >= kConsoleEnd) return fail("Plugin abîmé (fonction intégrée inconnue).");
    const Arity& ar = kArity[id - kConsoleFirst];
    if (argc < ar.min || argc > ar.max) return fail("Plugin abîmé (nombre d'arguments).");
  }
  Value* args = m_stack + m_sp - argc;
  Value out = makeNone();
  const char* name = consoleName(id);
  char text[256];

  // Arguments décimaux / entiers.
  auto num = [&](int k, double& d) {
    float f;
    if (!toFloat(args[k], f, name)) return false;
    d = args[k].type == Type::Float ? (double)args[k].f : (double)args[k].i;
    if (dnan(d)) d = 0;
    return true;
  };
  auto integer = [&](int k, int32_t& i) {
    if (!isIntLike(args[k])) {
      if (args[k].type == Type::Float && args[k].f == (float)(int32_t)args[k].f &&
          absf(args[k].f) < 2147483648.0f) {
        i = (int32_t)args[k].f;
        return true;
      }
      return failName(name, "() attend un nombre entier, pas un ", -1, typeName(args[k].type)) && false;
    }
    i = args[k].i;
    return true;
  };
  auto listArg = [&](int k) {
    if (args[k].type == Type::List) return true;
    char msgText[kErrorSize];
    Writer w{msgText, kErrorSize, 0};
    w.put(name);
    w.put("() attend une liste, pas un ");
    w.put(typeName(args[k].type));
    w.put(".");
    return fail(msgText);
  };
  auto strArg = [&](int k, const char*& d, int& n) {
    if (isString(args[k])) {
      stringOf(args[k], d, n);
      return true;
    }
    char msgText[kErrorSize];
    Writer w{msgText, kErrorSize, 0};
    w.put(id >= CUpper && id <= CReverse && k == 0 ? "." : "");
    w.put(name);
    w.put("() attend un texte, pas un ");
    w.put(typeName(args[k].type));
    w.put(".");
    return fail(msgText);
  };
  // Liste de nombres : somme, moyenne...
  auto numbers = [&](int k, double& sum, int& count, bool& allInts) {
    if (!listArg(k)) return false;
    count = object(args[k].ref)->length;
    const Value* v = items(args[k].ref);
    sum = 0;
    allInts = true;
    for (int i = 0; i < count; i++) {
      if (!isNumber(v[i])) {
        char msgText[kErrorSize];
        Writer w{msgText, kErrorSize, 0};
        w.put(name);
        w.put("() attend une liste de nombres (élément ");
        w.putInt(i);
        w.put(" : ");
        w.put(typeName(v[i].type));
        w.put(").");
        return fail(msgText);
      }
      allInts = allInts && isIntLike(v[i]);
      sum += v[i].type == Type::Float ? (double)v[i].f : (double)v[i].i;
    }
    return true;
  };
  auto newText = [&](const char* src, int n, Value& result) {
    char* dst;
    if (!newString(n, result, dst)) return false;
    __builtin_memcpy(dst, src, n);
    return true;
  };
  auto random01 = []() { return (double)(platform::random() >> 8) * (1.0 / 16777216.0); };

  switch (id) {
    // --- Sortie.
    case CPrint: {
      Writer w{text, (int)sizeof(text), 0};
      for (int i = 0; i < argc && !w.full(); i++) {
        if (i) w.put(' ');
        char part[256];
        int n = format(args[i], part, (int)sizeof(part), false);
        w.put(part, n);
      }
      if (m_console) m_console->write(text, w.length);
      break;
    }
    case CEcho:
      if (args[0].type != Type::None && args[0].type != Type::Undefined) {
        int n = format(args[0], text, (int)sizeof(text), true);
        if (m_console) m_console->write(text, n);
        m_globals[0] = args[0];
      }
      out = args[0];
      break;

    // --- Maths.
    case BSin:
    case BCos:
    case CTan: {
      double x;
      if (!num(0, x)) return false;
      if (dabs(x) > 1e9) return failName(name, "() : angle trop grand", -1, ".");
      double s = dsincos(x, false), c = dsincos(x, true);
      out = makeFloat(toF(id == BSin ? s : id == BCos ? c : s / c));
      break;
    }
    case CAsin:
    case CAcos:
    case CAtan: {
      double x;
      if (!num(0, x)) return false;
      if (id != CAtan && (x < -1 || x > 1)) return failName(name, "() : x doit être entre -1 et 1", -1, ".");
      double r = id == CAtan ? datan(x) : datan2(x, dsqrt(1 - x * x));
      if (id == CAcos) r = kPiD / 2 - r;
      out = makeFloat(toF(r));
      break;
    }
    case BAtan2: {
      double y, x;
      if (!num(0, y) || !num(1, x)) return false;
      out = makeFloat(toF(datan2(y, x)));
      break;
    }
    case CExp: {
      double x;
      if (!num(0, x)) return false;
      out = makeFloat(toF(dexp(x)));
      break;
    }
    case CLog:
    case CLog10: {
      double x;
      if (!num(0, x)) return false;
      if (x <= 0) return failName(name, "() d'un nombre négatif ou nul", -1, ".");
      double r = dlog(x);
      if (id == CLog10) r /= kLn10;
      if (argc == 2) {
        double b;
        if (!num(1, b)) return false;
        if (b <= 0 || b == 1) return fail("log(x, b) : la base doit être positive et différente de 1.");
        r /= dlog(b);
      }
      out = makeFloat(toF(r));
      break;
    }
    case CCeil: {
      if (isIntLike(args[0])) {
        out = makeInt(args[0].i);
        break;
      }
      double x;
      if (!num(0, x)) return false;
      double r = -dfloor(-x);
      if (!(r >= -2147483648.0 && r <= 2147483647.0)) return fail("Nombre trop grand pour un entier.");
      out = makeInt((int32_t)r);
      break;
    }
    case CDegrees:
    case CRadians: {
      double x;
      if (!num(0, x)) return false;
      out = makeFloat(toF(id == CDegrees ? x * 180 / kPiD : x * kPiD / 180));
      break;
    }
    case CHypot: {
      double x, y;
      if (!num(0, x) || !num(1, y)) return false;
      out = makeFloat(toF(dsqrt(x * x + y * y)));
      break;
    }
    case CPow:
      if (!consoleArithmetic(OpPow, args[0], args[1], out)) return false;
      break;
    case CRound2: {
      int32_t n;
      if (!integer(1, n)) return false;
      if (isIntLike(args[0]) && n >= 0) {
        out = makeInt(args[0].i);
        break;
      }
      double x;
      if (!num(0, x)) return false;
      if (n < -9) n = -9;
      if (n > 9) n = 9;
      double p = 1;
      for (int k = 0; k < (n < 0 ? -n : n); k++) p *= 10;
      double y = n >= 0 ? x * p : x / p;
      y = y < 0 ? -dfloor(-y + 0.5) : dfloor(y + 0.5);
      y = n >= 0 ? y / p : y * p;
      out = makeFloat(toF(y));
      break;
    }

    // --- Entiers.
    case CGcd:
    case CLcm: {
      int64_t acc = 0;
      bool first = true;
      for (int i = 0; i < argc; i++) {
        int32_t v;
        if (!integer(i, v)) return false;
        int64_t x = v < 0 ? -(int64_t)v : v;
        if (id == CGcd) {
          int64_t a = acc, b = x;
          while (b) {
            int64_t t = a % b;
            a = b;
            b = t;
          }
          acc = a;
        } else if (first) {
          acc = x;
        } else if (acc == 0 || x == 0) {
          acc = 0;
        } else {
          int64_t a = acc, b = x;
          while (b) {
            int64_t t = a % b;
            a = b;
            b = t;
          }
          double l = (double)(acc / a) * (double)x;
          if (l > 9e18) return fail("lcm() : résultat trop grand.");
          acc = (acc / a) * x;
        }
        first = false;
      }
      out = intOrFloat(acc);
      break;
    }
    case CIsPrime: {
      int32_t n;
      if (!integer(0, n)) return false;
      bool prime = n >= 2;
      if (n > 3) {
        if (n % 2 == 0 || n % 3 == 0) prime = false;
        for (int64_t d = 5; prime && d * d <= n; d += 6) {
          if (n % d == 0 || n % (d + 2) == 0) prime = false;
        }
      }
      out = makeBool(prime);
      break;
    }
    case CFactor: {
      int32_t n;
      if (!integer(0, n)) return false;
      if (n < 1) return fail("factor() attend un entier supérieur ou égal à 1.");
      int32_t f[32];
      int count = 0;
      int64_t m = n;
      for (int64_t d = 2; d * d <= m; d += d == 2 ? 1 : 2) {
        while (m % d == 0) {
          f[count++] = (int32_t)d;
          m /= d;
        }
      }
      if (m > 1) f[count++] = (int32_t)m;
      if (!consoleList(count, out)) return false;
      Value* v = items(out.ref);
      for (int i = 0; i < count; i++) v[i] = makeInt(f[i]);
      break;
    }
    case CDivisors: {
      int32_t n;
      if (!integer(0, n)) return false;
      if (n < 1) return fail("divisors() attend un entier supérieur ou égal à 1.");
      int small = 0, total = 0;
      int64_t d = 1;
      for (; d * d <= n; d++) {
        if (n % d == 0) {
          small++;
          total += d * d == n ? 1 : 2;
        }
      }
      if (total > kMaxListLength) return fail("Liste trop longue (1024 éléments au maximum).");
      if (!consoleList(total, out)) return false;
      Value* v = items(out.ref);
      int k = 0;
      for (int64_t e = 1; e * e <= n; e++) {
        if (n % e == 0) {
          v[k] = makeInt((int32_t)e);
          if (e * e != n) v[total - 1 - k] = makeInt((int32_t)(n / e));
          k++;
        }
      }
      (void)small;
      break;
    }
    case CFact: {
      int32_t n;
      if (!integer(0, n)) return false;
      if (n < 0) return fail("fact() d'un nombre négatif.");
      if (n > 34) return fail("fact() : n trop grand (34 au maximum).");
      double r = 1;
      for (int k = 2; k <= n; k++) r *= k;
      out = intOrFloatD(r);
      break;
    }
    case CComb:
    case CPerm: {
      int32_t n, k;
      if (!integer(0, n) || !integer(1, k)) return false;
      if (n < 0 || k < 0) return failName(name, "() attend des entiers positifs", -1, ".");
      if (k > n) {
        out = makeInt(0);
        break;
      }
      double r = 1;
      if (id == CComb) {
        int32_t m = k < n - k ? k : n - k;
        for (int32_t i = 1; i <= m && r < 1e39; i++) r = r * (double)(n - m + i) / i;
        r = dfloor(r + 0.5);
      } else {
        for (int32_t i = 0; i < k && r < 1e39; i++) r *= (double)(n - i);
      }
      if (r > 3.4e38) return failName(name, "() : résultat trop grand", -1, ".");
      out = intOrFloatD(r);
      break;
    }
    case CBin:
    case CHex:
    case COct: {
      int32_t n;
      if (!integer(0, n)) return false;
      uint32_t u = n < 0 ? 0u - (uint32_t)n : (uint32_t)n;
      int bits = id == CBin ? 1 : id == COct ? 3 : 4;
      char d[40];
      int k = 0;
      do {
        d[k++] = "0123456789abcdef"[u & ((1u << bits) - 1)];
        u >>= bits;
      } while (u);
      Writer w{text, (int)sizeof(text), 0};
      if (n < 0) w.put('-');
      w.put(id == CBin ? "0b" : id == COct ? "0o" : "0x");
      while (k) w.put(d[--k]);
      if (!newText(text, w.length, out)) return false;
      break;
    }
    case CIntBase: {
      const char* d;
      int n;
      if (!strArg(0, d, n)) return false;
      int32_t base;
      if (!integer(1, base)) return false;
      if (base < 2 || base > 36) return fail("int(texte, base) : la base va de 2 à 36.");
      int i = 0;
      while (i < n && isSpace(d[i])) i++;
      bool neg = i < n && d[i] == '-';
      if (i < n && (d[i] == '-' || d[i] == '+')) i++;
      if (i + 1 < n && d[i] == '0') {
        char p = (char)(d[i + 1] | 0x20);
        if ((p == 'x' && base == 16) || (p == 'b' && base == 2) || (p == 'o' && base == 8)) i += 2;
      }
      int64_t v = 0;
      int digits = 0;
      for (; i < n && !isSpace(d[i]); i++) {
        char c = d[i];
        if (c == '_') continue;
        int k = c >= '0' && c <= '9' ? c - '0' : (c | 0x20) >= 'a' && (c | 0x20) <= 'z' ? (c | 0x20) - 'a' + 10 : 99;
        if (k >= base) {
          digits = 0;
          break;
        }
        v = v * base + k;
        digits++;
        if (v > 2147483648ll) return fail("int() : nombre trop grand pour un entier.");
      }
      while (i < n && isSpace(d[i])) i++;
      if (!digits || i != n) return fail("int() : ce texte n'est pas un nombre dans cette base.");
      if (neg) v = -v;
      if (v > 2147483647ll) return fail("int() : nombre trop grand pour un entier.");
      out = makeInt((int32_t)v);
      break;
    }

    // --- Hasard.
    case CRandint: {
      int32_t a, b;
      if (!integer(0, a) || !integer(1, b)) return false;
      if (a > b) return fail("randint(a, b) : a doit être inférieur ou égal à b.");
      uint32_t span = (uint32_t)b - (uint32_t)a + 1;
      uint32_t r = platform::random();
      out = makeInt((int32_t)((uint32_t)a + (span ? r % span : r)));
      break;
    }
    case CUniform: {
      double a, b;
      if (!num(0, a) || !num(1, b)) return false;
      out = makeFloat(toF(a + (b - a) * random01()));
      break;
    }
    case CChoice: {
      if (isString(args[0])) {
        const char* d;
        int n;
        stringOf(args[0], d, n);
        if (n == 0) return fail("choice() d'un texte vide.");
        int i = (int)(platform::random() % (uint32_t)n);
        while (i > 0 && ((uint8_t)d[i] & 0xC0) == 0x80) i--;
        int len = utf8Length((uint8_t)d[i]);
        if (i + len > n) len = n - i;
        char c[4];
        __builtin_memcpy(c, d + i, len);
        if (!newText(c, len, out)) return false;
        break;
      }
      if (!listArg(0)) return false;
      int n = object(args[0].ref)->length;
      if (n == 0) return fail("choice() d'une liste vide.");
      out = items(args[0].ref)[platform::random() % (uint32_t)n];
      break;
    }
    case CShuffle: {
      if (!listArg(0)) return false;
      int n = object(args[0].ref)->length;
      Value* v = items(args[0].ref);
      for (int i = n - 1; i > 0; i--) {
        int j = (int)(platform::random() % (uint32_t)(i + 1));
        Value t = v[i];
        v[i] = v[j];
        v[j] = t;
      }
      break;
    }

    // --- Listes et statistiques.
    case CSum: {
      double sum;
      int count;
      bool ints;
      if (!numbers(0, sum, count, ints)) return false;
      if (ints) {
        int64_t s = 0;
        const Value* v = items(args[0].ref);
        for (int i = 0; i < count; i++) s += v[i].i;
        out = intOrFloat(s);
      } else {
        out = makeFloat(toF(sum));
      }
      break;
    }
    case CMean:
    case CVariance:
    case CStdev: {
      double sum;
      int count;
      bool ints;
      if (!numbers(0, sum, count, ints)) return false;
      if (count == 0) return failName(name, "() d'une liste vide", -1, ".");
      double mean = sum / count;
      if (id == CMean) {
        out = makeFloat(toF(mean));
        break;
      }
      const Value* v = items(args[0].ref);
      double var = 0;
      for (int i = 0; i < count; i++) {
        double x = (v[i].type == Type::Float ? (double)v[i].f : (double)v[i].i) - mean;
        var += x * x;
      }
      var /= count;
      out = makeFloat(toF(id == CVariance ? var : dsqrt(var)));
      break;
    }
    case CMedian:
    case CSorted:
    case CReversed:
    case CList: {
      if (id == CList && isString(args[0])) {
        // Liste des caractères (UTF-8 entiers).
        const char* d;
        int n;
        stringOf(args[0], d, n);
        int count = 0;
        for (int i = 0; i < n; i += utf8Length((uint8_t)d[i])) count++;
        if (count > kMaxListLength) return fail("Liste trop longue (1024 éléments au maximum).");
        Value list;
        if (!consoleList(count, list)) return false;
        if (!push(list)) return false;
        int at = 0;
        for (int k = 0; k < count; k++) {
          stringOf(args[0], d, n);
          int len = utf8Length((uint8_t)d[at]);
          if (at + len > n) len = n - at;
          char c[4];
          __builtin_memcpy(c, d + at, len);
          Value s;
          if (!newText(c, len, s)) return false;
          items(m_stack[m_sp - 1].ref)[k] = s;
          at += len;
        }
        out = m_stack[--m_sp];
        break;
      }
      if (id == CMedian) {
        double sum;
        int count;
        bool ints;
        if (!numbers(0, sum, count, ints)) return false;
        if (count == 0) return fail("median() d'une liste vide.");
      } else if (!listArg(0)) {
        return false;
      }
      int n = object(args[0].ref)->length;
      if (!consoleList(n, out)) return false;
      const Value* src = items(args[0].ref);
      Value* dst = items(out.ref);
      for (int i = 0; i < n; i++) dst[i] = id == CReversed ? src[n - 1 - i] : src[i];
      if (id == CSorted || id == CMedian) {
        if (!push(out)) return false;
        bool ok = sortItems(m_stack[m_sp - 1].ref);
        out = m_stack[--m_sp];
        if (!ok) return false;
      }
      if (id == CMedian) {
        const Value* v = items(out.ref);
        if (n % 2) {
          out = v[n / 2];
        } else {
          double a = v[n / 2 - 1].type == Type::Float ? v[n / 2 - 1].f : v[n / 2 - 1].i;
          double b = v[n / 2].type == Type::Float ? v[n / 2].f : v[n / 2].i;
          out = makeFloat(toF((a + b) / 2));
        }
      }
      break;
    }
    case CRange: {
      int32_t a = 0, b, step = 1;
      if (argc == 1) {
        if (!integer(0, b)) return false;
      } else {
        if (!integer(0, a) || !integer(1, b)) return false;
        if (argc == 3 && !integer(2, step)) return false;
      }
      if (step == 0) return fail("range() : le pas ne peut pas être 0.");
      int64_t count = step > 0 ? ((int64_t)b - a + step - 1) / step : ((int64_t)a - b - step - 1) / -step;
      if (count < 0) count = 0;
      if (count > kMaxListLength) return fail("Liste trop longue (1024 éléments au maximum).");
      if (!consoleList((int)count, out)) return false;
      Value* v = items(out.ref);
      for (int i = 0; i < (int)count; i++) v[i] = makeInt((int32_t)(a + (int64_t)i * step));
      break;
    }
    case CSort:
    case CReverse: {
      if (!listArg(0)) return false;
      if (id == CSort) {
        if (!sortItems(args[0].ref)) return false;
      } else {
        int n = object(args[0].ref)->length;
        Value* v = items(args[0].ref);
        for (int i = 0; i < n / 2; i++) {
          Value t = v[i];
          v[i] = v[n - 1 - i];
          v[n - 1 - i] = t;
        }
      }
      break;
    }
    case CInsert: {
      if (!listArg(0)) return false;
      int32_t i;
      if (!integer(1, i)) return false;
      int slot = (int)(args - m_stack);
      if (!growList(slot)) return false;
      Object* list = object(args[0].ref);
      int n = list->length;
      if (i < 0) i += n;
      if (i < 0) i = 0;
      if (i > n) i = n;
      Value* v = items(args[0].ref);
      for (int k = n; k > i; k--) v[k] = v[k - 1];
      v[i] = args[2];
      list->length++;
      break;
    }
    case CRemove:
    case CCount:
    case CIndex:
    case CContains: {
      const Value& container = id == CContains ? args[1] : args[0];
      const Value& x = id == CContains ? args[0] : args[1];
      if (container.type == Type::List) {
        int n = object(container.ref)->length;
        Value* v = items(container.ref);
        int found = -1, count = 0;
        for (int i = 0; i < n; i++) {
          if (equal(v[i], x)) {
            if (found < 0) found = i;
            count++;
          }
        }
        if (id == CCount) out = makeInt(count);
        else if (id == CContains) out = makeBool(found >= 0);
        else if (found < 0) return failName(id == CIndex ? ".index()" : ".remove()", " : valeur absente de la liste", -1, ".");
        else if (id == CIndex) out = makeInt(found);
        else {
          for (int k = found; k < n - 1; k++) v[k] = v[k + 1];
          v[n - 1] = makeNone();
          object(container.ref)->length--;
        }
        break;
      }
      if (isString(container) && id != CRemove) {
        if (!isString(x)) {
          return fail(id == CContains ? "« in » sur un texte : cherchez un texte (ex. 'a' in t)."
                                      : "Dans un texte, on cherche un texte.");
        }
        const char *h, *nd;
        int hn, nn;
        stringOf(container, h, hn);
        stringOf(x, nd, nn);
        int found = -1, count = 0;
        for (int i = 0; i + nn <= hn;) {
          bool match = true;
          for (int k = 0; k < nn && match; k++) match = h[i + k] == nd[k];
          if (match) {
            if (found < 0) found = i;
            count++;
            if (nn == 0) {
              i++;
              continue;
            }
            i += nn;
          } else {
            i++;
          }
        }
        if (id == CCount) out = makeInt(nn == 0 ? hn + 1 : count);
        else if (id == CContains) out = makeBool(found >= 0);
        else if (found < 0) return fail(".index() : texte absent.");
        else out = makeInt(found);
        break;
      }
      if (id == CContains) return fail("« in » attend une liste ou un texte à droite.");
      return failName(".", name, -1, "() s'utilise sur une liste ou un texte.");
    }
    case CSlice: {
      const Value& c = args[0];
      int n;
      if (c.type == Type::List) {
        n = object(c.ref)->length;
      } else if (isString(c)) {
        const char* d;
        stringOf(c, d, n);
      } else {
        return failName("Une tranche s'utilise sur une liste ou un texte, pas sur un ", typeName(c.type), -1, ".");
      }
      int32_t a = 0, b = n;
      if (args[1].type != Type::None && !integer(1, a)) return false;
      if (args[2].type != Type::None && !integer(2, b)) return false;
      if (a < 0) a += n;
      if (b < 0) b += n;
      a = a < 0 ? 0 : a > n ? n : a;
      b = b < a ? a : b > n ? n : b;
      if (c.type == Type::List) {
        if (!consoleList(b - a, out)) return false;
        const Value* src = items(args[0].ref);
        Value* dst = items(out.ref);
        for (int i = a; i < b; i++) dst[i - a] = src[i];
      } else {
        char* dst;
        if (!newString(b - a, out, dst)) return false;
        const char* d;
        stringOf(args[0], d, n);
        __builtin_memcpy(dst, d + a, b - a);
      }
      break;
    }

    // --- Textes.
    case CUpper:
    case CLower:
    case CStrip: {
      const char* d;
      int n;
      if (!strArg(0, d, n)) return false;
      int a = 0, b = n;
      if (id == CStrip) {
        while (a < b && isSpace(d[a])) a++;
        while (b > a && isSpace(d[b - 1])) b--;
      }
      char* dst;
      if (!newString(b - a, out, dst)) return false;
      stringOf(args[0], d, n);
      __builtin_memcpy(dst, d + a, b - a);
      if (id != CStrip) changeCase(dst, b - a, id == CUpper);
      break;
    }
    case CStartsWith:
    case CEndsWith:
    case CFind: {
      const char *d, *p;
      int n, pn;
      if (!strArg(0, d, n) || !strArg(1, p, pn)) return false;
      if (id == CFind) {
        int found = -1;
        for (int i = 0; i + pn <= n && found < 0; i++) {
          bool match = true;
          for (int k = 0; k < pn && match; k++) match = d[i + k] == p[k];
          if (match) found = i;
        }
        out = makeInt(found);
        break;
      }
      bool ok = pn <= n;
      int base = id == CStartsWith ? 0 : n - pn;
      for (int k = 0; k < pn && ok; k++) ok = d[base + k] == p[k];
      out = makeBool(ok);
      break;
    }
    case COrd: {
      const char* d;
      int n;
      if (!strArg(0, d, n)) return false;
      if (n == 0) return fail("ord() d'un texte vide.");
      uint8_t b = (uint8_t)d[0];
      int len = utf8Length(b);
      uint32_t cp = len == 1 ? b : b & (0xFF >> (len + 1));
      for (int k = 1; k < len && k < n; k++) cp = (cp << 6) | ((uint8_t)d[k] & 0x3F);
      out = makeInt((int32_t)cp);
      break;
    }
    case CChr: {
      int32_t cp;
      if (!integer(0, cp)) return false;
      if (cp < 0 || cp > 0x10FFFF) return fail("chr() : code de 0 à 1114111.");
      char c[4];
      int n;
      if (cp < 0x80) {
        c[0] = (char)cp;
        n = 1;
      } else if (cp < 0x800) {
        c[0] = (char)(0xC0 | (cp >> 6));
        c[1] = (char)(0x80 | (cp & 0x3F));
        n = 2;
      } else if (cp < 0x10000) {
        c[0] = (char)(0xE0 | (cp >> 12));
        c[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        c[2] = (char)(0x80 | (cp & 0x3F));
        n = 3;
      } else {
        c[0] = (char)(0xF0 | (cp >> 18));
        c[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        c[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        c[3] = (char)(0x80 | (cp & 0x3F));
        n = 4;
      }
      if (!newText(c, n, out)) return false;
      break;
    }
    case CSplit: {
      const char *d, *sep = nullptr;
      int n, sn = 0;
      if (!strArg(0, d, n)) return false;
      if (argc == 2) {
        if (!strArg(1, sep, sn)) return false;
        if (sn == 0) return fail(".split() : séparateur vide.");
      }
      // Morceaux [début, fin) : compte, puis création.
      auto nextPart = [&](int& at, int& start, int& end) {
        stringOf(args[0], d, n);
        if (argc == 2) stringOf(args[1], sep, sn);
        if (argc == 1) {
          while (at < n && isSpace(d[at])) at++;
          if (at >= n) return false;
          start = at;
          while (at < n && !isSpace(d[at])) at++;
          end = at;
          return true;
        }
        if (at > n) return false;
        start = at;
        int i = at;
        for (; i + sn <= n; i++) {
          bool match = true;
          for (int k = 0; k < sn && match; k++) match = d[i + k] == sep[k];
          if (match) break;
        }
        if (i + sn > n) i = n;
        end = i;
        at = i + sn;
        if (i == n) at = n + 1;
        return true;
      };
      int count = 0, at = 0, s, e;
      while (nextPart(at, s, e)) count++;
      if (count > kMaxListLength) return fail("Liste trop longue (1024 éléments au maximum).");
      Value list;
      if (!consoleList(count, list)) return false;
      if (!push(list)) return false;
      at = 0;
      for (int k = 0; k < count && nextPart(at, s, e); k++) {
        char* dst;
        Value part;
        if (!newString(e - s, part, dst)) return false;
        stringOf(args[0], d, n);
        __builtin_memcpy(dst, d + s, e - s);
        items(m_stack[m_sp - 1].ref)[k] = part;
      }
      out = m_stack[--m_sp];
      break;
    }
    case CJoin: {
      const char* sep;
      int sn;
      if (!strArg(0, sep, sn)) return false;
      if (!listArg(1)) return false;
      int count = object(args[1].ref)->length;
      int64_t total = 0;
      const Value* v = items(args[1].ref);
      for (int i = 0; i < count; i++) {
        const char* d;
        int n;
        if (!isString(v[i])) return fail(".join() : la liste ne doit contenir que des textes.");
        stringOf(v[i], d, n);
        total += n + (i ? sn : 0);
      }
      if (total > 4000) return fail("Texte trop long (4000 octets au maximum).");
      char* dst;
      if (!newString((int)total, out, dst)) return false;
      v = items(args[1].ref);
      stringOf(args[0], sep, sn);
      int at = 0;
      for (int i = 0; i < count; i++) {
        const char* d;
        int n;
        stringOf(v[i], d, n);
        if (i) {
          __builtin_memcpy(dst + at, sep, sn);
          at += sn;
        }
        __builtin_memcpy(dst + at, d, n);
        at += n;
      }
      break;
    }
    case CReplace: {
      const char *d, *a, *b;
      int n, an, bn;
      if (!strArg(0, d, n) || !strArg(1, a, an) || !strArg(2, b, bn)) return false;
      if (an == 0) return fail(".replace() : le texte cherché est vide.");
      int count = 0;
      for (int i = 0; i + an <= n;) {
        bool match = true;
        for (int k = 0; k < an && match; k++) match = d[i + k] == a[k];
        if (match) {
          count++;
          i += an;
        } else {
          i++;
        }
      }
      int64_t total = n + (int64_t)count * (bn - an);
      if (total > 4000) return fail("Texte trop long (4000 octets au maximum).");
      char* dst;
      if (!newString((int)total, out, dst)) return false;
      stringOf(args[0], d, n);
      stringOf(args[1], a, an);
      stringOf(args[2], b, bn);
      int o = 0;
      for (int i = 0; i < n;) {
        bool match = i + an <= n;
        for (int k = 0; k < an && match; k++) match = d[i + k] == a[k];
        if (match) {
          __builtin_memcpy(dst + o, b, bn);
          o += bn;
          i += an;
        } else {
          dst[o++] = d[i++];
        }
      }
      break;
    }

    // --- Conversions.
    case BStr: {
      if (isString(args[0])) {
        out = args[0];
        break;
      }
      int n = format(args[0], text, (int)sizeof(text), false);
      if (!newText(text, n, out)) return false;
      break;
    }
    case BFloat: {
      if (isNumber(args[0])) {
        out = makeFloat(numberOf(args[0]));
        break;
      }
      const char* d;
      int n;
      if (!isString(args[0])) return failName("float() attend un nombre ou un texte, pas un ", typeName(args[0].type), -1, ".");
      stringOf(args[0], d, n);
      int i = 0;
      while (i < n && isSpace(d[i])) i++;
      bool neg = i < n && d[i] == '-';
      if (i < n && (d[i] == '-' || d[i] == '+')) i++;
      double v = 0, scale = 1;
      int digits = 0, exp10 = 0;
      bool dot = false;
      for (; i < n; i++) {
        if (d[i] >= '0' && d[i] <= '9') {
          if (dot) scale /= 10;
          v = v * (dot ? 1 : 10) + (d[i] - '0') * (dot ? scale : 1);
          digits++;
        } else if (d[i] == '.' && !dot) {
          dot = true;
        } else {
          break;
        }
      }
      if (digits && i < n && (d[i] == 'e' || d[i] == 'E')) {
        i++;
        bool eneg = i < n && d[i] == '-';
        if (i < n && (d[i] == '-' || d[i] == '+')) i++;
        int ed = 0;
        for (; i < n && d[i] >= '0' && d[i] <= '9'; i++, ed++) exp10 = exp10 < 1000 ? exp10 * 10 + (d[i] - '0') : exp10;
        if (!ed) digits = 0;
        if (eneg) exp10 = -exp10;
      }
      while (i < n && isSpace(d[i])) i++;
      if (!digits || i != n) return fail("float() : ce texte n'est pas un nombre.");
      bool ok;
      v *= consolePow(10, exp10, ok);
      out = makeFloat(toF(neg ? -v : v));
      break;
    }
    case CBool: out = makeBool(truthy(args[0])); break;
    case CType: {
      const char* t = args[0].type == Type::None    ? "NoneType"
                      : args[0].type == Type::Bool  ? "bool"
                      : args[0].type == Type::Int   ? "int"
                      : args[0].type == Type::Float ? "float"
                      : args[0].type == Type::List  ? "list"
                                                    : "str";
      int n = 0;
      while (t[n]) n++;
      if (!newText(t, n, out)) return false;
      break;
    }
    case CConvert: {
      double x;
      if (!num(0, x)) return false;
      const char *a, *b;
      int an, bn;
      if (!isString(args[1]) || !isString(args[2])) return fail("convert(x, \"km\", \"mi\") : unités entre guillemets.");
      stringOf(args[1], a, an);
      stringOf(args[2], b, bn);
      const UnitInfo* ua = findUnit(a, an);
      const UnitInfo* ub = findUnit(b, bn);
      if (!ua || !ub) {
        Writer w{text, (int)sizeof(text), 0};
        w.put("convert() : unité « ");
        if (!ua) w.put(a, an);
        else w.put(b, bn);
        w.put(" » inconnue (voir help(convert)).");
        return fail(text);
      }
      if (ua->dim != ub->dim) {
        Writer w{text, (int)sizeof(text), 0};
        w.put("convert() : ");
        w.put(a, an);
        w.put(" est ");
        w.put(kDims[ua->dim]);
        w.put(", ");
        w.put(b, bn);
        w.put(" est ");
        w.put(kDims[ub->dim]);
        w.put(".");
        return fail(text);
      }
      double r;
      if (ua->dim == DTemp) {
        double k = ua->factor == 0 ? x + 273.15 : ua->factor == 1 ? (x - 32) * 5 / 9 + 273.15 : x;
        r = ub->factor == 0 ? k - 273.15 : ub->factor == 1 ? (k - 273.15) * 9 / 5 + 32 : k;
      } else {
        r = x * ua->factor / ub->factor;
      }
      out = makeFloat(toF(r));
      break;
    }
    case CC2F:
    case CF2C: {
      double x;
      if (!num(0, x)) return false;
      out = makeFloat(toF(id == CC2F ? x * 9 / 5 + 32 : (x - 32) * 5 / 9));
      break;
    }
    case CTime: out = makeFloat(toF((double)platform::millis() / 1000.0)); break;
    case CHelp: {
      if (!m_console) break;
      if (argc == 0) {
        m_console->write("help(nom) : aide sur un outil. Outils :", 39);
        for (int c = 1; c < helpCategoryCount() - 1; c++) {
          Writer w{text, (int)sizeof(text), 0};
          w.put(helpCategory(c));
          w.put(" :");
          for (int i = 0; i < helpCount(); i++) {
            const HelpEntry& e = helpEntry(i);
            if (e.category != c) continue;
            w.put(' ');
            w.put(e.name);
          }
          m_console->write(text, w.length);
        }
        m_console->write("Boîte à outils : catalogue complet.", 36);
        break;
      }
      const char* d = nullptr;
      int n = 0;
      if (isString(args[0])) stringOf(args[0], d, n);
      const HelpEntry* e = d ? findHelp(d, n) : nullptr;
      Writer w{text, (int)sizeof(text), 0};
      if (!e) {
        w.put("Pas d'aide pour « ");
        if (d) w.put(d, n);
        else w.put(typeName(args[0].type));
        w.put(" ». Tapez help() pour la liste.");
        m_console->write(text, w.length);
        break;
      }
      m_console->write(e->syntax, slen(e->syntax));
      m_console->write(e->text, slen(e->text));
      break;
    }
    default: return fail("Plugin abîmé (fonction intégrée inconnue).");
  }
  if (m_failed) return false;
  m_sp -= argc;
  m_stack[m_sp++] = out;
  return true;
}

}  // namespace lw::script
