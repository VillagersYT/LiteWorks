// Astéro : un vaisseau qui pivote et accélère, des astéroïdes qui se brisent
// en morceaux plus petits, des vagues de plus en plus rapides, des vies et
// un record. ←→ pivoter, ↑ propulsion, OK / EXE tirer, ↓ saut aléatoire.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kLives[] = {"1 vie", "3 vies", "5 vies"};
const int kLifeCounts[] = {1, 3, 5};
enum { kActPlay = 1 };
constexpr int kMaxRocks = 36, kMaxShots = 6, kMaxParticles = 44, kVerts = 8;
constexpr float kRadius[4] = {0, 7.0f, 13.0f, 22.0f};
constexpr Color kShipColor = toColor(0x7DD3FC);
constexpr Color kRockColor = toColor(0xCBD5E1);
constexpr Color kShotColor = toColor(0xFDE047);

struct Rock {
  float x, y, vx, vy, angle, spin;
  uint8_t size;  // 3 gros, 2 moyen, 1 petit (0 : libre)
  uint8_t seed;
  float px[kVerts], py[kVerts];  // contour (relatif au centre), recalculé à chaque image
};
struct Shot {
  float x, y, vx, vy, life;
};
struct Particle {
  float x, y, vx, vy, life, max;
  Color color;
};

inline float frand() { return (float)(mgRandom() % 10000) / 10000.0f; }

class AsteroGame final : public MiniGame {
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
    m_stateMs += dt;
    switch (m_state) {
      case State::Menu: {
        m_time += dt;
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
        m_time += dt;
        step(in, min(dt, 40.0f) * 0.001f);
        break;
      case State::Paused:
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        return true;
      case State::Over:
        m_time += dt;
        stepWorld(min(dt, 40.0f) * 0.001f);
        if (m_stateMs > 800.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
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
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, toColor(0x020617), 170);
    drawStars(c);
    for (int i = 0; i < kMaxRocks; i++) {
      if (m_rocks[i].size) drawRock(c, m_rocks[i]);
    }
    for (int i = 0; i < m_shotCount; i++) {
      const Shot& s = m_shots[i];
      if (!c.intersects((int)s.x - 4, (int)s.y - 4, 8, 8)) continue;
      c.fillCapsule(s.x, s.y, s.x - s.vx * 0.012f, s.y - s.vy * 0.012f, 1.5f, kShotColor);
    }
    for (int i = 0; i < m_particleCount; i++) {
      const Particle& q = m_particles[i];
      if (!c.intersects((int)q.x - 2, (int)q.y - 2, 4, 4)) continue;
      c.fillCircle(q.x, q.y, 1.3f, q.color, alpha(q.life / q.max));
    }
    if (m_alive && m_state != State::Over) drawShip(c);
    drawHud(c, p);
    if (m_bannerMs > 0 && m_state == State::Playing) {
      char s[16];
      char* q = s;
      mgAppend(q, "Vague ");
      mgAppendInt(q, m_wave);
      *q = 0;
      float o = saturate(m_bannerMs / 300.0f);
      c.drawTextCentered(s, 160, 100, 3, p.text, alpha(o));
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
      drawCard(c, p, saturate((m_stateMs - 300.0f) / 250.0f), "Partie finie", line, "OK : rejouer  Retour : menu");
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr float kW = kScreenWidth, kH = kScreenHeight;

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Vies", &m_data2->asteroLives, kLives, 3);
    char* q = m_bestText;
    mgAppend(q, "Record : ");
    mgAppendInt(q, m_data2->asteroBest);
    *q = 0;
    m_items[n++] = SettingItem::header(m_bestText);
    m_items[n++] = SettingItem::header("←→ pivoter · ↑ avancer · OK tirer · ↓ saut");
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void newGame() {
    int livesIndex = clamp(m_data2->asteroLives, 0, 2);
    m_lives = kLifeCounts[livesIndex];
    m_singleLife = livesIndex == 0;
    m_score = 0;
    m_nextLife = 10000;
    m_wave = 0;
    m_record = false;
    for (int i = 0; i < kMaxRocks; i++) m_rocks[i].size = 0;
    m_shotCount = m_particleCount = 0;
    spawnShip();
    m_waveWaitMs = 0;
    nextWave();
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void spawnShip() {
    m_x = kW / 2;
    m_y = kH / 2;
    m_vx = m_vy = 0;
    m_angle = -kPi / 2;
    m_alive = true;
    m_shieldMs = 2200;
    m_cooldown = 0;
    m_jumpCooldown = 0;
  }

  void nextWave() {
    m_wave++;
    m_bannerMs = 1400;
    int n = min(3 + m_wave, 9);
    for (int k = 0; k < n; k++) {
      // Sur un bord, loin du vaisseau.
      float x, y;
      if (mgRandom() & 1) {
        x = frand() * kW;
        y = (mgRandom() & 1) ? -20.0f : kH + 20.0f;
      } else {
        x = (mgRandom() & 1) ? -20.0f : kW + 20.0f;
        y = frand() * kH;
      }
      float ang = frand() * 2 * kPi, speed = 22.0f + frand() * 18.0f + m_wave * 4.0f;
      addRock(x, y, fcos(ang) * speed, fsin(ang) * speed, 3);
    }
  }

  void addRock(float x, float y, float vx, float vy, int size) {
    for (int i = 0; i < kMaxRocks; i++) {
      Rock& r = m_rocks[i];
      if (r.size) continue;
      r.x = x;
      r.y = y;
      r.vx = vx;
      r.vy = vy;
      r.angle = frand() * 2 * kPi;
      r.spin = (frand() - 0.5f) * 2.0f;
      r.size = (uint8_t)size;
      r.seed = (uint8_t)mgRandom();
      shapeRock(r);
      return;
    }
  }

  // Contour irrégulier (rayons tirés de la graine), tourné de r.angle.
  static void shapeRock(Rock& r) {
    float rad = kRadius[r.size];
    uint32_t h = r.seed * 2654435761u;
    for (int k = 0; k < kVerts; k++) {
      h = h * 1103515245u + 12345u;
      float f = 0.72f + (float)((h >> 16) % 100) / 100.0f * 0.38f;
      float ang = r.angle + k * 2 * kPi / kVerts;
      r.px[k] = fcos(ang) * rad * f;
      r.py[k] = fsin(ang) * rad * f;
    }
  }

  void burst(float x, float y, int n, Color color, float speed) {
    for (int k = 0; k < n && m_particleCount < kMaxParticles; k++) {
      Particle& q = m_particles[m_particleCount++];
      float ang = frand() * 2 * kPi, v = speed * (0.3f + frand());
      q.x = x;
      q.y = y;
      q.vx = fcos(ang) * v;
      q.vy = fsin(ang) * v;
      q.max = q.life = 0.35f + frand() * 0.45f;
      q.color = color;
    }
  }

  static void wrap(float& x, float& y, float margin) {
    if (x < -margin) x += kW + 2 * margin;
    if (x > kW + margin) x -= kW + 2 * margin;
    if (y < -margin) y += kH + 2 * margin;
    if (y > kH + margin) y -= kH + 2 * margin;
  }

  // Monde seul (astéroïdes, tirs, particules) : aussi derrière la carte de fin.
  void stepWorld(float dt) {
    for (int i = 0; i < kMaxRocks; i++) {
      Rock& r = m_rocks[i];
      if (!r.size) continue;
      r.x += r.vx * dt;
      r.y += r.vy * dt;
      r.angle += r.spin * dt;
      wrap(r.x, r.y, kRadius[r.size]);
      shapeRock(r);
    }
    for (int i = 0; i < m_shotCount;) {
      Shot& s = m_shots[i];
      s.x += s.vx * dt;
      s.y += s.vy * dt;
      wrap(s.x, s.y, 2);
      s.life -= dt;
      if (s.life <= 0) {
        m_shots[i] = m_shots[--m_shotCount];
      } else {
        i++;
      }
    }
    for (int i = 0; i < m_particleCount;) {
      Particle& q = m_particles[i];
      q.x += q.vx * dt;
      q.y += q.vy * dt;
      q.vx *= 1.0f - 1.5f * dt;
      q.vy *= 1.0f - 1.5f * dt;
      q.life -= dt;
      if (q.life <= 0) {
        m_particles[i] = m_particles[--m_particleCount];
      } else {
        i++;
      }
    }
  }

  void step(const Input& in, float dt) {
    if (m_bannerMs > 0) m_bannerMs -= dt * 1000.0f;
    m_thrust = false;
    if (m_alive) {
      if (in.down(Key::Left)) m_angle -= 4.2f * dt;
      if (in.down(Key::Right)) m_angle += 4.2f * dt;
      if (in.down(Key::Up)) {
        m_thrust = true;
        m_vx += fcos(m_angle) * 190.0f * dt;
        m_vy += fsin(m_angle) * 190.0f * dt;
        if (mgRandom() % 3 == 0) {
          // Traînée du réacteur.
          if (m_particleCount < kMaxParticles) {
            Particle& q = m_particles[m_particleCount++];
            q.x = m_x - fcos(m_angle) * 8;
            q.y = m_y - fsin(m_angle) * 8;
            q.vx = m_vx - fcos(m_angle + (frand() - 0.5f) * 0.6f) * 70.0f;
            q.vy = m_vy - fsin(m_angle + (frand() - 0.5f) * 0.6f) * 70.0f;
            q.max = q.life = 0.25f;
            q.color = toColor(0xFB923C);
          }
        }
      }
      float drag = 1.0f - 0.55f * dt;
      m_vx *= drag;
      m_vy *= drag;
      float sp = fsqrt(m_vx * m_vx + m_vy * m_vy);
      if (sp > 200.0f) {
        m_vx *= 200.0f / sp;
        m_vy *= 200.0f / sp;
      }
      m_x += m_vx * dt;
      m_y += m_vy * dt;
      wrap(m_x, m_y, 8);
      if (m_cooldown > 0) m_cooldown -= dt;
      if (m_jumpCooldown > 0) m_jumpCooldown -= dt;
      if (m_shieldMs > 0) m_shieldMs -= dt * 1000.0f;
      bool fire = in.pressed(Key::OK) || in.pressed(Key::Exe) ||
                  ((in.down(Key::OK) || in.down(Key::Exe)) && m_cooldown <= 0);
      if (fire && m_cooldown <= 0 && m_shotCount < kMaxShots) {
        Shot& s = m_shots[m_shotCount++];
        s.x = m_x + fcos(m_angle) * 9;
        s.y = m_y + fsin(m_angle) * 9;
        s.vx = m_vx + fcos(m_angle) * 290.0f;
        s.vy = m_vy + fsin(m_angle) * 290.0f;
        s.life = 0.85f;
        m_cooldown = 0.2f;
      }
      if (in.pressed(Key::Down) && m_jumpCooldown <= 0) {
        // Saut : réapparition au hasard, brièvement protégé.
        burst(m_x, m_y, 10, kShipColor, 60);
        m_x = 20 + frand() * (kW - 40);
        m_y = 20 + frand() * (kH - 40);
        m_vx = m_vy = 0;
        m_shieldMs = max(m_shieldMs, 600.0f);
        m_jumpCooldown = 1.5f;
        burst(m_x, m_y, 10, kShipColor, 60);
      }
    } else {
      m_deadMs += dt * 1000.0f;
      if (m_deadMs > 1600.0f) {
        if (m_lives <= 0) {
          gameOver();
          return;
        }
        // Réapparition au centre dès que la place est libre.
        bool clear = true;
        for (int i = 0; i < kMaxRocks; i++) {
          const Rock& r = m_rocks[i];
          float dx = r.x - kW / 2, dy = r.y - kH / 2;
          if (r.size && dx * dx + dy * dy < 55.0f * 55.0f) clear = false;
        }
        if (clear || m_deadMs > 4000.0f) spawnShip();
      }
    }
    stepWorld(dt);
    collide();
    bool any = false;
    for (int i = 0; i < kMaxRocks; i++) any |= m_rocks[i].size != 0;
    if (!any) {
      m_waveWaitMs += dt * 1000.0f;
      if (m_waveWaitMs > 1200.0f) {
        m_waveWaitMs = 0;
        nextWave();
      }
    }
  }

  void collide() {
    for (int i = 0; i < kMaxRocks; i++) {
      Rock& r = m_rocks[i];
      if (!r.size) continue;
      float rad = kRadius[r.size];
      bool hit = false;
      for (int k = 0; k < m_shotCount && !hit; k++) {
        float dx = m_shots[k].x - r.x, dy = m_shots[k].y - r.y;
        if (dx * dx + dy * dy < rad * rad) {
          hit = true;
          m_shots[k] = m_shots[--m_shotCount];
        }
      }
      if (hit) {
        breakRock(i);
        continue;
      }
      if (m_alive && m_shieldMs <= 0) {
        float dx = m_x - r.x, dy = m_y - r.y, d = rad * 0.85f + 6.0f;
        if (dx * dx + dy * dy < d * d) {
          m_alive = false;
          m_deadMs = 0;
          m_lives--;
          burst(m_x, m_y, 22, kShipColor, 110);
          burst(m_x, m_y, 10, toColor(0xFB923C), 80);
          breakRock(i);
        }
      }
    }
  }

  void breakRock(int i) {
    Rock r = m_rocks[i];
    m_rocks[i].size = 0;
    static const int kPoints[4] = {0, 100, 50, 20};
    m_score += kPoints[r.size];
    if (m_score >= m_nextLife) {
      if (!m_singleLife) m_lives++;
      m_nextLife += 10000;
    }
    burst(r.x, r.y, 4 + r.size * 3, kRockColor, 50.0f + r.size * 10.0f);
    if (r.size > 1) {
      for (int k = 0; k < 2; k++) {
        float ang = frand() * 2 * kPi, speed = 30.0f + frand() * 30.0f + m_wave * 3.0f;
        addRock(r.x, r.y, r.vx * 0.6f + fcos(ang) * speed, r.vy * 0.6f + fsin(ang) * speed, r.size - 1);
      }
    }
  }

  void gameOver() {
    if (m_score > m_data2->asteroBest) {
      m_data2->asteroBest = m_score;
      m_record = true;
    }
    m_state = State::Over;
    m_stateMs = 0;
  }

  // --- Dessin -----------------------------------------------------------------

  void drawStars(Canvas& c) const {
    uint32_t h = 0x9E3779B9u;
    for (int k = 0; k < 46; k++) {
      h = h * 1664525u + 1013904223u;
      int x = (int)((h >> 8) % kScreenWidth);
      h = h * 1664525u + 1013904223u;
      int y = (int)((h >> 8) % kScreenHeight);
      if (!c.intersects(x, y, 1, 1)) continue;
      float tw = 0.5f + 0.5f * fsin(m_time * 0.002f + k * 1.7f);
      c.fillRect(x, y, 1, 1, 0xFFFF, (uint8_t)(60 + 140 * tw * ((k % 3) + 1) / 3));
    }
  }

  void drawRock(Canvas& c, const Rock& r) const {
    float rad = kRadius[r.size];
    if (!c.intersects((int)(r.x - rad - 2), (int)(r.y - rad - 2), (int)(2 * rad + 4), (int)(2 * rad + 4))) return;
    c.fillCircle(r.x, r.y, rad * 0.78f, toColor(0x334155), 120);
    for (int k = 0; k < kVerts; k++) {
      int j = (k + 1) % kVerts;
      c.fillCapsule(r.x + r.px[k], r.y + r.py[k], r.x + r.px[j], r.y + r.py[j], 1.1f, kRockColor);
    }
  }

  void drawShip(Canvas& c) const {
    if (!c.intersects((int)m_x - 14, (int)m_y - 14, 28, 28)) return;
    if (m_shieldMs > 0 && ((int)(m_shieldMs / 110.0f) & 1)) return;  // clignote
    float ca = fcos(m_angle), sa = fsin(m_angle);
    auto pt = [&](float fx, float fy, float& ox, float& oy) {
      ox = m_x + ca * fx - sa * fy;
      oy = m_y + sa * fx + ca * fy;
    };
    float nx, ny, lx, ly, rx, ry, bx, by;
    pt(10, 0, nx, ny);
    pt(-7, -6.5f, lx, ly);
    pt(-7, 6.5f, rx, ry);
    pt(-4, 0, bx, by);
    if (m_thrust && ((int)(m_time / 50.0f) & 1)) {
      float fx, fy;
      pt(-13, 0, fx, fy);
      c.fillCapsule(bx, by, fx, fy, 2.2f, toColor(0xFB923C));
    }
    c.fillCircle(m_x - ca * 1.5f, m_y - sa * 1.5f, 3.2f, kShipColor, 90);
    c.fillCapsule(nx, ny, lx, ly, 1.3f, kShipColor);
    c.fillCapsule(nx, ny, rx, ry, 1.3f, kShipColor);
    c.fillCapsule(lx, ly, bx, by, 1.3f, kShipColor);
    c.fillCapsule(rx, ry, bx, by, 1.3f, kShipColor);
  }

  void drawHud(Canvas& c, const Palette& p) const {
    if (!c.intersects(0, 0, kScreenWidth, 18)) return;
    char s[24];
    char* q = s;
    mgAppendInt(q, m_score);
    *q = 0;
    c.drawText(s, 8, 5, 1, p.text);
    q = s;
    mgAppend(q, "Record ");
    mgAppendInt(q, max(m_score, m_data2->asteroBest));
    *q = 0;
    c.drawTextCentered(s, 160, 5, 1, p.textDim);
    for (int i = 0; i < m_lives && i < 8; i++) {
      float x = 308 - i * 12.0f, y = 9;
      c.fillCapsule(x, y - 5, x - 4, y + 4, 1.0f, kShipColor);
      c.fillCapsule(x, y - 5, x + 4, y + 4, 1.0f, kShipColor);
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0;
  SettingItem m_items[5];
  SettingsList m_menu;
  char m_bestText[32] = {};
  // Vaisseau.
  float m_x = 160, m_y = 120, m_vx = 0, m_vy = 0, m_angle = 0;
  float m_cooldown = 0, m_jumpCooldown = 0, m_shieldMs = 0, m_deadMs = 0;
  bool m_alive = true, m_thrust = false, m_record = false, m_singleLife = false;
  // Partie.
  int m_lives = 3, m_score = 0, m_nextLife = 10000, m_wave = 0;
  float m_bannerMs = 0, m_waveWaitMs = 0;
  Rock m_rocks[kMaxRocks] = {};
  Shot m_shots[kMaxShots] = {};
  Particle m_particles[kMaxParticles] = {};
  int m_shotCount = 0, m_particleCount = 0;
};

}  // namespace

void iconAstero(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Astéroïde rocheux en haut à droite, vaisseau en bas à gauche qui le vise.
  float rx = cx + s * 0.17f, ry = cy - s * 0.17f, rr = s * 0.22f;
  c.fillCircle(rx, ry, rr, toColor(0xCBD5E1), a);
  c.fillCircle(rx + rr * 0.35f, ry - rr * 0.3f, rr * 0.55f, toColor(0xE2E8F0), a);
  c.fillCircle(rx - rr * 0.3f, ry + rr * 0.25f, rr * 0.22f, toColor(0x94A3B8), a);
  c.fillCircle(rx + rr * 0.3f, ry + rr * 0.35f, rr * 0.14f, toColor(0x94A3B8), a);
  // Vaisseau : triangle pointé vers l'astéroïde (direction (1, -1)).
  float sx = cx - s * 0.22f, sy = cy + s * 0.22f, L = s * 0.17f, W = s * 0.12f, k = 0.7071f;
  float tipX = sx + k * L, tipY = sy - k * L;
  float bx = sx - k * L * 0.7f, by = sy + k * L * 0.7f;
  float lx = bx - k * W, ly = by - k * W, rxx = bx + k * W, ryy = by + k * W;
  float t = max(0.8f, s * 0.03f);
  c.fillCapsule(tipX, tipY, lx, ly, t, kShipColor, a);
  c.fillCapsule(tipX, tipY, rxx, ryy, t, kShipColor, a);
  c.fillCapsule(lx, ly, sx - k * L * 0.3f, sy + k * L * 0.3f, t, kShipColor, a);
  c.fillCapsule(rxx, ryy, sx - k * L * 0.3f, sy + k * L * 0.3f, t, kShipColor, a);
  // Tirs.
  for (int i = 1; i <= 2; i++) {
    float d = L * (0.6f + i * 0.65f);
    c.fillCircle(sx + k * d, sy - k * d, s * 0.03f, kShotColor, a);
  }
}

App* createAstero(void* m) {
  static_assert(sizeof(AsteroGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) AsteroGame();
}

}  // namespace lw
