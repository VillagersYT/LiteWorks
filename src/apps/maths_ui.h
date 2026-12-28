#pragma once

#include "math/report.h"
#include "ui/math_editor.h"

// Interface des outils des phases 3 et 4 de l'app Maths : boîtes à outils,
// touches et aides propres à chaque outil. Chaque phase remplit ToolUi dans
// son propre fichier (apps/maths_phase3_ui.cpp, apps/maths_phase4_ui.cpp).
namespace lw::mathsui {

using Entry = MathEditor::PaletteEntry;

struct ToolUi {
  bool functions = true;                     // touches e^x, ln, √, sin, cos → fonctions
  const Entry* palette = nullptr;            // boîte à outils du champ 0
  int paletteCount = 0;
  const Entry* extraPalette[2] = {};         // champs 1 et 2
  int extraCount[2] = {};
  const char* tip = nullptr;                 // aide en bas de l'écran de saisie
  const char* keys[3] = {};                  // 3 lignes sous « Touches » (champ unique)
  char comma = 0;                            // touche virgule (0 : « . » décimal)
  const char* placeholder[3] = {};           // texte des champs vides (sinon l'exemple)
};

// Renvoie false si l'outil n'appartient pas à la phase.
bool phase3Ui(math::Tool tool, ToolUi& out);
bool phase4Ui(math::Tool tool, ToolUi& out);

}  // namespace lw::mathsui
