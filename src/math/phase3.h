#pragma once

#include "math/report.h"

// Phase 3 des maths : outils Tool::Arithmetic, Complex, Matrix.
// Appelés par engine.cpp (runFields et libellés) ; le rapport est déjà ouvert
// (beginReport) et sera fermé par engine.cpp : signaler une erreur avec fail().
namespace lw::math {

void phase3Run(Tool tool, const char* const fields[kMaxFields]);
const char* phase3Name(Tool tool);
const char* phase3Hint(Tool tool);                  // exemple affiché sur l'écran de saisie
int phase3FieldCount(Tool tool);                    // 1 à kMaxFields
const char* phase3FieldName(Tool tool, int field);  // nullptr : champ unique
const char* phase3FieldHint(Tool tool, int field);  // exemple du champ

}  // namespace lw::math
