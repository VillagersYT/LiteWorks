// Pong : contre l'ordi (3 niveaux) ou à deux sur la même calculatrice
// (gauche : 7 / 1, droite : flèches). La balle accélère, l'angle dépend du
// point d'impact, traînée et secousse à chaque point.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kModes[] = {"Contre l'ordi", "Deux joueurs"};
const char* const kLevels[] = {"Facile", "Moyen", "Difficile"};
const char* const kPoints[] = {"3 points", "5 points", "7 points", "11 points"};
const int kPointValues[] = {3, 5, 7, 11};
enum { kActPlay = 1 };

class PongGame final : public MiniGame {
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
        if (r.changed) buildMenu();
        if (r.action == kActPlay) newMatch();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing:
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        play(in, dt * 0.001f);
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
        if (m_stateMs > 600.0f && in.confirm()) newMatch();
        else if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        break;
    }
    if (m_shakeMs > 0 && m_state != State::Paused) m_shakeMs = max(0.0f, m_shakeMs - dt);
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
    float sx = m_shakeMs > 0 ? fsin(m_time * 0.08f) * 3.0f * (m_shakeMs / 300.0f) : 0.0f;
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, 150);
    for (int y = kTop + 4; y < kBottom; y += 12) c.fillRect(159 + (int)sx, y, 2, 6, 0xFFFF, 70);
    // Score.
    for (int k = 0; k < 2; k++) {
      char s[6];
      char* q = s;
      mgAppendInt(q, m_score[k]);
      *q = 0;
      c.drawTextCentered(s, k == 0 ? 120 : 200, 26, 3, 0xFFFF, 150);
    }
    const char* names[2] = {m_mode == 0 ? "Vous" : "Gauche (7/1)", m_mode == 0 ? "Ordi" : "Droite (flèches)"};
    c.drawTextCentered(names[0], 80, 6, 1, p.textDim);
    c.drawTextCentered(names[1], 240, 6, 1, p.textDim);
    c.fillRect(0, kTop - 1, kScreenWidth, 1, 0xFFFF, 60);
    // Raquettes.
    Color colors[2] = {toColor(0x38BDF8), toColor(0xF472B6)};
    for (int k = 0; k < 2; k++) {
      float x = k == 0 ? kPadX : kScreenWidth - kPadX - kPadW;
      c.fillRoundRect(x + sx, m_pad[k] - kPadH / 2, kPadW, kPadH, 3, colors[k]);
    }
    // Balle et traînée.
    for (int i = 0; i < kTrail; i++) {
      int k = (m_trailHead + i) % kTrail;
      float f = (float)(i + 1) / kTrail;
      c.fillCircle(m_trail[k][0] + sx, m_trail[k][1], 3.5f * f, 0xFFFF, alpha(f * 0.35f));
    }
    c.fillCircle(m_bx + sx, m_by, 4.0f, 0xFFFF);
    if (m_serveMs > 0 && m_state == State::Playing) {
      char d[2] = {(char)('1' + (int)(m_serveMs / 400.0f)), 0};
      c.drawTextCentered(d, 160, 110, 3, 0xFFFF, 200);
    }
    if (m_state == State::Paused) {
      drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    } else if (m_state == State::Over) {
      const char* title = m_mode == 0 ? (m_score[0] > m_score[1] ? "Gagné !" : "Perdu...")
                                      : (m_score[0] > m_score[1] ? "Gauche gagne !" : "Droite gagne !");
      drawCard(c, p, saturate(m_stateMs / 260.0f), title, "OK : rejouer", "Retour : menu");
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kTop = 20, kBottom = 238;
  static constexpr float kPadX = 10, kPadW = 6, kPadH = 38;
  static constexpr int kTrail = 6;

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Mode", &m_data->pongMode, kModes, 2);
    if (m_data->pongMode == 0) m_items[n++] = SettingItem::choice("Niveau", &m_data->pongLevel, kLevels, 3);
    m_items[n++] = SettingItem::choice("Partie en", &m_data->pongPoints, kPoints, 4);
    char* q = m_statsText;
    mgAppend(q, "Contre l'ordi : ");
    mgAppendInt(q, m_data->pong.wins);
    mgAppend(q, " V · ");
    mgAppendInt(q, m_data->pong.losses);
    mgAppend(q, " D");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void newMatch() {
    m_mode = clamp(m_data->pongMode, 0, 1);
    m_level = clamp(m_data->pongLevel, 0, 2);
    m_target = kPointValues[clamp(m_data->pongPoints, 0, 3)];
    m_score[0] = m_score[1] = 0;
    m_pad[0] = m_pad[1] = (kTop + kBottom) / 2.0f;
    serve(mgRandom() & 1);
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void serve(int toward) {
    m_bx = 160;
    m_by = (kTop + kBottom) / 2.0f;
    float a = ((float)(mgRandom() % 70) - 35.0f) / 100.0f;
    m_vx = (toward ? 1.0f : -1.0f) * fcos(a);
    m_vy = fsin(a);
    m_speed = 150.0f;
    m_serveMs = 1150.0f;
    for (int i = 0; i < kTrail; i++) {
      m_trail[i][0] = m_bx;
      m_trail[i][1] = m_by;
    }
  }

  void point(int winner) {
    m_score[winner]++;
    m_shakeMs = 300.0f;
    if (m_score[winner] >= m_target) {
      if (m_mode == 0) {
        if (winner == 0) m_data->pong.wins++;
        else m_data->pong.losses++;
      }
      m_state = State::Over;
      m_stateMs = 0;
      return;
    }
    serve(winner ^ 1);
  }

  void movePad(int k, float dir, float s) {
    m_pad[k] = clamp(m_pad[k] + dir * 230.0f * s, kTop + kPadH / 2, kBottom - kPadH / 2);
  }

  void play(const Input& in, float s) {
    // Joueurs.
    if (m_mode == 0) {
      float d = (in.down(Key::Up) ? -1.0f : 0.0f) + (in.down(Key::Down) ? 1.0f : 0.0f);
      movePad(0, d, s);
      // Ordi : suit la balle avec un temps de réaction et une marge d'erreur.
      static const float kSpeed[3] = {0.55f, 0.8f, 1.05f};
      float aim = m_vx > 0 ? m_by + m_aimError : (kTop + kBottom) / 2.0f;
      float diff = aim - m_pad[1];
      if (absf(diff) > 4) movePad(1, (diff > 0 ? 1.0f : -1.0f) * kSpeed[m_level], s);
    } else {
      float d0 = ((in.down(Key::Seven) || in.down(Key::Exp)) ? -1.0f : 0.0f) +
                 ((in.down(Key::One) || in.down(Key::Sine)) ? 1.0f : 0.0f);
      float d1 = (in.down(Key::Up) ? -1.0f : 0.0f) + (in.down(Key::Down) ? 1.0f : 0.0f);
      movePad(0, d0, s);
      movePad(1, d1, s);
    }
    if (m_serveMs > 0) {
      m_serveMs -= s * 1000.0f;
      return;
    }
    int steps = 1 + (int)(m_speed * s / 3.0f);
    for (int k = 0; k < steps && m_state == State::Playing && m_serveMs <= 0; k++) step(m_speed * s / steps);
    m_trail[m_trailHead][0] = m_bx;
    m_trail[m_trailHead][1] = m_by;
    m_trailHead = (m_trailHead + 1) % kTrail;
  }

  void step(float d) {
    m_bx += m_vx * d;
    m_by += m_vy * d;
    if (m_by < kTop + 4) {
      m_by = kTop + 4;
      m_vy = absf(m_vy);
    }
    if (m_by > kBottom - 4) {
      m_by = kBottom - 4;
      m_vy = -absf(m_vy);
    }
    for (int k = 0; k < 2; k++) {
      float face = k == 0 ? kPadX + kPadW + 4 : kScreenWidth - kPadX - kPadW - 4;
      bool coming = k == 0 ? m_vx < 0 : m_vx > 0;
      bool crossed = k == 0 ? m_bx <= face : m_bx >= face;
      if (coming && crossed && absf(m_by - m_pad[k]) <= kPadH / 2 + 4) {
        float off = clamp((m_by - m_pad[k]) / (kPadH / 2), -1.0f, 1.0f);
        float a = off * 0.95f;
        m_vx = (k == 0 ? 1.0f : -1.0f) * fcos(a);
        m_vy = fsin(a);
        m_bx = face;
        m_speed = min(m_speed + 12.0f, 380.0f);
        static const float kError[3] = {26.0f, 14.0f, 5.0f};
        m_aimError = ((float)(mgRandom() % 200) / 100.0f - 1.0f) * kError[m_level];
      }
    }
    if (m_bx < -6) point(1);
    else if (m_bx > kScreenWidth + 6) point(0);
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0;
  SettingItem m_items[6];
  SettingsList m_menu;
  char m_statsText[40] = {};
  int m_mode = 0, m_level = 1, m_target = 7;
  int m_score[2] = {0, 0};
  float m_pad[2] = {120, 120};
  float m_bx = 160, m_by = 120, m_vx = 1, m_vy = 0, m_speed = 150, m_aimError = 0;
  float m_serveMs = 0, m_shakeMs = 0;
  float m_trail[kTrail][2] = {};
  int m_trailHead = 0;
};

}  // namespace

void iconPong(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Terrain : filet en pointillés, deux raquettes, balle et sa traînée.
  for (int i = -3; i <= 3; i++) {
    c.fillRoundRect(cx - s * 0.02f, cy + i * s * 0.13f - s * 0.04f, s * 0.04f, s * 0.08f, s * 0.02f, 0xFFFF, a / 3);
  }
  c.fillRoundRect(cx - s * 0.44f, cy - s * 0.3f, s * 0.09f, s * 0.34f, s * 0.045f, 0xFFFF, a);
  c.fillRoundRect(cx + s * 0.35f, cy - s * 0.02f, s * 0.09f, s * 0.34f, s * 0.045f, 0xFFFF, a);
  float bx = cx + s * 0.16f, by = cy - s * 0.18f;
  c.fillCapsule(bx - s * 0.3f, by + s * 0.12f, bx, by, s * 0.04f, 0xFFFF, a / 4);
  c.fillCircle(bx, by, s * 0.075f, 0xFFFF, a);
}

App* createPong(void* m) {
  static_assert(sizeof(PongGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) PongGame();
}

}  // namespace lw
