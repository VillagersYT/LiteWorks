// Pourcentages : coefficient multiplicateur, taux d'évolution, évolutions
// successives et réciproques, proportions. Calcul exact (rationnels).

#include "math/poly.h"
#include "math/tools.h"

namespace lw::math {

static char s_err[Report::kTextSize];

static bool readField(PercentMode mode, int index, const char* text, Rat& out) {
  const char* name = percentFieldName(mode, index);
  Expr e;
  if (!text) text = "";
  const char* msg = nullptr;
  if (!parse(text, e, false)) {
    msg = g_error;
  } else if (g_varCount > 0) {
    msg = "nombre attendu (pas de lettre)";
  } else if (!evalConst(e.root, out) || failed()) {
    msg = g_error ? g_error : "valeur incorrecte";
  }
  if (!msg) return true;
  Str s;
  s.init(s_err, sizeof s_err);
  s.s(name ? name : "Champ").s(" : ").s(msg);
  g_error = nullptr;
  fail(s_err);
  return false;
}

static Rat coefOf(Rat t) { return radd(R(1), rdiv(t, R(100))); }

// « CM = 1 + 20/100 = 1,2 »
static void cmLine(const char* name, Rat t, Rat cm) {
  Line l;
  l.s(name).s(" = 1 ");
  l.s(t.n < 0 ? "- " : "+ ");
  putValP(l, rabs(t));
  l.s("/100 = ");
  putVal(l, cm);
  emit(Kind::Step, l);
}

static void putApprox(Str& s, Rat v) {
  if (v.d != 1 && !isDecimalExact(v, 6)) {
    s.s(" ≈ ");
    putDecimal(s, v, 6, 2);
  }
}

// « Hausse de 20 % » / « Baisse de 15 % »
static void evolution(Str& s, Rat t, bool capital) {
  if (t.n == 0) {
    s.s(capital ? "Pas d'évolution (0 %)" : "pas d'évolution (0 %)");
    return;
  }
  s.s(t.n > 0 ? (capital ? "Hausse de " : "hausse de ") : (capital ? "Baisse de " : "baisse de "));
  putVal(s, rabs(t));
  s.s(" %");
  if (rabs(t).d != 1 && !isDecimalExact(t, 6)) {
    s.s(" (≈ ");
    putDecimal(s, rabs(t), 6, 2);
    s.s(" %)");
  }
}

static void rateFromCm(const char* cmName, Rat cm, Rat& t) {
  t = rmul(rsub(cm, R(1)), R(100));
  Line l;
  l.s("t = (").s(cmName).s(" - 1) × 100 = (");
  putVal(l, cm);
  l.s(" - 1) × 100 = ");
  putVal(l, t);
  putApprox(l, t);
  emit(Kind::Step, l);
}

static bool checkCm(Rat cm) {
  if (cm.n < 0) {
    fail("Une baisse ne peut pas dépasser 100 %");
    return false;
  }
  return true;
}

void toolPercent(PercentMode mode, const char* const fields[2]) {
  Rat v[2] = {R(0), R(0)};
  int count = percentFieldCount(mode);
  for (int i = 0; i < count; i++)
    if (!readField(mode, i, fields ? fields[i] : nullptr, v[i])) return;
  switch (mode) {
    case PercentMode::ApplyRate: {
      Rat t = v[1], cm = coefOf(t);
      emit(Kind::Note, t.n >= 0 ? "Augmenter de t %, c'est multiplier par CM = 1 + t/100"
                                : "Diminuer de t %, c'est multiplier par CM = 1 - t/100");
      cmLine("CM", t, cm);
      if (!checkCm(cm)) return;
      Rat f = rmul(v[0], cm);
      Line l;
      l.s("Valeur finale = valeur initiale × CM = ");
      putValP(l, v[0]);
      l.s(" × ");
      putVal(l, cm);
      l.s(" = ");
      putVal(l, f);
      putApprox(l, f);
      emit(Kind::Step, l);
      Line r;
      r.s("Valeur finale : ");
      putVal(r, f);
      putApprox(r, f);
      emit(Kind::Result, r);
      break;
    }
    case PercentMode::FindRate: {
      if (v[0].n == 0) {
        fail("La valeur initiale doit être non nulle");
        return;
      }
      emit(Kind::Note, "CM = valeur finale / valeur initiale, puis t = (CM - 1) × 100");
      Rat cm = rdiv(v[1], v[0]);
      Line l;
      l.s("CM = ");
      putValP(l, v[1]);
      l.s(" / ");
      putValP(l, v[0]);
      l.s(" = ");
      putVal(l, cm);
      putApprox(l, cm);
      emit(Kind::Step, l);
      Rat t;
      rateFromCm("CM", cm, t);
      Line r;
      evolution(r, t, true);
      emit(Kind::Result, r);
      break;
    }
    case PercentMode::InitialValue: {
      Rat t = v[1], cm = coefOf(t);
      emit(Kind::Note, "Valeur initiale = valeur finale / CM, avec CM = 1 + t/100");
      cmLine("CM", t, cm);
      if (!checkCm(cm)) return;
      if (cm.n == 0) {
        fail("Taux de -100 % : valeur initiale impossible à retrouver");
        return;
      }
      Rat i0 = rdiv(v[0], cm);
      Line l;
      l.s("Valeur initiale = ");
      putValP(l, v[0]);
      l.s(" / ");
      putVal(l, cm);
      l.s(" = ");
      putVal(l, i0);
      putApprox(l, i0);
      emit(Kind::Step, l);
      Line r;
      r.s("Valeur initiale : ");
      putVal(r, i0);
      putApprox(r, i0);
      emit(Kind::Result, r);
      break;
    }
    case PercentMode::Successive: {
      Rat c1 = coefOf(v[0]), c2 = coefOf(v[1]);
      emit(Kind::Note, "Évolutions successives : les coefficients multiplicateurs se multiplient");
      cmLine("CM₁", v[0], c1);
      cmLine("CM₂", v[1], c2);
      if (!checkCm(c1) || !checkCm(c2)) return;
      Rat cm = rmul(c1, c2);
      Line l;
      l.s("CM = CM₁ × CM₂ = ");
      putVal(l, c1);
      l.s(" × ");
      putVal(l, c2);
      l.s(" = ");
      putVal(l, cm);
      emit(Kind::Step, l);
      Rat t;
      rateFromCm("CM", cm, t);
      Line r;
      r.s("Évolution globale : ");
      evolution(r, t, false);
      emit(Kind::Result, r);
      break;
    }
    case PercentMode::Reciprocal: {
      Rat cm = coefOf(v[0]);
      emit(Kind::Note, "L'évolution réciproque a pour coefficient multiplicateur 1/CM");
      cmLine("CM", v[0], cm);
      if (!checkCm(cm)) return;
      if (cm.n == 0) {
        fail("Une baisse de 100 % n'a pas d'évolution réciproque");
        return;
      }
      Rat inv = rdiv(R(1), cm);
      Line l;
      l.s("CM' = 1 / ");
      putVal(l, cm);
      l.s(" = ");
      putVal(l, inv);
      putApprox(l, inv);
      emit(Kind::Step, l);
      Rat t;
      rateFromCm("CM'", inv, t);
      Line r;
      r.s("Évolution réciproque : ");
      evolution(r, t, false);
      emit(Kind::Result, r);
      break;
    }
    case PercentMode::Proportion: {
      if (v[1].n == 0) {
        fail("Le total doit être non nul");
        return;
      }
      emit(Kind::Note, "Proportion (en %) = partie / total × 100");
      Rat p = rmul(rdiv(v[0], v[1]), R(100));
      Line l;
      l.s("p = ");
      putValP(l, v[0]);
      l.s(" / ");
      putValP(l, v[1]);
      l.s(" × 100 = ");
      putVal(l, p);
      putApprox(l, p);
      emit(Kind::Step, l);
      Line r;
      r.s("Proportion : ");
      putVal(r, p);
      r.s(" %");
      if (p.d != 1 && !isDecimalExact(p, 6)) {
        r.s(" (≈ ");
        putDecimal(r, p, 6, 2);
        r.s(" %)");
      }
      emit(Kind::Result, r);
      break;
    }
    default: fail("Mode inconnu"); break;
  }
}

}  // namespace lw::math
