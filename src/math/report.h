#pragma once

#include <stdint.h>

// Contrat entre le moteur de calcul (src/math/, outils pas à pas) et l'app
// Maths (src/apps/maths_app.*, affichage). Le moteur remplit un Report ;
// l'app l'affiche (lignes repliées à la largeur de l'écran, tableaux dessinés).
//
// Textes : UTF-8, notation linéaire lisible : « x² », « x³ », « x^5 »,
// « × » pour un produit explicite, « / » pour une fraction, « √ », « Δ »,
// « ≤ », « ≥ », « ∞ », « ∪ », « ∅ », « ℝ », « α », « β », « x₁ », « x₂ ».
// Nombres décimaux affichés avec une virgule (« 0,25 »).

namespace lw::math {

// Saisie (tampon de l'éditeur) : ASCII, chiffres, '.', '+', '-', '*', '/',
// '^', '(', ')', lettres a-z (une lettre = une variable), '=', '<', '>',
// kLessEqual (≤) et kGreaterEqual (≥). Multiplication implicite : « 2x »,
// « 3(x+1) », « (x+1)(x-2) », « ab ».
//
// Outils d'analyse (phase 2) : la seule variable est x ; « e » est la
// constante d'Euler. Fonctions : « e^(…) » ou « exp(…) », « ln(…) »,
// kSqrt (√) ou « sqrt(…) », « sin(…) », « cos(…) » (radians). Équation
// différentielle : « y » et « y' ». Limites : kInfinity (∞), « +∞ », « -∞ »
// (ou « inf »). Exposants entiers (négatifs acceptés), ou 1/2 (racine).
constexpr char kLessEqual = 1;
constexpr char kGreaterEqual = 2;
constexpr char kSqrt = 3;
constexpr char kInfinity = 4;
constexpr int kInputCapacity = 96;

enum class Tool : uint8_t {
  Expand,       // Développer et réduire
  Factor,       // Factoriser
  Solve,        // Équation ou inéquation (1 inconnue)
  Quadratic,    // Second degré : étude complète de f(x)
  Fractions,    // Calcul de fractions pas à pas (sans lettre)
  Percentages,  // Pourcentages (plusieurs champs, voir PercentMode)
  // Analyse (phase 2). Plusieurs champs : voir toolFieldCount / runFields.
  Derivative,    // Dérivée pas à pas et étude des variations
  Tangent,       // Tangente : f(x) ; a
  Primitive,     // Primitive ; intégrale si les bornes a, b sont données
  Differential,  // Équation y' = ay + b ; condition initiale facultative
  ExpLn,         // Équations / inéquations avec exp et ln
  Limits,        // Limite de f en un point ou en ±∞
  // Phase 3 (math/phase3.*) : arithmétique et algèbre.
  Arithmetic,  // PGCD, Bézout, décomposition, congruences…
  Complex,     // Nombres complexes
  Matrix,      // Matrices, systèmes
  // Phase 4 (math/phase4.*) : géométrie et trigonométrie.
  Triangle,      // Triangles : Pythagore, Thalès, trigonométrie, Al-Kashi
  Trigonometry,  // Valeurs exactes, cercle, équations trigonométriques
  Vectors,       // Vecteurs, droites, repère
  kCount
};

enum class PercentMode : uint8_t {
  ApplyRate,      // valeur, taux % -> valeur finale
  FindRate,       // valeur initiale, valeur finale -> taux
  InitialValue,   // valeur finale, taux % -> valeur initiale
  Successive,     // taux 1 %, taux 2 % -> taux global
  Reciprocal,     // taux % -> taux réciproque
  Proportion,     // partie, total -> pourcentage
  kCount
};

struct SignTable {
  static constexpr int kMaxRoots = 6, kMaxRows = 6, kTextSize = 28;
  int rootCount = 0;
  char roots[kMaxRoots][kTextSize];  // valeurs remarquables, croissantes
  int rowCount = 0;                  // dernière ligne = le produit / la fonction
  char labels[kMaxRows][kTextSize];  // ex. « x - 3 », « f(x) »
  // Par ligne : 2*rootCount+1 cases, alternativement intervalle puis valeur :
  // '+', '-' pour un intervalle ; '0' (s'annule), '|' (rien) ou 'D' (valeur
  // interdite, double barre) pour une valeur.
  char cells[kMaxRows][2 * kMaxRoots + 2];
  // Bornes de la ligne des x ; vide : « -∞ » et « +∞ ».
  char ends[2][12];
};

// Tableau de variations : colonnes (bornes comprises), sens de variation entre
// deux colonnes, valeurs (vide : non indiquée). Une colonne « interdite »
// (asymptote verticale, valeur exclue) est tracée avec une double barre, avec
// la limite à gauche (`y`) et à droite (`y2`).
struct VariationTable {
  static constexpr int kMaxCols = 7, kText = 20;
  char label[kText];       // « f(x) »
  int count;               // colonnes, 2 au moins
  char x[kMaxCols][kText];
  char y[kMaxCols][kText];
  char y2[kMaxCols][kText];
  bool forbidden[kMaxCols];
  int8_t dir[kMaxCols];    // entre x[i] et x[i+1] : 1 croissante, -1 décroissante, 0 constante
};

struct Report {
  enum class Kind : uint8_t {
    Title,      // titre de section (couleur d'accent)
    Step,       // étape de calcul
    Note,       // remarque, règle utilisée (texte secondaire)
    Result,     // résultat final (mis en valeur)
    Error,      // erreur (saisie, nombres trop grands…)
    SignTable,  // tableau de signes n° `table`
    VarTable,   // tableau de variations n° `table`
  };
  static constexpr int kMaxItems = 48, kTextSize = 112, kMaxSignTables = 2;

  struct Item {
    Kind kind;
    uint8_t table;
    char text[kTextSize];
  };

  Item items[kMaxItems];
  int count = 0;
  SignTable signTables[kMaxSignTables];
  int signTableCount = 0;
  VariationTable varTable;
  bool hasVarTable = false;
  bool truncated = false;  // plus de kMaxItems lignes

  void clear() {
    count = 0;
    signTableCount = 0;
    hasVarTable = false;
    truncated = false;
  }
};

// Point d'entrée du moteur. `input` : tampon de saisie (voir plus haut).
// Pour Percentages : `fields` (expressions numériques) selon `mode`, 2 au plus
// (Reciprocal n'en utilise qu'un). Ne plante jamais : toute erreur devient un
// élément Error. Toute la mémoire de travail est statique.
void run(Tool tool, const char* input, Report& out);
void runPercent(PercentMode mode, const char* const fields[2], Report& out);
// Outils à plusieurs champs (Tangent, Primitive, Differential, Limits ; les
// autres n'utilisent que fields[0]). Champs facultatifs : chaîne vide.
constexpr int kMaxFields = 3;
void runFields(Tool tool, const char* const fields[kMaxFields], Report& out);
int toolFieldCount(Tool tool);                    // 1 à 3 (Percentages : 2)
const char* toolFieldName(Tool tool, int field);  // nullptr : champ unique
const char* toolFieldHint(Tool tool, int field);  // exemple de saisie du champ
bool isAnalysisTool(Tool tool);                   // phases 2 à 4 : outils à champs (runFields)
inline bool isPhase3Tool(Tool t) { return t >= Tool::Arithmetic && t <= Tool::Matrix; }
inline bool isPhase4Tool(Tool t) { return t >= Tool::Triangle && t <= Tool::Vectors; }

// Libellés pour l'interface.
const char* toolName(Tool tool);
const char* toolHint(Tool tool);  // exemple de saisie, ex. « (2x + 1)(x - 3) »
const char* percentModeName(PercentMode mode);
const char* percentFieldName(PercentMode mode, int field);  // nullptr : pas de champ
int percentFieldCount(PercentMode mode);

}  // namespace lw::math
