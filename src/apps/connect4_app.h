#pragma once

#include "apps/app.h"
#include "core/games_data.h"
#include "core/mathx.h"
#include "ui/settings_list.h"

namespace lw {

// Puissance 4 : contre l'ordi (5 niveaux, recherche alpha-bêta répartie sur
// plusieurs images) ou à deux. Jetons qui tombent en rebondissant, ligne
// gagnante qui brille, annulation, statistiques.
class Connect4App final : public App {
 public:
  const char* name() const override { return "Puissance 4"; }
  const char* description() const override { return "Alignez quatre jetons"; }
  Color tint() const override { return toColor(0x2563EB); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;
  const char* defaultFolder() const override { return "Mini-jeux/Cartes et plateau"; }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool playing() const override { return m_state == State::Playing && m_winner == 0 && !m_draw; }
  void pause() override;

 private:
  static constexpr int kCols = 7, kRows = 6;
  static constexpr int kCell = 30;
  static constexpr int kBoardX = 55, kBoardY = 50;
  static constexpr int kMaxMoves = kCols * kRows;

  enum class State : uint8_t { Menu, Playing, Paused, Over };

  void buildMenu(bool keep);
  void newGame();
  void drop(int col);
  void undo();
  bool wins(int player, int col, int row) const;
  int heightOf(int col) const;
  // Ordi
  int evaluate(int player) const;
  int negamax(int player, int depth, int alpha, int beta, int lastCol);
  void startBot();
  bool stepBot();
  bool humanTurn() const;
  Color discColor(int player) const;
  void drawDisc(Canvas& c, float cx, float cy, int player, uint8_t a, bool glow) const;

  Connect4Prefs* m_prefs = nullptr;
  SettingItem m_items[10];
  SettingsList m_menu;
  char m_statsText[40] = {};
  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0;

  uint8_t m_board[kCols][kRows];  // 0 vide, 1 / 2 joueurs
  uint8_t m_history[kMaxMoves];
  int m_moves = 0;
  int m_turn = 1;
  int m_mode = 0;
  int m_botPlayer = 2;
  int m_level = 2;
  int m_column = 3;
  Spring m_selector;
  int m_winner = 0;  // 0 : en cours ou nulle, 1 / 2
  bool m_draw = false;
  uint8_t m_line[4][2];

  // Chute du dernier jeton.
  int m_dropCol = -1, m_dropRow = 0;
  float m_dropMs = 0;
  bool dropping() const { return m_dropCol >= 0; }

  // Ordi : une colonne de la racine examinée par image.
  bool m_thinking = false;
  int m_botIndex = 0;
  int m_botScores[kCols];
  float m_botMs = 0;
};

}  // namespace lw
