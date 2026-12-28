// Phase 5 : fractions rationnelles — décomposition en éléments simples
// (facteurs du 1er degré simples ou doubles, un facteur du 2nd degré),
// primitives (ln|ax + b|, arctan), intégrale ; inéquations avec quotients
// (tableau de signes avec valeurs interdites).
#include <string.h>

#include "math/p4_common.h"
#include "math/p5_common.h"

namespace lw::math::p5 {

static Rat coef0(const RPoly& p, int k) { return k >= 0 && k <= p.deg ? p.c[k] : R(0); }

namespace {

constexpr int kMaxEl = 6;  // éléments simples (= degré du dénominateur)

struct Elem {
  int root;  // index de la racine (facteur du 1er degré) ; -1 : facteur du 2nd degré
  int pow;   // puissance du facteur
  RPoly num;
};

struct Decomp {
  Rat K;          // D = K × Π (qx - p)^m × Qd
  int nr;
  Rat roots[kMaxEl];
  int mult[kMaxEl];
  RPoly quad;     // facteur sans racine rationnelle (degré 0 ou 2), entier primitif
  RPoly Q;        // partie entière
  int ne;
  Elem el[kMaxEl];
};

void elemPoly(const Decomp& d, const Elem& e, RPoly& out) {
  if (e.root < 0) {
    out = d.quad;
    return;
  }
  RPoly lin;
  linFactor(lin, d.roots[e.root]);
  rpConst(out, R(1));
  for (int i = 0; i < e.pow; i++) rpMul(out, out, lin);
}

// Facteur « (2x - 1)² », « x », « (x² + 1) » ; input : format tampon.
void putElemDen(Str& s, const Decomp& d, const Elem& e, bool input) {
  if (e.root < 0) {
    s.c('(');
    if (input)
      rpPutIn(s, d.quad, 'x');
    else
      rpPut(s, d.quad, 'x');
    s.c(')');
    return;
  }
  Rat r = d.roots[e.root];
  if (input) {
    s.c('(');
    if (r.d != 1) s.i(r.d);
    s.c('x');
    if (r.n) s.c(r.n > 0 ? '-' : '+').i(r.n > 0 ? r.n : -r.n);
    s.c(')');
    if (e.pow > 1) s.c('^').i(e.pow);
    return;
  }
  putLinFactor(s, r, 'x', e.pow > 1 || r.n != 0 || r.d != 1);
  if (e.pow > 1) putSup(s, e.pow);
}

// Terme « + 1/(2(x - 1)) » ; first : sans signe +.
void putElem(Str& s, const Decomp& d, const Elem& e, bool first, bool input) {
  RPoly n = e.num;
  int64_t L = 1;
  for (int k = 0; k <= n.deg; k++) L = lcm64(L, n.c[k].d);
  rpScale(n, R(L));
  bool neg = rpTerms(n) == 1 && n.c[n.deg].n < 0;
  if (neg) rpScale(n, R(-1));
  if (input) {
    if (neg) s.c('-');
    else if (!first) s.c('+');
  } else {
    if (neg) s.s(first ? "-" : " - ");
    else if (!first) s.s(" + ");
  }
  if (input) {
    bool par = rpTerms(n) >= 2;
    if (par) s.c('(');
    rpPutIn(s, n, 'x');
    if (par) s.c(')');
  } else {
    rpPutP(s, n, 'x');
  }
  s.c('/');
  bool group = L != 1;
  if (group) {
    s.c('(').i(L);
    if (input) s.c('*');
  }
  putElemDen(s, d, e, input);
  if (group) s.c(')');
}

// Gauss sur un système carré n×n (n ≤ kMaxEl) ; false si singulier.
bool gauss(Rat m[kMaxEl][kMaxEl + 1], int n) {
  for (int c = 0; c < n; c++) {
    int p = c;
    while (p < n && m[p][c].n == 0) p++;
    if (p == n) return false;
    for (int j = 0; j <= n; j++) {
      Rat t = m[c][j];
      m[c][j] = m[p][j];
      m[p][j] = t;
    }
    Rat piv = m[c][c];
    for (int j = 0; j <= n; j++) m[c][j] = rdiv(m[c][j], piv);
    for (int i = 0; i < n; i++) {
      if (i == c || m[i][c].n == 0) continue;
      Rat f = m[i][c];
      for (int j = 0; j <= n; j++) m[i][j] = rsub(m[i][j], rmul(f, m[c][j]));
    }
    if (failed()) return false;
  }
  return true;
}

bool parseFrac(const char* f, RFrac& fr, int& node) {
  SExpr e;
  if (!sParseField("f(x)", f, e, 0)) return false;
  node = e.root;
  Attempt at;
  at.begin();
  bool ok = symToFrac(e.root, fr);
  if (at.end() || !ok) {
    if (!failed()) fail("Fraction rationnelle attendue : quotient de polynômes en x");
    return false;
  }
  return true;
}

// Décomposition ; false (et erreur) si non traitée.
bool decompose(const RFrac& fr, Decomp& d, bool steps) {
  RPoly N = fr.n, D = fr.d, Rm;
  if (N.deg >= D.deg) {
    rpDivMod(N, D, d.Q, Rm);
    if (steps) {
      Line l;
      l.s("Division euclidienne : ");
      rpPutP(l, N, 'x');
      l.s(" = ");
      rpPutP(l, D, 'x');
      rpPutP(l, d.Q, 'x');
      if (Rm.deg >= 0) {
        l.s(" + ");
        rpPutP(l, Rm, 'x');
      }
      emit(Kind::Step, l);
    }
  } else {
    rpZero(d.Q);
    Rm = N;
  }
  if (D.deg > kMaxEl) {
    fail("Dénominateur de degré 6 au plus");
    return false;
  }
  RPoly rest;
  d.nr = rpRationalRoots(D, d.roots, d.mult, kMaxEl, rest);
  if (failed()) return false;
  if (rest.deg != 0 && rest.deg != 2) {
    fail("Dénominateur non traité : facteurs du 1er degré et un facteur du 2nd degré seulement");
    return false;
  }
  // rest entier primitif, dominant > 0 ; K = constante.
  {
    int64_t l = 1;
    for (int k = 0; k <= rest.deg; k++) l = lcm64(l, rest.c[k].d);
    Rat sc = R(l);
    int64_t g = 0;
    for (int k = 0; k <= rest.deg; k++) g = gcd64(g, rmul(rest.c[k], sc).n);
    if (g == 0) g = 1;
    sc = rdiv(sc, R(g));
    if (rest.c[rest.deg].n < 0) sc = rneg(sc);
    rpScale(rest, sc);
    // D = Π (qx - p)^m × rest × K
    RPoly prod = rest;
    for (int i = 0; i < d.nr; i++) {
      RPoly lin;
      linFactor(lin, d.roots[i]);
      for (int j = 0; j < d.mult[i]; j++) rpMul(prod, prod, lin);
    }
    d.K = rdiv(D.c[D.deg], prod.c[prod.deg]);
    if (rest.deg == 0) rpConst(rest, R(1));
    d.quad = rest;
  }
  for (int i = 0; i < d.nr; i++)
    if (d.mult[i] > 3) {
      fail("Facteur répété plus de 3 fois : non traité");
      return false;
    }
  // Éléments.
  d.ne = 0;
  for (int i = 0; i < d.nr; i++)
    for (int j = 1; j <= d.mult[i]; j++) d.el[d.ne++] = {i, j, {}};
  if (d.quad.deg == 2) d.el[d.ne++] = {-1, 1, {}};
  int nfac = d.nr + (d.quad.deg == 2 ? 1 : 0);
  bool trivial = nfac == 1 && rone(d.K) && (d.nr == 0 || d.mult[0] == 1);
  if (steps && !trivial) {
    Line l;
    l.s("Dénominateur : ");
    rpPut(l, D, 'x');
    l.s(" = ");
    if (!rone(d.K)) {
      if (d.K.n == -1 && d.K.d == 1)
        l.c('-');
      else {
        putRatP(l, d.K);
      }
    }
    int nf = 0;
    for (int i = 0; i < d.nr; i++) {
      putLinFactor(l, d.roots[i], 'x', true);
      if (d.mult[i] > 1) putSup(l, d.mult[i]);
      nf++;
    }
    if (d.quad.deg == 2) {
      rpPutP(l, d.quad, 'x');
      nf++;
    }
    emit(Kind::Step, l);
  }
  if (steps) {
    if (d.quad.deg == 2) {
      Rat a = d.quad.c[2], b = d.quad.c[1], c = d.quad.c[0];
      Rat delta = rsub(rmul(b, b), rmul(R(4), rmul(a, c)));
      Line q;
      rpPut(q, d.quad, 'x');
      q.s(" : Δ = ");
      putRat(q, delta);
      q.s(delta.n < 0 ? " < 0, pas de racine réelle" : " > 0, racines irrationnelles (facteur gardé)");
      emit(Kind::Note, q);
    }
  }
  // Inconnues : une par élément du 1er degré, deux pour le 2nd degré.
  int n = D.deg;
  Rat m[kMaxEl][kMaxEl + 1];
  for (int i = 0; i < n; i++)
    for (int j = 0; j <= n; j++) m[i][j] = R(0);
  int col = 0;
  for (int k = 0; k < d.ne; k++) {
    RPoly E, B, r;
    elemPoly(d, d.el[k], E);
    rpDivMod(D, E, B, r);
    int copies = d.el[k].root < 0 ? 2 : 1;
    for (int c = 0; c < copies; c++) {
      RPoly Bx = B;
      if (c == 1) {
        RPoly x;
        rpX(x);
        rpMul(Bx, B, x);
      }
      for (int p = 0; p <= Bx.deg && p < n; p++) m[p][col] = Bx.c[p];
      col++;
    }
  }
  for (int p = 0; p < n; p++) m[p][n] = coef0(Rm, p);
  if (failed()) return false;
  if (!gauss(m, n)) {
    if (!failed()) fail("Décomposition impossible");
    return false;
  }
  col = 0;
  for (int k = 0; k < d.ne; k++) {
    if (d.el[k].root < 0) {
      d.el[k].num.deg = 1;
      d.el[k].num.c[0] = m[col][n];
      d.el[k].num.c[1] = m[col + 1][n];
      col += 2;
    } else {
      d.el[k].num.deg = 0;
      d.el[k].num.c[0] = m[col][n];
      col++;
    }
    rpNorm(d.el[k].num);
  }
  return !failed();
}


// Lettres des inconnues : A, B, C…
void putForm(Str& s, const Decomp& d) {
  char letter = 'A';
  if (d.Q.deg >= 0) {
    rpPut(s, d.Q, 'x');
    s.s(" + ");
  }
  for (int k = 0; k < d.ne; k++) {
    if (k) s.s(" + ");
    if (d.el[k].root < 0) {
      s.c('(').c(letter).s("x + ").c((char)(letter + 1)).c(')');
      letter = (char)(letter + 2);
    } else {
      s.c(letter++);
    }
    s.c('/');
    putElemDen(s, d, d.el[k], false);
  }
}

}  // namespace


// ---------------------------------------------------------------- primitives

namespace {

// ln, arctan, rationnels : F(x) = Σ termes (texte) ; valeur en un point.
struct PrimTerm {
  uint8_t kind;  // 0 : c·ln|E|, 1 : c/(E)^k (polynôme entier qx-p), 2 : c·arctan((x+h)/k), 3 : c·ln(Q)
  Rat c;
  int el;      // élément
  int pow;     // kind 1
  Rat h, k;    // kind 2
};

double lnD(double v) { return dln(v < 0 ? -v : v); }

}  // namespace

void toolPartfrac(const char* f, bool primitive, const char* ba, const char* bb) {
  RFrac fr;
  int node;
  if (!parseFrac(f, fr, node)) return;
  bool bounds = ba && bb && (ba[0] || bb[0]);
  Rat A = R(0), B = R(0);
  if (bounds) {
    Args t;
    t.n = 2;
    t.p[0] = ba;
    t.len[0] = (int)strlen(ba);
    t.p[1] = bb;
    t.len[1] = (int)strlen(bb);
    if (!ba[0] || !bb[0]) {
      fail("Intégrale : saisir les deux bornes a et b (ou aucune)");
      return;
    }
    if (!argRat(t, 0, A, "a") || !argRat(t, 1, B, "b")) return;
  }
  emitExpr(Kind::Step, "f(x) = ", node);
  if (fr.d.deg == 0) {
    if (!primitive) {
      Line l;
      l.s("f(x) = ");
      RPoly n = fr.n;
      rpScale(n, rdiv(R(1), fr.d.c[0]));
      rpPut(l, n, 'x');
      emit(Kind::Note, "f est un polynôme : pas de décomposition");
      emit(Kind::Result, l);
      Str& an = answerStr();
      rpPutIn(an, n, 'x');
      return;
    }
  }
  {
    Line l;
    l.s("f(x) = ");
    rpPutP(l, fr.n, 'x');
    l.c('/');
    rpPutP(l, fr.d, 'x');
    emit(Kind::Step, l);
  }
  static Decomp d;
  if (!decompose(fr, d, true)) return;
  {
    Line l;
    l.s("Forme cherchée : f(x) = ");
    putForm(l, d);
    emit(Kind::Step, l);
  }
  // Racines simples : méthode « on multiplie et on remplace ».
  char letter = 'A';
  bool ident = false;
  for (int k = 0; k < d.ne; k++) {
    const Elem& e = d.el[k];
    if (e.root >= 0 && d.mult[e.root] == 1) {
      Line l;
      l.c(letter).s(" : on multiplie par ");
      putLinFactor(l, d.roots[e.root], 'x', true);
      l.s(" puis x = ");
      putRat(l, d.roots[e.root]);
      l.s(" : ").c(letter).s(" = ");
      putRat(l, e.num.c[0]);
      if (e.num.deg < 0) l.s("0");
      emit(Kind::Step, l);
    } else {
      ident = true;
    }
    letter = (char)(letter + (e.root < 0 ? 2 : 1));
  }
  if (ident) {
    Line l;
    l.s("Identification des coefficients : ");
    letter = 'A';
    bool firstId = true;
    for (int k = 0; k < d.ne; k++) {
      const Elem& e = d.el[k];
      if (e.root >= 0 && d.mult[e.root] == 1) {
        letter++;
        continue;
      }
      if (!firstId) l.s(", ");
      firstId = false;
      if (e.root < 0) {
        l.c(letter).s(" = ");
        putRat(l, coef0(e.num, 1));
        l.s(", ").c((char)(letter + 1)).s(" = ");
        putRat(l, coef0(e.num, 0));
        letter = (char)(letter + 2);
      } else {
        l.c(letter++).s(" = ");
        putRat(l, coef0(e.num, 0));
      }
    }
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.s("f(x) = ");
    bool first = true;
    if (d.Q.deg >= 0) {
      rpPut(l, d.Q, 'x');
      first = false;
    }
    Str& an = answerStr();
    if (d.Q.deg >= 0) rpPutIn(an, d.Q, 'x');
    for (int k = 0; k < d.ne; k++) {
      if (d.el[k].num.deg < 0) continue;
      putElem(l, d, d.el[k], first, false);
      putElem(an, d, d.el[k], first, true);
      first = false;
    }
    if (first) {
      l.c('0');
      an.c('0');
    }
    emit(primitive ? Kind::Step : Kind::Result, l);
  }
  if (!primitive || failed()) return;

  // ------------------------------------------------ primitive
  answerStr().init(answerStr().b, answerStr().cap);
  emit(Kind::Title, "Primitive");
  PrimTerm pt[kMaxEl * 2];
  int np = 0;
  bool noteLn = false, notePow = false;
  for (int k = 0; k < d.ne && !failed(); k++) {
    const Elem& e = d.el[k];
    if (e.num.deg < 0) continue;
    if (e.root >= 0) {
      Rat q = R(d.roots[e.root].d);
      Rat c = e.num.c[0];
      if (e.pow == 1) {
        pt[np++] = {0, rdiv(c, q), k, 1, R(0), R(0)};
        if (!noteLn) emit(Kind::Note, "1/(ax + b) a pour primitive (1/a) ln|ax + b|");
        noteLn = true;
      } else {
        // c/(qx-p)^k → -c/(q(k-1)(qx-p)^(k-1))
        pt[np++] = {1, rneg(rdiv(c, rmul(q, R(e.pow - 1)))), k, e.pow - 1, R(0), R(0)};
        if (!notePow) emit(Kind::Note, "1/(ax + b)ⁿ a pour primitive -1/(a(n - 1)(ax + b)^(n-1))");
        notePow = true;
      }
    } else {
      Rat a = d.quad.c[2], b = d.quad.c[1], c = d.quad.c[0];
      Rat delta = rsub(rmul(b, b), rmul(R(4), rmul(a, c)));
      if (delta.n >= 0) {
        fail("Primitive : facteur du 2nd degré à racines irrationnelles non traité");
        return;
      }
      Rat Bc = coef0(e.num, 1), Cc = coef0(e.num, 0);
      if (Bc.n) {
        pt[np++] = {3, rdiv(Bc, rmul(R(2), a)), k, 0, R(0), R(0)};
        emit(Kind::Note, "u'/u a pour primitive ln(u) (ici u > 0 : Δ < 0)");
      }
      // Reste C'/(a((x + h)² + k²)), h = b/(2a), k² = -Δ/(4a²)
      Rat C2 = rsub(Cc, rdiv(rmul(Bc, b), rmul(R(2), a)));
      if (C2.n) {
        Rat h = rdiv(b, rmul(R(2), a));
        Rat k2 = rdiv(rneg(delta), rmul(R(4), rmul(a, a)));
        Rat kk;
        if (!rsquare(k2, &kk)) {
          fail("Primitive : arctan avec une racine carrée non traitée");
          return;
        }
        pt[np++] = {2, rdiv(C2, rmul(a, kk)), k, 0, h, kk};
        emit(Kind::Note, "1/(u² + k²) a pour primitive (1/k) arctan(u/k)");
      }
    }
  }
  if (failed()) return;
  // Partie entière : polynôme.
  RPoly P;
  rpZero(P);
  if (d.Q.deg >= 0) {
    P.deg = d.Q.deg + 1;
    P.c[0] = R(0);
    for (int k = 0; k <= d.Q.deg; k++) P.c[k + 1] = rdiv(d.Q.c[k], R(k + 1));
    rpNorm(P);
  }
  Line l;
  l.s("F(x) = ");
  bool first = true;
  if (P.deg >= 0) {
    rpPut(l, P, 'x');
    first = false;
  }
  for (int i = 0; i < np; i++) {
    const PrimTerm& t = pt[i];
    Rat c = t.c;
    bool neg = c.n < 0;
    if (neg) c = rneg(c);
    if (!first) l.s(neg ? " - " : " + ");
    else if (neg) l.c('-');
    first = false;
    const Elem& e = d.el[t.el];
    if (t.kind == 1) {
      // c/(E^pow)
      Rat q = c;
      l.i(q.n).c('/');
      bool g = q.d != 1;
      if (g) l.c('(').i(q.d);
      Elem e2 = e;
      e2.pow = t.pow;
      putElemDen(l, d, e2, false);
      if (g) l.c(')');
      continue;
    }
    if (!rone(c)) {
      if (c.d != 1 && c.n == 1) {
        // 1/2 ln… → ln…/2
      }
      putRatP(l, c);
      l.c(' ');
    }
    if (t.kind == 0) {
      l.s("ln|");
      putLinFactor(l, d.roots[e.root], 'x', false);
      l.c('|');
    } else if (t.kind == 3) {
      l.s("ln(");
      rpPut(l, d.quad, 'x');
      l.c(')');
    } else {
      l.s("arctan(");
      RPoly u;
      u.deg = 1;
      u.c[1] = rdiv(R(1), t.k);
      u.c[0] = rdiv(t.h, t.k);
      rpPut(l, u, 'x');
      l.c(')');
    }
  }
  if (first) l.c('0');
  emit(Kind::Result, l);
  emit(Kind::Note, "Sur un intervalle où f est définie ; primitives : F(x) + k, k ∈ ℝ");
  if (!bounds) return;

  // ------------------------------------------------ intégrale
  emit(Kind::Title, "Intégrale");
  for (int i = 0; i < d.nr; i++) {
    Rat r = d.roots[i];
    if ((rcmp(r, A) >= 0 && rcmp(r, B) <= 0) || (rcmp(r, B) >= 0 && rcmp(r, A) <= 0)) {
      fail("f doit être définie et continue sur [a ; b]");
      return;
    }
  }
  // Partie rationnelle exacte + ln + arctan.
  Rat ratPart = radd(rsub(rpEval(P, B), rpEval(P, A)), R(0));
  double value = rdouble(ratPart);
  Line v;
  v.s("∫ de ");
  putRat(v, A);
  v.s(" à ");
  putRat(v, B);
  v.s(" f(x) dx = ");
  bool any = false;
  for (int i = 0; i < np && !failed(); i++) {
    const PrimTerm& t = pt[i];
    const Elem& e = d.el[t.el];
    if (t.kind == 1) {
      RPoly E;
      Elem e2 = e;
      e2.pow = t.pow;
      elemPoly(d, e2, E);
      Rat diff = rsub(rdiv(t.c, rpEval(E, B)), rdiv(t.c, rpEval(E, A)));
      ratPart = radd(ratPart, diff);
      value += rdouble(diff);
      continue;
    }
    Rat c = t.c;
    Rat arg;
    double val;
    if (t.kind == 0 || t.kind == 3) {
      RPoly E;
      if (t.kind == 0) linFactor(E, d.roots[e.root]);
      else E = d.quad;
      Rat fb = rabs(rpEval(E, B)), fa = rabs(rpEval(E, A));
      arg = rdiv(fb, fa);
      val = rdouble(c) * (lnD(rdouble(fb)) - lnD(rdouble(fa)));
      if (rone(arg)) continue;
      bool neg = c.n < 0;
      if (any) v.s(neg ? " - " : " + ");
      else if (neg) v.c('-');
      any = true;
      Rat ca = rabs(c);
      if (ca.n != 1) v.i(ca.n);
      v.s("ln(");
      putRat(v, arg);
      v.c(')');
      if (ca.d != 1) v.c('/').i(ca.d);
    } else {
      double ub = (rdouble(B) + rdouble(t.h)) / rdouble(t.k), ua = (rdouble(A) + rdouble(t.h)) / rdouble(t.k);
      val = rdouble(c) * (p4::datan(ub) - p4::datan(ua));
      Rat rb = rdiv(radd(B, t.h), t.k), ra = rdiv(radd(A, t.h), t.k);
      bool neg = c.n < 0;
      if (any) v.s(neg ? " - " : " + ");
      else if (neg) v.c('-');
      any = true;
      Rat ca = rabs(c);
      bool par = !rone(ca) && ra.n != 0;
      if (!rone(ca)) {
        putRatP(v, ca);
        v.c(' ');
      }
      if (par) v.c('(');
      v.s("arctan(");
      putRat(v, rb);
      v.c(')');
      if (ra.n) {
        v.s(" - arctan(");
        putRat(v, ra);
        v.c(')');
      }
      if (par) v.c(')');
    }
    value += val;
  }
  if (ratPart.n || !any) {
    if (any) {
      v.s(ratPart.n < 0 ? " - " : " + ");
      putRat(v, rabs(ratPart));
    } else {
      putRat(v, ratPart);
    }
  }
  if (any || ratPart.d != 1) {
    v.s(" ≈ ");
    putApprox(v, value);
  }
  emit(Kind::Result, v);
  if (!any) {
    Str& an = answerStr();
    an.init(an.b, an.cap);
    putRatIn(an, ratPart);
  }
}

// ---------------------------------------------------------------- inéquations

namespace {

struct Crit {
  double v;
  char text[SignTable::kTextSize];
  bool zero;       // annule le numérateur
  bool forbidden;  // valeur interdite
};

struct Factor {
  RPoly p;  // facteur (1er degré entier, ou 2nd degré)
  int mult;
  bool den;
  int crit[2];  // racines (index dans crits), -1
};

int addCrit(Crit* c, int& n, double v, const char* text) {
  for (int i = 0; i < n; i++)
    if (samePt(c[i].v, v)) return i;
  if (n >= SignTable::kMaxRoots) {
    fail("Tableau de signes trop grand (6 valeurs au plus)");
    return -1;
  }
  c[n].v = v;
  Str s;
  s.init(c[n].text, SignTable::kTextSize);
  s.s(text);
  c[n].zero = c[n].forbidden = false;
  return n++;
}

// Racines rationnelles (et 2nd degré) des dénominateurs de l'arbre brut.
void forbiddenOf(int n, Crit* c, int& nc, int depth) {
  if (failed() || n < 0 || depth > 30) return;
  S op = sop(n);
  int den = -1;
  if (op == S::Div) den = sb(n);
  if (op == S::Pow && sk(n) < 0) den = sa(n);
  if (den >= 0 && sHasX(den)) {
    RFrac f;
    Attempt at;
    at.begin();
    bool ok = symToFrac(den, f);
    if (at.end()) ok = false;
    if (ok) {
      Rat r[6];
      int m[6];
      RPoly rest;
      int k = rpRationalRoots(f.n, r, m, 6, rest);
      for (int i = 0; i < k; i++) {
        char t[SignTable::kTextSize];
        Str s;
        s.init(t, sizeof t);
        putRat(s, r[i]);
        int j = addCrit(c, nc, rdouble(r[i]), t);
        if (j >= 0) c[j].forbidden = true;
      }
      if (rest.deg == 2) {
        Quad q;
        quadCompute(rest.c[2], rest.c[1], rest.c[0], q);
        for (int i = 0; i < q.count; i++) {
          char t[SignTable::kTextSize];
          Str s;
          s.init(t, sizeof t);
          putRoot(s, q.r[i]);
          int j = addCrit(c, nc, q.r[i].v, t);
          if (j >= 0) c[j].forbidden = true;
        }
      }
    }
  }
  switch (op) {
    case S::Add:
    case S::Sub:
    case S::Mul:
    case S::Div:
      forbiddenOf(sa(n), c, nc, depth + 1);
      forbiddenOf(sb(n), c, nc, depth + 1);
      break;
    case S::Neg:
    case S::Pow: forbiddenOf(sa(n), c, nc, depth + 1); break;
    default: break;
  }
}

double factorAt(const Factor& f, double x) {
  double v = rpEvalD(f.p, x);
  double r = 1;
  for (int i = 0; i < f.mult; i++) r *= v;
  return r;
}

}  // namespace

bool rationalSolve(const char* input) {
  SExpr e;
  {
    Attempt at;
    at.begin();
    bool ok = sParse(input, e, kAllowRel);
    if (at.end() || !ok || e.rel == Rel::None) return false;
  }
  // Un quotient par une expression en x ?
  int diff = sBin(S::Sub, e.lhs, e.rhs);
  RFrac fr;
  {
    Attempt at;
    at.begin();
    bool ok = symToFrac(diff, fr);
    if (at.end() || !ok) return false;
  }
  Crit cr[SignTable::kMaxRoots];
  int nc = 0;
  forbiddenOf(e.lhs, cr, nc, 0);
  forbiddenOf(e.rhs, cr, nc, 0);
  if (failed()) return true;
  if (fr.d.deg <= 0 && nc == 0) return false;
  Rel rel = e.rel;
  emit(Kind::Title, rel == Rel::Eq ? "Équation avec quotients" : "Inéquation avec quotients");
  {
    Line l;
    l.s("Valeur(s) interdite(s) : ");
    for (int i = 0; i < nc; i++) {
      if (i) l.s(" ; ");
      l.s("x = ").s(cr[i].text);
    }
    emit(Kind::Step, l);
  }
  bool zeroRhs = sIsZero(e.rhs);
  if (!zeroRhs) {
    Line l;
    l.s("On se ramène à 0 : ");
    sPut(l, e.lhs);
    l.s(" - ");
    sPutP(l, e.rhs);
    putRel(l, rel);
    l.s("0");
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.s(zeroRhs ? "Même dénominateur : " : "Même dénominateur : ");
    rpPutP(l, fr.n, 'x');
    if (fr.d.deg > 0) {
      l.c('/');
      rpPutP(l, fr.d, 'x');
    }
    putRel(l, rel);
    l.s("0");
    emit(Kind::Step, l);
  }
  // Facteurs du numérateur et du dénominateur.
  Factor fac[SignTable::kMaxRows];
  int nf = 0;
  Rat K = rdiv(fr.n.deg >= 0 ? fr.n.c[fr.n.deg] : R(0), fr.d.c[fr.d.deg]);
  for (int part = 0; part < 2 && !failed(); part++) {
    const RPoly& P = part == 0 ? fr.n : fr.d;
    if (P.deg <= 0) continue;
    Rat r[6];
    int m[6];
    RPoly rest;
    int k = rpRationalRoots(P, r, m, 6, rest);
    if (rest.deg > 2) {
      fail("Facteur de degré 3 ou plus sans racine évidente : non traité");
      return true;
    }
    for (int i = 0; i < k; i++) {
      if (nf >= SignTable::kMaxRows - 1) {
        fail("Tableau de signes trop grand");
        return true;
      }
      Factor& f = fac[nf++];
      linFactor(f.p, r[i]);
      f.mult = m[i];
      f.den = part == 1;
      char t[SignTable::kTextSize];
      Str s;
      s.init(t, sizeof t);
      putRat(s, r[i]);
      f.crit[0] = addCrit(cr, nc, rdouble(r[i]), t);
      f.crit[1] = -1;
      if (f.crit[0] < 0) return true;
      if (part == 0) cr[f.crit[0]].zero = true;
      else cr[f.crit[0]].forbidden = true;
    }
    if (rest.deg == 2) {
      if (nf >= SignTable::kMaxRows - 1) {
        fail("Tableau de signes trop grand");
        return true;
      }
      Factor& f = fac[nf++];
      f.p = rest;
      rpScale(f.p, rdiv(R(1), rest.c[2]));
      f.mult = 1;
      f.den = part == 1;
      f.crit[0] = f.crit[1] = -1;
      Quad q;
      quadCompute(f.p.c[2], f.p.c[1], f.p.c[0], q);
      for (int i = 0; i < q.count; i++) {
        char t[SignTable::kTextSize];
        Str s;
        s.init(t, sizeof t);
        putRoot(s, q.r[i]);
        int j = addCrit(cr, nc, q.r[i].v, t);
        if (j < 0) return true;
        f.crit[i] = j;
        if (part == 0) cr[j].zero = true;
        else cr[j].forbidden = true;
      }
    }
  }
  if (failed()) return true;
  // Tri des valeurs.
  int order[SignTable::kMaxRoots];
  for (int i = 0; i < nc; i++) order[i] = i;
  for (int i = 1; i < nc; i++)
    for (int j = i; j > 0 && cr[order[j - 1]].v > cr[order[j]].v; j--) {
      int t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
    }
  int cells = 2 * nc + 1;
  double sample[2 * SignTable::kMaxRoots + 1];
  for (int i = 0; i < cells; i++) {
    if (i % 2 == 1) {
      sample[i] = cr[order[i / 2]].v;
    } else if (nc == 0) {
      sample[i] = 0;
    } else if (i == 0) {
      sample[i] = cr[order[0]].v - 1;
    } else if (i == cells - 1) {
      sample[i] = cr[order[nc - 1]].v + 1;
    } else {
      sample[i] = (cr[order[i / 2 - 1]].v + cr[order[i / 2]].v) / 2;
    }
  }
  Report* rep = report();
  bool table = rep->signTableCount < Report::kMaxSignTables;
  SignTable dummy;
  SignTable& t = table ? rep->signTables[rep->signTableCount] : dummy;
  t.rootCount = nc;
  t.rowCount = 0;
  t.ends[0][0] = t.ends[1][0] = 0;
  for (int i = 0; i < nc; i++) {
    Str s;
    s.init(t.roots[i], SignTable::kTextSize);
    s.s(cr[order[i]].text);
  }
  if (K.n < 0) {
    int r = t.rowCount++;
    Str s;
    s.init(t.labels[r], SignTable::kTextSize);
    putRat(s, K);
    for (int c = 0; c < cells; c++) t.cells[r][c] = c % 2 ? '|' : '-';
    t.cells[r][cells] = 0;
  }
  for (int i = 0; i < nf; i++) {
    const Factor& f = fac[i];
    int r = t.rowCount++;
    Str s;
    s.init(t.labels[r], SignTable::kTextSize);
    if (f.mult > 1) {
      rpPutP(s, f.p, 'x');
      putSup(s, f.mult);
    } else {
      rpPut(s, f.p, 'x');
    }
    if (s.over) {
      s.init(t.labels[r], SignTable::kTextSize);
      s.s(f.den ? "dénominateur" : "numérateur");
    }
    for (int c = 0; c < cells; c++) {
      if (c % 2 == 0) {
        t.cells[r][c] = factorAt(f, sample[c]) > 0 ? '+' : '-';
      } else {
        int idx = order[c / 2];
        t.cells[r][c] = (idx == f.crit[0] || idx == f.crit[1]) ? '0' : '|';
      }
    }
    t.cells[r][cells] = 0;
  }
  // Ligne du quotient.
  int r = t.rowCount++;
  {
    Str s;
    s.init(t.labels[r], SignTable::kTextSize);
    s.s("quotient");
  }
  bool ok[2 * SignTable::kMaxRoots + 1];
  bool strict = rel == Rel::Lt || rel == Rel::Gt;
  bool plus = rel == Rel::Gt || rel == Rel::Ge;
  for (int c = 0; c < cells; c++) {
    if (c % 2 == 0) {
      double v = rpEvalD(fr.n, sample[c]) / rpEvalD(fr.d, sample[c]);
      if (K.n == 0) v = 0;
      char sg = v > 0 ? '+' : (v < 0 ? '-' : '0');
      t.cells[r][c] = sg == '0' ? '+' : sg;
      ok[c] = rel == Rel::Eq ? false : (sg == '0' ? !strict : (sg == '+') == plus);
      if (sg == '0') t.cells[r][c] = '0';
    } else {
      const Crit& k = cr[order[c / 2]];
      t.cells[r][c] = k.forbidden ? 'D' : (k.zero ? '0' : '|');
      if (k.forbidden)
        ok[c] = false;
      else if (k.zero)
        ok[c] = rel == Rel::Eq || !strict;
      else
        ok[c] = rel == Rel::Eq ? false : ok[c - 1];
    }
  }
  t.cells[r][cells] = 0;
  if (t.rowCount > SignTable::kMaxRows) {
    fail("Tableau de signes trop grand");
    return true;
  }
  if (table) {
    int idx = rep->signTableCount++;
    if (emit(Kind::SignTable, "")) rep->items[rep->count - 1].table = (uint8_t)idx;
  }
  // Ensemble des solutions.
  Line l;
  l.s("S = ");
  Str& an = answerStr();
  an.init(an.b, an.cap);
  if (rel == Rel::Eq) {
    int n = 0;
    for (int c = 1; c < cells; c += 2)
      if (ok[c]) n++;
    if (n == 0 && K.n == 0) {
      emit(Kind::Note, "Le numérateur est nul : toute valeur autorisée convient");
      for (int c = 0; c < cells; c++) ok[c] = !(c % 2 == 1 && cr[order[c / 2]].forbidden);
    } else {
      if (n == 0) {
        l.s("∅");
      } else {
        l.s("{ ");
        int k = 0;
        if (n > 1) an.c('[');
        for (int c = 1; c < cells; c += 2)
          if (ok[c]) {
            if (k) {
              l.s(" ; ");
              an.c(',');
            }
            l.s(t.roots[c / 2]);
            Rat rv;
            (void)rv;
            k++;
          }
        l.s(" }");
      }
      emit(Kind::Result, l);
      // Réponse : réutiliser le texte des racines.
      an.init(an.b, an.cap);
      if (n == 1) {
        for (int c = 1; c < cells; c += 2)
          if (ok[c]) {
            Line tmp;
            tmp.s(t.roots[c / 2]);
            // texte affiché → saisie (√ possible)
            for (int q = 0; tmp.b[q]; q++) {
              unsigned char ch = (unsigned char)tmp.b[q];
              if (ch == 0xE2 && (unsigned char)tmp.b[q + 1] == 0x88 && (unsigned char)tmp.b[q + 2] == 0x9A) {
                an.c(kSqrt);
                q += 2;
              } else if (ch != ' ') {
                an.c((char)ch);
              }
            }
          }
      }
      return true;
    }
  }
  bool all = true, none = true;
  for (int c = 0; c < cells; c++) {
    all = all && ok[c];
    none = none && !ok[c];
  }
  if (all) {
    l.s("ℝ");
  } else if (none) {
    l.s("∅");
  } else {
    bool first = true;
    int i = 0;
    while (i < cells) {
      if (!ok[i]) {
        i++;
        continue;
      }
      int j = i;
      while (j + 1 < cells && ok[j + 1]) j++;
      if (!first) l.s(" ∪ ");
      first = false;
      if (i == j && i % 2 == 1) {
        l.s("{ ").s(t.roots[i / 2]).s(" }");
      } else {
        if (i == 0)
          l.s("]-∞");
        else if (i % 2 == 1)
          l.c('[').s(t.roots[i / 2]);
        else
          l.c(']').s(t.roots[i / 2 - 1]);
        l.s(" ; ");
        if (j == cells - 1)
          l.s("+∞[");
        else if (j % 2 == 1)
          l.s(t.roots[j / 2]).c(']');
        else
          l.s(t.roots[j / 2]).c('[');
      }
      i = j + 1;
    }
  }
  emit(Kind::Result, l);
  return true;
}

}  // namespace lw::math::p5
