// Phase 3 : arithmétique (PGCD, PPCM, Bézout, décomposition, diviseurs,
// équations ax + by = c, congruences, puissances et inverses modulo n).
#include "math/p3_common.h"

namespace lw::math::p3 {
namespace {

ArithWork& W() { return g_work.a; }

constexpr int64_t kFactorMax = 1000000000000LL;  // 10^12 : divisions jusqu'à 10^6
constexpr int64_t kModMax = 1000000000000000000LL;

// ---------------------------------------------------------------- saisie
// Expression linéaire entière en deux lettres au plus.
struct Lin {
  int64_t c, k[2];
  bool pw;   // puissance base^exp telle quelle (pas encore combinée)
  bool big;  // valeur non calculée (trop grande ou exposant négatif)
  int64_t base, exp;
};

char s_letters[2];
int s_nl = 0, s_depth = 0;

Lin lnum(int64_t v) {
  Lin r = {};
  r.c = v;
  return r;
}
bool lconst(const Lin& a) { return a.k[0] == 0 && a.k[1] == 0; }

bool usable(const Lin& a) {
  if (!a.big) return true;
  fail(a.exp < 0 ? "Exposant négatif : seul a^-1 mod n (inverse) est possible"
                 : "Nombre trop grand : ajouter « mod n » pour un reste");
  return false;
}

Lin lcomb(const Lin& a, const Lin& b, int64_t sb) {
  if (!usable(a) || !usable(b)) return lnum(0);
  Lin r = lnum(add64(a.c, mul64(sb, b.c)));
  for (int i = 0; i < 2; i++) r.k[i] = add64(a.k[i], mul64(sb, b.k[i]));
  return r;
}

Lin lscale(const Lin& a, int64_t k) {
  Lin r = lnum(mul64(a.c, k));
  for (int i = 0; i < 2; i++) r.k[i] = mul64(a.k[i], k);
  return r;
}

bool sum(Cur& c, Lin& out);

bool atom(Cur& c, Lin& out) {
  if (failed()) return false;
  char ch = c.peek();
  if (ch == '(') {
    c.i++;
    if (++s_depth > 10) {
      fail("Trop de parenthèses imbriquées");
      return false;
    }
    bool ok = sum(c, out);
    s_depth--;
    if (!ok) return false;
    if (!c.eat(')')) {
      fail("Parenthèse fermante manquante");
      return false;
    }
    return true;
  }
  int64_t v;
  if (readInt(c, v)) {
    if (c.peek() == '.') {
      fail("Arithmétique : nombres entiers uniquement");
      return false;
    }
    out = lnum(v);
    return !failed();
  }
  if (isLetter(ch) && !c.atWord("mod")) {
    char l = ch >= 'A' && ch <= 'Z' ? (char)(ch - 'A' + 'a') : ch;
    int slot = -1;
    for (int i = 0; i < s_nl; i++)
      if (s_letters[i] == l) slot = i;
    if (slot < 0) {
      if (s_nl >= 2) {
        fail("Deux inconnues au plus (ex. 6x+4y=10)");
        return false;
      }
      slot = s_nl;
      s_letters[s_nl++] = l;
    }
    c.i++;
    out = lnum(0);
    out.k[slot] = 1;
    return true;
  }
  fail(ch == 0 ? "Expression incomplète" : "Saisie non reconnue : voir les exemples");
  return false;
}

bool power(Cur& c, Lin& out) {
  if (!atom(c, out)) return false;
  if (!c.eat('^')) return true;
  int64_t e;
  if (!readExponent(c, e)) return false;
  if (!lconst(out)) {
    fail("Puissance d'une inconnue : équation non linéaire");
    return false;
  }
  if (!usable(out)) return false;
  int64_t b = out.c;
  out = lnum(0);
  out.pw = true;
  out.base = b;
  out.exp = e;
  if (e < 0) {
    out.big = true;
  } else {
    int64_t v = 1;
    int64_t n = (b == 0 || b == 1 || b == -1) ? (e > 2 ? 2 + (e & 1) : e) : e;
    for (int64_t i = 0; i < n; i++) {
      if (__builtin_mul_overflow(v, b, &v) || v == INT64_MIN || i > 64) {
        out.big = true;
        break;
      }
    }
    out.c = v;
  }
  if (c.peek() == '^') {
    fail("Puissances successives : utiliser des parenthèses");
    return false;
  }
  return true;
}

bool product(Cur& c, Lin& out) {
  if (!power(c, out)) return false;
  for (;;) {
    char ch = c.peek();
    bool implicit = ch == '(' || (isLetter(ch) && !c.atWord("mod")) || (isDigit(ch) && c.i > 0);
    if (ch != '*' && ch != '/' && !implicit) return true;
    if (ch == '*' || ch == '/') c.i++;
    Lin v;
    if (!power(c, v)) return false;
    if (!usable(out) || !usable(v)) return false;
    if (ch == '/') {
      if (!lconst(v) || v.c == 0) {
        fail(v.c == 0 && lconst(v) ? kErrDivZero : "Division par une inconnue");
        return false;
      }
      if (out.c % v.c || out.k[0] % v.c || out.k[1] % v.c) {
        fail("Division non entière : nombres entiers uniquement");
        return false;
      }
      Lin r = lnum(out.c / v.c);
      r.k[0] = out.k[0] / v.c;
      r.k[1] = out.k[1] / v.c;
      out = r;
      continue;
    }
    if (!lconst(out) && !lconst(v)) {
      fail("Produit de deux inconnues : équation non linéaire");
      return false;
    }
    out = lconst(out) ? lscale(v, out.c) : lscale(out, v.c);
    if (failed()) return false;
  }
}

bool sum(Cur& c, Lin& out) {
  bool neg = false;
  if (c.eat('-'))
    neg = true;
  else
    c.eat('+');
  if (!product(c, out)) return false;
  if (neg) {
    if (!usable(out)) return false;
    out = lscale(out, -1);
  }
  for (;;) {
    char ch = c.peek();
    if (ch != '+' && ch != '-') return !failed();
    c.i++;
    Lin v;
    if (!product(c, v)) return false;
    out = lcomb(out, v, ch == '+' ? 1 : -1);
    if (failed()) return false;
  }
}

// ---------------------------------------------------------------- outils
int64_t iabs(int64_t v) { return v < 0 ? -v : v; }

int64_t modn(int64_t a, int64_t m) {
  int64_t r = a % m;
  return r < 0 ? r + m : r;
}

uint64_t mulmod(uint64_t a, uint64_t b, uint64_t m) {
  uint64_t r;
  if (!__builtin_mul_overflow(a, b, &r)) return r % m;
  r = 0;
  a %= m;
  while (b) {
    if (b & 1) {
      r += a;
      if (r >= m) r -= m;
    }
    a <<= 1;
    if (a >= m) a -= m;
    b >>= 1;
  }
  return r;
}

uint64_t powmod(uint64_t b, uint64_t e, uint64_t m) {
  uint64_t r = 1 % m;
  b %= m;
  while (e) {
    if (e & 1) r = mulmod(r, b, m);
    b = mulmod(b, b, m);
    e >>= 1;
  }
  return r;
}

bool isPrime(int64_t n) {
  if (n < 2) return false;
  if (n < 4) return true;
  if (n % 2 == 0) return false;
  for (int64_t p = 3; p <= n / p; p += 2)
    if (n % p == 0) return false;
  return true;
}

// base^e : « 2^100 », « (-3)² », « 5 ».
void putPow(Str& s, int64_t base, int64_t e) {
  if (base < 0) s.c('(');
  s.i(base);
  if (base < 0) s.c(')');
  if (e != 1) {
    if (e >= 2 && e <= 3)
      putSup(s, (int)e);
    else
      s.c('^').i(e);
  }
}

void putModTail(Str& s, int64_t m) { s.s(" [").i(m).c(']'); }

// « a ≡ r [m] » (avec le remplacement de ≡).
void putCong(Str& s, const char* lhs, int64_t r, int64_t m) {
  s.s(lhs).s(kCong).i(r);
  putModTail(s, m);
}

void putParenNeg(Str& s, int64_t v) {
  if (v < 0) s.c('(');
  s.i(v);
  if (v < 0) s.c(')');
}

// Algorithme d'Euclide sur a ≥ b > 0 : W().r, W().q. Renvoie m, r[m] = PGCD.
int euclid(int64_t a, int64_t b) {
  ArithWork& w = W();
  w.r[0] = a;
  w.r[1] = b;
  int k = 1;
  while (w.r[k] != 0 && k <= ArithWork::kSteps) {
    w.q[k] = w.r[k - 1] / w.r[k];
    w.r[k + 1] = w.r[k - 1] % w.r[k];
    k++;
  }
  return k - 1;
}

void emitEuclid(int m, bool packed) {
  ArithWork& w = W();
  Packer pk;
  pk.begin(Kind::Step);
  for (int k = 1; k <= m; k++) {
    Line l;
    l.i(w.r[k - 1]).s(" = ").i(w.q[k]).s(" × ").i(w.r[k]).s(" + ").i(w.r[k + 1]);
    if (packed || m > 12)
      pk.add(l.b);
    else
      emit(Kind::Step, l);
  }
  pk.flush();
}

// « s × X + t × Y » (coefficient 1 omis).
void putComb(Str& s, int64_t a, const char* x, int64_t b, const char* y) {
  if (a < 0 && b > 0) {  // terme positif en premier : « 4 × 54 - 198 »
    int64_t t = a;
    a = b;
    b = t;
    const char* u = x;
    x = y;
    y = u;
  }
  if (a == -1)
    s.c('-');
  else if (a != 1)
    s.i(a).s(" × ");
  s.s(x);
  if (b == 0) return;
  s.s(b < 0 ? " - " : " + ");
  int64_t ab = iabs(b);
  if (ab != 1) s.i(ab).s(" × ");
  s.s(y);
}

// Coefficients (u, v) avec u·r0 + v·r1 = PGCD, remontée affichée si `show`.
void bezout(int m, int64_t& u, int64_t& v, bool show) {
  ArithWork& w = W();
  if (m <= 1) {
    u = 0;
    v = 1;
    if (show) {
      Line l;
      l.i(w.r[1]).s(" divise ").i(w.r[0]).s(" : ").i(w.r[1]).s(" = 0 × ").i(w.r[0]).s(" + 1 × ").i(w.r[1]);
      emit(Kind::Step, l);
    }
    return;
  }
  int64_t g = w.r[m];
  if (show) {
    emit(Kind::Note, "On écrit chaque reste en fonction des précédents :");
    Packer pk;
    pk.begin(Kind::Step);
    for (int k = 1; k < m; k++) {
      Line l;
      l.i(w.r[k + 1]).s(" = ").i(w.r[k - 1]).s(" - ");
      if (w.q[k] != 1) l.i(w.q[k]).s(" × ");
      l.i(w.r[k]);
      if (m > 6)
        pk.add(l.b);
      else
        emit(Kind::Step, l);
    }
    pk.flush();
    emit(Kind::Note, "Puis on remonte les calculs :");
  }
  int64_t s = 1, t = -w.q[m - 1];
  if (show) {
    Line l, x, y;
    x.i(w.r[m - 2]);
    y.i(w.r[m - 1]);
    l.i(g).s(" = ");
    putComb(l, s, x.b, t, y.b);
    emit(Kind::Step, l);
  }
  for (int j = m - 1; j >= 2 && !failed(); j--) {
    int64_t s2 = t, t2 = add64(s, mul64(-t, w.q[j - 1]));
    if (show) {
      Line l, x, y, sub, x2;
      x.i(w.r[j - 1]);
      sub.c('(').i(w.r[j - 2]).s(" - ");
      if (w.q[j - 1] != 1) sub.i(w.q[j - 1]).s(" × ");
      sub.i(w.r[j - 1]).c(')');
      x2.i(w.r[j - 2]);
      l.i(g).s(" = ");
      putComb(l, s, x.b, t, sub.b);
      l.s(" = ");
      putComb(l, s2, x2.b, t2, x.b);
      emit(Kind::Step, l);
    }
    s = s2;
    t = t2;
  }
  u = s;
  v = t;
}

// Coefficients de Bézout de (a, b) quelconques non tous deux nuls (silencieux).
int64_t bezoutAny(int64_t a, int64_t b, int64_t& u, int64_t& v) {
  int64_t A = iabs(a), B = iabs(b);
  if (B == 0) {
    u = a < 0 ? -1 : 1;
    v = 0;
    return A;
  }
  if (A == 0) {
    u = 0;
    v = b < 0 ? -1 : 1;
    return B;
  }
  bool swap = A < B;
  int m = swap ? euclid(B, A) : euclid(A, B);
  int64_t s, t;
  bezout(m, s, t, false);
  int64_t g = W().r[m];
  u = swap ? t : s;
  v = swap ? s : t;
  if (a < 0) u = -u;
  if (b < 0) v = -v;
  return g;
}

// ---------------------------------------------------------------- un entier
struct Fact {
  int64_t p[16];
  int e[16];
  int n;
};

void factorize(int64_t n, Fact& f, bool show) {
  f.n = 0;
  int64_t m = n;
  for (int64_t p = 2; p <= m / p && !failed(); p += (p == 2 ? 1 : 2)) {
    if (m % p) continue;
    int e = 0;
    Packer pk;
    pk.begin(Kind::Step);
    while (m % p == 0) {
      Line l;
      l.i(m).s(" ÷ ").i(p).s(" = ").i(m / p);
      m /= p;
      e++;
      if (show) pk.add(l.b);
    }
    if (show) pk.flush();
    if (f.n < 16) {
      f.p[f.n] = p;
      f.e[f.n++] = e;
    }
  }
  if (m > 1 && f.n < 16) {
    if (show && m != n) {
      Line l;
      l.i(m).s(" est premier (aucun diviseur premier ≤ √").i(m).s(")");
      emit(Kind::Step, l);
    }
    f.p[f.n] = m;
    f.e[f.n++] = 1;
  }
}

void putFact(Str& s, const Fact& f) {
  for (int i = 0; i < f.n; i++) {
    if (i) s.s(" × ");
    putPow(s, f.p[i], f.e[i]);
  }
}

void studyNumber(int64_t n) {
  int64_t a = iabs(n);
  if (a == 0) {
    emit(Kind::Result, "0 est divisible par tous les entiers");
    emit(Kind::Note, "0 n'est pas premier et n'a pas de décomposition en facteurs premiers.");
    return;
  }
  if (a == 1) {
    emit(Kind::Result, "1 n'est pas un nombre premier");
    emit(Kind::Note, "Son seul diviseur positif est 1.");
    return;
  }
  if (a > kFactorMax) {
    fail("Nombre trop grand (10^12 au plus)");
    return;
  }
  Fact f;
  bool prime = isPrime(a);
  emit(Kind::Title, "Nombre premier ?");
  {
    int64_t r = isqrt64(a);
    Line l;
    l.s("√").i(a).s(" ≈ ");
    putDouble(l, dsqrt((double)a), 2);
    l.s(" : on teste les nombres premiers ≤ ").i(r);
    emit(Kind::Step, l);
  }
  if (prime) {
    Line l;
    int64_t r = isqrt64(a);
    if (r < 2) {
      l.s("Aucun nombre premier à tester");
    } else if (r <= 23) {
      l.s("Aucun ne divise ").i(a).s(" : ");
      bool first = true;
      for (int64_t p = 2; p <= r; p++)
        if (isPrime(p)) {
          l.s(first ? "" : ", ").i(p);
          first = false;
        }
    } else {
      l.s("Aucun nombre premier ≤ ").i(r).s(" ne divise ").i(a);
    }
    emit(Kind::Step, l);
    Line res;
    res.i(a).s(" est un nombre premier");
    emit(Kind::Result, res);
  } else {
    int64_t p = 2;
    while (a % p) p++;
    Line l;
    l.i(a).s(" est divisible par ").i(p).s(" : il n'est pas premier");
    emit(Kind::Step, l);
  }
  emit(Kind::Title, "Décomposition en facteurs premiers");
  factorize(a, f, !prime);
  Line res;
  if (n < 0) res.i(n).s(" = -").s(f.n > 1 || f.e[0] > 1 ? "(" : "");
  else res.i(a).s(" = ");
  putFact(res, f);
  if (n < 0 && (f.n > 1 || f.e[0] > 1)) res.c(')');
  emit(Kind::Result, res);
  // Diviseurs.
  emit(Kind::Title, "Diviseurs positifs");
  int64_t count = 1;
  Line cl;
  for (int i = 0; i < f.n; i++) {
    cl.c('(').i(f.e[i]).s(" + 1)");
    count *= f.e[i] + 1;
  }
  if (f.n > 1) {
    cl.s(" = ").i(count);
  } else {
    cl.init(cl.mem, sizeof cl.mem);
    cl.i(f.e[0]).s(" + 1 = ").i(count);
  }
  cl.s(" diviseurs positifs");
  emit(Kind::Note, "Nombre de diviseurs : produit des (exposant + 1)");
  emit(Kind::Step, cl);
  if (count > ArithWork::kDivisors) {
    emit(Kind::Note, "Trop de diviseurs pour les lister.");
  } else {
    ArithWork& w = W();
    int nd = 1;
    w.div[0] = 1;
    for (int i = 0; i < f.n; i++) {
      int base = nd;
      int64_t pk = 1;
      for (int e = 1; e <= f.e[i]; e++) {
        pk *= f.p[i];
        for (int j = 0; j < base && nd < ArithWork::kDivisors; j++) w.div[nd++] = w.div[j] * pk;
      }
    }
    for (int i = 1; i < nd; i++)
      for (int j = i; j > 0 && w.div[j - 1] > w.div[j]; j--) {
        int64_t t = w.div[j];
        w.div[j] = w.div[j - 1];
        w.div[j - 1] = t;
      }
    Packer pk;
    pk.begin(Kind::Step, 90);
    for (int i = 0; i < nd; i++) {
      Line l;
      l.i(w.div[i]);
      pk.add(l.b, ", ");
    }
    pk.flush();
  }
  Line rc;
  rc.i(a).s(" a ").i(count).s(" diviseurs positifs");
  emit(Kind::Result, rc);
}

// ---------------------------------------------------------------- deux entiers
void gcdTool(int64_t a, int64_t b) {
  int64_t A = iabs(a), B = iabs(b);
  if (A == 0 && B == 0) {
    fail("PGCD(0 ; 0) n'est pas défini");
    return;
  }
  Line name;
  name.c('(').i(a).s(" ; ").i(b).c(')');
  emit(Kind::Title, "PGCD par l'algorithme d'Euclide");
  if (a < 0 || b < 0) {
    Line l;
    l.s("PGCD").s(name.b).s(" = PGCD(").i(A).s(" ; ").i(B).c(')');
    emit(Kind::Step, l);
  }
  if (A == 0 || B == 0) {
    Line l;
    l.s("PGCD").s(name.b).s(" = ").i(A + B);
    emit(Kind::Note, "Tout entier divise 0.");
    emit(Kind::Result, l);
    return;
  }
  bool swap = A < B;
  int64_t X = swap ? B : A, Y = swap ? A : B;
  int m = euclid(X, Y);
  int64_t g = W().r[m];
  emitEuclid(m, false);
  emit(Kind::Note, "Le PGCD est le dernier reste non nul.");
  Line res;
  res.s("PGCD").s(name.b).s(" = ").i(g);
  emit(Kind::Result, res);
  if (g == 1) {
    Line l;
    l.i(a).s(" et ").i(b).s(" sont premiers entre eux.");
    emit(Kind::Note, l);
  }
  // PPCM.
  emit(Kind::Title, "PPCM");
  {
    Line l;
    l.s("PPCM").s(name.b).s(" = ").i(A).s(" × ").i(B).s(" / ").i(g);
    emit(Kind::Step, l);
    Attempt t;
    t.begin();
    int64_t p = mul64(A / g, B);
    if (t.end()) {
      emit(Kind::Note, "PPCM trop grand pour être calculé exactement.");
    } else {
      Line r;
      r.s("PPCM").s(name.b).s(" = ").i(p);
      emit(Kind::Result, r);
    }
  }
  // Bézout.
  emit(Kind::Title, "Identité de Bézout (Euclide étendu)");
  int64_t s, t;
  bezout(m, s, t, true);
  if (failed()) return;
  int64_t u = swap ? t : s, v = swap ? s : t;
  if (a < 0) u = -u;
  if (b < 0) v = -v;
  Line chk;
  chk.i(a).s(" × ");
  putParenNeg(chk, u);
  chk.s(" + ").i(b).s(" × ");
  putParenNeg(chk, v);
  chk.s(" = ").i(g);
  emit(Kind::Step, chk);
  Line r;
  r.i(a).s("u + ");
  putParenNeg(r, b);
  r.s("v = ").i(g).s(" avec u = ").i(u).s(", v = ").i(v);
  emit(Kind::Result, r);
  if (g == 1)
    emit(Kind::Note, "Théorème de Bézout : a et b sont premiers entre eux si et seulement si au + bv = 1 a des solutions.");
}

// « 3x + 2y » (coefficients entiers, 1 omis).
void putLinear(Str& s, int64_t a, char x, int64_t b, char y) {
  bool first = true;
  if (a) {
    if (a == -1)
      s.c('-');
    else if (a != 1)
      s.i(a);
    s.c(x);
    first = false;
  }
  if (b) {
    if (!first) s.s(b < 0 ? " - " : " + ");
    else if (b < 0) s.c('-');
    int64_t ab = iabs(b);
    if (ab != 1) s.i(ab);
    s.c(y);
    first = false;
  }
  if (first) s.c('0');
}

// « x - 1 », « y + 5 », « x ».
void putShift(Str& s, char x, int64_t v) {
  s.c(x);
  if (v) s.s(v > 0 ? " - " : " + ").i(iabs(v));
}

// « 1 + 2k », « -2k », « 3 - k ».
void putGeneral(Str& s, int64_t x0, int64_t k) {
  if (x0) s.i(x0);
  if (k) {
    if (x0)
      s.s(k < 0 ? " - " : " + ");
    else if (k < 0)
      s.c('-');
    if (iabs(k) != 1) s.i(iabs(k));
    s.c('k');
  } else if (!x0) {
    s.c('0');
  }
}

// ax + by = c en nombres entiers.
void diophantine(int64_t a, int64_t b, int64_t c, char x, char y) {
  emit(Kind::Title, "Équation en nombres entiers");
  Line eq;
  putLinear(eq, a, x, b, y);
  eq.s(" = ").i(c);
  emit(Kind::Step, eq);
  if (a == 0 || b == 0) {
    int64_t k = a ? a : b;
    char v = a ? x : y, other = a ? y : x;
    Line r;
    if (c % k) {
      r.i(k).s(" ne divise pas ").i(c).s(" : aucune solution entière");
    } else {
      r.c(v).s(" = ").i(c / k);
      if (y != x) r.s(", ").c(other).s(" entier quelconque");
    }
    emit(Kind::Result, r);
    return;
  }
  int64_t A = iabs(a), B = iabs(b);
  bool swap = A < B;
  int m = swap ? euclid(B, A) : euclid(A, B);
  int64_t d = W().r[m];
  {
    Line l;
    l.s("PGCD(").i(a).s(" ; ").i(b).s(") = ").i(d);
    if (m > 1) emitEuclid(m, true);
    emit(Kind::Step, l);
  }
  if (c % d) {
    Line r;
    r.i(d).s(" ne divise pas ").i(c).s(" : aucune solution entière");
    emit(Kind::Result, r);
    return;
  }
  int64_t a1 = a / d, b1 = b / d, c1 = c / d;
  if (d > 1) {
    Line l;
    l.i(d).s(" divise ").i(c).s(" : on divise par ").i(d).s(" : ");
    putLinear(l, a1, x, b1, y);
    l.s(" = ").i(c1);
    emit(Kind::Step, l);
  }
  int64_t u, v;
  bezoutAny(a1, b1, u, v);
  {
    Line l;
    l.s("Bézout : ");
    putParenNeg(l, a1);
    l.s(" × ");
    putParenNeg(l, u);
    l.s(" + ");
    putParenNeg(l, b1);
    l.s(" × ");
    putParenNeg(l, v);
    l.s(" = 1");
    emit(Kind::Step, l);
  }
  int64_t x0 = mul64(u, c1), y0 = mul64(v, c1);
  if (failed()) return;
  if (c1 != 1) {
    Line l;
    l.s("On multiplie par ").i(c1).s(" : ");
    putParenNeg(l, a1);
    l.s(" × ");
    putParenNeg(l, x0);
    l.s(" + ");
    putParenNeg(l, b1);
    l.s(" × ");
    putParenNeg(l, y0);
    l.s(" = ").i(c1);
    emit(Kind::Step, l);
  }
  // Solution particulière la plus simple : 0 ≤ x₀ < |b1|.
  int64_t xr = modn(x0, iabs(b1));
  int64_t yr = (c1 - mul64(a1, xr)) / b1;
  if (failed()) return;
  {
    Line l;
    l.s(xr != x0 ? "Solution particulière plus simple : (" : "Solution particulière : (");
    putIndexed(l, x, 0);
    l.s(" ; ");
    putIndexed(l, y, 0);
    l.s(") = (").i(xr).s(" ; ").i(yr).c(')');
    emit(Kind::Step, l);
    x0 = xr;
    y0 = yr;
  }
  {
    Line l;
    l.s("Par différence : ");
    if (a1 == -1) l.c('-');
    else if (a1 != 1) l.i(a1);
    bool pa = a1 != 1 && x0 != 0, pb = b1 != -1 && y0 != 0;
    if (pa) l.c('(');
    putShift(l, x, x0);
    if (pa) l.c(')');
    l.s(" = ");
    if (b1 == 1) l.c('-');
    else if (b1 != -1) l.i(-b1);
    if (pb) l.c('(');
    putShift(l, y, y0);
    if (pb) l.c(')');
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.i(iabs(a1)).s(" et ").i(iabs(b1)).s(" sont premiers entre eux : d'après le théorème de Gauss, ").i(iabs(b1));
    l.s(" divise ");
    putShift(l, x, x0);
    emit(Kind::Note, l);
  }
  {
    Line l;
    putShift(l, x, x0);
    l.s(" = ");
    putGeneral(l, 0, b1);
    l.s(" donc ");
    putShift(l, y, y0);
    l.s(" = ");
    putGeneral(l, 0, -a1);
    emit(Kind::Step, l);
  }
  Line r;
  r.c(x).s(" = ");
  putGeneral(r, x0, b1);
  r.s(", ").c(y).s(" = ");
  putGeneral(r, y0, -a1);
  r.s(", ").s(kIntK);
  emit(Kind::Result, r);
  emit(Kind::Note, "Réciproquement, ces couples sont bien solutions.");
}

// ---------------------------------------------------------------- modulo n
void euclideanDivision(int64_t a, int64_t m) {
  emit(Kind::Title, "Division euclidienne");
  int64_t r = modn(a, m), q = (a - r) / m;
  Line l;
  l.i(a).s(" = ").i(q).s(" × ").i(m).s(" + ").i(r);
  if (l.n < 50) l.s(" avec 0 ≤ ").i(r).s(" < ").i(m);
  emit(Kind::Step, l);
  Line res, lhs;
  lhs.i(a);
  putCong(res, lhs.b, r, m);
  emit(Kind::Result, res);
  Line n;
  n.s("Le reste de la division de ").i(a).s(" par ").i(m).s(" est ").i(r).c('.');
  if (n.n > 100) {
    n.init(n.mem, sizeof n.mem);
    n.s("Le reste est ").i(r).c('.');
  }
  emit(Kind::Note, n);
}

void modPower(int64_t base, int64_t e, int64_t m) {
  emit(Kind::Title, "Puissance modulo n");
  Line pw;
  putPow(pw, base, e);
  int64_t b = modn(base, m);
  if (b != base) {
    Line l, lhs;
    lhs.i(base);
    putCong(l, lhs.b, b, m);
    l.s(" donc ").s(pw.b).s(kCong);
    putPow(l, b, e);
    putModTail(l, m);
    emit(Kind::Step, l);
  }
  Line res;
  if (e == 0 || b == 0 || b == 1) {
    putCong(res, pw.b, e == 0 ? 1 % m : b, m);
    emit(Kind::Result, res);
    return;
  }
  // Période : plus petite puissance de b congrue à 1 (jusqu'à 12).
  int period = 0;
  uint64_t pk = 1;
  for (int k = 1; k <= 24; k++) {
    pk = mulmod(pk, (uint64_t)b, (uint64_t)m);
    if (pk == 1) {
      period = k;
      break;
    }
  }
  bool prime = m <= kFactorMax && isPrime(m);
  int64_t e2 = e;  // exposant restant après réduction
  Line pwb;        // puissance après réduction de la base
  putPow(pwb, b, e);
  if (period >= 2 && e >= period) {
    Line l;
    l.s("On cherche une puissance de ").i(b).s(" congrue à 1 modulo ").i(m).s(" :");
    emit(Kind::Note, l);
    Packer pkr;
    pkr.begin(Kind::Step);
    uint64_t v = 1;
    for (int k = 1; k <= period; k++) {
      v = mulmod(v, (uint64_t)b, (uint64_t)m);
      if (period > 12 && k < period) continue;
      Line t, p;
      putPow(p, b, k);
      putCong(t, p.b, (int64_t)v, m);
      if (period > 12) t.s(" (de proche en proche)");
      pkr.add(t.b);
    }
    pkr.flush();
    int64_t q = e / period, r = e % period;
    Line d;
    d.i(e).s(" = ").i(period).s(" × ").i(q).s(" + ").i(r).s(" donc ").s(pwb.b).s(" = (");
    putPow(d, b, period);
    d.s(")^").i(q);
    if (r) {
      d.s(" × ");
      putPow(d, b, r);
    }
    emit(Kind::Step, d);
    Line c;
    c.s(pwb.b).s(kCong).s("1^").i(q);
    if (r) {
      c.s(" × ");
      putPow(c, b, r);
    }
    putModTail(c, m);
    emit(Kind::Step, c);
    e2 = r;
    if (prime) {
      Line n;
      n.s("Remarque : ").i(m).s(" est premier, le petit théorème de Fermat donne aussi ");
      putPow(n, b, m - 1);
      n.s(kCong).s("1");
      putModTail(n, m);
      emit(Kind::Note, n);
    }
  } else if (prime && e >= m - 1) {
    Line n;
    n.i(m).s(" est premier et ne divise pas ").i(b).s(" : ");
    putPow(n, b, m - 1);
    n.s(kCong).s("1");
    putModTail(n, m);
    emit(Kind::Note, n);
    emit(Kind::Note, "(petit théorème de Fermat)");
    int64_t q = e / (m - 1), r = e % (m - 1);
    Line d;
    d.i(e).s(" = ").i(m - 1).s(" × ").i(q).s(" + ").i(r).s(" donc ").s(pwb.b).s(kCong);
    putPow(d, b, r);
    putModTail(d, m);
    emit(Kind::Step, d);
    e2 = r;
  }
  // Fin du calcul : directement si c'est petit, sinon exponentiation rapide.
  int64_t direct = 1;
  bool small = true;
  for (int64_t k = 0; k < e2 && small; k++)
    if (__builtin_mul_overflow(direct, b, &direct) || direct > 1000000000000000LL) small = false;
  uint64_t result = powmod((uint64_t)b, (uint64_t)e2, (uint64_t)m);
  if (e2 >= 2 && small) {
    Line l;
    putPow(l, b, e2);
    l.s(" = ").i(direct).s(" = ").i(direct / m).s(" × ").i(m).s(" + ").i((int64_t)result);
    emit(Kind::Step, l);
  } else if (e2 >= 2) {
    emit(Kind::Note, "Exponentiation rapide : carrés successifs modulo n");
    Line dec;
    int bits = 0;
    for (int bit = 62; bit >= 0; bit--) bits += (int)((e2 >> bit) & 1);
    dec.i(e2);
    if (bits <= 6) {
      dec.s(" = ");
      bool first = true;
      for (int bit = 62; bit >= 0; bit--)
        if ((e2 >> bit) & 1) {
          if (!first) dec.s(" + ");
          dec.i((int64_t)1 << bit);
          first = false;
        }
    } else {
      dec.s(" s'écrit ");
      bool lead = false;
      for (int bit = 62; bit >= 0; bit--) {
        bool on = (e2 >> bit) & 1;
        if (on) lead = true;
        if (lead) dec.c(on ? '1' : '0');
      }
      dec.s(" en base 2");
    }
    emit(Kind::Step, dec);
    emit(Kind::Note, "Carrés successifs, puis produit de ceux des chiffres 1 :");
    Packer pk;
    pk.begin(Kind::Step);
    uint64_t sq = (uint64_t)b;
    for (int bit = 0; ((int64_t)1 << bit) <= e2 && bit < 63; bit++) {
      if (bit == 10 && ((int64_t)1 << 11) <= e2) {
        pk.add("…");
        break;
      }
      Line t, p;
      putPow(p, b, (int64_t)1 << bit);
      putCong(t, p.b, (int64_t)sq, m);
      pk.add(t.b);
      sq = mulmod(sq, sq, (uint64_t)m);
    }
    pk.flush();
  }
  putCong(res, pw.b, (int64_t)result, m);
  emit(Kind::Result, res);
  Line n;
  n.s("Le reste de la division de ").s(pw.b).s(" par ").i(m).s(" est ").i((int64_t)result).c('.');
  emit(Kind::Note, n);
}

void modInverse(int64_t a, int64_t m) {
  emit(Kind::Title, "Inverse modulo n");
  int64_t b = modn(a, m);
  if (b != a) {
    Line l, lhs;
    lhs.i(a);
    putCong(l, lhs.b, b, m);
    emit(Kind::Step, l);
  }
  int64_t g = b == 0 ? m : gcd64(b, m);
  if (g != 1) {
    Line r;
    r.i(a).s(" n'a pas d'inverse modulo ").i(m).s(" : PGCD(").i(a).s(" ; ").i(m).s(") = ").i(g);
    emit(Kind::Result, r);
    emit(Kind::Note, "a a un inverse modulo n si et seulement si a et n sont premiers entre eux.");
    return;
  }
  int64_t inv = 1;
  if (b != 1) {
    int mm = euclid(m, b);
    emit(Kind::Note, "Algorithme d'Euclide étendu :");
    emitEuclid(mm, true);
    int64_t s, t;
    bezout(mm, s, t, false);
    Line l;
    l.s("Bézout : ").i(m).s(" × ");
    putParenNeg(l, s);
    l.s(" + ").i(b).s(" × ");
    putParenNeg(l, t);
    l.s(" = 1");
    emit(Kind::Step, l);
    inv = modn(t, m);
    Line d, lhs;
    lhs.i(b).s(" × ");
    putParenNeg(lhs, t);
    putCong(d, lhs.b, 1, m);
    if (inv != t) {
      d.s(" et ").i(t).s(kCong).i(inv);
      putModTail(d, m);
    }
    emit(Kind::Step, d);
  }
  Line r;
  r.s("L'inverse de ").i(a).s(" modulo ").i(m).s(" est ").i(inv);
  emit(Kind::Result, r);
  Attempt t;
  t.begin();
  int64_t p = mul64(b, inv);
  if (!t.end()) {
    Line v;
    v.s("Vérification : ").i(b).s(" × ").i(inv).s(" = ").i(p).s(" = ").i(p / m).s(" × ").i(m).s(" + 1");
    emit(Kind::Note, v);
  }
}

void congruence(int64_t A, int64_t B, char x, int64_t m) {
  emit(Kind::Title, "Congruence");
  int64_t Ar = modn(A, m), Br = modn(B, m);
  {
    Line l, lhs;
    putLinear(lhs, Ar, x, 0, x);
    putCong(l, lhs.b, Br, m);
    emit(Kind::Step, l);
  }
  Line res;
  if (Ar == 0) {
    if (Br == 0) {
      res.s("Tout entier ").c(x).s(" convient");
    } else {
      res.s("Aucune solution : 0 n'est pas congru à ").i(Br);
    }
    emit(Kind::Result, res);
    return;
  }
  int64_t g = gcd64(Ar, m);
  if (Br % g) {
    res.s("Aucune solution : PGCD(").i(Ar).s(" ; ").i(m).s(") = ").i(g).s(" ne divise pas ").i(Br);
    emit(Kind::Result, res);
    return;
  }
  int64_t m1 = m / g, A1 = Ar / g, B1 = Br / g;
  if (g > 1) {
    Line l, lhs;
    l.s("PGCD(").i(Ar).s(" ; ").i(m).s(") = ").i(g).s(" divise ").i(Br).s(" : on divise par ").i(g).s(" : ");
    putLinear(lhs, A1, x, 0, x);
    putCong(l, lhs.b, B1, m1);
    emit(Kind::Step, l);
  }
  if (m1 == 1) {
    res.s("Tout entier ").c(x).s(" convient");
    emit(Kind::Result, res);
    return;
  }
  int64_t x0 = B1 % m1;
  if (A1 % m1 != 1) {
    int64_t u, v;
    bezoutAny(A1, m1, u, v);
    int64_t inv = modn(u, m1);
    Attempt t;
    t.begin();
    int64_t p = mul64(A1, inv);
    Line l;
    l.i(A1).s(" × ").i(inv);
    if (!t.end()) l.s(" = ").i(p);
    l.s(kCong).s("1");
    putModTail(l, m1);
    l.s(" : ").i(inv).s(" est un inverse de ").i(A1).s(" modulo ").i(m1);
    emit(Kind::Step, l);
    x0 = (int64_t)mulmod((uint64_t)inv, (uint64_t)B1, (uint64_t)m1);
    t.begin();
    int64_t q = mul64(inv, B1);
    Line s;
    s.s("On multiplie par ").i(inv).s(" : ").c(x).s(kCong).i(inv).s(" × ").i(B1);
    if (!t.end() && q != x0) s.s(" = ").i(q).s(kCong).i(x0);
    putModTail(s, m1);
    emit(Kind::Step, s);
  }
  Line lhs;
  lhs.c(x);
  putCong(res, lhs.b, x0, m1);
  emit(Kind::Result, res);
  Line gen;
  gen.c(x).s(" = ").i(x0).s(" + ").i(m1).s("k, ").s(kIntK);
  emit(Kind::Result, gen);
  if (g > 1 && g <= 8) {
    Line l;
    l.s("Modulo ").i(m).s(" : ").c(x).s(kCong);
    for (int64_t k = 0; k < g; k++) l.s(k ? ", " : "").i(x0 + k * m1);
    putModTail(l, m);
    emit(Kind::Note, l);
  }
}

}  // namespace

void toolArithmetic(const char* input) {
  s_nl = 0;
  s_depth = 0;
  Cur c = {input ? input : "", 0};
  if (c.end()) {
    fail("Saisie vide : voir les exemples");
    return;
  }
  Lin L;
  if (!sum(c, L)) return;
  if (c.eat(',') || c.eat(';')) {
    Lin R2;
    if (!sum(c, R2)) return;
    if (!c.end()) {
      fail("Deux nombres au plus : a,b");
      return;
    }
    if (!lconst(L) || !lconst(R2)) {
      fail("PGCD : deux nombres entiers (ex. 252,198)");
      return;
    }
    if (!usable(L) || !usable(R2)) return;
    gcdTool(L.c, R2.c);
    return;
  }
  bool hasEq = false;
  Lin Rr = lnum(0);
  if (c.eat('=')) {
    hasEq = true;
    if (!sum(c, Rr)) return;
  }
  bool hasMod = false;
  Lin M = lnum(0);
  if (c.eat('[')) {
    if (!sum(c, M)) return;
    if (!c.eat(']')) {
      fail("Crochet fermant ] manquant");
      return;
    }
    hasMod = true;
  } else if (c.word("mod")) {
    if (!sum(c, M)) return;
    hasMod = true;
  }
  if (!c.end()) {
    fail("Saisie non reconnue : voir les exemples");
    return;
  }
  if (hasMod) {
    if (!lconst(M) || !usable(M)) {
      if (!failed()) fail("Le modulo doit être un entier");
      return;
    }
    int64_t m = M.c;
    if (m < 2 || m > kModMax) {
      fail(m < 2 ? "Le modulo doit être un entier ≥ 2" : kErrBig);
      return;
    }
    if (!hasEq) {
      if (!lconst(L)) {
        fail("Congruence : ajouter « = » (ex. 3x=4[7])");
        return;
      }
      if (L.pw && L.exp == -1) {
        modInverse(L.base, m);
      } else if (L.pw && L.exp >= 0) {
        modPower(L.base, L.exp, m);
      } else {
        if (!usable(L)) return;
        euclideanDivision(L.c, m);
      }
      return;
    }
    Lin D = lcomb(L, Rr, -1);
    if (failed()) return;
    if (s_nl > 1) {
      fail("Une seule inconnue dans une congruence");
      return;
    }
    if (s_nl == 0) {
      emit(Kind::Title, "Congruence");
      Line l;
      int64_t d = D.c;
      if (d % m == 0)
        l.s("Vrai : ").i(m).s(" divise ").i(d);
      else
        l.s("Faux : ").i(d).s(" n'est pas un multiple de ").i(m);
      emit(Kind::Note, "a et b sont congrus modulo n si n divise a - b.");
      emit(Kind::Result, l);
      return;
    }
    congruence(D.k[0], -D.c, s_letters[0], m);
    return;
  }
  if (hasEq) {
    Lin D = lcomb(L, Rr, -1);
    if (failed()) return;
    if (s_nl == 0) {
      fail("Inconnues attendues (ex. 6x+4y=10)");
      return;
    }
    char x = s_letters[0], y = s_nl > 1 ? s_letters[1] : s_letters[0];
    diophantine(D.k[0], D.k[1], -D.c, x, y);
    return;
  }
  if (!lconst(L)) {
    fail("Équation attendue : ajouter = (ex. 6x+4y=10)");
    return;
  }
  if (!usable(L)) return;
  studyNumber(L.c);
}

}  // namespace lw::math::p3
