// Phase 3 des maths : boîtes à outils et aides (arithmétique, complexes, matrices).
#include "apps/maths_ui.h"

namespace lw::mathsui {

namespace {

constexpr char kSqrtParen[3] = {math::kSqrt, '(', 0};

// Arithmétique : « , » (la touche virgule donne un point), modulo, congruences.
constexpr Entry kArith[] = {
    {",", ","}, {"mod", "mod"}, {"[", "["}, {"]", "]"}, {"=", "="}, {"y", "y"}, {"^-1", "^-1"},
};
constexpr Entry kComplex[] = {
    {"i", "i"}, {"z", "z"}, {"=", "="}, {kSqrtParen, "√"}, {"conj(", "conj"},
};
constexpr Entry kMatrix[] = {
    {"[", "["}, {"]", "]"}, {",", ","}, {";", ";"},
};
constexpr Entry kMatrixOp[] = {
    {"A", "A"}, {"B", "B"}, {"I", "I"}, {"det(", "det"}, {"^-1", "^-1"}, {"X", "AX=B"}, {"stable", "stable"},
};

template <int N>
constexpr int countOf(const Entry (&)[N]) {
  return N;
}

}  // namespace

bool phase3Ui(math::Tool tool, ToolUi& out) {
  switch (tool) {
    case math::Tool::Arithmetic:
      out.functions = false;
      out.palette = kArith;
      out.paletteCount = countOf(kArith);
      out.keys[0] = "360 : diviseurs, décomposition, premier ?";
      out.keys[1] = "252,198 : PGCD, PPCM, Bézout  6x+4y=10";
      out.keys[2] = "2^100 mod 7   3x=4[7]   3^-1 mod 7";
      out.comma = ',';
      out.tip = "Touche , : virgule   mod [ ] = y ^-1 : boîte";
      return true;
    case math::Tool::Complex:
      out.functions = true;
      out.palette = kComplex;
      out.paletteCount = countOf(kComplex);
      out.keys[0] = "(2+3i)(1-i)   (1+i)/(2-i)   (1+i)^8";
      out.keys[1] = "z^2+2z+5=0   (1+i)z=3-i   z^3=1";
      out.keys[2] = "Touche i : i   Boîte à outils : z = √ conj";
      out.tip = "i : touche i   z, conj : boîte à outils";
      return true;
    case math::Tool::Matrix:
      out.functions = false;
      out.palette = kMatrix;
      out.paletteCount = countOf(kMatrix);
      out.extraPalette[0] = kMatrix;
      out.extraCount[0] = countOf(kMatrix);
      out.extraPalette[1] = kMatrixOp;
      out.extraCount[1] = countOf(kMatrixOp);
      out.comma = ',';
      out.placeholder[0] = "1,2;3,4";
      out.placeholder[1] = "Facultatif";
      out.placeholder[2] = "Facultatif (AB, det, A^5…)";
      out.tip = "Touche , : coefficients  ; lignes (boîte)  ↑↓ : champ";
      return true;
    default:
      return false;
  }
}

}  // namespace lw::mathsui
