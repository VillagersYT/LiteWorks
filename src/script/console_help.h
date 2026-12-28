#pragma once

#include <stdint.h>

// Outils de la console Python : aide (help(), help(nom)) et catalogue de la
// boîte à outils (src/apps/python_app). Une seule table pour les deux.
namespace lw::script {

struct HelpEntry {
  const char* name;    // nom cherché par help(nom)
  uint8_t category;
  const char* insert;  // texte inséré depuis le catalogue
  const char* syntax;  // affiché
  const char* text;    // explication courte
};

int helpCategoryCount();
const char* helpCategory(int category);
int helpCount();
const HelpEntry& helpEntry(int i);
// Première entrée de ce nom (nullptr : inconnue).
const HelpEntry* findHelp(const char* name, int length);

}  // namespace lw::script
