#pragma once

#include <stddef.h>

#include "apps/app.h"
#include "core/games_data.h"
#include "core/mathx.h"
#include "ui/settings_list.h"

namespace lw {

// Socle commun des jeux de la tuile « Mini-jeux » : identité (fournie par
// la table du hub), données sauvegardées, petits outils de texte et de
// dessin. Un seul jeu existe à la fois (construit dans la réserve du hub).

using IconFn = void (*)(Canvas& c, float cx, float cy, float size, uint8_t alpha);

struct GameInfo {
  const char* name;
  const char* description;
  Rgb tint;
  IconFn icon;
  int category;  // 0 réflexion, 1 arcade, 2 adresse, 3 cartes et plateau
  App* (*create)(void* memory);
};

class MiniGame : public App {
 public:
  const char* name() const override { return m_info->name; }
  const char* description() const override { return m_info->description; }
  Color tint() const override { return toColor(m_info->tint); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override {
    m_info->icon(c, cx, cy, size, alpha);
  }
  void setup(const GameInfo* info, MiniGamesData* data, MiniGames2Data* data2) {
    m_info = info;
    m_data = data;
    m_data2 = data2;
  }

 protected:
  ~MiniGame() = default;
  // Titre du menu d'un jeu (grand, qui descend en fondu).
  void drawMenuTitle(Canvas& c, const Palette& p, float intro) const;
  // Carte en verre centrée (pause, fin de partie).
  static void drawCard(Canvas& c, const Palette& p, float opacity, const char* title, const char* line1,
                       const char* line2, float cx = 160, float cy = 120);
  // Carte de pause commune : « Pause » / « OK : reprendre » / « Retour : menu ».
  static void drawPauseCard(Canvas& c, const Palette& p, float opacity, float cx = 160, float cy = 120) {
    drawCard(c, p, opacity, "Pause", "OK : reprendre", "Retour : menu", cx, cy);
  }

  const GameInfo* m_info = nullptr;
  MiniGamesData* m_data = nullptr;
  MiniGames2Data* m_data2 = nullptr;  // jeux de la v1.1
};

inline void mgAppend(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}
inline void mgAppendInt(char*& q, int v) {
  if (v < 0) {
    *q++ = '-';
    v = -v;
  }
  char d[12];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 11);
  while (n > 0) *q++ = d[--n];
}
// « 12,3 s »
inline void mgAppendTenths(char*& q, int tenths) {
  mgAppendInt(q, tenths / 10);
  *q++ = ',';
  *q++ = (char)('0' + tenths % 10);
  mgAppend(q, " s");
}
inline int mgAbs(int v) { return v < 0 ? -v : v; }
uint32_t mgRandom();

// Icônes (une par jeu, dans le fichier du jeu).
void iconSudoku(Canvas&, float, float, float, uint8_t);
void iconTicTacToe(Canvas&, float, float, float, uint8_t);
void iconBlocks(Canvas&, float, float, float, uint8_t);
void iconBreakout(Canvas&, float, float, float, uint8_t);
void iconPong(Canvas&, float, float, float, uint8_t);
void iconFly(Canvas&, float, float, float, uint8_t);
void iconDodge(Canvas&, float, float, float, uint8_t);
void iconSolitaire(Canvas&, float, float, float, uint8_t);
void iconCheckers(Canvas&, float, float, float, uint8_t);
void iconNaval(Canvas&, float, float, float, uint8_t);
void iconReversi(Canvas&, float, float, float, uint8_t);
void iconCode(Canvas&, float, float, float, uint8_t);
void iconTaquin(Canvas&, float, float, float, uint8_t);
void iconPendu(Canvas&, float, float, float, uint8_t);
void iconMemo(Canvas&, float, float, float, uint8_t);
void iconAstero(Canvas&, float, float, float, uint8_t);

// Fabriques (placement dans la réserve du hub).
App* createSudoku(void*);
App* createTicTacToe(void*);
App* createBlocks(void*);
App* createBreakout(void*);
App* createPong(void*);
App* createFly(void*);
App* createDodge(void*);
App* createSolitaire(void*);
App* createCheckers(void*);
App* createNaval(void*);
App* createReversi(void*);
App* createCode(void*);
App* createTaquin(void*);
App* createPendu(void*);
App* createMemo(void*);
App* createAstero(void*);

// Taille de la réserve partagée par les jeux (vérifiée à la compilation).
constexpr size_t kMiniGameArena = 10 * 1024;

}  // namespace lw
