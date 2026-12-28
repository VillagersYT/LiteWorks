#pragma once

#include "apps/app.h"
#include "core/games_data.h"
#include "core/mathx.h"
#include "ui/settings_list.h"

namespace lw {

// Démineur : 3 niveaux, premier coup toujours sûr, ouverture en vague,
// drapeaux, ouverture rapide autour d'un chiffre, chrono et meilleurs temps.
class MinesApp final : public App {
 public:
  const char* name() const override { return "Démineur"; }
  const char* description() const override { return "Évitez les mines"; }
  Color tint() const override { return toColor(0x64748B); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;
  const char* defaultFolder() const override { return "Mini-jeux/Réflexion"; }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool playing() const override { return m_state == State::Playing; }
  void pause() override;

 private:
  static constexpr int kMaxCells = 20 * 14;
  enum : uint8_t { kMine = 0x10, kOpen = 0x20, kFlag = 0x40, kCountMask = 0x0F };
  enum class State : uint8_t { Menu, Playing, Paused, Won, Lost };

  void buildMenu(bool keep);
  void newGame();
  void placeMines(int safeX, int safeY);
  void reveal(int x, int y);
  void chord(int x, int y);
  void toggleFlag(int x, int y);
  void lose(int x, int y);
  void checkWin();
  int index(int x, int y) const { return y * m_cols + x; }
  int flagsAround(int x, int y) const;
  float boardX() const { return (float)(kScreenWidth - m_cols * m_cell) / 2.0f; }
  float boardY() const { return 26.0f + (float)(214 - m_rows * m_cell) / 2.0f; }
  void drawMine(Canvas& c, float cx, float cy, float r, uint8_t a) const;
  void drawFlag(Canvas& c, float cx, float cy, float s, uint8_t a) const;

  MinesPrefs* m_prefs = nullptr;
  SettingItem m_items[5];
  SettingsList m_menu;
  char m_bestText[48] = {};
  State m_state = State::Menu;
  bool m_inGame = false;  // une partie à reprendre depuis le menu
  float m_stateMs = 0, m_time = 0;

  int m_level = 0;
  int m_cols = 9, m_rows = 9, m_cell = 22, m_mines = 10;
  uint8_t m_cells[kMaxCells];
  float m_openAt[kMaxCells];  // instant d'ouverture (ms de jeu), pour la vague
  bool m_placed = false;
  int m_flags = 0;
  int m_opened = 0;
  float m_elapsed = 0;   // chrono (ms)
  float m_clock = 0;     // temps de jeu (animations)
  int m_cx = 4, m_cy = 4;
  Spring m_curX, m_curY;
  int m_hitX = -1, m_hitY = -1;
  float m_shakeMs = 0;
  bool m_record = false;
};

}  // namespace lw
