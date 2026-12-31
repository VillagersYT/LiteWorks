#pragma once

#include "math/report.h"

// Console de calcul « à la KhiCAS » : une ligne = une commande
// « nom(arguments) » ou une expression seule. Le moteur remplit un Report
// comme les autres outils : les éléments Result forment la réponse courte
// affichée dans l'historique de la console ; les Step/Note/tableaux sont les
// étapes, consultables en ouvrant l'entrée.
//
// Saisie : même tampon que l'éditeur de l'app Maths (voir report.h : '*',
// '^', kSqrt, kInfinity, kLessEqual, kGreaterEqual, fonctions e^( ln( sin(
// cos( tan( pi…). Arguments séparés par des virgules ; listes et matrices
// entre crochets « [1,2;3,4] ». Le mot « ans » vaut le dernier résultat
// (fourni par l'interface, voir runCommand).
namespace lw::math {

// Exécute une ligne. `ans` : texte du dernier résultat (tampon, peut être
// vide), substitué au mot « ans ». Ne plante jamais : erreur = élément Error.
void runCommand(const char* line, const char* ans, Report& out);

// Réponse courte à reporter dans l'historique (et dans `ans`) : texte
// tampon (réutilisable comme saisie) du résultat principal, ou "" s'il n'y en
// a pas. Valide jusqu'au prochain runCommand.
const char* commandAnswer();

// Catalogue (boîte à outils de la console).
struct CommandInfo {
  const char* name;      // « factor »
  const char* insert;    // texte inséré : « factor( »
  const char* syntax;    // « factor(expression) »
  const char* help;      // une ligne en français
  const char* example;   // « factor(x^2-4) »
  uint8_t category;      // index dans commandCategory()
};
int commandCount();
const CommandInfo& commandInfo(int i);
int commandCategoryCount();
const char* commandCategory(int i);  // « Algèbre », « Analyse », …
// Formule associée à une entrée du catalogue, ou nullptr si sans objet.
const char* commandFormula(int i);
// Recherche ASCII insensible à la casse sur nom, alias, syntaxe et aide.
void commandInitSearch();  // précalcule les alias, sans constructeur global
bool commandMatches(int i, const char* query);
int commandMatchCount(const char* query);
int commandMatchAt(const char* query, int row);  // index kInfo, ou -1
// Collecte les index dans le même ordre que commandMatchAt, en une seule passe.
int commandCollectMatches(const char* query, uint8_t* out, int capacity);

}  // namespace lw::math
