// Phase 3 des maths : arithmétique, nombres complexes, matrices.
// Calculs dans p3_arith.cpp, p3_complex.cpp, p3_matrix.cpp.
#include "math/phase3.h"

#include "math/p3_common.h"

namespace lw::math {

void phase3Run(Tool tool, const char* const fields[kMaxFields]) {
  const char* f0 = fields && fields[0] ? fields[0] : "";
  const char* f1 = fields && fields[1] ? fields[1] : "";
  const char* f2 = fields && fields[2] ? fields[2] : "";
  switch (tool) {
    case Tool::Arithmetic: p3::toolArithmetic(f0); break;
    case Tool::Complex: p3::toolComplex(f0); break;
    case Tool::Matrix: p3::toolMatrix(f0, f1, f2); break;
    default: fail("Outil inconnu"); break;
  }
}

const char* phase3Name(Tool tool) {
  switch (tool) {
    case Tool::Arithmetic: return "PGCD, diviseurs et congruences";
    case Tool::Complex: return "Calculer avec des nombres complexes";
    case Tool::Matrix: return "Matrices et systèmes AX = B";
    default: return "";
  }
}

// Exemples (tampon de saisie : '*' produit).
const char* phase3Hint(Tool tool) {
  switch (tool) {
    case Tool::Arithmetic: return "252,198";
    case Tool::Complex: return "(1+i)/(2-i)";
    case Tool::Matrix: return "[1,2;3,4]";
    default: return "";
  }
}

int phase3FieldCount(Tool tool) { return tool == Tool::Matrix ? 3 : 1; }

const char* phase3FieldName(Tool tool, int field) {
  if (tool != Tool::Matrix) return nullptr;
  switch (field) {
    case 0: return "Matrice A";
    case 1: return "Matrice B (facultatif)";
    case 2: return "Calcul (facultatif)";
    default: return nullptr;
  }
}

const char* phase3FieldHint(Tool tool, int field) {
  if (tool == Tool::Matrix) {
    switch (field) {
      case 0: return "[1,2;3,4]";
      case 1: return "[5;6]";
      case 2: return "AB, det, A^-1";
      default: return "";
    }
  }
  return field == 0 ? phase3Hint(tool) : "";
}

}  // namespace lw::math
