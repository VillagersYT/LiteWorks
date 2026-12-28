#pragma once

// Briques communes aux outils algébriques : décomposition d'une somme en
// termes et d'un terme en facteurs, racines exactes (a + b√d), discriminant,
// factorisation pas à pas, substitution.

#include "math/poly.h"

namespace lw::math {

// ---------------------------------------------------------------- sommes
struct STerm {
  int sign;  // +1 / -1
  int node;
};
constexpr int kMaxSumTerms = 20;
// Termes de premier niveau. Une somme entre parenthèses à droite d'un + ou
// d'un - reste un terme (pour montrer la suppression des parenthèses).
int flattenSum(int node, STerm* out);

// ---------------------------------------------------------------- produits
struct Bracket {
  Poly* base;  // somme d'au moins 2 termes (dans la réserve)
  int exp;
  int node;
};
constexpr int kMaxBrackets = 6;
struct TermInfo {
  Rat coef;        // partie monôme : coef × lettres
  uint32_t mono;
  int nb;
  Bracket br[kMaxBrackets];
};
// Décompose un terme (produit, quotient par une constante, puissances).
// Les bases des parenthèses sont allouées dans la réserve.
bool analyzeTerm(int node, TermInfo& ti);
uint32_t expAddChecked(uint32_t a, uint32_t b);
uint32_t expTimes(uint32_t e, int k);

// ---------------------------------------------------------------- racines
struct Root {
  Rat a, b;   // a + b√d
  int64_t d;  // sans facteur carré ; 1 si rationnelle (b = 0)
  double v;
};
Root rootRat(Rat r);
bool rootEq(const Root& x, const Root& y);
void putRoot(Str& s, const Root& r);
void putRootApprox(Str& s, const Root& r);  // « ≈ -1,414 » si irrationnelle
void putFactorOfRoot(Str& s, char var, const Root& r);  // « x - 3 », « x + √2 »
// √(n/d) = coef·√rest
void sqrtSimplify(Rat value, Rat* coef, int64_t* rest);

// ---------------------------------------------------------------- 2nd degré
struct Quad {
  Rat a, b, c, delta;
  int count;  // nombre de racines distinctes
  Root r[2];  // r[0] = (-b - √Δ)/(2a), r[1] = (-b + √Δ)/(2a)
};
void quadCompute(Rat a, Rat b, Rat c, Quad& q);
// Lignes : Δ = b² - 4ac = … ; puis selon le signe, racines x₁, x₂ ou x₀.
void quadSteps(const Quad& q, char var);
// Coefficients d'un polynôme du 2nd degré à une lettre.
void quadCoefs(const Poly& p, int var, Rat& a, Rat& b, Rat& c);
void putIndexed(Str& s, char var, int index);  // x₀, x₁, x₂

// « 2×1² - 4×1 - 6 » : f(x) écrit avec x remplacé par une valeur.
void putSubst(Str& s, const Poly& p, int var, Rat x);

// ---------------------------------------------------------------- factorisation
struct FItem {
  Poly* p;       // nullptr : facteur écrit seulement (racines irrationnelles)
  int mult;
  bool done;
  char txt[40];
};
constexpr int kMaxFactors = 8;
struct FState {
  Rat k;
  uint32_t mono;
  int n;
  FItem f[kMaxFactors];
};
extern FState g_fs;
void fsInit(FState& fs, Poly* p);
void putFState(Str& s, const FState& fs);
// Factorise les facteurs non terminés. `prefix` (ex. « A = ») : lignes
// d'étapes ; nullptr : silencieux. `solveMode` : garde les trinômes à
// racines irrationnelles entiers (polynômes).
void factorProcess(FState& fs, const char* prefix, bool solveMode);
void contentOf(const Poly& p, Rat& c, uint32_t& m);
// Remarque affichée une seule fois par calcul (bit parmi g_once).
extern uint32_t g_once;
void emitOnce(Kind kind, const char* text, uint32_t bit);

}  // namespace lw::math
