// Casse-briques : raquette, balle qui accélère, briques solides (2 coups),
// niveaux dessinés différemment, bonus qui tombent (raquette large, balle
// lente, vie), particules, record.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kLives[] = {"1 vie", "3 vies", "5 vies"};
const int kLifeCounts[] = {1, 3, 5};
const Rgb kRowColors[8] = {0xEF4444, 0xF97316, 0xFACC15, 0x22C55E, 0x14B8A6, 0x3B82F6, 0x8B5CF6, 0xEC4899};
enum { kActPlay = 1 };

class BreakoutGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  bool playing() const override { return m_state == State::Playing; }
  void pause() override {
    if (m_state != State::Playing) return;
    m_state = State::Paused;
    m_stateMs = 0;
  }

  bool update(Shell& shell, const Input& in, uint32_t dtMs) override {
    float dt = (float)dtMs;
    if (m_state != State::Paused) m_time += dt;
    m_stateMs += dt;
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.action == kActPlay) newGame();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing:
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        play(in, dt);
        break;
      case State::Paused:
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        break;
      case State::Over:
        if (m_stateMs > 600.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        break;
    }
    if (m_state != State::Paused) updateParticles(dt * 0.001f);
    return true;
  }

  void draw(Canvas& c, const Palette& p) const override {
    drawBackdrop(c, p);
    if (m_state == State::Menu) {
      float intro = easeOutCubic(m_stateMs / 400.0f);
      drawMenuTitle(c, p, intro);
      m_menu.draw(c, p, intro);
      return;
    }
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, 90);
    // Barre du haut.
    if (c.intersects(0, 0, kScreenWidth, 18)) {
      char s[32];
      char* q = s;
      mgAppend(q, "Score ");
      mgAppendInt(q, m_score);
      *q = 0;
      c.drawText(s, 8, 5, 1, p.text);
      q = s;
      mgAppend(q, "Niveau ");
      mgAppendInt(q, m_level + 1);
      *q = 0;
      c.drawTextCentered(s, 160, 5, 1, p.textDim);
      for (int i = 0; i < m_lives && i < 8; i++) c.fillCircle(306 - i * 10.0f, 8, 3.2f, toColor(0xF472B6));
    }
    // Briques.
    for (int r = 0; r < kRows; r++) {
      int y = kTop + r * kBrickH;
      if (!c.intersects(0, y, kScreenWidth, kBrickH)) continue;
      for (int col = 0; col < kCols; col++) {
        int v = m_bricks[r][col];
        if (!v) continue;
        int x = kLeft + col * kBrickW;
        Color base = v == 2 ? toColor(0xCBD5E1) : toColor(kRowColors[r % 8]);
        c.fillRoundRect(x + 1, y + 1, kBrickW - 2, kBrickH - 2, 2, base);
        c.fillRect(x + 2, y + 1, kBrickW - 4, 2, 0xFFFF, 90);
        if (v == 2) c.strokeRoundRect(x + 1, y + 1, kBrickW - 2, kBrickH - 2, 2, 1.0f, toColor(0x64748B));
      }
    }
    // Bonus qui tombent.
    for (int i = 0; i < m_bonusCount; i++) {
      const Bonus& b = m_bonuses[i];
      static const Rgb kBonusColors[3] = {0x22D3EE, 0xFACC15, 0xF472B6};
      static const char* const kLetters[3] = {"L", "~", "+"};
      c.fillRoundRect(b.x - 9, b.y - 6, 18, 12, 6, toColor(kBonusColors[b.kind]));
      c.drawTextCentered(kLetters[b.kind], (int)b.x + 1, (int)b.y - 4, 1, 0x0000);
    }
    // Raquette, balle.
    float pw = paddleWidth();
    c.fillRoundRect(m_paddle - pw / 2, kPaddleY, pw, 6, 3, p.accent);
    c.fillRect((int)(m_paddle - pw / 2 + 3), kPaddleY + 1, (int)pw - 6, 1, 0xFFFF, 140);
    c.fillCircle(m_bx, m_by, 3.6f, 0xFFFF);
    for (int i = 0; i < m_particleCount; i++) {
      const Particle& q = m_particles[i];
      c.fillCircle(q.x, q.y, 1.4f, q.color, alpha(q.life / 0.5f));
    }
    if (m_attached && m_state == State::Playing) {
      c.drawTextCentered(m_levelMs < 1200.0f && m_level > 0 ? "Niveau suivant !" : "OK : lancer la balle", 160, 160,
                         1, p.text);
    }
    if (m_state == State::Paused) {
      drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    } else if (m_state == State::Over) {
      char line[32];
      char* q = line;
      mgAppend(q, "Score : ");
      mgAppendInt(q, m_score);
      if (m_record) mgAppend(q, "  Record !");
      *q = 0;
      drawCard(c, p, saturate((m_stateMs - 200.0f) / 250.0f), "Partie finie", line, "OK : rejouer  Retour : menu");
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kCols = 10, kRows = 8, kBrickW = 30, kBrickH = 11;
  static constexpr int kLeft = 160 - kCols * kBrickW / 2, kTop = 26;
  static constexpr int kPaddleY = 222;
  static constexpr int kMaxParticles = 40, kMaxBonuses = 4;

  struct Particle {
    float x, y, vx, vy, life;
    Color color;
  };
  struct Bonus {
    float x, y;
    int kind;  // 0 large, 1 lente, 2 vie
  };

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Vies", &m_data->breakoutLives, kLives, 3);
    char* q = m_bestText;
    mgAppend(q, "Record : ");
    mgAppendInt(q, m_data->breakoutBest);
    *q = 0;
    m_items[n++] = SettingItem::header(m_bestText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  float paddleWidth() const { return m_wideMs > 0 ? 62.0f : 42.0f; }

  void buildLevel() {
    int pattern = m_level % 5;
    for (int r = 0; r < kRows; r++) {
      for (int col = 0; col < kCols; col++) {
        int v = 0;
        int dc = col < 5 ? 4 - col : col - 5;  // distance au centre
        switch (pattern) {
          case 0: v = r >= 2 && r < 7 ? 1 : 0; break;
          case 1: v = ((r + col) & 1) && r < 7 ? 1 : 0; break;
          case 2: v = r >= dc && r < 7 ? 1 : 0; break;  // pyramide
          case 3: v = r < 7 && dc + mgAbs(r - 3) <= 4 ? (dc + mgAbs(r - 3) <= 1 ? 2 : 1) : 0; break;
          default: v = r < 7 ? ((r == 1 || r == 5) && col % 3 != 1 ? 2 : (r % 2 == 0 ? 1 : 0)) : 0; break;
        }
        m_bricks[r][col] = (uint8_t)v;
      }
    }
    m_attached = true;
    m_levelMs = 0;
    m_speed = 150.0f + m_level * 12.0f;
  }

  void newGame() {
    int livesIndex = clamp(m_data->breakoutLives, 0, 2);
    m_lives = kLifeCounts[livesIndex];
    m_singleLife = livesIndex == 0;
    m_score = 0;
    m_level = 0;
    m_record = false;
    m_paddle = 160;
    m_wideMs = m_slowMs = 0;
    m_bonusCount = m_particleCount = 0;
    buildLevel();
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void burst(float x, float y, Color col) {
    for (int i = 0; i < 6 && m_particleCount < kMaxParticles; i++) {
      Particle& q = m_particles[m_particleCount++];
      float a = (float)(mgRandom() % 628) / 100.0f, s = 30.0f + (float)(mgRandom() % 70);
      q = Particle{x, y, fcos(a) * s, fsin(a) * s, 0.5f, col};
    }
  }

  void updateParticles(float dt) {
    for (int i = 0; i < m_particleCount;) {
      Particle& q = m_particles[i];
      q.life -= dt;
      if (q.life <= 0) {
        m_particles[i] = m_particles[--m_particleCount];
        continue;
      }
      q.x += q.vx * dt;
      q.y += q.vy * dt;
      q.vy += 120.0f * dt;
      i++;
    }
  }

  void loseBall() {
    m_lives--;
    m_wideMs = m_slowMs = 0;
    m_bonusCount = 0;
    if (m_lives <= 0) {
      m_state = State::Over;
      m_stateMs = 0;
      if (m_score > m_data->breakoutBest) {
        m_data->breakoutBest = m_score;
        m_record = true;
      }
      return;
    }
    m_attached = true;
  }

  void play(const Input& in, float dt) {
    float s = dt * 0.001f;
    m_levelMs += dt;
    if (m_wideMs > 0) m_wideMs -= dt;
    if (m_slowMs > 0) m_slowMs -= dt;
    float pw = paddleWidth();
    if (in.down(Key::Left)) m_paddle -= 270.0f * s;
    if (in.down(Key::Right)) m_paddle += 270.0f * s;
    m_paddle = clamp(m_paddle, pw / 2 + 2, 318 - pw / 2);
    if (m_attached) {
      m_bx = m_paddle;
      m_by = kPaddleY - 5;
      if (in.confirm() || in.pressed(Key::Up)) {
        m_attached = false;
        float a = -kPi / 2 + ((float)(mgRandom() % 60) - 30.0f) / 100.0f;
        m_vx = fcos(a);
        m_vy = fsin(a);
      }
    } else {
      float speed = m_speed * (m_slowMs > 0 ? 0.65f : 1.0f);
      // Petits pas : pas de traversée de brique.
      int steps = 1 + (int)(speed * s / 3.0f);
      for (int k = 0; k < steps && !m_attached; k++) moveBall(speed * s / steps);
    }
    // Bonus.
    for (int i = 0; i < m_bonusCount;) {
      Bonus& b = m_bonuses[i];
      b.y += 70.0f * s;
      bool caught = b.y >= kPaddleY - 4 && b.y <= kPaddleY + 8 && absf(b.x - m_paddle) <= pw / 2 + 8;
      if (caught) {
        if (b.kind == 0) m_wideMs = 12000;
        if (b.kind == 1) m_slowMs = 9000;
        if (b.kind == 2 && !m_singleLife) m_lives++;
        burst(b.x, b.y, 0xFFFF);
      }
      if (caught || b.y > 245) {
        m_bonuses[i] = m_bonuses[--m_bonusCount];
        continue;
      }
      i++;
    }
  }

  void moveBall(float d) {
    float nx = m_bx + m_vx * d, ny = m_by + m_vy * d;
    if (nx < 4 || nx > 316) {
      m_vx = -m_vx;
      nx = clamp(nx, 4.0f, 316.0f);
    }
    if (ny < 20) {
      m_vy = absf(m_vy);
      ny = 20;
    }
    // Raquette : l'angle dépend du point d'impact.
    float pw = paddleWidth();
    if (m_vy > 0 && ny >= kPaddleY - 3 && m_by < kPaddleY - 3 + 0.01f && absf(nx - m_paddle) <= pw / 2 + 3) {
      float off = clamp((nx - m_paddle) / (pw / 2), -1.0f, 1.0f);
      float a = -kPi / 2 + off * 1.05f;
      m_vx = fcos(a);
      m_vy = fsin(a);
      ny = kPaddleY - 3;
      m_speed = min(m_speed + 2.0f, 330.0f);
    }
    if (ny > 244) {
      loseBall();
      return;
    }
    // Briques.
    int col = (int)((nx - kLeft) / kBrickW), row = (int)((ny - kTop) / kBrickH);
    if (nx >= kLeft && col >= 0 && col < kCols && ny >= kTop && row >= 0 && row < kRows && m_bricks[row][col]) {
      int pcol = (int)((m_bx - kLeft) / kBrickW), prow = (int)((m_by - kTop) / kBrickH);
      // Rebond selon le côté par lequel la balle est entrée dans la case.
      bool flipped = false;
      if (prow != row) {
        m_vy = -m_vy;
        flipped = true;
      }
      if (pcol != col) {
        m_vx = -m_vx;
        flipped = true;
      }
      if (!flipped) m_vy = -m_vy;
      hitBrick(row, col);
      return;  // position inchangée ce pas-ci
    }
    m_bx = nx;
    m_by = ny;
  }

  void hitBrick(int row, int col) {
    float x = kLeft + col * kBrickW + kBrickW / 2.0f, y = kTop + row * kBrickH + kBrickH / 2.0f;
    if (m_bricks[row][col] == 2) {
      m_bricks[row][col] = 1;
      m_score += 5;
      burst(x, y, toColor(0xCBD5E1));
      return;
    }
    m_bricks[row][col] = 0;
    m_score += 10 + m_level * 2;
    burst(x, y, toColor(kRowColors[row % 8]));
    if (mgRandom() % 100 < 12 && m_bonusCount < kMaxBonuses) {
      int r = (int)(mgRandom() % 100);
      m_bonuses[m_bonusCount++] = Bonus{x, y, r < 45 ? 0 : (r < 85 || m_singleLife ? 1 : 2)};
    }
    for (int r = 0; r < kRows; r++) {
      for (int k = 0; k < kCols; k++) {
        if (m_bricks[r][k]) return;
      }
    }
    m_level++;
    m_score += 100;
    buildLevel();
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_levelMs = 0;
  SettingItem m_items[4];
  SettingsList m_menu;
  char m_bestText[32] = {};
  uint8_t m_bricks[kRows][kCols];
  float m_paddle = 160, m_bx = 160, m_by = 200, m_vx = 0, m_vy = -1, m_speed = 150;
  bool m_attached = true, m_record = false, m_singleLife = false;
  int m_lives = 3, m_score = 0, m_level = 0;
  float m_wideMs = 0, m_slowMs = 0;
  Particle m_particles[kMaxParticles];
  int m_particleCount = 0;
  Bonus m_bonuses[kMaxBonuses];
  int m_bonusCount = 0;
};

}  // namespace

void iconBreakout(Canvas& c, float cx, float cy, float s, uint8_t a) {
  float w = s * 0.2f, h = s * 0.1f;
  for (int r = 0; r < 3; r++) {
    for (int k = 0; k < 4; k++) {
      c.fillRoundRect(cx - w * 2 + k * w + 1, cy - s * 0.35f + r * (h + 1), w - 2, h, 1.5f, toColor(kRowColors[r]), a);
    }
  }
  c.fillCircle(cx + s * 0.08f, cy + s * 0.1f, s * 0.07f, 0xFFFF, a);
  c.fillRoundRect(cx - s * 0.22f, cy + s * 0.3f, s * 0.44f, s * 0.08f, s * 0.04f, 0xFFFF, a);
}

App* createBreakout(void* m) {
  static_assert(sizeof(BreakoutGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) BreakoutGame();
}

}  // namespace lw
