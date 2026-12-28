// Primitives des formes usuelles (polynômes, 1/x, 1/x², u'e^u, u'/u, u'uⁿ,
// u'/√u, e^(ax+b), 1/(ax+b), cos et sin(ax+b), ln x) et intégrale
// F(b) - F(a) exacte (e et ln gardés), avec contrôle numérique.

#include "math/analysis.h"
#include "math/p5_common.h"

namespace lw::math {

namespace {

// P = λ·D ? (D non nul)
bool propTo(const Poly& P, const Poly& D, Rat& lam) {
  int dp = pdeg(P), dd = pdeg(D);
  if (dd < 0 || dp != dd) return false;
  lam = rdiv(pcoef(P, expOf(0, dp)), pcoef(D, expOf(0, dd)));
  int m = pmark();
  Poly* t = palloc();
  pcopy(*t, D);
  pscale(*t, lam);
  bool ok = pequal(*t, P) && !failed();
  prelease(m);
  return ok;
}

void noteWith(const char* rule, int u, const char* tail = nullptr) {
  Line l;
  l.s(rule);
  sPut(l, u);
  if (tail) l.s(tail);
  emit(Kind::Note, l);
}

// Primitive d'un terme canonique ; -1 si non reconnu.
int primTerm(int t) {
  if (!sHasX(t)) {
    emit(Kind::Note, "Une constante k a pour primitive kx");
    return sBin(S::Mul, t, sLeaf(S::X));
  }
  int m = pmark();
  Parts pr;
  int F = -1;
  if (!sSplit(t, pr, false)) {
    prelease(m);
    return -1;
  }
  Rat c = pr.c;
  Poly& P = *pr.P;
  if (pr.n == 0) {
    Poly* I = palloc();
    pzero(*I);
    for (int i = 0; i < P.n; i++) {
      int k = expGet(P.t[i].e, 0);
      paddTerm(*I, rdiv(P.t[i].c, R(k + 1)), expOf(0, k + 1));
    }
    pscale(*I, c);
    F = sFromPoly(*I);
    emit(Kind::Note, "Polynôme : xⁿ a pour primitive x^(n+1)/(n + 1)");
  } else if (pr.n == 1) {
    int f = pr.node[0], e = pr.e[0];
    Poly* B = palloc();
    Poly* dB = palloc();
    Rat lam;
    int u = pr.poly[0] ? f : sa(f);
    bool upoly = sToPoly(u, *B);
    if (upoly) pderiv(*dB, *B);
    bool prop = upoly && !pisZero(*dB) && propTo(P, *dB, lam);
    int k = prop ? sNum(rmul(c, lam)) : 0;  // c·λ
    if (pr.poly[0] && prop && e != -1) {
      // u'uⁿ (n ≥ 2) ou u'/uⁿ (n ≥ 2) : uⁿ⁺¹/(n + 1)
      F = sBin(S::Div, sBin(S::Mul, k, sPow(u, e + 1)), sInt(e + 1));
      if (pdeg(*B) == 1 && pdeg(P) == 0)
        noteWith(e > 0 ? "(ax + b)ⁿ : primitive (ax + b)^(n+1)/(a(n + 1)) avec ax + b = "
                       : "1/(ax + b)ⁿ : primitive -1/(a(n - 1)(ax + b)^(n-1)) avec ax + b = ",
                 u);
      else
        noteWith(e > 0 ? "On reconnaît u'uⁿ, primitive u^(n+1)/(n + 1), avec u = "
                       : "On reconnaît u'/uⁿ, primitive -1/((n - 1)u^(n-1)), avec u = ",
                 u);
    } else if (pr.poly[0] && prop && e == -1) {
      F = sBin(S::Mul, k, sUn(S::Ln, u));
      if (sop(u) == S::X)
        emit(Kind::Note, "1/x a pour primitive ln(x) sur ]0 ; +∞[");
      else if (pdeg(*B) == 1)
        noteWith("1/(ax + b) : primitive (1/a)ln(ax + b) où ax + b > 0, avec ax + b = ", u);
      else
        noteWith("On reconnaît u'/u, primitive ln(u) (u > 0), avec u = ", u);
    } else if (!pr.poly[0] && sop(f) == S::Ln && e == 1 && sop(u) == S::X && pdeg(P) == 0) {
      F = sBin(S::Mul, sNum(c), sBin(S::Sub, sBin(S::Mul, sLeaf(S::X), f), sLeaf(S::X)));
      emit(Kind::Note, "ln(x) a pour primitive x ln(x) - x");
    } else if (!pr.poly[0] && prop) {
      switch (sop(f)) {
        case S::Exp:
          if (e != 1) break;
          F = sBin(S::Mul, k, f);
          if (pdeg(*B) == 1 && pdeg(P) == 0)
            noteWith("e^(ax + b) : primitive (1/a)e^(ax + b), avec ax + b = ", u);
          else
            noteWith("On reconnaît u'e^u, primitive e^u, avec u = ", u);
          break;
        case S::Sqrt:
          if (e == -1) {
            F = sBin(S::Mul, sBin(S::Mul, sInt(2), k), f);
            noteWith("On reconnaît u'/√u, primitive 2√u, avec u = ", u);
          } else if (e == 1) {
            F = sBin(S::Mul, sBin(S::Mul, sNum(makeRat(2, 3)), k), sBin(S::Mul, u, f));
            noteWith("On reconnaît u'√u, primitive (2/3)u√u, avec u = ", u);
          }
          break;
        case S::Cos:
          if (e != 1) break;
          F = sBin(S::Mul, k, sUn(S::Sin, u));
          noteWith("On reconnaît u' cos(u), primitive sin(u), avec u = ", u);
          break;
        case S::Sin:
          if (e != 1) break;
          F = sUn(S::Neg, sBin(S::Mul, k, sUn(S::Cos, u)));
          noteWith("On reconnaît u' sin(u), primitive -cos(u), avec u = ", u);
          break;
        default: break;
      }
    }
  }
  prelease(m);
  return failed() ? -1 : F;
}

// Terme N(x)/xᵏ (N à plusieurs termes) : séparé en monômes.
int splitOverX(int t, int16_t* out, int cap) {
  int m = pmark();
  Parts pr;
  int n = 0;
  if (sSplit(t, pr, false) && pr.n == 1 && pr.poly[0] && sop(pr.node[0]) == S::X && pr.e[0] < 0 &&
      pr.P->n >= 2) {
    for (int i = 0; i < pr.P->n && n < cap; i++) {
      int k = expGet(pr.P->t[i].e, 0) + pr.e[0];
      out[n++] = (int16_t)simp(sBin(S::Mul, sNum(rmul(pr.c, pr.P->t[i].c)), sPow(sLeaf(S::X), k)));
    }
  }
  prelease(m);
  return n;
}

bool readBound(const char* name, const char* text, int& node, double& v) {
  SExpr e;
  if (!sParseField(name, text, e, kNoX)) return false;
  node = simp(e.root);
  if (failed()) return false;
  if (!sValue(node, &v)) {
    fail("Borne : valeur incorrecte");
    return false;
  }
  return true;
}

bool simpson(int f, double a, double b, double* out) {
  const int n = 400;
  double h = (b - a) / n, s = 0;
  for (int i = 0; i <= n; i++) {
    double y;
    if (!sEval(f, a + i * h, &y)) return false;
    s += y * (i == 0 || i == n ? 1 : (i % 2 ? 4 : 2));
  }
  *out = s * h / 3;
  return true;
}

}  // namespace

void toolPrimitive(const char* const fields[kMaxFields]) {
  SExpr ef;
  if (!sParseField("f(x)", fields[0], ef, 0)) return;
  const char* fa = fields[1] ? fields[1] : "";
  const char* fb = fields[2] ? fields[2] : "";
  bool bounds = fa[0] || fb[0];
  if (bounds && !(fa[0] && fb[0])) {
    fail("Intégrale : saisir les deux bornes a et b (ou aucune)");
    return;
  }
  int an = 0, bn = 0;
  double av = 0, bv = 0;
  if (bounds && (!readBound("a", fa, an, av) || !readBound("b", fb, bn, bv))) return;
  int f = ef.root;
  emitExpr(Kind::Step, "f(x) = ", f);
  g_simpMerge = false;
  int c = simp(f);
  if (failed()) return;
  {
    Line a, b;
    sPut(a, f);
    sPut(b, c);
    if (!a.eq(b.b)) emitExpr(Kind::Step, "f(x) = ", c);
  }
  int16_t terms[16];
  int nt = sTerms(c, terms, 12);
  // Quotients par xᵏ : séparés.
  for (int i = 0; i < nt && !failed(); i++) {
    int16_t parts[8];
    int k = splitOverX(terms[i], parts, 8);
    if (k == 0) continue;
    if (nt - 1 + k > 16) {
      fail(kErrComplex);
      return;
    }
    for (int j = nt - 1; j > i; j--) terms[j + k - 1] = terms[j];
    for (int j = 0; j < k; j++) terms[i + j] = parts[j];
    nt += k - 1;
    i += k - 1;
    emit(Kind::Note, "On sépare le quotient en une somme de termes");
  }
  if (nt > 1) emit(Kind::Note, "Une primitive d'une somme est la somme des primitives");
  int F = -1;
  for (int i = 0; i < nt && !failed(); i++) {
    int p = primTerm(terms[i]);
    if (p < 0 && !failed()) p = byParts(terms[i]);  // phase 5
    if (p < 0) {
      if (!failed()) {
        Line l;
        l.s("Primitive non reconnue pour ");
        sPut(l, terms[i]);
        g_error = nullptr;
        static char s_msg[Report::kTextSize];
        Str s;
        s.init(s_msg, sizeof s_msg);
        s.s(l.b);
        fail(s_msg);
      }
      return;
    }
    F = F < 0 ? p : sBin(S::Add, F, p);
  }
  if (F < 0) return;
  F = simp(F);
  g_simpMerge = true;
  if (failed()) return;
  emitExpr(Kind::Result, "F(x) = ", F);
  emit(Kind::Note, "Les primitives de f sont les fonctions F(x) + k, k ∈ ℝ");
  if (!bounds) return;
  // Intégrale.
  emit(Kind::Title, "Intégrale");
  double num;
  if (!simpson(f, av, bv, &num)) {
    fail("f doit être définie et continue sur [a ; b]");
    return;
  }
  char at[24], bt[24];
  Str as, bs;
  as.init(at, sizeof at);
  bs.init(bt, sizeof bt);
  sPut(as, an);
  sPut(bs, bn);
  {
    Line l;
    l.s("∫ de ").s(at).s(" à ").s(bt).s(" f(x) dx = F(").s(bt).s(") - F(").s(at).c(')');
    emit(Kind::Step, l);
  }
  int Fb = simp(sSubst(F, bn));
  int Fa = simp(sSubst(F, an));
  if (failed()) return;
  {
    Line l;
    l.s("F(").s(bt).s(") = ");
    sPut(l, Fb);
    l.s(" ; F(").s(at).s(") = ");
    sPut(l, Fa);
    emit(Kind::Step, l);
  }
  int I = simp(sBin(S::Sub, Fb, Fa));
  double iv;
  if (failed()) return;
  if (!sValue(I, &iv)) {
    fail("F n'est pas définie aux bornes");
    return;
  }
  double err = iv - num, scale = iv < 0 ? -iv : iv;
  if (err < 0) err = -err;
  if (scale < 1) scale = 1;
  if (err > 1e-4 * scale) {
    fail("f doit être définie et continue sur [a ; b]");
    return;
  }
  Line r;
  r.s("∫ de ").s(at).s(" à ").s(bt).s(" f(x) dx = ");
  sPut(r, I);
  if (!sIsNum(I) || sRat(I).d != 1) {
    r.s(" ≈ ");
    putApprox(r, iv);
  }
  emit(Kind::Result, r);
}

}  // namespace lw::math
