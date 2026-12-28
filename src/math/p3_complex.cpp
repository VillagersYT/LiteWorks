// Phase 3 : nombres complexes (forme algébrique pas à pas, conjugué, module,
// argument, formes trigonométrique et exponentielle, Moivre, équations du
// 1er degré et du 2nd degré à coefficients réels, racines n-ièmes).
#include "math/p3_common.h"

namespace lw::math::p3 {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kOnceI2 = 1u << 28, kOnceConj = 1u << 29;

ComplexWork& W() { return g_work.c; }
int s_top = 0, s_depth = 0;
char s_var = 0;
bool s_steps = true;

// ---------------------------------------------------------------- polynômes
void zclear(ZP& z) {
  z.deg = -1;
  for (C& c : z.c) c = CR(R(0));
}

void zfix(ZP& z) {
  z.deg = -1;
  for (int k = 0; k < 3; k++)
    if (!czero(z.c[k])) z.deg = k;
}

int zalloc() {
  if (s_top >= ComplexWork::kPool) {
    fail("Expression trop longue");
    return -1;
  }
  zclear(W().pool[s_top]);
  return s_top++;
}

ZP& Z(int k) { return W().pool[k]; }
bool zconst(const ZP& z) { return z.deg <= 0; }
C zval(const ZP& z) { return z.c[0]; }

void zmulInto(ZP& d, const ZP& b) {
  if (d.deg < 0 || b.deg < 0) {
    zclear(d);
    return;
  }
  if (d.deg + b.deg > 2) {
    fail("Degré trop élevé : second degré au plus (ou z^n = a)");
    return;
  }
  ZP r;
  zclear(r);
  for (int i = 0; i <= d.deg; i++)
    for (int j = 0; j <= b.deg; j++) r.c[i + j] = cadd(r.c[i + j], cmul(d.c[i], b.c[j]));
  zfix(r);
  d = r;
}

// ---------------------------------------------------------------- écriture
// Terme d'une somme : « + 3i », « - i² », « (1/2)i ».
void addTerm(Str& s, Rat v, const char* suf, bool& first) {
  if (v.n == 0) return;
  bool neg = v.n < 0;
  if (first)
    s.s(neg ? "-" : "");
  else
    s.s(neg ? " - " : " + ");
  first = false;
  Rat a = rabs(v);
  if (suf[0] && rone(a)) {
    s.s(suf);
    return;
  }
  bool p = suf[0] && a.d != 1;
  if (p) s.c('(');
  putRat(s, a);
  if (p) s.c(')');
  s.s(suf);
}

bool ratParts(C z) { return krat(z.re) && krat(z.im); }

// (a+bi)(c+di) développé : ac + adi + bci + bdi².
void putExpansion(Str& s, C x, C y) {
  bool first = true;
  addTerm(s, rmul(x.re.p, y.re.p), "", first);
  addTerm(s, rmul(x.re.p, y.im.p), "i", first);
  addTerm(s, rmul(x.im.p, y.re.p), "i", first);
  addTerm(s, rmul(x.im.p, y.im.p), "i²", first);
  if (first) s.c('0');
}

void putSqr(Str& s, K v) {
  bool p = !krat(v) || kneedsParen(v);
  if (p) s.c('(');
  putK(s, v);
  if (p) s.c(')');
  s.s("²");
}

// Produit de deux complexes non réels.
void stepMul(C a, C b, C r) {
  if (!s_steps || creal(a) || creal(b)) return;
  Line l;
  putCP(l, a);
  putCP(l, b);
  l.s(" = ");
  if (ratParts(a) && ratParts(b)) {
    putExpansion(l, a, b);
    l.s(" = ");
    emitOnce(Kind::Note, "On développe, avec i² = -1.", kOnceI2);
  }
  putC(l, r);
  emit(Kind::Step, l);
}

// Quotient : multiplication par le conjugué du dénominateur.
void stepDiv(C a, C b, C r) {
  if (!s_steps || creal(b)) return;
  emitOnce(Kind::Note, "On multiplie par le conjugué du dénominateur.", kOnceConj);
  C cb = cconj(b);
  Line l;
  bool one = creal(a) && krat(a.re) && rone(a.re.p);
  putCP(l, a);
  l.c('/');
  putCP(l, b);
  l.s(" = ");
  if (!one) putCP(l, a);
  putCP(l, cb);
  l.s("/(");
  putCP(l, b);
  putCP(l, cb);
  l.c(')');
  emit(Kind::Step, l);
  Line m;
  m.s("= ");
  if (ratParts(a) && ratParts(b)) {
    m.c('(');
    putExpansion(m, a, cb);
    m.s(")/(");
    putSqr(m, b.re);
    m.s(" + ");
    putSqr(m, b.im);
    m.s(") = ");
  }
  putC(m, r);
  emit(Kind::Step, m);
}

// Puissance d'un complexe non réel.
void stepPow(C base, int n, C r) {
  if (!s_steps || creal(base) || n < 2) return;
  Line l;
  bool isI = kzero(base.re) && krat(base.im) && rone(base.im.p);
  if (isI) {
    if (n >= 4) {
      l.s("i^").i(n).s(" = (i^4)^").i(n / 4);
      if (n % 4) {
        l.s(" × ");
        if (n % 4 == 1)
          l.c('i');
        else
          l.c('i').s(n % 4 == 2 ? "²" : "³");
      }
      l.s(" = ");
      emitOnce(Kind::Note, "i² = -1 et i^4 = 1", kOnceI2);
    } else {
      l.s(n == 2 ? "i²" : "i³").s(" = ");
    }
    putC(l, r);
    emit(Kind::Step, l);
    return;
  }
  if (n == 2) {
    putCP(l, base);
    l.s("² = ");
    if (ratParts(base)) {
      bool first = true;
      addTerm(l, rmul(base.re.p, base.re.p), "", first);
      addTerm(l, rmul(R(2), rmul(base.re.p, base.im.p)), "i", first);
      addTerm(l, rmul(base.im.p, base.im.p), "i²", first);
      l.s(" = ");
      emitOnce(Kind::Note, "On développe, avec i² = -1.", kOnceI2);
    }
    putC(l, r);
    emit(Kind::Step, l);
    return;
  }
  if (n > 8) return;
  Packer pk;
  pk.begin(Kind::Step);
  C p = base;
  for (int k = 2; k <= n && !failed(); k++) {
    p = cmul(p, base);
    Line t;
    putCP(t, base);
    putSup(t, k);
    t.s(" = ");
    putC(t, p);
    pk.add(t.b);
  }
  pk.flush();
}

// ---------------------------------------------------------------- saisie
bool sum(Cur& c, int dst);

bool atom(Cur& c, int dst) {
  if (failed() || dst < 0) return false;
  ZP& d = Z(dst);
  char ch = c.peek();
  if (ch == '(') {
    c.i++;
    if (++s_depth > 6) {
      fail("Trop de parenthèses imbriquées");
      return false;
    }
    bool ok = sum(c, dst);
    s_depth--;
    if (!ok) return false;
    if (!c.eat(')')) {
      fail("Parenthèse fermante manquante");
      return false;
    }
    return true;
  }
  if (ch == '-') {
    c.i++;
    if (!atom(c, dst)) return false;
    for (C& k : Z(dst).c) k = cneg(k);
    return true;
  }
  Rat v;
  if (readNumber(c, v)) {
    if (failed()) return false;
    d.c[0] = CR(v);
    zfix(d);
    return true;
  }
  bool sq = ch == kSqrt;
  if (sq) c.i++;
  if (sq || c.word("sqrt")) {
    int t = zalloc();
    if (t < 0) return false;
    if (!atom(c, t)) return false;
    ZP& a = Z(t);
    if (!zconst(a) || !creal(zval(a)) || !krat(zval(a).re)) {
      fail("√ : nombre rationnel positif uniquement");
      return false;
    }
    d.c[0] = {ksqrt(zval(a).re.p), KR(R(0))};
    zfix(d);
    s_top = t;
    return !failed();
  }
  if (c.word("conj")) {
    if (c.peek() != '(') {
      fail("conj( attendu");
      return false;
    }
    if (!atom(c, dst)) return false;
    if (!zconst(Z(dst))) {
      fail("conj : nombre sans inconnue uniquement");
      return false;
    }
    Z(dst).c[0] = cconj(Z(dst).c[0]);
    return true;
  }
  if (ch == 'i') {
    c.i++;
    d.c[0] = {KR(R(0)), KR(R(1))};
    zfix(d);
    return true;
  }
  if (ch == 'e') {
    fail("Saisir z sous forme algébrique a+ib (pas de e^)");
    return false;
  }
  if (isLetter(ch)) {
    if (s_var && s_var != ch) {
      fail("Une seule inconnue (ex. z)");
      return false;
    }
    s_var = ch;
    c.i++;
    d.c[1] = CR(R(1));
    zfix(d);
    return true;
  }
  fail(ch == 0 ? "Expression incomplète" : "Saisie non reconnue : voir les exemples");
  return false;
}

bool power(Cur& c, int dst) {
  if (!atom(c, dst)) return false;
  if (!c.eat('^')) return true;
  int64_t e;
  if (!readExponent(c, e)) return false;
  ZP& d = Z(dst);
  if (!zconst(d)) {
    if (e >= 0 && d.deg * e <= 2) {
      ZP b = d;
      zclear(d);
      d.c[0] = CR(R(1));
      zfix(d);
      for (int k = 0; k < e; k++) zmulInto(d, b);
      return !failed();
    }
    fail("Degré trop élevé : second degré au plus (ou z^n = a)");
    return false;
  }
  if (e > 100000 || e < -100000) {
    fail(kErrBig);
    return false;
  }
  C base = zval(d);
  int n = (int)(e < 0 ? -e : e);
  C r = cpow(base, n);
  if (failed()) return false;
  stepPow(base, n, r);
  if (e < 0) {
    C one = CR(R(1));
    C q = cdiv(one, r);
    if (failed()) return false;
    stepDiv(one, r, q);
    r = q;
  }
  d.c[0] = r;
  zfix(d);
  if (c.peek() == '^') {
    fail("Puissances successives : utiliser des parenthèses");
    return false;
  }
  return !failed();
}

bool product(Cur& c, int dst) {
  if (!power(c, dst)) return false;
  for (;;) {
    char ch = c.peek();
    bool implicit = ch == '(' || ch == kSqrt || isLetter(ch) || isDigit(ch);
    if (ch != '*' && ch != '/' && !implicit) return true;
    if (ch == '*' || ch == '/') c.i++;
    int t = zalloc();
    if (t < 0) return false;
    if (!power(c, t)) return false;
    ZP& d = Z(dst);
    ZP& b = Z(t);
    if (ch == '/') {
      if (!zconst(b)) {
        fail("Division par une expression contenant l'inconnue");
        return false;
      }
      C den = zval(b);
      if (czero(den)) {
        fail(kErrDivZero);
        return false;
      }
      if (zconst(d)) {
        C num = zval(d), q = cdiv(num, den);
        if (failed()) return false;
        stepDiv(num, den, q);
        d.c[0] = q;
      } else {
        for (C& k : d.c) k = cdiv(k, den);
      }
      zfix(d);
    } else {
      if (zconst(d) && zconst(b)) {
        C x = zval(d), y = zval(b), p = cmul(x, y);
        if (failed()) return false;
        stepMul(x, y, p);
        d.c[0] = p;
        zfix(d);
      } else {
        zmulInto(d, b);
      }
    }
    s_top = t;
    if (failed()) return false;
  }
}

bool sum(Cur& c, int dst) {
  bool neg = false;
  if (c.eat('-'))
    neg = true;
  else
    c.eat('+');
  if (!product(c, dst)) return false;
  if (neg)
    for (C& k : Z(dst).c) k = cneg(k);
  for (;;) {
    char ch = c.peek();
    if (ch != '+' && ch != '-') {
      zfix(Z(dst));
      return !failed();
    }
    c.i++;
    int t = zalloc();
    if (t < 0) return false;
    if (!product(c, t)) return false;
    ZP& d = Z(dst);
    for (int k = 0; k < 3; k++) d.c[k] = ch == '+' ? cadd(d.c[k], Z(t).c[k]) : csub(d.c[k], Z(t).c[k]);
    zfix(d);
    s_top = t;
    if (failed()) return false;
  }
}

// ---------------------------------------------------------------- module, argument
struct Mod {
  bool exact;
  Rat coef;
  int64_t rest;
  K m2;
};

Mod modulus(C z) {
  Mod m;
  m.m2 = kadd(kmul(z.re, z.re), kmul(z.im, z.im));
  m.exact = krat(m.m2);
  m.coef = R(0);
  m.rest = 1;
  if (m.exact) sqrtSimplify(m.m2.p, &m.coef, &m.rest);
  return m;
}

double modDouble(const Mod& m) {
  return m.exact ? rdouble(m.coef) * dsqrt((double)m.rest) : dsqrt(kdouble(m.m2));
}

bool modOne(const Mod& m) { return m.exact && m.rest == 1 && rone(m.coef); }

void putMod(Str& s, const Mod& m) {
  if (!m.exact) {
    s.s("√(");
    putK(s, m.m2);
    s.c(')');
    return;
  }
  if (m.rest == 1) {
    putRat(s, m.coef);
    return;
  }
  if (m.coef.n != 1) s.i(m.coef.n);
  s.s("√").i(m.rest);
  if (m.coef.d != 1) s.c('/').i(m.coef.d);
}

// Module en facteur : « √2 », « (1/2) », « 5 », rien si 1.
void putModFactor(Str& s, const Mod& m) {
  if (modOne(m)) return;
  Line t;
  putMod(t, m);
  bool p = false;
  for (int k = 0; t.b[k]; k++)
    if (t.b[k] == '/' || t.b[k] == ' ') p = true;
  if (p) s.c('(');
  s.s(t.b);
  if (p) s.c(')');
}

// Angles remarquables de ]0 ; π/2[ : tangente p + q√s.
struct TanEntry {
  int8_t num, den;  // angle num/den × π
  int8_t p, qn, qd, s;
};
constexpr TanEntry kTan[] = {
    {1, 12, 2, -1, 1, 3}, {1, 8, -1, 1, 1, 2}, {1, 6, 0, 1, 3, 3}, {1, 4, 1, 0, 1, 0},
    {1, 3, 0, 1, 1, 3},   {3, 8, 1, 1, 1, 2},  {5, 12, 2, 1, 1, 3},
};

Rat normAngle(Rat a) {
  for (int k = 0; k < 400 && rcmp(a, R(1)) > 0; k++) a = rsub(a, R(2));
  for (int k = 0; k < 400 && rcmp(a, R(-1)) <= 0; k++) a = radd(a, R(2));
  return a;
}

// Argument (fraction de π) si remarquable.
bool remarkableArg(C z, Rat& ang) {
  int sr = ksign(z.re), si = ksign(z.im);
  if (sr == 0 && si == 0) return false;
  if (si == 0) {
    ang = sr > 0 ? R(0) : R(1);
    return true;
  }
  if (sr == 0) {
    ang = makeRat(si, 2);
    return true;
  }
  K re = sr < 0 ? kneg(z.re) : z.re, im = si < 0 ? kneg(z.im) : z.im;
  Attempt t;
  t.begin();
  K tn = kdiv(im, re);
  if (t.end()) return false;
  for (const TanEntry& e : kTan) {
    bool match;
    if (e.qn == 0)
      match = krat(tn) && req(tn.p, R(e.p));
    else
      match = g_s == e.s && req(tn.p, R(e.p)) && req(tn.q, makeRat(e.qn, e.qd));
    if (!match) continue;
    Rat a = makeRat(e.num, e.den);
    if (sr < 0) a = rsub(R(1), a);
    if (si < 0) a = rneg(a);
    ang = a;
    return true;
  }
  return false;
}

double datan(double x) {
  bool neg = x < 0;
  if (neg) x = -x;
  bool inv = x > 1;
  if (inv) x = 1 / x;
  x = x / (1 + dsqrt(1 + x * x));
  x = x / (1 + dsqrt(1 + x * x));
  double x2 = x * x, term = x, s = 0;
  for (int k = 0; k < 16; k++) {
    s += (k & 1 ? -term : term) / (2 * k + 1);
    term *= x2;
  }
  s *= 4;
  if (inv) s = kPi / 2 - s;
  return neg ? -s : s;
}

double datan2(double y, double x) {
  if (x > 0) return datan(y / x);
  if (x < 0) return datan(y / x) + (y >= 0 ? kPi : -kPi);
  return y >= 0 ? kPi / 2 : -kPi / 2;
}

void putAngle(Str& s, Rat a) {
  if (a.n == 0) {
    s.c('0');
    return;
  }
  if (a.n < 0) s.c('-');
  int64_t n = a.n < 0 ? -a.n : a.n;
  if (n != 1) s.i(n);
  s.s("π");
  if (a.d != 1) s.c('/').i(a.d);
}

void putExpArg(Str& s, Rat a) {
  s.s("e^(");
  if (a.n == 0) {
    s.s("0)");
    return;
  }
  if (a.n < 0) s.c('-');
  int64_t n = a.n < 0 ? -a.n : a.n;
  if (n != 1) s.i(n);
  s.s("iπ");
  if (a.d != 1) s.c('/').i(a.d);
  s.c(')');
}

// Cosinus exact de kπ/12 (k multiple de 2 ou 3) : p + q√s.
bool cosTable(int k, Rat& p, Rat& q, int& s) {
  k %= 24;
  if (k < 0) k += 24;
  if (k > 12) k = 24 - k;
  bool neg = k > 6;
  if (neg) k = 12 - k;
  p = R(0);
  q = R(0);
  s = 0;
  switch (k) {
    case 0: p = R(1); break;
    case 2: q = makeRat(1, 2), s = 3; break;
    case 3: q = makeRat(1, 2), s = 2; break;
    case 4: p = makeRat(1, 2); break;
    case 6: break;
    default: return false;
  }
  if (neg) {
    p = rneg(p);
    q = rneg(q);
  }
  return true;
}

// r·e^(iθ) sous forme algébrique (θ = a·π, a multiple de 1/4 ou 1/6).
bool polarToC(Rat r, Rat a, C& out) {
  Rat k12 = rmul(a, R(12));
  if (!rint(k12)) return false;
  int k = (int)(k12.n % 24);
  Rat cp, cq, sp, sq;
  int cs, ss;
  if (!cosTable(k, cp, cq, cs) || !cosTable(6 - k, sp, sq, ss)) return false;
  int s = cs ? cs : ss;
  if (s) g_s = s;
  out.re = {rmul(r, cp), rmul(r, cq)};
  out.im = {rmul(r, sp), rmul(r, sq)};
  return !failed();
}

// ---------------------------------------------------------------- rapports
void reportForms(C z) {
  emit(Kind::Title, "Conjugué et module");
  {
    Line l;
    l.s("Conjugué : ");
    putC(l, cconj(z));
    emit(Kind::Step, l);
  }
  Attempt big;
  big.begin();
  Mod m = modulus(z);
  if (big.end()) {
    emit(Kind::Note, "Module trop grand pour un calcul exact.");
    return;
  }
  {
    Line l, t;
    l.s("|z| = √(");
    putSqr(l, z.re);
    l.s(" + ");
    putSqr(l, z.im);
    l.s(") = ");
    if (krat(m.m2) && rint(m.m2.p)) {
      l.s("√");
      putRat(l, m.m2.p);
    } else {
      l.s("√(");
      putK(l, m.m2);
      l.c(')');
    }
    putMod(t, m);
    Line rad;
    if (krat(m.m2) && rint(m.m2.p)) {
      rad.s("√");
      putRat(rad, m.m2.p);
    }
    if (!t.eq(rad.b)) l.s(" = ").s(t.b);
    emit(Kind::Step, l);
    Line r;
    r.s("|z| = ");
    putMod(r, m);
    if (!(m.exact && m.rest == 1)) {
      r.s(" ≈ ");
      putDouble(r, modDouble(m), 3);
    }
    emit(Kind::Result, r);
  }
  emit(Kind::Title, "Argument");
  if (czero(z)) {
    emit(Kind::Note, "0 n'a pas d'argument (pas de forme exponentielle).");
    return;
  }
  Rat ang;
  bool exact = remarkableArg(z, ang);
  // cos et sin exacts si le module est rationnel ou les parties rationnelles.
  if (m.exact && (m.rest == 1 || ratParts(z))) {
    Line l;
    for (int part = 0; part < 2; part++) {
      K v = part ? z.im : z.re;
      l.s(part ? " et sin(arg z) = " : "cos(arg z) = ");
      if (m.rest == 1) {
        putK(l, kdiv(v, KR(m.coef)));
      } else {
        Rat c = rdiv(v.p, rmul(m.coef, R(m.rest)));  // v/(c√r) = v√r/(c·r)
        if (c.n == 0) {
          l.c('0');
        } else {
          if (c.n < 0) l.c('-');
          int64_t n = c.n < 0 ? -c.n : c.n;
          if (n != 1) l.i(n);
          l.s("√").i(m.rest);
          if (c.d != 1) l.c('/').i(c.d);
        }
      }
    }
    emit(Kind::Step, l);
  }
  double th = datan2(kdouble(z.im), kdouble(z.re));
  Line res;
  if (exact) {
    res.s("arg(z) = ");
    putAngle(res, ang);
    res.s(" [2π]");
  } else {
    res.s("arg(z) ≈ ");
    putDouble(res, th, 3);
    res.s(" rad [2π]");
  }
  emit(Kind::Result, res);
  emit(Kind::Title, "Formes trigonométrique et exponentielle");
  Line t, e;
  t.s(exact ? "z = " : "z ≈ ");
  putModFactor(t, m);
  bool one = modOne(m);
  if (!one) t.c('(');
  Line a;
  if (exact)
    putAngle(a, ang);
  else
    putDouble(a, th, 3);
  t.s("cos(").s(a.b).s(") + i sin(").s(a.b).s(")");
  if (!one) t.c(')');
  emit(Kind::Step, t);
  e.s(exact ? "z = " : "z ≈ ");
  putModFactor(e, m);
  if (exact) {
    putExpArg(e, ang);
  } else {
    e.s("e^(");
    putDouble(e, th, 3);
    e.s("i)");
  }
  emit(Kind::Result, e);
}

// Moivre : (r e^(iα))^n = r^n e^(inα).
void reportMoivre(C w, int n, C result) {
  if (n < 2 || creal(w)) return;
  Rat ang;
  Attempt t;
  t.begin();
  if (!remarkableArg(w, ang)) {
    t.end();
    return;
  }
  Mod m = modulus(w);
  if (t.end() || !m.exact) return;
  t.begin();
  Rat rn = rpow(m.coef, n);
  int64_t rp = 1;
  for (int k = 0; k < n / 2; k++) rp = mul64(rp, m.rest);
  rn = rmul(rn, R(rp));
  if (t.end()) return;
  Mod mn = {true, rn, (n & 1) ? m.rest : 1, KR(R(0))};
  emit(Kind::Title, "Avec la forme exponentielle (Moivre)");
  Line a;
  putC(a, w);
  a.s(" = ");
  putModFactor(a, m);
  putExpArg(a, ang);
  emit(Kind::Step, a);
  Line b;
  if (!modOne(m)) {
    Line t;
    putMod(t, m);
    bool p = !(m.exact && m.rest == 1 && rint(m.coef));
    if (p) b.c('(');
    b.s(t.b);
    if (p) b.c(')');
    putSup(b, n);
    b.s(" = ");
    putMod(b, mn);
    b.s(" et ");
  }
  Rat na = rmul(R(n), ang);
  b.i(n).s(" × ");
  putAngle(b, ang);
  b.s(" = ");
  putAngle(b, na);
  emit(Kind::Step, b);
  Line c;
  c.s("donc ");
  putCP(c, w);
  putSup(c, n);
  c.s(" = ");
  putModFactor(c, mn);
  putExpArg(c, na);
  Rat red = normAngle(na);
  if (!req(red, na)) {
    c.s(" = ");
    putModFactor(c, mn);
    putExpArg(c, red);
  }
  c.s(" = ");
  putC(c, result);
  emit(Kind::Step, c);
}

// Équation du second degré à coefficients rationnels.
void solveQuadratic(Rat a, Rat b, Rat c, char v) {
  Line h;
  h.s("Second degré : a = ");
  putRat(h, a);
  h.s(", b = ");
  putRat(h, b);
  h.s(", c = ");
  putRat(h, c);
  emit(Kind::Step, h);
  Rat d = rsub(rmul(b, b), rmul(R(4), rmul(a, c)));
  if (failed()) return;
  Line dl;
  dl.s("Δ = b² - 4ac = ");
  putRatP(dl, b);
  dl.s("² - 4 × ");
  putRatP(dl, a);
  dl.s(" × ");
  putRatP(dl, c);
  dl.s(" = ");
  putRat(dl, d);
  emit(Kind::Step, dl);
  Rat twoA = rmul(R(2), a), mb = rdiv(rneg(b), twoA);
  if (d.n == 0) {
    emit(Kind::Note, "Δ = 0 : une solution réelle double");
    Line r;
    putIndexed(r, v, 0);
    r.s(" = -b/(2a) = ");
    putRat(r, mb);
    emit(Kind::Result, r);
    return;
  }
  if (d.n > 0) {
    emit(Kind::Note, "Δ > 0 : deux solutions réelles");
    Quad q;
    quadCompute(a, b, c, q);
    if (failed()) return;
    for (int k = 0; k < 2; k++) {
      Line r;
      putIndexed(r, v, k + 1);
      r.s(k ? " = (-b + √Δ)/(2a) = " : " = (-b - √Δ)/(2a) = ");
      putRoot(r, q.r[k]);
      emit(Kind::Result, r);
    }
    return;
  }
  emit(Kind::Note, "Δ < 0 : deux solutions complexes conjuguées");
  Rat coef;
  int64_t rest;
  sqrtSimplify(rneg(d), &coef, &rest);
  if (failed()) return;
  Mod sq = {true, coef, rest, KR(R(0))};
  {
    Line l, t, u;
    u.s("√");
    putRat(u, rneg(d));
    putMod(t, sq);
    l.s("√|Δ| = ").s(u.b);
    if (!t.eq(u.b)) l.s(" = ").s(t.b);
    emit(Kind::Step, l);
  }
  if (rest != 1) g_s = rest;
  C z[2];
  for (int k = 0; k < 2; k++) {
    Rat im = k ? coef : rneg(coef);
    C num = {KR(rneg(b)), rest == 1 ? KR(im) : K{R(0), im}};
    Rat imz = rdiv(im, twoA);
    z[k] = {KR(mb), rest == 1 ? KR(imz) : K{R(0), imz}};
    if (failed()) return;
    Line r;
    putIndexed(r, v, k + 1);
    r.s(k ? " = (-b + i√|Δ|)/(2a) = (" : " = (-b - i√|Δ|)/(2a) = (");
    putC(r, num);
    r.s(")/");
    putRatP(r, twoA);
    emit(Kind::Step, r);
  }
  for (int k = 0; k < 2; k++) {
    Line r;
    putIndexed(r, v, k + 1);
    r.s(" = ");
    putC(r, z[k]);
    emit(Kind::Result, r);
  }
  Line n;
  putIndexed(n, v, 2);
  n.s(" est le conjugué de ");
  putIndexed(n, v, 1);
  emit(Kind::Note, n);
}

// Racine n-ième entière exacte de v ≥ 0 (sinon -1).
int64_t iroot(int64_t v, int n) {
  if (v < 2) return v;
  int64_t lo = 1, hi = 1;
  while (true) {
    int64_t p = 1;
    bool over = false;
    for (int k = 0; k < n && !over; k++) over = __builtin_mul_overflow(p, hi, &p) || p > v;
    if (over || p >= v) break;
    hi *= 2;
  }
  while (lo <= hi) {
    int64_t mid = lo + (hi - lo) / 2, p = 1;
    bool over = false;
    for (int k = 0; k < n && !over; k++) over = __builtin_mul_overflow(p, mid, &p) || p > v;
    if (!over && p == v) return mid;
    if (over || p > v)
      hi = mid - 1;
    else
      lo = mid + 1;
  }
  return -1;
}

void rootsTool(char v, int n, C w) {
  emit(Kind::Title, "Racines n-ièmes");
  if (czero(w)) {
    Line r;
    r.c(v).s(" = 0");
    emit(Kind::Result, r);
    return;
  }
  Rat ang;
  Mod m = modulus(w);
  if (!remarkableArg(w, ang) || !m.exact || m.rest != 1) {
    fail("z^n = a : module rationnel et argument remarquable uniquement");
    return;
  }
  int64_t pn = iroot(m.coef.n, n), pd = iroot(m.coef.d, n);
  if (pn < 0 || pd < 0) {
    fail("z^n = a : la racine n-ième du module doit être rationnelle");
    return;
  }
  Rat r = makeRat(pn, pd);
  {
    Line l;
    putC(l, w);
    l.s(" = ");
    putModFactor(l, m);
    putExpArg(l, ang);
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.s("On pose ").c(v).s(" = re^(iα) : r^").i(n).s(" = ");
    putMod(l, m);
    l.s(" et ").i(n).s("α = ");
    putAngle(l, ang);
    l.s(" + 2kπ");
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.s("r = ");
    putRat(l, r);
    l.s(" et α = ");
    if (ang.n) {
      l.c('(');
      putAngle(l, ang);
      l.s(" + 2kπ)/").i(n);
    } else {
      l.s("2kπ/").i(n);
    }
    l.s(", k = 0, …, ").i(n - 1);
    emit(Kind::Step, l);
  }
  int64_t saved = g_s;
  for (int k = 0; k < n && !failed(); k++) {
    Rat th = normAngle(rdiv(radd(ang, R(2 * k)), R(n)));
    Line l;
    l.c(v).i(k).s(" = ");
    Mod rm = {true, r, 1, KR(R(0))};
    putModFactor(l, rm);
    putExpArg(l, th);
    C z;
    g_s = 0;
    Attempt t;
    t.begin();
    bool alg = polarToC(r, th, z);
    if (t.end()) alg = false;
    if (alg) {
      l.s(" = ");
      putC(l, z);
    }
    g_s = saved;
    emit(Kind::Result, l);
  }
  Line nl;
  nl.s("Les ").i(n).s(" solutions forment un polygone régulier (cercle de rayon ");
  putRat(nl, r);
  nl.s(")");
  emit(Kind::Note, nl);
}

// « z^n = … » avec n ≥ 3 (ou n = 2 et second membre non réel) ?
bool tryRoots(const char* in) {
  Cur c = {in, 0};
  char v = c.peek();
  if (!isLetter(v) || v == 'i' || v == 'e') return false;
  c.i++;
  if (!c.eat('^')) return false;
  int64_t n;
  bool paren = c.eat('(');
  if (!readInt(c, n)) return false;
  if (paren && !c.eat(')')) return false;
  if (!c.eat('=')) return false;
  if (n < 2) return false;
  if (n > 12) {
    fail("z^n = a : n ≤ 12");
    return true;
  }
  int slot = zalloc();
  s_steps = false;
  bool ok = sum(c, slot) && c.end();
  s_steps = true;
  if (!ok) {
    if (!failed()) fail("Saisie non reconnue : voir les exemples");
    return true;
  }
  if (!zconst(Z(slot))) {
    s_top = 0;
    s_var = 0;
    g_s = 0;
    return false;
  }
  C w = zval(Z(slot));
  if (n == 2 && creal(w)) {
    s_top = 0;
    s_var = 0;
    g_s = 0;
    return false;
  }
  rootsTool(v, (int)n, w);
  return true;
}

// « (…)^n » ou « i^n » sur toute la saisie : base pour Moivre.
bool topPower(const char* in, int slot, int& n) {
  Cur c = {in, 0};
  if (c.peek() == '(') {
    int depth = 0, k = c.i;
    for (; in[k]; k++) {
      if (in[k] == '(') depth++;
      if (in[k] == ')' && --depth == 0) break;
    }
    if (!in[k]) return false;
    Cur e = {in, k + 1};
    int64_t x;
    if (!e.eat('^')) return false;
    Attempt t;
    t.begin();
    bool ok = readExponent(e, x) && e.end();
    if (t.end() || !ok || x < 2 || x > 64) return false;
    n = (int)x;
    Cur b = {in, c.i + 1};
    s_steps = false;
    t.begin();
    ok = sum(b, slot) && b.peek() == ')' && zconst(Z(slot));
    s_steps = true;
    if (t.end() || !ok) return false;
    return true;
  }
  return false;
}

}  // namespace

void toolComplex(const char* input) {
  const char* in = input ? input : "";
  g_s = 0;
  s_top = 0;
  s_depth = 0;
  s_var = 0;
  s_steps = true;
  Cur c = {in, 0};
  if (c.end()) {
    fail("Saisie vide : voir les exemples");
    return;
  }
  if (tryRoots(in)) return;
  bool equation = false;
  for (const char* p = in; *p; p++)
    if (*p == '=') equation = true;
  emit(Kind::Title, equation ? "Équation" : "Forme algébrique");
  int lhs = zalloc();
  if (!sum(c, lhs)) return;
  if (equation) {
    if (!c.eat('=')) {
      fail("Saisie non reconnue : voir les exemples");
      return;
    }
    int rhs = zalloc();
    if (!sum(c, rhs)) return;
    if (!c.end()) {
      fail("Saisie non reconnue : voir les exemples");
      return;
    }
    ZP& P = Z(lhs);
    for (int k = 0; k < 3; k++) P.c[k] = csub(P.c[k], Z(rhs).c[k]);
    zfix(P);
    if (failed()) return;
    char v = s_var ? s_var : 'z';
    if (P.deg <= 0) {
      emit(Kind::Result, P.deg < 0 ? "Égalité toujours vraie" : "Aucune solution");
      return;
    }
    if (P.deg == 1) {
      C a = P.c[1], b = cneg(P.c[0]);
      Line l;
      if (!(creal(a) && krat(a.re) && rone(a.re.p))) putCP(l, a);
      l.c(v).s(" = ");
      putC(l, b);
      emit(Kind::Step, l);
      C z = cdiv(b, a);
      if (failed()) return;
      if (!(creal(a) && krat(a.re) && rone(a.re.p))) {
        Line d;
        d.c(v).s(" = ");
        putCP(d, b);
        d.c('/');
        putCP(d, a);
        emit(Kind::Step, d);
        stepDiv(b, a, z);
      }
      Line r;
      r.c(v).s(" = ");
      putC(r, z);
      emit(Kind::Result, r);
      return;
    }
    for (int k = 0; k < 3; k++)
      if (!creal(P.c[k]) || !krat(P.c[k].re)) {
        fail("Second degré : coefficients réels rationnels uniquement");
        return;
      }
    solveQuadratic(P.c[2].re.p, P.c[1].re.p, P.c[0].re.p, v);
    return;
  }
  if (!c.end()) {
    fail(c.peek() == ')' ? "Parenthèse ouvrante manquante" : "Saisie non reconnue : voir les exemples");
    return;
  }
  if (!zconst(Z(lhs))) {
    fail("Équation : ajouter « = » (ex. z^2+2z+5=0)");
    return;
  }
  C z = zval(Z(lhs));
  Line r;
  r.s("z = ");
  putC(r, z);
  emit(Kind::Result, r);
  int n;
  int slot = zalloc();
  if (slot >= 0 && topPower(in, slot, n)) reportMoivre(zval(Z(slot)), n, z);
  if (failed()) return;
  reportForms(z);
}

}  // namespace lw::math::p3
