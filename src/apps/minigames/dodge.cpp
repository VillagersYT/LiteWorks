// Esquive : une voiture sur une route à trois voies, des obstacles qui
// arrivent de plus en plus vite, des pièces à ramasser. ←→ change de voie.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kSpeeds[] = {"Tranquille", "Normale", "Folle"};
enum { kActPlay = 1 };
const Rgb kCarColors[4] = {0x3B82F6, 0xA855F7, 0xF97316, 0x14B8A6};

class DodgeGame final : public MiniGame {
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
        if (r.action == kActPlay) reset();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing:
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        if (in.pressed(Key::Left) && m_lane > 0) m_lane--;
        if (in.pressed(Key::Right) && m_lane < 2) m_lane++;
        run(dt * 0.001f);
        break;
      case State::Paused:
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Crash:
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
    m_carX.target = laneX(m_lane);
    if (m_state != State::Paused) m_carX.step(dt * 0.001f);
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
    float shake = m_state == State::Crash ? fsin(m_time * 0.09f) * 4.0f * (1.0f - saturate(m_stateMs / 600.0f)) : 0;
    // Bas-côtés, route, lignes qui défilent.
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, toColor(0x166534));
    for (int y = -((int)m_distance % 40); y < kScreenHeight; y += 40) {
      c.fillRect(0, y, kRoadX - 8, 20, toColor(0x15803D));
      c.fillRect(kRoadX + kRoadW + 8, y + 20, kScreenWidth, 20, toColor(0x15803D));
    }
    c.fillRect(kRoadX - 6 + (int)shake, 0, kRoadW + 12, kScreenHeight, toColor(0xE5E7EB));
    c.fillRect(kRoadX + (int)shake, 0, kRoadW, kScreenHeight, toColor(0x374151));
    for (int k = 1; k < 3; k++) {
      int x = kRoadX + k * kRoadW / 3 - 1 + (int)shake;
      for (int y = -((int)(m_distance * 1.0f) % 30); y < kScreenHeight; y += 30) c.fillRect(x, y, 3, 16, 0xFFFF, 200);
    }
    // Objets.
    for (int i = 0; i < m_count; i++) {
      const Thing& t = m_things[i];
      float x = laneX(t.lane) + shake;
      if (t.coin) {
        float w = absf(fsin(m_time * 0.006f + i)) * 7.0f + 1.0f;
        c.fillRoundRect(x - w, t.y - 7, w * 2, 14, w, toColor(0xFACC15));
        c.fillRoundRect(x - w * 0.5f, t.y - 4, w, 8, w * 0.5f, toColor(0xFDE68A));
      } else {
        drawCar(c, x, t.y, toColor(kCarColors[t.color]), true);
      }
    }
    drawCar(c, m_carX.value + shake, kCarY, toColor(0xEF4444), false);
    if (m_state == State::Crash) {
      float k = saturate(m_stateMs / 500.0f);
      c.fillCircle(m_carX.value, kCarY - 12, 6 + 24 * k, toColor(0xF97316), alpha(1.0f - k));
      c.fillCircle(m_carX.value, kCarY - 12, 3 + 14 * k, toColor(0xFDE047), alpha(1.0f - k));
    }
    // Score.
    drawGlass(c, p, 8, 8, 74, 44, 10);
    c.drawText("Score", 14, 13, 1, p.textDim);
    char s[12];
    char* q = s;
    mgAppendInt(q, score());
    *q = 0;
    c.drawText(s, 14, 27, 2, p.text);
    drawGlass(c, p, 238, 8, 74, 44, 10);
    c.drawText("Record", 244, 13, 1, p.textDim);
    q = s;
    mgAppendInt(q, max(score(), m_data->dodgeBest));
    *q = 0;
    c.drawText(s, 244, 27, 2, p.text);
    if (m_state == State::Paused) drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    if (m_state == State::Over) {
      char line[32];
      char* r = line;
      mgAppend(r, "Score : ");
      mgAppendInt(r, score());
      mgAppend(r, m_record ? "  Record !" : "");
      *r = 0;
      drawCard(c, p, saturate(m_stateMs / 260.0f), "Accident !", line, "OK : rejouer  Retour : menu");
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Crash, Over };
  static constexpr int kRoadX = 100, kRoadW = 120, kMax = 12;
  static constexpr float kCarY = 200;

  struct Thing {
    float y;
    int lane, color;
    bool coin;
  };

  static float laneX(int lane) { return kRoadX + (lane + 0.5f) * (kRoadW / 3.0f); }

  static void drawCar(Canvas& c, float x, float y, Color body, bool down) {
    c.fillRoundRect(x - 13, y - 21, 26, 42, 7, 0x0000, 60);
    c.fillRoundRect(x - 12, y - 22, 24, 42, 7, body);
    float wy = down ? y + 4 : y - 12;  // pare-brise côté avant
    c.fillRoundRect(x - 9, wy, 18, 9, 3, toColor(0x1E293B));
    c.fillRoundRect(x - 8, down ? y - 14 : y + 6, 16, 7, 3, toColor(0x334155));
    c.fillRect((int)x - 13, (int)y - 16, 2, 8, 0x0000);
    c.fillRect((int)x + 11, (int)y - 16, 2, 8, 0x0000);
    c.fillRect((int)x - 13, (int)y + 8, 2, 8, 0x0000);
    c.fillRect((int)x + 11, (int)y + 8, 2, 8, 0x0000);
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Vitesse", &m_data->dodgeSpeed, kSpeeds, 3);
    char* q = m_bestText;
    mgAppend(q, "Record : ");
    mgAppendInt(q, m_data->dodgeBest);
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

  int score() const { return (int)(m_distance / 20.0f) + m_coins * 10; }

  void reset() {
    m_lane = 1;
    m_carX.snap(laneX(1));
    m_distance = 0;
    m_coins = 0;
    m_count = 0;
    m_spawnIn = 0.6f;
    m_record = false;
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void crash() {
    m_state = State::Crash;
    m_stateMs = 0;
    if (score() > m_data->dodgeBest) {
      m_data->dodgeBest = score();
      m_record = true;
    }
  }

  void run(float s) {
    static const float kBase[3] = {150.0f, 190.0f, 240.0f};
    float speed = kBase[clamp(m_data->dodgeSpeed, 0, 2)] + min(m_distance / 60.0f, 220.0f);
    m_distance += speed * s;
    m_spawnIn -= s;
    if (m_spawnIn <= 0 && m_count < kMax) {
      // Jamais les trois voies bloquées : une voie libre au moins.
      int lane = (int)(mgRandom() % 3);
      bool coin = mgRandom() % 100 < 22;
      bool blocked = false;
      for (int i = 0; i < m_count; i++) blocked |= !m_things[i].coin && m_things[i].y < 40 && m_things[i].lane != lane;
      int others = 0;
      for (int i = 0; i < m_count; i++) others += !m_things[i].coin && m_things[i].y < 40;
      if (!(blocked && others >= 2)) m_things[m_count++] = Thing{-30, lane, (int)(mgRandom() % 4), coin};
      m_spawnIn = clamp(55.0f / speed * 6.0f * (0.6f + (float)(mgRandom() % 60) / 100.0f), 0.28f, 1.4f);
    }
    for (int i = 0; i < m_count;) {
      Thing& t = m_things[i];
      t.y += speed * s * (t.coin ? 1.0f : 0.75f);
      bool hit = absf(laneX(t.lane) - m_carX.value) < 20 && absf(t.y - kCarY) < (t.coin ? 22 : 38);
      if (hit && t.coin) {
        m_coins++;
        m_things[i] = m_things[--m_count];
        continue;
      }
      if (hit) {
        crash();
        return;
      }
      if (t.y > 270) {
        m_things[i] = m_things[--m_count];
        continue;
      }
      i++;
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0;
  SettingItem m_items[4];
  SettingsList m_menu;
  char m_bestText[32] = {};
  int m_lane = 1;
  Spring m_carX;
  float m_distance = 0, m_spawnIn = 0;
  int m_coins = 0;
  Thing m_things[kMax];
  int m_count = 0;
  bool m_record = false;
};

}  // namespace

void iconDodge(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Route à trois voies vue de dessus : obstacle devant, voiture du joueur
  // au milieu, pièce dans la voie de droite.
  float w = s * 0.78f, h = s * 0.92f, x0 = cx - w / 2, y0 = cy - h / 2, lane = w / 3;
  c.fillRoundRect(x0, y0, w, h, s * 0.08f, toColor(0x1F2937), a);
  for (int k = 1; k <= 2; k++) {
    for (int i = 0; i < 4; i++) {
      c.fillRect((int)(x0 + k * lane), (int)(y0 + s * 0.04f + i * h / 4), 1, (int)(h / 8), 0xFFFF, a / 2);
    }
  }
  auto car = [&](float x, float y, Color body) {
    float cw = lane * 0.62f, ch = lane * 1.05f;
    c.fillRoundRect(x - cw / 2, y - ch / 2, cw, ch, cw * 0.3f, body, a);
    c.fillRoundRect(x - cw * 0.32f, y - ch * 0.28f, cw * 0.64f, ch * 0.2f, cw * 0.1f, toColor(0x93C5FD), a);
  };
  car(x0 + lane * 0.5f, y0 + h * 0.24f, toColor(0xFACC15));
  car(x0 + lane * 1.5f, y0 + h * 0.72f, 0xFFFF);
  c.fillCircle(x0 + lane * 2.5f, y0 + h * 0.45f, lane * 0.22f, toColor(0xFDE047), a);
  c.strokeCircle(x0 + lane * 2.5f, y0 + h * 0.45f, lane * 0.22f, max(0.8f, s * 0.02f), toColor(0xCA8A04), a);
}

App* createDodge(void* m) {
  static_assert(sizeof(DodgeGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) DodgeGame();
}

}  // namespace lw
