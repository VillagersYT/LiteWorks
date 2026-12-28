// Phase 5 : systèmes linéaires avec lettres (pivot de Gauss pas à pas),
// transposée, rang, valeurs propres 2×2.
#include <string.h>

#include "math/p3_common.h"
#include "math/p5_common.h"

namespace lw::math::p5 {

namespace {

constexpr int kSys = 4;

struct Sys {
  int m, n;  // équations, inconnues
  Rat a[kSys][kSys + 1];
  LinVars vars;
};

void putRow(Str& s, const Sys& S, int i) {
  LinX x;
  x.c = R(0);
  bool any = false;
  for (int j = 0; j < kLinVars; j++) x.k[j] = j < S.n ? S.a[i][j] : R(0);
  for (int j = 0; j < S.n; j++) any = any || S.a[i][j].n;
  if (any)
    putLinX(s, x, S.vars, false);
  else
    s.c('0');
  s.s(" = ");
  putRat(s, S.a[i][S.n]);
}

void emitSys(const Sys& S, const char* title) {
  if (title) emit(Kind::Note, title);
  for (int i = 0; i < S.m; i++) {
    Line l;
    l.c('L').i(i + 1).s(" : ");
    putRow(l, S, i);
    emit(Kind::Step, l);
  }
}

// « L2 ← L2 - 3L1 », « L3 ← L3 + (1/2)L1 ».
void opLine(int target, Rat f, int src) {
  Line l;
  l.c('L').i(target + 1).s(" ← L").i(target + 1);
  if (f.n < 0) {
    l.s(" + ");
    f = rneg(f);
  } else {
    l.s(" - ");
  }
  if (!rone(f)) {
    if (f.d != 1) {
      l.c('(');
      putRat(l, f);
      l.c(')');
    } else {
      putRat(l, f);
    }
  }
  l.c('L').i(src + 1);
  emit(Kind::Step, l);
}

}  // namespace

void toolSystem(const Args& eqs, const Args* vars) {
  static Sys S;
  S.vars.n = 0;
  if (eqs.n < 1 || eqs.n > kSys) {
    fail("Système : 1 à 4 équations");
    return;
  }
  if (vars) {
    for (int i = 0; i < vars->n; i++) {
      if (vars->len[i] != 1 || vars->p[i][0] < 'a' || vars->p[i][0] > 'z') {
        fail("Inconnues : lettres séparées par des virgules, ex. [x,y]");
        return;
      }
      if (S.vars.index(vars->p[i][0], false) >= 0) {
        fail("Inconnue répétée");
        return;
      }
      S.vars.index(vars->p[i][0], true);
    }
  } else {
    // Lettres par ordre alphabétique.
    bool seen[26] = {};
    for (int i = 0; i < eqs.n; i++)
      for (int k = 0; k < eqs.len[i]; k++) {
        char c = eqs.p[i][k];
        if (c >= 'a' && c <= 'z') seen[c - 'a'] = true;
      }
    for (int c = 0; c < 26; c++)
      if (seen[c] && S.vars.index((char)('a' + c), true) < 0) return;
  }
  int fixedVars = S.vars.n;
  S.m = eqs.n;
  for (int i = 0; i < eqs.n; i++) {
    const char* p = eqs.p[i];
    int len = eqs.len[i], eq = -1;
    for (int k = 0; k < len; k++)
      if (p[k] == '=') {
        if (eq >= 0) {
          fail("Une équation : un seul signe =");
          return;
        }
        eq = k;
      }
    if (eq < 0) {
      fail("Chaque élément doit être une équation (avec =)");
      return;
    }
    LinX L, Rr;
    if (!parseLin(p, eq, L, S.vars) || !parseLin(p + eq + 1, len - eq - 1, Rr, S.vars)) return;
    if (vars && S.vars.n > fixedVars) {
      fail("Lettre absente de la liste des inconnues");
      return;
    }
    for (int j = 0; j < kLinVars; j++) S.a[i][j] = rsub(L.k[j], Rr.k[j]);
    S.a[i][kSys] = rsub(Rr.c, L.c);
  }
  S.n = S.vars.n;
  if (S.n == 0) {
    fail("Aucune inconnue dans le système");
    return;
  }
  if (S.n > 3) {
    fail("Systèmes de 3 inconnues au plus");
    return;
  }
  for (int i = 0; i < S.m; i++) S.a[i][S.n] = S.a[i][kSys];
  if (failed()) return;
  emit(Kind::Title, "Système linéaire");
  emitSys(S, S.n == 2 && S.m == 2 ? "Méthode par combinaison (pivot de Gauss)" : "Pivot de Gauss");
  // Élimination (forme échelonnée réduite), étapes affichées.
  int pivCol[kSys];
  int row = 0;
  for (int c = 0; c < S.n && row < S.m && !failed(); c++) {
    int p = row;
    while (p < S.m && S.a[p][c].n == 0) p++;
    if (p == S.m) continue;
    if (p != row) {
      for (int j = 0; j <= S.n; j++) {
        Rat t = S.a[row][j];
        S.a[row][j] = S.a[p][j];
        S.a[p][j] = t;
      }
      Line l;
      l.s("L").i(row + 1).s(" et L").i(p + 1).s(" échangées");
      emit(Kind::Step, l);
    }
    bool did = false;
    for (int i = row + 1; i < S.m; i++) {
      if (S.a[i][c].n == 0) continue;
      Rat f = rdiv(S.a[i][c], S.a[row][c]);
      opLine(i, f, row);
      for (int j = 0; j <= S.n; j++) S.a[i][j] = rsub(S.a[i][j], rmul(f, S.a[row][j]));
      did = true;
    }
    if (did) emitSys(S, nullptr);
    pivCol[row] = c;
    row++;
  }
  if (failed()) return;
  int rank = row;
  for (int i = rank; i < S.m; i++)
    if (S.a[i][S.n].n) {
      Line l;
      l.c('L').i(i + 1).s(" : 0 = ");
      putRat(l, S.a[i][S.n]);
      l.s(" impossible");
      emit(Kind::Step, l);
      emit(Kind::Result, "Aucune solution (système incompatible)");
      setAnswer("[]");
      return;
    }
  // Remontée.
  emit(Kind::Note, "Remontée : on résout de la dernière équation à la première");
  for (int i = rank - 1; i >= 0 && !failed(); i--) {
    int c = pivCol[i];
    Rat piv = S.a[i][c];
    for (int j = 0; j <= S.n; j++) S.a[i][j] = rdiv(S.a[i][j], piv);
    for (int k = 0; k < i; k++) {
      Rat f = S.a[k][c];
      if (f.n == 0) continue;
      for (int j = 0; j <= S.n; j++) S.a[k][j] = rsub(S.a[k][j], rmul(f, S.a[i][j]));
    }
    Line l;
    l.c('L').i(i + 1).s(" donne ");
    putRow(l, S, i);
    emit(Kind::Step, l);
  }
  if (failed()) return;
  Line r;
  Str& an = answerStr();
  if (rank == S.n) {
    an.c('[');
    for (int j = 0; j < S.n; j++) {
      int i = 0;
      while (pivCol[i] != j) i++;
      if (j) {
        r.s(", ");
        an.c(',');
      }
      r.c(S.vars.v[j]).s(" = ");
      putRat(r, S.a[i][S.n]);
      putRatIn(an, S.a[i][S.n]);
    }
    an.c(']');
    emit(Kind::Result, r);
    return;
  }
  // Infinité : inconnues principales en fonction des autres.
  emit(Kind::Result, "Infinité de solutions");
  for (int i = 0; i < rank; i++) {
    Line l;
    int c = pivCol[i];
    l.c(S.vars.v[c]).s(" = ");
    LinX x;
    x.c = S.a[i][S.n];
    bool first = true;
    for (int j = 0; j < kLinVars; j++) x.k[j] = (j < S.n && j != c) ? rneg(S.a[i][j]) : R(0);
    for (int j = 0; j < S.n; j++) first = first && x.k[j].n == 0;
    if (first) {
      putRat(l, x.c);
    } else {
      putLinX(l, x, S.vars, x.c.n != 0);
    }
    emit(Kind::Result, l);
  }
  emit(Kind::Note, "Les autres inconnues sont quelconques");
}

// ---------------------------------------------------------------- matrices

static void resultMat(const char* name, const RMat& m) {
  Line l;
  l.s(name).s(" = ");
  Str& an = answerStr();
  an.init(an.b, an.cap);
  putMatIn(an, m);
  // Ligne courte (saisie réutilisable) : « [1,3;2,4] ».
  for (int i = 0; i < m.r; i++) {
    if (i) l.s(" ; ");
    else l.c('[');
    for (int j = 0; j < m.c; j++) {
      if (j) l.s(", ");
      putRat(l, m.a[i][j]);
    }
  }
  l.c(']');
  emit(Kind::Result, l);
}

void toolTranspose(const char* text) {
  RMat a, t;
  if (!parseMat(text, a, "A")) return;
  t.r = a.c;
  t.c = a.r;
  for (int i = 0; i < a.r; i++)
    for (int j = 0; j < a.c; j++) t.a[j][i] = a.a[i][j];
  emit(Kind::Title, "Transposée");
  emitMatRows(Kind::Step, "A = ", a);
  emit(Kind::Note, "Les lignes de A deviennent les colonnes de la transposée");
  emitMatRows(Kind::Step, "transposée = ", t);
  resultMat("transpose(A)", t);
}

void toolRank(const char* text) {
  RMat a;
  if (!parseMat(text, a, "A")) return;
  emit(Kind::Title, "Rang (pivot de Gauss)");
  emitMatRows(Kind::Step, "A = ", a);
  int row = 0;
  for (int c = 0; c < a.c && row < a.r && !failed(); c++) {
    int p = row;
    while (p < a.r && a.a[p][c].n == 0) p++;
    if (p == a.r) continue;
    if (p != row) {
      for (int j = 0; j < a.c; j++) {
        Rat t = a.a[row][j];
        a.a[row][j] = a.a[p][j];
        a.a[p][j] = t;
      }
      Line l;
      l.s("L").i(row + 1).s(" et L").i(p + 1).s(" échangées");
      emit(Kind::Step, l);
    }
    bool did = false;
    for (int i = row + 1; i < a.r; i++) {
      if (a.a[i][c].n == 0) continue;
      Rat f = rdiv(a.a[i][c], a.a[row][c]);
      opLine(i, f, row);
      for (int j = 0; j < a.c; j++) a.a[i][j] = rsub(a.a[i][j], rmul(f, a.a[row][j]));
      did = true;
    }
    if (did) emitMatRows(Kind::Step, "", a);
    row++;
  }
  if (failed()) return;
  emit(Kind::Note, "Rang = nombre de lignes non nulles de la forme échelonnée");
  Line l;
  l.s("rang(A) = ").i(row);
  emit(Kind::Result, l);
  Str& an = answerStr();
  an.init(an.b, an.cap);
  an.i(row);
}

void toolEigen(const char* text) {
  RMat a;
  if (!parseMat(text, a, "A")) return;
  if (a.r != 2 || a.c != 2) {
    fail("Valeurs propres : matrices 2×2 seulement");
    return;
  }
  Rat tr = radd(a.a[0][0], a.a[1][1]);
  Rat det = rsub(rmul(a.a[0][0], a.a[1][1]), rmul(a.a[0][1], a.a[1][0]));
  if (failed()) return;
  emit(Kind::Title, "Valeurs propres");
  emit(Kind::Note, "λ est valeur propre si det(A - λI) = 0 (polynôme caractéristique)");
  {
    Line l;
    l.s("det(A - λI) = (");
    putRat(l, a.a[0][0]);
    l.s(" - λ)(");
    putRat(l, a.a[1][1]);
    l.s(" - λ) - ");
    putRatP(l, a.a[0][1]);
    l.s("×");
    putRatP(l, a.a[1][0]);
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.s("= λ²");
    if (tr.n) {
      l.s(tr.n > 0 ? " - " : " + ");
      Rat t = rabs(tr);
      if (!rone(t)) putRat(l, t);
      l.s("λ");
    }
    if (det.n) {
      l.s(det.n > 0 ? " + " : " - ");
      putRat(l, rabs(det));
    }
    emit(Kind::Step, l);
    emit(Kind::Note, "λ² - tr(A)λ + det(A) : tr(A) = a + d, det(A) = ad - bc");
  }
  Quad q;
  quadCompute(R(1), rneg(tr), det, q);
  if (failed()) return;
  {
    Line l;
    l.s("Δ = ");
    putRat(l, rmul(tr, tr));
    l.s(" - 4 × ");
    putRatP(l, det);
    l.s(" = ");
    putRat(l, q.delta);
    emit(Kind::Step, l);
  }
  Str& an = answerStr();
  an.init(an.b, an.cap);
  if (q.count == 0) {
    emit(Kind::Result, "Δ < 0 : aucune valeur propre réelle");
    return;
  }
  Line l;
  l.s(q.count == 1 ? "Valeur propre double : λ = " : "Valeurs propres : λ₁ = ");
  putRoot(l, q.r[0]);
  if (q.count == 2) {
    l.s(" ; λ₂ = ");
    putRoot(l, q.r[1]);
  }
  emit(Kind::Result, l);
  // Réponse : [λ1,λ2] (rationnelles seulement, sinon texte converti).
  bool rat = q.r[0].d == 1 && (q.count == 1 || q.r[1].d == 1);
  if (rat) {
    if (q.count == 2) an.c('[');
    putRatIn(an, q.r[0].a);
    if (q.count == 2) {
      an.c(',');
      putRatIn(an, q.r[1].a);
      an.c(']');
    }
  }
  // Vecteurs propres (racines rationnelles) : (A - λI)X = 0.
  if (!rat) return;
  for (int k = 0; k < q.count; k++) {
    Rat lam = q.r[k].a;
    Rat b = a.a[0][1], aa = rsub(a.a[0][0], lam);
    Rat c = a.a[1][0], dd = rsub(a.a[1][1], lam);
    Rat vx, vy;
    if (b.n || aa.n) {
      vx = b;
      vy = rneg(aa);
    } else {
      vx = dd;
      vy = rneg(c);
    }
    if (vx.n == 0 && vy.n == 0) {
      vx = R(1);
      vy = R(0);
    }
    // entiers
    int64_t L = lcm64(vx.d, vy.d);
    vx = rmul(vx, R(L));
    vy = rmul(vy, R(L));
    int64_t g = gcd64(vx.n, vy.n);
    if (g > 1) {
      vx = rdiv(vx, R(g));
      vy = rdiv(vy, R(g));
    }
    if (vx.n < 0 || (vx.n == 0 && vy.n < 0)) {
      vx = rneg(vx);
      vy = rneg(vy);
    }
    Line v;
    v.s("λ = ");
    putRat(v, lam);
    v.s(" : vecteur propre (");
    putRat(v, vx);
    v.s(" ; ");
    putRat(v, vy);
    v.c(')');
    emit(Kind::Step, v);
  }
}

}  // namespace lw::math::p5
