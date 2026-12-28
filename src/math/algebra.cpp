#include "math/algebra.h"

#include <string.h>

namespace lw::math {

FState g_fs;
uint32_t g_once = 0;

void emitOnce(Kind kind, const char* text, uint32_t bit) {
  if (g_once & bit) return;
  g_once |= bit;
  emit(kind, text);
}

// ---------------------------------------------------------------- sommes

static int pushTerm(STerm* out, int n, int sign, int node) {
  if (n >= kMaxSumTerms) {
    fail("Trop de termes");
    return n;
  }
  out[n].sign = sign;
  out[n].node = node;
  return n + 1;
}

static int flat(int node, int sign, STerm* out, int n) {
  if (failed()) return n;
  const Node& nd = g_nodes[node];
  if (nd.op == Op::Add || nd.op == Op::Sub) {
    n = flat(nd.a, sign, out, n);
    return pushTerm(out, n, nd.op == Op::Add ? sign : -sign, nd.b);
  }
  if (nd.op == Op::Neg) return pushTerm(out, n, -sign, nd.a);
  return pushTerm(out, n, sign, node);
}

int flattenSum(int node, STerm* out) { return flat(node, 1, out, 0); }

// ---------------------------------------------------------------- produits

uint32_t expAddChecked(uint32_t a, uint32_t b) {
  uint32_t r = 0;
  for (int v = 0; v < 4; v++) {
    int k = expGet(a, v) + expGet(b, v);
    if (k > kMaxDegree) {
      fail("Degré trop élevé");
      return 0;
    }
    r |= expOf(v, k);
  }
  return r;
}

uint32_t expTimes(uint32_t e, int k) {
  uint32_t r = 0;
  for (int i = 0; i < k && !failed(); i++) r = expAddChecked(r, e);
  return r;
}

static void addFactor(int node, TermInfo& ti) {
  if (failed()) return;
  const Node& n = g_nodes[node];
  if (n.op == Op::Mul) {
    addFactor(n.a, ti);
    addFactor(n.b, ti);
    return;
  }
  if (n.op == Op::Neg) {
    ti.coef = rneg(ti.coef);
    addFactor(n.a, ti);
    return;
  }
  if (n.op == Op::Div) {
    int m = pmark();
    Poly* t = palloc();
    toPoly(n.b, *t);
    Rat c;
    if (!failed()) {
      if (!pconstant(*t, &c))
        fail("Division par une expression contenant une lettre : non gérée");
      else
        ti.coef = rdiv(ti.coef, c);
    }
    prelease(m);
    addFactor(n.a, ti);
    return;
  }
  int baseNode = node, exp = 1;
  if (n.op == Op::Pow) {
    baseNode = n.a;
    exp = (int)g_nodes[n.b].p;
  }
  int m = pmark();
  Poly* p = palloc();
  toPoly(baseNode, *p);
  if (failed()) return;
  if (p->n <= 1) {
    if (p->n == 0) {
      ti.coef = exp == 0 ? ti.coef : R(0);
    } else {
      ti.coef = rmul(ti.coef, rpow(p->t[0].c, exp));
      ti.mono = expAddChecked(ti.mono, expTimes(p->t[0].e, exp));
    }
    prelease(m);
    return;
  }
  if (exp == 0) {
    prelease(m);
    return;
  }
  if (ti.nb >= kMaxBrackets) {
    fail("Trop de facteurs");
    return;
  }
  ti.br[ti.nb].base = p;
  ti.br[ti.nb].exp = exp;
  ti.br[ti.nb].node = baseNode;
  ti.nb++;
}

bool analyzeTerm(int node, TermInfo& ti) {
  ti.coef = R(1);
  ti.mono = 0;
  ti.nb = 0;
  addFactor(node, ti);
  return !failed();
}

// ---------------------------------------------------------------- racines

Root rootRat(Rat r) { return {r, R(0), 1, rdouble(r)}; }

bool rootEq(const Root& x, const Root& y) { return req(x.a, y.a) && req(x.b, y.b) && x.d == y.d; }

// (p + q√d)/r avec des entiers.
static void rootParts(const Root& x, int64_t& p, int64_t& q, int64_t& r) {
  r = lcm64(x.a.d, x.b.d);
  if (r == 0) r = 1;
  p = mul64(x.a.n, r / x.a.d);
  q = mul64(x.b.n, r / x.b.d);
}

static void putSqrtPart(Str& s, int64_t q, int64_t d) {
  int64_t aq = q < 0 ? -q : q;
  if (aq != 1) s.i(aq);
  s.s("√").i(d);
}

void putRoot(Str& s, const Root& x) {
  if (x.b.n == 0 || x.d == 1) {
    putRat(s, x.a);
    return;
  }
  int64_t p, q, r;
  rootParts(x, p, q, r);
  bool paren = r != 1 && p != 0;
  if (paren) s.c('(');
  if (p != 0) {
    s.i(p).s(q < 0 ? " - " : " + ");
  } else if (q < 0) {
    s.c('-');
  }
  putSqrtPart(s, q, x.d);
  if (paren) s.c(')');
  if (r != 1) s.c('/').i(r);
}

void putRootApprox(Str& s, const Root& x) {
  if (x.b.n == 0 || x.d == 1) return;
  s.s(" ≈ ");
  putDouble(s, x.v, 3);
}

void putFactorOfRoot(Str& s, char var, const Root& x) {
  s.c(var);
  if (x.b.n == 0 || x.d == 1) {
    if (x.a.n == 0) return;
    s.s(x.a.n < 0 ? " + " : " - ");
    putRat(s, rabs(x.a));
    return;
  }
  int64_t p, q, r;
  rootParts(x, p, q, r);
  if (r != 1 && p != 0) {
    s.s(" - ");
    putRoot(s, x);
    return;
  }
  if (p != 0) s.s(p < 0 ? " + " : " - ").i(p < 0 ? -p : p);
  s.s(q < 0 ? " + " : " - ");
  putSqrtPart(s, q, x.d);
  if (r != 1) s.c('/').i(r);
}

void sqrtSimplify(Rat value, Rat* coef, int64_t* rest) {
  int64_t m = mul64(value.n, value.d);
  int64_t sq = 1;
  for (int64_t i = 2; i <= 20000 && i * i <= m; i++)
    while (m % (i * i) == 0) {
      m /= i * i;
      sq *= i;
    }
  int64_t t = isqrt64(m);
  if (t * t == m) {
    sq = mul64(sq, t);
    m = 1;
  }
  *coef = makeRat(sq, value.d);
  *rest = m;
}

// ---------------------------------------------------------------- 2nd degré

void quadCompute(Rat a, Rat b, Rat c, Quad& q) {
  q.a = a;
  q.b = b;
  q.c = c;
  q.delta = rsub(rmul(b, b), rmul(R(4), rmul(a, c)));
  Rat twoA = rmul(R(2), a);
  Rat A = rdiv(rneg(b), twoA);
  q.count = 0;
  if (failed()) return;
  if (q.delta.n < 0) return;
  if (q.delta.n == 0) {
    q.count = 1;
    q.r[0] = q.r[1] = rootRat(A);
    return;
  }
  Rat sc;
  int64_t rest;
  sqrtSimplify(q.delta, &sc, &rest);
  Rat B = rdiv(sc, twoA);
  q.count = 2;
  if (rest == 1) {
    q.r[0] = rootRat(rsub(A, B));
    q.r[1] = rootRat(radd(A, B));
  } else {
    double s = dsqrt((double)rest);
    q.r[0] = {A, rneg(B), rest, rdouble(A) - rdouble(B) * s};
    q.r[1] = {A, B, rest, rdouble(A) + rdouble(B) * s};
  }
}

void putIndexed(Str& s, char var, int index) {
  s.c(var);
  s.s(index == 0 ? "₀" : (index == 1 ? "₁" : "₂"));
}

static void putSquared(Str& s, Rat v) {
  if (v.n >= 0 && v.d == 1) {
    s.i(v.n);
  } else {
    s.c('(');
    putRat(s, v);
    s.c(')');
  }
  s.s("²");
}

static void putNumerator(Str& s, Rat v) {
  if (v.d != 1) {
    s.c('(');
    putRat(s, v);
    s.c(')');
  } else {
    putRat(s, v);
  }
}

void quadSteps(const Quad& q, char var) {
  Line l;
  l.s("Δ = b² - 4ac = ");
  putSquared(l, q.b);
  l.s(" - 4×");
  putRatP(l, q.a);
  l.s("×");
  putRatP(l, q.c);
  l.s(" = ");
  putRat(l, q.delta);
  emit(Kind::Step, l);
  if (q.count == 0) {
    emit(Kind::Note, "Δ < 0 : pas de racine réelle");
    return;
  }
  Rat twoA = rmul(R(2), q.a), mb = rneg(q.b);
  if (q.count == 1) {
    emit(Kind::Note, "Δ = 0 : une seule racine (racine double)");
    Line r;
    putIndexed(r, var, 0);
    r.s(" = -b/(2a) = ");
    putNumerator(r, mb);
    r.c('/');
    putRatP(r, twoA);
    r.s(" = ");
    putRoot(r, q.r[0]);
    emit(Kind::Step, r);
    return;
  }
  emit(Kind::Note, "Δ > 0 : deux racines");
  Rat sc;
  int64_t rest;
  sqrtSimplify(q.delta, &sc, &rest);
  for (int j = 0; j < 2; j++) {
    char sub[80], val[48];
    Str su, va;
    su.init(sub, sizeof sub);
    va.init(val, sizeof val);
    su.c('(');
    putRat(su, mb);
    su.s(j == 0 ? " - " : " + ");
    if (rest == 1) {
      putRat(su, sc);
    } else {
      su.s("√");
      if (q.delta.d != 1) su.c('(');
      putRat(su, q.delta);
      if (q.delta.d != 1) su.c(')');
    }
    su.s(")/");
    putRatP(su, twoA);
    putRoot(va, q.r[j]);
    Line r;
    putIndexed(r, var, j + 1);
    r.s(j == 0 ? " = (-b - √Δ)/(2a) = " : " = (-b + √Δ)/(2a) = ");
    r.s(sub);
    if (!va.eq(sub)) r.s(" = ").s(val);
    putRootApprox(r, q.r[j]);
    emit(Kind::Step, r);
  }
}

void quadCoefs(const Poly& p, int var, Rat& a, Rat& b, Rat& c) {
  a = pcoef(p, expOf(var, 2));
  b = pcoef(p, expOf(var, 1));
  c = pcoef(p, 0);
}

void putSubst(Str& s, const Poly& p, int var, Rat x) {
  for (int i = 0; i < p.n; i++) {
    Rat c = p.t[i].c;
    int k = expGet(p.t[i].e, var);
    bool neg = c.n < 0;
    if (i == 0) {
      if (neg) s.c('-');
    } else {
      s.s(neg ? " - " : " + ");
    }
    Rat ac = rabs(c);
    if (k == 0) {
      putRat(s, ac);
      continue;
    }
    if (!rone(ac)) {
      putRatP(s, ac);
      s.s("×");
    }
    putRatP(s, x);
    if (k > 1) putSup(s, k);
  }
  if (p.n == 0) s.c('0');
}

// ---------------------------------------------------------------- factorisation

void contentOf(const Poly& p, Rat& c, uint32_t& m) {
  c = R(1);
  m = 0;
  if (p.n == 0) return;
  int64_t g = 0, l = 1;
  for (int i = 0; i < p.n; i++) {
    g = gcd64(g, p.t[i].c.n);
    l = lcm64(l, p.t[i].c.d);
  }
  c = makeRat(p.t[0].c.n < 0 ? -g : g, l);
  for (int v = 0; v < 4; v++) {
    int k = 255;
    for (int i = 0; i < p.n; i++) {
      int e = expGet(p.t[i].e, v);
      if (e < k) k = e;
    }
    m |= expOf(v, k);
  }
}

void fsInit(FState& fs, Poly* p) {
  fs.k = R(1);
  fs.mono = 0;
  fs.n = 1;
  fs.f[0].p = p;
  fs.f[0].mult = 1;
  fs.f[0].done = false;
  fs.f[0].txt[0] = 0;
}

void putFState(Str& s, const FState& fs) {
  if (fs.n == 0 || fs.k.n == 0) {
    putMono(s, fs.k, fs.mono);
    return;
  }
  if (fs.mono == 0 && rone(fs.k)) {
  } else if (fs.mono == 0 && fs.k.n == -1 && fs.k.d == 1) {
    s.c('-');
  } else if (fs.k.d != 1) {
    s.c('(');
    putMono(s, fs.k, fs.mono);
    s.c(')');
  } else {
    putMono(s, fs.k, fs.mono);
  }
  for (int i = 0; i < fs.n; i++) {
    const FItem& it = fs.f[i];
    bool alone = fs.n == 1 && it.mult == 1 && fs.mono == 0 && rone(fs.k);
    if (!it.p) {
      s.s(it.txt);
    } else if (alone) {
      putPoly(s, *it.p);
    } else {
      s.c('(');
      putPoly(s, *it.p);
      s.c(')');
    }
    if (it.mult > 1) putSup(s, it.mult);
  }
}

static void fsLine(const FState& fs, const char* prefix) {
  if (!prefix) return;
  Line l;
  l.s(prefix);
  putFState(l, fs);
  emit(Kind::Step, l);
}

static bool fsInsert(FState& fs, int at, Poly* p, int mult, bool done, const char* txt) {
  if (fs.n >= kMaxFactors) return false;
  for (int j = fs.n; j > at; j--) fs.f[j] = fs.f[j - 1];
  FItem& it = fs.f[at];
  it.p = p;
  it.mult = mult;
  it.done = done;
  it.txt[0] = 0;
  if (txt) {
    int k = 0;
    while (txt[k] && k < (int)sizeof it.txt - 1) {
      it.txt[k] = txt[k];
      k++;
    }
    it.txt[k] = 0;
  }
  fs.n++;
  return true;
}

static void fsRemove(FState& fs, int at) {
  for (int j = at; j < fs.n - 1; j++) fs.f[j] = fs.f[j + 1];
  fs.n--;
}

static bool sqrtMono(Rat c, uint32_t e, Rat& rc, uint32_t& re) {
  if (!rsquare(c, &rc)) return false;
  re = 0;
  for (int v = 0; v < 4; v++) {
    int k = expGet(e, v);
    if (k & 1) return false;
    re |= expOf(v, k / 2);
  }
  return true;
}

static bool tryDiffSquares(FState& fs, int i, const char* prefix) {
  Poly& F = *fs.f[i].p;
  if (F.n != 2 || fs.n >= kMaxFactors) return false;
  if (rsign(F.t[0].c) <= 0 || rsign(F.t[1].c) >= 0) return false;
  Rat ra, rb;
  uint32_t ea, eb;
  if (!sqrtMono(F.t[0].c, F.t[0].e, ra, ea) || !sqrtMono(rneg(F.t[1].c), F.t[1].e, rb, eb)) return false;
  if (prefix) {
    emit(Kind::Note, "Identité remarquable : a² - b² = (a - b)(a + b)");
    Line l;
    putPoly(l, F);
    l.s(" = ");
    putMonoSquared(l, ra, ea);
    l.s(" - ");
    putMonoSquared(l, rb, eb);
    emit(Kind::Step, l);
  }
  Poly* p2 = palloc();
  paddTerm(*p2, ra, ea);
  paddTerm(*p2, rb, eb);
  pzero(F);
  paddTerm(F, ra, ea);
  paddTerm(F, rneg(rb), eb);
  fsInsert(fs, i + 1, p2, fs.f[i].mult, false, nullptr);
  fsLine(fs, prefix);
  return true;
}

static bool tryPerfectSquare(FState& fs, int i, const char* prefix) {
  Poly& F = *fs.f[i].p;
  if (F.n != 3) return false;
  static const int8_t kTry[3][3] = {{0, 2, 1}, {0, 1, 2}, {1, 2, 0}};
  for (int t = 0; t < 3; t++) {
    const Term& ti = F.t[kTry[t][0]];
    const Term& tj = F.t[kTry[t][1]];
    const Term& tk = F.t[kTry[t][2]];
    Rat ra, rb;
    uint32_t ea, eb;
    if (rsign(ti.c) <= 0 || rsign(tj.c) <= 0) continue;
    if (!sqrtMono(ti.c, ti.e, ra, ea) || !sqrtMono(tj.c, tj.e, rb, eb)) continue;
    uint32_t e = expAddChecked(ea, eb);
    Rat twice = rmul(R(2), rmul(ra, rb));
    if (failed()) return false;
    if (tk.e != e) continue;
    int sign;
    if (req(tk.c, twice))
      sign = 1;
    else if (req(tk.c, rneg(twice)))
      sign = -1;
    else
      continue;
    if (prefix) {
      emit(Kind::Note, sign > 0 ? "Identité remarquable : a² + 2ab + b² = (a + b)²"
                                : "Identité remarquable : a² - 2ab + b² = (a - b)²");
      Line l;
      putPoly(l, F);
      l.s(" = ");
      putMonoSquared(l, ra, ea);
      l.s(sign > 0 ? " + 2×" : " - 2×");
      putMonoFactor(l, ra, ea, false);
      l.s("×");
      putMonoFactor(l, rb, eb, false);
      l.s(" + ");
      putMonoSquared(l, rb, eb);
      emit(Kind::Step, l);
    }
    pzero(F);
    paddTerm(F, ra, ea);
    paddTerm(F, sign > 0 ? rb : rneg(rb), eb);
    fs.f[i].mult *= 2;
    fsLine(fs, prefix);
    return true;
  }
  return false;
}

static int singleVar(const Poly& p) {
  int m = pvarMask(p);
  for (int v = 0; v < 4; v++)
    if (m == (1 << v)) return v;
  return -1;
}

// (q·x - p) pour la racine p/q.
static void linearOfRoot(Poly& out, int v, Rat r) {
  pzero(out);
  paddTerm(out, R(r.d), expOf(v, 1));
  paddTerm(out, R(-r.n), 0);
}

static bool quadFactor(FState& fs, int i, int v, const char* prefix, bool solveMode) {
  Poly& F = *fs.f[i].p;
  int mult = fs.f[i].mult;
  Rat a, b, c;
  quadCoefs(F, v, a, b, c);
  Quad q;
  quadCompute(a, b, c, q);
  if (failed()) return false;
  char var = g_vars[v];
  if (prefix) {
    Line l;
    l.s("Second degré : on cherche les racines de ");
    putPoly(l, F);
    emit(Kind::Note, l);
    quadSteps(q, var);
  }
  if (q.count == 0) {
    if (prefix) {
      Line l;
      l.s("Δ < 0 : ");
      putPoly(l, F);
      l.s(" ne se factorise pas dans ℝ");
      emit(Kind::Note, l);
    }
    fs.f[i].done = true;
    return true;
  }
  if (q.count == 1) {
    if (prefix) emit(Kind::Note, "Δ = 0 : a(x - x₀)²");
    Rat r = q.r[0].a;
    linearOfRoot(F, v, r);
    fs.k = rmul(fs.k, rpow(rdiv(a, R(r.d * r.d)), mult));
    fs.f[i].mult = mult * 2;
    fs.f[i].done = true;
    fsLine(fs, prefix);
    return true;
  }
  if (fs.n >= kMaxFactors) {
    fs.f[i].done = true;
    return true;
  }
  if (q.r[0].d == 1) {
    if (prefix) emit(Kind::Note, "Δ > 0 : a(x - x₁)(x - x₂)");
    Rat r1 = q.r[0].a, r2 = q.r[1].a;
    Poly* p2 = palloc();
    linearOfRoot(F, v, r1);
    linearOfRoot(*p2, v, r2);
    fs.k = rmul(fs.k, rpow(rdiv(a, R(mul64(r1.d, r2.d))), mult));
    fs.f[i].done = true;
    fsInsert(fs, i + 1, p2, mult, true, nullptr);
    fsLine(fs, prefix);
    return true;
  }
  if (solveMode) {
    fs.f[i].done = true;
    return true;
  }
  if (prefix) emit(Kind::Note, "Δ > 0 : a(x - x₁)(x - x₂)");
  char t1[40], t2[40];
  Str s1, s2;
  s1.init(t1, sizeof t1);
  s2.init(t2, sizeof t2);
  s1.c('(');
  putFactorOfRoot(s1, var, q.r[0]);
  s1.c(')');
  s2.c('(');
  putFactorOfRoot(s2, var, q.r[1]);
  s2.c(')');
  fs.k = rmul(fs.k, rpow(a, mult));
  fsRemove(fs, i);
  fsInsert(fs, i, nullptr, mult, true, t1);
  fsInsert(fs, i + 1, nullptr, mult, true, t2);
  fsLine(fs, prefix);
  return true;
}

static int divisors(int64_t n, int64_t* out, int cap) {
  int k = 0;
  if (n < 0) n = -n;
  for (int64_t i = 1; i * i <= n && k < cap - 1; i++) {
    if (n % i) continue;
    out[k++] = i;
    if (i != n / i) out[k++] = n / i;
  }
  for (int i = 1; i < k; i++)
    for (int j = i; j > 0 && out[j - 1] > out[j]; j--) {
      int64_t t = out[j];
      out[j] = out[j - 1];
      out[j - 1] = t;
    }
  return k;
}

static bool rootFactor(FState& fs, int i, int v, const char* prefix) {
  Poly& F = *fs.f[i].p;
  int n = pdegIn(F, v);
  if (n < 3 || n >= kMaxTerms || fs.n >= kMaxFactors) return false;
  // Coefficients denses rangés dans les termes d'un polynôme de la réserve.
  int m0 = pmark();
  Poly* dense = palloc();
  if (failed()) return false;
  Term* s_dense = dense->t;
  for (int k = 0; k <= n; k++) {
    s_dense[k].c = pcoef(F, expOf(v, k));
    if (s_dense[k].c.d != 1) {
      prelease(m0);
      return false;
    }
  }
  int64_t a0 = s_dense[0].c.n, an = s_dense[n].c.n;
  const int64_t kLimit = 10000000000LL;
  if (a0 == 0 || a0 > kLimit || a0 < -kLimit || an > kLimit || an < -kLimit) {
    prelease(m0);
    return false;
  }
  int64_t dp[24], dq[24];
  int np = divisors(a0, dp, 24), nq = divisors(an, dq, 24);
  for (int iq = 0; iq < nq; iq++)
    for (int ip = 0; ip < np; ip++) {
      if (gcd64(dp[ip], dq[iq]) != 1) continue;
      for (int sg = 1; sg >= -1; sg -= 2) {
        Rat r = {sg * dp[ip], dq[iq]};
        Attempt at;
        at.begin();
        Rat val = s_dense[n].c;
        for (int k = n - 1; k >= 0; k--) val = radd(rmul(val, r), s_dense[k].c);
        if (at.end() || val.n != 0) continue;
        // Racine trouvée : division synthétique.
        Poly* quo = palloc();
        Rat bk = s_dense[n].c;
        paddTerm(*quo, bk, expOf(v, n - 1));
        for (int k = n - 1; k >= 1; k--) {
          bk = radd(s_dense[k].c, rmul(r, bk));
          paddTerm(*quo, bk, expOf(v, k - 1));
        }
        pscale(*quo, makeRat(1, r.d));
        if (failed()) {
          prelease(m0);
          return false;
        }
        if (prefix) {
          Line l;
          l.c(g_vars[v]).s(" = ");
          putRat(l, r);
          l.s(" est une racine évidente :");
          emit(Kind::Note, l);
          Line l2;
          putSubst(l2, F, v, r);
          l2.s(" = 0");
          emit(Kind::Step, l2);
        }
        Poly* lin = palloc();
        linearOfRoot(*lin, v, r);
        if (prefix) {
          Line l;
          putPoly(l, F);
          l.s(" = (");
          putPoly(l, *lin);
          l.s(")(");
          putPoly(l, *quo);
          l.c(')');
          emit(Kind::Step, l);
        }
        pcopy(F, *lin);
        pcopy(*dense, *quo);  // le quotient reprend la place des coefficients
        prelease(m0 + 1);
        fs.f[i].done = true;
        fsInsert(fs, i + 1, dense, fs.f[i].mult, false, nullptr);
        fsLine(fs, prefix);
        return true;
      }
    }
  prelease(m0);
  return false;
}

void factorProcess(FState& fs, const char* prefix, bool solveMode) {
  for (int guard = 0; guard < 32 && !failed(); guard++) {
    int i = 0;
    while (i < fs.n && fs.f[i].done) i++;
    if (i >= fs.n) break;
    FItem& it = fs.f[i];
    Poly& F = *it.p;
    Rat c;
    uint32_t m;
    contentOf(F, c, m);
    if (!rone(c) || m) {
      pscale(F, rdiv(R(1), c));
      for (int j = 0; j < F.n; j++) F.t[j].e -= m;
      fs.k = rmul(fs.k, rpow(c, it.mult));
      fs.mono = expAddChecked(fs.mono, expTimes(m, it.mult));
      if (prefix) {
        Line l;
        l.s("Facteur commun : ");
        putMono(l, c, m);
        emit(Kind::Note, l);
      }
      Rat cv;
      if (pconstant(F, &cv)) {
        fs.k = rmul(fs.k, rpow(cv, it.mult));
        fsRemove(fs, i);
      }
      fsLine(fs, prefix);
      continue;
    }
    Rat cv;
    if (pconstant(F, &cv)) {
      fs.k = rmul(fs.k, rpow(cv, it.mult));
      fsRemove(fs, i);
      continue;
    }
    if (pdeg(F) <= 1) {
      it.done = true;
      continue;
    }
    if (tryDiffSquares(fs, i, prefix)) continue;
    if (tryPerfectSquare(fs, i, prefix)) continue;
    int v = singleVar(F);
    if (v >= 0) {
      int d = pdegIn(F, v);
      if (d == 2 && quadFactor(fs, i, v, prefix, solveMode)) continue;
      if (d >= 3 && rootFactor(fs, i, v, prefix)) continue;
    }
    fs.f[i].done = true;
  }
  // Facteurs identiques regroupés.
  bool merged = false;
  for (int i = 0; i < fs.n; i++)
    for (int j = fs.n - 1; j > i; j--) {
      bool same = fs.f[i].p && fs.f[j].p ? pequal(*fs.f[i].p, *fs.f[j].p)
                                         : (!fs.f[i].p && !fs.f[j].p && strcmp(fs.f[i].txt, fs.f[j].txt) == 0);
      if (same) {
        fs.f[i].mult += fs.f[j].mult;
        fsRemove(fs, j);
        merged = true;
      }
    }
  if (merged) fsLine(fs, prefix);
}

}  // namespace lw::math
