// Phase 3 : matrices (somme, produit, puissances, déterminant, inverse,
// système AX = B par le pivot de Gauss, état stable d'une chaîne de Markov).
#include "math/p3_common.h"

#include <string.h>

namespace lw::math::p3 {
namespace {

MatrixWork& W() { return g_work.m; }
int s_top = 0, s_depth = 0;
bool s_hasB = false;
constexpr int kA = 0, kB = 1;
const char kVars[] = "xyzt";

Mat& M(int k) { return W().pool[k]; }
char* N(int k) { return W().names[k]; }

int mnew() {
  if (s_top >= MatrixWork::kPool) {
    fail("Calcul trop long");
    return -1;
  }
  Mat& m = M(s_top);
  m.r = m.c = 0;
  for (auto& row : m.a)
    for (Rat& v : row) v = R(0);
  N(s_top)[0] = 0;
  return s_top++;
}

void setName(int k, const char* a, const char* b = "", const char* c = "") {
  char* n = N(k);
  int la = (int)strlen(a), lb = (int)strlen(b), lc = (int)strlen(c);
  if (la + lb + lc >= 15) {
    memcpy(n, "M", 2);
    return;
  }
  memcpy(n, a, (size_t)la);
  memcpy(n + la, b, (size_t)lb);
  memcpy(n + la + lb, c, (size_t)lc + 1);
}

bool isScalar(const Mat& m) { return m.r == 0; }

// ---------------------------------------------------------------- saisie
// [1,2;3,4], 1,2;3,4 ou [[1,2],[3,4]]. false si le champ est vide.
bool parseMatrix(const char* text, Mat& m, const char* name) {
  Cur c = {text ? text : "", 0};
  m.r = m.c = 0;
  if (c.end()) return false;
  bool outer = c.eat('[');
  bool nested = outer && c.peek() == '[';
  for (;;) {
    if (m.r >= kMatMax) {
      fail("Matrices 4 × 4 au plus");
      return true;
    }
    if (nested && !c.eat('[')) {
      fail("Ligne attendue : [1,2],[3,4]");
      return true;
    }
    int n = 0;
    for (;;) {
      Rat v;
      if (n >= kMatMax) {
        fail("Matrices 4 × 4 au plus");
        return true;
      }
      if (!parseRat(c, v)) return true;
      m.a[m.r][n++] = v;
      if (!c.eat(',')) break;
    }
    if (m.r == 0)
      m.c = n;
    else if (n != m.c) {
      Line l;
      l.s("Matrice ").s(name).s(" : toutes les lignes doivent avoir ").i(m.c).s(" coefficients");
      static char msg[96];
      int k = 0;
      for (; l.b[k] && k < 95; k++) msg[k] = l.b[k];
      msg[k] = 0;
      fail(msg);
      return true;
    }
    m.r++;
    if (nested) {
      if (!c.eat(']')) {
        fail("Crochet fermant ] manquant");
        return true;
      }
      if (c.eat(',') || c.eat(';')) continue;
      if (!c.eat(']')) {
        fail("Crochet fermant ] manquant");
        return true;
      }
      break;
    }
    if (c.eat(';')) continue;
    if (outer && !c.eat(']')) {
      fail(c.end() ? "Crochet fermant ] manquant" : "Séparer les coefficients par , et les lignes par ;");
      return true;
    }
    break;
  }
  if (!c.end() && !failed()) fail("Séparer les coefficients par , et les lignes par ;");
  return true;
}

// ---------------------------------------------------------------- écriture
// Lignes « ( 1  2 ) » alignées ; `bar` : colonne précédée d'un trait (système).
void emitMat(Kind kind, const char* prefix, const Mat& m, int bar = -1) {
  // Résultat sur plusieurs lignes : un cadre par ligne serait mal aligné.
  if (kind == Kind::Result && m.r > 1) {
    emit(Kind::Title, "Résultat");
    kind = Kind::Step;
  }
  char txt[kMatMax][kMatMax][24];
  int w[kMatMax] = {};
  for (int i = 0; i < m.r; i++)
    for (int j = 0; j < m.c; j++) {
      Str s;
      s.init(txt[i][j], 24);
      putRat(s, m.a[i][j]);
      int l = textWidth(txt[i][j]);
      if (l > w[j]) w[j] = l;
    }
  int pw = textWidth(prefix);
  for (int i = 0; i < m.r; i++) {
    Line l;
    if (i == 0)
      l.s(prefix);
    else
      for (int k = 0; k < pw; k++) l.s(kNbsp);
    l.c('(');
    for (int j = 0; j < m.c; j++) {
      if (j == bar) l.s(kNbsp).c('|');
      l.s(kNbsp);
      if (j) l.s(kNbsp);
      for (int k = textWidth(txt[i][j]); k < w[j]; k++) l.s(kNbsp);
      l.s(txt[i][j]);
    }
    l.s(kNbsp).c(')');
    emit(kind, l);
  }
}

void emitValue(Kind kind, int k) {
  Mat& m = M(k);
  Line p;
  p.s(N(k)).s(" = ");
  if (isScalar(m)) {
    putRat(p, m.a[0][0]);
    emit(kind, p);
  } else {
    emitMat(kind, p.b, m);
  }
}

// « L2 ← L2 - 3L1 », « L3 ← L3 + (1/2)L1 ».
void putRowOp(Str& s, int i, int k, Rat f) {
  s.c('L').i(i + 1).s(" ← L").i(i + 1).s(f.n > 0 ? " - " : " + ");
  Rat a = rabs(f);
  if (!rone(a)) {
    if (a.d != 1) s.c('(');
    putRat(s, a);
    if (a.d != 1) s.c(')');
  }
  s.c('L').i(k + 1);
}

void putScaleOp(Str& s, int i, Rat f) {
  s.c('L').i(i + 1).s(" ← ");
  if (f.n == 1 && f.d != 1) {
    s.c('L').i(i + 1).c('/').i(f.d);
    return;
  }
  if (f.n == -1 && f.d == 1) {
    s.s("-L").i(i + 1);
    return;
  }
  putRatP(s, f);
  s.c('L').i(i + 1);
}

// ---------------------------------------------------------------- calculs
Rat det2(const Mat& m) { return rsub(rmul(m.a[0][0], m.a[1][1]), rmul(m.a[0][1], m.a[1][0])); }

Rat det3(const Mat& m, int r0, int r1, int r2, int c0, int c1, int c2) {
  auto a = [&](int i, int j) { return m.a[i == 0 ? r0 : (i == 1 ? r1 : r2)][j == 0 ? c0 : (j == 1 ? c1 : c2)]; };
  Rat p = radd(radd(rmul(rmul(a(0, 0), a(1, 1)), a(2, 2)), rmul(rmul(a(0, 1), a(1, 2)), a(2, 0))),
               rmul(rmul(a(0, 2), a(1, 0)), a(2, 1)));
  Rat q = radd(radd(rmul(rmul(a(0, 2), a(1, 1)), a(2, 0)), rmul(rmul(a(0, 0), a(1, 2)), a(2, 1))),
               rmul(rmul(a(0, 1), a(1, 0)), a(2, 2)));
  return rsub(p, q);
}

void putProd(Str& s, Rat a, Rat b, Rat c) {
  putRatP(s, a);
  s.s("×");
  putRatP(s, b);
  s.s("×");
  putRatP(s, c);
}

// Signe et valeur absolue d'un terme dans une somme.
void putSigned(Str& s, Rat v, bool first, bool minus) {
  bool neg = (v.n < 0) != minus;
  if (first)
    s.s(neg ? "-" : "");
  else
    s.s(neg ? " - " : " + ");
  putRat(s, rabs(v));
}

Rat determinant(const Mat& m, const char* name, bool show) {
  Line h;
  h.s("det(").s(name).s(") = ");
  if (m.r == 1) return m.a[0][0];
  if (m.r == 2) {
    Rat d = det2(m);
    if (show) {
      h.s("ad - bc = ");
      putRatP(h, m.a[0][0]);
      h.s("×");
      putRatP(h, m.a[1][1]);
      h.s(" - ");
      putRatP(h, m.a[0][1]);
      h.s("×");
      putRatP(h, m.a[1][0]);
      emit(Kind::Step, h);
    }
    return d;
  }
  if (m.r == 3) {
    if (show) {
      emit(Kind::Note, "Règle de Sarrus :");
      static const int8_t kPlus[3][3][2] = {{{0, 0}, {1, 1}, {2, 2}}, {{0, 1}, {1, 2}, {2, 0}}, {{0, 2}, {1, 0}, {2, 1}}};
      static const int8_t kMinus[3][3][2] = {{{0, 2}, {1, 1}, {2, 0}}, {{0, 0}, {1, 2}, {2, 1}}, {{0, 1}, {1, 0}, {2, 2}}};
      Line v;
      v.s("= ");
      for (int t = 0; t < 6; t++) {
        const int8_t(*e)[2] = t < 3 ? kPlus[t] : kMinus[t - 3];
        if (t) h.s(t < 3 ? " + " : " - ");
        putProd(h, m.a[e[0][0]][e[0][1]], m.a[e[1][0]][e[1][1]], m.a[e[2][0]][e[2][1]]);
        Rat p = rmul(rmul(m.a[e[0][0]][e[0][1]], m.a[e[1][0]][e[1][1]]), m.a[e[2][0]][e[2][1]]);
        putSigned(v, p, t == 0, t >= 3);
      }
      emit(Kind::Step, h);
      emit(Kind::Step, v);
    }
    return det3(m, 0, 1, 2, 0, 1, 2);
  }
  // 4 × 4 : développement suivant la 1re ligne.
  Rat d = R(0);
  Line v;
  v.s("= ");
  if (show) emit(Kind::Note, "Développement suivant la 1re ligne (mineurs 3 × 3) :");
  for (int j = 0; j < 4 && !failed(); j++) {
    int c[3], k = 0;
    for (int x = 0; x < 4; x++)
      if (x != j) c[k++] = x;
    Rat minor = det3(m, 1, 2, 3, c[0], c[1], c[2]);
    Rat term = rmul(m.a[0][j], minor);
    d = (j & 1) ? rsub(d, term) : radd(d, term);
    if (show) {
      if (j) h.s(j & 1 ? " - " : " + ");
      putRatP(h, m.a[0][j]);
      h.s("×");
      putRatP(h, minor);
      putSigned(v, term, j == 0, j & 1);
    }
  }
  if (show) {
    emit(Kind::Step, h);
    emit(Kind::Step, v);
  }
  return d;
}

void mmul(const Mat& a, const Mat& b, Mat& r, bool show) {
  if (a.c != b.r) {
    static char msg[80];
    Line l;
    l.s("Produit impossible : ").i(a.c).s(" colonne(s) à gauche, ").i(b.r).s(" ligne(s) à droite");
    int k = 0;
    for (; l.b[k] && k < 79; k++) msg[k] = l.b[k];
    msg[k] = 0;
    fail(msg);
    return;
  }
  Mat t;
  t.r = a.r;
  t.c = b.c;
  bool lines = show && a.r * b.c <= 9;
  if (show && !lines) emit(Kind::Note, "Coefficient (i, j) : ligne i de gauche × colonne j de droite");
  for (int i = 0; i < a.r; i++)
    for (int j = 0; j < b.c; j++) {
      Rat s = R(0);
      Line l;
      l.c('c').i(i + 1).i(j + 1).s(" = ");
      for (int k = 0; k < a.c; k++) {
        s = radd(s, rmul(a.a[i][k], b.a[k][j]));
        if (k) l.s(" + ");
        putRatP(l, a.a[i][k]);
        l.s("×");
        putRatP(l, b.a[k][j]);
      }
      t.a[i][j] = s;
      if (lines) {
        l.s(" = ");
        putRat(l, s);
        emit(Kind::Step, l);
      }
    }
  r = t;
}

void identity(Mat& m, int n) {
  m.r = m.c = n;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) m.a[i][j] = R(i == j ? 1 : 0);
}

// Réduction de Gauss d'une matrice n × cols. jordan : pivots ramenés à 1 et
// zéros au-dessus. Renvoie le nombre de pivots ; piv[k] = colonne du pivot k.
int reduce(Mat& m, int n, int cols, int pivCols, bool jordan, bool show, int bar) {
  int row = 0;
  for (int col = 0; col < pivCols && row < n && !failed(); col++) {
    int p = -1;
    for (int i = row; i < n; i++)
      if (m.a[i][col].n) {
        p = i;
        break;
      }
    if (p < 0) continue;
    Packer pk;
    pk.begin(Kind::Step);
    if (p != row) {
      for (int j = 0; j < cols; j++) {
        Rat t = m.a[p][j];
        m.a[p][j] = m.a[row][j];
        m.a[row][j] = t;
      }
      Line l;
      l.s("échange de L").i(row + 1).s(" et L").i(p + 1);
      pk.add(l.b);
    }
    if (jordan && !rone(m.a[row][col])) {
      Rat f = rdiv(R(1), m.a[row][col]);
      for (int j = 0; j < cols; j++) m.a[row][j] = rmul(m.a[row][j], f);
      Line l;
      putScaleOp(l, row, f);
      pk.add(l.b);
    }
    for (int i = jordan ? 0 : row + 1; i < n; i++) {
      if (i == row || m.a[i][col].n == 0) continue;
      Rat f = rdiv(m.a[i][col], m.a[row][col]);
      for (int j = 0; j < cols; j++) m.a[i][j] = rsub(m.a[i][j], rmul(f, m.a[row][j]));
      Line l;
      putRowOp(l, i, row, f);
      pk.add(l.b);
    }
    if (show && pk.count) {
      Line t;
      t.s("Pivot ").i(row + 1).s(" (colonne ").i(col + 1).s(") :");
      emit(Kind::Note, t);
      pk.flush();
      if (n <= 3) {
        Mat v = m;
        v.r = n;
        v.c = cols;
        emitMat(Kind::Step, "", v, bar);
      }
    }
    row++;
  }
  return row;
}

bool inverse(const Mat& a, const char* name, Mat& out, bool show, bool showDet = true) {
  if (a.r != a.c) {
    fail("Seule une matrice carrée peut être inversible");
    return false;
  }
  int n = a.r;
  Rat d = determinant(a, name, show && showDet);
  if (failed()) return false;
  if (show) {
    Line l;
    l.s("det(").s(name).s(") = ");
    putRat(l, d);
    l.s(d.n ? " ≠ 0 : la matrice est inversible" : "");
    emit(Kind::Step, l);
  }
  if (d.n == 0) {
    static char msg[64];
    Line l;
    l.s("Matrice non inversible : det(").s(name).s(") = 0");
    int k = 0;
    for (; l.b[k] && k < 63; k++) msg[k] = l.b[k];
    msg[k] = 0;
    fail(msg);
    return false;
  }
  if (n == 1) {
    out.r = out.c = 1;
    out.a[0][0] = rdiv(R(1), a.a[0][0]);
    return !failed();
  }
  if (n == 2) {
    Mat adj;
    adj.r = adj.c = 2;
    adj.a[0][0] = a.a[1][1];
    adj.a[0][1] = rneg(a.a[0][1]);
    adj.a[1][0] = rneg(a.a[1][0]);
    adj.a[1][1] = a.a[0][0];
    if (show) {
      Line p;
      p.s(name).s("^(-1) = 1/");
      putRatP(p, d);
      p.s(" × ");
      emit(Kind::Note, "Formule : (a b ; c d)^(-1) = 1/(ad - bc) × (d -b ; -c a)");
      emitMat(Kind::Step, p.b, adj);
    }
    out = adj;
    Rat f = rdiv(R(1), d);
    for (int i = 0; i < 2; i++)
      for (int j = 0; j < 2; j++) out.a[i][j] = rmul(out.a[i][j], f);
    return !failed();
  }
  // Gauss-Jordan sur (A | I).
  if (show) emit(Kind::Note, "Pivot de Gauss sur (A | I) jusqu'à obtenir (I | A^(-1)) :");
  // (A | I) a 2n colonnes : A et I sont réduites en parallèle.
  Mat id;
  identity(id, n);
  Mat m = a;
  for (int col = 0, row = 0; col < n && !failed(); col++, row++) {
    int p = row;
    while (p < n && m.a[p][col].n == 0) p++;
    if (p == n) return false;
    Packer pk;
    pk.begin(Kind::Step);
    if (p != row) {
      for (int j = 0; j < n; j++) {
        Rat t = m.a[p][j];
        m.a[p][j] = m.a[row][j];
        m.a[row][j] = t;
        t = id.a[p][j];
        id.a[p][j] = id.a[row][j];
        id.a[row][j] = t;
      }
      Line l;
      l.s("échange de L").i(row + 1).s(" et L").i(p + 1);
      pk.add(l.b);
    }
    if (!rone(m.a[row][col])) {
      Rat f = rdiv(R(1), m.a[row][col]);
      for (int j = 0; j < n; j++) {
        m.a[row][j] = rmul(m.a[row][j], f);
        id.a[row][j] = rmul(id.a[row][j], f);
      }
      Line l;
      putScaleOp(l, row, f);
      pk.add(l.b);
    }
    for (int i = 0; i < n; i++) {
      if (i == row || m.a[i][col].n == 0) continue;
      Rat f = m.a[i][col];
      for (int j = 0; j < n; j++) {
        m.a[i][j] = rsub(m.a[i][j], rmul(f, m.a[row][j]));
        id.a[i][j] = rsub(id.a[i][j], rmul(f, id.a[row][j]));
      }
      Line l;
      putRowOp(l, i, row, f);
      pk.add(l.b);
    }
    if (show) pk.flush();
  }
  out = id;
  return !failed();
}

// Équation d'une ligne : « 2x + 3y - z = 5 ».
void putEquation(Str& s, const Mat& m, int i, int n, int from) {
  bool first = true;
  for (int j = from; j < n; j++) {
    Rat v = m.a[i][j];
    if (v.n == 0) continue;
    bool neg = v.n < 0;
    s.s(first ? (neg ? "-" : "") : (neg ? " - " : " + "));
    Rat a = rabs(v);
    if (!rone(a)) {
      if (a.d != 1) s.c('(');
      putRat(s, a);
      if (a.d != 1) s.c(')');
    }
    s.c(kVars[j]);
    first = false;
  }
  if (first) s.c('0');
  s.s(" = ");
  putRat(s, m.a[i][n]);
}

void solveSystem(const Mat& a, const Mat& b) {
  if (a.r != a.c) {
    fail("AX = B : A doit être carrée");
    return;
  }
  if (b.c != 1 || b.r != a.r) {
    fail("AX = B : B doit être une colonne de même hauteur que A");
    return;
  }
  int n = a.r;
  emit(Kind::Title, "Système AX = B (pivot de Gauss)");
  Mat m;
  m.r = n;
  m.c = n + 1;
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) m.a[i][j] = a.a[i][j];
    m.a[i][n] = b.a[i][0];
  }
  for (int i = 0; i < n; i++) {
    Line l;
    putEquation(l, m, i, n, 0);
    emit(Kind::Step, l);
  }
  emit(Kind::Note, "Matrice augmentée (A | B) :");
  emitMat(Kind::Step, "", m, n);
  int rank = reduce(m, n, n + 1, n, false, true, n);
  if (failed()) return;
  if (rank < n) {
    bool incompatible = false;
    for (int i = rank; i < n; i++)
      if (m.a[i][n].n) incompatible = true;
    emit(Kind::Note, "det(A) = 0 : pas de solution unique");
    emit(Kind::Result, incompatible ? "Aucune solution (système incompatible)" : "Infinité de solutions");
    return;
  }
  emit(Kind::Note, "Système triangulaire : on remonte depuis la dernière ligne.");
  Rat x[kMatMax];
  for (int i = n - 1; i >= 0 && !failed(); i--) {
    Rat s = m.a[i][n];
    for (int j = i + 1; j < n; j++) s = rsub(s, rmul(m.a[i][j], x[j]));
    x[i] = rdiv(s, m.a[i][i]);
    Line l;
    putEquation(l, m, i, n, i);
    l.s(" donc ").c(kVars[i]).s(" = ");
    putRat(l, x[i]);
    emit(Kind::Step, l);
  }
  if (failed()) return;
  Line r;
  for (int i = 0; i < n; i++) {
    if (i) r.s(", ");
    r.c(kVars[i]).s(" = ");
    putRat(r, x[i]);
  }
  emit(Kind::Result, r);
}

bool stochastic(const Mat& a) {
  if (a.r != a.c || a.r < 2) return false;
  for (int i = 0; i < a.r; i++) {
    Rat s = R(0);
    for (int j = 0; j < a.c; j++) {
      if (a.a[i][j].n < 0) return false;
      s = radd(s, a.a[i][j]);
    }
    if (!rone(s)) return false;
  }
  return !failed();
}

bool markov(const Mat& a, Rat* out) {
  if (!stochastic(a)) {
    fail("État stable : matrice stochastique (lignes de somme 1, coefficients ≥ 0)");
    return false;
  }
  int n = a.r;
  emit(Kind::Title, "État stable (chaîne de Markov)");
  emit(Kind::Step, "On cherche π = πA avec la somme des coefficients de π égale à 1");
  Rat pi[kMatMax];
  if (n == 2) {
    Rat p = a.a[0][1], q = a.a[1][0];
    Line l;
    l.s("π = (x  y) : x = ");
    putVal(l, a.a[0][0]);
    l.s("x + ");
    putVal(l, q);
    l.s("y donc ");
    putVal(l, p);
    l.s("x = ");
    putVal(l, q);
    l.s("y");
    emit(Kind::Step, l);
    Rat s = radd(p, q);
    if (s.n == 0) {
      emit(Kind::Result, "A = I : tout état est stable");
      return false;
    }
    pi[0] = rdiv(q, s);
    pi[1] = rdiv(p, s);
    Line t;
    t.s("Avec x + y = 1 : x = ");
    putVal(t, q);
    t.s("/(");
    putVal(t, p);
    t.s(" + ");
    putVal(t, q);
    t.s(")");
    emit(Kind::Step, t);
  } else {
    // (Aᵀ - I)πᵀ = 0, dernière équation remplacée par la somme = 1.
    Mat m;
    m.r = n;
    m.c = n + 1;
    for (int i = 0; i < n; i++) {
      for (int j = 0; j < n; j++) m.a[i][j] = rsub(a.a[j][i], R(i == j ? 1 : 0));
      m.a[i][n] = R(0);
    }
    for (int j = 0; j <= n; j++) m.a[n - 1][j] = R(1);
    emit(Kind::Step, "Système : π(A - I) = 0 et x + y + … = 1");
    int rank = reduce(m, n, n + 1, n, true, false, n);
    if (failed()) return false;
    if (rank < n) {
      emit(Kind::Result, "Pas d'état stable unique");
      return false;
    }
    for (int i = 0; i < n; i++) pi[i] = m.a[i][n];
  }
  Line r;
  r.s("π = (");
  for (int i = 0; i < n; i++) {
    r.s(kNbsp);
    if (i) r.s(kNbsp);
    putVal(r, pi[i]);
  }
  r.s(kNbsp).c(')');
  emit(Kind::Result, r);
  emit(Kind::Note, "Vérification : πA = π");
  if (out && !failed()) {
    for (int i = 0; i < n; i++) out[i] = pi[i];
  }
  return !failed();
}

// ---------------------------------------------------------------- calcul saisi
bool expr(Cur& c, int dst);

bool needParen(const char* name) {
  for (const char* p = name; *p; p++)
    if (*p == '+' || *p == '-') return true;
  return false;
}

bool copyIn(int dst, int src) {
  M(dst) = M(src);
  setName(dst, N(src));
  return true;
}

bool atom(Cur& c, int dst) {
  if (failed() || dst < 0) return false;
  char ch = c.peek();
  if (ch == '(') {
    c.i++;
    if (++s_depth > 6) {
      fail("Trop de parenthèses imbriquées");
      return false;
    }
    bool ok = expr(c, dst);
    s_depth--;
    if (!ok) return false;
    if (!c.eat(')')) {
      fail("Parenthèse fermante manquante");
      return false;
    }
    if (needParen(N(dst))) {
      char t[16];
      memcpy(t, N(dst), 16);
      setName(dst, "(", t, ")");
    }
    return true;
  }
  if (c.word("det")) {
    int t = mnew();
    if (t < 0) return false;
    if (!atom(c, t)) return false;
    if (isScalar(M(t))) {
      fail("det : matrice carrée attendue");
      return false;
    }
    if (M(t).r != M(t).c) {
      fail("det : la matrice doit être carrée");
      return false;
    }
    Rat d = determinant(M(t), N(t), true);
    Mat& r = M(dst);
    r.r = r.c = 0;
    r.a[0][0] = d;
    setName(dst, "det(", N(t), ")");
    s_top = t;
    return !failed();
  }
  Rat v;
  if (isDigit(ch) || ch == '.') {
    if (!readNumber(c, v)) return false;
    Mat& r = M(dst);
    r.r = r.c = 0;
    r.a[0][0] = v;
    Line l;
    putRat(l, v);
    setName(dst, l.b);
    return !failed();
  }
  if (ch == 'A' || ch == 'a') {
    c.i++;
    return copyIn(dst, kA);
  }
  if (ch == 'B' || ch == 'b') {
    c.i++;
    if (!s_hasB) {
      fail("La matrice B est vide");
      return false;
    }
    return copyIn(dst, kB);
  }
  if (ch == 'I' || ch == 'i') {
    c.i++;
    if (M(kA).r != M(kA).c) {
      fail("I : taille prise sur A, qui doit être carrée");
      return false;
    }
    identity(M(dst), M(kA).r);
    setName(dst, "I");
    return true;
  }
  fail(ch == 0 ? "Calcul incomplet" : "Calcul : utiliser A, B, I, det, + - × ^");
  return false;
}

bool power(Cur& c, int dst) {
  if (!atom(c, dst)) return false;
  if (!c.eat('^')) return true;
  int64_t e;
  if (!readExponent(c, e)) return false;
  Mat& m = M(dst);
  char base[16];
  memcpy(base, N(dst), 16);
  if (isScalar(m)) {
    if (e > 64 || e < -64) {
      fail(kErrBig);
      return false;
    }
    m.a[0][0] = e < 0 ? rdiv(R(1), rpow(m.a[0][0], (int)-e)) : rpow(m.a[0][0], (int)e);
    return !failed();
  }
  if (m.r != m.c) {
    fail("Puissance : la matrice doit être carrée");
    return false;
  }
  if (e > 200 || e < -200) {
    fail(kErrBig);
    return false;
  }
  Line nm;
  nm.s(base);
  if (e == 2 || e == 3)
    putSup(nm, (int)e);
  else
    nm.s("^(").i(e).c(')');
  if (e < 0) {
    emit(Kind::Title, "Inverse");
    Mat inv;
    if (!inverse(m, base, inv, true)) return false;
    m = inv;
    Line in;
    in.s(base).s("^(-1)");
    setName(dst, in.b);
    if (e == -1) return true;
    emitValue(Kind::Step, dst);
    e = -e;
  }
  if (e == 0) {
    identity(m, m.r);
    setName(dst, nm.b);
    return true;
  }
  Mat b = m, p = m;
  bool show = e <= 6;
  for (int k = 2; k <= e && !failed(); k++) {
    if (show) {
      Line h;
      h.s(base);
      putSup(h, k);
      h.s(" = ").s(base);
      if (k > 2) putSup(h, k - 1);
      h.s(" × ").s(base);
      emit(Kind::Note, h);
    }
    mmul(p, b, p, show && k == 2);
    if (show && k < e) {
      Line h;
      h.s(base);
      putSup(h, k);
      h.s(" = ");
      emitMat(Kind::Step, h.b, p);
    }
  }
  m = p;
  setName(dst, nm.b);
  return !failed();
}

bool product(Cur& c, int dst) {
  if (!power(c, dst)) return false;
  for (;;) {
    char ch = c.peek();
    bool implicit = ch == '(' || isLetter(ch) || isDigit(ch);
    if (ch != '*' && ch != '/' && !implicit) return true;
    if (ch == '*' || ch == '/') c.i++;
    int t = mnew();
    if (t < 0) return false;
    if (!power(c, t)) return false;
    Mat& a = M(dst);
    Mat& b = M(t);
    char na[16], nb[16];
    memcpy(na, N(dst), 16);
    memcpy(nb, N(t), 16);
    if (ch == '/') {
      if (!isScalar(b)) {
        fail("Division par une matrice : utiliser ^-1");
        return false;
      }
      if (isScalar(a)) {
        a.a[0][0] = rdiv(a.a[0][0], b.a[0][0]);
      } else {
        for (int i = 0; i < a.r; i++)
          for (int j = 0; j < a.c; j++) a.a[i][j] = rdiv(a.a[i][j], b.a[0][0]);
      }
      setName(dst, na, "/", nb);
    } else if (isScalar(a) || isScalar(b)) {
      Rat k = isScalar(a) ? a.a[0][0] : b.a[0][0];
      Mat r = isScalar(a) ? b : a;
      if (isScalar(r)) {
        r.a[0][0] = rmul(r.a[0][0], k);
      } else {
        for (int i = 0; i < r.r; i++)
          for (int j = 0; j < r.c; j++) r.a[i][j] = rmul(r.a[i][j], k);
      }
      a = r;
      if (isScalar(M(t)) && !isScalar(a))
        setName(dst, nb, na);
      else
        setName(dst, na, nb);
    } else {
      Line h;
      h.s(na).s(nb).s(" : ligne × colonne");
      emit(Kind::Note, h);
      mmul(a, b, a, true);
      setName(dst, na, nb);
    }
    s_top = t;
    if (failed()) return false;
  }
}

bool expr(Cur& c, int dst) {
  bool neg = false;
  if (c.eat('-'))
    neg = true;
  else
    c.eat('+');
  if (!product(c, dst)) return false;
  if (neg) {
    Mat& a = M(dst);
    int r = isScalar(a) ? 1 : a.r, cc = isScalar(a) ? 1 : a.c;
    for (int i = 0; i < r; i++)
      for (int j = 0; j < cc; j++) a.a[i][j] = rneg(a.a[i][j]);
    char t[16];
    memcpy(t, N(dst), 16);
    setName(dst, "-", t);
  }
  for (;;) {
    char ch = c.peek();
    if (ch != '+' && ch != '-') return !failed();
    c.i++;
    int t = mnew();
    if (t < 0) return false;
    if (!product(c, t)) return false;
    Mat& a = M(dst);
    Mat& b = M(t);
    if (isScalar(a) != isScalar(b) || (!isScalar(a) && (a.r != b.r || a.c != b.c))) {
      fail("Somme impossible : matrices de tailles différentes");
      return false;
    }
    int r = isScalar(a) ? 1 : a.r, cc = isScalar(a) ? 1 : a.c;
    for (int i = 0; i < r; i++)
      for (int j = 0; j < cc; j++) a.a[i][j] = ch == '+' ? radd(a.a[i][j], b.a[i][j]) : rsub(a.a[i][j], b.a[i][j]);
    char na[16], nb[16];
    memcpy(na, N(dst), 16);
    memcpy(nb, N(t), 16);
    setName(dst, na, ch == '+' ? " + " : " - ", nb);
    s_top = t;
    if (failed()) return false;
  }
}

void studyA() {
  Mat& a = M(kA);
  if (a.r != a.c) {
    fail("A n'est pas carrée : indiquer un calcul (ex. AB)");
    return;
  }
  emit(Kind::Title, "Déterminant");
  Rat d = determinant(a, "A", true);
  if (failed()) return;
  Line r;
  r.s("det(A) = ");
  putRat(r, d);
  emit(Kind::Result, r);
  emit(Kind::Title, "Inverse");
  if (d.n == 0) {
    emit(Kind::Note, "det(A) = 0 : A n'est pas inversible.");
  } else {
    Mat inv;
    if (!inverse(a, "A", inv, true, false)) return;
    emitMat(Kind::Result, "A^(-1) = ", inv);
    emit(Kind::Note, "Vérification : A × A^(-1) = I");
  }
  if (stochastic(a)) markov(a, nullptr);
}

}  // namespace

bool markovValues(const Mat& a, Rat* out) { return markov(a, out); }

void toolMatrix(const char* fa, const char* fb, const char* op) {
  s_top = 0;
  s_depth = 0;
  int ka = mnew(), kb = mnew();
  (void)ka;
  (void)kb;
  if (!parseMatrix(fa, M(kA), "A")) {
    fail("Saisir la matrice A, ex. [1,2;3,4]");
    return;
  }
  if (failed()) return;
  setName(kA, "A");
  s_hasB = parseMatrix(fb, M(kB), "B");
  if (failed()) return;
  setName(kB, "B");
  emitMat(Kind::Step, "A = ", M(kA));
  if (s_hasB) emitMat(Kind::Step, "B = ", M(kB));
  Cur c = {op ? op : "", 0};
  if (c.end()) {
    if (!s_hasB) {
      studyA();
      return;
    }
    Mat& a = M(kA);
    Mat& b = M(kB);
    if (a.r == a.c && b.c == 1 && b.r == a.r) {
      solveSystem(a, b);
    } else if (a.c == b.r) {
      emit(Kind::Title, "Produit AB");
      Mat p;
      mmul(a, b, p, true);
      if (failed()) return;
      emitMat(Kind::Result, "AB = ", p);
    } else if (a.r == b.r && a.c == b.c) {
      op = "A+B";
      c = {op, 0};
    } else {
      fail("Tailles incompatibles : indiquer un calcul");
      return;
    }
    if (c.end()) return;
  }
  if (c.word("stable") || c.word("markov")) {
    if (!c.end()) {
      fail("Calcul non reconnu");
      return;
    }
    markov(M(kA), nullptr);
    return;
  }
  // Système : « X », « AX=B ».
  {
    Cur t = c;
    bool sys = false;
    if (t.eat('x') || t.eat('X'))
      sys = t.end();
    else if (t.word("AX=B") || t.word("ax=b"))
      sys = t.end();
    if (sys) {
      if (!s_hasB) {
        fail("AX = B : saisir la colonne B");
        return;
      }
      solveSystem(M(kA), M(kB));
      return;
    }
  }
  if (c.word("det") && c.end()) {
    Mat& a = M(kA);
    if (a.r != a.c) {
      fail("det : la matrice doit être carrée");
      return;
    }
    emit(Kind::Title, "Déterminant");
    Rat d = determinant(a, "A", true);
    if (failed()) return;
    Line r;
    r.s("det(A) = ");
    putRat(r, d);
    emit(Kind::Result, r);
    return;
  }
  c.i = 0;
  emit(Kind::Title, "Calcul");
  int dst = mnew();
  if (dst < 0 || !expr(c, dst)) return;
  if (!c.end()) {
    fail("Calcul : utiliser A, B, I, det, + - × ^");
    return;
  }
  Mat& r = M(dst);
  Line h;
  h.s(N(dst)).s(" = ");
  if (isScalar(r)) {
    putRat(h, r.a[0][0]);
    emit(Kind::Result, h);
  } else {
    emitMat(Kind::Result, h.b, r);
  }
}

}  // namespace lw::math::p3
