#pragma once

#include "apps/app.h"
#include "core/mathx.h"
#include "core/persistence.h"
#include "ui/settings_list.h"

namespace lw {

// Snake soigné : menu avec options, compte à rebours, corps en tube continu
// qui glisse d'une case à l'autre, tête expressive, pomme et fruit doré bonus,
// particules, pause, tremblement et effacement à la mort, record.
class SnakeApp final : public App {
 public:
  const char* name() const override { return "Snake"; }
  const char* description() const override { return "Le classique, version fluide"; }
  Color tint() const override { return toColor(0x22C55E); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;
  const char* defaultFolder() const override { return "Mini-jeux/Arcade"; }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  // Partie en cours : HOME désactivé, ON/OFF et Retour mettent en pause.
  bool playing() const override {
    return m_state == State::Countdown || m_state == State::Playing || m_state == State::Dying;
  }
  void pause() override;

 private:
  static constexpr int kCols = 30;
  static constexpr int kRows = 20;
  static constexpr int kCell = 10;
  static constexpr int kBoardX = 10, kBoardY = 30;
  static constexpr int kMaxLength = kCols * kRows;
  static constexpr int kMaxParticles = 28;
  static constexpr int kMaxPopups = 4;
  static constexpr float kCountdownMs = 1500.0f;
  static constexpr float kDyingMs = 900.0f;
  static constexpr float kBonusMs = 6000.0f;

  enum class State : uint8_t { Menu, Countdown, Playing, Paused, Dying, Over };

  struct Particle {
    float x, y, vx, vy, life, maxLife, size;
    Color color;
  };
  struct Popup {
    float x, y, age;
    char text[4];
    Color color;
  };
  struct Point {
    float x, y;
  };

  // Logique
  void openMenu();
  void newGame();
  void step();
  void die();
  void placeFood();
  void placeBonus();
  bool occupied(int x, int y, int upTo) const;
  void queueDirection(int dir);
  float tickMs() const;
  void burst(float gx, float gy, Color color, int count);
  void popup(float gx, float gy, const char* text, Color color);
  void updateEffects(float dt);

  // Dessin
  Point wrappedDelta(Point from, Point to) const;
  Point toScreen(Point g) const;
  void drawBoard(Canvas& c, const Palette& p) const;
  void drawLink(Canvas& c, Point a, Point b, float width, Color color, uint8_t a8) const;
  void drawSnake(Canvas& c, const Palette& p) const;
  void drawHead(Canvas& c, const Palette& p, Point h, uint8_t a8) const;
  void drawFood(Canvas& c) const;
  void drawHud(Canvas& c, const Palette& p) const;
  void drawCard(Canvas& c, const Palette& p, const char* title, const char* line1, const char* line2,
                float opacity, bool highlight) const;
  void drawMenu(Canvas& c, const Palette& p) const;

  // Réglages et record : partagés avec le Shell, qui les sauvegarde.
  SnakePrefs* m_prefs = nullptr;
  SettingItem m_items[4];
  SettingsList m_menu;

  State m_state = State::Menu;
  float m_stateMs = 0;
  float m_time = 0;

  uint8_t m_x[kMaxLength], m_y[kMaxLength];
  uint8_t m_prevX[kMaxLength], m_prevY[kMaxLength];
  int m_length = 0;
  int m_dir = 0;  // 0 droite, 1 bas, 2 gauche, 3 haut
  int m_queue[2] = {0, 0};
  int m_queued = 0;
  float m_tickProgress = 0;

  int m_foodX = 0, m_foodY = 0;
  float m_foodAge = 0;
  bool m_bonus = false;
  int m_bonusX = 0, m_bonusY = 0;
  float m_bonusLeft = 0;
  int m_foodsSinceBonus = 0;

  int m_score = 0;
  bool m_newRecord = false;
  int m_eaten = 0;

  Particle m_particles[kMaxParticles];
  int m_particleCount = 0;
  Popup m_popups[kMaxPopups];
  int m_popupCount = 0;
  float m_shakeMs = 0;
  float m_offsetX = 0, m_offsetY = 0;
};

}  // namespace lw
