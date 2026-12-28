#pragma once

// Polynômes à coefficients rationnels, 4 lettres au plus (exposants rangés
// dans un uint32, un octet par lettre, la 1re lettre dans l'octet de poids
// fort). Ordre canonique : degré total décroissant, puis ordre des lettres.
// Les polynômes de travail vivent dans une réserve statique (palloc /
// pmark / prelease), jamais sur la pile.

#include "math/expr.h"

namespace lw::math {

constexpr int kMaxTerms = 28;
constexpr int kPoolSize = 14;
constexpr int kMaxDegree = 60;

struct Term {
  Rat c;
  uint32_t e;
};

struct Poly {
  int n;
  Term t[kMaxTerms];
};

// Réserve (g_poolPeak : plus haut niveau atteint, pour les essais).
extern int g_poolPeak;
void poolReset();
Poly* palloc();
int pmark();
void prelease(int mark);

inline uint32_t expOf(int var, int k) { return (uint32_t)k << (8 * (3 - var)); }
inline int expGet(uint32_t e, int var) { return (int)((e >> (8 * (3 - var))) & 255); }
int expDeg(uint32_t e);

void pzero(Poly& p);
void pconst(Poly& p, Rat c);
void pmono(Poly& p, Rat c, uint32_t e);
void pcopy(Poly& d, const Poly& s);
void paddTerm(Poly& p, Rat c, uint32_t e);   // fusion, ordre canonique
bool pappend(Poly& p, Rat c, uint32_t e);    // ajout brut (affichage), false si plein
void paddScaled(Poly& r, const Poly& a, Rat k);  // r += k·a
void pmul(Poly& r, const Poly& a, const Poly& b);  // r = a·b (r distinct de a et b)
void ppow(Poly& r, const Poly& a, int k);
void pscale(Poly& p, Rat k);
void pmulMono(Poly& p, Rat c, uint32_t e);
bool pequal(const Poly& a, const Poly& b);
bool popposite(const Poly& a, const Poly& b);
int pdeg(const Poly& p);           // -1 pour 0
int pdegIn(const Poly& p, int var);
int pvarMask(const Poly& p);
bool pconstant(const Poly& p, Rat* value);
inline bool pisZero(const Poly& p) { return p.n == 0; }
Rat pcoef(const Poly& p, uint32_t e);
double pevalD(const Poly& p, int var, double x);   // polynôme à une lettre
Rat pevalR(const Poly& p, int var, Rat x);

// Arbre -> polynôme (développé, réduit). false en cas d'erreur.
bool toPoly(int node, Poly& out);

// Écriture.
void putMonoBody(Str& s, uint32_t e);          // x²y
void putTermAbs(Str& s, Rat c, uint32_t e);    // 3x²/2 (c > 0)
void putMono(Str& s, Rat c, uint32_t e);       // avec signe
void putMonoFactor(Str& s, Rat c, uint32_t e, bool first);  // dans un produit « a×b »
void putMonoSquared(Str& s, Rat c, uint32_t e);  // x², 3², (2x)²
void putPoly(Str& s, const Poly& p);            // ordre stocké
void putPolyP(Str& s, const Poly& p);           // entre parenthèses si 2 termes ou plus
// Ajoute les termes à une somme en cours d'écriture (« + 3x - 2 »).
void putPolyCont(Str& s, const Poly& p, bool first);

}  // namespace lw::math
