#pragma once

// Phase 4 (géométrie, trigonométrie, vecteurs) : briques communes.
// - Ex : valeur exacte a + b√d (rationnels a, b ; d sans facteur carré) avec
//   sa valeur approchée ; une opération qui sort de cette forme (ou dépasse
//   les int64) ne fait pas échouer l'outil : la valeur devient « approchée ».
// - Analyse des saisies numériques : nombres, π (« pi »), √, °, sin/cos/tan,
//   et au plus une inconnue linéaire (x dans un argument, ou un terme
//   trigonométrique f(ax + b) dans une équation).
// - sin, cos, atan… en double (pas de libm).

#include "math/mcore.h"

namespace lw::math::p4 {

constexpr double kPiD = 3.14159265358979323846;

// ---------------------------------------------------------------- doubles
double dsin(double x);
double dcos(double x);
double datan(double x);
double datan2(double y, double x);
double dacos(double x);  // x dans [-1 ; 1]
double dasin(double x);
double dabs(double x);
double dround(double x);

// ---------------------------------------------------------------- valeurs exactes
struct Ex {
  Rat a, b;
  int64_t d;
  double v;
  bool ok;
};
Ex exRat(Rat r);
inline Ex exInt(int64_t n) { return exRat(R(n)); }
Ex exApprox(double v);
Ex exAdd(const Ex& x, const Ex& y);
Ex exSub(const Ex& x, const Ex& y);
Ex exMul(const Ex& x, const Ex& y);
Ex exDiv(const Ex& x, const Ex& y);  // erreur kErrDivZero si y = 0
Ex exNeg(const Ex& x);
Ex exSqrt(const Ex& x);              // x >= 0 ; exacte si x rationnel
inline Ex exSq(const Ex& x) { return exMul(x, x); }
inline bool exIsRat(const Ex& x) { return x.ok && x.b.n == 0; }
bool exIsZero(const Ex& x);
bool exEq(const Ex& x, const Ex& y);  // égalité exacte (ou approchée si l'une est approchée)
int exSign(const Ex& x);

// Écriture : « √34 », « -√3/2 », « 5/2 » (décimal exact court : « 2,5 »).
void putEx(Str& s, const Ex& x);
void putExP(Str& s, const Ex& x);
// Rationnels écrits en fraction (« 1/2 ») plutôt qu'en décimal (« 0,5 »).
void setFractions(bool on);  // parenthèses si somme, fraction ou négatif
// « = √34 ≈ 5,83 », « = 5 », « ≈ 5,83 » (valeur approchée seulement).
void putEq(Str& s, const Ex& x, int decimals);
// Comme putEq pour une mesure en degrés : « = 30° », « ≈ 36,87° ».
void putEqDeg(Str& s, const Ex& x, int decimals);
// Décimal arrondi, zéros de fin supprimés : « 5,83 », « -0,5 », « 2 ».
void putD(Str& s, double v, int decimals);
// Multiple de π : « 0 », « π », « -π/3 », « 5π/6 », « 2π ».
void putPi(Str& s, Rat r);
// Terme « kx » d'une somme : « 4x/3 », « - x », « + 2y ».
void putLin(Str& s, Rat c, const char* var, bool first);
void putConst(Str& s, Rat c, bool first);  // « + 2/3 », « - 1 », « 5 »

// ---------------------------------------------------------------- trigonométrie exacte
// f = 'c', 's' ou 't' ; angle r·π. Renvoie false si l'angle n'est pas
// remarquable (multiple de π/6 ou de π/4) ; tan indéfinie : *undefined = true.
bool trigExact(char f, Rat r, Ex& out, bool* undefined);
// Réduction modulo 2 : r - 2k dans ]-1 ; 1] (mesure principale, en unités de π).
Rat principal(Rat r, int64_t* k);
int64_t floorRat(Rat r);
int64_t ceilRat(Rat r);

// ---------------------------------------------------------------- saisie
struct Slice {
  const char* p;
  int n;
};
// Découpe sur ';' (espaces retirés ; « ? » = vide). Renvoie le nombre de
// morceaux (au plus max ; au-delà : erreur).
int splitList(const char* s, Slice* out, int max);
bool sliceEmpty(Slice s);
bool sliceHas(Slice s, char c);

// Terme trigonométrique f(a·x + b·π) rencontré dans une équation.
struct TrigAtom {
  char f;  // 'c', 's', 't' ; 0 : aucun
  Rat a, b;
};

// Valeur analysée : m·π^pi + l·(x ou T). T = le terme trigonométrique.
struct Val {
  Ex m;
  int pi;
  Ex l;
  char lin;   // 0, 'x', 'T'
  bool deg;   // un ° a été lu (déjà converti en radians : ×π/180)
  bool rad;   // suffixe « rad »
  bool trig;  // sin/cos/tan d'une constante calculé
};

enum : unsigned { kAllowX = 1, kAllowTrig = 2 };
bool parseVal(Slice s, Val& out, unsigned flags, TrigAtom* atom);
// Nombre réel (π, √ acceptés ; ni x ni °). Exact si possible.
bool parseNumber(Slice s, Ex& out, const char* what);
// Rationnel uniquement.
bool parseRational(Slice s, Rat& out, const char* what);

}  // namespace lw::math::p4
