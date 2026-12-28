#pragma once

#include "core/canvas.h"
#include "core/home_layout.h"
#include "core/input.h"
#include "core/mathx.h"
#include "core/theme.h"

namespace lw {

class Shell;

// Paramètres > Extensions et dossiers : l'accueil en arbre (apps et
// dossiers, dans leur ordre). Activer / désactiver, déplacer (dans, hors et
// entre les dossiers), créer, renommer, recolorer, supprimer des dossiers.
class HomeOrganizer {
 public:
  void open(Shell& shell);
  // true : l'organiseur se ferme (Retour).
  bool update(Shell& shell, const Input& in, uint32_t dtMs, bool& redraw);
  void draw(Canvas& c, const Palette& p, float opacity) const;
  bool usesXnt() const { return m_renaming; }

 private:
  static constexpr int kRowH = 22, kTop = 40, kBottom = 204;
  struct Row {
    int8_t node;   // -1 : « Nouveau dossier »
    uint8_t depth;
  };

  void rebuild(Shell& shell);
  void flatten(const HomeLayout& l, uint8_t container, int depth);
  int rowOfNode(int node) const;
  int findNode(const HomeLayout& l, const HomeLayout::Node& n) const;
  void startRename(int folder, bool fresh);
  void updateRename(Shell& shell, const Input& in);
  void applied(Shell& shell);  // l'accueil suit les changements
  void drawRow(Canvas& c, const Palette& p, int index, float y, uint8_t a) const;
  void snapRows();

  Shell* m_shell = nullptr;
  Row m_rows[HomeLayout::kMaxNodes + 1];
  int m_rowCount = 0;
  // Animation des lignes : chaque ligne glisse de son ancienne place (rang,
  // retrait) vers la nouvelle quand l'arbre change (déplacement, dossier).
  HomeLayout::Node m_rowId[HomeLayout::kMaxNodes + 1] = {};  // identité (folder = 2 : « Nouveau dossier »)
  float m_rowPos[HomeLayout::kMaxNodes + 1] = {};
  float m_rowDepth[HomeLayout::kMaxNodes + 1] = {};
  bool m_rowsMoving = false;
  int m_cursor = 0;
  bool m_holding = false;
  HomeLayout::Node m_held{};
  Spring m_scroll, m_highlight;
  float m_time = 0;
  // Saisie du nom d'un dossier.
  bool m_renaming = false;
  int m_renameFolder = -1;
  bool m_renameFresh = false;  // dossier tout juste créé : Retour l'annule
  bool m_upper = true;
  char m_text[HomeLayout::kNameSize] = {};
  int m_len = 0;
  char m_toast[40] = {};
  float m_toastMs = 0;
};

}  // namespace lw
