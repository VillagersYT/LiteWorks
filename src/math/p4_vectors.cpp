// Phase 4 : vecteurs et droites dans un repère orthonormé (plan ; points de
// l'espace pour les calculs de vecteurs). Arithmétique rationnelle exacte.
//
// Champs : chacun est un point « x ; y » (ou « x ; y ; z »), une droite
// (« 2x + y - 5 = 0 », « y = 2x + 1 ») ou un nombre (rayon d'un cercle).
#include "math/p4_tools.h"

#include "math/poly.h"

namespace lw::math::p4 {

namespace {

struct Item {
  enum Type : uint8_t { None, Point, Number, Line } type;
  int dim;
  Rat c[3];  // point : coordonnées ; droite : a, b, c de ax + by + c = 0
  Ex r;      // nombre
};

Item v_items[kMaxFields];  // statique

const char kErrCoord[] = "Coordonnée : nombre rationnel attendu (ex. 1/2 ; -3)";

// ---------------------------------------------------------------- écriture

void putCoords(Str& s, const Rat* v, int dim) {
  s.c('(');
  for (int i = 0; i < dim; i++) {
    if (i) s.s(" ; ");
    putRat(s, v[i]);
  }
  s.c(')');
}

void putLineEq(Str& s, const Rat* l) {
  bool first = true;
  if (l[0].n) {
    putLin(s, l[0], "x", true);
    first = false;
  }
  if (l[1].n) {
    putLin(s, l[1], "y", first);
    first = false;
  }
  if (l[2].n) putConst(s, l[2], false);
  s.s(" = 0");
}

// « (x - 1)² », « x² », « (y + 2)² ».
void putShift(Str& s, const char* var, Rat x0) {
  if (x0.n == 0) {
    s.s(var).s("²");
    return;
  }
  s.c('(').s(var).s(x0.n > 0 ? " - " : " + ");
  putRat(s, rabs(x0));
  s.s(")²");
}

// a × b avec parenthèses pour les négatifs : « 3 × (-2) ».
void putProd(Str& s, Rat a, Rat b) {
  putRatNeg(s, a);
  s.s(" × ");
  putRatNeg(s, b);
}

// ---------------------------------------------------------------- saisie

// Coefficients entiers, premier coefficient non nul positif.
void normalizeLine(Rat* l) {
  int64_t den = 1;
  for (int i = 0; i < 3; i++) den = lcm64(den, l[i].d ? l[i].d : 1);
  int64_t g = 0;
  for (int i = 0; i < 3; i++) {
    l[i] = rmul(l[i], R(den));
    g = gcd64(g, l[i].n);
  }
  if (g == 0) return;
  int sign = l[0].n != 0 ? (l[0].n < 0 ? -1 : 1) : (l[1].n < 0 ? -1 : 1);
  for (int i = 0; i < 3; i++) l[i] = R(l[i].n / g * sign);
}

bool readLine(const char* in, Item& it) {
  Expr e;
  if (!parse(in, e, true)) return false;
  for (int i = 0; i < g_varCount; i++)
    if (g_vars[i] != 'x' && g_vars[i] != 'y') {
      fail("Droite : seules les lettres x et y sont acceptées");
      return false;
    }
  if (e.rel != Rel::None && e.rel != Rel::Eq) {
    fail("Droite : équation avec = attendue");
    return false;
  }
  int mark = pmark();
  Poly* p = palloc();
  Poly* q = palloc();
  if (e.rel == Rel::None) {
    toPoly(e.root, *p);
  } else {
    toPoly(e.lhs, *p);
    toPoly(e.rhs, *q);
    paddScaled(*p, *q, R(-1));
  }
  if (failed()) {
    prelease(mark);
    return false;
  }
  if (pdeg(*p) > 1) {
    prelease(mark);
    fail("Équation de droite attendue (degré 1 en x et y)");
    return false;
  }
  int ix = varIndex('x'), iy = varIndex('y');
  it.c[0] = ix >= 0 ? pcoef(*p, expOf(ix, 1)) : R(0);
  it.c[1] = iy >= 0 ? pcoef(*p, expOf(iy, 1)) : R(0);
  it.c[2] = pcoef(*p, 0);
  prelease(mark);
  if (it.c[0].n == 0 && it.c[1].n == 0) {
    fail("Ce n'est pas une équation de droite (x et y s'éliminent)");
    return false;
  }
  normalizeLine(it.c);
  it.type = Item::Line;
  it.dim = 2;
  return !failed();
}

bool readItem(const char* in, Item& it) {
  it.type = Item::None;
  Slice whole = {in, (int)__builtin_strlen(in)};
  if (sliceEmpty(whole)) return true;
  for (int i = 0; i < whole.n; i++)
    if (in[i] == '=' || in[i] == 'x' || in[i] == 'y') return readLine(in, it);
  // Parenthèses autour d'un point : « (1 ; 2) ».
  while (whole.n > 0 && whole.p[0] == ' ') whole.p++, whole.n--;
  while (whole.n > 0 && whole.p[whole.n - 1] == ' ') whole.n--;
  if (whole.n >= 2 && whole.p[0] == '(' && whole.p[whole.n - 1] == ')' && sliceHas(whole, ';')) {
    whole.p++;
    whole.n -= 2;
  }
  Slice parts[3];
  // splitList travaille sur une chaîne terminée : copie locale.
  char buf[kInputCapacity + 1];
  int n = whole.n < kInputCapacity ? whole.n : kInputCapacity;
  for (int i = 0; i < n; i++) buf[i] = whole.p[i];
  buf[n] = 0;
  int count = splitList(buf, parts, 3);
  if (failed()) return false;
  if (count == 1) {
    if (!parseNumber(parts[0], it.r, "Nombre attendu")) return false;
    it.type = Item::Number;
    return true;
  }
  for (int i = 0; i < count; i++)
    if (!parseRational(parts[i], it.c[i], kErrCoord)) return false;
  it.type = Item::Point;
  it.dim = count;
  return true;
}

// ---------------------------------------------------------------- points

void vec(const Item& a, const Item& b, Rat* out) {
  for (int i = 0; i < a.dim; i++) out[i] = rsub(b.c[i], a.c[i]);
}

Rat dot(const Rat* u, const Rat* v, int dim) {
  Rat s = R(0);
  for (int i = 0; i < dim; i++) s = radd(s, rmul(u[i], v[i]));
  return s;
}

void vectorOf(const char* name, const Item& a, const Item& b, const char* na, const char* nb, Rat* u) {
  vec(a, b, u);
  Line l;
  l.s("Vecteur ").s(name).s("(x").s(nb).s(" - x").s(na).s(" ; y").s(nb).s(" - y").s(na);
  if (a.dim == 3) l.s(" ; z").s(nb).s(" - z").s(na);
  l.s(")");
  emit(Kind::Title, l);
  l.init(l.mem, sizeof l.mem);
  l.s(name).c('(');
  for (int i = 0; i < a.dim; i++) {
    if (i) l.s(" ; ");
    putRat(l, b.c[i]);
    l.s(" - ");
    putRatNeg(l, a.c[i]);
  }
  l.s(") = ").s(name);
  putCoords(l, u, a.dim);
  emit(Kind::Result, l);
}

Ex distance(const char* name, const Rat* u, int dim, bool showTitle) {
  Rat sq = dot(u, u, dim);
  Ex d = exSqrt(exRat(sq));
  Line l;
  if (showTitle) {
    l.s("Distance ").s(name);
    emit(Kind::Title, l);
    l.init(l.mem, sizeof l.mem);
  }
  l.s(name).s(" = √(");
  for (int i = 0; i < dim; i++) {
    if (i) l.s(" + ");
    if (u[i].n < 0 || u[i].d != 1) {
      l.c('(');
      putRat(l, u[i]);
      l.c(')');
    } else {
      putRat(l, u[i]);
    }
    l.s("²");
  }
  l.s(") = √");
  putRatP(l, sq);
  emit(Kind::Step, l);
  l.init(l.mem, sizeof l.mem);
  l.s(name);
  putEq(l, d, 3);
  emit(Kind::Result, l);
  return d;
}

void lineThrough(const Item& A, const Rat* u, const char* name, const char* pa) {
  // Vecteur directeur u(-b ; a) : a = u_y, b = -u_x.
  Rat l[3] = {u[1], rneg(u[0]), R(0)};
  Line s;
  s.s("Droite ").s(name);
  emit(Kind::Title, s);
  s.init(s.mem, sizeof s.mem);
  s.s("Vecteur directeur (-b ; a) = ");
  putCoords(s, u, 2);
  s.s(" donne ");
  putLin(s, l[0], "x", true);
  putLin(s, l[1], "y", l[0].n == 0);
  s.s(" + c = 0");
  emit(Kind::Step, s);
  // c = -(a xA + b yA).
  l[2] = rneg(radd(rmul(l[0], A.c[0]), rmul(l[1], A.c[1])));
  s.init(s.mem, sizeof s.mem);
  s.s(pa).s(" ∈ ").s(name).s(" : ");
  putProd(s, l[0], A.c[0]);
  s.s(" + ");
  putProd(s, l[1], A.c[1]);
  s.s(" + c = 0 donc c = ");
  putRat(s, l[2]);
  emit(Kind::Step, s);
  normalizeLine(l);
  s.init(s.mem, sizeof s.mem);
  s.s(name).s(" : ");
  putLineEq(s, l);
  emit(Kind::Result, s);
  s.init(s.mem, sizeof s.mem);
  if (u[0].n == 0) {
    s.s(name).s(" : x = ");
    putRat(s, A.c[0]);
    s.s(" (parallèle à l'axe des ordonnées)");
    emit(Kind::Result, s);
    return;
  }
  Rat m = rdiv(u[1], u[0]);
  Rat p = rsub(A.c[1], rmul(m, A.c[0]));
  s.s("Coefficient directeur : m = Δy/Δx = ");
  putRat(s, u[1]);
  s.c('/');
  putRatP(s, u[0]);
  if (!(m.n == u[1].n && m.d == u[0].n && u[1].d == 1 && u[0].d == 1)) {
    s.s(" = ");
    putRat(s, m);
  }
  emit(Kind::Step, s);
  s.init(s.mem, sizeof s.mem);
  s.s("Équation réduite : y = ");
  if (m.n == 0)
    putRat(s, p);
  else {
    putLin(s, m, "x", true);
    putConst(s, p, false);
  }
  emit(Kind::Result, s);
}

void circleEq(const Item& A, const Ex& r2, const char* how) {
  Line s;
  s.s("Cercle de centre A ").s(how);
  emit(Kind::Title, s);
  emit(Kind::Note, "M(x ; y) sur le cercle ⇔ AM² = r²");
  s.init(s.mem, sizeof s.mem);
  putShift(s, "x", A.c[0]);
  s.s(" + ");
  putShift(s, "y", A.c[1]);
  s.s(" = ");
  putEx(s, r2);
  emit(Kind::Result, s);
  if (!exIsRat(r2)) return;
  // Forme développée : x² + y² - 2x0 x - 2y0 y + (x0² + y0² - r²) = 0.
  Rat k = rsub(radd(rmul(A.c[0], A.c[0]), rmul(A.c[1], A.c[1])), r2.a);
  s.init(s.mem, sizeof s.mem);
  s.s("x² + y²");
  putLin(s, rmul(R(-2), A.c[0]), "x", false);
  putLin(s, rmul(R(-2), A.c[1]), "y", false);
  putConst(s, k, false);
  s.s(" = 0");
  emit(Kind::Step, s);
}

void points(const Item& A, const Item& B, const Item* C, const Item* radius) {
  int dim = A.dim;
  if (B.dim != dim || (C && C->dim != dim)) {
    fail("Points : même nombre de coordonnées attendu (plan ou espace)");
    return;
  }
  Rat u[3], w[3];
  vectorOf("AB", A, B, "A", "B", u);
  bool same = true;
  for (int i = 0; i < dim; i++) same = same && u[i].n == 0;
  if (same) {
    fail("A et B sont confondus");
    return;
  }
  Ex ab = distance("AB", u, dim, true);
  // Milieu.
  emit(Kind::Title, "Milieu I de [AB]");
  Line l;
  Rat mid[3];
  for (int i = 0; i < dim; i++) mid[i] = rdiv(radd(A.c[i], B.c[i]), R(2));
  l.s("I((xA + xB)/2 ; (yA + yB)/2");
  if (dim == 3) l.s(" ; (zA + zB)/2");
  l.s(") = I");
  putCoords(l, mid, dim);
  emit(Kind::Result, l);
  if (failed()) return;
  if (dim == 2) lineThrough(A, u, "(AB)", "A");
  if (failed()) return;
  if (C) {
    vectorOf("AC", A, *C, "A", "C", w);
    Ex ac = distance("AC", w, dim, false);
    // Colinéarité.
    emit(Kind::Title, "A, B, C alignés ? (colinéarité)");
    l.init(l.mem, sizeof l.mem);
    bool col;
    if (dim == 2) {
      Rat det = rsub(rmul(u[0], w[1]), rmul(u[1], w[0]));
      l.s("det(AB, AC) = xy' - x'y = ");
      putProd(l, u[0], w[1]);
      l.s(" - ");
      putProd(l, u[1], w[0]);
      l.s(" = ");
      putRat(l, det);
      emit(Kind::Step, l);
      col = det.n == 0;
    } else {
      Rat cr[3];
      for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3, k = (i + 2) % 3;
        cr[i] = rsub(rmul(u[j], w[k]), rmul(u[k], w[j]));
      }
      l.s("Produit vectoriel de AB et AC = ");
      putCoords(l, cr, 3);
      emit(Kind::Step, l);
      col = cr[0].n == 0 && cr[1].n == 0 && cr[2].n == 0;
    }
    if (failed()) return;
    emit(Kind::Result, col ? "AB et AC sont colinéaires : A, B et C sont alignés"
                           : "AB et AC ne sont pas colinéaires : A, B et C ne sont pas alignés");
    // Produit scalaire.
    emit(Kind::Title, "Produit scalaire");
    Rat d = dot(u, w, dim);
    l.init(l.mem, sizeof l.mem);
    l.s("AB·AC = xx' + yy'");
    if (dim == 3) l.s(" + zz'");
    l.s(" = ");
    for (int i = 0; i < dim; i++) {
      if (i) l.s(" + ");
      putProd(l, u[i], w[i]);
    }
    l.s(" = ");
    putRat(l, d);
    emit(Kind::Step, l);
    bool sameAC = w[0].n == 0 && w[1].n == 0 && (dim == 2 || w[2].n == 0);
    if (sameAC) {
      fail("A et C sont confondus");
      return;
    }
    if (d.n == 0) {
      emit(Kind::Result, "AB·AC = 0 : (AB) et (AC) sont perpendiculaires, ABC est rectangle en A");
    } else {
      // cos(BAC) = AB·AC / (AB × AC).
      Ex cs = exDiv(exRat(d), exMul(ab, ac));
      l.init(l.mem, sizeof l.mem);
      l.s("cos(BAC) = AB·AC / (AB × AC)");
      putEq(l, cs, 4);
      emit(Kind::Step, l);
      double deg = dacos(cs.v) * 180 / kPiD;
      double n = dround(deg);
      Ex ang = exApprox(deg);
      if (dabs(deg - n) < 1e-6 && (int64_t)n % 15 == 0) {
        Ex t;
        Rat rr = makeRat((int64_t)n, 180);
        if (trigExact('c', rr, t, nullptr) && exEq(t, cs)) ang = exInt((int64_t)n);
      }
      l.init(l.mem, sizeof l.mem);
      l.s("Angle BAC");
      putEqDeg(l, ang, 2);
      if (exIsRat(ang)) {
        l.s(" = ");
        putPi(l, makeRat(ang.a.n, 180));
        l.s(" rad");
      }
      emit(Kind::Result, l);
    }
    if (!col && dim == 2) {
      // Parallélogramme ABCD : AB = DC (vecteurs) ⇔ D = A + C - B.
      Rat D[2];
      for (int i = 0; i < 2; i++) D[i] = rsub(radd(A.c[i], C->c[i]), B.c[i]);
      l.init(l.mem, sizeof l.mem);
      l.s("ABCD parallélogramme ⇔ vecteurs AB = DC : D = A + C - B = D");
      putCoords(l, D, 2);
      emit(Kind::Step, l);
    }
    return;
  }
  if (dim != 2) return;
  Ex r2 = exRat(dot(u, u, 2));
  if (radius) {
    Ex rr = exSq(radius->r);
    circleEq(A, rr, "et de rayon r");
    l.init(l.mem, sizeof l.mem);
    l.s("Position de B : AB² = ");
    putEx(l, r2);
    l.s(" et r² = ");
    putEx(l, rr);
    emit(Kind::Step, l);
    int c = exEq(r2, rr) ? 0 : (r2.v < rr.v ? -1 : 1);
    emit(Kind::Result, c == 0 ? "AB = r : B est sur le cercle"
                              : (c < 0 ? "AB < r : B est à l'intérieur du cercle" : "AB > r : B est à l'extérieur du cercle"));
    return;
  }
  circleEq(A, r2, "passant par B");
}

// ---------------------------------------------------------------- droites

void describeLine(const Rat* l, const char* name) {
  Line s;
  s.s(name).s(" : ");
  putLineEq(s, l);
  emit(Kind::Step, s);
  s.init(s.mem, sizeof s.mem);
  Rat u[2] = {rneg(l[1]), l[0]};
  s.s("Vecteur directeur u(-b ; a) = ");
  putCoords(s, u, 2);
  s.s(", normal n(a ; b) = ");
  putCoords(s, l, 2);
  emit(Kind::Step, s);
  s.init(s.mem, sizeof s.mem);
  if (l[1].n == 0) {
    s.s(name).s(" : x = ");
    putRat(s, rdiv(rneg(l[2]), l[0]));
    s.s(" (pas de coefficient directeur)");
  } else {
    Rat m = rdiv(rneg(l[0]), l[1]), p = rdiv(rneg(l[2]), l[1]);
    s.s(name).s(" : y = ");
    if (m.n == 0) {
      putRat(s, p);
    } else {
      putLin(s, m, "x", true);
      putConst(s, p, false);
    }
    s.s(" ; pente ");
    putRat(s, m);
  }
  emit(Kind::Result, s);
}

void twoLines(const Rat* d1, const Rat* d2) {
  emit(Kind::Title, "Droites d₁ et d₂");
  describeLine(d1, "d₁");
  describeLine(d2, "d₂");
  emit(Kind::Title, "Position relative");
  Rat det = rsub(rmul(d1[0], d2[1]), rmul(d2[0], d1[1]));
  Line s;
  s.s("det(u₁, u₂) = a₁b₂ - a₂b₁ = ");
  putProd(s, d1[0], d2[1]);
  s.s(" - ");
  putProd(s, d2[0], d1[1]);
  s.s(" = ");
  putRat(s, det);
  emit(Kind::Step, s);
  if (failed()) return;
  if (det.n == 0) {
    bool same = rsub(rmul(d1[0], d2[2]), rmul(d2[0], d1[2])).n == 0 && rsub(rmul(d1[1], d2[2]), rmul(d2[1], d1[2])).n == 0;
    emit(Kind::Result, same ? "det = 0 et équations proportionnelles : d₁ et d₂ sont confondues"
                            : "det = 0 : d₁ et d₂ sont strictement parallèles (pas d'intersection)");
    return;
  }
  emit(Kind::Result, "det ≠ 0 : d₁ et d₂ sont sécantes");
  Rat sp = radd(rmul(d1[0], d2[0]), rmul(d1[1], d2[1]));
  s.init(s.mem, sizeof s.mem);
  s.s("u₁·u₂ = a₁a₂ + b₁b₂ = ");
  putRat(s, sp);
  s.s(sp.n == 0 ? " : d₁ et d₂ sont perpendiculaires" : " ≠ 0 : pas perpendiculaires");
  emit(sp.n == 0 ? Kind::Result : Kind::Step, s);
  emit(Kind::Title, "Point d'intersection");
  emit(Kind::Note, "Système résolu par combinaison (formules de Cramer)");
  Rat x = rdiv(rsub(rmul(d1[1], d2[2]), rmul(d2[1], d1[2])), det);
  Rat y = rdiv(rsub(rmul(d2[0], d1[2]), rmul(d1[0], d2[2])), det);
  s.init(s.mem, sizeof s.mem);
  s.s("x = (b₁c₂ - b₂c₁)/det = ");
  putRat(s, x);
  s.s(" ; y = (a₂c₁ - a₁c₂)/det = ");
  putRat(s, y);
  emit(Kind::Step, s);
  s.init(s.mem, sizeof s.mem);
  Rat I[2] = {x, y};
  s.s("Intersection : I");
  putCoords(s, I, 2);
  emit(Kind::Result, s);
}

void lineAndPoint(const Rat* d, const Item& B) {
  if (B.dim != 2) {
    fail("Droites : points du plan (2 coordonnées) seulement");
    return;
  }
  emit(Kind::Title, "Droite d");
  describeLine(d, "d");
  emit(Kind::Title, "Le point B est-il sur d ?");
  Rat val = radd(radd(rmul(d[0], B.c[0]), rmul(d[1], B.c[1])), d[2]);
  Line s;
  putProd(s, d[0], B.c[0]);
  s.s(" + ");
  putProd(s, d[1], B.c[1]);
  s.s(" + ");
  putRatNeg(s, d[2]);
  s.s(" = ");
  putRat(s, val);
  emit(Kind::Step, s);
  emit(Kind::Result, val.n == 0 ? "L'équation est vérifiée : B ∈ d" : "L'équation n'est pas vérifiée : B n'est pas sur d");
  // Parallèle et perpendiculaire passant par B.
  Rat par[3] = {d[0], d[1], rneg(radd(rmul(d[0], B.c[0]), rmul(d[1], B.c[1])))};
  normalizeLine(par);
  s.init(s.mem, sizeof s.mem);
  s.s("Parallèle à d passant par B : ");
  putLineEq(s, par);
  emit(Kind::Result, s);
  Rat per[3] = {rneg(d[1]), d[0], R(0)};
  per[2] = rneg(radd(rmul(per[0], B.c[0]), rmul(per[1], B.c[1])));
  normalizeLine(per);
  s.init(s.mem, sizeof s.mem);
  s.s("Perpendiculaire à d par B : ");
  putLineEq(s, per);
  emit(Kind::Result, s);
  // Distance de B à d.
  Rat n2 = radd(rmul(d[0], d[0]), rmul(d[1], d[1]));
  Ex dist = exDiv(exRat(rabs(val)), exSqrt(exRat(n2)));
  s.init(s.mem, sizeof s.mem);
  s.s("Distance de B à d = |axB + byB + c|/√(a² + b²) = ");
  putRat(s, rabs(val));
  s.s("/√");
  putRat(s, n2);
  putEq(s, dist, 3);
  emit(Kind::Result, s);
}

}  // namespace

void toolVectors(const char* const f[kMaxFields]) {
  Item* it = v_items;
  for (int i = 0; i < kMaxFields; i++) {
    if (!readItem(f[i], it[i])) return;
  }
  int np = 0, nl = 0, nn = 0;
  const Item *P[3], *L[3], *N[3];
  for (int i = 0; i < kMaxFields; i++) {
    if (it[i].type == Item::Point) P[np++] = &it[i];
    if (it[i].type == Item::Line) L[nl++] = &it[i];
    if (it[i].type == Item::Number) N[nn++] = &it[i];
  }
  if (nn > 1 || (nn == 1 && (np != 1 && np != 2))) {
    fail("Un nombre seul = rayon d'un cercle de centre A (avec le point A)");
    return;
  }
  if (nn == 1 && exSign(N[0]->r) <= 0) {
    fail("Le rayon doit être strictement positif");
    return;
  }
  if (nl == 0) {
    if (np >= 2) {
      points(*P[0], *P[1], np == 3 ? P[2] : nullptr, nn ? N[0] : nullptr);
    } else if (np == 1 && nn == 1) {
      if (P[0]->dim != 2) {
        fail("Cercle : point du plan (2 coordonnées)");
        return;
      }
      circleEq(*P[0], exSq(N[0]->r), "et de rayon r");
    } else {
      fail("Saisir 2 ou 3 points (x ; y), ou une ou deux droites");
    }
    return;
  }
  if (nn) {
    fail("Rayon : seulement avec des points");
    return;
  }
  if (nl == 2 && np == 0) {
    twoLines(L[0]->c, L[1]->c);
  } else if (nl == 1 && np == 1) {
    lineAndPoint(L[0]->c, *P[0]);
  } else if (nl == 1 && np == 0) {
    emit(Kind::Title, "Droite d");
    describeLine(L[0]->c, "d");
    // Intersections avec les axes.
    const Rat* d = L[0]->c;
    Line s;
    if (d[1].n != 0) {
      s.s("Axe des ordonnées : (0 ; ");
      putRat(s, rdiv(rneg(d[2]), d[1]));
      s.c(')');
    }
    if (d[0].n != 0) {
      if (s.n) s.s("   ");
      s.s("Axe des abscisses : (");
      putRat(s, rdiv(rneg(d[2]), d[0]));
      s.s(" ; 0)");
    }
    emit(Kind::Step, s);
  } else {
    fail("Combinaison non prise en charge : 2 droites, ou 1 droite et 1 point");
  }
}

}  // namespace lw::math::p4
