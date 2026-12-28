#pragma once

// Couche symbolique des outils d'analyse (phase 2) : expressions en x avec
// e^…, ln, √, sin, cos dans une réserve statique de nœuds (6 octets) ;
// analyse de la saisie, écriture lisible, évaluation décimale, substitution,
// simplification (forme canonique), dérivée. Les polynômes en x passent par
// les polynômes de la phase 1 (lettre n° 0 = x, réserve palloc).
//
// Forme canonique (sortie de simp) :
//  - somme : chaîne d'Add (termes regroupés, partie polynomiale réduite) ;
//  - produit : Mul en chaîne [nombre] [polynôme] [facteurs], éventuellement
//    Div(numérateur, dénominateur) ; les bases polynomiales sont primitives,
//    de coefficient dominant positif ; les e^… sont regroupés en un seul ;
//  - pas de Sub ni de Neg (signes portés par les coefficients).

#include "math/algebra.h"

namespace lw::math {

enum class S : uint8_t { Num, X, Y, Yp, Add, Sub, Neg, Mul, Div, Pow, Exp, Ln, Sqrt, Sin, Cos };

struct SNode {
  S op;
  int8_t k;      // Pow : exposant entier (≠ 0, 1) ; Num : 1 si valeur dans la table
  int16_t a, b;  // enfants ; Num : numérateur / dénominateur (ou index, b = 0)
};

constexpr int kMaxSNodes = 720;
extern SNode g_sn[kMaxSNodes];
extern int g_snCount;
extern int g_snPeak;  // plus haut niveau atteint (essais)
extern const char kErrComplex[];
inline int smark() { return g_snCount; }
void srelease(int mark);
void sreset();  // début d'un calcul : réserves vides, x = lettre 0

int sNum(Rat r);
inline int sInt(int64_t v) { return sNum(R(v)); }
int sLeaf(S op);  // X, Y, Yp
int sUn(S op, int a);
int sBin(S op, int a, int b);
int sPow(int base, int k);  // k entier quelconque (0 : 1 ; < 0 : 1/base^-k)
inline S sop(int n) { return g_sn[n].op; }
inline int sa(int n) { return g_sn[n].a; }
inline int sb(int n) { return g_sn[n].b; }
inline int sk(int n) { return g_sn[n].k; }
Rat sRat(int n);  // valeur d'un Num
bool sIsNum(int n, Rat* r = nullptr);
bool sIsZero(int n);
bool sIsOne(int n);
bool sHasX(int n);
bool sHasOp(int n, S op);
bool sConst(int n, Rat* r);  // valeur rationnelle exacte (sans x, e, ln…)
int sCmp(int a, int b);      // ordre total (structurel)
inline bool sSame(int a, int b) { return sCmp(a, b) == 0; }
int sSubst(int n, int value);  // x remplacé par l'arbre `value`
int sSize(int n);              // nombre de nœuds

// ---------------------------------------------------------------- saisie
enum : int { kAllowRel = 1, kAllowY = 2, kNoX = 4 };
struct SExpr {
  int root;      // sans relation
  int lhs, rhs;  // avec relation
  Rel rel;
};
// Analyse la saisie (voir report.h). En cas d'erreur : false et g_error.
bool sParse(const char* input, SExpr& out, int flags);
// Champ : préfixe le message d'erreur par le nom du champ.
bool sParseField(const char* name, const char* input, SExpr& out, int flags);

// ---------------------------------------------------------------- écriture
void sPut(Str& s, int n);
void sPutP(Str& s, int n);  // entre parenthèses si somme ou négatif
bool sLeadNeg(int n);       // s'écrit avec un signe - en tête
// Texte court (exact si possible, sinon « ≈ … ») dans dst.
void sPutShort(char* dst, int size, int n);
void putApprox(Str& s, double v);  // « 1,718 » (3 décimales, virgule)

// ---------------------------------------------------------------- calcul décimal
bool sEval(int n, double x, double* out);  // false hors du domaine
bool sValue(int n, double* out);           // sans x
double dexp(double x);
double dln(double x);
double dsin(double x);
double dcos(double x);

// ---------------------------------------------------------------- polynômes
bool sIsPoly(int n);              // polynôme en x (sans calcul)
bool sToPoly(int n, Poly& out);   // false si ce n'est pas un polynôme
int sFromPoly(const Poly& p);     // somme de monômes (forme canonique)
bool pdivExact(const Poly& a, const Poly& b, Poly& q);  // a = b·q exactement ?
void pderiv(Poly& d, const Poly& p);

// ---------------------------------------------------------------- simplification
int simp(int n);
// Sommes : regroupement sur un dénominateur commun (oui par défaut).
extern bool g_simpMerge;
extern int g_simpDepthPeak;  // profondeur de récursion atteinte (essais)
int sDeriv(int n);      // dérivée brute (non simplifiée)
int sDerivSimp(int n);  // dérivée simplifiée (polynômes : calcul direct)

// Décomposition d'un terme canonique : c × P × Π facteurs^e.
// P : partie polynomiale développée (monômes et bases d'exposant 1 ; toutes
// les bases positives si expandAll) ; facteurs : bases polynomiales restantes
// (exposant ≥ 2 ou < 0), x en dénominateur, et autres facteurs (e^…, ln, √,
// sommes non polynomiales…). P est alloué dans la réserve (palloc).
struct Parts {
  static constexpr int kMax = 10;
  Rat c;
  Poly* P;
  int n;
  int16_t node[kMax];
  int8_t e[kMax];
  bool poly[kMax];  // facteur polynomial (base)
};
bool sSplit(int term, Parts& out, bool expandAll);
// Termes d'une somme canonique (ou le terme seul) ; renvoie le nombre.
int sTerms(int n, int16_t* out, int cap);

// Signe connu sans calcul : 1 (> 0 partout où défini), 2 (≥ 0), 0 : inconnu.
int sPositive(int n);

}  // namespace lw::math
