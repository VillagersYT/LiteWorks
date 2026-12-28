// Phase 4 des maths : boîtes à outils et aides (triangles, trigonométrie,
// vecteurs et droites).
#include "apps/maths_ui.h"

namespace lw::mathsui {

namespace {

constexpr char kSqrtParen[3] = {math::kSqrt, '(', 0};

// Triangles : côtés, angles, Thalès (« ; » sépare, « ? » ou vide = inconnu).
constexpr Entry kSides[] = {{";", ";"}, {"?", "?"}, {kSqrtParen, "√"}, {"pi", "π"}};
constexpr Entry kAngles[] = {{";", ";"}, {"?", "?"}, {"90", "90"}, {"pi", "π"}};
constexpr Entry kThales[] = {{";", ";"}, {"?", "?"}};

// Trigonométrie : π, =, tan (sin et cos ont leurs touches).
constexpr Entry kTrigo[] = {{"pi", "π"}, {"=", "="}, {"tan(", "tan"}, {kSqrtParen, "√"}};

// Vecteurs et droites : « ; » pour un point, y et = pour une droite.
constexpr Entry kVectors[] = {{";", ";"}, {"=", "="}, {"y", "y"}, {kSqrtParen, "√"}};

template <int N>
constexpr int count(const Entry (&)[N]) {
  return N;
}

}  // namespace

bool phase4Ui(math::Tool tool, ToolUi& ui) {
  switch (tool) {
    case math::Tool::Triangle:
      ui.functions = true;
      ui.palette = kSides;
      ui.paletteCount = count(kSides);
      ui.extraPalette[0] = kAngles;
      ui.extraCount[0] = count(kAngles);
      ui.extraPalette[1] = kThales;
      ui.extraCount[1] = count(kThales);
      ui.comma = ';';
      ui.placeholder[0] = "3;4;?";
      ui.placeholder[1] = "Facultatif";
      ui.placeholder[2] = "Facultatif";
      ui.tip = "Touche , : « ; »   ? : boîte   vide ou ? = inconnu";
      return true;
    case math::Tool::Trigonometry:
      ui.functions = true;
      ui.palette = kTrigo;
      ui.paletteCount = count(kTrigo);
      ui.keys[0] = "Angle : 5pi/6 (radians), 150 (degrés)";
      ui.keys[1] = "Équation : cos(x)=1/2, 2sin(x)+1=0";
      ui.keys[2] = "Touches π, sin, cos, tan, √   x,n,t : x";
      ui.tip = "= : boîte à outils";
      return true;
    case math::Tool::Vectors:
      ui.functions = true;
      ui.palette = kVectors;
      ui.paletteCount = count(kVectors);
      for (int i = 0; i < 2; i++) {
        ui.extraPalette[i] = kVectors;
        ui.extraCount[i] = count(kVectors);
      }
      ui.comma = ';';
      ui.placeholder[0] = "Point 1;2 ou droite";
      ui.placeholder[1] = "Facultatif";
      ui.placeholder[2] = "Facultatif";
      ui.tip = "Point : 1;2 (touche , = ;)   droite : y=2x+1";
      return true;
    default:
      return false;
  }
}

}  // namespace lw::mathsui
