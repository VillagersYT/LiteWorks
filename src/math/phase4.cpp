// Phase 4 des maths : géométrie et trigonométrie (outils dans p4_*.cpp).
#include "math/phase4.h"

#include "math/p4_tools.h"

namespace lw::math {

void phase4Run(Tool tool, const char* const fields[kMaxFields]) {
  const char* f[kMaxFields];
  for (int i = 0; i < kMaxFields; i++) f[i] = fields && fields[i] ? fields[i] : "";
  p4::setFractions(tool == Tool::Trigonometry);
  switch (tool) {
    case Tool::Triangle: p4::toolTriangle(f); break;
    case Tool::Trigonometry: p4::toolTrigo(f[0]); break;
    case Tool::Vectors: p4::toolVectors(f); break;
    default: fail("Outil inconnu"); break;
  }
}

const char* phase4Name(Tool tool) {
  switch (tool) {
    case Tool::Triangle: return "Résoudre un triangle";
    case Tool::Trigonometry: return "Angles et équations trigonométriques";
    case Tool::Vectors: return "Points, vecteurs et droites";
    default: return "";
  }
}

// Exemples (tampon de saisie : « pi » = π).
const char* phase4Hint(Tool tool) {
  switch (tool) {
    case Tool::Triangle: return "3;4;?";
    case Tool::Trigonometry: return "5pi/6   cos(x)=1/2";
    case Tool::Vectors: return "1;2";
    default: return "";
  }
}

int phase4FieldCount(Tool tool) { return tool == Tool::Trigonometry ? 1 : 3; }

const char* phase4FieldName(Tool tool, int field) {
  switch (tool) {
    case Tool::Triangle:
      return field == 0 ? "Côtés BC ; AC ; AB"
                        : (field == 1 ? "Angles A ; B ; C (°)" : (field == 2 ? "Thalès AM;AB;AN;AC;MN;BC" : nullptr));
    case Tool::Vectors:
      return field == 0 ? "A (x ; y) ou droite d₁"
                        : (field == 1 ? "B (x ; y) ou droite d₂" : (field == 2 ? "C, rayon r ou vide" : nullptr));
    default: return nullptr;
  }
}

const char* phase4FieldHint(Tool tool, int field) {
  switch (tool) {
    case Tool::Triangle: return field == 0 ? "3;4;?" : (field == 1 ? ";;90" : "2;5;3;;4;");
    case Tool::Vectors: return field == 0 ? "1;2" : (field == 1 ? "4;6" : "-1;5");
    default: return field == 0 ? phase4Hint(tool) : "";
  }
}

}  // namespace lw::math
