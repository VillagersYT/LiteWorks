// Banc d'essai du moteur de calcul (src/math/), compilé pour le PC :
//   bash scripts/math-test.sh
// Affiche chaque compte rendu et vérifie le résultat final attendu.

#include <stdio.h>
#include <string.h>

#include "math/sym.h"
#include "math/report.h"

using namespace lw::math;

static Report g_report;
static int g_fail = 0, g_count = 0;
static char g_glyphs[256][8];
static int g_glyphCount = 0;

static void collectGlyphs(const char* t) {
  for (const unsigned char* p = (const unsigned char*)t; *p;) {
    if (*p < 0x80) {
      p++;
      continue;
    }
    int len = (*p >= 0xF0) ? 4 : (*p >= 0xE0) ? 3 : 2;
    char g[8] = {0};
    memcpy(g, p, len);
    bool known = false;
    for (int i = 0; i < g_glyphCount; i++)
      if (strcmp(g_glyphs[i], g) == 0) known = true;
    if (!known && g_glyphCount < 256) strcpy(g_glyphs[g_glyphCount++], g);
    p += len;
  }
}

static const char* kindName(Report::Kind k) {
  switch (k) {
    case Report::Kind::Title: return "TITRE ";
    case Report::Kind::Step: return "      ";
    case Report::Kind::Note: return "  (i) ";
    case Report::Kind::Result: return "  ==> ";
    case Report::Kind::Error: return "ERREUR";
    case Report::Kind::SignTable: return "SIGNES";
    case Report::Kind::VarTable: return "VARIAT";
  }
  return "?";
}

static void printReport(const Report& r) {
  for (int i = 0; i < r.count; i++) {
    const Report::Item& it = r.items[i];
    collectGlyphs(it.text);
    if ((int)strlen(it.text) >= Report::kTextSize) printf("!! texte trop long\n"), g_fail++;
    if (it.kind == Report::Kind::SignTable) {
      const SignTable& t = r.signTables[it.table];
      printf("%s  x : %s", kindName(it.kind), t.ends[0][0] ? t.ends[0] : "-∞");
      for (int j = 0; j < t.rootCount; j++) printf("  [%s]", t.roots[j]);
      printf("  %s", t.ends[1][0] ? t.ends[1] : "+∞");
      printf("\n");
      for (int row = 0; row < t.rowCount; row++) {
        collectGlyphs(t.labels[row]);
        printf("        %-24s %s\n", t.labels[row], t.cells[row]);
      }
      for (int j = 0; j < t.rootCount; j++) collectGlyphs(t.roots[j]);
    } else if (it.kind == Report::Kind::VarTable) {
      const VariationTable& v = r.varTable;
      printf("%s  %s :", kindName(it.kind), v.label);
      for (int j = 0; j < v.count; j++) {
        collectGlyphs(v.x[j]);
        collectGlyphs(v.y[j]);
        collectGlyphs(v.y2[j]);
        if (v.forbidden[j])
          printf(" [%s || %s | %s]", v.x[j], v.y[j], v.y2[j]);
        else
          printf(" [%s : %s]", v.x[j], v.y[j]);
        if (j < v.count - 1) printf(" %s", v.dir[j] > 0 ? "↗" : (v.dir[j] < 0 ? "↘" : "→"));
      }
      printf("\n");
    } else {
      printf("%s %s\n", kindName(it.kind), it.text);
    }
  }
  if (r.truncated) printf("  (tronqué)\n");
}

static bool hasItem(const Report& r, Report::Kind kind, const char* expected) {
  for (int i = 0; i < r.count; i++)
    if (r.items[i].kind == kind && strcmp(r.items[i].text, expected) == 0) return true;
  return false;
}

static void check(const char* label, Report::Kind kind, const char* expected) {
  g_count++;
  if (!expected) return;
  if (!hasItem(g_report, kind, expected)) {
    printf("!!!! ÉCHEC [%s] : attendu %s « %s »\n", label, kindName(kind), expected);
    g_fail++;
  }
}

static void T(Tool tool, const char* input, const char* expected, Report::Kind kind = Report::Kind::Result) {
  printf("\n### %s : %s\n", toolName(tool), input);
  run(tool, input, g_report);
  printReport(g_report);
  check(input, kind, expected);
}

static void E(Tool tool, const char* input, const char* expectedError) {
  T(tool, input, expectedError, Report::Kind::Error);
}

static void P(PercentMode mode, const char* a, const char* b, const char* expected,
              Report::Kind kind = Report::Kind::Result) {
  const char* fields[2] = {a, b};
  printf("\n### Pourcentages / %s : %s ; %s\n", percentModeName(mode), a, b ? b : "-");
  runPercent(mode, fields, g_report);
  printReport(g_report);
  check(percentModeName(mode), kind, expected);
}

// Phase 2 : outils d'analyse (champs multiples).
static void A(Tool tool, const char* f0, const char* f1, const char* f2, const char* expected,
              Report::Kind kind = Report::Kind::Result) {
  const char* fields[3] = {f0, f1 ? f1 : "", f2 ? f2 : ""};
  printf("\n### %s : %s | %s | %s\n", toolName(tool), f0, f1 ? f1 : "", f2 ? f2 : "");
  runFields(tool, fields, g_report);
  printReport(g_report);
  check(f0, kind, expected);
}

// Tableau de variations du dernier compte rendu, en texte compact.
static void varText(char* out, int size) {
  out[0] = 0;
  if (!g_report.hasVarTable) return;
  const VariationTable& v = g_report.varTable;
  int n = 0;
  for (int j = 0; j < v.count; j++) {
    if (v.forbidden[j])
      n += snprintf(out + n, size - n, "[%s || %s | %s]", v.x[j], v.y[j], v.y2[j]);
    else
      n += snprintf(out + n, size - n, "[%s : %s]", v.x[j], v.y[j]);
    if (j < v.count - 1) n += snprintf(out + n, size - n, " %s ", v.dir[j] > 0 ? "↗" : "↘");
  }
}

static void V(const char* expected) {
  char buf[512];
  varText(buf, sizeof buf);
  g_count++;
  if (strcmp(buf, expected) != 0) {
    printf("!!!! ÉCHEC [variations] : attendu « %s »\n                obtenu « %s »\n", expected, buf);
    g_fail++;
  }
}

// Dernière ligne (f'(x)) du dernier tableau de signes : « [-1] [1] : +0-0+ ».
static void SG(const char* expected) {
  char buf[256] = {0};
  if (g_report.signTableCount > 0) {
    const SignTable& t = g_report.signTables[g_report.signTableCount - 1];
    int n = 0;
    for (int j = 0; j < t.rootCount; j++) n += snprintf(buf + n, sizeof buf - n, "[%s] ", t.roots[j]);
    snprintf(buf + n, sizeof buf - n, ": %s", t.cells[t.rowCount - 1]);
  }
  g_count++;
  if (strcmp(buf, expected) != 0) {
    printf("!!!! ÉCHEC [signes] : attendu « %s »\n                obtenu « %s »\n", expected, buf);
    g_fail++;
  }
}

static void phase2() {
  const Tool Dv = Tool::Derivative, Tg = Tool::Tangent, Pr = Tool::Primitive, Ed = Tool::Differential,
             El = Tool::ExpLn, Li = Tool::Limits;
  const Report::Kind Err = Report::Kind::Error, Note = Report::Kind::Note, Step = Report::Kind::Step;
  // Dérivées et variations
  A(Dv, "x^3-3x+1", 0, 0, "f'(x) = 3x² - 3");
  SG("[-1] [1] : +0-0+");
  V("[-∞ : -∞] ↗ [-1 : 3] ↘ [1 : -1] ↗ [+∞ : +∞]");
  A(Dv, "(2x+1)/(x-3)", 0, 0, "f'(x) = -7/(x - 3)²");
  check("quotient", Step, "f'(x) = (2(x - 3) - (2x + 1)×1)/(x - 3)²");
  check("domaine", Note, "Ensemble de définition : D = ]-∞ ; 3[ ∪ ]3 ; +∞[");
  SG("[3] : -D-");
  V("[-∞ : 2] ↘ [3 || -∞ | +∞] ↘ [+∞ : 2]");
  A(Dv, "x*e^x", 0, 0, "f'(x) = (x + 1)e^x");
  check("produit", Step, "f'(x) = u'v + uv' = e^x + xe^x");
  V("[-∞ : 0] ↘ [-1 : -e^(-1)] ↗ [+∞ : +∞]");
  A(Dv, "e^(2x-1)", 0, 0, "f'(x) = 2e^(2x - 1)");
  check("composée", Note, "(e^u)' = u'e^u avec u = 2x - 1");
  V("[-∞ : 0] ↗ [+∞ : +∞]");
  A(Dv, "ln(x^2+1)", 0, 0, "f'(x) = 2x/(x² + 1)");
  V("[-∞ : +∞] ↘ [0 : 0] ↗ [+∞ : +∞]");
  A(Dv, "\x03(x^2+1)", 0, 0, "f'(x) = x/√(x² + 1)");
  V("[-∞ : +∞] ↘ [0 : 1] ↗ [+∞ : +∞]");
  A(Dv, "(x^2+1)e^(-x)", 0, 0, "f'(x) = -(x² - 2x + 1)e^(-x)");
  check("produit 2", Step, "f'(x) = u'v + uv' = 2xe^(-x) + (x² + 1)(-e^(-x))");
  SG("[1] : -0-");
  V("[-∞ : +∞] ↘ [1 : 2e^(-1)] ↘ [+∞ : 0]");
  A(Dv, "ln(x)/x", 0, 0, "f'(x) = (1 - ln(x))/x²");
  check("domaine ln", Note, "Ensemble de définition : D = ]0 ; +∞[");
  V("[0 : -∞] ↗ [e : e^(-1)] ↘ [+∞ : 0]");
  A(Dv, "xln(x)-x", 0, 0, "f'(x) = ln(x)");
  V("[0 : 0] ↘ [1 : -1] ↗ [+∞ : +∞]");
  A(Dv, "x+1/x", 0, 0, "f'(x) = (x² - 1)/x²");
  V("[-∞ : -∞] ↗ [-1 : -2] ↘ [0 || -∞ | +∞] ↘ [1 : 2] ↗ [+∞ : +∞]");
  A(Dv, "e^x-x", 0, 0, "f'(x) = e^x - 1");
  V("[-∞ : +∞] ↘ [0 : 1] ↗ [+∞ : +∞]");
  A(Dv, "1/(1+e^x)", 0, 0, "f'(x) = -e^x/(e^x + 1)²");
  V("[-∞ : 1] ↘ [+∞ : 0]");
  A(Dv, "\x03x", 0, 0, "f'(x) = 1/(2√x)");
  V("[0 : 0] ↗ [+∞ : +∞]");
  A(Dv, "x^4-2x^2", 0, 0, "f'(x) = 4x³ - 4x");
  SG("[-1] [0] [1] : -0+0-0+");
  A(Dv, "sin(2x)", 0, 0, "f'(x) = 2 cos(2x)");
  check("sin", Note, "Signe de f'(x) non déterminé : étude des variations non traitée");
  A(Dv, "ln(2x-4)", 0, 0, "f'(x) = 1/(x - 2)");
  V("[2 : -∞] ↗ [+∞ : +∞]");
  A(Dv, "x^2/(x^2-1)", 0, 0, "f'(x) = -2x/(x² - 1)²");
  V("[-∞ : 1] ↗ [-1 || +∞ | -∞] ↗ [0 : 0] ↘ [1 || -∞ | +∞] ↘ [+∞ : 1]");
  A(Dv, "x^3", 0, 0, "f'(x) = 3x²");
  SG("[0] : +0+");
  V("[-∞ : -∞] ↗ [0 : 0] ↗ [+∞ : +∞]");
  A(Dv, "(x-1)/(x+1)^2", 0, 0, "f'(x) = -(x - 3)/(x + 1)³");
  A(Dv, "5", 0, 0, "f'(x) = 0");
  A(Dv, "ln(x^2-1)", 0, 0, "f'(x) = 2x/(x² - 1)");
  check("deux intervalles", Note, "Ensemble de définition non déterminé : étude des variations non traitée");
  A(Dv, "ln(-x^2-1)", 0, 0, "f n'est définie pour aucun réel", Err);
  // Tangente
  A(Tg, "x^2", "1", 0, "y = 2x - 1");
  check("tangente", Step, "y = 2(x - 1) + 1");
  A(Tg, "e^x", "1", 0, "y = e×x");
  A(Tg, "ln(x)", "1", 0, "y = x - 1");
  A(Tg, "x^3-2x", "-1", 0, "y = x + 2");
  A(Tg, "e^(2x)", "0", 0, "y = 2x + 1");
  A(Tg, "1/x", "0", 0, "f n'est pas définie en a", Err);
  A(Tg, "\x03x", "0", 0, "f n'est pas dérivable en a", Err);
  A(Tg, "x^2", "", 0, "a : saisir l'abscisse du point de contact", Err);
  A(Tg, "x^2", "x", 0, "a : Valeur attendue (pas de x)", Err);
  // Primitives, intégrales
  A(Pr, "3x^2+2x", 0, 0, "F(x) = x³ + x²");
  A(Pr, "1/x", 0, 0, "F(x) = ln(x)");
  A(Pr, "2xe^(x^2)", 0, 0, "F(x) = e^(x²)");
  check("u'e^u", Note, "On reconnaît u'e^u, primitive e^u, avec u = x²");
  A(Pr, "(2x)/(x^2+1)", 0, 0, "F(x) = ln(x² + 1)");
  check("u'/u", Note, "On reconnaît u'/u, primitive ln(u) (u > 0), avec u = x² + 1");
  A(Pr, "e^(3x+1)", 0, 0, "F(x) = e^(3x + 1)/3");
  A(Pr, "x^2", "0", "3", "∫ de 0 à 3 f(x) dx = 9");
  A(Pr, "1/x", "1", "e", "∫ de 1 à e f(x) dx = 1");
  A(Pr, "2xe^(x^2)", "0", "1", "∫ de 0 à 1 f(x) dx = e - 1 ≈ 1,718");
  A(Pr, "e^(2x)", "0", "ln(3)", "∫ de 0 à ln 3 f(x) dx = 4");
  A(Pr, "1/x^2", 0, 0, "F(x) = -1/x");
  A(Pr, "(x^2+1)/x", 0, 0, "F(x) = ln(x) + x²/2");
  A(Pr, "cos(2x)", 0, 0, "F(x) = sin(2x)/2");
  A(Pr, "2x(x^2+1)^3", 0, 0, "F(x) = (x² + 1)^4/4");
  A(Pr, "1/\x03x", 0, 0, "F(x) = 2√x");
  A(Pr, "3/(2x+1)", 0, 0, "F(x) = 3 ln(2x + 1)/2");
  A(Pr, "ln(x)", 0, 0, "F(x) = x ln(x) - x");
  A(Pr, "xe^x", 0, 0, "F(x) = (x - 1)e^x");  // phase 5 : intégration par parties
  A(Pr, "e^x/x", 0, 0, "Primitive non reconnue pour e^x/x", Err);
  A(Pr, "1/x", "-1", "1", "f doit être définie et continue sur [a ; b]", Err);
  A(Pr, "x", "1", 0, "Intégrale : saisir les deux bornes a et b (ou aucune)", Err);
  // Équations différentielles
  A(Ed, "y'=2y", 0, 0, "y = Ce^(2x), C ∈ ℝ");
  A(Ed, "y'=-y+3", "0", "1", "y = 3 - 2e^(-x)");
  check("C", Step, "C = -2");
  A(Ed, "y'=2y+3", 0, 0, "y = Ce^(2x) - 3/2, C ∈ ℝ");
  A(Ed, "2y'+4y=1", "1", "0", "y = 1/4 - e^(-2x + 2)/4");
  check("forme", Step, "y' = -2y + 1/2 : a = -2, b = 1/2");
  A(Ed, "y'=5", "0", "2", "y = 5x + 2");
  A(Ed, "y'=xy", 0, 0, "Second membre non constant : seules y' = ay + b sont traitées", Err);
  A(Ed, "y=3", 0, 0, "Il manque y' dans l'équation", Err);
  A(Ed, "y'=y", "0", 0, "Condition initiale : saisir x₀ et y₀", Err);
  // Équations exp / ln
  A(El, "e^(2x-1)=3", 0, 0, "S = { (ln 3 + 1)/2 }");
  A(El, "ln(x+1)=2", 0, 0, "S = { e² - 1 }");
  A(El, "e^(2x)-3e^x+2=0", 0, 0, "S = { 0 ; ln 2 }");
  A(El, "ln(x)<1", 0, 0, "S = ]0 ; e[");
  A(El, "e^x=-2", 0, 0, "S = ∅");
  A(El, "e^x>-2", 0, 0, "S = ℝ");
  A(El, "e^(x^2)=e^(3x-2)", 0, 0, "S = { 1 ; 2 }");
  A(El, "ln(x+1)=ln(2x-3)", 0, 0, "S = { 4 }");
  A(El, "ln(x)=ln(2-x)", 0, 0, "S = { 1 }");
  A(El, "ln(x-3)=ln(1-x)", 0, 0, "S = ∅");
  A(El, "e^(2x+1)>1", 0, 0, "S = ]-1/2 ; +∞[");
  A(El, "ln(x)^2-ln(x)-2=0", 0, 0, "S = { e^(-1) ; e² }");
  A(El, "2e^x-6=0", 0, 0, "S = { ln 3 }");
  A(El, "ln(2x)>=ln(x+1)", 0, 0, "S = [1 ; +∞[");
  A(El, "e^(2x)+e^x+1=0", 0, 0, "S = ∅");
  A(El, "e^x=x", 0, 0, "Forme non reconnue : e^u = k, ln u = k, e^u = e^v, ln u = ln v, ae^(2x) + be^x + c = 0", Err);
  A(El, "e^x", 0, 0, "Il faut une équation (=) ou une inéquation (<, >, ≤, ≥)", Err);
  // Limites
  A(Li, "(2x^2+1)/(x^2-3)", "+\x04", 0, "lim (x→+∞) f(x) = 2");
  A(Li, "x^3-x", "-\x04", 0, "lim (x→-∞) f(x) = -∞");
  A(Li, "e^x/x^3", "+\x04", 0, "lim (x→+∞) f(x) = +∞");
  check("croissances", Note, "Croissances comparées : e^x l'emporte sur xⁿ, xⁿ l'emporte sur ln x");
  A(Li, "1/(x-2)", "2", 0, "lim (x→2, x < 2) f(x) = -∞");
  check("droite", Report::Kind::Result, "lim (x→2, x > 2) f(x) = +∞");
  A(Li, "x*e^x", "-inf", 0, "lim (x→-∞) f(x) = 0");
  A(Li, "ln(x)/x", "+\x04", 0, "lim (x→+∞) f(x) = 0");
  A(Li, "xln(x)", "0", 0, "lim (x→0, x > 0) f(x) = 0");
  A(Li, "(x^2-1)/(x-1)", "1", 0, "lim (x→1) f(x) = 2");
  A(Li, "e^x-x", "+\x04", 0, "lim (x→+∞) f(x) = +∞");
  A(Li, "x^2-e^x", "+\x04", 0, "lim (x→+∞) f(x) = -∞");
  A(Li, "ln(x)", "0", 0, "lim (x→0, x > 0) f(x) = -∞");
  A(Li, "x^2+1", "2", 0, "lim (x→2) f(x) = 5");
  A(Li, "1/x^2", "0", 0, "lim (x→0) f(x) = +∞");
  A(Li, "e^(-x)", "+\x04", 0, "lim (x→+∞) f(x) = 0");
  A(Li, "(3x+1)/(x^2+1)", "-\x04", 0, "lim (x→-∞) f(x) = 0");
  A(Li, "sin(x)", "+\x04", 0, "Limite non déterminée par ces méthodes", Err);
  A(Li, "x", "", 0, "Point : saisir a, +∞ ou -∞ (boîte à outils)", Err);
  A(Li, "x", "+\x04\x04", 0, "Point : +∞, -∞ ou un nombre", Err);

  printf("\n== Nœuds symboliques (cas ordinaires) : %d / %d au plus haut, profondeur %d\n", g_snPeak, kMaxSNodes,
         g_simpDepthPeak);

  // Robustesse (phase 2).
  const char* nasty[] = {
      "e^(e^(e^(e^(x))))", "ln(ln(ln(x)))", "x^20*e^(x^20)", "1/0", "ln(0)", "ln(-1)", "\x03(-4)", "e^(1000x)",
      "(x+1)^20/(x-1)^20", "ln(x)/ln(x)", "e^x^x", "sin(cos(sin(x)))", "1/(x^2+1)^20", "e^(x)/e^(x)", "x/0",
      "y'=y'", "e", "0", "x", "1/x-1/x", "\x03x\x03x\x03x\x03x", "(((((((x)))))))", "ln(e^(x^2))", "1/(e^x-1)",
      "ln(x^2-1)", "1/ln(x)", "e^(1/x)", "x^-20", "e^(x^2)-e^(x^2)", "(x-1)(x-2)(x-3)(x-4)(x-5)(x-6)(x-7)",
      "1/((x-1)(x-2)(x-3)(x-4)(x-5)(x-6)(x-7))", "e^(2x)-3e^x+2", "ln(x)^2", "x^(1/2)", "99999999999x^20",
      "e^(99999x)/x", "ln(99999999999999)", "e^(ln(x))", "\x03(x^2)", "x^2=ln(x)", "ln(x)<ln(x)", "e^x<0",
      "1/x+1/(x+1)+1/(x+2)+1/(x+3)+1/(x+4)+1/(x+5)+1/(x+6)", "e^x+e^(2x)+e^(3x)+e^(4x)+e^(5x)+e^(6x)+e^(7x)",
      "cos(x)/sin(x)", "\x04", "e^", "ln", "ln()", "y", "2y'=", "x^2^2^2^2",
  };
  const char* second[] = {"", "0", "+\x04", "-1", "e", "1/0", "ln(-1)"};
  for (const char* in : nasty)
    for (int t = (int)Tool::Derivative; t < (int)Tool::kCount; t++)
      for (const char* s2 : second) {
        if (toolFieldCount((Tool)t) < 2 && s2[0]) continue;
        printf("\n### [robustesse] %s : %s | %s\n", toolName((Tool)t), in, s2);
        const char* fields[3] = {in, s2, s2};
        runFields((Tool)t, fields, g_report);
        printReport(g_report);
      }
}
int main() {
  const Tool X = Tool::Expand, F = Tool::Factor, S = Tool::Solve, Q = Tool::Quadratic, Fr = Tool::Fractions;

  // Développer
  T(X, "(2x+1)(x-3)", "A = 2x² - 5x - 3");
  T(X, "(x+3)^2", "A = x² + 6x + 9");
  T(X, "(2x-5)^2", "A = 4x² - 20x + 25");
  T(X, "(x+2)(x-2)", "A = x² - 4");
  T(X, "-(x+1)(x-2)+3x", "A = -x² + 4x + 2");
  T(X, "(a+b)^3", "A = a³ + 3a²b + 3ab² + b³");
  T(X, "3x(x-4)-2(x+1)", "A = 3x² - 14x - 2");
  T(X, "(1-x)^2", "A = x² - 2x + 1");
  T(X, "(3+x)(x-3)", "A = x² - 9");
  T(X, "2(x+1)(x+3)", "A = 2x² + 8x + 6");
  T(X, "x^2+1", "A = x² + 1");
  T(X, "5-(2x-3)", "A = -2x + 8");
  T(X, "(x+1)/2+x/3", "A = 5x/6 + 1/2");
  T(X, "(a+b+c)^2", "A = a² + 2ab + 2ac + b² + 2bc + c²");
  T(X, "(x+1)^5", "A = x^5 + 5x^4 + 10x³ + 10x² + 5x + 1");
  T(X, "(x+1)^20", nullptr);
  T(X, "0.5x(2x+4)", "A = x² + 2x");
  T(X, "2*3", "A = 6");
  T(X, "-(x-1)", "A = -x + 1");
  T(X, "(x^2+1)^2-(x^2-1)^2", "A = 4x²");
  E(X, "1/x", "Division par une expression contenant une lettre : non gérée");
  E(X, "(a+b+c+d)^7", "Expression trop grande (trop de termes)");
  E(X, "2x+", "Expression incomplète");
  E(X, "(x+1", "Parenthèse manquante");
  E(X, "x+1)", "Parenthèse en trop");
  E(X, "x^21", "Exposant trop grand (20 au plus)");
  E(X, "x^-1", "Exposant négatif : non géré");
  E(X, "x^y", "Exposant : nombre entier attendu (pas de lettre)");
  E(X, "x=1", "Pas de signe =, <, >, ≤ ou ≥ pour cet outil");
  E(X, "", "Saisie vide");
  E(X, "abcde", "4 lettres au plus");
  E(X, "x#2", "Caractère non reconnu");

  // Factoriser
  T(F, "x^2-9", "A = (x - 3)(x + 3)");
  T(F, "4x^2+12x+9", "A = (2x + 3)²");
  T(F, "2x^2-8", "A = 2(x - 2)(x + 2)");
  T(F, "x^2+x-6", "A = (x + 3)(x - 2)");
  T(F, "2x^2-5x-3", "A = (2x + 1)(x - 3)");
  T(F, "x^2-2", "A = (x + √2)(x - √2)");
  T(F, "x^2+1", "A = x² + 1");
  T(F, "(x+1)(2x-3)+(x+1)(x+5)", "A = (x + 1)(3x + 2)");
  T(F, "(x-1)(x+2)+(1-x)(3x)", "A = -2(x - 1)²");
  T(F, "x^3-6x^2+11x-6", "A = (x - 1)(x - 2)(x - 3)");
  T(F, "6x^3-9x^2", "A = 3x²(2x - 3)");
  T(F, "x^4-1", "A = (x - 1)(x + 1)(x² + 1)");
  T(F, "4a^2-9b^2", "A = (2a - 3b)(2a + 3b)");
  T(F, "a^2+2ab+b^2", "A = (a + b)²");
  T(F, "-x^2+2x-1", "A = -(x - 1)²");
  T(F, "x^2-x-1", "A = (x - (1 - √5)/2)(x - (1 + √5)/2)");
  T(F, "x(x+1)+2(x+1)", "A = (x + 1)(x + 2)");
  T(F, "x^2+xy", "A = x(x + y)");
  T(F, "x^3+1", "A = (x + 1)(x² - x + 1)");
  T(F, "x^2/2-2", "A = (1/2)(x - 2)(x + 2)");
  T(F, "7", "A = 7");

  // Résoudre
  T(S, "3x+5=2x-1", "S = { -6 }");
  T(S, "2(x-1)<=5x+4", "S = [-2 ; +∞[");
  T(S, "x^2-5x+6=0", "S = { 2 ; 3 }");
  T(S, "x^2+x+1=0", "S = ∅");
  T(S, "x^2=2", "S = { -√2 ; √2 }");
  T(S, "(x+1)(2x-3)=0", "S = { -1 ; 3/2 }");
  T(S, "x^2-4>0", "S = ]-∞ ; -2[ ∪ ]2 ; +∞[");
  T(S, "-x^2+2x+3>=0", "S = [-1 ; 3]");
  T(S, "x^3-x>0", "S = ]-1 ; 0[ ∪ ]1 ; +∞[");
  T(S, "0x=0", "S = ℝ");
  T(S, "x+1=x", "S = ∅");
  T(S, "x+1<x+2", "S = ℝ");
  T(S, "-2x>4", "S = ]-∞ ; -2[");
  T(S, "(x-1)^2<=0", "S = { 1 }");
  T(S, "(x-1)^2>0", "S = ]-∞ ; 1[ ∪ ]1 ; +∞[");
  T(S, "(x-2)(3-x)<0", "S = ]-∞ ; 2[ ∪ ]3 ; +∞[");
  T(S, "x^3-6x^2+11x-6=0", "S = { 1 ; 2 ; 3 }");
  T(S, "t^2+t-1=0", "S = { (-1 - √5)/2 ; (-1 + √5)/2 }");
  T(S, "x^2+1<0", "S = ∅");
  T(S, "x(x-2)>=0", "S = ]-∞ ; 0] ∪ [2 ; +∞[");
  T(S, "x/2+1/3=1", "S = { 4/3 }");
  E(S, "x+y=1", "Une seule inconnue attendue");
  E(S, "x+1", "Il faut une équation (=) ou une inéquation (<, >, ≤, ≥)");
  E(S, "x=1=2", "Une seule relation (=, <, >, ≤, ≥) attendue");

  // Second degré
  T(Q, "2x^2-4x-6", "f(x) = a(x - α)² + β = 2(x - 1)² - 8");
  T(Q, "x^2+2x+5", "f(x) = a(x - α)² + β = (x + 1)² + 4");
  T(Q, "-x^2+3x", "f(x) = a(x - α)² + β = -(x - 3/2)² + 9/4");
  T(Q, "-x^2+3x", "f(x) = a(x - x₁)(x - x₂) = -x(x - 3)", Report::Kind::Step);
  T(Fr, "(1/2-1/3)*6/5", "A = 1/6 × 6/5", Report::Kind::Step);
  T(Fr, "2*3/4", "A = 3/2");
  T(Q, "x^2-2x+1", "f(x) = a(x - x₀)² = (x - 1)²", Report::Kind::Step);
  T(S, "x^2-2x+1=0", "S = { 1 }");
  T(S, "4x^2+4x+1<=0", "S = { -1/2 }");
  T(Q, "x^2-2", "f(x) = a(x - α)² + β = x² - 2");
  E(Q, "x^3", "Ce n'est pas un trinôme du second degré");
  E(Q, "5", "Il faut une lettre, par exemple x");

  // Fractions
  T(Fr, "2/3+5/4", "A = 23/12");
  T(Fr, "(1/2-1/3)*6/5", "A = 1/5");
  T(Fr, "2/3/(4/5)", "A = 5/6");
  T(Fr, "(2/3)^2+0.25", "A = 25/36");
  T(Fr, "18/12+1", "A = 5/2");
  T(Fr, "2+3*4-5*2", "A = 4");
  T(Fr, "-1/2-(-1/3)", "A = -1/6");
  T(Fr, "1/3", "A = 1/3");
  E(Fr, "1/0", "Division par zéro");
  E(Fr, "1/(1/2-1/2)", "Division par zéro");
  E(Fr, "x/2", "Pas de lettre dans un calcul de fractions");
  E(Fr, "999999999999*999999999*99999", "Nombres trop grands pour un calcul exact");

  // Pourcentages
  P(PercentMode::ApplyRate, "50", "20", "Valeur finale : 60");
  P(PercentMode::ApplyRate, "80", "-15", "Valeur finale : 68");
  P(PercentMode::FindRate, "50", "60", "Hausse de 20 %");
  P(PercentMode::FindRate, "60", "40", "Baisse de 100/3 % (≈ 33,33 %)");
  P(PercentMode::InitialValue, "60", "20", "Valeur initiale : 50");
  P(PercentMode::Successive, "10", "20", "Évolution globale : hausse de 32 %");
  P(PercentMode::Successive, "20", "-20", "Évolution globale : baisse de 4 %");
  P(PercentMode::Reciprocal, "25", nullptr, "Évolution réciproque : baisse de 20 %");
  P(PercentMode::Proportion, "30", "120", "Proportion : 25 %");
  P(PercentMode::Proportion, "1/3", "2", "Proportion : 50/3 % (≈ 16,67 %)");
  P(PercentMode::ApplyRate, "12.5", "2.5", "Valeur finale : 12,8125");
  P(PercentMode::FindRate, "0", "10", "La valeur initiale doit être non nulle", Report::Kind::Error);
  P(PercentMode::ApplyRate, "x", "10", "Valeur initiale : nombre attendu (pas de lettre)", Report::Kind::Error);
  P(PercentMode::ApplyRate, "", "10", "Valeur initiale : Saisie vide", Report::Kind::Error);

  phase2();

  // Robustesse (pas de vérification de texte : le banc cherche les plantages).
  const char* nasty[] = {
      "((((((((((((((((((((((((((((x))))))))))))))))))))))))))))",
      "--------------------------------------------------x",
      "x^20^20",
      "(x+y+z+t)^4",
      "(x+1)^20*(x-1)^20",
      "99999999999999999*99999999999999999",
      "1/3+1/7+1/11+1/13+1/17+1/19+1/23+1/29+1/31+1/37+1/41+1/43+1/47",
      "x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x",
      "(x+1)(x+2)(x+3)(x+4)(x+5)(x+6)(x+7)(x+8)",
      "....",
      "2..3",
      "()",
      "x^2^2^2",
      "123456789012345678901234567890",
      "(x-1)(x-2)(x-3)(x-4)(x-5)(x-6)(x-7)",
      "0.000000000000001x",
      "x^20-1",
      "(2x+3)^0",
      "0^0",
      "a^2b^2-c^2d^2",
  };
  for (const char* in : nasty)
    for (int t = 0; t < (int)Tool::Percentages; t++) {
      printf("\n### [robustesse] %s : %s\n", toolName((Tool)t), in);
      run((Tool)t, in, g_report);
      printReport(g_report);
    }
  const char* nastyRel[] = {"x^6-1>0", "(x-1)(x-2)(x-3)(x-4)(x-5)(x-6)(x-7)>0", "x^5+x+1=0", "x^4-5x^2+4<=0",
                            "(x^2+1)(x-1)<0", "x^2<x^2", "x<=", "=1", "1=1", "1<0"};
  for (const char* in : nastyRel) {
    printf("\n### [robustesse] Résoudre : %s\n", in);
    run(Tool::Solve, in, g_report);
    printReport(g_report);
  }

  printf("\n== Réserve de polynômes : %d / %d au plus haut\n", lw::math::g_poolPeak, lw::math::kPoolSize);
  printf("== Nœuds symboliques : %d / %d au plus haut, profondeur %d\n", lw::math::g_snPeak, lw::math::kMaxSNodes,
         lw::math::g_simpDepthPeak);
  printf("\n== Caractères non ASCII émis :");
  for (int i = 0; i < g_glyphCount; i++) printf(" %s", g_glyphs[i]);
  printf("\n== %d vérifications, %d échec(s)\n", g_count, g_fail);
  return g_fail ? 1 : 0;
}
