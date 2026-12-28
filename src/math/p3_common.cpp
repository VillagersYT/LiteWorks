// Phase 3 des maths : outils communs (voir p3_common.h).
#include "math/p3_common.h"

#include <string.h>

namespace lw::math::p3 {

const char kCong[] = " ≡ ";
const char kIntK[] = "k ∈ ℤ";
const char kNbsp[] = "\xC2\xA0";

Arena g_work;
int64_t g_s = 0;

// ---------------------------------------------------------------- lecture

bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

bool Cur::atWord(const char* w) {
  skip();
  int k = 0;
  while (w[k] && s[i + k] == w[k]) k++;
  return w[k] == 0;
}

bool Cur::word(const char* w) {
  if (!atWord(w)) return false;
  i += (int)strlen(w);
  return true;
}

bool readInt(Cur& c, int64_t& v) {
  if (!isDigit(c.peek())) return false;
  v = 0;
  while (isDigit(c.s[c.i])) {
    int64_t d = c.s[c.i++] - '0';
    if (v > (INT64_MAX - d) / 10) {
      fail(kErrBig);
      while (isDigit(c.s[c.i])) c.i++;
      v = 0;
      return true;
    }
    v = v * 10 + d;
  }
  return true;
}

bool readNumber(Cur& c, Rat& v) {
  char ch = c.peek();
  if (!isDigit(ch) && !(ch == '.' && isDigit(c.s[c.i + 1]))) return false;
  int64_t n = 0, d = 1;
  bool big = false;
  while (isDigit(c.s[c.i])) {
    int64_t k = c.s[c.i++] - '0';
    if (n > (INT64_MAX / 10 - 9)) big = true;
    if (!big) n = n * 10 + k;
  }
  if (c.s[c.i] == '.') {
    c.i++;
    while (isDigit(c.s[c.i])) {
      int64_t k = c.s[c.i++] - '0';
      if (n > (INT64_MAX / 10 - 9) || d > INT64_MAX / 10) big = true;
      if (!big) {
        n = n * 10 + k;
        d *= 10;
      }
    }
    if (c.s[c.i] == '.') {
      fail("Nombre mal écrit");
      return true;
    }
  }
  if (big) {
    fail(kErrBig);
    v = R(0);
    return true;
  }
  v = makeRat(n, d);
  return true;
}

bool readExponent(Cur& c, int64_t& e) {
  bool paren = c.eat('(');
  bool neg = c.eat('-');
  if (!neg) c.eat('+');
  if (!readInt(c, e)) {
    fail("Exposant entier attendu après ^");
    return false;
  }
  if (paren && !c.eat(')')) {
    fail("Parenthèse fermante manquante");
    return false;
  }
  if (neg) e = -e;
  return true;
}

static int s_depth = 0;
static bool ratSum(Cur& c, Rat& out);

static bool ratAtom(Cur& c, Rat& out) {
  if (failed()) return false;
  if (c.eat('-')) {
    if (!ratAtom(c, out)) return false;
    out = rneg(out);
    return true;
  }
  if (c.eat('(')) {
    if (++s_depth > 12) {
      fail("Trop de parenthèses imbriquées");
      return false;
    }
    bool ok = ratSum(c, out);
    s_depth--;
    if (!ok) return false;
    if (!c.eat(')')) {
      fail("Parenthèse fermante manquante");
      return false;
    }
    return true;
  }
  if (readNumber(c, out)) return !failed();
  if (c.peek() == 0)
    fail("Expression incomplète");
  else
    fail("Nombre attendu");
  return false;
}

static bool ratPow(Cur& c, Rat& out) {
  if (!ratAtom(c, out)) return false;
  while (c.eat('^')) {
    int64_t e;
    if (!readExponent(c, e)) return false;
    if (e > 64 || e < -64) {
      fail(kErrBig);
      return false;
    }
    if (e < 0) {
      out = rdiv(R(1), out);
      e = -e;
    }
    out = rpow(out, (int)e);
    if (failed()) return false;
  }
  return true;
}

static bool ratTerm(Cur& c, Rat& out) {
  if (!ratPow(c, out)) return false;
  for (;;) {
    char ch = c.peek();
    Rat v;
    if (ch == '*' || ch == '/') {
      c.i++;
      if (!ratPow(c, v)) return false;
      out = ch == '*' ? rmul(out, v) : rdiv(out, v);
    } else if (ch == '(') {
      if (!ratPow(c, v)) return false;
      out = rmul(out, v);
    } else {
      return !failed();
    }
    if (failed()) return false;
  }
}

static bool ratSum(Cur& c, Rat& out) {
  bool neg = false;
  if (c.eat('-'))
    neg = true;
  else
    c.eat('+');
  if (!ratTerm(c, out)) return false;
  if (neg) out = rneg(out);
  for (;;) {
    char ch = c.peek();
    if (ch != '+' && ch != '-') return !failed();
    c.i++;
    Rat v;
    if (!ratTerm(c, v)) return false;
    out = ch == '+' ? radd(out, v) : rsub(out, v);
    if (failed()) return false;
  }
}

bool parseRat(Cur& c, Rat& out) {
  s_depth = 0;
  out = R(0);
  return ratSum(c, out);
}

int textWidth(const char* s) {
  int n = 0;
  for (; *s; s++)
    if (((unsigned char)*s & 0xC0) != 0x80) n++;
  return n;
}

void Packer::add(const char* piece, const char* sep) {
  int len = (int)strlen(piece), sl = (int)strlen(sep);
  if (count > 0 && line.n + sl + len > limit) flush();
  if (count > 0) line.s(sep);
  line.s(piece);
  count++;
}

void Packer::flush() {
  if (count > 0) emit(kind, line);
  line.init(line.mem, sizeof line.mem);
  count = 0;
}

// ---------------------------------------------------------------- Q(√s)

K kadd(K a, K b) { return {radd(a.p, b.p), radd(a.q, b.q)}; }
K ksub(K a, K b) { return {rsub(a.p, b.p), rsub(a.q, b.q)}; }

K kmul(K a, K b) {
  Rat p = rmul(a.p, b.p);
  if (a.q.n && b.q.n) p = radd(p, rmul(rmul(a.q, b.q), R(g_s)));
  Rat q = radd(rmul(a.p, b.q), rmul(a.q, b.p));
  return {p, q};
}

K kinv(K a) {
  if (kzero(a)) {
    fail(kErrDivZero);
    return KR(R(0));
  }
  if (krat(a)) return KR(rdiv(R(1), a.p));
  Rat den = rsub(rmul(a.p, a.p), rmul(R(g_s), rmul(a.q, a.q)));
  if (rzero(den)) {
    fail(kErrDivZero);
    return KR(R(0));
  }
  return {rdiv(a.p, den), rdiv(rneg(a.q), den)};
}

K kdiv(K a, K b) { return kmul(a, kinv(b)); }

int ksign(K a) {
  int sp = rsign(a.p), sq = rsign(a.q);
  if (sq == 0) return sp;
  if (sp == 0 || sp == sq) return sq;
  // signes opposés : comparer p² et s·q²
  int c = rcmp(rmul(a.p, a.p), rmul(R(g_s), rmul(a.q, a.q)));
  return c > 0 ? sp : sq;
}

double kdouble(K a) { return rdouble(a.p) + (a.q.n ? rdouble(a.q) * dsqrt((double)g_s) : 0.0); }

K ksqrt(Rat r) {
  if (r.n < 0) {
    fail("Racine carrée d'un nombre négatif");
    return KR(R(0));
  }
  Rat coef;
  int64_t rest;
  sqrtSimplify(r, &coef, &rest);
  if (failed()) return KR(R(0));
  if (rest == 1) return KR(coef);
  if (g_s == 0) g_s = rest;
  if (g_s != rest) {
    fail("Une seule sorte de racine par calcul (√2 ou √3…)");
    return KR(R(0));
  }
  return {R(0), coef};
}

void putK(Str& s, K a) {
  if (krat(a)) {
    putRat(s, a.p);
    return;
  }
  Root x = {a.p, a.q, g_s, kdouble(a)};
  putRoot(s, x);
}

bool kneedsParen(K a) {
  if (krat(a)) return a.p.n < 0 || a.p.d != 1;
  return a.p.n != 0 || ksign(a) < 0 || a.q.d != 1;
}

void putKP(Str& s, K a) {
  bool p = kneedsParen(a);
  if (p) s.c('(');
  putK(s, a);
  if (p) s.c(')');
}

// ---------------------------------------------------------------- complexes

C cadd(C a, C b) { return {kadd(a.re, b.re), kadd(a.im, b.im)}; }
C csub(C a, C b) { return {ksub(a.re, b.re), ksub(a.im, b.im)}; }

C cmul(C a, C b) {
  return {ksub(kmul(a.re, b.re), kmul(a.im, b.im)), kadd(kmul(a.re, b.im), kmul(a.im, b.re))};
}

C cdiv(C a, C b) {
  K den = kadd(kmul(b.re, b.re), kmul(b.im, b.im));
  if (kzero(den)) {
    fail(kErrDivZero);
    return CR(R(0));
  }
  C num = cmul(a, cconj(b));
  return {kdiv(num.re, den), kdiv(num.im, den)};
}

C cpow(C a, int n) {
  C r = CR(R(1));
  while (n > 0 && !failed()) {
    if (n & 1) r = cmul(r, a);
    n >>= 1;
    if (n) a = cmul(a, a);
  }
  return r;
}

// Premier terme négatif ?
static bool leadNeg(K a) { return a.p.n != 0 ? a.p.n < 0 : a.q.n < 0; }

// Partie imaginaire sans signe initial si `abs` : 3i, i, 3i/5, i√3, 2i√3/3, i(1 + √3).
static void putImag(Str& s, K im) {
  if (krat(im)) {
    Rat v = im.p;
    if (v.n < 0) s.c('-');
    int64_t n = v.n < 0 ? -v.n : v.n;
    if (n != 1) s.i(n);
    s.c('i');
    if (v.d != 1) s.c('/').i(v.d);
    return;
  }
  if (im.p.n == 0) {
    Rat v = im.q;
    if (v.n < 0) s.c('-');
    int64_t n = v.n < 0 ? -v.n : v.n;
    if (n != 1) s.i(n);
    s.s("i√").i(g_s);
    if (v.d != 1) s.c('/').i(v.d);
    return;
  }
  s.s("i(");
  putK(s, im);
  s.c(')');
}

void putC(Str& s, C z) {
  bool hasRe = !kzero(z.re), hasIm = !kzero(z.im);
  if (!hasRe && !hasIm) {
    s.c('0');
    return;
  }
  if (!hasIm) {
    putK(s, z.re);
    return;
  }
  if (!hasRe) {
    putImag(s, z.im);
    return;
  }
  // Deux parties rationnelles : dénominateur commun « (1 + 3i)/5 ».
  if (krat(z.re) && krat(z.im) && (z.re.p.d != 1 || z.im.p.d != 1)) {
    Attempt t;
    t.begin();
    int64_t d = lcm64(z.re.p.d, z.im.p.d);
    int64_t a = mul64(z.re.p.n, d / z.re.p.d), b = mul64(z.im.p.n, d / z.im.p.d);
    if (!t.end()) {
      s.c('(').i(a).s(b < 0 ? " - " : " + ");
      int64_t ab = b < 0 ? -b : b;
      if (ab != 1) s.i(ab);
      s.s("i)/").i(d);
      return;
    }
  }
  putK(s, z.re);
  bool neg = leadNeg(z.im);
  s.s(neg ? " - " : " + ");
  putImag(s, neg ? kneg(z.im) : z.im);
}

void putCP(Str& s, C z) {
  Line t;
  putC(t, z);
  bool simple = true;
  for (int k = 0; t.b[k]; k++) {
    char ch = t.b[k];
    if (!(isDigit(ch) || (ch == 'i' && k == t.n - 1))) simple = false;
  }
  if (t.eq("i")) simple = true;
  if (!simple) s.c('(');
  s.s(t.b);
  if (!simple) s.c(')');
}

}  // namespace lw::math::p3
