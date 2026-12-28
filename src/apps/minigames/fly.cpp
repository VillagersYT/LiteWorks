// Envol : un oiseau en papier, un seul bouton pour battre des ailes, des
// colonnes à franchir. Décor en parallaxe, 3 difficultés, record.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kSpeeds[] = {"Calme", "Normale", "Rapide"};
enum { kActPlay = 1 };
constexpr Color kSky = toColor(0x7DD3FC);
constexpr Color kPipe = toColor(0x34D399);
constexpr Color kPipeDark = toColor(0x059669);
constexpr Color kBird = toColor(0xFDE047);

class FlyGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  // « Prêt » (oiseau qui attend le premier battement) compte comme partie.
  bool playing() const override { return m_state == State::Playing || m_state == State::Ready; }
  void pause() override {
    if (!playing()) return;
    m_pausedReady = m_state == State::Ready;
    m_state = State::Paused;
    m_stateMs = 0;
  }

  bool update(Shell& shell, const Input& in, uint32_t dtMs) override {
    float dt = (float)dtMs;
    if (m_state != State::Paused) m_time += dt;
    m_stateMs += dt;
    bool flap = in.confirm() || in.pressed(Key::Up);
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.action == kActPlay) reset();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Ready:
        m_by = 110 + fsin(m_time * 0.006f) * 5.0f;
        scroll(dt * 0.001f, false);
        if (flap) {
          m_state = State::Playing;
          m_vy = kFlap;
        }
        if (in.pressed(Key::Back)) pause();
        break;
      case State::Playing:
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        if (flap) m_vy = kFlap;
        physics(dt * 0.001f);
        break;
      case State::Paused:
        if (in.confirm()) m_state = m_pausedReady ? State::Ready : State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Falling:
        m_vy += kGravity * dt * 0.001f;
        m_by = min(m_by + m_vy * dt * 0.001f, (float)kGround - 7);
        if (m_stateMs > 900.0f) {
          m_state = State::Over;
          m_stateMs = 0;
        }
        break;
      case State::Over:
        if (m_stateMs > 400.0f && in.confirm()) reset();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    return true;
  }

  void draw(Canvas& c, const Palette& p) const override {
    if (m_state == State::Menu) {
      drawBackdrop(c, p);
      float intro = easeOutCubic(m_stateMs / 400.0f);
      drawMenuTitle(c, p, intro);
      m_menu.draw(c, p, intro);
      return;
    }
    c.verticalGradient(0, 0, kScreenWidth, kGround, 0x7DD3FC, 0xE0F2FE);
    // Nuages et collines (parallaxe).
    for (int i = 0; i < 4; i++) {
      float x = (float)((int)(i * 110 - m_distance * 0.2f) % 440 + 440) - 60.0f;
      x = x - 440.0f * (float)(x > 380);
      float y = 30.0f + (i % 3) * 22.0f;
      c.fillCircle(x, y, 13, 0xFFFF, 220);
      c.fillCircle(x + 14, y + 4, 10, 0xFFFF, 220);
      c.fillCircle(x - 13, y + 5, 9, 0xFFFF, 220);
    }
    for (int i = 0; i < 5; i++) {
      float x = (float)((int)(i * 90 - m_distance * 0.45f) % 450 + 450) - 70.0f;
      c.fillCircle(x, kGround + 22, 48, toColor(0x86EFAC), 255);
    }
    // Colonnes.
    for (int i = 0; i < kPipes; i++) {
      const Pipe& q = m_pipes[i];
      float gap = gapSize();
      float topH = q.gapY - gap / 2, botY = q.gapY + gap / 2;
      c.fillRect((int)q.x, 0, kPipeW, (int)topH, kPipe);
      c.fillRect((int)q.x + kPipeW - 6, 0, 6, (int)topH, kPipeDark);
      c.fillRoundRect(q.x - 3, topH - 12, kPipeW + 6, 12, 3, kPipe);
      c.fillRect((int)q.x, (int)botY, kPipeW, kGround - (int)botY, kPipe);
      c.fillRect((int)q.x + kPipeW - 6, (int)botY, 6, kGround - (int)botY, kPipeDark);
      c.fillRoundRect(q.x - 3, botY, kPipeW + 6, 12, 3, kPipe);
    }
    // Sol qui défile.
    c.fillRect(0, kGround, kScreenWidth, kScreenHeight - kGround, toColor(0xD6B370));
    c.fillRect(0, kGround, kScreenWidth, 4, toColor(0x65A30D));
    for (int x = -((int)m_distance % 16); x < kScreenWidth; x += 16) c.fillRect(x, kGround + 8, 8, 3, toColor(0xC29A55));
    // Oiseau : inclinaison selon la vitesse, aile qui bat.
    float tilt = clamp(m_vy / 400.0f, -0.6f, 1.2f);
    float wing = fsin(m_time * (m_state == State::Playing || m_state == State::Ready ? 0.03f : 0.0f)) * 4.0f;
    float bx = kBirdX, by = m_by;
    c.fillCircle(bx + 1, by + 2, 8.5f, 0x0000, 50);
    c.fillCircle(bx, by, 8.5f, kBird);
    c.fillCapsule(bx - 6, by + 1, bx - 2, by + 1 + wing, 3.0f, toColor(0xFACC15));
    c.fillCircle(bx + 3.5f, by - 3 + tilt, 2.4f, 0xFFFF);
    c.fillCircle(bx + 4.3f, by - 3 + tilt, 1.2f, 0x0000);
    c.fillCapsule(bx + 7, by + 1 + tilt * 2, bx + 12, by + 2 + tilt * 3, 1.6f, toColor(0xF97316));
    // Score.
    char s[8];
    char* q = s;
    mgAppendInt(q, m_score);
    *q = 0;
    c.drawTextCentered(s, 161, 13, 3, 0x0000, 90);
    c.drawTextCentered(s, 160, 12, 3, 0xFFFF);
    if (m_state == State::Ready) c.drawTextCentered("OK : battre des ailes", 160, 150, 1, toColor(0x0C4A6E));
    if (m_state == State::Paused) drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    if (m_state == State::Over) {
      char line[32];
      char* r = line;
      mgAppend(r, "Score : ");
      mgAppendInt(r, m_score);
      mgAppend(r, m_record ? "  Record !" : "");
      *r = 0;
      drawCard(c, p, saturate(m_stateMs / 260.0f), "Boum !", line, "OK : rejouer  Retour : menu");
    }
  }

 private:
  enum class State : uint8_t { Menu, Ready, Playing, Paused, Falling, Over };
  static constexpr int kPipes = 3, kPipeW = 30, kGround = 216;
  static constexpr float kBirdX = 90, kGravity = 820.0f, kFlap = -245.0f;

  struct Pipe {
    float x, gapY;
    bool passed;
  };

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Vitesse", &m_data->flySpeed, kSpeeds, 3);
    char* q = m_bestText;
    mgAppend(q, "Record : ");
    mgAppendInt(q, m_data->flyBest);
    *q = 0;
    m_items[n++] = SettingItem::header(m_bestText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  float speed() const {
    static const float kBase[3] = {75.0f, 95.0f, 120.0f};
    return kBase[clamp(m_data->flySpeed, 0, 2)] + min(m_score, 40) * 0.8f;
  }
  float gapSize() const {
    static const float kGap[3] = {88.0f, 76.0f, 68.0f};
    return kGap[clamp(m_data->flySpeed, 0, 2)];
  }

  float randomGap() const { return 60.0f + (float)(mgRandom() % 100); }

  void reset() {
    m_by = 110;
    m_vy = 0;
    m_score = 0;
    m_record = false;
    for (int i = 0; i < kPipes; i++) m_pipes[i] = Pipe{340.0f + i * 130.0f, randomGap(), false};
    m_state = State::Ready;
    m_stateMs = 0;
  }

  void scroll(float s, bool pipes) {
    float d = speed() * s;
    m_distance += d;
    if (!pipes) return;
    for (int i = 0; i < kPipes; i++) {
      Pipe& q = m_pipes[i];
      q.x -= d;
      if (q.x < -kPipeW - 6) {
        float far = 0;
        for (int k = 0; k < kPipes; k++) far = max(far, m_pipes[k].x);
        q = Pipe{far + 130.0f, randomGap(), false};
      }
      if (!q.passed && q.x + kPipeW < kBirdX - 8) {
        q.passed = true;
        m_score++;
      }
    }
  }

  void crash() {
    m_state = State::Falling;
    m_stateMs = 0;
    m_vy = -120.0f;
    if (m_score > m_data->flyBest) {
      m_data->flyBest = m_score;
      m_record = true;
    }
  }

  void physics(float s) {
    m_vy += kGravity * s;
    m_by += m_vy * s;
    scroll(s, true);
    if (m_by < 6) {
      m_by = 6;
      m_vy = 0;
    }
    if (m_by > kGround - 7) {
      crash();
      return;
    }
    for (int i = 0; i < kPipes; i++) {
      const Pipe& q = m_pipes[i];
      if (kBirdX + 7 < q.x - 2 || kBirdX - 7 > q.x + kPipeW + 2) continue;
      float gap = gapSize();
      if (m_by - 7 < q.gapY - gap / 2 || m_by + 7 > q.gapY + gap / 2) {
        crash();
        return;
      }
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0;
  bool m_pausedReady = false;
  SettingItem m_items[4];
  SettingsList m_menu;
  char m_bestText[32] = {};
  float m_by = 110, m_vy = 0, m_distance = 0;
  Pipe m_pipes[kPipes];
  int m_score = 0;
  bool m_record = false;
};

}  // namespace

void iconFly(Canvas& c, float cx, float cy, float s, uint8_t a) {
  c.fillRect((int)(cx + s * 0.18f), (int)(cy - s * 0.45f), (int)(s * 0.18f), (int)(s * 0.3f), 0xFFFF, a / 2);
  c.fillRect((int)(cx + s * 0.18f), (int)(cy + s * 0.18f), (int)(s * 0.18f), (int)(s * 0.27f), 0xFFFF, a / 2);
  c.fillCircle(cx - s * 0.12f, cy, s * 0.2f, kBird, a);
  c.fillCircle(cx - s * 0.05f, cy - s * 0.06f, s * 0.06f, 0xFFFF, a);
  c.fillCapsule(cx + s * 0.06f, cy + s * 0.02f, cx + s * 0.16f, cy + s * 0.04f, s * 0.04f, toColor(0xF97316), a);
}

App* createFly(void* m) {
  static_assert(sizeof(FlyGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) FlyGame();
}

}  // namespace lw
