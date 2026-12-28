// Phase 4 : valeurs exactes a + b√d, saisie numérique, trigonométrie en double.
#include "math/p4_common.h"

#include "math/algebra.h"

namespace lw::math::p4 {

// ---------------------------------------------------------------- doubles

double dabs(double x) { return x < 0 ? -x : x; }

double dround(double x) {
  if (!(x > -9e15 && x < 9e15)) return x;
  return (double)(int64_t)(x + (x >= 0 ? 0.5 : -0.5));
}

double dsin(double x) {
  if (!(x > -1e9 && x < 1e9)) return 0;
  double k = dround(x / (2 * kPiD));
  x -= k * 2 * kPiD;
  if (x > kPiD / 2) x = kPiD - x;
  if (x < -kPiD / 2) x = -kPiD - x;
  double x2 = x * x, term = x, sum = x;
  for (int i = 1; i <= 9; i++) {
    term *= -x2 / (double)((2 * i) * (2 * i + 1));
    sum += term;
  }
  return sum;
}

double dcos(double x) { return dsin(x + kPiD / 2); }

double datan(double x) {
  if (x != x) return 0;
  if (x < 0) return -datan(-x);
  if (x > 1) return kPiD / 2 - datan(1 / x);
  // atan x = 2 atan(x / (1 + √(1 + x²))), deux fois : |x| ≤ 0,2.
  int doubling = 0;
  for (int i = 0; i < 2; i++) {
    x = x / (1 + dsqrt(1 + x * x));
    doubling++;
  }
  double x2 = x * x, term = x, sum = x;
  for (int i = 1; i <= 12; i++) {
    term *= -x2;
    sum += term / (double)(2 * i + 1);
  }
  return sum * (double)(1 << doubling);
}

double datan2(double y, double x) {
  if (x > 0) return datan(y / x);
  if (x < 0) return y >= 0 ? datan(y / x) + kPiD : datan(y / x) - kPiD;
  if (y > 0) return kPiD / 2;
  if (y < 0) return -kPiD / 2;
  return 0;
}

double dacos(double x) {
  if (x > 1) x = 1;
  if (x < -1) x = -1;
  return datan2(dsqrt(1 - x * x), x);
}

double dasin(double x) {
  if (x > 1) x = 1;
  if (x < -1) x = -1;
  return datan2(x, dsqrt(1 - x * x));
}

// ---------------------------------------------------------------- valeurs exactes

Ex exRat(Rat r) { return {r, R(0), 1, rdouble(r), true}; }

Ex exApprox(double v) { return {R(0), R(0), 1, v, false}; }

static Ex norm(Ex x) {
  if (!x.ok) return x;
  if (x.b.n == 0) x.d = 1;
  if (x.d == 1 && x.b.n != 0) {
    x.a = radd(x.a, x.b);
    x.b = R(0);
  }
  return x;
}

// Termine un calcul exact : en cas de dépassement, valeur approchée seule.
static Ex settle(Ex r, Attempt& at, double v) {
  if (at.end()) return exApprox(v);
  r.v = v;
  return norm(r);
}

Ex exAdd(const Ex& x, const Ex& y) {
  double v = x.v + y.v;
  if (!x.ok || !y.ok) return exApprox(v);
  if (x.b.n != 0 && y.b.n != 0 && x.d != y.d) return exApprox(v);
  Attempt at;
  at.begin();
  Ex r = {radd(x.a, y.a), radd(x.b, y.b), x.b.n != 0 ? x.d : y.d, v, true};
  return settle(r, at, v);
}

Ex exNeg(const Ex& x) {
  Ex r = x;
  r.a = rneg(x.a);
  r.b = rneg(x.b);
  r.v = -x.v;
  return r;
}

Ex exSub(const Ex& x, const Ex& y) { return exAdd(x, exNeg(y)); }

Ex exMul(const Ex& x, const Ex& y) {
  double v = x.v * y.v;
  if (!x.ok || !y.ok) return exApprox(v);
  Attempt at;
  at.begin();
  Ex r = {R(0), R(0), 1, v, true};
  if (x.b.n == 0) {
    r = {rmul(x.a, y.a), rmul(x.a, y.b), y.d, v, true};
  } else if (y.b.n == 0) {
    r = {rmul(x.a, y.a), rmul(x.b, y.a), x.d, v, true};
  } else if (x.d == y.d) {
    r = {radd(rmul(x.a, y.a), rmul(rmul(x.b, y.b), R(x.d))), radd(rmul(x.a, y.b), rmul(x.b, y.a)), x.d, v, true};
  } else if (x.a.n == 0 && y.a.n == 0) {
    Rat coef;
    int64_t rest;
    sqrtSimplify(R(mul64(x.d, y.d)), &coef, &rest);
    Rat k = rmul(rmul(x.b, y.b), coef);
    if (rest == 1)
      r = {k, R(0), 1, v, true};
    else
      r = {R(0), k, rest, v, true};
  } else {
    at.end();
    return exApprox(v);
  }
  return settle(r, at, v);
}

bool exIsZero(const Ex& x) {
  if (!x.ok) return dabs(x.v) < 1e-12;
  return x.a.n == 0 && x.b.n == 0;
}

Ex exDiv(const Ex& x, const Ex& y) {
  if (exIsZero(y)) {
    fail(kErrDivZero);
    return exApprox(0);
  }
  double v = x.v / y.v;
  if (!x.ok || !y.ok) return exApprox(v);
  Attempt at;
  at.begin();
  Ex inv;
  if (y.b.n == 0) {
    inv = {rdiv(R(1), y.a), R(0), 1, 0, true};
  } else {
    Rat den = rsub(rmul(y.a, y.a), rmul(rmul(y.b, y.b), R(y.d)));
    if (den.n == 0) {
      at.end();
      return exApprox(v);
    }
    inv = {rdiv(y.a, den), rneg(rdiv(y.b, den)), y.d, 0, true};
  }
  if (at.end()) return exApprox(v);
  inv.v = 1 / y.v;
  Ex r = exMul(x, inv);
  r.v = v;
  return r;
}

Ex exSqrt(const Ex& x) {
  double v = x.v > 0 ? dsqrt(x.v) : 0;
  if (!exIsRat(x) || x.a.n < 0) return exApprox(v);
  Attempt at;
  at.begin();
  Rat coef;
  int64_t rest;
  sqrtSimplify(x.a, &coef, &rest);
  Ex r = rest == 1 ? Ex{coef, R(0), 1, v, true} : Ex{R(0), coef, rest, v, true};
  return settle(r, at, v);
}

bool exEq(const Ex& x, const Ex& y) {
  if (x.ok && y.ok) return req(x.a, y.a) && req(x.b, y.b) && (x.b.n == 0 || x.d == y.d);
  double m = dabs(x.v) > dabs(y.v) ? dabs(x.v) : dabs(y.v);
  return dabs(x.v - y.v) <= 1e-9 * (m > 1 ? m : 1);
}

int exSign(const Ex& x) {
  if (exIsZero(x)) return 0;
  return x.v > 0 ? 1 : -1;
}

// ---------------------------------------------------------------- écriture

static bool needsApprox(const Ex& x) {
  if (!x.ok) return true;
  if (x.b.n != 0) return true;
  return x.a.d != 1 && !isDecimalExact(x.a, 6);
}

static bool s_fractions = false;
void setFractions(bool on) { s_fractions = on; }

void putEx(Str& s, const Ex& x) {
  if (!x.ok) {
    putD(s, x.v, 3);
    return;
  }
  if (x.b.n == 0) {
    if (s_fractions)
      putRat(s, x.a);
    else
      putVal(s, x.a);
    return;
  }
  Root r = {x.a, x.b, x.d, x.v};
  putRoot(s, r);
}

void putExP(Str& s, const Ex& x) {
  bool p = exSign(x) < 0 || (x.ok && x.b.n != 0 && x.a.n != 0) ||
           (x.ok && x.b.n == 0 && x.a.d != 1 && (s_fractions || !isDecimalExact(x.a, 6)));
  if (p) s.c('(');
  putEx(s, x);
  if (p) s.c(')');
}

void putEq(Str& s, const Ex& x, int decimals) {
  if (x.ok) {
    s.s(" = ");
    putEx(s, x);
  }
  if (needsApprox(x)) {
    s.s(" ≈ ");
    putD(s, x.v, decimals);
  }
}

void putEqDeg(Str& s, const Ex& x, int decimals) {
  if (x.ok) {
    s.s(" = ");
    putEx(s, x);
    s.s("°");
  }
  if (needsApprox(x)) {
    s.s(" ≈ ");
    putD(s, x.v, decimals);
    s.s("°");
  }
}

void putD(Str& s, double v, int decimals) {
  if (v != v) {
    s.c('?');
    return;
  }
  putDouble(s, v, decimals);
}

void putPi(Str& s, Rat r) {
  if (r.n == 0) {
    s.c('0');
    return;
  }
  if (r.n < 0) s.c('-');
  int64_t n = r.n < 0 ? -r.n : r.n;
  if (n != 1) s.i(n);
  s.s("π");
  if (r.d != 1) s.c('/').i(r.d);
}

void putLin(Str& s, Rat c, const char* var, bool first) {
  if (c.n == 0) return;
  if (first) {
    if (c.n < 0) s.c('-');
  } else {
    s.s(c.n < 0 ? " - " : " + ");
  }
  int64_t n = c.n < 0 ? -c.n : c.n;
  if (n != 1) s.i(n);
  s.s(var);
  if (c.d != 1) s.c('/').i(c.d);
}

void putConst(Str& s, Rat c, bool first) {
  if (first) {
    putRat(s, c);
    return;
  }
  if (c.n == 0) return;
  s.s(c.n < 0 ? " - " : " + ");
  putRat(s, rabs(c));
}

// ---------------------------------------------------------------- trigonométrie exacte

int64_t floorRat(Rat r) {
  int64_t q = r.n / r.d;
  if (r.n % r.d != 0 && r.n < 0) q--;
  return q;
}

int64_t ceilRat(Rat r) {
  int64_t q = r.n / r.d;
  if (r.n % r.d != 0 && r.n > 0) q++;
  return q;
}

Rat principal(Rat r, int64_t* k) {
  // k = ⌈(r - 1)/2⌉ : r - 2k dans ]-1 ; 1].
  int64_t kk = ceilRat(rdiv(rsub(r, R(1)), R(2)));
  if (k) *k = kk;
  return rsub(r, R(mul64(2, kk)));
}

// Codes : 0 → 0, 1 → 1/2, 2 → √3/2, 3 → 1, 4 → √2/2 (signe = celui du code).
static Ex fromCode(int code) {
  int c = code < 0 ? -code : code;
  Ex r;
  switch (c) {
    case 1: r = exRat(makeRat(1, 2)); break;
    case 2: r = {R(0), makeRat(1, 2), 3, 0.8660254037844386, true}; break;
    case 3: r = exInt(1); break;
    case 4: r = {R(0), makeRat(1, 2), 2, 0.7071067811865476, true}; break;
    default: r = exInt(0); break;
  }
  return code < 0 ? exNeg(r) : r;
}

static const int8_t kCos6[12] = {3, 2, 1, 0, -1, -2, -3, -2, -1, 0, 1, 2};

bool trigExact(char f, Rat r, Ex& out, bool* undefined) {
  if (undefined) *undefined = false;
  Attempt at;
  at.begin();
  // q = r mod 2, dans [0 ; 2[.
  Rat q = rsub(r, R(mul64(2, floorRat(rdiv(r, R(2))))));
  Rat q6 = rmul(q, R(6)), q4 = rmul(q, R(4));
  if (at.end()) return false;
  int c, s;
  if (q6.d == 1) {
    int k = (int)(q6.n % 12);
    c = kCos6[k];
    s = kCos6[(15 - k) % 12];
  } else if (q4.d == 1) {
    int k = (int)(q4.n % 8);
    c = (k == 1 || k == 7) ? 4 : -4;
    s = (k == 1 || k == 3) ? 4 : -4;
  } else {
    return false;
  }
  if (f == 'c') {
    out = fromCode(c);
  } else if (f == 's') {
    out = fromCode(s);
  } else {
    if (c == 0) {
      if (undefined) *undefined = true;
      out = exApprox(0);
      return true;
    }
    out = exDiv(fromCode(s), fromCode(c));
  }
  return true;
}

// ---------------------------------------------------------------- saisie

int splitList(const char* s, Slice* out, int max) {
  int count = 0;
  const char* p = s ? s : "";
  while (true) {
    const char* start = p;
    while (*p && *p != ';') p++;
    const char* end = p;
    while (start < end && *start == ' ') start++;
    while (end > start && end[-1] == ' ') end--;
    if (end - start == 1 && *start == '?') end = start;
    if (count >= max) {
      fail("Trop de valeurs séparées par « ; »");
      return count;
    }
    out[count++] = {start, (int)(end - start)};
    if (!*p) break;
    p++;
  }
  return count;
}

bool sliceEmpty(Slice s) {
  for (int i = 0; i < s.n; i++)
    if (s.p[i] != ' ') return false;
  return true;
}

bool sliceHas(Slice s, char c) {
  for (int i = 0; i < s.n; i++)
    if (s.p[i] == c) return true;
  return false;
}

namespace {

const char kErrSyntax[] = "Saisie non comprise";
const char kErrLetter[] = "Lettre inconnue (accepté : pi, x, sin, cos, tan, √)";
const char kErrNonLinear[] = "Expression non prise en charge (inconnue au plus au 1er degré)";

Val vConst(Ex m, int pi) {
  Val v;
  v.m = m;
  v.pi = pi;
  v.l = exInt(0);
  v.lin = 0;
  v.deg = v.rad = v.trig = false;
  return v;
}

void flags(Val& r, const Val& a, const Val& b) {
  r.deg = a.deg || b.deg;
  r.rad = a.rad || b.rad;
  r.trig = a.trig || b.trig;
}

void vAdd(Val& r, const Val& a, const Val& b, bool minus) {
  Val out = vConst(exInt(0), 0);
  Ex bm = minus ? exNeg(b.m) : b.m;
  if (exIsZero(a.m) && a.m.ok) {
    out.m = bm;
    out.pi = b.pi;
  } else if (exIsZero(b.m) && b.m.ok) {
    out.m = a.m;
    out.pi = a.pi;
  } else if (a.pi == b.pi) {
    out.m = exAdd(a.m, bm);
    out.pi = a.pi;
  } else {
    out.m = exApprox(a.m.v + bm.v);
  }
  if (a.lin && b.lin && a.lin != b.lin) fail(kErrNonLinear);
  out.lin = a.lin ? a.lin : b.lin;
  out.l = exAdd(a.l, minus ? exNeg(b.l) : b.l);
  flags(out, a, b);
  r = out;
}

void vMul(Val& r, const Val& a, const Val& b) {
  if (a.lin && b.lin) fail(kErrNonLinear);
  Val out = vConst(exMul(a.m, b.m), a.pi + b.pi);
  if (out.pi < -3 || out.pi > 3) out.m.ok = false;
  if ((a.lin && b.pi != 0 && !exIsZero(b.m)) || (b.lin && a.pi != 0 && !exIsZero(a.m)))
    fail("π devant l'inconnue : non pris en charge");
  out.lin = a.lin ? a.lin : b.lin;
  out.l = a.lin ? exMul(a.l, b.m) : (b.lin ? exMul(b.l, a.m) : exInt(0));
  flags(out, a, b);
  r = out;
}

void vDiv(Val& r, const Val& a, const Val& b) {
  if (b.lin) {
    fail("Division par une expression contenant l'inconnue");
    return;
  }
  if (exIsZero(b.m)) {
    fail(kErrDivZero);
    return;
  }
  Val out = vConst(exDiv(a.m, b.m), a.pi - b.pi);
  if (out.pi < -3 || out.pi > 3) out.m.ok = false;
  if (a.lin && b.pi != 0) fail("π devant l'inconnue : non pris en charge");
  out.lin = a.lin;
  out.l = a.lin ? exDiv(a.l, b.m) : exInt(0);
  flags(out, a, b);
  r = out;
}

struct Nest {
  int& d;
  explicit Nest(int& x) : d(x) { ++d; }
  ~Nest() { --d; }
};

constexpr int kMaxNest = 12;  // ~1 Ko de pile par niveau de parenthèses sur ARM

struct Parser {
  int nest;
  const char* p;
  const char* end;
  unsigned flags;
  TrigAtom* atom;
  int depth;
  bool inArg;

  void spaces() {
    while (p < end && *p == ' ') p++;
  }
  bool at(const char* w) const {
    const char* q = p;
    for (; *w; w++, q++)
      if (q >= end || *q != *w) return false;
    return true;
  }
  bool eat(const char* w) {
    if (!at(w)) return false;
    while (*w++) p++;
    return true;
  }
  bool startsAtom() const {
    if (p >= end) return false;
    unsigned char c = (unsigned char)*p;
    return (c >= '0' && c <= '9') || c == '.' || c == '(' || (c >= 'a' && c <= 'z') || c == (unsigned char)kSqrt ||
           c == 0xCF;  // π
  }

  bool number(Val& out) {
    int64_t mant = 0, den = 1;
    bool dot = false, digit = false;
    while (p < end && ((*p >= '0' && *p <= '9') || *p == '.')) {
      if (*p == '.') {
        if (dot) {
          fail(kErrSyntax);
          return false;
        }
        dot = true;
      } else {
        digit = true;
        if (mant > 99999999999999LL) {
          fail(kErrBig);
          return false;
        }
        mant = mant * 10 + (*p - '0');
        if (dot) den *= 10;
      }
      p++;
    }
    if (!digit) {
      fail(kErrSyntax);
      return false;
    }
    out = vConst(exRat(makeRat(mant, den)), 0);
    return true;
  }

  bool trigCall(char f, Val& out) {
    // « f( » déjà lu.
    bool saved = inArg;
    inArg = true;
    Val arg;
    if (!sum(arg)) return false;
    inArg = saved;
    spaces();
    if (!eat(")")) {
      fail("Parenthèse fermante manquante");
      return false;
    }
    if (arg.lin) {
      if (!(flags & kAllowTrig) || inArg || !atom || atom->f) {
        fail("Un seul cos, sin ou tan de x est accepté");
        return false;
      }
      bool bOk = exIsZero(arg.m) || (arg.m.ok && arg.pi == 1 && exIsRat(arg.m));
      if (!exIsRat(arg.l) || !bOk) {
        fail("Argument attendu : ax + b, b multiple de π (ex. 2x + pi/3)");
        return false;
      }
      atom->f = f;
      atom->a = arg.l.a;
      atom->b = exIsZero(arg.m) ? R(0) : arg.m.a;
      out = vConst(exInt(0), 0);
      out.lin = 'T';
      out.l = exInt(1);
      out.deg = arg.deg;
      return true;
    }
    Ex val;
    bool undefined = false;
    bool exact = false;
    if (arg.m.ok && exIsRat(arg.m) && (arg.pi == 1 || arg.m.a.n == 0)) exact = trigExact(f, arg.m.a, val, &undefined);
    if (undefined) {
      fail("tan n'est pas définie pour cet angle");
      return false;
    }
    if (!exact) {
      double x = arg.m.v;
      double c = dcos(x), s = dsin(x);
      if (f == 't' && dabs(c) < 1e-12) {
        fail("tan n'est pas définie pour cet angle");
        return false;
      }
      val = exApprox(f == 'c' ? c : (f == 's' ? s : s / c));
    }
    out = vConst(val, 0);
    out.trig = true;
    out.deg = arg.deg;
    return true;
  }

  bool atomv(Val& out) {
    Nest guard(nest);
    if (nest > kMaxNest) {
      fail("Expression trop imbriquée");
      return false;
    }
    spaces();
    if (p >= end) {
      fail("Expression incomplète");
      return false;
    }
    char c = *p;
    if ((c >= '0' && c <= '9') || c == '.') return number(out);
    if (c == '(') {
      p++;
      if (!sum(out)) return false;
      spaces();
      if (!eat(")")) {
        fail("Parenthèse fermante manquante");
        return false;
      }
      return true;
    }
    if (c == kSqrt || at("sqrt")) {
      if (c == kSqrt)
        p++;
      else
        p += 4;
      spaces();
      Val arg;
      if (!power(arg, false)) return false;
      if (arg.lin) {
        fail("√ de l'inconnue : non pris en charge");
        return false;
      }
      if (arg.m.v < -1e-12) {
        fail("Racine carrée d'un nombre négatif");
        return false;
      }
      Ex m = arg.pi == 0 ? exSqrt(arg.m) : exApprox(dsqrt(arg.m.v));
      out = vConst(m, 0);
      out.deg = arg.deg;
      out.trig = arg.trig;
      return true;
    }
    if (at("π") || at("pi")) {
      p += at("pi") ? 2 : (int)sizeof("π") - 1;
      Ex m = exInt(1);
      m.v = kPiD;
      out = vConst(m, 1);
      return true;
    }
    if (eat("cos(")) return trigCall('c', out);
    if (eat("sin(")) return trigCall('s', out);
    if (eat("tan(")) return trigCall('t', out);
    if (c == 'x') {
      if (!(flags & kAllowX) && !((flags & kAllowTrig) && inArg)) {
        fail("x n'est pas attendu ici");
        return false;
      }
      p++;
      out = vConst(exInt(0), 0);
      out.lin = 'x';
      out.l = exInt(1);
      return true;
    }
    if (c >= 'a' && c <= 'z') {
      fail(kErrLetter);
      return false;
    }
    fail(kErrSyntax);
    return false;
  }

  // Atome, suffixes (° rad) et puissance (si allowPow).
  bool power(Val& out, bool allowPow = true) {
    if (!atomv(out)) return false;
    while (true) {
      spaces();
      if (eat("°")) {
        Ex k = exRat(makeRat(1, 180));
        k.v = kPiD / 180;
        Val f = vConst(k, 1);
        vMul(out, out, f);
        out.deg = true;
      } else if (eat("rad")) {
        out.rad = true;
      } else {
        break;
      }
    }
    if (!allowPow || !at("^")) return !failed();
    p++;
    Val e;
    if (!unary(e)) return false;
    if (e.lin || !exIsRat(e.m) || e.pi != 0) {
      fail("Exposant : nombre entier attendu");
      return false;
    }
    Rat k = e.m.a;
    if (req(k, makeRat(1, 2))) {
      if (out.lin || out.pi != 0 || out.m.v < 0) {
        fail("Exposant 1/2 : nombre positif attendu");
        return false;
      }
      out.m = exSqrt(out.m);
      return true;
    }
    if (k.d != 1 || k.n > 12 || k.n < -12) {
      fail("Exposant : entier entre -12 et 12 attendu");
      return false;
    }
    if (out.lin && k.n != 1) {
      fail(kErrNonLinear);
      return false;
    }
    if (k.n == 1) return true;
    if (exIsZero(out.m) && k.n <= 0) {
      fail(k.n == 0 ? "0^0 n'est pas défini" : kErrDivZero);
      return false;
    }
    Val base = out, r = vConst(exInt(1), 0);
    int64_t n = k.n < 0 ? -k.n : k.n;
    for (int64_t i = 0; i < n; i++) vMul(r, r, base);
    if (k.n < 0) vDiv(r, vConst(exInt(1), 0), r);
    out = r;
    return !failed();
  }

  bool unary(Val& out) {
    Nest guard(nest);
    if (nest > kMaxNest) {
      fail("Expression trop imbriquée");
      return false;
    }
    spaces();
    if (eat("-")) {
      if (!unary(out)) return false;
      vMul(out, out, vConst(exInt(-1), 0));
      return true;
    }
    if (eat("+")) return unary(out);
    return power(out);
  }

  bool term(Val& out) {
    if (!unary(out)) return false;
    while (true) {
      spaces();
      Val rhs;
      if (eat("*")) {
        if (!unary(rhs)) return false;
        vMul(out, out, rhs);
      } else if (eat("/")) {
        if (!unary(rhs)) return false;
        vDiv(out, out, rhs);
      } else if (startsAtom()) {
        if (!power(rhs)) return false;
        vMul(out, out, rhs);
      } else {
        return !failed();
      }
      if (failed()) return false;
    }
  }

  bool sum(Val& out) {
    if (++depth > 5) {
      fail("Trop de parenthèses imbriquées");
      return false;
    }
    if (!term(out)) return false;
    while (true) {
      spaces();
      bool minus;
      if (eat("+"))
        minus = false;
      else if (eat("-"))
        minus = true;
      else
        break;
      Val rhs;
      if (!term(rhs)) return false;
      vAdd(out, out, rhs, minus);
      if (failed()) return false;
    }
    depth--;
    return true;
  }
};

}  // namespace

bool parseVal(Slice s, Val& out, unsigned fl, TrigAtom* atom) {
  if (atom) atom->f = 0;
  out = vConst(exInt(0), 0);
  if (sliceEmpty(s)) {
    fail("Valeur manquante");
    return false;
  }
  Parser ps = {0, s.p, s.p + s.n, fl, atom, 0, false};
  if (!ps.sum(out)) return false;
  ps.spaces();
  if (ps.p != ps.end) {
    fail(*ps.p == ')' ? "Parenthèse ouvrante manquante" : kErrSyntax);
    return false;
  }
  return !failed();
}

bool parseNumber(Slice s, Ex& out, const char* what) {
  Val v;
  if (!parseVal(s, v, 0, nullptr)) return false;
  if (v.deg) {
    fail(what);
    return false;
  }
  out = v.m;
  if (v.pi != 0 && out.ok) out.ok = false;  // π dans une longueur : valeur approchée
  return true;
}

bool parseRational(Slice s, Rat& out, const char* what) {
  Val v;
  if (!parseVal(s, v, 0, nullptr)) return false;
  if (v.deg || v.pi != 0 || !exIsRat(v.m)) {
    fail(what);
    return false;
  }
  out = v.m.a;
  return true;
}

}  // namespace lw::math::p4
