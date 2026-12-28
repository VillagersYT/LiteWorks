#pragma once

// Outils d'analyse (phase 2) et briques communes : limites, points
// remarquables, ensemble de définition, lignes « f(x) = … ».

#include "math/sym.h"

namespace lw::math {

// Champs : fields[0..2] (chaînes, éventuellement vides).
void toolDerivative(const char* input);
void toolTangent(const char* const fields[kMaxFields]);
void toolPrimitive(const char* const fields[kMaxFields]);
void toolDifferential(const char* const fields[kMaxFields]);
void toolExpLn(const char* input);
void toolLimits(const char* const fields[kMaxFields]);

// ---------------------------------------------------------------- limites
enum class LKind : uint8_t { Fin, PInf, NInf, Undef };
struct LVal {
  LKind kind;
  int16_t node;  // Fin : valeur exacte (arbre canonique)
  double v;
};
enum class LDir : uint8_t { PInf, NInf, Right, Left };
// Limite de f (arbre quelconque) ; aNode / a : le point (Right, Left).
// notes : explications émises (Note) dans le compte rendu.
LVal limitOf(int f, LDir dir, int aNode, double a, bool notes);
void putLimit(Str& s, const LVal& l);

// ---------------------------------------------------------------- points
struct Pt {
  double v;
  int16_t node;  // valeur exacte (-1 : texte seulement, ex. racine irrationnelle)
  char text[20];
};
void ptFromRat(Pt& p, Rat r);
void ptFromNode(Pt& p, int node);  // node canonique sans x
void ptFromRoot(Pt& p, const Root& r);
// Zéros réels d'un polynôme en x (degré ≤ 2, ou factorisable en facteurs de
// degré ≤ 2). false si non trouvés.
bool polyZeros(const Poly& p, Pt* out, int& n, int cap);
void sortPts(Pt* p, int n);
bool samePt(double a, double b);

// ---------------------------------------------------------------- utilitaires
// « prefix » + expression (ex. « f(x) = 3x² »), émis avec `kind`.
void emitExpr(Kind kind, const char* prefix, int n, const char* suffix = nullptr);
// Valeur courte (exacte si possible, sinon décimale) de f en p.
void valueAt(char* dst, int size, int f, const Pt& p);

}  // namespace lw::math
