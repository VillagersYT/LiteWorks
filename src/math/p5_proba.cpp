// Phase 5 : probabilités — loi binomiale (P(X = k), P(a ≤ X ≤ b), E, V, σ),
// combinaisons, arrangements, factorielle, loi discrète, arbre pondéré
// (probabilités totales, Bayes). Valeurs exactes si possible, sinon ≈.
#include <string.h>

#include "math/p3_common.h"
#include "math/p4_common.h"
#include "math/p5_common.h"

namespace lw::math::p5 {

namespace {

bool s_dec = false;  // saisie décimale : résultats écrits en décimal si possible

// Probabilité exacte : décimal (saisie décimale, développement court) ou
// fraction, puis « ≈ » décimal.
void putP(Str& s, Rat r) {
  if (r.d != 1 && s_dec && isDecimalExact(r, 8)) {
    putDecimal(s, r, 8, 6);
    return;
  }
  putRat(s, r);
}

void putPApprox(Str& s, Rat r) {
  putP(s, r);
  if (r.d == 1) return;
  if (s_dec && isDecimalExact(r, 8)) return;
  s.s(isDecimalExact(r, 6) ? " = " : " ≈ ");
  putDecimal(s, r, 6, 4);
}

void putPIn(Str& s, Rat r) {
  if (r.d != 1 && s_dec && isDecimalExact(r, 8)) {
    Line t;
    putDecimal(t, r, 8, 8);
    for (int i = 0; t.b[i]; i++) s.c(t.b[i] == ',' ? '.' : t.b[i]);
    return;
  }
  putRatIn(s, r);
}

bool hasDot(const Args& a, int i) {
  for (int k = 0; k < a.len[i]; k++)
    if (a.p[i][k] == '.') return true;
  return false;
}

// C(n, k) exact (int64) ; false si dépassement.
bool binom(int64_t n, int64_t k, int64_t& out) {
  if (k < 0 || k > n) {
    out = 0;
    return true;
  }
  if (k > n - k) k = n - k;
  int64_t r = 1;
  for (int64_t i = 1; i <= k; i++) {
    // r = r * (n - k + i) / i, exact à chaque étape
    int64_t g = gcd64(r, i);
    int64_t num = n - k + i, den = i / g;
    r /= g;
    int64_t g2 = gcd64(num, den);
    num /= g2;
    den /= g2;
    if (den != 1) return false;
    if (r > 0 && num > INT64_MAX / r) return false;
    r *= num;
  }
  out = r;
  return true;
}

double binomD(int64_t n, int64_t k) {
  if (k < 0 || k > n) return 0;
  if (k > n - k) k = n - k;
  double r = 1;
  for (int64_t i = 1; i <= k; i++) r = r * (double)(n - k + i) / (double)i;
  return r;
}

double powD(double x, int64_t k) {
  double r = 1;
  for (int64_t i = 0; i < k; i++) r *= x;
  return r;
}

// P(X = k) exacte (ok = false : valeur décimale seulement).
Rat pmf(int64_t n, int64_t k, Rat p, double* d, bool* ok) {
  double pd = rdouble(p);
  *d = binomD(n, k) * powD(pd, k) * powD(1 - pd, n - k);
  int64_t c;
  Attempt at;
  at.begin();
  Rat r = R(0);
  bool exact = binom(n, k, c);
  if (exact) r = rmul(R(c), rmul(rpow(p, (int)k), rpow(rsub(R(1), p), (int)(n - k))));
  if (at.end()) exact = false;
  *ok = exact;
  return r;
}

bool readNP(const Args& a, int in, int ip, int64_t& n, Rat& p) {
  if (!argInt(a, in, n, "n")) return false;
  if (n < 0 || n > 1000) {
    fail("n : entier de 0 à 1000");
    return false;
  }
  if (!argRat(a, ip, p, "p")) return false;
  if (p.n < 0 || rcmp(p, R(1)) > 0) {
    fail("p : probabilité entre 0 et 1");
    return false;
  }
  return true;
}

void lawTitle(int64_t n, Rat p) {
  Line t;
  t.s("Loi binomiale B(").i(n).s(" ; ");
  putP(t, p);
  t.c(')');
  emit(Kind::Title, t);
}

void putPow(Str& s, Rat p, int64_t k) {
  putValP(s, p);
  if (k != 1) {
    if (k <= 3)
      putSup(s, (int)k);
    else
      s.c('^').i(k);
  }
}

void putCnk(Str& s, int64_t n, int64_t k) { s.s("C(").i(n).s(" ; ").i(k).c(')'); }

}  // namespace

void toolBinomial(const Args& a, bool pdfNames) {
  (void)pdfNames;
  s_dec = false;
  for (int i = 0; i < a.n; i++) s_dec = s_dec || hasDot(a, i);
  int64_t n;
  Rat p;
  if (a.n == 2) {
    // E, V, σ.
    if (!readNP(a, 0, 1, n, p)) return;
    lawTitle(n, p);
    emit(Kind::Note, "X compte les succès de n épreuves de Bernoulli indépendantes de paramètre p");
    Rat E = rmul(R(n), p), V = rmul(E, rsub(R(1), p));
    if (failed()) return;
    Line e;
    e.s("E(X) = np = ").i(n).s(" × ");
    putP(e, p);
    e.s(" = ");
    putPApprox(e, E);
    emit(Kind::Result, e);
    Line v;
    v.s("V(X) = np(1 - p) = ").i(n).s(" × ");
    putP(v, p);
    v.s(" × ");
    putP(v, rsub(R(1), p));
    v.s(" = ");
    putPApprox(v, V);
    emit(Kind::Result, v);
    Rat coef;
    int64_t rest;
    sqrtSimplify(V, &coef, &rest);
    Line s;
    s.s("σ(X) = √V(X)");
    if (failed()) return;
    if (rest == 1) {
      s.s(" = ");
      putP(s, coef);
    } else {
      p4::Ex x = p4::exSqrt(p4::exRat(V));
      p4::putEq(s, x, 4);
      // putEq écrit « = … » : déjà précédé de « = »
    }
    emit(Kind::Result, s);
    Str& an = answerStr();
    an.init(an.b, an.cap);
    putPIn(an, E);
    return;
  }
  int64_t k;
  // (n,k,p) ou (n,p,k) : la probabilité est le nombre non entier (ou ≤ 1).
  int ik = 1, ip = 2;
  {
    Rat r1, r2;
    Attempt at;
    at.begin();
    bool ok1 = argRat(a, 1, r1, "k"), ok2 = argRat(a, 2, r2, "p");
    at.end();
    if (ok1 && ok2 && r1.d != 1 && r2.d == 1) {
      ik = 2;
      ip = 1;
    }
  }
  if (!readNP(a, 0, ip, n, p) || !argInt(a, ik, k, "k")) return;
  if (k < 0 || k > n) {
    fail("k : entier entre 0 et n");
    return;
  }
  lawTitle(n, p);
  emit(Kind::Note, "P(X = k) = C(n ; k) × p^k × (1 - p)^(n - k)");
  {
    Line l;
    l.s("P(X = ").i(k).s(") = ");
    putCnk(l, n, k);
    l.s(" × ");
    putPow(l, p, k);
    l.s(" × ");
    putPow(l, rsub(R(1), p), n - k);
    emit(Kind::Step, l);
  }
  int64_t c;
  if (binom(n, k, c)) {
    Line l;
    putCnk(l, n, k);
    l.s(" = ").i(n).s("!/(").i(k).s("! × ").i(n - k).s("!) = ").i(c);
    emit(Kind::Step, l);
  }
  double d;
  bool ok;
  Rat r = pmf(n, k, p, &d, &ok);
  Line res;
  res.s("P(X = ").i(k).s(")");
  Str& an = answerStr();
  an.init(an.b, an.cap);
  if (ok) {
    res.s(" = ");
    putPApprox(res, r);
    putPIn(an, r);
  } else {
    res.s(" ≈ ");
    putDouble(res, d, 6);
    putDouble(an, d, 6);
    for (int i = 0; i < an.n; i++)
      if (an.b[i] == ',') an.b[i] = '.';
  }
  emit(Kind::Result, res);
}

void toolBinomCdf(const Args& a) {
  s_dec = false;
  for (int i = 0; i < a.n; i++) s_dec = s_dec || hasDot(a, i);
  int64_t n, lo = 0, hi;
  Rat p;
  if (!readNP(a, 0, 1, n, p)) return;
  if (a.n == 4) {
    if (!argInt(a, 2, lo, "a") || !argInt(a, 3, hi, "b")) return;
  } else {
    if (!argInt(a, 2, hi, "b")) return;
  }
  if (lo < 0) lo = 0;
  if (hi > n) hi = n;
  if (lo > hi) {
    fail("Bornes : a ≤ b attendu");
    return;
  }
  lawTitle(n, p);
  {
    Line l;
    l.s("P(").i(lo).s(" ≤ X ≤ ").i(hi).s(") = P(X = ").i(lo).s(")");
    if (hi > lo) l.s(" + … + P(X = ").i(hi).s(")");
    emit(Kind::Step, l);
  }
  Rat sum = R(0);
  double sd = 0;
  bool exact = true;
  p3::Packer pk;
  pk.begin(Kind::Step);
  for (int64_t k = lo; k <= hi; k++) {
    double d;
    bool ok;
    Rat r = pmf(n, k, p, &d, &ok);
    sd += d;
    if (exact && ok) {
      Attempt at;
      at.begin();
      Rat t = radd(sum, r);
      if (at.end())
        exact = false;
      else
        sum = t;
    } else {
      exact = false;
    }
    if (k - lo < 8) {
      char t[48];
      Str s;
      s.init(t, sizeof t);
      s.s("P(X = ").i(k).s(") ");
      if (ok) {
        s.s("= ");
        putP(s, r);
      } else {
        s.s("≈ ");
        putDouble(s, d, 5);
      }
      pk.add(t);
    }
  }
  pk.flush();
  Line res;
  res.s("P(").i(lo).s(" ≤ X ≤ ").i(hi).s(") ");
  Str& an = answerStr();
  an.init(an.b, an.cap);
  if (exact) {
    res.s("= ");
    putPApprox(res, sum);
    putPIn(an, sum);
  } else {
    res.s("≈ ");
    putDouble(res, sd, 6);
  }
  emit(Kind::Result, res);
}

void toolComb(const Args& a, int kind) {
  int64_t n, k = 0;
  if (!argInt(a, 0, n, "n")) return;
  if (kind != 2 && !argInt(a, 1, k, "k")) return;
  if (n < 0 || (kind != 2 && (k < 0 || k > n))) {
    fail(kind == 2 ? "n : entier positif" : "0 ≤ k ≤ n attendu");
    return;
  }
  Line l, res;
  Str& an = answerStr();
  an.init(an.b, an.cap);
  if (kind == 2) {
    if (n > 20) {
      fail("n! : n ≤ 20 pour un calcul exact");
      return;
    }
    int64_t f = 1;
    l.i(n).s("! = ");
    for (int64_t i = 1; i <= n; i++) {
      f *= i;
      if (n <= 8) {
        if (i > 1) l.s(" × ");
        l.i(i);
      }
    }
    if (n > 8) l.s("1 × 2 × … × ").i(n);
    if (n <= 1) l.init(l.mem, sizeof l.mem), l.i(n).s("! = 1 (par convention 0! = 1)");
    emit(Kind::Title, "Factorielle");
    emit(Kind::Step, l);
    res.i(n).s("! = ").i(f);
    emit(Kind::Result, res);
    an.i(f);
    return;
  }
  if (kind == 1) {
    // n!/(n-k)! = n × (n-1) × … × (n-k+1)
    emit(Kind::Title, "Arrangements");
    emit(Kind::Note, "Nombre de k-uplets d'éléments distincts : n!/(n - k)!");
    int64_t r = 1;
    Attempt at;
    at.begin();
    for (int64_t i = 0; i < k; i++) r = mul64(r, n - i);
    if (at.end()) {
      fail(kErrBig);
      return;
    }
    l.s("A(").i(n).s(" ; ").i(k).s(") = ");
    if (k == 0)
      l.s("1");
    else if (k <= 6) {
      for (int64_t i = 0; i < k; i++) {
        if (i) l.s(" × ");
        l.i(n - i);
      }
    } else {
      l.i(n).s(" × … × ").i(n - k + 1);
    }
    emit(Kind::Step, l);
    res.s("A(").i(n).s(" ; ").i(k).s(") = ").i(r);
    emit(Kind::Result, res);
    an.i(r);
    return;
  }
  emit(Kind::Title, "Combinaisons");
  emit(Kind::Note, "Nombre de parties à k éléments d'un ensemble à n éléments : n!/(k!(n - k)!)");
  int64_t c;
  if (!binom(n, k, c)) {
    fail(kErrBig);
    return;
  }
  int64_t kk = k > n - k ? n - k : k;
  l.s("C(").i(n).s(" ; ").i(k).s(") = ");
  if (kk == 0) {
    l.s("1");
  } else if (kk <= 5) {
    l.c('(');
    for (int64_t i = 0; i < kk; i++) {
      if (i) l.s(" × ");
      l.i(n - i);
    }
    l.s(")/(");
    for (int64_t i = kk; i >= 1; i--) {
      l.i(i);
      if (i > 1) l.s(" × ");
    }
    l.c(')');
  } else {
    l.i(n).s("!/(").i(k).s("! × ").i(n - k).s("!)");
  }
  emit(Kind::Step, l);
  res.s("C(").i(n).s(" ; ").i(k).s(") = ").i(c);
  emit(Kind::Result, res);
  an.i(c);
}

void toolLaw(const Args& a) {
  const char* lx = a.p[0];
  const char* lp = a.p[1];
  if (lx[0] != '[' || lp[0] != '[' || lx[a.len[0] - 1] != ']' || lp[a.len[1] - 1] != ']') {
    fail("loi([valeurs],[probabilités]) : deux listes entre crochets");
    return;
  }
  Args X, P;
  if (!splitArgs(lx + 1, a.len[0] - 2, X) || !splitArgs(lp + 1, a.len[1] - 2, P)) return;
  if (X.n != P.n || X.n < 1) {
    fail("Les deux listes doivent avoir la même longueur");
    return;
  }
  s_dec = false;
  for (int i = 0; i < X.n; i++) s_dec = s_dec || hasDot(X, i) || hasDot(P, i);
  Rat x[Args::kMax], p[Args::kMax];
  Rat sum = R(0);
  for (int i = 0; i < X.n; i++) {
    if (!argRat(X, i, x[i], "Valeur") || !argRat(P, i, p[i], "Probabilité")) return;
    if (p[i].n < 0) {
      fail("Une probabilité est négative");
      return;
    }
    sum = radd(sum, p[i]);
  }
  if (failed()) return;
  emit(Kind::Title, "Loi de probabilité");
  {
    Line l1, l2;
    l1.s("x : ");
    l2.s("P(X = x) : ");
    for (int i = 0; i < X.n; i++) {
      if (i) {
        l1.s(" ; ");
        l2.s(" ; ");
      }
      putP(l1, x[i]);
      putP(l2, p[i]);
    }
    emit(Kind::Step, l1);
    emit(Kind::Step, l2);
  }
  if (!rone(sum)) {
    static char msg[80];
    Str m;
    m.init(msg, sizeof msg);
    m.s("La somme des probabilités vaut ");
    putP(m, sum);
    m.s(" (et non 1)");
    fail(msg);
    return;
  }
  emit(Kind::Note, "La somme des probabilités vaut bien 1");
  Rat E = R(0), E2 = R(0);
  Line le;
  le.s("E(X) = ");
  for (int i = 0; i < X.n; i++) {
    E = radd(E, rmul(x[i], p[i]));
    E2 = radd(E2, rmul(rmul(x[i], x[i]), p[i]));
    if (i) le.s(" + ");
    putValP(le, x[i]);
    le.s(" × ");
    putValP(le, p[i]);
  }
  if (failed()) return;
  emit(Kind::Step, le);
  Line re;
  re.s("E(X) = ");
  putPApprox(re, E);
  emit(Kind::Result, re);
  Rat V = rsub(E2, rmul(E, E));
  if (failed()) return;
  Line lv;
  lv.s("V(X) = E(X²) - E(X)² = ");
  putP(lv, E2);
  lv.s(" - ");
  putValP(lv, E);
  lv.s("² = ");
  putP(lv, V);
  emit(Kind::Step, lv);
  Line rv;
  rv.s("V(X) = ");
  putPApprox(rv, V);
  emit(Kind::Result, rv);
  Line rs;
  rs.s("σ(X) = √V(X)");
  p4::Ex sx = p4::exSqrt(p4::exRat(V));
  p4::putEq(rs, sx, 4);
  emit(Kind::Result, rs);
  Str& an = answerStr();
  an.init(an.b, an.cap);
  putPIn(an, E);
}

void toolTree(const Args& a) {
  s_dec = false;
  for (int i = 0; i < a.n; i++) s_dec = s_dec || hasDot(a, i);
  Rat pa, pab, pnb;
  if (!argRat(a, 0, pa, "p(A)") || !argRat(a, 1, pab, "pA(B)") || !argRat(a, 2, pnb, "pnonA(B)")) return;
  Rat v[3] = {pa, pab, pnb};
  for (Rat r : v)
    if (r.n < 0 || rcmp(r, R(1)) > 0) {
      fail("Probabilités : nombres entre 0 et 1");
      return;
    }
  Rat pna = rsub(R(1), pa), pab2 = rsub(R(1), pab), pnb2 = rsub(R(1), pnb);
  Rat AB = rmul(pa, pab), AnB = rmul(pa, pab2), nAB = rmul(pna, pnb), nAnB = rmul(pna, pnb2);
  Rat B = radd(AB, nAB);
  if (failed()) return;
  emit(Kind::Title, "Arbre pondéré");
  {
    Line l;
    l.s("P(A) = ");
    putP(l, pa);
    l.s(" ; P(non A) = 1 - ");
    putP(l, pa);
    l.s(" = ");
    putP(l, pna);
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.s("A : B avec ");
    putP(l, pab);
    l.s(", non B avec ");
    putP(l, pab2);
    l.s(" ; non A : B avec ");
    putP(l, pnb);
    l.s(", non B avec ");
    putP(l, pnb2);
    emit(Kind::Step, l);
  }
  emit(Kind::Note, "Probabilité d'un chemin : produit des probabilités de ses branches");
  {
    Line l;
    l.s("P(A ∩ B) = ");
    putP(l, pa);
    l.s(" × ");
    putP(l, pab);
    l.s(" = ");
    putP(l, AB);
    l.s(" ; P(A ∩ non B) = ");
    putP(l, AnB);
    emit(Kind::Step, l);
  }
  {
    Line l;
    l.s("P(non A ∩ B) = ");
    putP(l, pna);
    l.s(" × ");
    putP(l, pnb);
    l.s(" = ");
    putP(l, nAB);
    l.s(" ; P(non A ∩ non B) = ");
    putP(l, nAnB);
    emit(Kind::Step, l);
  }
  emit(Kind::Note, "Probabilités totales : P(B) = P(A ∩ B) + P(non A ∩ B)");
  Line rb;
  rb.s("P(B) = ");
  putP(rb, AB);
  rb.s(" + ");
  putP(rb, nAB);
  rb.s(" = ");
  putPApprox(rb, B);
  emit(Kind::Result, rb);
  Str& an = answerStr();
  an.init(an.b, an.cap);
  putPIn(an, B);
  if (B.n == 0) {
    emit(Kind::Note, "P(B) = 0 : P(A sachant B) n'est pas définie");
    return;
  }
  emit(Kind::Note, "Formule de Bayes : P(A sachant B) = P(A ∩ B)/P(B)");
  Rat AgB = rdiv(AB, B);
  if (failed()) return;
  Line r;
  r.s("P(A sachant B) = ");
  putP(r, AB);
  r.s("/");
  putP(r, B);
  r.s(" = ");
  putRat(r, AgB);
  if (AgB.d != 1) {
    r.s(isDecimalExact(AgB, 6) ? " = " : " ≈ ");
    putDecimal(r, AgB, 6, 4);
  }
  emit(Kind::Result, r);
}

}  // namespace lw::math::p5
