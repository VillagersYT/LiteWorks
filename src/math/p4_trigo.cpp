// Phase 4 : trigonométrie (valeurs exactes, angles associés, conversion
// degrés / radians, mesure principale, équations cos(ax + b) = k…).
#include "math/p4_tools.h"

namespace lw::math::p4 {

namespace {

const char* fname(char f) { return f == 'c' ? "cos" : (f == 's' ? "sin" : "tan"); }

// Angle r·π affiché dans l'unité de la saisie.
void putAngle(Str& s, Rat r, bool deg) {
  if (deg) {
    putVal(s, rmul(r, R(180)));
    s.s("°");
  } else {
    putPi(s, r);
  }
}

// Période en unités de π : « 2kπ », « kπ », « 2kπ/3 ».
void putPeriod(Str& s, Rat p) {
  if (p.n != 1) s.i(p.n);
  s.s("kπ");
  if (p.d != 1) s.c('/').i(p.d);
}

// « x = π/3 + 2kπ ».
void putFamily(Str& s, const char* var, Rat c, Rat period) {
  s.s(var).s(" = ");
  if (c.n != 0) {
    putPi(s, c);
    s.s(" + ");
  }
  putPeriod(s, period);
}

// « 2x + π/3 ».
void putArg(Str& s, const TrigAtom& t) {
  putLin(s, t.a, "x", true);
  if (t.b.n != 0) {
    s.s(t.b.n < 0 ? " - " : " + ");
    putPi(s, rabs(t.b));
  }
}

// ---------------------------------------------------------------- angle

void approxAngle(double rad, char focus) {
  Line l;
  l.s("Angle de ");
  putD(l, rad, 4);
  l.s(" rad ≈ ");
  putD(l, rad * 180 / kPiD, 2);
  l.s("°");
  emit(Kind::Title, l);
  emit(Kind::Note, "Angle non remarquable : valeurs approchées");
  for (int i = 0; i < 3; i++) {
    char f = "cst"[i];
    if (focus && f != focus) continue;
    l.init(l.mem, sizeof l.mem);
    double c = dcos(rad), s = dsin(rad);
    l.s(fname(f)).c('(');
    putD(l, rad, 4);
    l.s(" rad) ≈ ");
    if (f == 't' && dabs(c) < 1e-12) {
      l.init(l.mem, sizeof l.mem);
      l.s("tan n'est pas définie (cos = 0)");
    } else {
      putD(l, f == 'c' ? c : (f == 's' ? s : s / c), 4);
    }
    emit(Kind::Result, l);
  }
}

void angleAnalysis(Slice sl, char focus) {
  Val v;
  if (!parseVal(sl, v, 0, nullptr)) return;
  if (v.trig) {
    fail("Angle attendu (ex. 5pi/6 ou 150)");
    return;
  }
  bool deg;
  Rat r;
  if (v.pi == 1 && exIsRat(v.m)) {
    r = v.m.a;
    deg = v.deg;
  } else if (v.pi == 0 && !v.rad && exIsRat(v.m)) {
    r = rdiv(v.m.a, R(180));  // nombre seul : degrés
    deg = true;
  } else if (v.pi == 0 && v.m.a.n == 0 && v.m.ok) {
    r = R(0);
    deg = false;
  } else {
    approxAngle(v.m.v, focus);
    return;
  }
  if (failed()) return;
  Line l;
  // Titre et conversion.
  l.s("Angle ");
  putAngle(l, r, deg);
  if (!deg) l.s(" rad");
  emit(Kind::Title, l);
  l.init(l.mem, sizeof l.mem);
  Rat dg = rmul(r, R(180));
  if (deg) {
    putVal(l, dg);
    l.s("° = ");
    putValP(l, dg);
    l.s(" × π/180 rad = ");
    putPi(l, r);
    l.s(" rad");
  } else {
    putPi(l, r);
    l.s(" rad = ");
    putPi(l, r);
    l.s(" × 180°/π = ");
    putVal(l, dg);
    l.s("°");
  }
  emit(Kind::Step, l);
  if (failed()) return;
  // Mesure principale.
  int64_t k;
  Rat p = principal(r, &k);
  if (failed()) return;
  l.init(l.mem, sizeof l.mem);
  if (k != 0) {
    putAngle(l, r, deg);
    l.s(" = ");
    putAngle(l, p, deg);
    if (k == 1 || k == -1) {
      l.s(k > 0 ? " + " : " - ");
    } else {
      l.s(k > 0 ? " + " : " - ").i(k > 0 ? k : -k).s(" × ");
    }
    l.s(deg ? "360°" : "2π");
    emit(Kind::Step, l);
    l.init(l.mem, sizeof l.mem);
    l.s("Mesure principale : ");
    putAngle(l, p, deg);
    if (deg) {
      l.s(" = ");
      putPi(l, p);
      l.s(" rad");
    }
    emit(Kind::Result, l);
  } else {
    l.s("Mesure principale : ");
    putAngle(l, p, deg);
    l.s(deg ? " (dans ]-180° ; 180°])" : " (dans ]-π ; π])");
    emit(Kind::Note, l);
  }
  Ex probe;
  if (!trigExact('c', p, probe, nullptr)) {
    emit(Kind::Note, "Angle non remarquable : valeurs approchées");
    for (int i = 0; i < 3; i++) {
      char f = "cst"[i];
      if (focus && f != focus) continue;
      double x = rdouble(p) * kPiD, c = dcos(x), s = dsin(x);
      l.init(l.mem, sizeof l.mem);
      l.s(fname(f)).c('(');
      putAngle(l, r, deg);
      l.s(") ≈ ");
      putD(l, f == 'c' ? c : (f == 's' ? s : s / c), 4);
      emit(Kind::Result, l);
    }
    return;
  }
  // Angle associé : p = π - α, -α ou α - π, avec α dans [0 ; π/2].
  const Rat half = makeRat(1, 2);
  Rat alpha = p;
  int sc = 1, ss = 1;
  bool axis = p.n == 0 || req(p, half) || req(p, R(1)) || req(p, rneg(half));
  l.init(l.mem, sizeof l.mem);
  if (axis) {
    emit(Kind::Note, "Point sur un axe du cercle trigonométrique");
  } else if (rcmp(p, half) > 0) {
    alpha = rsub(R(1), p);
    sc = -1;
    putAngle(l, p, deg);
    l.s(" = ").s(deg ? "180°" : "π").s(" - ");
    putAngle(l, alpha, deg);
    emit(Kind::Step, l);
    emit(Kind::Note, "cos(π - α) = -cos α ; sin(π - α) = sin α ; tan(π - α) = -tan α");
  } else if (p.n < 0 && rcmp(p, rneg(half)) > 0) {
    alpha = rneg(p);
    ss = -1;
    putAngle(l, p, deg);
    l.s(" = -(");
    putAngle(l, alpha, deg);
    l.c(')');
    emit(Kind::Step, l);
    emit(Kind::Note, "cos(-α) = cos α ; sin(-α) = -sin α ; tan(-α) = -tan α");
  } else if (p.n < 0) {
    alpha = radd(R(1), p);
    sc = ss = -1;
    putAngle(l, p, deg);
    l.s(" = ");
    putAngle(l, alpha, deg);
    l.s(deg ? " - 180°" : " - π");
    emit(Kind::Step, l);
    emit(Kind::Note, "cos(α - π) = -cos α ; sin(α - π) = -sin α ; tan(α - π) = tan α");
  }
  bool reduced = !axis && !req(alpha, p);
  Ex vals[3];
  bool undef[3];
  for (int i = 0; i < 3; i++) {
    char f = "cst"[i];
    trigExact(f, p, vals[i], &undef[i]);
    if (focus && f != focus) continue;
    l.init(l.mem, sizeof l.mem);
    l.s(fname(f)).c('(');
    putAngle(l, r, deg);
    l.c(')');
    if (undef[i]) {
      l.s(" n'existe pas (cos = 0)");
      emit(Kind::Result, l);
      continue;
    }
    if (k != 0) {
      l.s(" = ").s(fname(f)).c('(');
      putAngle(l, p, deg);
      l.c(')');
    }
    if (reduced) {
      int sign = f == 'c' ? sc : (f == 's' ? ss : sc * ss);
      l.s(sign < 0 ? " = -" : " = ").s(fname(f)).c('(');
      putAngle(l, alpha, deg);
      l.c(')');
    }
    putEq(l, vals[i], 3);
    emit(Kind::Result, l);
  }
  if (!focus) {
    l.init(l.mem, sizeof l.mem);
    l.s("Point du cercle trigonométrique : M(");
    putEx(l, vals[0]);
    l.s(" ; ");
    putEx(l, vals[1]);
    l.c(')');
    emit(Kind::Step, l);
  }
}

// ---------------------------------------------------------------- équations

struct Fam {
  Rat c;  // en unités de π
  double cv;
};

// Solutions dans l'intervalle [lo ; hi] (bornes exclues si open*), triées.
void listIn(Line& l, const Fam* fam, int nf, Rat period, bool exact, Rat lo, bool openLo, Rat hi, bool openHi) {
  constexpr int kMax = 12;
  Rat sol[kMax + 1];
  double solD[kMax + 1];
  int n = 0;
  bool more = false;
  double P = rdouble(period), L = rdouble(lo), H = rdouble(hi);
  for (int f = 0; f < nf; f++) {
    double c = exact ? rdouble(fam[f].c) : fam[f].cv;
    double kmin = dround((L - c) / P) - 1, kmax = dround((H - c) / P) + 1;
    if (kmax - kmin > 400) {
      more = true;
      kmax = kmin + 400;
    }
    for (double kk = kmin; kk <= kmax; kk++) {
      int64_t k = (int64_t)kk;
      Rat x = R(0);
      double xd;
      bool in;
      if (exact) {
        x = radd(fam[f].c, rmul(R(k), period));
        if (failed()) return;
        int cl = rcmp(x, lo), ch = rcmp(x, hi);
        in = (openLo ? cl > 0 : cl >= 0) && (openHi ? ch < 0 : ch <= 0);
        xd = rdouble(x);
      } else {
        xd = c + (double)k * P;
        in = (openLo ? xd > L + 1e-12 : xd >= L - 1e-12) && (openHi ? xd < H - 1e-12 : xd <= H + 1e-12);
      }
      if (!in) continue;
      bool dup = false;
      for (int i = 0; i < n; i++) dup = dup || dabs(solD[i] - xd) < 1e-12;
      if (dup) continue;
      if (n >= kMax) {
        more = true;
        continue;
      }
      // Insertion triée.
      int pos = n;
      while (pos > 0 && solD[pos - 1] > xd) {
        sol[pos] = sol[pos - 1];
        solD[pos] = solD[pos - 1];
        pos--;
      }
      sol[pos] = x;
      solD[pos] = xd;
      n++;
    }
  }
  if (n == 0) {
    l.s("S = ∅");
    return;
  }
  l.s(exact ? "S = {" : "S ≈ {");
  for (int i = 0; i < n; i++) {
    if (i && l.n > 80) {
      more = true;
      break;
    }
    if (i) l.s(" ; ");
    if (exact)
      putPi(l, sol[i]);
    else
      putD(l, solD[i] * kPiD, 3);
  }
  if (more) l.s(" ; …");
  l.c('}');
}

void equation(Slice lhs, Slice rhs) {
  TrigAtom ta, tb;
  Val a, b;
  if (!parseVal(lhs, a, kAllowTrig, &ta)) return;
  if (!parseVal(rhs, b, kAllowTrig, &tb)) return;
  if (ta.f && tb.f) {
    fail("Un seul cos, sin ou tan de x est accepté");
    return;
  }
  TrigAtom t = ta.f ? ta : tb;
  if (!t.f || a.lin == 'x' || b.lin == 'x') {
    fail("Équation attendue : cos(x), sin(x) ou tan(x) = nombre");
    return;
  }
  // a - b = m + l·T = 0.
  Ex m = exSub(a.m, b.m), lc = exSub(a.l, b.l);
  int mpi = exIsZero(a.m) ? b.pi : a.pi;
  if (!exIsZero(m) && mpi != 0) {
    fail("Valeur attendue sans π (ex. cos(x) = 1/2)");
    return;
  }
  if (exIsZero(lc)) {
    fail("Le terme en cos, sin ou tan s'élimine");
    return;
  }
  if (t.a.n == 0) {
    fail("Argument attendu : ax + b avec a non nul");
    return;
  }
  Ex k = exDiv(exNeg(m), lc);
  if (failed()) return;
  char f = t.f;
  Line l;
  l.s("Équation ").s(fname(f)).c('(');
  putArg(l, t);
  l.s(") = ");
  putEx(l, k);
  emit(Kind::Title, l);
  bool simpleArg = rone(t.a) && t.b.n == 0;
  if ((f == 'c' || f == 's') && dabs(k.v) > 1 + 1e-12) {
    l.init(l.mem, sizeof l.mem);
    l.s("Pas de solution : -1 ≤ ").s(fname(f)).s(" ≤ 1, S = ∅");
    emit(Kind::Result, l);
    return;
  }
  // α remarquable : cos dans [0 ; π], sin dans [-π/2 ; π/2], tan dans ]-π/2 ; π/2[.
  static const int8_t kNum[] = {0, 1, 1, 1, 1, 2, 3, 3, 5, 1, -1, -1, -1, -1};
  static const int8_t kDen[] = {1, 6, 4, 3, 2, 3, 4, 4, 6, 1, 6, 4, 3, 2};
  bool exact = false;
  Rat alpha = R(0);
  if (k.ok) {
    for (int i = 0; i < (int)sizeof kNum && !exact; i++) {
      Rat c = makeRat(kNum[i], kDen[i]);
      double cd = rdouble(c);
      bool range = f == 'c' ? (cd >= 0 && cd <= 1) : (f == 's' ? (cd >= -0.5 && cd <= 0.5) : (cd > -0.5 && cd < 0.5));
      if (!range) continue;
      Ex e;
      bool undef = false;
      if (trigExact(f, c, e, &undef) && !undef && exEq(e, k)) {
        exact = true;
        alpha = c;
      }
    }
  }
  double alphaD = (f == 'c' ? dacos(k.v) : (f == 's' ? dasin(k.v) : datan(k.v))) / kPiD;
  l.init(l.mem, sizeof l.mem);
  if (exact) {
    putEx(l, k);
    l.s(" = ").s(fname(f)).c('(');
    putPi(l, alpha);
    l.s(") donc ").s(fname(f)).c('(');
    putArg(l, t);
    l.s(") = ").s(fname(f)).c('(');
    putPi(l, alpha);
    l.c(')');
  } else {
    l.s("Valeur non remarquable : α = ").s(f == 'c' ? "arccos(" : (f == 's' ? "arcsin(" : "arctan("));
    putEx(l, k);
    l.s(") ≈ ");
    putD(l, alphaD * kPiD, 4);
    l.s(" rad");
  }
  emit(Kind::Step, l);
  if (f == 'c')
    emit(Kind::Note, "cos u = cos α ⇔ u = α + 2kπ ou u = -α + 2kπ (k ∈ ℤ)");
  else if (f == 's')
    emit(Kind::Note, "sin u = sin α ⇔ u = α + 2kπ ou u = π - α + 2kπ (k ∈ ℤ)");
  else
    emit(Kind::Note, "tan u = tan α ⇔ u = α + kπ (k ∈ ℤ)");
  // Familles pour u, puis pour x = (u - b)/a.
  Fam fam[2];
  int nf = 1;
  Rat period = f == 't' ? R(1) : R(2);
  fam[0] = {alpha, alphaD};
  if (f == 'c') {
    fam[1] = {rneg(alpha), -alphaD};
    nf = 2;
  } else if (f == 's') {
    fam[1] = {rsub(R(1), alpha), 1 - alphaD};
    nf = 2;
  }
  // Familles confondues (α = 0, π, ±π/2) ou décalées d'une demi-période.
  if (nf == 2) {
    double diff = (fam[0].cv - fam[1].cv) / rdouble(period);
    double frac = diff - dround(diff);
    if (dabs(frac) < 1e-12) {
      nf = 1;
    } else if (dabs(dabs(frac) - 0.5) < 1e-12) {
      nf = 1;
      period = rdiv(period, R(2));
    }
  }
  if (!simpleArg) {
    l.init(l.mem, sizeof l.mem);
    for (int i = 0; i < nf; i++) {
      if (i) l.s(" ou ");
      putArg(l, t);
      l.s(" = ");
      if (exact) {
        if (fam[i].c.n != 0) {
          putPi(l, fam[i].c);
          l.s(" + ");
        }
      } else {
        putD(l, fam[i].cv * kPiD, 4);
        l.s(" + ");
      }
      putPeriod(l, period);
    }
    emit(Kind::Step, l);
  }
  // x = (u - b)/a : décalage puis division.
  Rat pa = rdiv(period, rabs(t.a));
  for (int i = 0; i < nf; i++) {
    fam[i].c = rdiv(rsub(fam[i].c, t.b), t.a);
    fam[i].cv = (fam[i].cv - rdouble(t.b)) / rdouble(t.a);
  }
  if (failed()) return;
  l.init(l.mem, sizeof l.mem);
  for (int i = 0; i < nf; i++) {
    if (i) l.s(" ou ");
    if (exact) {
      putFamily(l, "x", fam[i].c, pa);
    } else {
      l.s("x ≈ ");
      putD(l, fam[i].cv * kPiD, 4);
      l.s(" + ");
      putPeriod(l, pa);
    }
  }
  l.s(" (k ∈ ℤ)");
  emit(Kind::Result, l);
  l.init(l.mem, sizeof l.mem);
  l.s("Dans ]-π ; π] : ");
  listIn(l, fam, nf, pa, exact, R(-1), true, R(1), false);
  emit(Kind::Result, l);
  l.init(l.mem, sizeof l.mem);
  l.s("Dans [0 ; 2π[ : ");
  listIn(l, fam, nf, pa, exact, R(0), false, R(2), true);
  emit(Kind::Result, l);
}

// Saisie « f(…) » entière ? Renvoie l'argument.
bool singleCall(Slice s, char* f, Slice* arg) {
  const char* names[3] = {"cos(", "sin(", "tan("};
  for (int i = 0; i < 3; i++) {
    const char* w = names[i];
    int j = 0;
    while (w[j] && j < s.n && s.p[j] == w[j]) j++;
    if (w[j]) continue;
    // Parenthèse fermante correspondante = dernier caractère ?
    int depth = 1, q = 4;
    for (; q < s.n && depth > 0; q++) {
      if (s.p[q] == '(') depth++;
      if (s.p[q] == ')') depth--;
    }
    if (depth != 0 || q != s.n) return false;
    *f = "cst"[i];
    *arg = {s.p + 4, s.n - 5};
    return true;
  }
  return false;
}

}  // namespace

void toolTrigo(const char* input) {
  Slice s = {input, (int)__builtin_strlen(input)};
  while (s.n > 0 && s.p[0] == ' ') {
    s.p++;
    s.n--;
  }
  while (s.n > 0 && s.p[s.n - 1] == ' ') s.n--;
  if (s.n == 0) {
    fail("Saisir un angle (5pi/6, 150) ou une équation (cos(x)=1/2)");
    return;
  }
  int eq = -1;
  for (int i = 0; i < s.n; i++) {
    char c = s.p[i];
    if (c == '<' || c == '>' || c == kLessEqual || c == kGreaterEqual) {
      fail("Inéquations trigonométriques non traitées : résoudre l'équation associée");
      return;
    }
    if (c == '=') {
      if (eq >= 0) {
        fail("Un seul signe = est attendu");
        return;
      }
      eq = i;
    }
  }
  if (eq >= 0) {
    equation({s.p, eq}, {s.p + eq + 1, s.n - eq - 1});
    return;
  }
  char f;
  Slice arg;
  if (singleCall(s, &f, &arg)) {
    angleAnalysis(arg, f);
    return;
  }
  // Expression calculée (ex. 2cos(pi/3) + 1) ou angle.
  Val v;
  Attempt at;
  at.begin();
  bool ok = parseVal(s, v, 0, nullptr);
  if (ok && v.trig) {
    Line l;
    l.s("Valeur");
    putEq(l, v.m, 4);
    emit(Kind::Result, l);
    return;
  }
  at.end();
  if (!ok) {
    // Message d'erreur de l'analyse de l'angle.
    parseVal(s, v, 0, nullptr);
    return;
  }
  angleAnalysis(s, 0);
}

}  // namespace lw::math::p4
