// Développer et réduire, avec les étapes : identités remarquables, simple et
// double distributivité, suppression des parenthèses précédées d'un signe -.

#include "math/algebra.h"
#include "math/tools.h"

namespace lw::math {

enum : uint32_t {
  kOnceSimple = 1u << 0,
  kOnceDouble = 1u << 1,
  kOnceSigns = 1u << 2,
  kOnceSquarePlus = 1u << 3,
  kOnceSquareMinus = 1u << 4,
  kOnceConjugate = 1u << 5,
};

// Écrit « 3x(x - 4) », « -(x + 1) », « (x + 1)(x - 2) ».
static void putProductLhs(Str& s, const Poly& x, const Poly& y) {
  if (x.n == 1) {
    Rat c = x.t[0].c;
    uint32_t e = x.t[0].e;
    if (e == 0 && rone(c)) {
    } else if (e == 0 && c.n == -1 && c.d == 1) {
      s.c('-');
    } else if (c.d != 1) {
      s.c('(');
      putMono(s, c, e);
      s.c(')');
    } else {
      putMono(s, c, e);
    }
  } else {
    s.c('(');
    putPoly(s, x);
    s.c(')');
  }
  s.c('(');
  putPoly(s, y);
  s.c(')');
}

static void emitRawAndReduced(const Poly& raw, bool rawOk, const Poly& reduced) {
  if (rawOk) {
    Line l;
    l.s("= ");
    putPoly(l, raw);
    emit(Kind::Step, l);
  }
  Line l;
  l.s("= ");
  putPoly(l, reduced);
  emit(Kind::Step, l);
}

// out = a·b avec les étapes de distributivité.
static void showProduct(const Poly& a, const Poly& b, Poly& out) {
  const Poly& x = (b.n == 1 && a.n > 1) ? b : a;
  const Poly& y = (&x == &b) ? a : b;
  bool simple = x.n == 1;
  emitOnce(Kind::Note,
           simple ? "Simple distributivité : k(a + b) = ka + kb"
                  : "Double distributivité : (a + b)(c + d) = ac + ad + bc + bd",
           simple ? kOnceSimple : kOnceDouble);
  int m = pmark();
  Line l;
  putProductLhs(l, x, y);
  l.s(" = ");
  Poly* raw = palloc();
  bool rawOk = true;
  for (int i = 0; i < x.n; i++)
    for (int j = 0; j < y.n; j++) {
      if (i || j) l.s(" + ");
      putMonoFactor(l, x.t[i].c, x.t[i].e, i == 0 && j == 0);
      l.s("×");
      putMonoFactor(l, y.t[j].c, y.t[j].e, false);
      if (!pappend(*raw, rmul(x.t[i].c, y.t[j].c), expAddChecked(x.t[i].e, y.t[j].e))) rawOk = false;
    }
  if (!l.over) emit(Kind::Step, l);
  pmul(out, x, y);
  emitRawAndReduced(*raw, rawOk, out);
  prelease(m);
}

static void identitySquare(const Poly& base, Poly& out) {
  Term u = base.t[0], v = base.t[1];
  bool minus = v.c.n < 0;
  Rat bc = minus ? rneg(v.c) : v.c;
  emitOnce(Kind::Note,
           minus ? "Identité remarquable : (a - b)² = a² - 2ab + b²"
                 : "Identité remarquable : (a + b)² = a² + 2ab + b²",
           minus ? kOnceSquareMinus : kOnceSquarePlus);
  Line l;
  l.c('(');
  putPoly(l, base);
  l.s(")² = ");
  putMonoSquared(l, u.c, u.e);
  l.s(minus ? " - 2×" : " + 2×");
  putMonoFactor(l, u.c, u.e, false);
  l.s("×");
  putMonoFactor(l, bc, v.e, false);
  l.s(" + ");
  putMonoSquared(l, bc, v.e);
  emit(Kind::Step, l);
  int m = pmark();
  Poly* raw = palloc();
  pappend(*raw, rmul(u.c, u.c), expAddChecked(u.e, u.e));
  pappend(*raw, rmul(R(minus ? -2 : 2), rmul(u.c, bc)), expAddChecked(u.e, v.e));
  pappend(*raw, rmul(bc, bc), expAddChecked(v.e, v.e));
  pmul(out, base, base);
  emitRawAndReduced(*raw, true, out);
  prelease(m);
}

static bool sameTerm(const Term& a, const Term& b) { return a.e == b.e && req(a.c, b.c); }

// (a + b)(a - b) : renvoie a et b.
static bool conjugate(const Poly& p, const Poly& q, Term& a, Term& b) {
  if (p.n != 2 || q.n != 2) return false;
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
      const Term& o1 = p.t[1 - i];
      const Term& o2 = q.t[1 - j];
      if (sameTerm(p.t[i], q.t[j]) && o1.e == o2.e && req(o1.c, rneg(o2.c))) {
        a = p.t[i];
        b = o1;
        if (b.c.n < 0) b.c = rneg(b.c);
        return true;
      }
    }
  return false;
}

static void identityConjugate(const Poly& p, const Poly& q, const Term& a, const Term& b, Poly& out) {
  emitOnce(Kind::Note, "Identité remarquable : (a + b)(a - b) = a² - b²", kOnceConjugate);
  Line l;
  l.c('(');
  putPoly(l, p);
  l.s(")(");
  putPoly(l, q);
  l.s(") = ");
  putMonoSquared(l, a.c, a.e);
  l.s(" - ");
  putMonoSquared(l, b.c, b.e);
  emit(Kind::Step, l);
  pmul(out, p, q);
  Line r;
  r.s("= ");
  putPoly(r, out);
  emit(Kind::Step, r);
}

static void expandPower(const Poly& base, int exp, Poly& out) {
  if (exp == 1) {
    pcopy(out, base);
    return;
  }
  if (exp == 2) {
    if (base.n == 2)
      identitySquare(base, out);
    else
      showProduct(base, base, out);
    return;
  }
  if (exp > 4) {
    emit(Kind::Note, "Puissance élevée : calcul direct");
    ppow(out, base, exp);
    Line l;
    l.c('(');
    putPoly(l, base);
    l.c(')');
    putSup(l, exp);
    l.s(" = ");
    putPoly(l, out);
    emit(Kind::Step, l);
    return;
  }
  Line n;
  n.c('(');
  putPoly(n, base);
  n.c(')');
  putSup(n, exp);
  n.s(" = (");
  putPoly(n, base);
  n.c(')');
  putSup(n, exp - 1);
  n.c('(');
  putPoly(n, base);
  n.c(')');
  emit(Kind::Note, n);
  int m = pmark();
  Poly* cur = palloc();
  Poly* next = palloc();
  expandPower(base, exp - 1, *cur);
  showProduct(*cur, base, *next);
  pcopy(out, *next);
  prelease(m);
}

// Développe un terme. `absorbed` : le signe du terme est déjà dans `out`.
static void expandTerm(int sign, int node, Poly& out, bool& absorbed) {
  int m = pmark();
  TermInfo ti;
  absorbed = false;
  if (!analyzeTerm(node, ti)) return;
  bool unitCoef = rone(ti.coef) && ti.mono == 0;
  if (sign < 0 && (ti.nb == 0 || !unitCoef)) {
    ti.coef = rneg(ti.coef);
    absorbed = true;
    unitCoef = false;
  }
  if (ti.nb == 0) {
    pmono(out, ti.coef, ti.mono);
    prelease(m);
    return;
  }
  Poly* pol[kMaxBrackets] = {};
  for (int i = 0; i < ti.nb && !failed(); i++) {
    if (ti.br[i].exp == 1) {
      pol[i] = ti.br[i].base;
    } else {
      pol[i] = palloc();
      expandPower(*ti.br[i].base, ti.br[i].exp, *pol[i]);
    }
  }
  Poly* cur = pol[0];
  if (!cur) {
    prelease(m);
    return;
  }
  Term a, b;
  if (ti.nb == 2 && ti.br[0].exp == 1 && ti.br[1].exp == 1 && conjugate(*pol[0], *pol[1], a, b)) {
    cur = palloc();
    identityConjugate(*pol[0], *pol[1], a, b, *cur);
  } else {
    for (int i = 1; i < ti.nb && !failed(); i++) {
      Poly* next = palloc();
      showProduct(*cur, *pol[i], *next);
      cur = next;
    }
  }
  if (!unitCoef && !failed()) {
    Poly* mono = palloc();
    pmono(*mono, ti.coef, ti.mono);
    Poly* next = palloc();
    if (mono->n == 0)
      pzero(*next);
    else
      showProduct(*mono, *cur, *next);
    cur = next;
  }
  pcopy(out, *cur);
  prelease(m);
}

void toolExpand(int root) {
  {
    Line l;
    l.s("A = ");
    putNode(l, root);
    emit(Kind::Step, l);
  }
  STerm terms[kMaxSumTerms];
  int nt = flattenSum(root, terms);
  if (failed()) return;
  int m0 = pmark();
  Poly* total = palloc();
  Poly* raw = palloc();
  bool rawOk = true, anyNeg = false;
  Line asmLine;
  asmLine.s("A = ");
  int itemsBefore = report()->count;
  for (int t = 0; t < nt && !failed(); t++) {
    int m = pmark();
    Poly* p = palloc();
    bool absorbed;
    expandTerm(terms[t].sign, terms[t].node, *p, absorbed);
    if (failed()) break;
    int s = absorbed ? 1 : terms[t].sign;
    if (s < 0 && p->n >= 2) {
      asmLine.s(t == 0 ? "-(" : " - (");
      putPoly(asmLine, *p);
      asmLine.c(')');
      anyNeg = true;
    } else {
      if (s < 0) pscale(*p, R(-1));
      s = 1;
      if (p->n || t == 0) putPolyCont(asmLine, *p, t == 0);
    }
    for (int i = 0; i < p->n; i++)
      if (!pappend(*raw, rmul(p->t[i].c, R(s)), p->t[i].e)) rawOk = false;
    paddScaled(*total, *p, R(s));
    prelease(m);
  }
  if (failed()) return;
  bool steps = report()->count > itemsBefore;
  if (!asmLine.over) emit(Kind::Step, asmLine);
  if (anyNeg) {
    emitOnce(Kind::Note, "On supprime les parenthèses précédées d'un signe - : on change les signes", kOnceSigns);
  }
  if (rawOk) {
    Line l;
    l.s("A = ");
    putPoly(l, *raw);
    emit(Kind::Step, l);
  }
  Line res;
  res.s("A = ");
  putPoly(res, *total);
  if (!steps && report()->count == 1 && res.eq(report()->items[0].text))
    emit(Kind::Note, "L'expression est déjà développée et réduite");
  emit(Kind::Result, res);
  prelease(m0);
}

}  // namespace lw::math
