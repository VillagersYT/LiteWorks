#pragma once

#include "apps/app.h"
#include "core/games_data.h"
#include "core/mathx.h"
#include "ui/settings_list.h"

namespace lw {

// 2048 : grille 3x3, 4x4 ou 5x5, tuiles qui glissent et fusionnent en
// rebondissant, score, record par taille, annulation d'un coup, partie en
// cours sauvegardée.
class G2048App final : public App {
 public:
  const char* name() const override { return "2048"; }
  const char* description() const override { return "Fusionnez les tuiles"; }
  Color tint() const override { return toColor(0xEDC22E); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;
  const char* defaultFolder() const override { return "Mini-jeux/Réflexion"; }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool playing() const override { return m_state == State::Playing; }
  void pause() override;

 private:
  static constexpr int kMax = 5;
  static constexpr int kBoardSize = 222;
  static constexpr int kBoardX = 92, kBoardY = 9;
  static constexpr float kSlideMs = 110.0f;
  static constexpr float kPopMs = 160.0f;

  enum class State : uint8_t { Menu, Playing, Paused, Over };

  struct Anim {
    uint8_t value;
    int8_t fx, fy, tx, ty;
  };

  void buildMenu(bool keep);
  void newGame();
  void resume();
  void save();
  bool move(int dir);  // 0 droite, 1 bas, 2 gauche, 3 haut
  void spawn();
  bool canMove() const;
  float cellSize() const;
  float cellX(float x) const;
  float cellY(float y) const;
  void drawTile(Canvas& c, float x, float y, float size, int value, uint8_t a) const;

  G2048Data* m_data = nullptr;
  SettingItem m_items[5];
  SettingsList m_menu;
  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0;

  int m_n = 4;
  uint8_t m_cells[kMax][kMax];  // exposants (0 = vide) [x][y]
  uint8_t m_prev[kMax][kMax];
  int m_score = 0, m_prevScore = 0;
  bool m_canUndo = false;
  bool m_won = false;     // 2048 atteint (on peut continuer)
  float m_wonMs = -1;     // bannière « 2048 ! »

  Anim m_anims[kMax * kMax];
  int m_animCount = 0;
  float m_animMs = 1000;
  uint8_t m_merged[kMax][kMax];  // fusion à faire rebondir
  int m_spawnX = -1, m_spawnY = -1;
  int m_gain = 0;  // points du dernier coup (petit « +n »)
  float m_gainMs = 1000;
};

}  // namespace lw
