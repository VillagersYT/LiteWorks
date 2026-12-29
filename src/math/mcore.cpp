#include "math/mcore.h"

#include <string.h>

namespace lw::math {

const char* g_error = nullptr;
const char kErrBig[] = "Nombres trop grands pour un calcul exact";
const char kErrDivZero[] = "Division par zéro";

void fail(const char* message) {
  if (!g_error) g_error = message;
}

// ---------------------------------------------------------------- entiers

int64_t gcd64(int64_t a, int64_t b) {
  uint64_t x = a < 0 ? (uint64_t)0 - (uint64_t)a : (uint64_t)a;
  uint64_t y = b < 0 ? (uint64_t)0 - (uint64_t)b : (uint64_t)b;
  while (y) {
    uint64_t t = x % y;
    x = y;
    y = t;
  }
  return (int64_t)x;
}

int64_t mul64(int64_t a, int64_t b) {
  int64_t r;
  if (__builtin_mul_overflow(a, b, &r) || r == INT64_MIN) {
    fail(kErrBig);
    return 0;
  }
  return r;
}

int64_t add64(int64_t a, int64_t b) {
  int64_t r;
  if (__builtin_add_overflow(a, b, &r) || r == INT64_MIN) {
    fail(kErrBig);
    return 0;
  }
  return r;
}

int64_t lcm64(int64_t a, int64_t b) {
  if (a == 0 || b == 0) return 0;
  int64_t g = gcd64(a, b);
  int64_t r = mul64(a / g, b);
  return r < 0 ? -r : r;
}

int64_t isqrt64(int64_t v) {
  if (v <= 0) return 0;
  int64_t x = (int64_t)dsqrt((double)v);
  while (x > 0 && (x > 3037000499LL || x * x > v)) x--;
  while (x < 3037000499LL && (x + 1) * (x + 1) <= v) x++;
  return x;
}

double dsqrt(double x) {
  if (x <= 0) return 0;
  // Estimation grossière puis Newton.
  double g = x;
  int e = 0;
  while (g > 4) {
    g *= 0.25;
    e++;
  }
  while (g < 0.25) {
    g *= 4;
    e--;
  }
  double r = (g + 1) * 0.5;
  for (int i = 0; i < 8; i++) r = 0.5 * (r + g / r);
  while (e > 0) {
    r *= 2;
    e--;
  }
  while (e < 0) {
    r *= 0.5;
    e++;
  }
  for (int i = 0; i < 2; i++) r = 0.5 * (r + x / r);
  return r;
}

// ---------------------------------------------------------------- rationnels

Rat makeRat(int64_t n, int64_t d) {
  if (g_error) return {0, 1};
  if (d == 0) {
    fail(kErrDivZero);
    return {0, 1};
  }
  if (n == INT64_MIN || d == INT64_MIN) {
    fail(kErrBig);
    return {0, 1};
  }
  if (d < 0) {
    n = -n;
    d = -d;
  }
  int64_t g = gcd64(n, d);
  if (g > 1) {
    n /= g;
    d /= g;
  }
  return {n, d};
}

Rat radd(Rat a, Rat b) {
  if (g_error) return {0, 1};
  int64_t g = gcd64(a.d, b.d);
  int64_t n = add64(mul64(a.n, b.d / g), mul64(b.n, a.d / g));
  int64_t d = mul64(a.d / g, b.d);
  if (g_error) return {0, 1};
  return makeRat(n, d);
}

Rat rsub(Rat a, Rat b) { return radd(a, rneg(b)); }

Rat rmul(Rat a, Rat b) {
  if (g_error) return {0, 1};
  if (a.n == 0 || b.n == 0) return {0, 1};
  int64_t g1 = gcd64(a.n, b.d), g2 = gcd64(b.n, a.d);
  int64_t n = mul64(a.n / g1, b.n / g2);
  int64_t d = mul64(a.d / g2, b.d / g1);
  if (g_error) return {0, 1};
  return makeRat(n, d);
}

Rat rdiv(Rat a, Rat b) {
  if (g_error) return {0, 1};
  if (b.n == 0) {
    fail(kErrDivZero);
    return {0, 1};
  }
  Rat inv = b.n < 0 ? Rat{-b.d, -b.n} : Rat{b.d, b.n};
  return rmul(a, inv);
}

Rat rpow(Rat a, int k) {
  Rat r = R(1);
  for (int i = 0; i < k && !g_error; i++) r = rmul(r, a);
  return r;
}

int rcmp(Rat a, Rat b) {
  int64_t x, y;
  if (!__builtin_mul_overflow(a.n, b.d, &x) && !__builtin_mul_overflow(b.n, a.d, &y))
    return x < y ? -1 : (x > y ? 1 : 0);
  double u = rdouble(a), v = rdouble(b);
  return u < v ? -1 : (u > v ? 1 : 0);
}

double rdouble(Rat a) { return (double)a.n / (double)a.d; }

bool rsquare(Rat a, Rat* root) {
  if (a.n < 0) return false;
  int64_t p = isqrt64(a.n), q = isqrt64(a.d);
  if (p * p != a.n || q * q != a.d) return false;
  *root = {p, q};
  return true;
}

// ---------------------------------------------------------------- texte

Str& Str::c(char ch) {
  if (n < cap - 1) {
    b[n++] = ch;
    b[n] = 0;
  } else {
    over = true;
  }
  return *this;
}

Str& Str::s(const char* t) {
  while (*t) c(*t++);
  return *this;
}

Str& Str::i(int64_t v) {
  char tmp[24];
  int k = 0;
  uint64_t u = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
  do {
    tmp[k++] = (char)('0' + u % 10);
    u /= 10;
  } while (u);
  if (v < 0) c('-');
  while (k) c(tmp[--k]);
  return *this;
}

bool Str::eq(const char* t) const { return strcmp(b, t) == 0; }

bool Str::endsWith(const char* t) const {
  int l = (int)strlen(t);
  return l <= n && strcmp(b + n - l, t) == 0;
}

void putRat(Str& s, Rat r) {
  s.i(r.n);
  if (r.d != 1) s.c('/').i(r.d);
}

void putRatP(Str& s, Rat r) {
  bool p = r.n < 0 || r.d != 1;
  if (p) s.c('(');
  putRat(s, r);
  if (p) s.c(')');
}

void putRatNeg(Str& s, Rat r) {
  if (r.n < 0) s.c('(');
  putRat(s, r);
  if (r.n < 0) s.c(')');
}

void putSup(Str& s, int e) {
  if (e == 2)
    s.s("²");
  else if (e == 3)
    s.s("³");
  else
    s.c('^').i(e);
}

static int decimalPlaces(Rat r) {
  int64_t d = r.d;
  int a = 0, b = 0;
  while (d % 2 == 0) {
    d /= 2;
    a++;
  }
  while (d % 5 == 0) {
    d /= 5;
    b++;
  }
  if (d != 1) return -1;
  return a > b ? a : b;
}

bool isDecimalExact(Rat r, int maxDec) {
  int k = decimalPlaces(r);
  return k >= 0 && k <= maxDec;
}

static void putFixed(Str& s, bool negative, uint64_t intPart, uint64_t frac, int digits, bool strip) {
  char f[24];
  for (int i = digits - 1; i >= 0; i--) {
    f[i] = (char)('0' + frac % 10);
    frac /= 10;
  }
  int len = digits;
  if (strip)
    while (len > 0 && f[len - 1] == '0') len--;
  if (negative && (intPart || len)) s.c('-');
  s.i((int64_t)intPart);
  if (len) {
    s.c(',');
    for (int i = 0; i < len; i++) s.c(f[i]);
  }
}

bool putDecimal(Str& s, Rat r, int maxDec, int approxDec) {
  uint64_t an = r.n < 0 ? (uint64_t)0 - (uint64_t)r.n : (uint64_t)r.n;
  uint64_t d = (uint64_t)r.d;
  uint64_t ip = an / d, rem = an % d;
  int k = decimalPlaces(r);
  if (k >= 0 && k <= maxDec && k <= 17) {
    // rem / d = rem * (10^k / d) / 10^k, sans dépassement : 10^k / d entier.
    uint64_t p10 = 1;
    for (int i = 0; i < k; i++) p10 *= 10;
    uint64_t m = p10 / d, frac;
    if (!__builtin_mul_overflow(rem, m, &frac)) {
      putFixed(s, r.n < 0, ip, frac, k, false);
      return true;
    }
  }
  uint64_t p10 = 1;
  for (int i = 0; i < approxDec; i++) p10 *= 10;
  uint64_t frac = (uint64_t)((double)rem / (double)d * (double)p10 + 0.5);
  if (frac >= p10) {
    frac -= p10;
    ip++;
  }
  putFixed(s, r.n < 0, ip, frac, approxDec, true);
  return false;
}

// Chiffre en exposant : « ⁰ », « ¹ », « ² », « ³ », « ⁴ »…
static void putExpDigit(Str& s, int d) {
  static const char* const kSup[] = {"⁰", "¹", "²", "³", "⁴", "⁵", "⁶", "⁷", "⁸", "⁹"};
  s.s(kSup[d]);
}

void putDouble(Str& s, double v, int decimals) {
  if (v != v) {
    s.c('?');
    return;
  }
  bool neg = v < 0;
  if (neg) v = -v;
  // Infini (ou trop grand pour un double fini).
  if (v > 0 && v / 10 == v) {
    s.s(neg ? "-∞" : "∞");
    return;
  }
  if (v != 0 && (v >= 1e9 || v < 1e-4)) {
    // Notation scientifique : m×10ⁿ, avec `decimals` chiffres après la virgule.
    int e = 0;
    while (v >= 10) {
      v /= 10;
      e++;
    }
    while (v < 1) {
      v *= 10;
      e--;
    }
    uint64_t p10 = 1;
    for (int i = 0; i < decimals; i++) p10 *= 10;
    double scaled = v * (double)p10 + 0.5;
    uint64_t ip = (uint64_t)scaled / p10;
    uint64_t frac = (uint64_t)scaled % p10;
    if (ip >= 10) {
      ip /= 10;
      ++e;
    }
    putFixed(s, neg, ip, frac, decimals, true);
    s.s("×10");
    if (e < 0) s.s("⁻");
    int ae = e < 0 ? -e : e;
    char d[4];
    int n = 0;
    do {
      d[n++] = (char)(ae % 10);
      ae /= 10;
    } while (ae && n < 4);
    while (n) putExpDigit(s, d[--n]);
    return;
  }
  uint64_t p10 = 1;
  for (int i = 0; i < decimals; i++) p10 *= 10;
  uint64_t ip = (uint64_t)v;
  uint64_t frac = (uint64_t)((v - (double)ip) * (double)p10 + 0.5);
  if (frac >= p10) {
    frac -= p10;
    ip++;
  }
  putFixed(s, neg, ip, frac, decimals, true);
}

void putVal(Str& s, Rat r) {
  if (r.d != 1 && isDecimalExact(r, 6))
    putDecimal(s, r, 6, 4);
  else
    putRat(s, r);
}

void putValP(Str& s, Rat r) {
  bool frac = r.d != 1 && !isDecimalExact(r, 6);
  bool p = r.n < 0 || frac;
  if (p) s.c('(');
  putVal(s, r);
  if (p) s.c(')');
}

// ---------------------------------------------------------------- sortie

static Report* s_report = nullptr;
static constexpr int kReserve = 5;  // lignes gardées pour le résultat

void beginReport(Report* r) {
  s_report = r;
  r->clear();
}

Report* report() { return s_report; }

const char* lastText() {
  if (!s_report || s_report->count == 0) return "";
  return s_report->items[s_report->count - 1].text;
}

bool emit(Kind kind, const char* text) {
  Report* r = s_report;
  if (!r) return false;
  // Texte replié à la taille d'une ligne (coupé sur un caractère entier).
  char cut[Report::kTextSize];
  int len = (int)strlen(text);
  if (len < Report::kTextSize) {
    memcpy(cut, text, (size_t)len + 1);
  } else {
    int k = Report::kTextSize - 4;
    while (k > 0 && ((unsigned char)text[k] & 0xC0) == 0x80) k--;
    memcpy(cut, text, (size_t)k);
    memcpy(cut + k, "...", 4);
  }
  bool table = kind == Kind::SignTable || kind == Kind::VarTable;
  if (r->count > 0 && !table) {
    Report::Item& prev = r->items[r->count - 1];
    if (strcmp(prev.text, cut) == 0) {
      if (prev.kind == kind) return true;
      if (kind == Kind::Result && prev.kind == Kind::Step) {
        prev.kind = Kind::Result;
        return true;
      }
    }
  }
  bool important = kind != Kind::Step && kind != Kind::Note && kind != Kind::Title;
  int limit = important ? Report::kMaxItems : Report::kMaxItems - kReserve;
  if (r->count >= limit) {
    r->truncated = true;
    return false;
  }
  Report::Item& it = r->items[r->count++];
  it.kind = kind;
  it.table = 0;
  memcpy(it.text, cut, sizeof cut);
  return true;
}

bool emit(Kind kind, const Str& s) { return emit(kind, s.b); }

}  // namespace lw::math
