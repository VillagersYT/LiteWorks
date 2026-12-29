#pragma once

#include <stdint.h>

namespace lw {

// Organisation de l'accueil : ordre des extensions et dossiers (imbriqués,
// 3 niveaux au plus). Sauvegardée dans lwhome.sav.
//
// Une liste de nœuds, chacun avec son conteneur (accueil ou dossier) : les
// enfants d'un conteneur sont les nœuds qui le désignent, dans l'ordre de la
// liste. Une app est reconnue par une empreinte de son nom (stable même si
// l'ordre des apps change d'une version à l'autre).
struct HomeLayout {
  static constexpr int kMaxNodes = 48;
  static constexpr int kMaxFolders = 16;
  static constexpr int kMaxDepth = 3;
  static constexpr uint8_t kHome = 0xFF;
  static constexpr int kNameSize = 20;

  struct Node {
    uint32_t key;     // app : empreinte du nom ; dossier : index du dossier
    uint8_t parent;   // kHome ou index du dossier
    uint8_t folder;   // 1 : nœud dossier
    uint8_t pad[2];
  };
  struct Folder {
    char name[kNameSize];
    int32_t color;  // index dans kFolderColors
    int32_t used;
  };

  char magic[4] = {'L', 'W', 'H', '1'};
  // 1 : jeux rangés à la racine de « Mini-jeux » ; 2 : chaque jeu dans un
  // sous-dossier ; 3 : « Outils » avant « Mini-jeux », Bloc-notes dans Outils ;
  // 4 : anciens utilitaires dans Outils ; 5 : app Temps unique à la place des
  // 4 apps de temps, Maths en 1re tuile et Temps juste après (migrations
  // faites une fois par Shell::syncLayout).
  uint32_t version = 2;
  int32_t valid = 0;  // 0 : jamais construite (disposition par défaut)
  int32_t count = 0;
  Node nodes[kMaxNodes] = {};
  Folder folders[kMaxFolders] = {};

  // Profondeur d'un conteneur : accueil 0, dossier de l'accueil 1...
  int depth(uint8_t container) const;
  int nodeOfFolder(int folder) const;  // -1 si absent
  // Hauteur du sous-arbre d'un nœud (1 pour une app ou un dossier vide).
  int height(int node) const;
  // Déplacements d'un nœud parmi ses voisins (entre dans un dossier voisin,
  // ou en sort aux extrémités). Renvoient false si rien n'a bougé.
  bool moveUp(int node);
  bool moveDown(int node);
  bool moveOut(int node);
  int createFolder(const char* name, int color);  // index du nœud, -1 si plein
  void deleteFolder(int node);  // les enfants prennent sa place
  // Nœud à la position `index` de la liste, déplacé juste avant `before`
  // (ou à la fin si before == count). Renvoie le nouvel index.
  int relocate(int index, int before);
};

uint32_t homeKey(const char* name);

// Couleurs proposées pour les dossiers.
constexpr int kFolderColorCount = 8;
extern const uint32_t kFolderColors[kFolderColorCount];

}  // namespace lw
