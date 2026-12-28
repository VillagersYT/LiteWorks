// Phase 5 : intégration par parties (hook de l'outil Primitive).
// Formes : P(x)e^(ax+b), P(x)cos(ax+b), P(x)sin(ax+b) (P de degré 1 à 3,
// parties répétées), P(x)ln(x). ∫u v' = uv - ∫u'v, avec le choix de u et v'.
#include "math/p5_common.h"

namespace lw::math {

namespace {

using p5::RPoly;

int rpSym(const RPoly& p) {
  int m = pmark();
  Poly* q = palloc();
  pzero(*q);
  for (int k = p.deg; k >= 0; k--)
    if (p.c[k].n) paddTerm(*q, p.c[k], k ? expOf(0, k) : 0);
  int n = sFromPoly(*q);
  prelease(m);
  return n;
}

bool symRp(int node, RPoly& out) {
  int m = pmark();
  Poly* q = palloc();
  bool ok = sToPoly(node, *q) && !failed();
  if (ok) {
    p5::rpZero(out);
    for (int i = 0; i < q->n && ok; i++) {
      uint32_t e = q->t[i].e;
      int k = expGet(e, 0);
      if ((e != 0 && e != expOf(0, k)) || k > p5::kDeg) {
        ok = false;
        break;
      }
      while (out.deg < k) out.c[++out.deg] = R(0);
      out.c[k] = radd(out.c[k], q->t[i].c);
    }
    p5::rpNorm(out);
  }
  prelease(m);
  return ok;
}

// Ligne « prefix A ; label2 B » avec deux arbres.
void line2(const char* a, int na, const char* b, int nb) {
  Line l;
  l.s(a);
  sPut(l, simp(na));
  l.s(b);
  sPut(l, simp(nb));
  emit(Kind::Step, l);
}

// « ∫ P f dx = uv - ∫ u'v dx » (k : coefficient devant la nouvelle intégrale).
void ippLine(int integrand, int uv, Rat k, int rest) {
  Line l;
  l.s("∫ ");
  sPut(l, simp(integrand));
  l.s(" dx = ");
  sPut(l, simp(uv));
  if (k.n < 0) {
    l.s(" - ");
    k = rneg(k);
  } else {
    l.s(" + ");
  }
  if (!rone(k)) {
    putRatP(l, k);
    l.c(' ');
  }
  l.s("∫ ");
  sPut(l, simp(rest));
  l.s(" dx");
  emit(Kind::Step, l);
}

}  // namespace

int byParts(int term) {
  if (failed()) return -1;
  int mk = pmark();
  Parts pr;
  if (!sSplit(term, pr, true) || pr.n != 1 || pr.poly[0] || pr.e[0] != 1) {
    prelease(mk);
    return -1;
  }
  int f = pr.node[0];
  S op = sop(f);
  RPoly P;
  bool okP = true;
  {
    p5::rpZero(P);
    const Poly& Q = *pr.P;
    for (int i = 0; i < Q.n && okP; i++) {
      uint32_t e = Q.t[i].e;
      int k = expGet(e, 0);
      if ((e != 0 && e != expOf(0, k)) || k > 3) okP = false;
      else {
        while (P.deg < k) P.c[++P.deg] = R(0);
        P.c[k] = radd(P.c[k], Q.t[i].c);
      }
    }
    p5::rpNorm(P);
    p5::rpScale(P, pr.c);
  }
  Rat c = pr.c;
  (void)c;
  prelease(mk);
  if (!okP || failed() || P.deg < 0) return -1;
  int F = -1;
  if (op == S::Exp || op == S::Sin || op == S::Cos) {
    RPoly U;
    if (P.deg < 1 || !symRp(sa(f), U) || U.deg != 1) return -1;
    Rat a = U.c[1];
    int u = sa(f);
    emit(Kind::Title, "Intégration par parties");
    emit(Kind::Note, "∫u v' = uv - ∫u'v : on dérive le polynôme (u), on intègre l'autre facteur (v')");
    if (op == S::Exp) {
      // ∫P e^u = e^u Σ (-1)^k P^(k)/a^(k+1)
      RPoly Q, D = P, acc;
      p5::rpZero(acc);
      Rat sgn = R(1);
      int ex = sUn(S::Exp, u);
      Rat k = R(1);  // coefficient de l'intégrale restante
      while (D.deg >= 0 && !failed()) {
        Rat sc = rdiv(sgn, rpow(a, 1));
        Q = D;
        p5::rpScale(Q, rdiv(R(1), a));
        RPoly d1;
        p5::rpDeriv(d1, D);
        // Étape : u = D, v' = e^u.
        if (D.deg >= 1) {
          line2("u(x) = ", rpSym(D), " ; v'(x) = ", ex);
          int v = sBin(S::Div, ex, sNum(a));
          line2("u'(x) = ", rpSym(d1), " ; v(x) = ", v);
          ippLine(sBin(S::Mul, rpSym(D), ex), sBin(S::Mul, rpSym(D), v), rneg(rdiv(R(1), a)),
                  sBin(S::Mul, rpSym(d1), ex));
        }
        RPoly t = D;
        p5::rpScale(t, rdiv(rmul(sgn, k), a));
        p5::rpAdd(acc, acc, t);
        k = rdiv(k, a);
        sgn = rneg(sgn);
        D = d1;
        (void)sc;
      }
      if (failed()) return -1;
      F = sBin(S::Mul, rpSym(acc), ex);
    } else {
      // F = A sin(u) + B cos(u).
      RPoly A, B, D = P;
      p5::rpZero(A);
      p5::rpZero(B);
      bool isCos = op == S::Cos;
      Rat s = R(1);
      int sinU = sUn(S::Sin, u), cosU = sUn(S::Cos, u);
      while (D.deg >= 0 && !failed()) {
        RPoly d1, t = D;
        p5::rpDeriv(d1, D);
        if (D.deg >= 1) {
          int vp = isCos ? cosU : sinU;
          int v = isCos ? sBin(S::Div, sinU, sNum(a)) : sBin(S::Div, sUn(S::Neg, cosU), sNum(a));
          line2("u(x) = ", rpSym(D), " ; v'(x) = ", vp);
          line2("u'(x) = ", rpSym(d1), " ; v(x) = ", v);
          int other = isCos ? sinU : cosU;
          ippLine(sBin(S::Mul, rpSym(D), vp), sBin(S::Mul, rpSym(D), v),
                  isCos ? rneg(rdiv(R(1), a)) : rdiv(R(1), a), sBin(S::Mul, rpSym(d1), other));
        }
        if (isCos) {
          p5::rpScale(t, rdiv(s, a));
          p5::rpAdd(A, A, t);
          s = rneg(rdiv(s, a));
        } else {
          p5::rpScale(t, rneg(rdiv(s, a)));
          p5::rpAdd(B, B, t);
          s = rdiv(s, a);
        }
        isCos = !isCos;
        D = d1;
      }
      if (failed()) return -1;
      int fa = A.deg >= 0 ? sBin(S::Mul, rpSym(A), sinU) : -1;
      int fb = B.deg >= 0 ? sBin(S::Mul, rpSym(B), cosU) : -1;
      F = fa < 0 ? fb : (fb < 0 ? fa : sBin(S::Add, fa, fb));
    }
  } else if (op == S::Ln && sop(sa(f)) == S::X) {
    if (P.deg < 1) return -1;
    // u = ln x, v' = P : v = Q (Q(0) = 0), puis ∫Q/x.
    RPoly Q, R2;
    p5::rpZero(Q);
    Q.deg = P.deg + 1;
    Q.c[0] = R(0);
    for (int k = 0; k <= P.deg; k++) Q.c[k + 1] = rdiv(P.c[k], R(k + 1));
    p5::rpNorm(Q);
    RPoly Qx;  // Q/x
    Qx.deg = Q.deg - 1;
    for (int k = 1; k <= Q.deg; k++) Qx.c[k - 1] = Q.c[k];
    R2.deg = Qx.deg + 1;
    R2.c[0] = R(0);
    for (int k = 0; k <= Qx.deg; k++) R2.c[k + 1] = rdiv(Qx.c[k], R(k + 1));
    p5::rpNorm(R2);
    emit(Kind::Title, "Intégration par parties");
    emit(Kind::Note, "∫u v' = uv - ∫u'v : on dérive ln(x) (u), on intègre le polynôme (v')");
    int lnx = sUn(S::Ln, sLeaf(S::X));
    line2("u(x) = ", lnx, " ; v'(x) = ", rpSym(P));
    line2("u'(x) = ", sPow(sLeaf(S::X), -1), " ; v(x) = ", rpSym(Q));
    ippLine(sBin(S::Mul, rpSym(P), lnx), sBin(S::Mul, rpSym(Q), lnx), R(-1), rpSym(Qx));
    F = sBin(S::Sub, sBin(S::Mul, rpSym(Q), lnx), rpSym(R2));
  } else {
    return -1;
  }
  if (failed()) return -1;
  return F;
}

}  // namespace lw::math
