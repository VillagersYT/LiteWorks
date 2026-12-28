// Équations et inéquations à une inconnue ; étude complète du second degré.

#include <string.h>

#include "math/algebra.h"
#include "math/tools.h"

namespace lw::math {

enum : uint32_t { kOnceProduct = 1u << 8 };

static const int kVar = 0;  // une seule lettre : index 0

// ---------------------------------------------------------------- ensembles

struct RootSet {
  int n;
  Root r[SignTable::kMaxRoots];
};

static void rootAdd(RootSet& s, const Root& x) {
  for (int i = 0; i < s.n; i++)
    if (rootEq(s.r[i], x)) return;
  if (s.n >= SignTable::kMaxRoots) {
    fail("Trop de valeurs remarquables pour le tableau");
    return;
  }
  int i = s.n;
  while (i > 0 && s.r[i - 1].v > x.v) {
    s.r[i] = s.r[i - 1];
    i--;
  }
  s.r[i] = x;
  s.n++;
}

// Racines réelles d'un facteur de degré 1 ou 2.
static int factorRoots(const Poly& f, Root* out) {
  int d = pdegIn(f, kVar);
  if (d == 1) {
    Rat a = pcoef(f, expOf(kVar, 1)), b = pcoef(f, 0);
    out[0] = rootRat(rdiv(rneg(b), a));
    return 1;
  }
  if (d == 2) {
    Rat a, b, c;
    quadCoefs(f, kVar, a, b, c);
    Quad q;
    quadCompute(a, b, c, q);
    for (int i = 0; i < q.count; i++) out[i] = q.r[q.count == 1 ? 0 : i];
    if (q.count == 2 && out[0].v > out[1].v) {
      Root t = out[0];
      out[0] = out[1];
      out[1] = t;
    }
    return q.count;
  }
  return 0;
}

static void putSetOfRoots(Str& s, const RootSet& rs) {
  if (rs.n == 0) {
    s.s("S = ∅");
    return;
  }
  s.s("S = { ");
  for (int i = 0; i < rs.n; i++) {
    if (i) s.s(" ; ");
    putRoot(s, rs.r[i]);
  }
  s.s(" }");
}

static bool relStrict(Rel r) { return r == Rel::Lt || r == Rel::Gt; }
static bool relWantsPlus(Rel r) { return r == Rel::Gt || r == Rel::Ge; }

// S d'après la dernière ligne du tableau.
static void putSolutionSet(Str& s, const SignTable& t, Rel rel) {
  const char* row = t.cells[t.rowCount - 1];
  int cells = 2 * t.rootCount + 1;
  bool ok[2 * SignTable::kMaxRoots + 1];
  bool all = true, none = true;
  for (int i = 0; i < cells; i++) {
    char c = row[i];
    if (i % 2 == 0)
      ok[i] = c == (relWantsPlus(rel) ? '+' : '-');
    else
      ok[i] = c == '0' && !relStrict(rel);
    all = all && ok[i];
    none = none && !ok[i];
  }
  s.s("S = ");
  if (all) {
    s.s("ℝ");
    return;
  }
  if (none) {
    s.s("∅");
    return;
  }
  bool first = true;
  int i = 0;
  while (i < cells) {
    if (!ok[i]) {
      i++;
      continue;
    }
    int j = i;
    while (j + 1 < cells && ok[j + 1]) j++;
    if (!first) s.s(" ∪ ");
    first = false;
    if (i == j && i % 2 == 1) {
      s.s("{ ").s(t.roots[i / 2]).s(" }");
    } else {
      if (i == 0)
        s.s("]-∞");
      else if (i % 2 == 1)
        s.c('[').s(t.roots[i / 2]);
      else
        s.c(']').s(t.roots[i / 2 - 1]);
      s.s(" ; ");
      if (j == cells - 1)
        s.s("+∞[");
      else if (j % 2 == 1)
        s.s(t.roots[j / 2]).c(']');
      else
        s.s(t.roots[j / 2]).c('[');
    }
    i = j + 1;
  }
}

// ---------------------------------------------------------------- tableau de signes

static char signOf(double v) { return v > 0 ? '+' : '-'; }

static void putLabel(char* dst, const char* text, const char* fallback) {
  Str s;
  s.init(dst, SignTable::kTextSize);
  s.s(text);
  if (s.over) {
    s.init(dst, SignTable::kTextSize);
    s.s(fallback);
  }
}

// Remplit et émet un tableau de signes pour k · mono · Π facteurs^mult.
// Renvoie l'index du tableau ou -1.
static int signTable(const FState& fs, const char* productLabel) {
  Report* rep = report();
  if (rep->signTableCount >= Report::kMaxSignTables) return -1;
  int m = pmark();
  // Lignes : polynômes (le monôme x^k compte comme facteur « x »).
  const Poly* rows[SignTable::kMaxRows];
  int mults[SignTable::kMaxRows];
  int nr = 0;
  int monoDeg = expGet(fs.mono, kVar);
  if (monoDeg > 0) {
    Poly* x = palloc();
    pmono(*x, R(1), expOf(kVar, 1));
    rows[nr] = x;
    mults[nr++] = monoDeg;
  }
  for (int i = 0; i < fs.n && nr < SignTable::kMaxRows - 2; i++) {
    if (!fs.f[i].p) continue;
    rows[nr] = fs.f[i].p;
    mults[nr++] = fs.f[i].mult;
  }
  RootSet rs;
  rs.n = 0;
  for (int i = 0; i < nr && !failed(); i++) {
    Root fr[2];
    int k = factorRoots(*rows[i], fr);
    for (int j = 0; j < k; j++) rootAdd(rs, fr[j]);
  }
  if (failed()) {
    prelease(m);
    return -1;
  }
  int idx = rep->signTableCount;
  SignTable& t = rep->signTables[idx];
  t.ends[0][0] = t.ends[1][0] = 0;
  t.rootCount = rs.n;
  for (int i = 0; i < rs.n; i++) {
    Str s;
    s.init(t.roots[i], SignTable::kTextSize);
    putRoot(s, rs.r[i]);
  }
  int nroots = rs.n < 0 ? 0 : (rs.n > SignTable::kMaxRoots ? SignTable::kMaxRoots : rs.n);
  int cells = 2 * nroots + 1;
  double sample[2 * SignTable::kMaxRoots + 1];
  for (int c = 0; c < cells; c += 2) {
    int j = c / 2;
    if (rs.n == 0)
      sample[c] = 0;
    else if (j == 0)
      sample[c] = rs.r[0].v - 1;
    else if (j == rs.n)
      sample[c] = rs.r[rs.n - 1].v + 1;
    else
      sample[c] = 0.5 * (rs.r[j - 1].v + rs.r[j].v);
  }
  bool negConst = fs.k.n < 0;
  bool showFactors = negConst || nr > 1;
  t.rowCount = 0;
  char product[2 * SignTable::kMaxRoots + 2];
  for (int c = 0; c < cells; c++) product[c] = c % 2 == 0 ? (negConst ? '-' : '+') : '|';
  product[cells] = 0;
  if (negConst) {
    int r = t.rowCount++;
    Str s;
    s.init(t.labels[r], SignTable::kTextSize);
    putRat(s, fs.k);
    for (int c = 0; c < cells; c++) t.cells[r][c] = c % 2 == 0 ? '-' : '|';
    t.cells[r][cells] = 0;
  }
  for (int i = 0; i < nr; i++) {
    Root fr[2];
    int k = factorRoots(*rows[i], fr);
    char row[2 * SignTable::kMaxRoots + 2];
    for (int c = 0; c < cells; c++) {
      if (c % 2 == 0) {
        char sg = signOf(pevalD(*rows[i], kVar, sample[c]));
        if (mults[i] % 2 == 0) sg = '+';
        row[c] = sg;
        if (sg == '-') product[c] = product[c] == '+' ? '-' : '+';
      } else {
        bool zero = false;
        for (int j = 0; j < k; j++) zero = zero || rootEq(fr[j], rs.r[c / 2]);
        row[c] = zero ? '0' : '|';
        if (zero) product[c] = '0';
      }
    }
    row[cells] = 0;
    if (showFactors) {
      int r = t.rowCount++;
      char lab[64];
      Str s;
      s.init(lab, sizeof lab);
      if (mults[i] > 1) {
        putPolyP(s, *rows[i]);
        putSup(s, mults[i]);
      } else {
        putPoly(s, *rows[i]);
      }
      putLabel(t.labels[r], lab, "facteur");
      for (int c = 0; c <= cells; c++) t.cells[r][c] = row[c];
    }
  }
  int r = t.rowCount++;
  putLabel(t.labels[r], productLabel, "produit");
  for (int c = 0; c <= cells; c++) t.cells[r][c] = product[c];
  prelease(m);
  rep->signTableCount++;
  if (emit(Kind::SignTable, "")) rep->items[rep->count - 1].table = (uint8_t)idx;
  return idx;
}

// ---------------------------------------------------------------- résolution

static void putRelLine(Str& s, const Poly& p, Rel rel) {
  putPoly(s, p);
  putRel(s, rel);
  s.c('0');
}

static bool relTruth(int sign, Rel rel) {
  switch (rel) {
    case Rel::Eq: return sign == 0;
    case Rel::Lt: return sign < 0;
    case Rel::Gt: return sign > 0;
    case Rel::Le: return sign <= 0;
    case Rel::Ge: return sign >= 0;
    default: return false;
  }
}

static void solveConstant(Rat c, Rel rel) {
  bool t = relTruth(rsign(c), rel);
  Line l;
  putRat(l, c);
  putRel(l, rel);
  l.s(t ? "0 est toujours vrai : tout réel est solution" : "0 est impossible : aucune solution");
  emit(Kind::Note, l);
  emit(Kind::Result, t ? "S = ℝ" : "S = ∅");
}

static void solveLinear(const Poly& p, Rel rel) {
  char var = g_vars[kVar];
  Rat a = pcoef(p, expOf(kVar, 1)), b = pcoef(p, 0);
  Line l;
  putMono(l, a, expOf(kVar, 1));
  putRel(l, rel);
  putRat(l, rneg(b));
  emit(Kind::Step, l);
  Rat x0 = rdiv(rneg(b), a);
  Rel r2 = a.n < 0 ? flipRel(rel) : rel;
  if (!rone(a)) {
    Line n;
    n.s("On divise par ");
    putRat(n, a);
    if (rel != Rel::Eq)
      n.s(a.n < 0 ? " < 0 : le sens de l'inégalité change" : " > 0 : le sens de l'inégalité ne change pas");
    emit(Kind::Note, n);
  }
  Line r;
  r.c(var);
  putRel(r, r2);
  putRat(r, x0);
  emit(Kind::Step, r);
  Line s;
  s.s("S = ");
  char v[40];
  Str vs;
  vs.init(v, sizeof v);
  putRat(vs, x0);
  switch (r2) {
    case Rel::Eq: s.s("{ ").s(v).s(" }"); break;
    case Rel::Lt: s.s("]-∞ ; ").s(v).c('['); break;
    case Rel::Le: s.s("]-∞ ; ").s(v).c(']'); break;
    case Rel::Gt: s.c(']').s(v).s(" ; +∞["); break;
    case Rel::Ge: s.c('[').s(v).s(" ; +∞["); break;
    default: break;
  }
  emit(Kind::Result, s);
}

static void solveByTable(const FState& fs, Rel rel, const char* label) {
  int idx = signTable(fs, label);
  if (idx < 0) {
    if (!failed()) fail("Tableau de signes impossible");
    return;
  }
  Line s;
  putSolutionSet(s, report()->signTables[idx], rel);
  emit(Kind::Result, s);
}

static void solveQuadratic(const Poly& p, Rel rel) {
  Rat a, b, c;
  quadCoefs(p, kVar, a, b, c);
  Line l;
  l.s("a = ");
  putRat(l, a);
  l.s(" ; b = ");
  putRat(l, b);
  l.s(" ; c = ");
  putRat(l, c);
  emit(Kind::Step, l);
  Quad q;
  quadCompute(a, b, c, q);
  quadSteps(q, g_vars[kVar]);
  if (failed()) return;
  if (rel == Rel::Eq) {
    RootSet rs;
    rs.n = 0;
    for (int i = 0; i < q.count; i++) rootAdd(rs, q.r[i]);
    Line s;
    putSetOfRoots(s, rs);
    emit(Kind::Result, s);
    return;
  }
  const char* rule = q.count == 2   ? "Un trinôme est du signe de a à l'extérieur de ses racines"
                     : q.count == 1 ? "Un trinôme est du signe de a, et s'annule en sa racine"
                                    : "Δ < 0 : le trinôme est toujours du signe de a";
  emit(Kind::Note, rule);
  int m = pmark();
  Poly* w = palloc();
  pcopy(*w, p);
  fsInit(g_fs, w);
  char lab[64];
  Str ls;
  ls.init(lab, sizeof lab);
  putPoly(ls, p);
  solveByTable(g_fs, rel, lab);
  prelease(m);
}

// k · x^m · Π facteurs (degré ≤ 2).
static void solveProduct(const FState& fs, Rel rel, const char* label) {
  char var = g_vars[kVar];
  if (rel != Rel::Eq) {
    emit(Kind::Note, "On étudie le signe de chaque facteur");
    solveByTable(fs, rel, label);
    return;
  }
  emitOnce(Kind::Note, "Un produit est nul si et seulement si l'un de ses facteurs est nul", kOnceProduct);
  RootSet rs;
  rs.n = 0;
  if (expGet(fs.mono, kVar) > 0) {
    Line l;
    l.c(var).s(" = 0");
    emit(Kind::Step, l);
    rootAdd(rs, rootRat(R(0)));
  }
  for (int i = 0; i < fs.n && !failed(); i++) {
    const Poly& f = *fs.f[i].p;
    int d = pdegIn(f, kVar);
    if (d <= 0) continue;
    Line l;
    putPoly(l, f);
    l.s(" = 0");
    Root fr[2];
    if (d == 2) {
      Rat a, b, c;
      quadCoefs(f, kVar, a, b, c);
      Quad q;
      quadCompute(a, b, c, q);
      l.s(" : Δ = ");
      putRat(l, q.delta);
      if (q.count == 0) l.s(" < 0, pas de solution");
    }
    int k = factorRoots(f, fr);
    for (int j = 0; j < k; j++) {
      l.s(j == 0 ? " donc " : " ou ");
      l.c(var).s(" = ");
      putRoot(l, fr[j]);
      rootAdd(rs, fr[j]);
    }
    emit(Kind::Step, l);
  }
  if (failed()) return;
  Line s;
  putSetOfRoots(s, rs);
  emit(Kind::Result, s);
}

// Membre de gauche déjà écrit comme un produit et membre de droite nul.
static bool tryProduct(int side, Rel rel) {
  STerm terms[kMaxSumTerms];
  int m = pmark();
  Attempt at;
  at.begin();
  int nt = flattenSum(side, terms);
  TermInfo ti;
  bool ok = nt == 1 && analyzeTerm(terms[0].node, ti);
  if (at.end() || !ok) {
    prelease(m);
    return false;
  }
  int count = ti.nb + (ti.mono ? 1 : 0);
  bool product = count >= 2 || (ti.nb == 1 && ti.br[0].exp >= 2);
  if (!product || ti.nb > kMaxFactors || ti.coef.n == 0) {
    prelease(m);
    return false;
  }
  for (int i = 0; i < ti.nb; i++)
    if (pdeg(*ti.br[i].base) > 2) {
      prelease(m);
      return false;
    }
  FState& fs = g_fs;
  fs.k = rmul(ti.coef, R(terms[0].sign));
  fs.mono = ti.mono;
  fs.n = ti.nb;
  for (int i = 0; i < ti.nb; i++) {
    fs.f[i].p = ti.br[i].base;
    fs.f[i].mult = ti.br[i].exp;
    fs.f[i].done = true;
    fs.f[i].txt[0] = 0;
  }
  char lab[64];
  Str ls;
  ls.init(lab, sizeof lab);
  putNode(ls, side);
  solveProduct(fs, rel, lab);
  return true;
}

void toolSolve(const Expr& e) {
  if (e.rel == Rel::None) {
    fail("Il faut une équation (=) ou une inéquation (<, >, ≤, ≥)");
    return;
  }
  if (g_varCount > 1) {
    fail("Une seule inconnue attendue");
    return;
  }
  if (g_varCount == 0) setSingleVar('x');
  {
    Line l;
    l.s(e.rel == Rel::Eq ? "Équation : " : "Inéquation : ");
    putNode(l, e.lhs);
    putRel(l, e.rel);
    putNode(l, e.rhs);
    emit(Kind::Step, l);
  }
  int m = pmark();
  Poly* L = palloc();
  Poly* Rp = palloc();
  if (!toPoly(e.lhs, *L) || !toPoly(e.rhs, *Rp)) return;
  if (pisZero(*Rp) && tryProduct(e.lhs, e.rel)) return;
  if (pisZero(*L) && tryProduct(e.rhs, flipRel(e.rel))) return;
  if (failed()) return;
  Poly* P = palloc();
  pcopy(*P, *L);
  paddScaled(*P, *Rp, R(-1));
  if (!pisZero(*Rp)) {
    emit(Kind::Note, "On regroupe tout dans le membre de gauche");
    Line l;
    putNode(l, e.lhs);
    l.s(" - ");
    putNodeP(l, e.rhs);
    putRel(l, e.rel);
    l.c('0');
    emit(Kind::Step, l);
  }
  {
    Line l;
    putRelLine(l, *P, e.rel);
    const char* last = lastText();
    int ll = (int)strlen(last);
    if (ll < l.n || strcmp(last + ll - l.n, l.b) != 0) emit(Kind::Step, l);
  }
  int d = pdeg(*P);
  if (d <= 0) {
    solveConstant(pcoef(*P, 0), e.rel);
  } else if (d == 1) {
    solveLinear(*P, e.rel);
  } else if (d == 2) {
    solveQuadratic(*P, e.rel);
  } else {
    Poly* w = palloc();
    pcopy(*w, *P);
    FState& fs = g_fs;
    fsInit(fs, w);
    factorProcess(fs, nullptr, true);
    if (failed()) return;
    for (int i = 0; i < fs.n; i++)
      if (!fs.f[i].p || pdeg(*fs.f[i].p) > 2) {
        fail("Degré trop élevé : pas de factorisation simple trouvée");
        return;
      }
    emit(Kind::Note, "On factorise");
    Line l;
    putPoly(l, *P);
    l.s(" = ");
    char lab[64];
    Str ls;
    ls.init(lab, sizeof lab);
    putFState(ls, fs);
    l.s(lab);
    emit(Kind::Step, l);
    Line r;
    r.s(lab);
    putRel(r, e.rel);
    r.c('0');
    emit(Kind::Step, r);
    solveProduct(fs, e.rel, lab);
  }
  prelease(m);
}

// ---------------------------------------------------------------- second degré

static void putLead(Str& s, Rat a) {
  if (rone(a)) return;
  if (a.n == -1 && a.d == 1) {
    s.c('-');
    return;
  }
  if (a.d != 1) {
    s.c('(');
    putRat(s, a);
    s.c(')');
    return;
  }
  putRat(s, a);
}

void toolQuadratic(int root) {
  if (g_varCount == 0) {
    fail("Il faut une lettre, par exemple x");
    return;
  }
  if (g_varCount > 1) {
    fail("Une seule lettre attendue");
    return;
  }
  char var = g_vars[0];
  Poly* P = palloc();
  if (!toPoly(root, *P)) return;
  if (pdeg(*P) != 2) {
    fail("Ce n'est pas un trinôme du second degré");
    return;
  }
  char fx[8];
  Str fs;
  fs.init(fx, sizeof fx);
  fs.s("f(").c(var).s(") = ");
  Rat a, b, c;
  quadCoefs(*P, kVar, a, b, c);

  emit(Kind::Title, "Forme développée");
  {
    Line l;
    l.s(fx);
    putNode(l, root);
    emit(Kind::Step, l);
    Line d;
    d.s(fx);
    putPoly(d, *P);
    emit(Kind::Step, d);
    Line k;
    k.s("a = ");
    putRat(k, a);
    k.s(" ; b = ");
    putRat(k, b);
    k.s(" ; c = ");
    putRat(k, c);
    emit(Kind::Step, k);
  }

  emit(Kind::Title, "Discriminant et racines");
  Quad q;
  quadCompute(a, b, c, q);
  quadSteps(q, var);
  if (failed()) return;

  emit(Kind::Title, "Forme factorisée");
  if (q.count == 0) {
    emit(Kind::Note, "Δ < 0 : pas de forme factorisée dans ℝ");
  } else {
    Line l;
    l.s(fx);
    l.s(q.count == 2 ? "a(x - x₁)(x - x₂) = " : "a(x - x₀)² = ");
    putLead(l, a);
    for (int i = 0; i < q.count; i++)  // racine nulle : facteur « x » en tête
      if (q.r[i].a.n == 0 && q.r[i].b.n == 0) l.c(var);
    for (int i = 0; i < q.count; i++) {
      if (q.r[i].a.n == 0 && q.r[i].b.n == 0) continue;
      l.c('(');
      putFactorOfRoot(l, var, q.r[i]);
      l.c(')');
    }
    if (q.count == 1) l.s("²");
    emit(Kind::Step, l);
  }

  emit(Kind::Title, "Forme canonique");
  Rat twoA = rmul(R(2), a);
  Rat alpha = rdiv(rneg(b), twoA);
  Rat beta = pevalR(*P, kVar, alpha);
  if (failed()) return;
  {
    Line l;
    l.s("α = -b/(2a) = ");
    putRatP(l, rneg(b));
    l.c('/');
    putRatP(l, twoA);
    l.s(" = ");
    putRat(l, alpha);
    emit(Kind::Step, l);
    Line m;
    m.s("β = f(α) = f(");
    putRat(m, alpha);
    m.s(") = ");
    putSubst(m, *P, kVar, alpha);
    m.s(" = ");
    putRat(m, beta);
    emit(Kind::Step, m);
    Line r;
    r.s(fx);
    r.s("a(x - α)² + β = ");
    putLead(r, a);
    if (alpha.n == 0) {
      r.c(var).s("²");
    } else {
      r.c('(').c(var).s(alpha.n > 0 ? " - " : " + ");
      putRat(r, rabs(alpha));
      r.s(")²");
    }
    if (beta.n) {
      r.s(beta.n > 0 ? " + " : " - ");
      putRat(r, rabs(beta));
    }
    emit(Kind::Result, r);
  }

  emit(Kind::Title, "Sommet et variations");
  {
    Line l;
    l.s("Sommet : S(");
    putRat(l, alpha);
    l.s(" ; ");
    putRat(l, beta);
    l.c(')');
    emit(Kind::Step, l);
    Line n;
    n.s(a.n > 0 ? "a > 0 : parabole tournée vers le haut, minimum " : "a < 0 : parabole tournée vers le bas, maximum ");
    putRat(n, beta);
    n.s(" atteint en ").c(var).s(" = ");
    putRat(n, alpha);
    emit(Kind::Note, n);
    Report* rep = report();
    VariationTable& vt = rep->varTable;
    Str s;
    s.init(vt.label, VariationTable::kText);
    s.s("f(").c(var).c(')');
    vt.count = 3;
    for (int i = 0; i < 3; i++) {
      vt.x[i][0] = vt.y[i][0] = vt.y2[i][0] = 0;
      vt.forbidden[i] = false;
      vt.dir[i] = 0;
    }
    s.init(vt.x[0], VariationTable::kText);
    s.s("-∞");
    s.init(vt.x[2], VariationTable::kText);
    s.s("+∞");
    s.init(vt.x[1], VariationTable::kText);
    putRat(s, alpha);
    s.init(vt.y[1], VariationTable::kText);
    putRat(s, beta);
    vt.dir[0] = (int8_t)(a.n > 0 ? -1 : 1);
    vt.dir[1] = (int8_t)(a.n > 0 ? 1 : -1);
    rep->hasVarTable = true;
    emit(Kind::VarTable, "");
  }

  emit(Kind::Title, "Signe");
  emit(Kind::Note, q.count == 2   ? "f est du signe de a à l'extérieur des racines"
                   : q.count == 1 ? "f est du signe de a et s'annule en x₀"
                                  : "f est toujours du signe de a");
  FState& st = g_fs;
  fsInit(st, P);
  char lab[12];
  Str ls;
  ls.init(lab, sizeof lab);
  ls.s("f(").c(var).c(')');
  signTable(st, lab);
}

}  // namespace lw::math
