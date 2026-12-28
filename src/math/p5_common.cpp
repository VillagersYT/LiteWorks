// Phase 5 : briques communes (polynômes en une lettre, fractions
// rationnelles, expressions affines, matrices, arguments de commande).
#include "math/p5_common.h"

#include <string.h>

#include "math/p3_common.h"
#include "math/p4_common.h"

namespace lw::math::p5 {

// ---------------------------------------------------------------- RPoly

void rpZero(RPoly& p) { p.deg = -1; }
void rpConst(RPoly& p, Rat c) {
  p.deg = 0;
  p.c[0] = c;
  rpNorm(p);
}
void rpX(RPoly& p) {
  p.deg = 1;
  p.c[0] = R(0);
  p.c[1] = R(1);
}
void rpNorm(RPoly& p) {
  while (p.deg >= 0 && p.c[p.deg].n == 0) p.deg--;
}

static Rat coef(const RPoly& p, int k) { return k <= p.deg && k >= 0 ? p.c[k] : R(0); }

void rpAdd(RPoly& r, const RPoly& a, const RPoly& b) {
  int d = a.deg > b.deg ? a.deg : b.deg;
  RPoly t;
  t.deg = d;
  for (int k = 0; k <= d; k++) t.c[k] = radd(coef(a, k), coef(b, k));
  rpNorm(t);
  r = t;
}

void rpSub(RPoly& r, const RPoly& a, const RPoly& b) {
  int d = a.deg > b.deg ? a.deg : b.deg;
  RPoly t;
  t.deg = d;
  for (int k = 0; k <= d; k++) t.c[k] = rsub(coef(a, k), coef(b, k));
  rpNorm(t);
  r = t;
}

void rpMul(RPoly& r, const RPoly& a, const RPoly& b) {
  RPoly t;
  if (a.deg < 0 || b.deg < 0) {
    rpZero(r);
    return;
  }
  if (a.deg + b.deg > kDeg) {
    fail("Degré trop grand");
    rpZero(r);
    return;
  }
  t.deg = a.deg + b.deg;
  for (int k = 0; k <= t.deg; k++) t.c[k] = R(0);
  for (int i = 0; i <= a.deg; i++)
    for (int j = 0; j <= b.deg; j++) t.c[i + j] = radd(t.c[i + j], rmul(a.c[i], b.c[j]));
  rpNorm(t);
  r = t;
}

void rpScale(RPoly& p, Rat k) {
  for (int i = 0; i <= p.deg; i++) p.c[i] = rmul(p.c[i], k);
  rpNorm(p);
}

void rpDivMod(const RPoly& a, const RPoly& b, RPoly& q, RPoly& r) {
  RPoly rr = a, qq;
  rpZero(qq);
  if (b.deg < 0) {
    fail(kErrDivZero);
    q = qq;
    r = rr;
    return;
  }
  if (a.deg >= b.deg) {
    qq.deg = a.deg - b.deg;
    for (int k = 0; k <= qq.deg; k++) qq.c[k] = R(0);
  }
  while (rr.deg >= b.deg && !failed()) {
    int k = rr.deg - b.deg;
    Rat f = rdiv(rr.c[rr.deg], b.c[b.deg]);
    qq.c[k] = f;
    for (int i = 0; i <= b.deg; i++) rr.c[i + k] = rsub(rr.c[i + k], rmul(f, b.c[i]));
    rr.c[rr.deg] = R(0);
    rpNorm(rr);
  }
  rpNorm(qq);
  q = qq;
  r = rr;
}

Rat rpEval(const RPoly& p, Rat x) {
  Rat v = R(0);
  for (int k = p.deg; k >= 0; k--) v = radd(rmul(v, x), p.c[k]);
  return v;
}

double rpEvalD(const RPoly& p, double x) {
  double v = 0;
  for (int k = p.deg; k >= 0; k--) v = v * x + rdouble(p.c[k]);
  return v;
}

void rpDeriv(RPoly& d, const RPoly& p) {
  RPoly t;
  t.deg = p.deg - 1;
  if (t.deg < 0) t.deg = -1;
  for (int k = 1; k <= p.deg; k++) t.c[k - 1] = rmul(p.c[k], R(k));
  rpNorm(t);
  d = t;
}

bool rpEq(const RPoly& a, const RPoly& b) {
  if (a.deg != b.deg) return false;
  for (int k = 0; k <= a.deg; k++)
    if (!req(a.c[k], b.c[k])) return false;
  return true;
}

int rpTerms(const RPoly& p) {
  int n = 0;
  for (int k = 0; k <= p.deg; k++)
    if (p.c[k].n) n++;
  return n;
}

void rpPut(Str& s, const RPoly& p, char var) {
  if (p.deg < 0) {
    s.c('0');
    return;
  }
  char saved = g_vars[0];
  int savedCount = g_varCount;
  setSingleVar(var);
  bool first = true;
  for (int k = p.deg; k >= 0; k--) {
    Rat c = p.c[k];
    if (c.n == 0) continue;
    if (first) {
      putMono(s, c, k ? expOf(0, k) : 0);
    } else {
      s.s(c.n < 0 ? " - " : " + ");
      putTermAbs(s, rabs(c), k ? expOf(0, k) : 0);
    }
    first = false;
  }
  g_vars[0] = saved;
  g_varCount = savedCount;
}

void rpPutP(Str& s, const RPoly& p, char var) {
  bool par = rpTerms(p) >= 2;
  if (par) s.c('(');
  rpPut(s, p, var);
  if (par) s.c(')');
}

void rpPutIn(Str& s, const RPoly& p, char var) {
  if (p.deg < 0) {
    s.c('0');
    return;
  }
  bool first = true;
  for (int k = p.deg; k >= 0; k--) {
    Rat c = p.c[k];
    if (c.n == 0) continue;
    if (c.n < 0)
      s.c('-');
    else if (!first)
      s.c('+');
    first = false;
    int64_t an = c.n < 0 ? -c.n : c.n;
    if (k == 0) {
      s.i(an);
    } else {
      if (an != 1) s.i(an);
      s.c(var);
      if (k > 1) s.c('^').i(k);
    }
    if (c.d != 1) s.c('/').i(c.d);
  }
}

// Diviseurs positifs de v (|v| ≤ 10^9) ; nombre trouvé.
static int divisors(int64_t v, int64_t* out, int cap) {
  if (v < 0) v = -v;
  if (v == 0 || v > 1000000000LL) return 0;
  int n = 0;
  for (int64_t d = 1; d * d <= v && n < cap - 1; d++)
    if (v % d == 0) {
      out[n++] = d;
      if (d != v / d) out[n++] = v / d;
    }
  return n;
}

int rpRationalRoots(const RPoly& p0, Rat* roots, int* mult, int cap, RPoly& rest) {
  RPoly p = p0;
  int count = 0;
  rest = p;
  if (p.deg <= 0) return 0;
  // Racine 0.
  int m0 = 0;
  while (p.deg > 0 && p.c[0].n == 0) {
    for (int k = 0; k < p.deg; k++) p.c[k] = p.c[k + 1];
    p.deg--;
    m0++;
  }
  if (m0 && count < cap) {
    roots[count] = R(0);
    mult[count++] = m0;
  }
  // Coefficients entiers.
  int64_t l = 1;
  for (int k = 0; k <= p.deg; k++) l = lcm64(l, p.c[k].d);
  if (failed()) return count;
  int64_t a0 = mul64(p.c[0].n, l / p.c[0].d), an = mul64(p.c[p.deg].n, l / p.c[p.deg].d);
  if (failed()) return count;
  int64_t dp[48], dq[48];
  int np = divisors(a0, dp, 48), nq = divisors(an, dq, 48);
  for (int i = 0; i < np && p.deg > 0; i++)
    for (int j = 0; j < nq && p.deg > 0; j++)
      for (int sgn = -1; sgn <= 1 && p.deg > 0; sgn += 2) {
        Rat r = makeRat(sgn * dp[i], dq[j]);
        bool seen = false;
        for (int k = 0; k < count; k++)
          if (req(roots[k], r)) seen = true;
        if (seen) continue;
        int m = 0;
        while (p.deg > 0 && rpEval(p, r).n == 0 && !failed()) {
          RPoly lin, q, rr;
          lin.deg = 1;
          lin.c[0] = rneg(r);
          lin.c[1] = R(1);
          rpDivMod(p, lin, q, rr);
          p = q;
          m++;
        }
        if (m && count < cap) {
          roots[count] = r;
          mult[count++] = m;
        }
      }
  rest = p;
  // Racines croissantes.
  for (int i = 1; i < count; i++)
    for (int j = i; j > 0 && rcmp(roots[j - 1], roots[j]) > 0; j--) {
      Rat t = roots[j];
      roots[j] = roots[j - 1];
      roots[j - 1] = t;
      int u = mult[j];
      mult[j] = mult[j - 1];
      mult[j - 1] = u;
    }
  return count;
}

// ---------------------------------------------------------------- RFrac

static bool polyToRp(const Poly& P, RPoly& out) {
  rpZero(out);
  for (int i = 0; i < P.n; i++) {
    uint32_t e = P.t[i].e;
    int k = expGet(e, 0);
    if (e != expOf(0, k) && e != 0) return false;
    if (k > kDeg) {
      fail("Degré trop grand");
      return false;
    }
    while (out.deg < k) out.c[++out.deg] = R(0);
    out.c[k] = radd(out.c[k], P.t[i].c);
  }
  rpNorm(out);
  return true;
}

static bool rpPow(RPoly& r, const RPoly& b, int k) {
  RPoly t;
  rpConst(t, R(1));
  for (int i = 0; i < k && !failed(); i++) rpMul(t, t, b);
  r = t;
  return !failed();
}

bool symToFrac(int node, RFrac& out) {
  if (sHasOp(node, S::Exp) || sHasOp(node, S::Ln) || sHasOp(node, S::Sqrt) || sHasOp(node, S::Sin) ||
      sHasOp(node, S::Cos) || sHasOp(node, S::Y) || sHasOp(node, S::Yp))
    return false;
  int c = simp(node);
  if (failed()) return false;
  int16_t terms[24];
  int nt = sTerms(c, terms, 24);
  if (nt <= 0 || nt > 20) return false;
  RFrac acc;
  rpZero(acc.n);
  rpConst(acc.d, R(1));
  int m = pmark();
  for (int i = 0; i < nt && !failed(); i++) {
    Parts pr;
    if (!sSplit(terms[i], pr, true)) {
      prelease(m);
      return false;
    }
    RFrac t;
    if (!polyToRp(*pr.P, t.n)) {
      prelease(m);
      return false;
    }
    rpScale(t.n, pr.c);
    rpConst(t.d, R(1));
    for (int j = 0; j < pr.n && !failed(); j++) {
      if (!pr.poly[j]) {
        prelease(m);
        return false;
      }
      Poly* B = palloc();
      if (!B || !sToPoly(pr.node[j], *B)) {
        prelease(m);
        return false;
      }
      RPoly b, bp;
      if (!polyToRp(*B, b)) {
        prelease(m);
        return false;
      }
      int e = pr.e[j];
      if (!rpPow(bp, b, e < 0 ? -e : e)) break;
      if (e > 0)
        rpMul(t.n, t.n, bp);
      else
        rpMul(t.d, t.d, bp);
    }
    // acc = acc.n/acc.d + t.n/t.d
    if (rpEq(acc.d, t.d)) {
      rpAdd(acc.n, acc.n, t.n);
    } else {
      RPoly a1, a2;
      rpMul(a1, acc.n, t.d);
      rpMul(a2, t.n, acc.d);
      rpAdd(acc.n, a1, a2);
      rpMul(acc.d, acc.d, t.d);
    }
    if (!failed()) rfReduce(acc);
  }
  prelease(m);
  if (failed()) return false;
  out = acc;
  return true;
}

static bool rpGcd(const RPoly& a, const RPoly& b, RPoly& g) {
  RPoly x = a, y = b;
  int guard = 0;
  while (y.deg >= 0 && !failed() && guard++ < 30) {
    RPoly q, r;
    rpDivMod(x, y, q, r);
    x = y;
    y = r;
  }
  if (failed()) return false;
  if (x.deg >= 0) rpScale(x, rdiv(R(1), x.c[x.deg]));
  g = x;
  return true;
}

void rfReduce(RFrac& f) {
  if (f.d.deg < 0) {
    fail(kErrDivZero);
    return;
  }
  if (f.n.deg < 0) {
    rpConst(f.d, R(1));
    return;
  }
  RPoly g;
  Attempt at;
  at.begin();
  bool ok = rpGcd(f.n, f.d, g);
  if (at.end()) ok = false;
  if (ok && g.deg > 0) {
    RPoly q, r;
    rpDivMod(f.n, g, q, r);
    f.n = q;
    rpDivMod(f.d, g, q, r);
    f.d = q;
  }
  // D à coefficients entiers premiers entre eux, dominant > 0.
  int64_t l = 1;
  for (int k = 0; k <= f.d.deg; k++) l = lcm64(l, f.d.c[k].d);
  Rat k = R(l);
  int64_t g2 = 0;
  for (int i = 0; i <= f.d.deg; i++) g2 = gcd64(g2, rmul(f.d.c[i], k).n);
  if (g2 == 0) g2 = 1;
  k = rdiv(k, R(g2));
  if (f.d.c[f.d.deg].n < 0) k = rneg(k);
  rpScale(f.d, k);
  rpScale(f.n, k);
}

void linFactor(RPoly& f, Rat root) {
  f.deg = 1;
  f.c[1] = R(root.d);
  f.c[0] = R(-root.n);
}

void putLinFactor(Str& s, Rat root, char var, bool paren) {
  if (root.n == 0) {
    s.c(var);
    return;
  }
  if (paren) s.c('(');
  if (root.d != 1) s.i(root.d);
  s.c(var).s(root.n > 0 ? " - " : " + ");
  s.i(root.n > 0 ? root.n : -root.n);
  if (paren) s.c(')');
}

// ---------------------------------------------------------------- affines

int LinVars::index(char c, bool add) {
  for (int i = 0; i < n; i++)
    if (v[i] == c) return i;
  if (!add) return -1;
  if (n >= kLinVars) {
    fail("Trop d'inconnues (4 au plus)");
    return -1;
  }
  v[n] = c;
  return n++;
}

namespace {

struct LinParser {
  const char* s;
  const char* end;
  LinVars* vars;
  int depth;
  char peek() {
    while (s < end && *s == ' ') s++;
    return s < end ? *s : 0;
  }
  bool sum(LinX& out);
  bool term(LinX& out);
  bool factor(LinX& out);
};

bool isConst(const LinX& a) {
  for (int i = 0; i < kLinVars; i++)
    if (a.k[i].n) return false;
  return true;
}

void linZero(LinX& a) {
  a.c = R(0);
  for (int i = 0; i < kLinVars; i++) a.k[i] = R(0);
}

void linScale(LinX& a, Rat k) {
  a.c = rmul(a.c, k);
  for (int i = 0; i < kLinVars; i++) a.k[i] = rmul(a.k[i], k);
}

void linAdd(LinX& a, const LinX& b, int sign) {
  a.c = sign > 0 ? radd(a.c, b.c) : rsub(a.c, b.c);
  for (int i = 0; i < kLinVars; i++) a.k[i] = sign > 0 ? radd(a.k[i], b.k[i]) : rsub(a.k[i], b.k[i]);
}

bool LinParser::factor(LinX& out) {
  if (failed()) return false;
  char c = peek();
  linZero(out);
  if (c == '(') {
    s++;
    if (++depth > 10) {
      fail("Trop de parenthèses imbriquées");
      return false;
    }
    bool ok = sum(out);
    depth--;
    if (!ok) return false;
    if (peek() != ')') {
      fail("Parenthèse manquante");
      return false;
    }
    s++;
  } else if ((c >= '0' && c <= '9') || c == '.') {
    int64_t p = 0, q = 1;
    int digits = 0;
    while (s < end && *s >= '0' && *s <= '9') {
      if (++digits > 17) {
        fail("Nombre trop long");
        return false;
      }
      p = p * 10 + (*s++ - '0');
    }
    if (s < end && *s == '.') {
      s++;
      while (s < end && *s >= '0' && *s <= '9') {
        if (++digits > 17) {
          fail("Nombre trop long");
          return false;
        }
        p = p * 10 + (*s++ - '0');
        q *= 10;
      }
    }
    if (!digits) {
      fail("Erreur de syntaxe");
      return false;
    }
    out.c = makeRat(p, q);
  } else if (c >= 'a' && c <= 'z') {
    s++;
    int k = vars->index(c, true);
    if (k < 0) return false;
    out.k[k] = R(1);
  } else {
    fail(c == 0 ? "Expression incomplète" : "Caractère non reconnu");
    return false;
  }
  if (peek() == '^') {
    s++;
    bool neg = false;
    if (peek() == '-') {
      neg = true;
      s++;
    }
    int64_t e = 0;
    int d = 0;
    while (s < end && *s >= '0' && *s <= '9' && d < 3) {
      e = e * 10 + (*s++ - '0');
      d++;
    }
    if (!d) {
      fail("Exposant : nombre entier attendu");
      return false;
    }
    if (e == 1 && !neg) return true;
    if (!isConst(out)) {
      fail("Expression non linéaire (1er degré attendu)");
      return false;
    }
    if (e > 60) {
      fail(kErrBig);
      return false;
    }
    Rat v = rpow(out.c, (int)e);
    out.c = neg ? rdiv(R(1), v) : v;
  }
  return !failed();
}

bool LinParser::term(LinX& out) {
  if (!factor(out)) return false;
  for (;;) {
    char c = peek();
    LinX b;
    if (c == '*' || c == '/') {
      s++;
      bool neg = false;
      if (peek() == '-') {
        neg = true;
        s++;
      }
      if (!factor(b)) return false;
      if (neg) linScale(b, R(-1));
      if (c == '/') {
        if (!isConst(b)) {
          fail("Division par une inconnue : non linéaire");
          return false;
        }
        if (b.c.n == 0) {
          fail(kErrDivZero);
          return false;
        }
        linScale(out, rdiv(R(1), b.c));
        continue;
      }
    } else if ((c >= '0' && c <= '9') || c == '.' || (c >= 'a' && c <= 'z') || c == '(') {
      if (!factor(b)) return false;
    } else {
      return !failed();
    }
    if (isConst(b)) {
      linScale(out, b.c);
    } else if (isConst(out)) {
      Rat k = out.c;
      out = b;
      linScale(out, k);
    } else {
      fail("Expression non linéaire (1er degré attendu)");
      return false;
    }
    if (failed()) return false;
  }
}

bool LinParser::sum(LinX& out) {
  linZero(out);
  bool first = true;
  for (;;) {
    char c = peek();
    int sign = 1;
    if (c == '+' || c == '-') {
      sign = c == '-' ? -1 : 1;
      s++;
    } else if (!first) {
      return !failed();
    }
    LinX t;
    if (!term(t)) return false;
    linAdd(out, t, sign);
    first = false;
    if (failed()) return false;
  }
}

}  // namespace

bool parseLin(const char* text, int len, LinX& out, LinVars& vars) {
  LinParser p{text, text + len, &vars, 0};
  if (p.peek() == 0) {
    fail("Expression vide");
    return false;
  }
  if (!p.sum(out)) return false;
  if (p.peek() != 0) {
    fail(p.peek() == ')' ? "Parenthèse en trop" : "Caractère non reconnu");
    return false;
  }
  return true;
}

void putLinX(Str& s, const LinX& a, const LinVars& vars, bool withConst) {
  bool first = true;
  for (int i = 0; i < vars.n; i++) {
    if (a.k[i].n == 0) continue;
    char nm[2] = {vars.v[i], 0};
    p4::putLin(s, a.k[i], nm, first);
    first = false;
  }
  if (withConst && (a.c.n != 0 || first)) p4::putConst(s, a.c, first);
}

// ---------------------------------------------------------------- matrices

bool parseMat(const char* text, RMat& m, const char* name) {
  p3::Cur c = {text ? text : "", 0};
  m.r = m.c = 0;
  bool outer = c.eat('[');
  bool nested = outer && c.peek() == '[';
  int row = 0, col = 0;
  for (;;) {
    if (nested && !c.eat('[')) break;
    col = 0;
    for (;;) {
      if (row >= kM || col >= kM) {
        fail("Matrice : 4 lignes et 4 colonnes au plus");
        return false;
      }
      Rat v;
      if (!p3::parseRat(c, v)) return false;
      m.a[row][col++] = v;
      if (c.eat(',')) {
        if (nested || c.peek() != '[') continue;
      }
      break;
    }
    if (nested && !c.eat(']')) {
      fail("Crochet fermant ] manquant");
      return false;
    }
    if (row == 0) m.c = col;
    if (col != m.c) {
      fail("Matrice : toutes les lignes doivent avoir la même longueur");
      return false;
    }
    row++;
    if (nested) {
      if (!c.eat(',')) break;
    } else if (!c.eat(';')) {
      break;
    }
  }
  m.r = row;
  if (outer && !c.eat(']')) {
    fail("Crochet fermant ] manquant");
    return false;
  }
  if (!c.end() || m.r == 0) {
    static char msg[64];
    Str s;
    s.init(msg, sizeof msg);
    s.s(name).s(" : matrice attendue, ex. [1,2;3,4]");
    fail(msg);
    return false;
  }
  return true;
}

void putMatIn(Str& s, const RMat& m) {
  s.c('[');
  for (int i = 0; i < m.r; i++) {
    if (i) s.c(';');
    for (int j = 0; j < m.c; j++) {
      if (j) s.c(',');
      putRatIn(s, m.a[i][j]);
    }
  }
  s.c(']');
}

void emitMatRows(Kind kind, const char* prefix, const RMat& m) {
  char txt[kM][kM][24];
  int w[kM] = {};
  for (int i = 0; i < m.r; i++)
    for (int j = 0; j < m.c; j++) {
      Str s;
      s.init(txt[i][j], 24);
      putRat(s, m.a[i][j]);
      int l = p3::textWidth(txt[i][j]);
      if (l > w[j]) w[j] = l;
    }
  int pw = p3::textWidth(prefix);
  for (int i = 0; i < m.r; i++) {
    Line l;
    if (i == 0)
      l.s(prefix);
    else
      for (int k = 0; k < pw; k++) l.s(p3::kNbsp);
    l.c('(');
    for (int j = 0; j < m.c; j++) {
      l.s(p3::kNbsp);
      if (j) l.s(p3::kNbsp);
      for (int k = p3::textWidth(txt[i][j]); k < w[j]; k++) l.s(p3::kNbsp);
      l.s(txt[i][j]);
    }
    l.s(p3::kNbsp).c(')');
    emit(kind, l);
  }
}

// ---------------------------------------------------------------- texte

void putRatApprox(Str& s, Rat r) {
  putRat(s, r);
  if (r.d == 1) return;
  bool exact = isDecimalExact(r, 6);
  s.s(exact ? " = " : " ≈ ");
  putDecimal(s, r, 6, 4);
}

void putRatIn(Str& s, Rat r) {
  s.i(r.n);
  if (r.d != 1) s.c('/').i(r.d);
}

bool splitArgs(const char* text, int len, Args& out) {
  out.n = 0;
  int depth = 0, start = 0;
  for (int i = 0; i <= len; i++) {
    char c = i < len ? text[i] : 0;
    if (c == '(' || c == '[') depth++;
    if (c == ')' || c == ']') depth--;
    if (depth < 0) {
      fail("Parenthèse ou crochet en trop");
      return false;
    }
    if ((c == ',' && depth == 0) || i == len) {
      if (out.n >= Args::kMax) {
        fail("Trop d'arguments");
        return false;
      }
      int a = start, b = i;
      while (a < b && text[a] == ' ') a++;
      while (b > a && text[b - 1] == ' ') b--;
      out.p[out.n] = text + a;
      out.len[out.n] = b - a;
      out.n++;
      start = i + 1;
    }
  }
  if (depth != 0) {
    fail("Parenthèse ou crochet manquant");
    return false;
  }
  if (out.n == 1 && out.len[0] == 0) out.n = 0;
  return true;
}

bool argIs(const Args& a, int i, const char* w) {
  int n = (int)strlen(w);
  return i < a.n && a.len[i] == n && strncmp(a.p[i], w, (size_t)n) == 0;
}

const char* argStr(const Args& a, int i) {
  static char buf[4][kInputCapacity + 8];
  static int next = 0;
  char* b = buf[next];
  next = (next + 1) & 3;
  b[0] = 0;
  if (i < 0 || i >= a.n) return b;
  int n = a.len[i];
  if (n > kInputCapacity + 6) n = kInputCapacity + 6;
  memcpy(b, a.p[i], (size_t)n);
  b[n] = 0;
  return b;
}

bool argRat(const Args& a, int i, Rat& out, const char* what) {
  const char* t = argStr(a, i);
  static char msg[80];
  Str s;
  s.init(msg, sizeof msg);
  if (!t[0]) {
    s.s(what).s(" : nombre attendu");
    fail(msg);
    return false;
  }
  p3::Cur c = {t, 0};
  if (!p3::parseRat(c, out) || !c.end()) {
    if (g_error != kErrDivZero && g_error != kErrBig) {
      g_error = nullptr;
      s.s(what).s(" : nombre attendu");
      fail(msg);
    }
    return false;
  }
  return true;
}

bool argInt(const Args& a, int i, int64_t& out, const char* what) {
  Rat r;
  if (!argRat(a, i, r, what)) return false;
  if (r.d != 1) {
    static char msg[80];
    Str s;
    s.init(msg, sizeof msg);
    s.s(what).s(" : nombre entier attendu");
    fail(msg);
    return false;
  }
  out = r.n;
  return true;
}

}  // namespace lw::math::p5
