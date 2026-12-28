#pragma once

// Phase 5 des maths (console de commandes) : briques communes.
// - RPoly : polynôme en une lettre à coefficients rationnels (degré ≤ 12),
//   sur la pile (petit), sans réserve.
// - RFrac : fraction rationnelle N/D obtenue depuis un arbre symbolique.
// - LinX : expression affine en lettres (systèmes, suites).
// - Réponse de la console (commandAnswer) : setAnswer / answerStr.
// Toutes les erreurs passent par fail() (premier message gagnant).

#include "math/analysis.h"

namespace lw::math {

// Réponse courte de la console (texte tampon, voir command.h). Définies dans
// command.cpp ; les outils de la phase 5 la remplissent directement.
void setAnswer(const char* text);
Str& answerStr();  // vidée par runCommand ; écrire dedans au format tampon

// Primitive par parties d'un terme canonique (hook de integ.cpp) ; -1 si la
// forme n'est pas reconnue (sans erreur).
int byParts(int term);

namespace p5 {

constexpr int kDeg = 12;
struct RPoly {
  int deg;  // -1 : nul
  Rat c[kDeg + 1];
};

void rpZero(RPoly& p);
void rpConst(RPoly& p, Rat c);
void rpX(RPoly& p);  // x
void rpNorm(RPoly& p);
void rpAdd(RPoly& r, const RPoly& a, const RPoly& b);
void rpSub(RPoly& r, const RPoly& a, const RPoly& b);
void rpMul(RPoly& r, const RPoly& a, const RPoly& b);  // erreur si degré > kDeg
void rpScale(RPoly& p, Rat k);
// a = b·q + r ; b non nul.
void rpDivMod(const RPoly& a, const RPoly& b, RPoly& q, RPoly& r);
Rat rpEval(const RPoly& p, Rat x);
double rpEvalD(const RPoly& p, double x);
void rpDeriv(RPoly& d, const RPoly& p);
bool rpEq(const RPoly& a, const RPoly& b);
// Écriture lisible (« 2x² - 3x + 1 ») avec la lettre `var`.
void rpPut(Str& s, const RPoly& p, char var);
void rpPutP(Str& s, const RPoly& p, char var);  // parenthèses si ≥ 2 termes
// Écriture tampon (« 2x^2-3x+1 »).
void rpPutIn(Str& s, const RPoly& p, char var);
int rpTerms(const RPoly& p);

// Racines rationnelles avec multiplicité ; `rest` : quotient sans racine
// rationnelle. Renvoie le nombre de racines distinctes (≤ cap).
int rpRationalRoots(const RPoly& p, Rat* roots, int* mult, int cap, RPoly& rest);

// Fraction rationnelle depuis un arbre (x seule lettre). false si ce n'est
// pas une fraction rationnelle (sans erreur), ou erreur (division par 0…).
struct RFrac {
  RPoly n, d;
};
bool symToFrac(int node, RFrac& out);
void rfReduce(RFrac& f);  // simplifie par les racines communes, D unitaire

// Facteur entier primitif d'une racine p/q : « qx - p » (q > 0).
void linFactor(RPoly& f, Rat root);
void putLinFactor(Str& s, Rat root, char var, bool paren);  // (2x - 1), x, (x + 3)

// ---------------------------------------------------------------- affines
constexpr int kLinVars = 4;
struct LinX {
  Rat c;              // constante
  Rat k[kLinVars];    // coefficients des lettres
};
struct LinVars {
  char v[kLinVars];
  int n;
  int index(char c, bool add);
};
// Analyse une expression affine (+ - * / parenthèses, produit implicite,
// produits et quotients par des constantes). `vars` : lettres rencontrées
// (ajoutées dans l'ordre d'apparition). Le texte s'arrête à `end` (exclu).
bool parseLin(const char* text, int len, LinX& out, LinVars& vars);
// Écriture « 2x - y + 3 » (lettres de vars).
void putLinX(Str& s, const LinX& a, const LinVars& vars, bool withConst);

// ---------------------------------------------------------------- matrices
constexpr int kM = 4;
struct RMat {
  int r, c;
  Rat a[kM][kM];
};
bool parseMat(const char* text, RMat& m, const char* name);
void putMatIn(Str& s, const RMat& m);  // « [1,2;3,4] »
void emitMatRows(Kind kind, const char* prefix, const RMat& m);

// ---------------------------------------------------------------- texte
// Valeur exacte + valeur approchée : « 15/128 ≈ 0,1172 ».
void putRatApprox(Str& s, Rat r);
void putRatIn(Str& s, Rat r);  // tampon : « -3/2 »
// Découpe la saisie sur les virgules de premier niveau (hors () et []).
struct Args {
  static constexpr int kMax = 6;
  const char* p[kMax];
  int len[kMax];
  int n;
};
bool splitArgs(const char* text, int len, Args& out);
bool argIs(const Args& a, int i, const char* w);
// Copie d'un argument terminée par 0 (tampon statique tournant, 4 places).
const char* argStr(const Args& a, int i);
bool argRat(const Args& a, int i, Rat& out, const char* what);  // nombre rationnel
bool argInt(const Args& a, int i, int64_t& out, const char* what);

// ---------------------------------------------------------------- outils
void toolPartfrac(const char* f, bool primitive, const char* a, const char* b);
// Inéquation / équation rationnelle (quotients). false : forme non concernée
// (aucune erreur) ; true : traitée (éventuellement avec erreur).
bool rationalSolve(const char* input);
void toolSystem(const Args& eqs, const Args* vars);
void toolTranspose(const char* m);
void toolRank(const char* m);
void toolEigen(const char* m);
void toolTaylor(const char* f, const char* var, const char* at, const char* order);
void toolSuite(const Args& a, int mode);  // 0 : étude, 1 : seuil, 2 : somme
void toolSeq(const Args& a);
void toolBinomial(const Args& a, bool pdfNames);
void toolBinomCdf(const Args& a);
void toolComb(const Args& a, int kind);  // 0 : comb, 1 : perm, 2 : factorielle
void toolLaw(const Args& a);
void toolTree(const Args& a);

}  // namespace p5
}  // namespace lw::math
