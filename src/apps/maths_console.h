#pragma once

#include "core/canvas.h"
#include "core/input.h"
#include "core/mathx.h"
#include "core/theme.h"
#include "math/command.h"
#include "ui/math_editor.h"

namespace lw {

// Console de l'app Maths, « à la KhiCAS » : historique des commandes (saisie
// à gauche, réponse courte à droite), ligne de saisie en bas, catalogue des
// commandes dans la boîte à outils. Les étapes d'une entrée s'ouvrent dans
// l'écran de compte rendu de MathsApp (mêmes tableaux que les outils du menu).
//
// Touches (saisie) : OK / EXE calculer ; ↑ historique ; Boîte à outils
// catalogue ; var symboles (= < > ≤ ≥ ; [ ]) ; Ans « ans » (et un opérateur
// sur saisie vide commence par « ans ») ; Suppr efface un caractère ;
// Shift+Suppr vide la saisie ; Retour efface la saisie, puis revient au menu.
// Touches (entrée choisie) : ↑↓ choisir (↓ après la dernière : saisie) ; OK
// copie la saisie de l'entrée ; → copie sa réponse ; EXE ou var : étapes ;
// Suppr efface l'entrée ; Shift+Suppr vide tout l'historique ; Retour :
// saisie ; une autre touche tape dans la saisie.
class MathsConsole {
 public:
  static constexpr int kMaxEntries = 20;
  static constexpr int kAnswerSize = 100;

  struct Result {
    bool redraw = false;
    bool exit = false;  // Retour sur saisie vide : menu Maths
    int steps = -1;     // entrée dont il faut ouvrir les étapes
  };

  void init();    // une fois : réglages de l'éditeur
  void resume();  // retour sur l'écran (depuis le menu ou les étapes)
  // `scratch` : compte rendu de travail (celui de MathsApp).
  Result update(const Input& in, uint32_t dtMs, math::Report& scratch);
  void draw(Canvas& c, const Palette& p, float opacity) const;
  // Rendu en deux temps (évite de dessiner ce que le catalogue cache) :
  // tout sauf le catalogue, puis le catalogue.
  void drawBody(Canvas& c, const Palette& p, float opacity) const;
  void drawOverlay(Canvas& c, const Palette& p, float opacity, const Rect& hidden) const;
  // Zone entièrement couverte par le catalogue ouvert (panneau de verre
  // opaque) : ce qui est dessous n'a pas besoin d'être dessiné.
  bool hiddenRect(const Palette& p, float opacity, Rect& out) const;

  // Relance l'entrée `index` (avec le « ans » de l'époque) pour afficher ses
  // étapes ; `title` reçoit la saisie telle qu'affichée.
  void runSteps(int index, math::Report& out, char* title, int titleSize) const;

 private:
  enum Kind : uint8_t { kValue, kText, kError };
  enum Flags : uint8_t { kSteps = 1 };
  struct Entry {
    char input[math::kInputCapacity + 1];
    char answer[kAnswerSize];  // kValue : tampon (copiable) ; sinon texte affiché
    uint8_t kind;
    uint8_t flags;
  };
  struct Layout {
    int16_t y, h;
    uint8_t inLines, ansLines, ansScale;
  };

  Entry& entry(int i) { return s_history.entries[(s_history.first + i) % kMaxEntries]; }
  const Entry& entry(int i) const { return s_history.entries[(s_history.first + i) % kMaxEntries]; }
  const char* ansBefore(int index) const;

  bool updateEditor(const Input& in, uint32_t dtMs, math::Report& scratch, Result& r);
  bool updateSelection(const Input& in, uint32_t dtMs, math::Report& scratch, Result& r);
  bool updateCatalog(const Input& in);
  void execute(math::Report& scratch);
  void removeEntry(int i);
  void clearHistory();
  void select(int i);  // -1 : saisie
  void relayout();
  void scrollToSelection(bool instant);
  float viewBottom() const;

  void openCatalog();
  int catalogRows() const;
  void catalogMove(int row, bool instant);

  void drawHistory(Canvas& c, const Palette& p, float o) const;
  void drawEntry(Canvas& c, const Palette& p, int i, int y, uint8_t a) const;
  void drawCatalog(Canvas& c, const Palette& p, float o, const Rect& hidden) const;

  // Historique et « ans » : hors de la réserve commune où vit MathsApp
  // (gardés quand une autre grosse app la reprend). Une seule console.
  struct History {
    Entry entries[kMaxEntries];
    int first, count;
    char ans[kAnswerSize];
  };
  static History s_history;

  Layout m_layout[kMaxEntries];
  int m_contentHeight = 0;

  MathEditor m_editor;
  int m_sel = -1;  // entrée choisie, -1 : saisie
  Spring m_scroll, m_hlY, m_hlH, m_hlA, m_bounce;
  float m_newAge = 1000;  // ms depuis l'ajout de la dernière entrée

  // Catalogue : niveau 0 catégories (+ « effacer l'historique »), 1 commandes.
  bool m_catOpen = false;
  int m_catLevel = 0;
  int m_catCat = 0, m_catRow = 0;
  Spring m_catAnim, m_catHl, m_catScroll;
};

}  // namespace lw
