#pragma once

#include <stdint.h>

namespace lw {

// Réserve commune aux grosses apps, jamais ouvertes en même temps : Maths,
// Échecs, le mini-jeu ouvert, la console Python et les plugins (machine
// virtuelle partagée, script::sharedVm(), toujours au début de la réserve).
// Sa taille est celle du plus gros utilisateur (src/apps/app_arena.cpp).
//
// Un utilisateur prend la réserve à l'ouverture (acquire) et y construit son
// état ; quand un autre la prend, le contenu précédent est perdu : ce qui doit
// survivre est sauvegardé ailleurs (lwgames.sav, statiques hors réserve).
// L'ancien propriétaire le voit avec owns() et repart d'un état neuf.
//
// Le Shell ne dessine que l'app ouverte en dernier (et pendant sa fermeture,
// avant qu'une autre ne s'ouvre) : le propriétaire reste valide tant que
// personne d'autre n'a pris la réserve.
class AppArena {
 public:
  // Taille en octets (alignement : 8).
  static uint32_t size();
  // Début de la réserve, sans la prendre.
  static void* base();
  // Prend la réserve pour `owner` et renvoie son début. Si `owner` l'avait
  // déjà, son contenu est intact ; sinon, celui du précédent est perdu.
  static void* acquire(const void* owner);
  static bool owns(const void* owner) { return owner && s_owner == owner; }
  // Propriétaire actuel (nullptr : personne).
  static const void* owner() { return s_owner; }

 private:
  static const void* s_owner;
};

}  // namespace lw
