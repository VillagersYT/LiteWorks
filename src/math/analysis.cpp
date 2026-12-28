// Dérivée pas à pas et étude des variations, tangente, limites.

#include "math/analysis.h"

#include <string.h>

namespace lw::math {

// ---------------------------------------------------------------- points

void ptFromRat(Pt& p, Rat r) {
  p.v = rdouble(r);
  p.node = (int16_t)sNum(r);
  Str s;
  s.init(p.text, sizeof p.text);
  putRat(s, r);
}

void ptFromNode(Pt& p, int node) {
  p.node = (int16_t)node;
  if (!sValue(node, &p.v)) p.v = 0;
  sPutShort(p.text, sizeof p.text, node);
}

void ptFromRoot(Pt& p, const Root& r) {
  if (r.b.n == 0 || r.d == 1) {
    ptFromRat(p, r.a);
    return;
  }
  p.v = r.v;
  p.node = -1;
  Str s;
  s.init(p.text, sizeof p.text);
  putRoot(s, r);
  if (s.over) {
    s.init(p.text, sizeof p.text);
    s.s("≈ ");
    putApprox(s, r.v);
  }
}

bool samePt(double a, double b) {
  double d = a - b, m = a < 0 ? -a : a;
  if (d < 0) d = -d;
  if (m < 1) m = 1;
  return d < 1e-9 * m;
}

void sortPts(Pt* p, int n) {
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && p[j - 1].v > p[j].v; j--) {
      Pt t = p[j];
      p[j] = p[j - 1];
      p[j - 1] = t;
    }
}

static bool addPt(Pt* out, int& n, int cap, const Pt& p) {
  for (int i = 0; i < n; i++)
    if (samePt(out[i].v, p.v)) return true;
  if (n >= cap) return false;
  out[n++] = p;
  return true;
}

bool polyZeros(const Poly& p, Pt* out, int& n, int cap) {
  int d = pdeg(p);
  if (d <= 0) return true;
  if (d == 1) {
    Pt z;
    ptFromRat(z, rdiv(rneg(pcoef(p, 0)), pcoef(p, expOf(0, 1))));
    return addPt(out, n, cap, z);
  }
  if (d == 2) {
    Rat a, b, c;
    quadCoefs(p, 0, a, b, c);
    Quad q;
    quadCompute(a, b, c, q);
    for (int i = 0; i < q.count; i++) {
      Pt z;
      ptFromRoot(z, q.r[i]);
      if (!addPt(out, n, cap, z)) return false;
    }
    return !failed();
  }
  int m = pmark();
  Poly* w = palloc();
  pcopy(*w, p);
  Attempt at;
  at.begin();
  FState& fs = g_fs;
  fsInit(fs, w);
  factorProcess(fs, nullptr, true);
  bool ok = !at.end();
  if (ok && expGet(fs.mono, 0) > 0) {
    Pt z;
    ptFromRat(z, R(0));
    ok = addPt(out, n, cap, z);
  }
  // Copie des facteurs (g_fs est partagé).
  Poly* fac[kMaxFactors];
  int nf = ok ? fs.n : 0;
  for (int i = 0; i < nf; i++) {
    fac[i] = fs.f[i].p;
    if (!fac[i] || pdeg(*fac[i]) > 2) ok = false;
  }
  for (int i = 0; ok && i < nf; i++) ok = polyZeros(*fac[i], out, n, cap);
  prelease(m);
  return ok && !failed();
}

// ---------------------------------------------------------------- utilitaires

void emitExpr(Kind kind, const char* prefix, int n, const char* suffix) {
  Line l;
  l.s(prefix);
  sPut(l, n);
  if (suffix) l.s(suffix);
  emit(kind, l);
}

void valueAt(char* dst, int size, int f, const Pt& p) {
  Attempt at;
  at.begin();
  int m = smark();
  bool done = false;
  if (p.node >= 0) {
    int v = simp(sSubst(f, p.node));
    if (!failed()) {
      sPutShort(dst, size, v);
      done = true;
    }
  }
  at.end();
  srelease(m);
  if (done) return;
  Str s;
  s.init(dst, size);
  double y;
  if (sEval(f, p.v, &y)) {
    s.s("≈ ");
    putApprox(s, y);
  } else {
    s.c('?');
  }
}

static int pdegOf(int n) {
  int m = pmark();
  Poly* p = palloc();
  int d = sToPoly(n, *p) ? pdeg(*p) : -1;
  prelease(m);
  return d;
}

// Zéros d'une somme c·e^u + k ou c·ln(u) + k (u affine), ou somme positive.
// false si la forme n'est pas reconnue.
static bool specialZeros(int g, Pt* out, int& n, int cap) {
  if (sPositive(g) == 1) return true;
  int16_t terms[8];
  int nt = sTerms(g, terms, 8);
  int atom = -1;
  Rat c = R(0);
  int K = sInt(0);
  int m = pmark();
  for (int i = 0; i < nt; i++) {
    int t = terms[i];
    if (!sHasX(t)) {
      K = sBin(S::Add, K, t);
      continue;
    }
    Parts pr;
    if (atom >= 0 || !sSplit(t, pr, false) || pr.n != 1 || pr.e[0] != 1 || pdeg(*pr.P) > 0 ||
        (sop(pr.node[0]) != S::Exp && sop(pr.node[0]) != S::Ln)) {
      prelease(m);
      return false;
    }
    atom = pr.node[0];
    c = pr.c;
  }
  prelease(m);
  if (atom < 0 || c.n == 0) return false;
  int u = sa(atom);
  Poly* P = palloc();
  bool ok = sToPoly(u, *P) && pdeg(*P) == 1;
  Rat al = pcoef(*P, expOf(0, 1)), be = pcoef(*P, 0);
  prelease(m);
  if (!ok) return false;
  int w = simp(sBin(S::Div, sUn(S::Neg, K), sNum(c)));
  double wv;
  if (failed() || !sValue(w, &wv)) return false;
  int target;
  if (sop(atom) == S::Exp) {
    if (wv <= 0) return true;  // e^u > 0 : jamais nul
    target = sUn(S::Ln, w);
  } else {
    target = sUn(S::Exp, w);
  }
  int x = simp(sBin(S::Div, sBin(S::Sub, target, sNum(be)), sNum(al)));
  if (failed()) return false;
  Pt z;
  ptFromNode(z, x);
  return addPt(out, n, cap, z);
}

// ---------------------------------------------------------------- ensemble de définition

namespace {

struct Bound {
  bool inf, closed;
  Pt p;
};

struct Domain {
  bool ok, empty;
  Bound lo, hi;
  int nf;
  Pt forb[4];
};

void domInit(Domain& D) {
  D.ok = true;
  D.empty = false;
  D.lo.inf = D.hi.inf = true;
  D.lo.closed = D.hi.closed = false;
  D.nf = 0;
}

void domLower(Domain& D, const Pt& p, bool closed) {
  if (D.lo.inf || p.v > D.lo.p.v || (samePt(p.v, D.lo.p.v) && !closed)) {
    if (!D.lo.inf && samePt(p.v, D.lo.p.v)) {
      D.lo.closed = D.lo.closed && closed;
      return;
    }
    D.lo.inf = false;
    D.lo.closed = closed;
    D.lo.p = p;
  }
}

void domUpper(Domain& D, const Pt& p, bool closed) {
  if (D.hi.inf || p.v < D.hi.p.v || (samePt(p.v, D.hi.p.v) && !closed)) {
    if (!D.hi.inf && samePt(p.v, D.hi.p.v)) {
      D.hi.closed = D.hi.closed && closed;
      return;
    }
    D.hi.inf = false;
    D.hi.closed = closed;
    D.hi.p = p;
  }
}

void domForbid(Domain& D, const Pt& p) {
  if (!addPt(D.forb, D.nf, 4, p)) D.ok = false;
}

bool inside(const Domain& D, double v) {
  if (!D.lo.inf && (v < D.lo.p.v || samePt(v, D.lo.p.v))) return false;
  if (!D.hi.inf && (v > D.hi.p.v || samePt(v, D.hi.p.v))) return false;
  return true;
}

// u > 0 (strict) ou u ≥ 0 ; u canonique.
void domGreater(Domain& D, int u, bool strict) {
  if (!sHasX(u)) {
    double v;
    if (!sValue(u, &v) || v < 0 || (strict && v == 0)) D.empty = true;
    return;
  }
  int pos = sPositive(u);
  if (pos == 1 || (pos == 2 && !strict)) return;
  int m = pmark();
  Poly* p = palloc();
  if (sToPoly(u, *p)) {
    int d = pdeg(*p);
    if (d == 1) {
      Rat a = pcoef(*p, expOf(0, 1)), b = pcoef(*p, 0);
      Pt r;
      ptFromRat(r, rdiv(rneg(b), a));
      if (a.n > 0)
        domLower(D, r, !strict);
      else
        domUpper(D, r, !strict);
    } else if (d == 2) {
      Rat a, b, c;
      quadCoefs(*p, 0, a, b, c);
      Quad q;
      quadCompute(a, b, c, q);
      if (q.count == 0) {
        if (a.n < 0) D.empty = true;
      } else if (q.count == 1) {
        Pt r;
        ptFromRoot(r, q.r[0]);
        if (a.n > 0) {
          if (strict) domForbid(D, r);
        } else {
          D.ok = false;
        }
      } else {
        Pt r0, r1;
        ptFromRoot(r0, q.r[0]);
        ptFromRoot(r1, q.r[1]);
        if (r0.v > r1.v) {
          Pt t = r0;
          r0 = r1;
          r1 = t;
        }
        if (a.n < 0) {
          domLower(D, r0, !strict);
          domUpper(D, r1, !strict);
        } else {
          D.ok = false;  // deux intervalles
        }
      }
    } else {
      D.ok = false;
    }
  } else {
    D.ok = false;
  }
  prelease(m);
}

void domNonZero(Domain& D, int b) {
  if (!sHasX(b)) {
    if (sIsZero(b)) fail(kErrDivZero);
    return;
  }
  if (sPositive(b) == 1) return;
  int m = pmark();
  Parts pr;
  Pt z[6];
  int nz = 0;
  bool ok = sSplit(b, pr, false) && polyZeros(*pr.P, z, nz, 6);
  for (int i = 0; ok && i < pr.n; i++) {
    if (pr.e[i] < 0) continue;
    int f = pr.node[i];
    if (pr.poly[i]) {
      Poly* q = palloc();
      ok = sToPoly(f, *q) && polyZeros(*q, z, nz, 6);
      continue;
    }
    switch (sop(f)) {
      case S::Exp: break;
      case S::Sqrt: {
        Poly* q = palloc();
        if (sToPoly(sa(f), *q))
          ok = polyZeros(*q, z, nz, 6);
        else
          ok = sPositive(sa(f)) == 1;
        break;
      }
      case S::Ln: {
        // ln u ≠ 0 ⇔ u ≠ 1
        Poly* q = palloc();
        if (sToPoly(sa(f), *q)) {
          paddTerm(*q, R(-1), 0);
          ok = polyZeros(*q, z, nz, 6);
        } else {
          ok = false;
        }
        break;
      }
      case S::Add: ok = specialZeros(f, z, nz, 6); break;
      default: ok = false; break;
    }
  }
  prelease(m);
  if (!ok) {
    D.ok = false;
    return;
  }
  for (int i = 0; i < nz; i++) domForbid(D, z[i]);
}

void walkDom(Domain& D, int n) {
  if (failed() || !sHasX(n)) return;
  const SNode s = g_sn[n];
  switch (s.op) {
    case S::Ln:
      walkDom(D, s.a);
      domGreater(D, simp(s.a), true);
      return;
    case S::Sqrt:
      walkDom(D, s.a);
      domGreater(D, simp(s.a), false);
      return;
    case S::Div:
      walkDom(D, s.a);
      walkDom(D, s.b);
      domNonZero(D, simp(s.b));
      return;
    case S::Add:
    case S::Sub:
    case S::Mul:
      walkDom(D, s.a);
      walkDom(D, s.b);
      return;
    case S::Neg:
    case S::Pow:
    case S::Exp:
    case S::Sin:
    case S::Cos: walkDom(D, s.a); return;
    default: return;
  }
}

void domFinish(Domain& D) {
  if (!D.lo.inf && !D.hi.inf) {
    if (D.lo.p.v > D.hi.p.v || (samePt(D.lo.p.v, D.hi.p.v) && !(D.lo.closed && D.hi.closed))) D.empty = true;
    if (samePt(D.lo.p.v, D.hi.p.v)) D.ok = false;  // un seul point
  }
  int k = 0;
  for (int i = 0; i < D.nf; i++) {
    const Pt& p = D.forb[i];
    if (!D.lo.inf && samePt(p.v, D.lo.p.v)) {
      D.lo.closed = false;
      continue;
    }
    if (!D.hi.inf && samePt(p.v, D.hi.p.v)) {
      D.hi.closed = false;
      continue;
    }
    if (inside(D, p.v)) D.forb[k++] = p;
  }
  D.nf = k;
  sortPts(D.forb, D.nf);
}

void putLeft(Str& s, const Bound& b) {
  if (b.inf) {
    s.s("]-∞");
    return;
  }
  s.c(b.closed ? '[' : ']').s(b.p.text);
}

void putRight(Str& s, const Bound& b) {
  if (b.inf) {
    s.s("+∞[");
    return;
  }
  s.s(b.p.text).c(b.closed ? ']' : '[');
}

void putDomain(Str& s, const Domain& D) {
  if (D.lo.inf && D.hi.inf && D.nf == 0) {
    s.s("ℝ");
    return;
  }
  Bound left = D.lo;
  for (int i = 0; i <= D.nf; i++) {
    Bound right;
    if (i < D.nf) {
      right.inf = false;
      right.closed = false;
      right.p = D.forb[i];
    } else {
      right = D.hi;
    }
    if (i) s.s(" ∪ ");
    putLeft(s, left);
    s.s(" ; ");
    putRight(s, right);
    if (i < D.nf) {
      left.inf = false;
      left.closed = false;
      left.p = D.forb[i];
    }
  }
}

// ---------------------------------------------------------------- explication de la dérivée

void derivLine(const char* name, int u) {
  Line l;
  l.s(name).s(" = ");
  sPut(l, u);
  l.s(" ; ").s(name).s("' = ");
  sPut(l, sDerivSimp((u)));
  emit(Kind::Step, l);
}

void ruleWith(const char* rule, int u) {
  Line l;
  l.s(rule).s(" avec u = ");
  sPut(l, u);
  emit(Kind::Note, l);
}

void explain(int f, int depth) {
  if (failed() || depth > 2) return;
  int n = f;
  if (sop(n) == S::Neg) {
    emit(Kind::Note, "(-u)' = -u'");
    n = sa(n);
  }
  if (!sHasX(n)) {
    emit(Kind::Note, "La dérivée d'une constante est nulle");
    return;
  }
  if (sIsPoly(n)) {
    emit(Kind::Note, "Polynôme : (xⁿ)' = n×x^(n-1), (ku)' = ku', (u + v)' = u' + v'");
    return;
  }
  int a = sa(n), b = sb(n);
  switch (sop(n)) {
    case S::Add:
    case S::Sub: {
      emit(Kind::Note, "Somme : (u + v)' = u' + v'");
      int16_t t[8];
      int nt = 0;
      int u = n;
      while ((sop(u) == S::Add || sop(u) == S::Sub) && nt < 7) {
        t[nt++] = (int16_t)sb(u);
        u = sa(u);
      }
      t[nt++] = (int16_t)u;
      for (int i = nt - 1; i >= 0 && !failed(); i--) {
        int term = t[i];
        if (sop(term) == S::Neg) term = sa(term);
        Line l;
        l.c('(');
        sPut(l, term);
        l.s(")' = ");
        sPut(l, sDerivSimp((term)));
        emit(Kind::Step, l);
      }
      return;
    }
    case S::Mul:
      if (!sHasX(a) || !sHasX(b)) {
        emit(Kind::Note, "(ku)' = ku' (k constante)");
        explain(sHasX(a) ? a : b, depth + 1);
        return;
      }
      emit(Kind::Note, "Produit : (uv)' = u'v + uv'");
      derivLine("u", a);
      derivLine("v", b);
      emitExpr(Kind::Step, "f'(x) = u'v + uv' = ",
               sBin(S::Add, sBin(S::Mul, sDerivSimp((a)), b), sBin(S::Mul, a, sDerivSimp((b)))));
      return;
    case S::Div:
      if (!sHasX(b)) {
        emit(Kind::Note, "(u/k)' = u'/k (k constante)");
        explain(a, depth + 1);
        return;
      }
      if (!sHasX(a)) {
        emit(Kind::Note, "(k/v)' = -kv'/v² (k constante)");
        derivLine("v", b);
        emitExpr(Kind::Step, "f'(x) = ",
                 sUn(S::Neg, sBin(S::Div, sBin(S::Mul, a, sDerivSimp((b))), sPow(b, 2))));
        return;
      }
      emit(Kind::Note, "Quotient : (u/v)' = (u'v - uv')/v²");
      derivLine("u", a);
      derivLine("v", b);
      emitExpr(Kind::Step, "f'(x) = ",
               sBin(S::Div, sBin(S::Sub, sBin(S::Mul, sDerivSimp((a)), b), sBin(S::Mul, a, sDerivSimp((b)))),
                    sPow(b, 2)));
      return;
    case S::Pow:
      ruleWith("(uⁿ)' = n×u'×u^(n-1)", a);
      derivLine("u", a);
      return;
    case S::Exp:
      if (sop(a) == S::X) {
        emit(Kind::Note, "(e^x)' = e^x");
        return;
      }
      ruleWith("(e^u)' = u'e^u", a);
      derivLine("u", a);
      return;
    case S::Ln:
      ruleWith("(ln u)' = u'/u", a);
      derivLine("u", a);
      return;
    case S::Sqrt:
      ruleWith("(√u)' = u'/(2√u)", a);
      derivLine("u", a);
      return;
    case S::Sin:
    case S::Cos:
      ruleWith(sop(n) == S::Sin ? "(sin u)' = u' cos(u)" : "(cos u)' = -u' sin(u)", a);
      derivLine("u", a);
      return;
    default: return;
  }
}

// ---------------------------------------------------------------- étude des variations

struct Row {
  int16_t node;  // facteur (ou sa puissance) évalué pour le signe
  bool den;
  uint8_t zmask;  // zéros parmi s_pts
  char label[SignTable::kTextSize];
};
constexpr int kMaxRows = SignTable::kMaxRows - 1;
constexpr int kMaxPts = 6;
Row s_rows[kMaxRows];
int s_nrows;
Pt s_pts[kMaxPts + 1];
bool s_forb[kMaxPts + 1];
int s_npts;
const Domain* s_dom;

bool addRow(int node, bool den, const char* label) {
  if (s_nrows >= kMaxRows) return false;
  Row& r = s_rows[s_nrows++];
  r.node = (int16_t)node;
  r.den = den;
  r.zmask = 0;
  Str s;
  s.init(r.label, sizeof r.label);
  if (label) {
    s.s(label);
  } else {
    sPut(s, node);
  }
  if (s.over) {
    s.init(r.label, sizeof r.label);
    s.s(den ? "dénominateur" : "facteur");
  }
  return true;
}

// Ajoute les zéros (dans l'intervalle ouvert du domaine) à la dernière ligne.
bool rowZeros(const Pt* z, int nz) {
  Row& r = s_rows[s_nrows - 1];
  for (int i = 0; i < nz; i++) {
    if (!inside(*s_dom, z[i].v)) continue;
    int at = -1;
    for (int k = 0; k < s_npts; k++)
      if (samePt(s_pts[k].v, z[i].v)) at = k;
    if (at < 0) {
      if (s_npts >= kMaxPts) return false;
      at = s_npts++;
      s_pts[at] = z[i];
      s_forb[at] = false;
    }
    r.zmask = (uint8_t)(r.zmask | (1u << at));
    if (r.den) s_forb[at] = true;
  }
  return true;
}

bool polyRows(const Poly& p, int mult, bool den) {
  int m = pmark();
  bool ok = true;
  if (pdeg(p) <= 2) {
    int node = sPow(sFromPoly(p), mult);
    Pt z[2];
    int nz = 0;
    ok = addRow(node, den, nullptr) && polyZeros(p, z, nz, 2) && rowZeros(z, nz);
  } else {
    Poly* w = palloc();
    pcopy(*w, p);
    Attempt at;
    at.begin();
    FState& fs = g_fs;
    fsInit(fs, w);
    factorProcess(fs, nullptr, true);
    ok = !at.end();
    Poly* fac[kMaxFactors];
    int mul[kMaxFactors];
    int nf = ok ? fs.n : 0;
    Rat k = fs.k;
    int mono = ok ? expGet(fs.mono, 0) : 0;
    for (int i = 0; i < nf; i++) {
      fac[i] = fs.f[i].p;
      mul[i] = fs.f[i].mult;
      if (!fac[i] || pdeg(*fac[i]) > 2) ok = false;
    }
    if (ok && k.n < 0 && mult % 2) ok = addRow(sNum(k), den, nullptr);
    if (ok && mono > 0) {
      Pt z;
      ptFromRat(z, R(0));
      ok = addRow(sPow(sLeaf(S::X), mono * mult), den, nullptr) && rowZeros(&z, 1);
    }
    for (int i = 0; ok && i < nf; i++) ok = polyRows(*fac[i], mul[i] * mult, den);
  }
  prelease(m);
  return ok && !failed();
}

bool factorRows(int fp) {
  s_nrows = 0;
  int m = pmark();
  Parts pr;
  bool ok = sSplit(fp, pr, false);
  if (ok && pr.c.n < 0) ok = addRow(sNum(pr.c), false, nullptr);
  if (ok && pdeg(*pr.P) > 0) {
    // Partie polynomiale : facteur unique (développé) ou factorisé.
    ok = polyRows(*pr.P, 1, false);
  }
  for (int i = 0; ok && i < pr.n; i++) {
    int f = pr.node[i], e = pr.e[i];
    bool den = e < 0;
    int mult = den ? -e : e;
    if (pr.poly[i]) {
      Poly* q = palloc();
      ok = sToPoly(f, *q) && polyRows(*q, mult, den);
      continue;
    }
    int node = sPow(f, mult);
    switch (sop(f)) {
      case S::Exp:
      case S::Sqrt: ok = addRow(node, den, nullptr); break;
      case S::Ln: {
        Poly* q = palloc();
        Pt z[2];
        int nz = 0;
        ok = sToPoly(sa(f), *q);
        if (ok) {
          paddTerm(*q, R(-1), 0);
          ok = pdeg(*q) <= 2 && addRow(node, den, nullptr) && polyZeros(*q, z, nz, 2) && rowZeros(z, nz);
        }
        break;
      }
      case S::Add: {
        Pt z[2];
        int nz = 0;
        ok = specialZeros(f, z, nz, 2) && addRow(node, den, nullptr) && rowZeros(z, nz);
        break;
      }
      default: ok = false; break;
    }
  }
  prelease(m);
  return ok && !failed();
}

double sampleIn(int j) {
  // Intervalle j : entre le point j-1 (ou la borne basse) et le point j.
  bool loInf = j == 0 ? s_dom->lo.inf : false;
  bool hiInf = j == s_npts ? s_dom->hi.inf : false;
  double lo = j == 0 ? s_dom->lo.p.v : s_pts[j - 1].v;
  double hi = j == s_npts ? s_dom->hi.p.v : s_pts[j].v;
  if (loInf && hiInf) return 0;
  if (loInf) return hi - 1 - (hi < 0 ? -hi : hi) * 0.5;
  if (hiInf) return lo + 1 + (lo < 0 ? -lo : lo) * 0.5;
  return 0.5 * (lo + hi);
}

void limitText(char* dst, int size, int f, LDir dir, const Pt* p) {
  Attempt at;
  at.begin();
  int m = smark();
  LVal l = limitOf(f, dir, p ? p->node : 0, p ? p->v : 0, false);
  Str s;
  s.init(dst, size);
  if (!failed()) {
    if (l.kind == LKind::Fin) {
      sPutShort(dst, size, l.node);
    } else if (l.kind != LKind::Undef) {
      putLimit(s, l);
    }
  }
  at.end();
  srelease(m);
}

void copyText(char* dst, int size, const char* src) {
  Str s;
  s.init(dst, size);
  s.s(src);
}

bool study(int f, int fp, const Domain& D) {
  s_dom = &D;
  s_npts = 0;
  if (!factorRows(fp)) return false;
  // Valeurs interdites du domaine.
  for (int i = 0; i < D.nf; i++) {
    int at = -1;
    for (int k = 0; k < s_npts; k++)
      if (samePt(s_pts[k].v, D.forb[i].v)) at = k;
    if (at < 0) {
      if (s_npts >= kMaxPts) return false;
      at = s_npts++;
      s_pts[at] = D.forb[i];
    }
    s_forb[at] = true;
  }
  // Tri des points (et des masques des lignes).
  int order[kMaxPts];
  for (int i = 0; i < s_npts; i++) order[i] = i;
  for (int i = 1; i < s_npts; i++)
    for (int j = i; j > 0 && s_pts[order[j - 1]].v > s_pts[order[j]].v; j--) {
      int t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
    }
  Pt sorted[kMaxPts];
  bool sf[kMaxPts];
  for (int i = 0; i < s_npts; i++) {
    sorted[i] = s_pts[order[i]];
    sf[i] = s_forb[order[i]];
  }
  for (int r = 0; r < s_nrows; r++) {
    uint8_t mask = 0;
    for (int i = 0; i < s_npts; i++)
      if (s_rows[r].zmask & (1u << order[i])) mask = (uint8_t)(mask | (1u << i));
    s_rows[r].zmask = mask;
  }
  for (int i = 0; i < s_npts; i++) {
    s_pts[i] = sorted[i];
    s_forb[i] = sf[i];
  }
  // Signes sur chaque intervalle.
  int cells = 2 * s_npts + 1;
  char rowCells[kMaxRows][2 * kMaxPts + 2];
  char last[2 * kMaxPts + 2];
  for (int j = 0; j <= s_npts; j++) {
    double x = sampleIn(j);
    int prod = 1;
    for (int r = 0; r < s_nrows; r++) {
      double v;
      if (!sEval(s_rows[r].node, x, &v) || v == 0) return false;
      rowCells[r][2 * j] = v > 0 ? '+' : '-';
      if (v < 0) prod = -prod;
    }
    double d;
    if (!sEval(fp, x, &d) || d == 0) return false;
    if ((d > 0) != (prod > 0)) return false;  // contrôle
    last[2 * j] = d > 0 ? '+' : '-';
  }
  for (int i = 0; i < s_npts; i++) {
    int c = 2 * i + 1;
    bool zero = false, bar = s_forb[i];
    for (int r = 0; r < s_nrows; r++) {
      bool z = s_rows[r].zmask & (1u << i);
      rowCells[r][c] = z ? (s_rows[r].den ? 'D' : '0') : '|';
      if (z && !s_rows[r].den) zero = true;
    }
    last[c] = bar ? 'D' : (zero ? '0' : '|');
  }
  // Tableau de signes.
  Report* rep = report();
  if (rep->signTableCount >= Report::kMaxSignTables) return false;
  int idx = rep->signTableCount;
  SignTable& t = rep->signTables[idx];
  t.rootCount = s_npts;
  for (int i = 0; i < s_npts; i++) copyText(t.roots[i], SignTable::kTextSize, s_pts[i].text);
  copyText(t.ends[0], sizeof t.ends[0], D.lo.inf ? "" : D.lo.p.text);
  copyText(t.ends[1], sizeof t.ends[1], D.hi.inf ? "" : D.hi.p.text);
  t.rowCount = 0;
  bool showRows = s_nrows > 1;
  if (showRows)
    for (int r = 0; r < s_nrows; r++) {
      copyText(t.labels[t.rowCount], SignTable::kTextSize, s_rows[r].label);
      for (int c = 0; c < cells; c++) t.cells[t.rowCount][c] = rowCells[r][c];
      t.cells[t.rowCount][cells] = 0;
      t.rowCount++;
    }
  copyText(t.labels[t.rowCount], SignTable::kTextSize, "f'(x)");
  for (int c = 0; c < cells; c++) t.cells[t.rowCount][c] = last[c];
  t.cells[t.rowCount][cells] = 0;
  t.rowCount++;
  // Tableau de variations (bornes + 5 points au plus).
  bool var = s_npts + 2 <= VariationTable::kMaxCols;
  VariationTable& vt = rep->varTable;
  if (var) {
    vt.count = s_npts + 2;
    copyText(vt.label, VariationTable::kText, "f(x)");
    for (int i = 0; i < vt.count; i++) {
      vt.x[i][0] = vt.y[i][0] = vt.y2[i][0] = 0;
      vt.forbidden[i] = false;
      vt.dir[i] = 0;
    }
    for (int j = 0; j <= s_npts; j++) vt.dir[j] = (int8_t)(last[2 * j] == '+' ? 1 : -1);
    const int kT = VariationTable::kText;
    // Borne gauche.
    if (D.lo.inf) {
      copyText(vt.x[0], kT, "-∞");
      limitText(vt.y[0], kT, f, LDir::NInf, nullptr);
    } else {
      copyText(vt.x[0], kT, D.lo.p.text);
      if (D.lo.closed)
        valueAt(vt.y[0], kT, f, D.lo.p);
      else if (D.lo.p.node >= 0)
        limitText(vt.y[0], kT, f, LDir::Right, &D.lo.p);
    }
    for (int i = 0; i < s_npts; i++) {
      int c = i + 1;
      copyText(vt.x[c], kT, s_pts[i].text);
      if (s_forb[i]) {
        vt.forbidden[c] = true;
        if (s_pts[i].node >= 0) {
          limitText(vt.y[c], kT, f, LDir::Left, &s_pts[i]);
          limitText(vt.y2[c], kT, f, LDir::Right, &s_pts[i]);
        }
      } else {
        valueAt(vt.y[c], kT, f, s_pts[i]);
      }
    }
    int c = s_npts + 1;
    if (D.hi.inf) {
      copyText(vt.x[c], kT, "+∞");
      limitText(vt.y[c], kT, f, LDir::PInf, nullptr);
    } else {
      copyText(vt.x[c], kT, D.hi.p.text);
      if (D.hi.closed)
        valueAt(vt.y[c], kT, f, D.hi.p);
      else if (D.hi.p.node >= 0)
        limitText(vt.y[c], kT, f, LDir::Left, &D.hi.p);
    }
  }
  if (failed()) return false;
  // Émission.
  for (int r = 0; r < s_nrows; r++) {
    int node = s_rows[r].node;
    if (sop(node) == S::Exp || (sop(node) == S::Pow && sop(sa(node)) == S::Exp)) {
      Line l;
      sPut(l, node);
      l.s(" > 0 pour tout x");
      emit(Kind::Note, l);
    } else if (s_rows[r].den && s_rows[r].zmask == 0 && sPositive(node)) {
      Line l;
      sPut(l, node);
      l.s(" > 0 sur D");
      emit(Kind::Note, l);
    }
  }
  if (s_nrows == 1 && sIsPoly(fp) && pdegOf(fp) == 2) emit(Kind::Note, "Un trinôme est du signe de a sauf entre ses racines");
  rep->signTableCount++;
  if (emit(Kind::SignTable, "")) rep->items[rep->count - 1].table = (uint8_t)idx;
  if (var) {
    rep->hasVarTable = true;
    emit(Kind::VarTable, "");
    // Extremums.
    for (int i = 0; i < s_npts; i++) {
      if (s_forb[i] || vt.dir[i] == vt.dir[i + 1]) continue;
      Line l;
      l.s("f admet un ").s(vt.dir[i] > 0 ? "maximum" : "minimum").s(" local en x = ").s(s_pts[i].text);
      l.s(" : f(").s(s_pts[i].text).s(") = ").s(vt.y[i + 1]);
      emit(Kind::Note, l);
    }
  } else {
    emit(Kind::Note, "Trop de valeurs remarquables pour le tableau de variations");
  }
  return true;
}

}  // namespace

// ---------------------------------------------------------------- Dérivée

void toolDerivative(const char* input) {
  SExpr e;
  if (!sParse(input, e, 0)) return;
  int f = e.root;
  emitExpr(Kind::Step, "f(x) = ", f);
  Domain D;
  domInit(D);
  walkDom(D, f);
  if (failed()) return;
  domFinish(D);
  if (D.empty) {
    fail("f n'est définie pour aucun réel");
    return;
  }
  if (D.ok) {
    Line l;
    l.s("Ensemble de définition : D = ");
    putDomain(l, D);
    emit(Kind::Note, l);
  }
  emit(Kind::Title, "Dérivée");
  explain(f, 0);
  int fp = sDerivSimp((f));
  if (failed()) return;
  emitExpr(Kind::Result, "f'(x) = ", fp);
  if (!sHasX(f)) return;
  emit(Kind::Title, "Étude des variations");
  if (!D.ok) {
    emit(Kind::Note, "Ensemble de définition non déterminé : étude des variations non traitée");
    return;
  }
  if (sIsZero(fp)) {
    emit(Kind::Note, "f'(x) = 0 : f est constante");
    return;
  }
  // La dérivée est étudiée sur l'intérieur du domaine.
  if (D.lo.closed || D.hi.closed) {
    double v;
    bool bad = (D.lo.closed && !sEval(fp, D.lo.p.v, &v)) || (D.hi.closed && !sEval(fp, D.hi.p.v, &v));
    if (bad) emit(Kind::Note, "f n'est pas dérivable aux bornes où √ s'annule");
  }
  Attempt at;
  at.begin();
  Report* rep = report();
  int savedCount = rep->count, savedTables = rep->signTableCount;
  bool ok = study(f, fp, D);
  if (at.end() || !ok) {
    rep->count = savedCount;
    rep->signTableCount = savedTables;
    rep->hasVarTable = false;
    emit(Kind::Note, "Signe de f'(x) non déterminé : étude des variations non traitée");
  }
}


// ---------------------------------------------------------------- Tangente

void toolTangent(const char* const fields[kMaxFields]) {
  SExpr ef, ea;
  if (!sParseField("f(x)", fields[0], ef, 0)) return;
  if (!fields[1] || !fields[1][0]) {
    fail("a : saisir l'abscisse du point de contact");
    return;
  }
  if (!sParseField("a", fields[1], ea, kNoX)) return;
  int f = ef.root;
  int a = simp(ea.root);
  if (failed()) return;
  double av, fv, dv;
  if (!sValue(a, &av)) {
    fail("a : valeur incorrecte");
    return;
  }
  emitExpr(Kind::Step, "f(x) = ", f);
  if (!sEval(f, av, &fv)) {
    fail("f n'est pas définie en a");
    return;
  }
  int fa = simp(sSubst(f, a));
  int fp = sDerivSimp((f));
  if (failed()) return;
  if (!sEval(fp, av, &dv)) {
    fail("f n'est pas dérivable en a");
    return;
  }
  int fpa = simp(sSubst(fp, a));
  if (failed()) return;
  char at[40];
  Str as;
  as.init(at, sizeof at);
  sPut(as, a);
  {
    Line l;
    l.s("f(").s(at).s(") = ");
    sPut(l, sSubst(f, a));
    Line v;
    sPut(v, fa);
    if (!l.endsWith(v.b) || l.n < v.n + 4) l.s(" = ").s(v.b);
    emit(Kind::Step, l);
  }
  emitExpr(Kind::Step, "f'(x) = ", fp);
  {
    Line l;
    l.s("f'(").s(at).s(") = ");
    sPut(l, fpa);
    emit(Kind::Step, l);
  }
  emit(Kind::Note, "Tangente au point d'abscisse a : y = f'(a)(x - a) + f(a)");
  {
    int xa = simp(sBin(S::Sub, sLeaf(S::X), a));
    int t = sIsZero(fpa) ? -1 : sBin(S::Mul, fpa, xa);
    if (t < 0)
      t = fa;
    else if (!sIsZero(fa))
      t = sBin(S::Add, t, fa);
    emitExpr(Kind::Step, "y = ", t);
  }
  int p = simp(sBin(S::Sub, fa, sBin(S::Mul, fpa, a)));
  if (failed()) return;
  int y;
  if (sIsZero(fpa)) {
    y = p;
  } else {
    y = sIsOne(fpa) ? sLeaf(S::X) : sBin(S::Mul, fpa, sLeaf(S::X));
    if (sIsNum(fpa)) y = simp(y);
    if (!sIsZero(p)) y = sBin(S::Add, y, p);
  }
  emitExpr(Kind::Result, "y = ", y);
}

// ---------------------------------------------------------------- Limites

static bool parseInfinity(const char* s, LDir& dir) {
  int sign = 1;
  while (*s == ' ') s++;
  if (*s == '+' || *s == '-') {
    sign = *s == '-' ? -1 : 1;
    s++;
  }
  while (*s == ' ') s++;
  if (*s == kInfinity)
    s++;
  else if (strncmp(s, "inf", 3) == 0)
    s += 3;
  else
    return false;
  while (*s == ' ') s++;
  if (*s) return false;
  dir = sign > 0 ? LDir::PInf : LDir::NInf;
  return true;
}

static bool hasInfinity(const char* s) {
  for (; *s; s++)
    if (*s == kInfinity || (s[0] == 'i' && s[1] == 'n' && s[2] == 'f')) return true;
  return false;
}

// side : 0 des deux côtés, -1 à gauche (x < a), 1 à droite (x > a).
static void limitLine(const char* at, int side, const LVal& l) {
  if (l.kind == LKind::Undef) return;
  Line r;
  r.s("lim (x→").s(at);
  if (side) r.s(side < 0 ? ", x < " : ", x > ").s(at);
  r.s(") f(x) = ");
  putLimit(r, l);
  emit(Kind::Result, r);
}

void toolLimits(const char* const fields[kMaxFields]) {
  SExpr ef;
  if (!sParseField("f(x)", fields[0], ef, 0)) return;
  const char* pt = fields[1] ? fields[1] : "";
  int f = ef.root;
  LDir dir;
  if (hasInfinity(pt)) {
    if (!parseInfinity(pt, dir)) {
      fail("Point : +∞, -∞ ou un nombre");
      return;
    }
    emitExpr(Kind::Step, "f(x) = ", f);
    LVal l = limitOf(f, dir, 0, 0, true);
    if (failed()) return;
    limitLine(dir == LDir::PInf ? "+∞" : "-∞", 0, l);
    if (l.kind == LKind::Undef) {
      fail("Limite non déterminée par ces méthodes");
      return;
    }
    if (l.kind == LKind::Fin) {
      Line n;
      n.s("Asymptote horizontale d'équation y = ");
      putLimit(n, l);
      emit(Kind::Note, n);
    }
    return;
  }
  SExpr ea;
  if (!pt[0]) {
    fail("Point : saisir a, +∞ ou -∞ (boîte à outils)");
    return;
  }
  if (!sParseField("Point", pt, ea, kNoX)) return;
  int a = simp(ea.root);
  double av;
  if (failed()) return;
  if (!sValue(a, &av)) {
    fail("Point : valeur incorrecte");
    return;
  }
  emitExpr(Kind::Step, "f(x) = ", f);
  char at[40];
  Str as;
  as.init(at, sizeof at);
  sPut(as, a);
  double fv;
  bool defined = sEval(f, av, &fv);
  LVal r = limitOf(f, LDir::Right, a, av, true);
  if (failed()) return;
  LVal l = limitOf(f, LDir::Left, a, av, true);
  if (failed()) return;
  // Côté où f n'est pas définie : évaluation impossible tout près de a.
  double probe;
  double h = 1e-6 * (av < 0 ? (av < -1 ? -av : 1) : (av > 1 ? av : 1));
  bool rightOk = sEval(f, av + h, &probe), leftOk = sEval(f, av - h, &probe);
  if (!leftOk) l.kind = LKind::Undef;
  if (!rightOk) r.kind = LKind::Undef;
  if (!leftOk && !rightOk) {
    fail("f n'est pas définie au voisinage de ce point");
    return;
  }
  bool same = l.kind == r.kind && (l.kind != LKind::Fin || samePt(l.v, r.v)) && l.kind != LKind::Undef;
  if (same) {
    if (defined && l.kind == LKind::Fin && samePt(l.v, fv)) emit(Kind::Note, "f est continue en ce point : la limite est f(a)");
    limitLine(at, 0, l);
  } else {
    if (leftOk) limitLine(at, -1, l);
    if (rightOk) limitLine(at, 1, r);
    if (!leftOk || !rightOk) emit(Kind::Note, leftOk ? "f n'est définie qu'à gauche de ce point" : "f n'est définie qu'à droite de ce point");
  }
  bool infinite = (leftOk && (l.kind == LKind::PInf || l.kind == LKind::NInf)) ||
                  (rightOk && (r.kind == LKind::PInf || r.kind == LKind::NInf));
  if (infinite) {
    Line n;
    n.s("Asymptote verticale d'équation x = ").s(at);
    emit(Kind::Note, n);
  }
  if ((leftOk && l.kind == LKind::Undef) || (rightOk && r.kind == LKind::Undef)) fail("Limite non déterminée par ces méthodes");
}

}  // namespace lw::math
