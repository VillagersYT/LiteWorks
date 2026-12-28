#include "math/poly.h"

namespace lw::math {

static Poly s_pool[kPoolSize];
static Poly s_spare;  // rendu quand la réserve est épuisée (après l'erreur)
static int s_top = 0;
int g_poolPeak = 0;

void poolReset() { s_top = 0; }

Poly* palloc() {
  if (s_top >= kPoolSize) {
    fail("Expression trop complexe");
    s_spare.n = 0;
    return &s_spare;
  }
  Poly* p = &s_pool[s_top++];
  if (s_top > g_poolPeak) g_poolPeak = s_top;
  p->n = 0;
  return p;
}

int pmark() { return s_top; }
void prelease(int mark) {
  if (mark >= 0 && mark <= s_top) s_top = mark;
}

int expDeg(uint32_t e) { return (int)((e >> 24) + ((e >> 16) & 255) + ((e >> 8) & 255) + (e & 255)); }

static bool before(uint32_t a, uint32_t b) {
  int da = expDeg(a), db = expDeg(b);
  if (da != db) return da > db;
  return a > b;
}

void pzero(Poly& p) { p.n = 0; }

void pconst(Poly& p, Rat c) {
  p.n = 0;
  paddTerm(p, c, 0);
}

void pmono(Poly& p, Rat c, uint32_t e) {
  p.n = 0;
  paddTerm(p, c, e);
}

void pcopy(Poly& d, const Poly& s) {
  if (&d == &s) return;
  d.n = s.n;
  for (int i = 0; i < s.n; i++) d.t[i] = s.t[i];
}

void paddTerm(Poly& p, Rat c, uint32_t e) {
  if (failed() || c.n == 0) return;
  int i = 0;
  while (i < p.n && p.t[i].e != e && !before(e, p.t[i].e)) i++;
  if (i < p.n && p.t[i].e == e) {
    Rat s = radd(p.t[i].c, c);
    if (s.n == 0) {
      for (int j = i; j < p.n - 1; j++) p.t[j] = p.t[j + 1];
      p.n--;
    } else {
      p.t[i].c = s;
    }
    return;
  }
  if (p.n >= kMaxTerms) {
    fail("Expression trop grande (trop de termes)");
    return;
  }
  for (int j = p.n; j > i; j--) p.t[j] = p.t[j - 1];
  p.t[i].c = c;
  p.t[i].e = e;
  p.n++;
}

bool pappend(Poly& p, Rat c, uint32_t e) {
  if (c.n == 0) return true;
  if (p.n >= kMaxTerms) return false;
  p.t[p.n].c = c;
  p.t[p.n].e = e;
  p.n++;
  return true;
}

void paddScaled(Poly& r, const Poly& a, Rat k) {
  if (&r == &a) {
    pscale(r, radd(R(1), k));
    return;
  }
  for (int i = 0; i < a.n && !failed(); i++) paddTerm(r, rmul(a.t[i].c, k), a.t[i].e);
}

static uint32_t expAdd(uint32_t a, uint32_t b) {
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

void pmul(Poly& r, const Poly& a, const Poly& b) {
  r.n = 0;
  for (int i = 0; i < a.n && !failed(); i++)
    for (int j = 0; j < b.n && !failed(); j++)
      paddTerm(r, rmul(a.t[i].c, b.t[j].c), expAdd(a.t[i].e, b.t[j].e));
}

void ppow(Poly& r, const Poly& a, int k) {
  int m = pmark();
  Poly* t = palloc();
  Poly* acc = palloc();
  pconst(*acc, R(1));
  for (int i = 0; i < k && !failed(); i++) {
    pmul(*t, *acc, a);
    pcopy(*acc, *t);
  }
  pcopy(r, *acc);
  prelease(m);
}

void pscale(Poly& p, Rat k) {
  if (k.n == 0) {
    p.n = 0;
    return;
  }
  for (int i = 0; i < p.n; i++) p.t[i].c = rmul(p.t[i].c, k);
}

void pmulMono(Poly& p, Rat c, uint32_t e) {
  for (int i = 0; i < p.n; i++) {
    p.t[i].c = rmul(p.t[i].c, c);
    p.t[i].e = expAdd(p.t[i].e, e);
  }
  if (c.n == 0) p.n = 0;
}

bool pequal(const Poly& a, const Poly& b) {
  if (a.n != b.n) return false;
  for (int i = 0; i < a.n; i++)
    if (a.t[i].e != b.t[i].e || !req(a.t[i].c, b.t[i].c)) return false;
  return true;
}

bool popposite(const Poly& a, const Poly& b) {
  if (a.n != b.n || a.n == 0) return false;
  for (int i = 0; i < a.n; i++)
    if (a.t[i].e != b.t[i].e || !req(a.t[i].c, rneg(b.t[i].c))) return false;
  return true;
}

int pdeg(const Poly& p) {
  int d = -1;
  for (int i = 0; i < p.n; i++) {
    int k = expDeg(p.t[i].e);
    if (k > d) d = k;
  }
  return d;
}

int pdegIn(const Poly& p, int var) {
  int d = -1;
  for (int i = 0; i < p.n; i++) {
    int k = expGet(p.t[i].e, var);
    if (k > d) d = k;
  }
  return d;
}

int pvarMask(const Poly& p) {
  int m = 0;
  for (int i = 0; i < p.n; i++)
    for (int v = 0; v < 4; v++)
      if (expGet(p.t[i].e, v)) m |= 1 << v;
  return m;
}

bool pconstant(const Poly& p, Rat* value) {
  if (p.n == 0) {
    if (value) *value = R(0);
    return true;
  }
  if (p.n == 1 && p.t[0].e == 0) {
    if (value) *value = p.t[0].c;
    return true;
  }
  return false;
}

Rat pcoef(const Poly& p, uint32_t e) {
  for (int i = 0; i < p.n; i++)
    if (p.t[i].e == e) return p.t[i].c;
  return R(0);
}

double pevalD(const Poly& p, int var, double x) {
  double s = 0;
  for (int i = 0; i < p.n; i++) {
    double t = rdouble(p.t[i].c);
    int k = expGet(p.t[i].e, var);
    for (int j = 0; j < k; j++) t *= x;
    s += t;
  }
  return s;
}

Rat pevalR(const Poly& p, int var, Rat x) {
  Rat s = R(0);
  for (int i = 0; i < p.n && !failed(); i++)
    s = radd(s, rmul(p.t[i].c, rpow(x, expGet(p.t[i].e, var))));
  return s;
}

// ---------------------------------------------------------------- arbre

bool toPoly(int node, Poly& out) {
  if (failed()) return false;
  const Node& n = g_nodes[node];
  int m = pmark();
  switch (n.op) {
    case Op::Num:
      pconst(out, makeRat(n.p, n.q));
      break;
    case Op::Var:
      pmono(out, R(1), expOf(varIndex(n.var), 1));
      break;
    case Op::Neg:
      toPoly(n.a, out);
      pscale(out, R(-1));
      break;
    case Op::Add:
    case Op::Sub: {
      toPoly(n.a, out);
      Poly* t = palloc();
      toPoly(n.b, *t);
      paddScaled(out, *t, R(n.op == Op::Add ? 1 : -1));
      break;
    }
    case Op::Mul: {
      toPoly(n.a, out);
      Poly* y = palloc();
      toPoly(n.b, *y);
      Poly* x = palloc();
      pmul(*x, out, *y);
      pcopy(out, *x);
      break;
    }
    case Op::Div: {
      toPoly(n.a, out);
      Poly* t = palloc();
      toPoly(n.b, *t);
      Rat c;
      if (failed()) break;
      if (!pconstant(*t, &c)) {
        fail("Division par une expression contenant une lettre : non gérée");
        break;
      }
      if (c.n == 0) {
        fail(kErrDivZero);
        break;
      }
      pscale(out, rdiv(R(1), c));
      break;
    }
    case Op::Pow: {
      Poly* b = palloc();
      toPoly(n.a, *b);
      ppow(out, *b, (int)g_nodes[n.b].p);
      break;
    }
  }
  prelease(m);
  return !failed();
}

// ---------------------------------------------------------------- écriture

void putMonoBody(Str& s, uint32_t e) {
  for (int v = 0; v < 4; v++) {
    int k = expGet(e, v);
    if (!k) continue;
    s.c(v < g_varCount ? g_vars[v] : '?');
    if (k > 1) putSup(s, k);
  }
}

void putTermAbs(Str& s, Rat c, uint32_t e) {
  if (e == 0) {
    putRat(s, c);
    return;
  }
  if (c.n != 1) s.i(c.n);
  putMonoBody(s, e);
  if (c.d != 1) s.c('/').i(c.d);
}

void putMono(Str& s, Rat c, uint32_t e) {
  if (c.n < 0) s.c('-');
  putTermAbs(s, rabs(c), e);
}

void putMonoFactor(Str& s, Rat c, uint32_t e, bool first) {
  bool p = (c.n < 0 && !first) || c.d != 1;
  if (p) s.c('(');
  putMono(s, c, e);
  if (p) s.c(')');
}

void putMonoSquared(Str& s, Rat c, uint32_t e) {
  bool simple = (c.n == 1 && c.d == 1 && expDeg(e) == 1) || (e == 0 && c.n >= 0 && c.d == 1);
  if (!simple) s.c('(');
  putMono(s, c, e);
  if (!simple) s.c(')');
  s.s("²");
}

void putPolyCont(Str& s, const Poly& p, bool first) {
  if (p.n == 0 && first) {
    s.c('0');
    return;
  }
  for (int i = 0; i < p.n; i++) {
    bool neg = p.t[i].c.n < 0;
    if (first && i == 0) {
      if (neg) s.c('-');
    } else {
      s.s(neg ? " - " : " + ");
    }
    putTermAbs(s, rabs(p.t[i].c), p.t[i].e);
  }
}

void putPoly(Str& s, const Poly& p) { putPolyCont(s, p, true); }

void putPolyP(Str& s, const Poly& p) {
  bool par = p.n >= 2;
  if (par) s.c('(');
  putPoly(s, p);
  if (par) s.c(')');
}

}  // namespace lw::math
