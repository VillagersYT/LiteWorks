// Équations et inéquations avec exp et ln ; équations différentielles
// y' = ay + b.

#include "math/analysis.h"

namespace lw::math {

namespace {

// ---------------------------------------------------------------- ensembles de solutions

struct End {
  bool inf, closed;
  Pt p;
};
struct Iv {
  End lo, hi;
};
struct Set {
  bool points;  // ensemble fini
  int n;
  Pt pts[4];
  int ni;
  Iv iv[3];
};

void setAll(Set& s) {
  s.points = false;
  s.n = 0;
  s.ni = 1;
  s.iv[0].lo.inf = s.iv[0].hi.inf = true;
  s.iv[0].lo.closed = s.iv[0].hi.closed = false;
}
void setNone(Set& s, bool points) {
  s.points = points;
  s.n = s.ni = 0;
}
End endInf() {
  End e;
  e.inf = true;
  e.closed = false;
  e.p.v = 0;
  e.p.node = -1;
  e.p.text[0] = 0;
  return e;
}
End endAt(const Pt& p, bool closed) {
  End e;
  e.inf = false;
  e.closed = closed;
  e.p = p;
  return e;
}
void addIv(Set& s, const End& lo, const End& hi) {
  if (s.ni < 3) {
    s.iv[s.ni].lo = lo;
    s.iv[s.ni].hi = hi;
    s.ni++;
  }
}

// Intersection d'intervalles.
void intersect(Set& a, const Set& b) {
  Set r;
  setNone(r, false);
  for (int i = 0; i < a.ni; i++)
    for (int j = 0; j < b.ni; j++) {
      End lo = a.iv[i].lo, hi = a.iv[i].hi;
      const End& l2 = b.iv[j].lo;
      const End& h2 = b.iv[j].hi;
      if (!l2.inf && (lo.inf || l2.p.v > lo.p.v || (samePt(l2.p.v, lo.p.v) && !l2.closed))) lo = l2;
      if (!h2.inf && (hi.inf || h2.p.v < hi.p.v || (samePt(h2.p.v, hi.p.v) && !h2.closed))) hi = h2;
      if (!lo.inf && !hi.inf) {
        if (lo.p.v > hi.p.v && !samePt(lo.p.v, hi.p.v)) continue;
        if (samePt(lo.p.v, hi.p.v) && !(lo.closed && hi.closed)) continue;
      }
      addIv(r, lo, hi);
    }
  a = r;
}

void putSet(Str& s, const Set& set) {
  s.s("S = ");
  if (set.points) {
    if (set.n == 0) {
      s.s("∅");
      return;
    }
    s.s("{ ");
    for (int i = 0; i < set.n; i++) {
      if (i) s.s(" ; ");
      s.s(set.pts[i].text);
    }
    s.s(" }");
    return;
  }
  if (set.ni == 0) {
    s.s("∅");
    return;
  }
  if (set.ni == 1 && set.iv[0].lo.inf && set.iv[0].hi.inf) {
    s.s("ℝ");
    return;
  }
  for (int i = 0; i < set.ni; i++) {
    const Iv& v = set.iv[i];
    if (i) s.s(" ∪ ");
    if (v.lo.inf)
      s.s("]-∞");
    else
      s.c(v.lo.closed ? '[' : ']').s(v.lo.p.text);
    s.s(" ; ");
    if (v.hi.inf)
      s.s("+∞[");
    else
      s.s(v.hi.p.text).c(v.hi.closed ? ']' : '[');
  }
}

bool strict(Rel r) { return r == Rel::Lt || r == Rel::Gt; }
bool wantsPlus(Rel r) { return r == Rel::Gt || r == Rel::Ge; }

// Énoncé (sans préfixe) : une ligne identique n'est pas répétée.
char s_orig[Report::kTextSize];

// Ligne « u rel v ».
void relLine(Kind k, const char* prefix, int u, Rel rel, int v, const char* suffix = nullptr) {
  Line l;
  sPut(l, u);
  putRel(l, rel);
  sPut(l, v);
  if (suffix) l.s(suffix);
  if (!prefix[0] && l.eq(s_orig)) return;
  Line p;
  p.s(prefix).s(l.b);
  emit(k, p);
}

// Résout u rel T (u polynôme en x de degré 1 ou 2 ; T constante, rationnelle
// si degré 2). Résultat dans `out`.
bool solvePoly(int u, Rel rel, int T, Set& out) {
  int m = pmark();
  Poly* P = palloc();
  if (!sToPoly(u, *P)) {
    prelease(m);
    fail("Expression non traitée (polynôme en x attendu sous e^ ou ln)");
    return false;
  }
  int d = pdeg(*P);
  bool ok = true;
  if (d <= 0) {
    double tv, uv = rdouble(pcoef(*P, 0));
    ok = sValue(T, &tv);
    double diff = uv - tv;
    bool truth = rel == Rel::Eq   ? samePt(uv, tv)
                 : rel == Rel::Lt ? diff < 0 && !samePt(uv, tv)
                 : rel == Rel::Gt ? diff > 0 && !samePt(uv, tv)
                 : rel == Rel::Le ? diff <= 0 || samePt(uv, tv)
                                  : diff >= 0 || samePt(uv, tv);
    if (truth && rel != Rel::Eq)
      setAll(out);
    else if (truth)
      setAll(out);  // tout réel
    else
      setNone(out, rel == Rel::Eq);
  } else if (d == 1) {
    Rat a = pcoef(*P, expOf(0, 1)), b = pcoef(*P, 0);
    int x0 = simp(sBin(S::Div, sBin(S::Sub, T, sNum(b)), sNum(a)));
    Rel r2 = a.n < 0 ? flipRel(rel) : rel;
    if (failed()) {
      prelease(m);
      return false;
    }
    Line l;
    l.s("x");
    putRel(l, r2);
    sPut(l, x0);
    emit(Kind::Step, l);
    Pt p;
    ptFromNode(p, x0);
    if (r2 == Rel::Eq) {
      setNone(out, true);
      out.pts[out.n++] = p;
    } else {
      setNone(out, false);
      bool closed = !strict(r2);
      if (wantsPlus(r2))
        addIv(out, endAt(p, closed), endInf());
      else
        addIv(out, endInf(), endAt(p, closed));
    }
  } else if (d == 2) {
    Rat t;
    if (!sConst(T, &t)) {
      prelease(m);
      fail("Second degré avec un second membre non rationnel : non traité");
      return false;
    }
    Rat a, b, c;
    quadCoefs(*P, 0, a, b, c);
    c = rsub(c, t);
    Quad q;
    quadCompute(a, b, c, q);
    quadSteps(q, 'x');
    if (failed()) {
      prelease(m);
      return false;
    }
    Pt r[2];
    for (int i = 0; i < q.count; i++) ptFromRoot(r[i], q.r[i]);
    if (q.count == 2 && r[0].v > r[1].v) {
      Pt tmp = r[0];
      r[0] = r[1];
      r[1] = tmp;
    }
    if (rel == Rel::Eq) {
      setNone(out, true);
      for (int i = 0; i < q.count; i++) out.pts[out.n++] = r[i];
    } else {
      // Signe de a à l'extérieur des racines.
      bool plusOut = a.n > 0;
      bool wantOut = wantsPlus(rel) == plusOut;
      bool closed = !strict(rel);
      setNone(out, false);
      if (q.count == 0) {
        if (wantOut) setAll(out);
      } else if (q.count == 1) {
        if (wantOut) {
          if (closed) {
            setAll(out);
          } else {
            addIv(out, endInf(), endAt(r[0], false));
            addIv(out, endAt(r[0], false), endInf());
          }
        } else if (closed) {
          setNone(out, true);
          out.pts[out.n++] = r[0];
        }
      } else if (wantOut) {
        addIv(out, endInf(), endAt(r[0], closed));
        addIv(out, endAt(r[1], closed), endInf());
      } else {
        addIv(out, endAt(r[0], closed), endAt(r[1], closed));
      }
    }
  } else {
    ok = false;
    fail("Degré trop élevé sous e^ ou ln : non traité");
  }
  prelease(m);
  return ok && !failed();
}

// ---------------------------------------------------------------- conditions (ln)

struct Cond {
  int n;
  int16_t u[4];
};

void collectLn(int n, Cond& c) {
  if (!sHasX(n)) return;
  const SNode s = g_sn[n];
  switch (s.op) {
    case S::Ln:
      if (c.n < 4) c.u[c.n++] = (int16_t)simp(s.a);
      collectLn(s.a, c);
      return;
    case S::Add:
    case S::Sub:
    case S::Mul:
    case S::Div:
      collectLn(s.a, c);
      collectLn(s.b, c);
      return;
    case S::Neg:
    case S::Pow:
    case S::Exp:
    case S::Sqrt:
    case S::Sin:
    case S::Cos: collectLn(s.a, c); return;
    default: return;
  }
}

bool condOk(const Cond& c, double x) {
  for (int i = 0; i < c.n; i++) {
    double v;
    if (!sEval(c.u[i], x, &v) || v <= 0) return false;
  }
  return true;
}

// Ensemble où toutes les conditions u > 0 sont vraies.
bool condSet(const Cond& c, Set& out) {
  setAll(out);
  for (int i = 0; i < c.n && !failed(); i++) {
    if (sPositive(c.u[i]) == 1) continue;
    Set s;
    Attempt at;
    at.begin();
    Report* rep = report();
    int saved = rep->count;
    bool ok = solvePoly(c.u[i], Rel::Gt, sInt(0), s);
    rep->count = saved;  // lignes de calcul de la condition non affichées
    if (at.end() || !ok) return false;
    intersect(out, s);
  }
  return true;
}

void emitConditions(const Cond& c) {
  for (int i = 0; i < c.n; i++) {
    Line l;
    l.s("Condition : ");
    sPut(l, c.u[i]);
    l.s(" > 0");
    if (sPositive(c.u[i]) == 1) l.s(" (toujours vrai)");
    emit(Kind::Note, l);
  }
}

// Filtre les solutions d'une équation par les conditions.
void filterPoints(Set& s, const Cond& c) {
  if (c.n == 0) return;
  int k = 0;
  for (int i = 0; i < s.n; i++) {
    Line l;
    l.s("x = ").s(s.pts[i].text);
    if (condOk(c, s.pts[i].v)) {
      l.s(c.n > 1 ? " vérifie les conditions" : " vérifie la condition");
      s.pts[k++] = s.pts[i];
    } else {
      l.s(" ne vérifie pas la condition : rejetée");
    }
    emit(Kind::Note, l);
  }
  s.n = k;
}

// ---------------------------------------------------------------- classement

struct Atom {
  Rat c;
  int16_t node;  // Exp(u), Ln(u)
  int8_t e;      // exposant (1, ou 2 pour (ln u)²)
};

// D = Σ c·atome + K ; false si un terme n'a pas cette forme.
bool classify(int D, Atom* at, int& na, int& K) {
  int16_t terms[8];
  int nt = sTerms(D, terms, 8);
  na = 0;
  K = sInt(0);
  for (int i = 0; i < nt; i++) {
    int t = terms[i];
    if (!sHasX(t)) {
      K = sBin(S::Add, K, t);
      continue;
    }
    int m = pmark();
    Parts pr;
    bool ok = sSplit(t, pr, false) && pr.n == 1 && pdeg(*pr.P) == 0 && !pr.poly[0] &&
              (sop(pr.node[0]) == S::Exp || sop(pr.node[0]) == S::Ln) && (pr.e[0] == 1 || pr.e[0] == 2) && na < 3;
    if (ok && pr.e[0] == 2 && sop(pr.node[0]) != S::Ln) ok = false;
    if (ok) at[na++] = {pr.c, pr.node[0], pr.e[0]};
    prelease(m);
    if (!ok) return false;
  }
  K = simp(K);
  return !failed();
}

bool sameKind(const Atom& a, const Atom& b) { return sop(a.node) == sop(b.node); }

// e^u rel w  /  ln u rel w.
bool solveAtom(int A, Rel rel, int w, const Cond& cond, Set& out) {
  int u = sa(A);
  double wv;
  if (!sValue(w, &wv)) {
    fail("Second membre non calculable");
    return false;
  }
  if (sop(A) == S::Exp) {
    if (wv <= 0) {
      Line l;
      l.s("e^X > 0 pour tout X, et ");
      sPut(l, w);
      l.s(wv < 0 ? " < 0" : " = 0");
      emit(Kind::Note, l);
      if (rel == Rel::Eq || rel == Rel::Lt || rel == Rel::Le)
        setNone(out, rel == Rel::Eq);
      else
        setAll(out);
      return true;
    }
    int lw = simp(sUn(S::Ln, w));
    if (failed()) return false;
    emit(Kind::Note, rel == Rel::Eq ? "e^a = e^b ⇔ a = b ; e^a = k ⇔ a = ln k (k > 0)"
                                    : "exp est strictement croissante : e^a < e^b ⇔ a < b");
    relLine(Kind::Step, "", u, rel, lw);
    return solvePoly(u, rel, lw, out);
  }
  // ln u rel w ⇔ u rel e^w (avec u > 0)
  int ew = simp(sUn(S::Exp, w));
  if (failed()) return false;
  emit(Kind::Note, rel == Rel::Eq ? "ln a = k ⇔ a = e^k (a > 0)" : "ln est strictement croissante sur ]0 ; +∞[");
  relLine(Kind::Step, "", u, rel, ew);
  (void)cond;
  return solvePoly(u, rel, ew, out);
}

void finishSet(Set& s, const Cond& cond, Rel rel) {
  if (rel == Rel::Eq) {
    filterPoints(s, cond);
  } else if (cond.n) {
    Set d;
    if (condSet(cond, d)) {
      intersect(s, d);
    } else {
      emit(Kind::Note, "Conditions non résolues : vérifier le domaine");
    }
  }
  Line l;
  putSet(l, s);
  emit(Kind::Result, l);
}

}  // namespace

void toolExpLn(const char* input) {
  SExpr e;
  if (!sParse(input, e, kAllowRel)) return;
  if (e.rel == Rel::None) {
    fail("Il faut une équation (=) ou une inéquation (<, >, ≤, ≥)");
    return;
  }
  s_orig[0] = 0;
  relLine(Kind::Step, e.rel == Rel::Eq ? "Équation : " : "Inéquation : ", e.lhs, e.rel, e.rhs);
  {
    Line l;
    sPut(l, e.lhs);
    putRel(l, e.rel);
    sPut(l, e.rhs);
    Str o;
    o.init(s_orig, sizeof s_orig);
    o.s(l.b);
  }
  if (sHasOp(e.lhs, S::Sqrt) || sHasOp(e.rhs, S::Sqrt) || sHasOp(e.lhs, S::Sin) || sHasOp(e.rhs, S::Sin) ||
      sHasOp(e.lhs, S::Cos) || sHasOp(e.rhs, S::Cos)) {
    fail("Seules exp et ln sont traitées ici");
    return;
  }
  Cond cond;
  cond.n = 0;
  collectLn(e.lhs, cond);
  collectLn(e.rhs, cond);
  if (failed()) return;
  emitConditions(cond);
  int D = simp(sBin(S::Sub, e.lhs, e.rhs));
  if (failed()) return;
  Atom at[3];
  int na, K;
  if (!classify(D, at, na, K)) {
    if (!failed())
      fail("Forme non reconnue : e^u = k, ln u = k, e^u = e^v, ln u = ln v, ae^(2x) + be^x + c = 0");
    return;
  }
  Rel rel = e.rel;
  Set s;
  // (ln u)² et ln u, ou e^(2u) et e^u : changement de variable.
  if (na == 2 && sameKind(at[0], at[1])) {
    int i2 = -1, i1 = -1;
    for (int i = 0; i < 2; i++) {
      int u = sa(at[i].node);
      int j = 1 - i;
      if (sop(at[i].node) == S::Ln) {
        if (at[i].e == 2 && at[j].e == 1 && sSame(u, sa(at[j].node))) i2 = i, i1 = j;
      } else {
        int twice = simp(sBin(S::Mul, sInt(2), sa(at[j].node)));
        if (sSame(u, twice)) i2 = i, i1 = j;
      }
    }
    if (i2 >= 0) {
      Rat k;
      if (!sConst(K, &k)) {
        fail("Terme constant non rationnel : non traité");
        return;
      }
      if (rel != Rel::Eq) {
        fail("Inéquation de ce type non traitée (seulement l'équation)");
        return;
      }
      bool isLn = sop(at[i1].node) == S::Ln;
      emitExpr(Kind::Note, "On pose X = ", at[i1].node, isLn ? "" : " (X > 0)");
      Rat a = at[i2].c, b = at[i1].c;
      {
        // X au lieu de x : écrit à la main.
        Line q;
        q.s("Équation en X : ");
        bool first = true;
        Rat cs[3] = {a, b, k};
        for (int d = 0; d < 3; d++) {
          if (cs[d].n == 0) continue;
          if (!first) q.s(cs[d].n < 0 ? " - " : " + ");
          else if (cs[d].n < 0) q.c('-');
          Rat ab = rabs(cs[d]);
          if (d == 2 || !rone(ab)) putRat(q, ab);
          if (d == 0) q.s("X²");
          if (d == 1) q.c('X');
          first = false;
        }
        q.s(" = 0");
        emit(Kind::Step, q);
      }
      Quad qd;
      quadCompute(a, b, k, qd);
      quadSteps(qd, 'X');
      if (failed()) return;
      setNone(s, true);
      for (int i = 0; i < qd.count && !failed(); i++) {
        Pt r;
        ptFromRoot(r, qd.r[i]);
        Line l;
        l.s("X = ").s(r.text);
        int rnode = r.node;
        if (rnode < 0) {
          // a + b√d
          const Root& R0 = qd.r[i];
          rnode = simp(sBin(S::Add, sNum(R0.a), sBin(S::Mul, sNum(R0.b), sUn(S::Sqrt, sInt(R0.d)))));
        }
        if (!isLn && r.v <= 0) {
          l.s(" : impossible car e^u > 0");
          emit(Kind::Note, l);
          continue;
        }
        emit(Kind::Step, l);
        int u = sa(at[i1].node);
        Set one;
        int target = rnode;
        relLine(Kind::Step, "", at[i1].node, Rel::Eq, target);
        bool ok = isLn ? solvePoly(u, Rel::Eq, simp(sUn(S::Exp, target)), one)
                       : solvePoly(u, Rel::Eq, simp(sUn(S::Ln, target)), one);
        if (!ok) return;
        for (int j = 0; j < one.n && s.n < 4; j++) s.pts[s.n++] = one.pts[j];
      }
      sortPts(s.pts, s.n);
      finishSet(s, cond, rel);
      return;
    }
  }
  if (na == 1) {
    // c·A + K rel 0 ⇔ A rel' -K/c
    Rat c = at[0].c;
    Rel r2 = c.n < 0 ? flipRel(rel) : rel;
    if (at[0].e != 1) {
      fail("Forme non reconnue : (ln u)² seul, non traité");
      return;
    }
    int w = simp(sBin(S::Div, sUn(S::Neg, K), sNum(c)));
    if (failed()) return;
    if (!(rone(c) && sIsZero(K))) relLine(Kind::Step, "", at[0].node, r2, w);
    if (!solveAtom(at[0].node, r2, w, cond, s)) return;
    finishSet(s, cond, rel);
    return;
  }
  if (na == 2 && sameKind(at[0], at[1]) && sIsZero(K) && at[0].e == 1 && at[1].e == 1) {
    Rat c1 = at[0].c, c2 = at[1].c;
    int u = sa(at[0].node), v = sa(at[1].node);
    if (sop(at[0].node) == S::Ln) {
      if (!req(c1, rneg(c2))) {
        fail("Forme a·ln u + b·ln v non traitée (seulement ln u = ln v)");
        return;
      }
      Rel r2 = c1.n < 0 ? flipRel(rel) : rel;
      relLine(Kind::Step, "", at[0].node, r2, at[1].node);
      emit(Kind::Note, rel == Rel::Eq ? "ln a = ln b ⇔ a = b (a > 0, b > 0)" : "ln est strictement croissante sur ]0 ; +∞[");
      int diff = simp(sBin(S::Sub, u, v));
      relLine(Kind::Step, "", u, r2, v);
      if (!solvePoly(diff, r2, sInt(0), s)) return;
      finishSet(s, cond, rel);
      return;
    }
    // c1·e^u + c2·e^v rel 0 ⇔ e^(u - v) rel' -c2/c1 (on divise par c1·e^v)
    Rel r2 = c1.n < 0 ? flipRel(rel) : rel;
    int w = sNum(rdiv(rneg(c2), c1));
    if (req(c1, rneg(c2))) {
      relLine(Kind::Step, "", at[0].node, r2, at[1].node);
      emit(Kind::Note, rel == Rel::Eq ? "e^a = e^b ⇔ a = b" : "exp est strictement croissante : e^a < e^b ⇔ a < b");
      relLine(Kind::Step, "", u, r2, v);
      int diff = simp(sBin(S::Sub, u, v));
      if (!solvePoly(diff, r2, sInt(0), s)) return;
    } else {
      emit(Kind::Note, "On divise par e^v > 0 : e^u/e^v = e^(u - v)");
      int A = simp(sUn(S::Exp, sBin(S::Sub, u, v)));
      if (failed()) return;
      if (sop(A) != S::Exp) {
        fail("Forme non reconnue");
        return;
      }
      relLine(Kind::Step, "", A, r2, w);
      if (!solveAtom(A, r2, w, cond, s)) return;
    }
    finishSet(s, cond, rel);
    return;
  }
  fail("Forme non reconnue : e^u = k, ln u = k, e^u = e^v, ln u = ln v, ae^(2x) + be^x + c = 0");
}

// ---------------------------------------------------------------- équations différentielles

void toolDifferential(const char* const fields[kMaxFields]) {
  SExpr e;
  if (!sParseField(nullptr, fields[0], e, kAllowRel | kAllowY)) return;
  if (e.rel != Rel::Eq) {
    fail("Il faut une équation, par exemple y' = 2y + 3");
    return;
  }
  s_orig[0] = 0;
  relLine(Kind::Step, "Équation : ", e.lhs, Rel::Eq, e.rhs);
  int D = simp(sBin(S::Sub, e.lhs, e.rhs));
  if (failed()) return;
  int16_t terms[8];
  int nt = sTerms(D, terms, 8);
  Rat al = R(0), be = R(0), k = R(0);
  for (int i = 0; i < nt; i++) {
    int t = terms[i];
    Rat c;
    if (sIsNum(t, &c)) {
      k = radd(k, c);
      continue;
    }
    if (sHasX(t)) {
      fail("Second membre non constant : seules y' = ay + b sont traitées");
      return;
    }
    int m = pmark();
    Parts pr;
    bool ok = sSplit(t, pr, false) && pr.n == 1 && pr.e[0] == 1 && pdeg(*pr.P) <= 0 &&
              (sop(pr.node[0]) == S::Y || sop(pr.node[0]) == S::Yp);
    if (ok) {
      if (sop(pr.node[0]) == S::Yp)
        al = radd(al, pr.c);
      else
        be = radd(be, pr.c);
    }
    prelease(m);
    if (!ok) {
      fail("Seules les équations y' = ay + b (a, b nombres) sont traitées");
      return;
    }
  }
  if (al.n == 0) {
    fail("Il manque y' dans l'équation");
    return;
  }
  Rat a = rdiv(rneg(be), al), b = rdiv(rneg(k), al);
  if (failed()) return;
  {
    Line l;
    l.s("y' = ");
    if (a.n != 0) {
      if (a.n == -1 && a.d == 1)
        l.c('-');
      else if (a.d != 1)
        putRatP(l, a);
      else if (!rone(a))
        putRat(l, a);
      l.c('y');
    }
    if (b.n != 0 || a.n == 0) {
      if (a.n != 0) l.s(b.n < 0 ? " - " : " + ");
      putRat(l, a.n != 0 ? rabs(b) : b);
    }
    l.s(" : a = ");
    putRat(l, a);
    l.s(", b = ");
    putRat(l, b);
    emit(Kind::Step, l);
  }
  int X = sLeaf(S::X);
  int sol;  // solution particulière ou terme constant
  int expo = -1;
  if (a.n == 0) {
    emit(Kind::Note, "a = 0 : y' = b, les solutions sont les primitives de b");
    Line r;
    r.s("y = ");
    if (b.n) {
      sPut(r, simp(sBin(S::Mul, sNum(b), X)));
      r.s(" + C");
    } else {
      r.c('C');
    }
    r.s(", C ∈ ℝ");
    emit(Kind::Result, r);
    sol = simp(sBin(S::Mul, sNum(b), X));
  } else {
    expo = simp(sUn(S::Exp, sBin(S::Mul, sNum(a), X)));
    emitExpr(Kind::Note, "Les solutions de y' = ay sont les fonctions y = C", expo, ", C ∈ ℝ");
    Rat p = rdiv(rneg(b), a);
    sol = sNum(p);
    if (b.n != 0) {
      Line l;
      l.s("Solution constante : y = -b/a = ");
      putRat(l, p);
      emit(Kind::Step, l);
      emit(Kind::Note, "Solutions de y' = ay + b : y = Ce^(ax) - b/a");
    }
    Line r;
    r.s("y = C");
    sPut(r, expo);
    if (p.n) {
      r.s(p.n < 0 ? " - " : " + ");
      putRat(r, rabs(p));
    }
    r.s(", C ∈ ℝ");
    emit(Kind::Result, r);
  }
  // Condition initiale.
  const char* fx = fields[1] ? fields[1] : "";
  const char* fy = fields[2] ? fields[2] : "";
  if (!fx[0] && !fy[0]) return;
  if (!fx[0] || !fy[0]) {
    fail("Condition initiale : saisir x₀ et y₀");
    return;
  }
  SExpr ex, ey;
  if (!sParseField("x₀", fx, ex, kNoX) || !sParseField("y₀", fy, ey, kNoX)) return;
  int x0 = simp(ex.root), y0 = simp(ey.root);
  if (failed()) return;
  emit(Kind::Title, "Condition initiale");
  char xt[32], yt[32];
  Str xs, ys;
  xs.init(xt, sizeof xt);
  ys.init(yt, sizeof yt);
  sPut(xs, x0);
  sPut(ys, y0);
  int C;
  if (a.n == 0) {
    // y = bx + C : C = y₀ - b·x₀
    Line l;
    l.s("y(").s(xt).s(") = ").s(yt).s(" : ");
    sPut(l, simp(sBin(S::Mul, sNum(b), x0)));
    l.s(" + C = ").s(yt);
    emit(Kind::Step, l);
    C = simp(sBin(S::Sub, y0, sBin(S::Mul, sNum(b), x0)));
  } else {
    int e0 = simp(sSubst(expo, x0));
    Line l;
    l.s("y(").s(xt).s(") = ").s(yt).s(" : C");
    if (!sIsOne(e0)) {
      l.s("×");
      sPutP(l, e0);
    }
    Rat p = rdiv(rneg(b), a);
    if (p.n) {
      l.s(p.n < 0 ? " - " : " + ");
      putRat(l, rabs(p));
    }
    l.s(" = ").s(yt);
    emit(Kind::Step, l);
    C = simp(sBin(S::Div, sBin(S::Sub, y0, sol), e0));
  }
  if (failed()) return;
  emitExpr(Kind::Step, "C = ", C);
  int y = a.n == 0 ? sBin(S::Add, sol, C) : sBin(S::Add, sBin(S::Mul, C, expo), sol);
  y = simp(y);
  if (failed()) return;
  emitExpr(Kind::Result, "y = ", y);
  emit(Kind::Note, "C'est l'unique solution vérifiant la condition initiale");
}

}  // namespace lw::math
