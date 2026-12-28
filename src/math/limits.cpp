// Limites : opérations sur les limites (somme, produit, quotient,
// composition), formes indéterminées levées par les termes de plus haut
// degré (polynômes, fonctions rationnelles), la simplification par (x - a),
// et les croissances comparées (xⁿ, e^(kx), ln x). Sinon : « Forme
// indéterminée non traitée ».

#include "math/analysis.h"

namespace lw::math {

namespace {

LDir s_dir;
int s_aNode;
double s_a;
bool s_notes;
int s_depth;
constexpr int kMaxNotes = 5;
const char* s_noteList[kMaxNotes];
int s_noteCount;

void note(const char* t) {
  if (!s_notes) return;
  for (int i = 0; i < s_noteCount; i++)
    if (s_noteList[i] == t) return;
  if (s_noteCount < kMaxNotes) s_noteList[s_noteCount++] = t;
}

LVal undef() { return {LKind::Undef, 0, 0}; }
LVal inf(int sign) { return {sign > 0 ? LKind::PInf : LKind::NInf, 0, 0}; }
LVal fin(int node) {
  LVal r{LKind::Fin, (int16_t)node, 0};
  if (failed() || !sValue(node, &r.v)) return undef();
  return r;
}
bool isInf(const LVal& l) { return l.kind == LKind::PInf || l.kind == LKind::NInf; }
int infSign(const LVal& l) { return l.kind == LKind::PInf ? 1 : -1; }
bool isZero(const LVal& l) {
  if (l.kind != LKind::Fin) return false;
  return sIsZero(l.node) || (l.v < 1e-12 && l.v > -1e-12);
}
int sgn(double v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }

bool atInfinity() { return s_dir == LDir::PInf || s_dir == LDir::NInf; }

// Signe de n au voisinage du point (ou de l'infini), par évaluation.
int probe(int n) {
  static const double kInfX[3] = {20, 60, 200};
  static const double kH[3] = {1e-3, 1e-5, 1e-7};
  int sign = 0, count = 0;
  for (int i = 0; i < 3; i++) {
    double x;
    if (atInfinity()) {
      x = s_dir == LDir::PInf ? kInfX[i] : -kInfX[i];
    } else {
      double scale = s_a < 0 ? -s_a : s_a;
      if (scale < 1) scale = 1;
      x = s_a + (s_dir == LDir::Right ? 1 : -1) * kH[i] * scale;
    }
    double v;
    if (!sEval(n, x, &v)) continue;
    int s = sgn(v);
    if (s == 0) return 0;
    if (count && s != sign) return 0;
    sign = s;
    count++;
  }
  return count ? sign : 0;
}

LVal neg(const LVal& l) {
  if (l.kind == LKind::Fin) return fin(simp(sUn(S::Neg, l.node)));
  if (isInf(l)) return inf(-infSign(l));
  return l;
}

// ---------------------------------------------------------------- formes indéterminées

bool rationalParts(int c, int& num, int& den) {
  if (sIsPoly(c)) {
    num = c;
    den = sInt(1);
    return true;
  }
  if (sop(c) == S::Div && sIsPoly(sa(c)) && sIsPoly(sb(c))) {
    num = sa(c);
    den = sb(c);
    return true;
  }
  return false;
}

Rat lead(const Poly& p, int& deg) {
  deg = pdeg(p);
  return deg < 0 ? R(0) : pcoef(p, expOf(0, deg));
}

bool rational(int c, LVal& out) {
  int num, den;
  if (!rationalParts(c, num, den)) return false;
  int m = pmark();
  Poly* N = palloc();
  Poly* D = palloc();
  Poly* Q = palloc();
  Poly* lin = palloc();
  bool ok = sToPoly(num, *N) && sToPoly(den, *D);
  bool done = false;
  if (ok && atInfinity()) {
    int dn, dd;
    Rat ln = lead(*N, dn), ld = lead(*D, dd);
    bool polynomial = dd == 0;
    note(polynomial ? "Polynôme en l'infini : limite de son terme de plus haut degré"
                    : "Fonction rationnelle en l'infini : quotient des termes de plus haut degré");
    if (dn < 0) {
      out = fin(sInt(0));
    } else if (dn > dd) {
      int s = rsign(rdiv(ln, ld));
      if (s_dir == LDir::NInf && (dn - dd) % 2) s = -s;
      out = inf(s);
    } else if (dn == dd) {
      out = fin(sNum(rdiv(ln, ld)));
    } else {
      out = fin(sInt(0));
    }
    done = true;
  } else if (ok) {
    Rat a;
    if (sConst(s_aNode, &a)) {
      pmono(*lin, R(1), expOf(0, 1));
      paddTerm(*lin, rneg(a), 0);
      for (int guard = 0; guard < 12 && !failed() && !done; guard++) {
        Rat nv = pevalR(*N, 0, a), dv = pevalR(*D, 0, a);
        if (dv.n != 0) {
          out = fin(sNum(rdiv(nv, dv)));
          done = true;
        } else if (nv.n != 0) {
          // Signe du dénominateur au voisinage de a.
          double h = 1e-6, x = rdouble(a) + (s_dir == LDir::Right ? h : -h);
          double d = pevalD(*D, 0, x);
          out = d == 0 ? undef() : inf(rsign(nv) * sgn(d));
          note("Quotient d'un nombre non nul par 0 : limite infinie (signe du dénominateur)");
          done = true;
        } else {
          note("Forme 0/0 : on factorise par (x - a) et on simplifie");
          if (!pdivExact(*N, *lin, *Q)) break;
          pcopy(*N, *Q);
          if (!pdivExact(*D, *lin, *Q)) break;
          pcopy(*D, *Q);
        }
      }
    }
  }
  prelease(m);
  return done && !failed();
}

// Classe de croissance d'un terme : c × x^(p2/2) × e^(kx) × (ln x)^m.
struct Growth {
  Rat k;
  int p2, m;
  bool hasExp, hasLn;
};

bool growthOf(int term, Growth& g) {
  g.k = R(0);
  g.p2 = g.m = 0;
  g.hasExp = g.hasLn = false;
  bool zeroSide = !atInfinity();
  int m = pmark();
  Parts pr;
  bool ok = sSplit(term, pr, false);
  if (ok && !pisZero(*pr.P)) {
    int d = pdeg(*pr.P);
    if (zeroSide) {
      // Au voisinage de 0 : monôme de plus bas degré.
      int low = d;
      for (int i = 0; i < pr.P->n; i++) {
        int k = expGet(pr.P->t[i].e, 0);
        if (k < low) low = k;
      }
      g.p2 += 2 * low;
    } else {
      g.p2 += 2 * d;
    }
  }
  for (int i = 0; ok && i < pr.n; i++) {
    int f = pr.node[i], e = pr.e[i];
    Poly* u = palloc();
    if (pr.poly[i]) {
      if (!sToPoly(f, *u)) {
        ok = false;
        break;
      }
      int d = pdeg(*u);
      if (zeroSide) {
        if (pevalR(*u, 0, R(0)).n == 0) {
          // Base nulle en 0 : seulement x lui-même.
          if (sop(f) != S::X) ok = false;
          g.p2 += 2 * e;
        }
      } else {
        g.p2 += 2 * d * e;
      }
      continue;
    }
    S op = sop(f);
    int arg = sa(f);
    if (op == S::Exp) {
      if (!sToPoly(arg, *u) || pdeg(*u) > 1) {
        ok = false;
        break;
      }
      g.k = radd(g.k, rmul(pcoef(*u, expOf(0, 1)), R(e)));
      g.hasExp = true;
    } else if (op == S::Ln) {
      if (!sToPoly(arg, *u) || pdeg(*u) < 1) {
        ok = false;
        break;
      }
      if (zeroSide && !(pdeg(*u) == 1 && pcoef(*u, 0).n == 0)) {
        ok = false;
        break;
      }
      g.m += e;
      g.hasLn = true;
    } else if (op == S::Sqrt) {
      if (!sToPoly(arg, *u) || zeroSide) {
        ok = false;
        break;
      }
      g.p2 += pdeg(*u) * e;
    } else {
      ok = false;
    }
  }
  prelease(m);
  return ok && !failed();
}

// > 0 si a domine b.
int dominates(const Growth& a, const Growth& b) {
  if (s_dir == LDir::PInf) {
    int c = rcmp(a.k, b.k);
    if (c) return c;
  } else if (s_dir == LDir::NInf) {
    int c = rcmp(b.k, a.k);
    if (c) return c;
  }
  if (a.p2 != b.p2) {
    if (atInfinity()) return a.p2 > b.p2 ? 1 : -1;
    return a.p2 < b.p2 ? 1 : -1;
  }
  if (a.m != b.m) return a.m > b.m ? 1 : -1;
  return 0;
}

bool growthLimit(int term, const Growth& g, LVal& out) {
  // e > 0 : |terme| tend vers +∞ ; e < 0 : terme tend vers 0 ; 0 : constante.
  int e = 0;
  if (atInfinity()) {
    int k = rsign(g.k);
    if (s_dir == LDir::NInf) k = -k;
    if (k)
      e = k;
    else if (g.p2)
      e = g.p2 > 0 ? 1 : -1;
    else if (g.m)
      e = g.m > 0 ? 1 : -1;
  } else {
    if (g.p2)
      e = g.p2 < 0 ? 1 : -1;
    else if (g.m)
      e = g.m > 0 ? 1 : -1;
  }
  if (e < 0) {
    out = fin(sInt(0));
    return true;
  }
  if (e > 0) {
    int sg = probe(term);
    if (sg == 0) return false;
    out = inf(sg);
    return true;
  }
  if (!sHasX(term)) {
    out = fin(term);
    return out.kind == LKind::Fin;
  }
  if (!atInfinity()) {
    out = fin(simp(sSubst(term, s_aNode)));
    return out.kind == LKind::Fin;
  }
  return false;
}
bool growth(int c, LVal& out) {
  if (!atInfinity() && !(s_dir == LDir::Right && sIsZero(s_aNode))) return false;
  int16_t terms[12];
  int nt = sTerms(c, terms, 12);
  Growth best;
  int bi = -1;
  bool tie = false, special = false;
  for (int i = 0; i < nt; i++) {
    Growth g;
    if (!growthOf(terms[i], g)) return false;
    special = special || g.hasExp || g.hasLn;
    if (bi < 0) {
      best = g;
      bi = i;
      continue;
    }
    int d = dominates(g, best);
    if (d > 0) {
      best = g;
      bi = i;
      tie = false;
    } else if (d == 0) {
      tie = true;
    }
  }
  if (bi < 0 || tie) return false;
  if (special)
    note(nt > 1 ? "Croissances comparées : le terme dominant impose la limite"
                : "Croissances comparées : e^x l'emporte sur xⁿ, xⁿ l'emporte sur ln x");
  else
    note("Terme de plus haut degré");
  if (special && nt == 1) {
    if (s_dir == LDir::Right) note("En 0 : xⁿ ln x → 0 (n > 0)");
  }
  return growthLimit(terms[bi], best, out);
}

LVal fallback(int n) {
  int c = simp(n);
  if (failed()) return undef();
  LVal r;
  if (rational(c, r)) return r;
  if (failed()) return undef();
  if (growth(c, r)) return r;
  if (failed()) return undef();
  note("Forme indéterminée non traitée");
  return undef();
}

// ---------------------------------------------------------------- opérations

LVal lim(int n);

LVal addL(int n, LVal A, LVal B) {
  if (A.kind == LKind::Undef || B.kind == LKind::Undef) return undef();
  if (A.kind == LKind::Fin && B.kind == LKind::Fin) return fin(simp(sBin(S::Add, A.node, B.node)));
  if (A.kind == LKind::Fin) return B;
  if (B.kind == LKind::Fin) return A;
  if (A.kind == B.kind) return A;
  return fallback(n);
}

LVal mulL(int n, LVal A, LVal B) {
  if (A.kind == LKind::Undef || B.kind == LKind::Undef) return undef();
  if (A.kind == LKind::Fin && B.kind == LKind::Fin) return fin(simp(sBin(S::Mul, A.node, B.node)));
  if (isInf(A) && isInf(B)) return inf(infSign(A) * infSign(B));
  const LVal& F = A.kind == LKind::Fin ? A : B;
  const LVal& I = A.kind == LKind::Fin ? B : A;
  if (isZero(F)) return fallback(n);
  return inf(infSign(I) * sgn(F.v));
}

LVal divL(int n, int den, LVal A, LVal B) {
  if (A.kind == LKind::Undef || B.kind == LKind::Undef) return undef();
  if (A.kind == LKind::Fin && B.kind == LKind::Fin) {
    if (!isZero(B)) return fin(simp(sBin(S::Div, A.node, B.node)));
    if (isZero(A)) {
      note("Forme indéterminée 0/0 : on factorise et on simplifie");
      return fallback(n);
    }
    int s = probe(den);
    if (s == 0) return undef();
    note("Quotient d'un nombre non nul par 0 : limite infinie (signe du dénominateur)");
    return inf(sgn(A.v) * s);
  }
  if (A.kind == LKind::Fin) {
    note("Un nombre divisé par l'infini tend vers 0");
    return fin(sInt(0));
  }
  if (isInf(B)) return fallback(n);
  if (isZero(B)) {
    int s = probe(den);
    if (s == 0) return undef();
    return inf(infSign(A) * s);
  }
  return inf(infSign(A) * sgn(B.v));
}

LVal lim(int n) {
  if (failed()) return undef();
  if (++s_depth > 24) {
    s_depth--;
    return undef();
  }
  const SNode s = g_sn[n];
  LVal r = undef();
  switch (s.op) {
    case S::Num: r = fin(n); break;
    case S::X:
      if (s_dir == LDir::PInf)
        r = inf(1);
      else if (s_dir == LDir::NInf)
        r = inf(-1);
      else
        r = fin(s_aNode);
      break;
    case S::Y:
    case S::Yp: break;
    case S::Add:
    case S::Sub: {
      LVal A = lim(s.a);
      LVal B = lim(s.b);
      if (s.op == S::Sub) B = neg(B);
      r = addL(n, A, B);
      break;
    }
    case S::Neg: r = neg(lim(s.a)); break;
    case S::Mul: {
      LVal A = lim(s.a);
      r = mulL(n, A, lim(s.b));
      break;
    }
    case S::Div: {
      LVal A = lim(s.a);
      r = divL(n, s.b, A, lim(s.b));
      break;
    }
    case S::Pow: {
      LVal A = lim(s.a);
      if (A.kind == LKind::Fin)
        r = fin(simp(sPow(A.node, s.k)));
      else if (isInf(A))
        r = inf(s.k % 2 == 0 ? 1 : infSign(A));
      break;
    }
    case S::Exp: {
      LVal A = lim(s.a);
      if (A.kind == LKind::Fin) {
        r = fin(simp(sUn(S::Exp, A.node)));
      } else if (A.kind == LKind::PInf) {
        r = inf(1);
      } else if (A.kind == LKind::NInf) {
        note("Par composition : e^X tend vers 0 quand X tend vers -∞");
        r = fin(sInt(0));
      }
      break;
    }
    case S::Ln: {
      LVal A = lim(s.a);
      if (A.kind == LKind::Fin) {
        if (isZero(A)) {
          if (probe(s.a) > 0) {
            note("Par composition : ln X tend vers -∞ quand X tend vers 0 (X > 0)");
            r = inf(-1);
          }
        } else if (A.v > 0) {
          r = fin(simp(sUn(S::Ln, A.node)));
        }
      } else if (A.kind == LKind::PInf) {
        r = inf(1);
      }
      break;
    }
    case S::Sqrt: {
      LVal A = lim(s.a);
      if (A.kind == LKind::Fin && A.v >= 0)
        r = fin(simp(sUn(S::Sqrt, isZero(A) ? sInt(0) : A.node)));
      else if (A.kind == LKind::PInf)
        r = inf(1);
      break;
    }
    case S::Sin:
    case S::Cos: {
      LVal A = lim(s.a);
      if (A.kind == LKind::Fin)
        r = fin(simp(sUn(s.op, A.node)));
      else if (isInf(A))
        note("sin et cos n'ont pas de limite en l'infini");
      break;
    }
  }
  s_depth--;
  return failed() ? undef() : r;
}

}  // namespace

LVal limitOf(int f, LDir dir, int aNode, double a, bool notes) {
  s_dir = dir;
  s_aNode = aNode;
  s_a = a;
  s_notes = notes;
  s_noteCount = 0;
  s_depth = 0;
  LVal r = undef();
  int c = simp(f);
  if (failed()) return r;
  // Fonction rationnelle : méthode directe (explication plus claire).
  int num, den;
  if (rationalParts(c, num, den) && (atInfinity() || !sIsPoly(c))) {
    if (!rational(c, r)) r = lim(f);
  } else {
    r = lim(f);
  }
  if (notes)
    for (int i = 0; i < s_noteCount; i++) emit(Kind::Note, s_noteList[i]);
  return r;
}

void putLimit(Str& s, const LVal& l) {
  switch (l.kind) {
    case LKind::PInf: s.s("+∞"); return;
    case LKind::NInf: s.s("-∞"); return;
    case LKind::Fin: sPut(s, l.node); return;
    case LKind::Undef: s.s("?"); return;
  }
}

}  // namespace lw::math
