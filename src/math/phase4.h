#pragma once

#include "math/report.h"

// Phase 4 des maths : outils Tool::Triangle, Trigonometry, Vectors.
// Appelés par engine.cpp (runFields et libellés) ; le rapport est déjà ouvert
// (beginReport) et sera fermé par engine.cpp : signaler une erreur avec fail().
namespace lw::math {

void phase4Run(Tool tool, const char* const fields[kMaxFields]);
const char* phase4Name(Tool tool);
const char* phase4Hint(Tool tool);                  // exemple affiché sur l'écran de saisie
int phase4FieldCount(Tool tool);                    // 1 à kMaxFields
const char* phase4FieldName(Tool tool, int field);  // nullptr : champ unique
const char* phase4FieldHint(Tool tool, int field);  // exemple du champ

}  // namespace lw::math
