#pragma once

#include "apps/app.h"
#include "apps/arena_app.h"
#include "core/mathx.h"
#include "script/repl.h"

namespace lw {

// Console Python : LiteScript (langage proche de Python, docs/litescript.md)
// compilé et exécuté directement sur la calculatrice, entrée par entrée.
// Variables et fonctions sont gardées jusqu'à « reset » (ou jusqu'à ce qu'une
// autre app reprenne la mémoire partagée). Outils : help(), catalogue de la
// boîte à outils.
//
// Mémoire : la console entière vit dans la réserve commune des grosses apps
// (core/app_arena.h, tuile ArenaApp, kTile) : machine virtuelle des plugins
// (script::sharedVm(), au début), puis l'objet PythonApp, puis la réserve de
// travail (setArena, kArenaSize octets : image du bytecode, arbre syntaxique,
// état du compilateur, bloc en cours de saisie). Quand une autre grosse app
// (ou un plugin) prend la réserve, la session est perdue : la console repart
// d'une session vide. À l'ouverture, elle vérifie aussi que personne n'a
// touché à ses données (empreinte).
//
// Touches : OK / EXE exécuter ; ↑ ↓ rappel des lignes ; shift ↑ ↓ défiler ;
// alpha lettres (2 fois : verrouillé ; shift alpha : majuscules) ; var :
// symboles ; boîte à outils : catalogue ; Retour : efface la ligne, annule le
// bloc, interrompt un calcul, puis quitte.
class PythonApp final : public App, public script::Console {
 public:
  static constexpr uint32_t kBlockCapacity = 768;  // bloc multiligne en cours
  static constexpr uint32_t kArenaSize = script::ReplSession::kArenaSize + kBlockCapacity;
  // Tuile de l'accueil ; l'app est construite dans la réserve commune.
  static const ArenaApp::Info kTile;
  static App* create(void* arena);  // machine virtuelle + console + réserve de travail
  static void icon(Canvas& c, float cx, float cy, float size, uint8_t alpha);

  // Réserve de travail (alignée sur 8, kArenaSize octets au moins).
  void setArena(void* arena, uint32_t size) {
    m_arena = (uint8_t*)arena;
    m_arenaSize = size;
  }

  const char* name() const override { return kTile.name; }
  const char* description() const override { return kTile.description; }
  Color tint() const override { return toColor(kTile.tint); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override {
    icon(c, cx, cy, size, alpha);
  }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool usesXnt() const override { return true; }

  // script::Console : sortie de print, valeur des expressions, help.
  void write(const char* text, int length) override;

 private:
  enum Kind : uint8_t { kInput, kMore, kOutput, kError, kInfo };
  enum class Alpha : uint8_t { Off, Once, Locked, Upper };
  static constexpr int kHistory = 1200;
  static constexpr int kLine = 120;
  static constexpr int kCols = 49;  // caractères par ligne affichée

  // Historique : enregistrements [type][longueur][texte], les plus anciens
  // retirés quand la place manque.
  void add(Kind kind, const char* text, int length);
  int rowsOf(int at) const;
  void relayout();

  // Saisie.
  bool handleKey(const Input& in);
  void insert(const char* s);
  void erase();
  void submit();
  void execute(const char* source, int length);
  void recall(int dir);
  void finishRun();
  void clearScreen();
  uint32_t checksum() const;
  void remember() { m_sum = checksum(); }
  char* block() const { return (char*)(m_arena + script::ReplSession::kArenaSize); }

  // Catalogue et palette.
  bool updateCatalog(const Input& in);
  bool updatePalette(const Input& in);
  int catalogRows() const;
  int entryIn(int category, int k) const;
  void drawCatalog(Canvas& c, const Palette& p) const;
  void drawPalette(Canvas& c, const Palette& p) const;
  void drawText(Canvas& c, const char* s, int n, int x, int y, Color color) const;

  uint8_t* m_arena = nullptr;
  uint32_t m_arenaSize = 0;
  script::ReplSession m_session;
  uint32_t m_sum = 0;
  bool m_started = false;

  char m_history[kHistory];
  int m_historyUsed = 0;
  int m_rows = 0;  // lignes affichées de l'historique

  char m_line[kLine + 1] = {};
  int m_length = 0, m_cursor = 0;
  int m_blockLength = 0;  // > 0 : bloc multiligne en cours
  int m_recall = -1;      // position de l'enregistrement rappelé, -1 : aucun
  Alpha m_alpha = Alpha::Off;
  bool m_shift = false;
  bool m_running = false;
  uint32_t m_blink = 0;
  uint32_t m_runMs = 0;
  int m_scroll = 0;  // lignes remontées depuis le bas

  bool m_catOpen = false;
  int m_catLevel = 0, m_catCat = 0, m_catRow = 0;
  bool m_paletteOpen = false;
  int m_paletteChoice = 0;
  Spring m_catAnim;
};


// Place prise par la console dans la réserve commune (PythonApp::create).
constexpr uint32_t kArenaAlign(uint32_t n) { return (n + 7) & ~7u; }
constexpr uint32_t kPythonArenaFootprint =
    kArenaAlign(sizeof(script::Vm)) + kArenaAlign(sizeof(PythonApp)) + PythonApp::kArenaSize;

}  // namespace lw
