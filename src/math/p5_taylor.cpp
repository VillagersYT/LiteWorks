// Phase 5 : développements limités (Taylor) en a, à l'ordre n ≤ 6 :
// fonctions usuelles (e^u, ln(1 + u), 1/(1 - u), (1 + u)^k, √(1 + u),
// sin, cos), sommes, produits, quotients, compositions ; coefficients exacts.
#include <string.h>

#include "math/p3_common.h"
#include "math/p5_common.h"

namespace lw::math::p5 {

namespace {

constexpr int kOrd = 8;  // ordre interne (n + 2)

struct Ser {
  Rat c[kOrd + 1];
};

int s_M = 5;           // ordre interne du calcul
uint16_t s_noted = 0;  // DL usuels déjà rappelés
int s_depth = 0;
bool s_shift = false;  // a ≠ 0 : x désigne h = x - a

void serZero(Ser& s) {
  for (int k = 0; k <= kOrd; k++) s.c[k] = R(0);
}

void serMul(Ser& r, const Ser& a, const Ser& b) {
  Ser t;
  serZero(t);
  for (int i = 0; i <= s_M; i++) {
    if (a.c[i].n == 0) continue;
    for (int j = 0; i + j <= s_M; j++) t.c[i + j] = radd(t.c[i + j], rmul(a.c[i], b.c[j]));
  }
  r = t;
}

int valuation(const Ser& s) {
  for (int k = 0; k <= s_M; k++)
    if (s.c[k].n) return k;
  return s_M + 1;
}

// 1/b (b0 ≠ 0).
void serInv(Ser& r, const Ser& b) {
  Ser t;
  serZero(t);
  t.c[0] = rdiv(R(1), b.c[0]);
  for (int k = 1; k <= s_M && !failed(); k++) {
    Rat acc = R(0);
    for (int j = 1; j <= k; j++) acc = radd(acc, rmul(b.c[j], t.c[k - j]));
    t.c[k] = rneg(rdiv(acc, b.c[0]));
  }
  r = t;
}

// Écriture de Σ c_k v^k jusqu'à l'ordre n. input : format tampon.
void putSer(Str& s, const Ser& a, int n, const char* var, bool paren, bool input) {
  bool first = true;
  for (int k = 0; k <= n; k++) {
    Rat c = a.c[k];
    if (c.n == 0) continue;
    bool neg = c.n < 0;
    int64_t an = neg ? -c.n : c.n;
    if (input) {
      if (neg) s.c('-');
      else if (!first) s.c('+');
    } else {
      if (neg) s.s(first ? "-" : " - ");
      else if (!first) s.s(" + ");
    }
    first = false;
    if (k == 0) {
      s.i(an);
    } else {
      if (an != 1) s.i(an);
      if (paren) s.c('(');
      s.s(var);
      if (paren) s.c(')');
      if (k > 1) {
        if (input)
          s.c('^').i(k);
        else
          putSup(s, k);
      }
    }
    if (c.d != 1) s.c('/').i(c.d);
  }
  if (first) s.c('0');
}

// Rappel d'un DL usuel (une fois par fonction) : « e^u = 1 + u + … + o(uⁿ) ».
void noteUsual(int id, const char* lhsX, const char* lhsU, const Ser& g, int u) {
  if (s_noted & (1u << id)) return;
  s_noted |= (uint16_t)(1u << id);
  int n = s_M - 2 < 1 ? 1 : s_M - 2;
  bool isX = sop(u) == S::X;
  const char* v = isX ? (s_shift ? "h" : "x") : "u";
  Line l;
  l.s("DL usuel : ");
  for (const char* q = isX ? lhsX : lhsU; *q; q++) l.c(s_shift && *q == 'x' ? 'h' : *q);
  l.s(" = ");
  putSer(l, g, n, v, false, false);
  l.s(" + o(").s(v);
  if (n > 1) putSup(l, n);
  l.c(')');
  emit(Kind::Note, l);
  if (!isX) {
    Line m;
    m.s("avec u = ");
    sPut(m, u);
    if (s_shift)
      for (int q = 0; q < m.n; q++)
        if (m.b[q] == 'x') m.b[q] = 'h';
    m.s(" (u → 0)");
    emit(Kind::Note, m);
  }
}

// Série de g(w), w de terme constant nul : Σ g_k w^k.
void compose(Ser& r, const Ser& g, const Ser& w) {
  Ser p, acc;
  serZero(p);
  serZero(acc);
  p.c[0] = R(1);
  for (int k = 0; k <= s_M && !failed(); k++) {
    if (g.c[k].n)
      for (int j = 0; j <= s_M; j++) acc.c[j] = radd(acc.c[j], rmul(g.c[k], p.c[j]));
    serMul(p, p, w);
  }
  r = acc;
}

Rat fact(int k) {
  int64_t f = 1;
  for (int i = 2; i <= k; i++) f *= i;
  return R(f);
}

bool series(int n, Ser& out);

bool unaryFn(S op, int u, Ser& out) {
  Ser w;
  if (!series(u, w)) return false;
  Rat c0 = w.c[0];
  Ser g;
  serZero(g);
  if (op == S::Exp || op == S::Sin || op == S::Cos) {
    if (c0.n) {
      fail(op == S::Exp ? "DL de e^u en un point où u ≠ 0 : coefficients non rationnels (non traité)"
                        : "DL de sin(u), cos(u) : u doit tendre vers 0");
      return false;
    }
    for (int k = 0; k <= s_M; k++) {
      if (op == S::Exp) g.c[k] = rdiv(R(1), fact(k));
      if (op == S::Sin && k % 2 == 1) g.c[k] = rdiv(R((k / 2) % 2 ? -1 : 1), fact(k));
      if (op == S::Cos && k % 2 == 0) g.c[k] = rdiv(R((k / 2) % 2 ? -1 : 1), fact(k));
    }
    noteUsual(op == S::Exp ? 0 : (op == S::Sin ? 1 : 2), op == S::Exp ? "e^x" : (op == S::Sin ? "sin(x)" : "cos(x)"),
              op == S::Exp ? "e^u" : (op == S::Sin ? "sin(u)" : "cos(u)"), g, u);
    compose(out, g, w);
    return !failed();
  }
  if (op == S::Ln) {
    if (!(c0.n == 1 && c0.d == 1)) {
      fail(c0.n <= 0 ? "ln(u) : u doit tendre vers une valeur > 0"
                     : "DL de ln(u) avec u → c ≠ 1 : ln(c) non rationnel (non traité)");
      return false;
    }
    w.c[0] = R(0);
    for (int k = 1; k <= s_M; k++) g.c[k] = makeRat(k % 2 ? 1 : -1, k);
    noteUsual(3, "ln(1 + x)", "ln(1 + u)", g, simp(sBin(S::Sub, u, sInt(1))));
    compose(out, g, w);
    return !failed();
  }
  if (op == S::Sqrt) {
    Rat r;
    if (c0.n <= 0 || !rsquare(c0, &r)) {
      fail("√u : u doit tendre vers un carré de rationnel > 0 (ex. 1)");
      return false;
    }
    // √u = r √(1 + w/c0)
    for (int k = 1; k <= s_M; k++) w.c[k] = rdiv(w.c[k], c0);
    w.c[0] = R(0);
    Rat coef = R(1);
    for (int k = 0; k <= s_M && !failed(); k++) {
      g.c[k] = coef;
      coef = rdiv(rmul(coef, rsub(makeRat(1, 2), R(k))), R(k + 1));
    }
    noteUsual(4, "√(1 + x)", "√(1 + u)", g, simp(sBin(S::Sub, sBin(S::Div, u, sNum(c0)), sInt(1))));
    compose(out, g, w);
    for (int k = 0; k <= s_M; k++) out.c[k] = rmul(out.c[k], r);
    return !failed();
  }
  fail("Fonction non prise en charge pour un DL");
  return false;
}

bool series(int n, Ser& out) {
  if (failed()) return false;
  if (++s_depth > 18) {
    fail("Expression trop imbriquée");
    return false;
  }
  serZero(out);
  bool ok = true;
  switch (sop(n)) {
    case S::Num: out.c[0] = sRat(n); break;
    case S::X: out.c[1] = R(1); break;
    case S::Add:
    case S::Sub: {
      Ser b;
      ok = series(sa(n), out) && series(sb(n), b);
      if (ok)
        for (int k = 0; k <= s_M; k++) out.c[k] = sop(n) == S::Add ? radd(out.c[k], b.c[k]) : rsub(out.c[k], b.c[k]);
      break;
    }
    case S::Neg:
      ok = series(sa(n), out);
      for (int k = 0; ok && k <= s_M; k++) out.c[k] = rneg(out.c[k]);
      break;
    case S::Mul: {
      Ser b;
      ok = series(sa(n), out) && series(sb(n), b);
      if (ok) {
        if (!(s_noted & 0x100) && valuation(out) < s_M && valuation(b) < s_M && sHasX(sa(n)) && sHasX(sb(n))) {
          s_noted |= 0x100;
          emit(Kind::Note, "Produit : on multiplie les DL et on garde les termes de degré ≤ n");
        }
        serMul(out, out, b);
      }
      break;
    }
    case S::Div: {
      Ser b;
      ok = series(sa(n), out) && series(sb(n), b);
      if (!ok) break;
      int v = valuation(b);
      if (v > s_M) {
        fail(kErrDivZero);
        ok = false;
        break;
      }
      if (v > 0) {
        // Simplification par x^v (ex. sin(x)/x).
        if (valuation(out) < v || v > 2) {
          fail("Quotient : le dénominateur tend vers 0 (pas de DL)");
          ok = false;
          break;
        }
        for (int k = 0; k <= s_M; k++) {
          out.c[k] = k + v <= s_M ? out.c[k + v] : R(0);
          b.c[k] = k + v <= s_M ? b.c[k + v] : R(0);
        }
        emit(Kind::Note, "On simplifie le quotient par une puissance de x");
      }
      if (!(s_noted & 0x200) && sHasX(sb(n))) {
        s_noted |= 0x200;
        emit(Kind::Note, "Quotient : 1/v avec v(0) ≠ 0 se développe comme 1/(1 + u) = 1 - u + u² - …");
      }
      Ser inv;
      serInv(inv, b);
      serMul(out, out, inv);
      break;
    }
    case S::Pow: {
      Ser b;
      ok = series(sa(n), b);
      if (!ok) break;
      int k = sk(n);
      if (k < 0) {
        if (b.c[0].n == 0) {
          fail("Puissance négative d'une expression qui tend vers 0 : pas de DL");
          ok = false;
          break;
        }
        serInv(b, b);
        k = -k;
        if (sHasX(sa(n)) && !(s_noted & 0x400)) {
          s_noted |= 0x400;
          emit(Kind::Note, "DL usuel : 1/(1 - u) = 1 + u + u² + … + uⁿ + o(uⁿ)");
        }
      }
      serZero(out);
      out.c[0] = R(1);
      for (int i = 0; i < k && !failed(); i++) serMul(out, out, b);
      ok = !failed();
      break;
    }
    case S::Exp:
    case S::Ln:
    case S::Sqrt:
    case S::Sin:
    case S::Cos: ok = unaryFn(sop(n), sa(n), out); break;
    default:
      fail("Expression non prise en charge pour un DL");
      ok = false;
  }
  s_depth--;
  return ok && !failed();
}

}  // namespace

void toolTaylor(const char* f, const char* var, const char* at, const char* order) {
  if (!var || strcmp(var, "x") != 0) {
    fail("taylor : la variable est x (taylor(f,x,a,n))");
    return;
  }
  Rat a;
  {
    p3::Cur c = {at ? at : "0", 0};
    if (!p3::parseRat(c, a) || !c.end()) {
      if (!failed() || true) {
        g_error = nullptr;
        fail("Point a : nombre rationnel attendu");
      }
      return;
    }
  }
  int64_t n;
  {
    p3::Cur c = {order ? order : "5", 0};
    if (!p3::readInt(c, n) || !c.end() || n < 1 || n > 6) {
      g_error = nullptr;
      fail("Ordre n : entier de 1 à 6");
      return;
    }
  }
  SExpr e;
  if (!sParseField("f(x)", f, e, 0)) return;
  s_M = (int)n + 2;
  s_noted = 0;
  s_depth = 0;
  s_shift = a.n != 0;
  {
    Line t;
    t.s("DL à l'ordre ").i(n).s(" en ");
    putRat(t, a);
    emit(Kind::Title, t);
  }
  int g = e.root;
  char hv[24];
  {
    Str h;
    h.init(hv, sizeof hv);
    if (a.n == 0) {
      h.s("x");
    } else {
      h.s("x ").s(a.n > 0 ? "- " : "+ ");
      putRat(h, rabs(a));
    }
  }
  if (a.n) {
    Line l;
    l.s("On pose h = ").s(hv).s(" : x = ");
    putRat(l, a);
    l.s(" + h, h → 0");
    emit(Kind::Step, l);
    g = sSubst(e.root, sBin(S::Add, sLeaf(S::X), sNum(a)));
  }
  Ser out;
  if (!series(g, out)) return;
  Line l;
  {
    Line fx;
    sPut(fx, e.root);
    if (fx.n <= 28 && !fx.over)
      l.s(fx.b);
    else
      l.s("f(x)");
  }
  l.s(" = ");
  putSer(l, out, (int)n, hv, a.n != 0, false);
  l.s(" + o(");
  if (a.n) l.c('(');
  l.s(hv);
  if (a.n) l.c(')');
  if (n > 1) putSup(l, (int)n);
  l.c(')');
  emit(Kind::Result, l);
  if (a.n == 0) {
    Line c;
    c.s("Partie régulière : coefficients exacts jusqu'à x");
    putSup(c, (int)n);
    emit(Kind::Note, c);
  }
  char hi[24];
  {
    Str h;
    h.init(hi, sizeof hi);
    h.s("x");
    if (a.n) {
      h.c(a.n > 0 ? '-' : '+');
      putRatIn(h, rabs(a));
    }
  }
  Str& an = answerStr();
  an.init(an.b, an.cap);
  putSer(an, out, (int)n, hi, a.n != 0, true);
}

}  // namespace lw::math::p5
