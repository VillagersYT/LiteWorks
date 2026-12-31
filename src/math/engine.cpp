// Point d'entrée du moteur (contrat : math/report.h).

#include "math/algebra.h"
#include "math/analysis.h"
#include "math/phase3.h"
#include "math/phase4.h"
#include "math/tools.h"

namespace lw::math {

static void start(Report& out) {
  beginReport(&out);
  g_error = nullptr;
  g_once = 0;
  poolReset();
  sreset();
}

static void finish() {
  if (failed()) emit(Kind::Error, g_error);
  g_error = nullptr;
  poolReset();
}

bool isAnalysisTool(Tool tool) { return tool >= Tool::Derivative && tool < Tool::kCount; }

void run(Tool tool, const char* input, Report& out) {
  if (isAnalysisTool(tool)) {
    const char* fields[kMaxFields] = {input, "", ""};
    runFields(tool, fields, out);
    return;
  }
  start(out);
  if (tool == Tool::Percentages || tool >= Tool::kCount) {
    fail("Utiliser runPercent pour les pourcentages");
    finish();
    return;
  }
  Expr e;
  if (parse(input ? input : "", e, tool == Tool::Solve)) {
    switch (tool) {
      case Tool::Expand: toolExpand(e.root); break;
      case Tool::Factor: toolFactor(e.root); break;
      case Tool::Solve: toolSolve(e); break;
      case Tool::Quadratic: toolQuadratic(e.root); break;
      case Tool::Fractions: toolFractions(e.root); break;
      default: break;
    }
  }
  finish();
}

void runFields(Tool tool, const char* const fields[kMaxFields], Report& out) {
  if (!isAnalysisTool(tool)) {
    if (tool == Tool::Percentages) {
      start(out);
      fail("Utiliser runPercent pour les pourcentages");
      finish();
      return;
    }
    run(tool, fields ? fields[0] : "", out);
    return;
  }
  start(out);
  const char* f[kMaxFields];
  for (int i = 0; i < kMaxFields; i++) f[i] = fields && fields[i] ? fields[i] : "";
  switch (tool) {
    case Tool::Derivative: toolDerivative(f[0]); break;
    case Tool::Tangent: toolTangent(f); break;
    case Tool::Primitive: toolPrimitive(f); break;
    case Tool::Differential: toolDifferential(f); break;
    case Tool::ExpLn: toolExpLn(f[0]); break;
    case Tool::Limits: toolLimits(f); break;
    default:
      if (isPhase3Tool(tool)) phase3Run(tool, f);
      if (isPhase4Tool(tool)) phase4Run(tool, f);
      break;
  }
  finish();
}

void runPercent(PercentMode mode, const char* const fields[2], Report& out) {
  start(out);
  if (mode >= PercentMode::kCount)
    fail("Mode inconnu");
  else
    toolPercent(mode, fields);
  finish();
}

const char* toolName(Tool tool) {
  if (isPhase3Tool(tool)) return phase3Name(tool);
  if (isPhase4Tool(tool)) return phase4Name(tool);
  switch (tool) {
    case Tool::Expand: return "Développer une expression";
    case Tool::Factor: return "Factoriser une expression";
    case Tool::Solve: return "Résoudre une équation ou une inéquation";
    case Tool::Quadratic: return "Étudier un trinôme du second degré";
    case Tool::Fractions: return "Calculer avec des fractions";
    case Tool::Percentages: return "Calculer des pourcentages";
    case Tool::Derivative: return "Dériver et étudier les variations";
    case Tool::Tangent: return "Déterminer la tangente";
    case Tool::Primitive: return "Trouver une primitive ou une intégrale";
    case Tool::Differential: return "Résoudre une équation différentielle";
    case Tool::ExpLn: return "Résoudre une équation exp/ln";
    case Tool::Limits: return "Calculer une limite";
    default: return "";
  }
}

// Exemples (tampon de saisie : '*' produit, kSqrt √, kInfinity ∞).
const char* toolHint(Tool tool) {
  if (isPhase3Tool(tool)) return phase3Hint(tool);
  if (isPhase4Tool(tool)) return phase4Hint(tool);
  switch (tool) {
    case Tool::Expand: return "(2x + 1)(x - 3)";
    case Tool::Factor: return "4x² + 12x + 9";
    case Tool::Solve: return "2(x - 1) ≤ 5x + 4";
    case Tool::Quadratic: return "2x² - 4x - 6";
    case Tool::Fractions: return "2/3 + 5/4 × 3";
    case Tool::Percentages: return "";
    case Tool::Derivative: return "(x^2+1)e^(-x)";
    case Tool::Tangent: return "x^3-2x ; a = 1";
    case Tool::Primitive: return "2xe^(x^2) ; de 0 à 1";
    case Tool::Differential: return "y'=-y+3 ; y(0) = 1";
    case Tool::ExpLn: return "e^(2x)-3e^x+2=0";
    case Tool::Limits: return "e^x/x^3 en +\x04";
    default: return "";
  }
}

int toolFieldCount(Tool tool) {
  if (isPhase3Tool(tool)) return phase3FieldCount(tool);
  if (isPhase4Tool(tool)) return phase4FieldCount(tool);
  switch (tool) {
    case Tool::Percentages: return 2;
    case Tool::Tangent:
    case Tool::Limits: return 2;
    case Tool::Primitive:
    case Tool::Differential: return 3;
    default: return 1;
  }
}

const char* toolFieldName(Tool tool, int field) {
  if (isPhase3Tool(tool)) return phase3FieldName(tool, field);
  if (isPhase4Tool(tool)) return phase4FieldName(tool, field);
  switch (tool) {
    case Tool::Tangent: return field == 0 ? "f(x)" : (field == 1 ? "a (abscisse du point)" : nullptr);
    case Tool::Limits: return field == 0 ? "f(x)" : (field == 1 ? "x tend vers (nombre, +∞, -∞)" : nullptr);
    case Tool::Primitive:
      return field == 0 ? "f(x)" : (field == 1 ? "Borne a (facultatif)" : (field == 2 ? "Borne b (facultatif)" : nullptr));
    case Tool::Differential:
      return field == 0 ? "Équation (y' = ay + b)"
                        : (field == 1 ? "x₀ (facultatif)" : (field == 2 ? "y₀ = y(x₀) (facultatif)" : nullptr));
    default: return nullptr;
  }
}

const char* toolFieldHint(Tool tool, int field) {
  if (isPhase3Tool(tool)) return phase3FieldHint(tool, field);
  if (isPhase4Tool(tool)) return phase4FieldHint(tool, field);
  switch (tool) {
    case Tool::Tangent: return field == 0 ? "x^3-2x" : "1";
    case Tool::Limits: return field == 0 ? "e^x/x^3" : "+\x04";
    case Tool::Primitive: return field == 0 ? "2xe^(x^2)" : (field == 1 ? "0" : "1");
    case Tool::Differential: return field == 0 ? "y'=-y+3" : (field == 1 ? "0" : "1");
    default: return field == 0 ? toolHint(tool) : "";
  }
}

const char* percentModeName(PercentMode mode) {
  switch (mode) {
    case PercentMode::ApplyRate: return "Appliquer un taux";
    case PercentMode::FindRate: return "Trouver le taux";
    case PercentMode::InitialValue: return "Retrouver la valeur initiale";
    case PercentMode::Successive: return "Évolutions successives";
    case PercentMode::Reciprocal: return "Évolution réciproque";
    case PercentMode::Proportion: return "Proportion";
    default: return "";
  }
}

const char* percentFieldName(PercentMode mode, int field) {
  if (field < 0 || field > 1) return nullptr;
  switch (mode) {
    case PercentMode::ApplyRate: return field == 0 ? "Valeur initiale" : "Taux (%)";
    case PercentMode::FindRate: return field == 0 ? "Valeur initiale" : "Valeur finale";
    case PercentMode::InitialValue: return field == 0 ? "Valeur finale" : "Taux (%)";
    case PercentMode::Successive: return field == 0 ? "Taux 1 (%)" : "Taux 2 (%)";
    case PercentMode::Reciprocal: return field == 0 ? "Taux (%)" : nullptr;
    case PercentMode::Proportion: return field == 0 ? "Partie" : "Total";
    default: return nullptr;
  }
}

int percentFieldCount(PercentMode mode) { return mode == PercentMode::Reciprocal ? 1 : 2; }

}  // namespace lw::math
