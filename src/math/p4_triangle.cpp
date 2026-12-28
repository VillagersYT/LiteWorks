// Phase 4 : triangles (Pythagore et sa réciproque, trigonométrie dans le
// triangle rectangle, Al-Kashi, loi des sinus, aire, périmètre, Thalès).
//
// Champs : côtés « BC ; AC ; AB » (a, b, c), angles « A ; B ; C » en degrés
// (vide ou « ? » = inconnu), et Thalès « AM ; AB ; AN ; AC ; MN ; BC ».
#include "math/p4_tools.h"

namespace lw::math::p4 {

namespace {

const char* const kSide[3] = {"BC", "AC", "AB"};  // côté opposé au sommet i
const char* const kVertex[3] = {"A", "B", "C"};

struct Tri {
  Ex s[3];
  bool hs[3];
  Ex g[3];  // angles en degrés
  bool hg[3];
  bool givenG[3];
};

Tri t_tri;  // statique : la pile de la calculatrice est petite

// ---------------------------------------------------------------- écriture

void putSq(Str& s, const Ex& x) {
  bool plain = exIsRat(x) && x.a.n >= 0 && (x.a.d == 1 || isDecimalExact(x.a, 6));
  if (!plain) s.c('(');
  putEx(s, x);
  if (!plain) s.c(')');
  s.s("²");
}

void putDeg(Str& s, const Ex& x) {
  if (x.ok)
    putEx(s, x);
  else
    putD(s, x.v, 2);
  s.s("°");
}

const char* fname(char f) { return f == 'c' ? "cos" : (f == 's' ? "sin" : "tan"); }

// ---------------------------------------------------------------- trigonométrie

Ex trigDeg(char f, const Ex& deg) {
  if (exIsRat(deg)) {
    Ex out;
    bool undef = false;
    if (trigExact(f, rdiv(deg.a, R(180)), out, &undef) && !undef) return out;
  }
  double x = deg.v * kPiD / 180;
  double c = dcos(x), s = dsin(x);
  return exApprox(f == 'c' ? c : (f == 's' ? s : s / c));
}

// Angle (degrés) de cosinus / sinus / tangente `ratio` (exact s'il est remarquable).
Ex angleFrom(char f, const Ex& ratio) {
  double r = ratio.v;
  double a = (f == 'c' ? dacos(r) : (f == 's' ? dasin(r) : datan(r))) * 180 / kPiD;
  double n = dround(a);
  if (ratio.ok && dabs(a - n) < 1e-6) {
    int64_t k = (int64_t)n;
    bool tan90 = f == 't' && (k % 180 == 90 || k % 180 == -90);
    if (k % 15 == 0 && !tan90 && exEq(trigDeg(f, exInt(k)), ratio)) return exInt(k);
  }
  return exApprox(a);
}

bool positive(const Ex& x, const char* what) {
  if (exSign(x) <= 0) {
    fail(what);
    return false;
  }
  return true;
}

// ---------------------------------------------------------------- saisie

bool readAngle(Slice sl, Ex& out) {
  Val v;
  if (!parseVal(sl, v, 0, nullptr)) return false;
  if (v.pi == 1) {
    // Saisie en radians (avec π) ou en degrés (° converti en radians).
    out = exIsRat(v.m) ? exRat(rmul(v.m.a, R(180))) : exApprox(v.m.v * 180 / kPiD);
  } else if (v.pi == 0) {
    out = v.rad ? exApprox(v.m.v * 180 / kPiD) : v.m;
  } else {
    fail("Angle non compris");
    return false;
  }
  if (out.v <= 1e-9 || out.v >= 180 - 1e-9) {
    fail("Un angle d'un triangle est entre 0° et 180° (exclus)");
    return false;
  }
  return true;
}

bool readInputs(const char* sides, const char* angles, Tri& t) {
  Slice sl[3];
  for (int i = 0; i < 3; i++) t.hs[i] = t.hg[i] = t.givenG[i] = false;
  int n = splitList(sides, sl, 3);
  if (failed()) return false;
  for (int i = 0; i < n; i++) {
    if (sliceEmpty(sl[i])) continue;
    if (!parseNumber(sl[i], t.s[i], "Longueur : nombre attendu")) return false;
    if (!positive(t.s[i], "Une longueur doit être strictement positive")) return false;
    t.hs[i] = true;
  }
  n = splitList(angles, sl, 3);
  if (failed()) return false;
  for (int i = 0; i < n; i++) {
    if (sliceEmpty(sl[i])) continue;
    if (!readAngle(sl[i], t.g[i])) return false;
    t.hg[i] = t.givenG[i] = true;
  }
  return true;
}

int countOf(const bool* h) { return (int)h[0] + (int)h[1] + (int)h[2]; }

// ---------------------------------------------------------------- aire et périmètre

void perimeterArea(Tri& t, int rightAt) {
  Line l;
  emit(Kind::Title, "Périmètre et aire");
  Ex p = exAdd(exAdd(t.s[0], t.s[1]), t.s[2]);
  l.s("Périmètre = BC + AC + AB");
  putEq(l, p, 2);
  emit(Kind::Result, l);
  Ex area;
  l.init(l.mem, sizeof l.mem);
  if (rightAt >= 0) {
    int i = (rightAt + 1) % 3, j = (rightAt + 2) % 3;
    area = exDiv(exMul(t.s[i], t.s[j]), exInt(2));
    l.s("Aire = ").s(kSide[i]).s(" × ").s(kSide[j]).s(" / 2");
    putEq(l, area, 2);
    emit(Kind::Result, l);
    return;
  }
  bool rational = exIsRat(t.s[0]) && exIsRat(t.s[1]) && exIsRat(t.s[2]);
  if (rational) {
    // Formule de Héron.
    Ex ph = exDiv(p, exInt(2));
    Ex prod = exMul(exMul(ph, exSub(ph, t.s[0])), exMul(exSub(ph, t.s[1]), exSub(ph, t.s[2])));
    if (exIsRat(prod)) {
      l.s("Héron : p = (BC + AC + AB)/2");
      putEq(l, ph, 3);
      emit(Kind::Step, l);
      l.init(l.mem, sizeof l.mem);
      l.s("Aire = √(p(p - BC)(p - AC)(p - AB)) = √(");
      putRat(l, prod.a);
      l.c(')');
      area = exSqrt(prod);
      putEq(l, area, 2);
      emit(Kind::Result, l);
      return;
    }
  }
  // ½ × b × c × sin A, avec l'angle dont le sinus est le plus simple.
  int k = 0;
  for (int i = 0; i < 3; i++)
    if (trigDeg('s', t.g[i]).ok) {
      k = i;
      break;
    }
  int i = (k + 1) % 3, j = (k + 2) % 3;
  Ex sn = trigDeg('s', t.g[k]);
  area = exDiv(exMul(exMul(t.s[i], t.s[j]), sn), exInt(2));
  l.s("Aire = ").s(kSide[i]).s(" × ").s(kSide[j]).s(" × sin ").s(kVertex[k]).s(" / 2");
  putEq(l, area, 2);
  emit(Kind::Result, l);
}

// ---------------------------------------------------------------- triangle rectangle

void rightTriangle(Tri& t, int r) {
  int i = (r + 1) % 3, j = (r + 2) % 3;  // côtés de l'angle droit
  Line l;
  l.s("Triangle ABC rectangle en ").s(kVertex[r]);
  emit(Kind::Title, l);
  l.init(l.mem, sizeof l.mem);
  l.s("Hypoténuse : [").s(kSide[r]).s("], le côté opposé à l'angle droit");
  emit(Kind::Note, l);
  int ns = countOf(t.hs);
  if (ns == 3) {
    Ex sum = exAdd(exSq(t.s[i]), exSq(t.s[j]));
    if (!exEq(exSq(t.s[r]), sum)) {
      fail("Côtés incompatibles avec l'angle droit (Pythagore non vérifié)");
      return;
    }
  } else if (ns == 2) {
    emit(Kind::Title, "Théorème de Pythagore");
    l.init(l.mem, sizeof l.mem);
    l.s(kSide[r]).s("² = ").s(kSide[i]).s("² + ").s(kSide[j]).s("²");
    emit(Kind::Step, l);
    l.init(l.mem, sizeof l.mem);
    int m;
    Ex sq;
    if (!t.hs[r]) {
      m = r;
      sq = exAdd(exSq(t.s[i]), exSq(t.s[j]));
      l.s(kSide[r]).s("² = ");
      putSq(l, t.s[i]);
      l.s(" + ");
      putSq(l, t.s[j]);
      l.s(" = ");
      putEx(l, exSq(t.s[i]));
      l.s(" + ");
      putEx(l, exSq(t.s[j]));
    } else {
      m = t.hs[i] ? j : i;
      int known = m == i ? j : i;
      sq = exSub(exSq(t.s[r]), exSq(t.s[known]));
      l.s(kSide[m]).s("² = ").s(kSide[r]).s("² - ").s(kSide[known]).s("² = ");
      putSq(l, t.s[r]);
      l.s(" - ");
      putSq(l, t.s[known]);
      if (exSign(sq) <= 0) {
        emit(Kind::Step, l);
        fail("L'hypoténuse doit être le plus grand côté");
        return;
      }
    }
    putEq(l, sq, 3);
    emit(Kind::Step, l);
    t.s[m] = exSqrt(sq);
    t.hs[m] = true;
    l.init(l.mem, sizeof l.mem);
    l.s(kSide[m]);
    putEq(l, t.s[m], 2);
    emit(Kind::Result, l);
  } else if (ns == 1) {
    int k = t.hg[i] ? i : (t.hg[j] ? j : -1);  // angle aigu connu
    if (k < 0) {
      fail("Données insuffisantes : 2 côtés, ou 1 côté et 1 angle aigu");
      return;
    }
    int opp = k, adj = k == i ? j : i;
    emit(Kind::Title, "Trigonométrie (triangle rectangle)");
    emit(Kind::Note, "SOH CAH TOA : sin = opp./hyp., cos = adj./hyp., tan = opp./adj.");
    Ex sn = trigDeg('s', t.g[k]), cs = trigDeg('c', t.g[k]), tn = trigDeg('t', t.g[k]);
    const char* A = kVertex[k];
    int knownSide = t.hs[r] ? r : (t.hs[opp] ? opp : adj);
    // Les deux côtés manquants, selon le côté connu.
    for (int pass = 0; pass < 2; pass++) {
      l.init(l.mem, sizeof l.mem);
      int m;
      Ex v;
      char f;
      if (knownSide == r) {  // hypoténuse connue : opp = hyp × sin, adj = hyp × cos
        m = pass == 0 ? opp : adj;
        f = pass == 0 ? 's' : 'c';
        v = exMul(t.s[r], f == 's' ? sn : cs);
        l.s(fname(f)).c(' ').s(A).s(" = ").s(kSide[m]).c('/').s(kSide[r]).s(" donc ").s(kSide[m]).s(" = ");
        putExP(l, t.s[r]);
        l.s(" × ").s(fname(f)).c('(');
      } else if (knownSide == opp) {  // opposé connu : hyp = opp / sin, adj = opp / tan
        m = pass == 0 ? r : adj;
        f = pass == 0 ? 's' : 't';
        v = exDiv(t.s[opp], f == 's' ? sn : tn);
        l.s(fname(f)).c(' ').s(A).s(" = ").s(kSide[opp]).c('/').s(kSide[m]).s(" donc ").s(kSide[m]).s(" = ");
        putExP(l, t.s[opp]);
        l.s(" / ").s(fname(f)).c('(');
      } else {  // adjacent connu : hyp = adj / cos, opp = adj × tan
        m = pass == 0 ? r : opp;
        f = pass == 0 ? 'c' : 't';
        bool div = f == 'c';
        v = div ? exDiv(t.s[adj], cs) : exMul(t.s[adj], tn);
        if (div)
          l.s("cos ").s(A).s(" = ").s(kSide[adj]).c('/').s(kSide[r]);
        else
          l.s("tan ").s(A).s(" = ").s(kSide[opp]).c('/').s(kSide[adj]);
        l.s(" donc ").s(kSide[m]).s(" = ");
        putExP(l, t.s[adj]);
        l.s(div ? " / " : " × ").s(fname(f)).c('(');
      }
      putDeg(l, t.g[k]);
      l.c(')');
      putEq(l, v, 2);
      if (failed()) return;
      emit(Kind::Result, l);
      t.s[m] = v;
      t.hs[m] = true;
    }
  } else {
    fail("Il faut connaître au moins une longueur");
    return;
  }
  // Angles aigus.
  if (!t.hg[i] || !t.hg[j]) {
    emit(Kind::Title, "Angles aigus");
    int k = t.hg[i] ? j : (t.hg[j] ? i : i);
    if (!t.hg[k]) {
      int other = k == i ? j : i;
      Ex ratio = exDiv(t.s[k], t.s[other]);
      Ex ang = angleFrom('t', ratio);
      l.init(l.mem, sizeof l.mem);
      l.s("tan ").s(kVertex[k]).s(" = ").s(kSide[k]).c('/').s(kSide[other]).s(" = ");
      putEx(l, ratio);
      l.s(" donc ").s(kVertex[k]);
      putEqDeg(l, ang, 2);
      emit(Kind::Result, l);
      t.g[k] = ang;
      t.hg[k] = true;
    }
    int o = k == i ? j : i;
    if (!t.hg[o]) {
      t.g[o] = exSub(exInt(90), t.g[k]);
      t.hg[o] = true;
      l.init(l.mem, sizeof l.mem);
      l.s(kVertex[o]).s(" = 90° - ").s(kVertex[k]);
      putEqDeg(l, t.g[o], 2);
      emit(Kind::Result, l);
    }
  }
  perimeterArea(t, r);
}

// ---------------------------------------------------------------- triangle quelconque

// Côté k par Al-Kashi (les deux autres côtés et l'angle k connus).
void alKashiSide(Tri& t, int k) {
  int i = (k + 1) % 3, j = (k + 2) % 3;
  emit(Kind::Title, "Al-Kashi (loi des cosinus)");
  Line l;
  l.s(kSide[k]).s("² = ").s(kSide[i]).s("² + ").s(kSide[j]).s("² - 2 × ").s(kSide[i]).s(" × ").s(kSide[j]);
  l.s(" × cos ").s(kVertex[k]);
  emit(Kind::Step, l);
  Ex cs = trigDeg('c', t.g[k]);
  Ex twoBc = exMul(exInt(2), exMul(t.s[i], t.s[j]));
  Ex sq = exSub(exAdd(exSq(t.s[i]), exSq(t.s[j])), exMul(twoBc, cs));
  l.init(l.mem, sizeof l.mem);
  l.s(kSide[k]).s("² = ");
  putSq(l, t.s[i]);
  l.s(" + ");
  putSq(l, t.s[j]);
  l.s(" - ");
  putExP(l, twoBc);
  l.s(" × cos(");
  putDeg(l, t.g[k]);
  l.c(')');
  putEq(l, sq, 3);
  emit(Kind::Step, l);
  if (exSign(sq) <= 0) {
    fail("Aucun triangle ne correspond à ces données");
    return;
  }
  t.s[k] = exSqrt(sq);
  if (!t.s[k].ok && sq.ok) {
    // a² = p + q√d : pas de racine simple, valeur approchée.
    t.s[k] = exApprox(dsqrt(sq.v));
  }
  t.hs[k] = true;
  l.init(l.mem, sizeof l.mem);
  l.s(kSide[k]);
  putEq(l, t.s[k], 2);
  emit(Kind::Result, l);
}

// Angles inconnus (ou vérification des angles donnés) par Al-Kashi.
void alKashiAngles(Tri& t) {
  bool title = false;
  for (int k = 0; k < 3; k++) {
    int i = (k + 1) % 3, j = (k + 2) % 3;
    Ex num = exSub(exAdd(exSq(t.s[i]), exSq(t.s[j])), exSq(t.s[k]));
    Ex den = exMul(exInt(2), exMul(t.s[i], t.s[j]));
    Ex cs = exDiv(num, den);
    Ex ang = angleFrom('c', cs);
    if (t.hg[k]) {
      if (dabs(ang.v - t.g[k].v) > 0.01) {
        fail("Données incohérentes : les angles ne correspondent pas aux côtés");
        return;
      }
      continue;
    }
    if (!title) {
      emit(Kind::Title, "Angles (Al-Kashi)");
      Line n;
      n.s("cos A = (AC² + AB² - BC²)/(2 × AC × AB), de même pour B et C");
      emit(Kind::Note, n);
      title = true;
    }
    Line l;
    l.s("cos ").s(kVertex[k]).s(" = (");
    putEx(l, exSq(t.s[i]));
    l.s(" + ");
    putEx(l, exSq(t.s[j]));
    l.s(" - ");
    putEx(l, exSq(t.s[k]));
    l.s(")/");
    bool plain = exIsRat(den) && rint(den.a) && den.a.n > 0;
    if (!plain) l.c('(');
    putEx(l, den);
    if (!plain) l.c(')');
    putEq(l, cs, 4);
    emit(Kind::Step, l);
    l.init(l.mem, sizeof l.mem);
    l.s(kVertex[k]);
    putEqDeg(l, ang, 2);
    emit(Kind::Result, l);
    t.g[k] = ang;
    t.hg[k] = true;
  }
}

// Trois côtés : inégalité triangulaire, réciproque de Pythagore. Renvoie
// l'angle droit éventuel.
int threeSides(Tri& t) {
  int L = 0;
  for (int i = 1; i < 3; i++)
    if (t.s[i].v > t.s[L].v) L = i;
  int i = (L + 1) % 3, j = (L + 2) % 3;
  Ex other = exAdd(t.s[i], t.s[j]);
  Line l;
  if (exEq(t.s[L], other)) {
    l.s(kSide[L]).s(" = ").s(kSide[i]).s(" + ").s(kSide[j]).s(" : triangle aplati (points alignés)");
    emit(Kind::Step, l);
    fail("Triangle aplati : A, B et C sont alignés");
    return -1;
  }
  if (t.s[L].v > other.v) {
    fail("Pas de triangle : le plus grand côté dépasse la somme des deux autres");
    return -1;
  }
  emit(Kind::Title, "Est-il rectangle ? (Pythagore)");
  l.s("Plus grand côté : [").s(kSide[L]).s("] ; ").s(kSide[L]).s("² = ");
  Ex big = exSq(t.s[L]);
  putEx(l, big);
  emit(Kind::Step, l);
  Ex sum = exAdd(exSq(t.s[i]), exSq(t.s[j]));
  l.init(l.mem, sizeof l.mem);
  l.s(kSide[i]).s("² + ").s(kSide[j]).s("² = ");
  putEx(l, exSq(t.s[i]));
  l.s(" + ");
  putEx(l, exSq(t.s[j]));
  putEq(l, sum, 3);
  emit(Kind::Step, l);
  l.init(l.mem, sizeof l.mem);
  bool exact = big.ok && sum.ok;
  bool right = exact && exEq(big, sum);
  if (!exact && exEq(big, sum)) {
    l.s(kSide[L]).s("² ≈ ").s(kSide[i]).s("² + ").s(kSide[j]).s("² : valeurs trop grandes pour conclure exactement");
    emit(Kind::Result, l);
    return -1;
  }
  if (right) {
    l.s("Égalité : d'après la réciproque du théorème de Pythagore, ABC est rectangle en ").s(kVertex[L]);
  } else {
    l.s(kSide[L]).s("² ≠ ").s(kSide[i]).s("² + ").s(kSide[j]).s("² : d'après la contraposée du théorème de ");
    l.s("Pythagore, ABC n'est pas rectangle");
  }
  emit(Kind::Result, l);
  return right ? L : -1;
}

// Loi des sinus : côtés manquants quand les trois angles sont connus.
void sineSides(Tri& t, bool title) {
  int k = 0;
  while (!t.hs[k]) k++;
  if (title) {
    emit(Kind::Title, "Loi des sinus");
    emit(Kind::Note, "BC/sin A = AC/sin B = AB/sin C");
  }
  Ex ratio = exDiv(t.s[k], trigDeg('s', t.g[k]));
  for (int m = 0; m < 3; m++) {
    if (t.hs[m]) continue;
    Ex v = exMul(ratio, trigDeg('s', t.g[m]));
    Line l;
    l.s(kSide[m]).s(" = ").s(kSide[k]).s(" × sin ").s(kVertex[m]).s(" / sin ").s(kVertex[k]).s(" = ");
    putExP(l, t.s[k]);
    l.s(" × sin(");
    putDeg(l, t.g[m]);
    l.s(")/sin(");
    putDeg(l, t.g[k]);
    l.c(')');
    putEq(l, v, 2);
    emit(Kind::Result, l);
    t.s[m] = v;
    t.hs[m] = true;
  }
}

// Deux côtés et un angle opposé à l'un d'eux (cas ambigu).
bool sineAngle(Tri& t, int k, int m) {
  // Angle k et côté k connus, côté m connu : sin(angle m) = côté m × sin(k) / côté k.
  emit(Kind::Title, "Loi des sinus");
  emit(Kind::Note, "BC/sin A = AC/sin B = AB/sin C");
  Ex sn = exDiv(exMul(t.s[m], trigDeg('s', t.g[k])), t.s[k]);
  Line l;
  l.s("sin ").s(kVertex[m]).s(" = ").s(kSide[m]).s(" × sin ").s(kVertex[k]).s(" / ").s(kSide[k]);
  putEq(l, sn, 4);
  emit(Kind::Step, l);
  if (sn.v > 1 + 1e-12) {
    fail("Aucun triangle : le sinus calculé dépasse 1");
    return false;
  }
  Ex a1 = angleFrom('s', sn);
  Ex a2 = exSub(exInt(180), a1);
  bool two = a2.v - a1.v > 1e-9 && t.g[k].v + a2.v < 180 - 1e-9;
  bool one = t.g[k].v + a1.v < 180 - 1e-9;
  if (!one) {
    fail("Aucun triangle ne correspond à ces données");
    return false;
  }
  l.init(l.mem, sizeof l.mem);
  l.s(kVertex[m]);
  putEqDeg(l, a1, 2);
  emit(Kind::Result, l);
  if (two) {
    l.init(l.mem, sizeof l.mem);
    l.s("Deux triangles possibles : ").s(kVertex[m]).s(" ≈ ");
    putD(l, a1.v, 2);
    l.s("° ou ");
    putD(l, a2.v, 2);
    l.s("° (suite avec le 1er)");
    emit(Kind::Note, l);
  }
  t.g[m] = a1;
  t.hg[m] = true;
  int o = 3 - k - m;
  t.g[o] = exSub(exSub(exInt(180), t.g[k]), a1);
  t.hg[o] = true;
  l.init(l.mem, sizeof l.mem);
  l.s(kVertex[o]).s(" = 180° - ").s(kVertex[k]).s(" - ").s(kVertex[m]);
  putEqDeg(l, t.g[o], 2);
  emit(Kind::Result, l);
  return true;
}

void triangle(const char* sides, const char* angles) {
  Tri& t = t_tri;
  if (!readInputs(sides, angles, t)) return;
  int na = countOf(t.hg), ns = countOf(t.hs);
  if (ns == 0 && na == 0) {
    fail("Saisir des côtés et/ou des angles (vide ou ? = inconnu)");
    return;
  }
  Line l;
  if (na == 2) {
    int k = !t.hg[0] ? 0 : (!t.hg[1] ? 1 : 2);
    int i = (k + 1) % 3, j = (k + 2) % 3;
    Ex g = exSub(exSub(exInt(180), t.g[i]), t.g[j]);
    l.s(kVertex[k]).s(" = 180° - ");
    putDeg(l, t.g[i]);
    l.s(" - ");
    putDeg(l, t.g[j]);
    putEqDeg(l, g, 2);
    emit(Kind::Step, l);
    if (g.v <= 1e-9) {
      fail("La somme de deux angles doit être inférieure à 180°");
      return;
    }
    t.g[k] = g;
    t.hg[k] = true;
    na = 3;
  } else if (na == 3) {
    Ex sum = exAdd(exAdd(t.g[0], t.g[1]), t.g[2]);
    if (!exEq(sum, exInt(180))) {
      fail("La somme des angles d'un triangle vaut 180°");
      return;
    }
  }
  int right = -1;
  for (int k = 0; k < 3; k++)
    if (t.hg[k] && exEq(t.g[k], exInt(90))) right = k;
  if (right >= 0) {
    rightTriangle(t, right);
    return;
  }
  if (ns == 0) {
    fail("Il faut connaître au moins une longueur");
    return;
  }
  if (ns == 3) {
    int r = threeSides(t);
    if (failed()) return;
    if (r >= 0) {
      bool hadAngles = false;
      for (int k = 0; k < 3; k++) hadAngles = hadAngles || t.hg[k];
      if (!hadAngles) {
        // Rectangle : la trigonométrie du triangle rectangle suffit.
        t.g[r] = exInt(90);
        t.hg[r] = true;
        rightTriangle(t, r);
        return;
      }
    }
    alKashiAngles(t);
  } else if (na == 3) {
    sineSides(t, true);
  } else if (ns == 2) {
    int k = !t.hs[0] ? 0 : (!t.hs[1] ? 1 : 2);  // côté inconnu
    int i = (k + 1) % 3, j = (k + 2) % 3;
    if (t.hg[k]) {
      alKashiSide(t, k);
      if (failed()) return;
      alKashiAngles(t);
    } else if (t.hg[i] || t.hg[j]) {
      int a = t.hg[i] ? i : j;
      if (!sineAngle(t, a, a == i ? j : i)) return;
      sineSides(t, false);
    } else {
      fail("Données insuffisantes : ajouter un angle");
      return;
    }
  } else {
    fail("Données insuffisantes : 3 côtés, 2 côtés et 1 angle, ou 1 côté et 2 angles");
    return;
  }
  if (failed()) return;
  perimeterArea(t, -1);
}

// ---------------------------------------------------------------- Thalès

const char* const kThales[6] = {"AM", "AB", "AN", "AC", "MN", "BC"};

void putRatio(Str& s, int p) { s.s(kThales[2 * p]).c('/').s(kThales[2 * p + 1]); }

// « 2/5 = 0,4 », « 3/7 ≈ 0,4286 », « 3/7,5 = 0,4 ».
void putQuot(Str& s, const Ex& n, const Ex& d, const Ex& r) {
  putEx(s, n);
  s.c('/');
  putEx(s, d);
  bool same = exIsRat(n) && exIsRat(d) && rint(n.a) && rint(d.a) && exIsRat(r) && r.a.n == n.a.n && r.a.d == d.a.n;
  if (!same) {
    putEq(s, r, 4);
  } else if (r.a.d != 1 && isDecimalExact(r.a, 6)) {
    s.s(" = ");
    putVal(s, r.a);
  } else if (r.a.d != 1) {
    s.s(" ≈ ");
    putD(s, r.v, 4);
  }
}

void thales(const char* input) {
  Slice sl[6];
  Ex v[6];
  bool h[6];
  int n = splitList(input, sl, 6);
  if (failed()) return;
  for (int i = 0; i < 6; i++) {
    h[i] = i < n && !sliceEmpty(sl[i]);
    if (!h[i]) continue;
    if (!parseNumber(sl[i], v[i], "Longueur : nombre attendu")) return;
    if (!positive(v[i], "Une longueur doit être strictement positive")) return;
  }
  emit(Kind::Title, "Théorème de Thalès");
  emit(Kind::Note, "M sur (AB), N sur (AC) : si (MN) ∥ (BC), AM/AB = AN/AC = MN/BC");
  bool full[3];
  int first = -1;
  for (int p = 0; p < 3; p++) {
    full[p] = h[2 * p] && h[2 * p + 1];
    if (full[p] && first < 0) first = p;
  }
  if (first < 0) {
    fail("Thalès : il faut un rapport complet (ex. AM et AB)");
    return;
  }
  Line l;
  if (full[0] && full[1]) {
    Ex r0 = exDiv(v[0], v[1]), r1 = exDiv(v[2], v[3]);
    emit(Kind::Title, "Réciproque : (MN) ∥ (BC) ?");
    l.s("AM/AB = ");
    putQuot(l, v[0], v[1], r0);
    emit(Kind::Step, l);
    l.init(l.mem, sizeof l.mem);
    l.s("AN/AC = ");
    putQuot(l, v[2], v[3], r1);
    emit(Kind::Step, l);
    l.init(l.mem, sizeof l.mem);
    if (!exEq(r0, r1)) {
      l.s("AM/AB ≠ AN/AC : d'après la contraposée du théorème de Thalès, (MN) et (BC) ne sont pas parallèles");
      emit(Kind::Result, l);
      return;
    }
    l.s("AM/AB = AN/AC : d'après la réciproque du théorème de Thalès, (MN) ∥ (BC)");
    emit(Kind::Result, l);
    emit(Kind::Note, "(A, M, B et A, N, C alignés dans le même ordre)");
  }
  Ex k = exDiv(v[2 * first], v[2 * first + 1]);
  l.init(l.mem, sizeof l.mem);
  l.s("Rapport : ");
  putRatio(l, first);
  l.s(" = ");
  putQuot(l, v[2 * first], v[2 * first + 1], k);
  emit(Kind::Step, l);
  bool computed = false;
  for (int p = 0; p < 3; p++) {
    if (p == first) continue;
    int sm = 2 * p, bg = 2 * p + 1;
    int fs = 2 * first, fb = 2 * first + 1;
    l.init(l.mem, sizeof l.mem);
    if (full[p]) {
      Ex r = exDiv(v[sm], v[bg]);
      if (!exEq(r, k)) {
        putRatio(l, p);
        l.s(" ≠ ");
        putRatio(l, first);
        l.s(" : données incompatibles avec (MN) ∥ (BC)");
        emit(Kind::Result, l);
        return;
      }
      continue;
    }
    if (!h[sm] && !h[bg]) {
      if (p == 2) emit(Kind::Note, "MN et BC inconnus : donner l'une des deux longueurs");
      continue;
    }
    l.s(kThales[sm]).c('/').s(kThales[bg]).s(" = ");
    putRatio(l, first);
    l.s(" donc ");
    Ex res;
    int m;
    if (!h[sm]) {  // petit côté = grand × fs / fb
      m = sm;
      res = exDiv(exMul(v[bg], v[fs]), v[fb]);
      l.s(kThales[sm]).s(" = ").s(kThales[bg]).s(" × ").s(kThales[fs]).s(" / ").s(kThales[fb]).s(" = ");
      putEx(l, v[bg]);
      l.s(" × ");
      putEx(l, v[fs]);
    } else {  // grand côté = petit × fb / fs
      m = bg;
      res = exDiv(exMul(v[sm], v[fb]), v[fs]);
      l.s(kThales[bg]).s(" = ").s(kThales[sm]).s(" × ").s(kThales[fb]).s(" / ").s(kThales[fs]).s(" = ");
      putEx(l, v[sm]);
      l.s(" × ");
      putEx(l, v[fb]);
    }
    l.s(" / ");
    putEx(l, v[m == sm ? fb : fs]);
    emit(Kind::Step, l);
    l.init(l.mem, sizeof l.mem);
    l.s(kThales[m]);
    putEq(l, res, 2);
    emit(Kind::Result, l);
    computed = true;
  }
  if (!computed && !(full[0] && full[1])) {
    bool allFull = full[0] && full[1] && full[2];
    if (!allFull) fail("Thalès : il manque une longueur dans un 2e rapport");
  }
  if (!computed && full[0] && full[1] && full[2]) emit(Kind::Result, "Les trois rapports sont égaux");
}

}  // namespace

void toolTriangle(const char* const f[kMaxFields]) {
  bool sides = !sliceEmpty({f[0], (int)__builtin_strlen(f[0])});
  bool angles = !sliceEmpty({f[1], (int)__builtin_strlen(f[1])});
  bool th = !sliceEmpty({f[2], (int)__builtin_strlen(f[2])});
  if (th) {
    if (sides || angles) emit(Kind::Note, "Thalès : les champs côtés et angles sont ignorés");
    thales(f[2]);
    return;
  }
  triangle(f[0], f[1]);
}

}  // namespace lw::math::p4
