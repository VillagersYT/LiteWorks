#pragma once

// Outils du moteur (appelés par run() après l'analyse de la saisie).

#include "math/expr.h"

namespace lw::math {

void toolExpand(int root);
void toolFactor(int root);
void toolSolve(const Expr& e);
void toolQuadratic(int root);
void toolFractions(int root);
void toolPercent(PercentMode mode, const char* const fields[2]);

}  // namespace lw::math
