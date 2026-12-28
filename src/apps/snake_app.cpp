#include "apps/snake_app.h"

#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static const int kDX[4] = {1, 0, -1, 0};
static const int kDY[4] = {0, 1, 0, -1};
static constexpr Color kApple = toColor(0xFF4D5E);
static constexpr Color kLeaf = toColor(0x4ADE80);
static constexpr Color kGold = toColor(0xFFD34D);
static constexpr Color kTongue = toColor(0xFF4D6D);
static constexpr Color kPupil = toColor(0x101418);

static const char* const kSpeeds[] = {"Lente", "Normale", "Rapide"};
static const char* const kWalls[] = {"Solides", "Traversables"};
static const char* const kGrids[] = {"Aucune", "Damier", "Points"};
enum { kPlay = 1 };

void SnakeApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // Logo : serpent en S (corps effilé et tacheté), tête aux yeux brillants,
  // langue fourchue, et une pomme.
  Color spot = mix(tint(), (Color)0x0000, 0.35f);
  auto at = [&](float t, float& x, float& y) {
    x = cx - size * 0.36f + t * size * 0.62f;
    y = cy + size * 0.12f - fsin(t * kPi * 1.6f - 0.3f) * size * 0.2f;
  };

  // Pomme en haut à droite.
  float ax = cx + size * 0.3f, ay = cy - size * 0.28f;
  c.fillCircle(ax, ay, size * 0.1f, kApple, alpha);
  c.fillCircle(ax - size * 0.035f, ay - size * 0.03f, size * 0.025f, 0xFFFF, (uint8_t)(alpha * 0.6f));
  c.fillCapsule(ax + size * 0.01f, ay - size * 0.09f, ax + size * 0.07f, ay - size * 0.15f, size * 0.022f, kLeaf, alpha);

  // Corps : disques qui se chevauchent, de la queue vers la tête.
  const int kSteps = 22;
  for (int i = 0; i <= kSteps; i++) {
    float t = (float)i / kSteps, x, y;
    at(t, x, y);
    c.fillCircle(x, y, size * lerp(0.05f, 0.125f, t), 0xFFFF, alpha);
  }
  for (int i = 3; i < kSteps - 2; i += 4) {
    float t = (float)i / kSteps, x, y;
    at(t, x, y);
    c.fillCircle(x, y, size * lerp(0.018f, 0.045f, t), spot, (uint8_t)(alpha * 0.8f));
  }

  // Tête, yeux, langue.
  float hx, hy;
  at(1.0f, hx, hy);
  hx += size * 0.05f;
  c.fillCircle(hx, hy, size * 0.15f, 0xFFFF, alpha);
  for (int side = -1; side <= 1; side += 2) {
    float ex = hx + size * 0.03f, ey = hy + (float)side * size * 0.055f - size * 0.02f;
    c.fillCircle(ex, ey, size * 0.032f, kPupil, alpha);
    c.fillCircle(ex + size * 0.01f, ey - size * 0.01f, size * 0.011f, 0xFFFF, alpha);
  }
  float tx = hx + size * 0.12f;
  c.fillCapsule(tx, hy + size * 0.02f, tx + size * 0.08f, hy + size * 0.02f, size * 0.014f, kTongue, alpha);
  c.fillCapsule(tx + size * 0.08f, hy + size * 0.02f, tx + size * 0.12f, hy - size * 0.01f, size * 0.012f, kTongue, alpha);
  c.fillCapsule(tx + size * 0.08f, hy + size * 0.02f, tx + size * 0.12f, hy + size * 0.05f, size * 0.012f, kTongue, alpha);
}

// --- États ----------------------------------------------------------------

void SnakeApp::enter(Shell& shell) {
  m_prefs = &shell.snakePrefs();
  m_items[0] = SettingItem::button("Jouer", kPlay);
  m_items[1] = SettingItem::choice("Vitesse", &m_prefs->speed, kSpeeds, 3);
  m_items[2] = SettingItem::choice("Murs", &m_prefs->walls, kWalls, 2);
  m_items[3] = SettingItem::choice("Grille", &m_prefs->grid, kGrids, 3);
  m_menu.setViewport(126, 236);
  m_menu.setItems(m_items, 4);
  m_time = 0;
  newGame();
  openMenu();
}

void SnakeApp::openMenu() {
  m_state = State::Menu;
  m_stateMs = 0;
}

void SnakeApp::newGame() {
  m_length = 4;
  for (int i = 0; i < m_length; i++) {
    m_x[i] = m_prevX[i] = (uint8_t)(kCols / 2 - i);
    m_y[i] = m_prevY[i] = (uint8_t)(kRows / 2);
  }
  m_dir = 0;
  m_queued = 0;
  m_tickProgress = 0;
  m_score = 0;
  m_eaten = 0;
  m_newRecord = false;
  m_bonus = false;
  m_foodsSinceBonus = 0;
  m_particleCount = 0;
  m_popupCount = 0;
  m_shakeMs = 0;
  placeFood();
  m_state = State::Countdown;
  m_stateMs = 0;
}

bool SnakeApp::occupied(int x, int y, int upTo) const {
  for (int i = 0; i < upTo; i++) {
    if (m_x[i] == x && m_y[i] == y) return true;
  }
  return false;
}

void SnakeApp::placeFood() {
  for (int attempt = 0; attempt < 600; attempt++) {
    int x = (int)(platform::random() % kCols), y = (int)(platform::random() % kRows);
    if (!occupied(x, y, m_length) && !(m_bonus && x == m_bonusX && y == m_bonusY)) {
      m_foodX = x;
      m_foodY = y;
      m_foodAge = 0;
      return;
    }
  }
}

void SnakeApp::placeBonus() {
  for (int attempt = 0; attempt < 600; attempt++) {
    int x = (int)(platform::random() % kCols), y = (int)(platform::random() % kRows);
    if (!occupied(x, y, m_length) && !(x == m_foodX && y == m_foodY)) {
      m_bonusX = x;
      m_bonusY = y;
      m_bonus = true;
      m_bonusLeft = kBonusMs;
      return;
    }
  }
}

void SnakeApp::queueDirection(int dir) {
  int last = m_queued > 0 ? m_queue[m_queued - 1] : m_dir;
  if (dir == last || dir == (last + 2) % 4 || m_queued >= 2) return;
  m_queue[m_queued++] = dir;
}

float SnakeApp::tickMs() const {
  static const float kBase[3] = {150.0f, 112.0f, 82.0f};
  float base = kBase[clamp(m_prefs->speed, 0, 2)];
  return max(base * 0.6f, base - (float)m_eaten * 1.4f);  // accélère peu à peu
}

void SnakeApp::die() {
  m_state = State::Dying;
  m_stateMs = 0;
  m_shakeMs = 380.0f;
  if (m_score > m_prefs->best) {
    m_prefs->best = m_score;
    m_newRecord = true;
  }
}

void SnakeApp::step() {
  if (m_queued > 0) {
    m_dir = m_queue[0];
    m_queue[0] = m_queue[1];
    m_queued--;
  }
  int nx = m_x[0] + kDX[m_dir], ny = m_y[0] + kDY[m_dir];
  if (m_prefs->walls == 1) {
    nx = (nx + kCols) % kCols;
    ny = (ny + kRows) % kRows;
  } else if (nx < 0 || ny < 0 || nx >= kCols || ny >= kRows) {
    die();
    return;
  }
  bool eats = nx == m_foodX && ny == m_foodY;
  bool eatsBonus = m_bonus && nx == m_bonusX && ny == m_bonusY;
  bool grows = eats || eatsBonus;
  // La queue libère sa case pendant ce pas, sauf si le serpent grandit.
  if (occupied(nx, ny, grows ? m_length : m_length - 1)) {
    die();
    return;
  }

  int newLength = grows && m_length < kMaxLength ? m_length + 1 : m_length;
  for (int i = newLength - 1; i > 0; i--) {
    int from = min(i, m_length - 1);
    m_prevX[i] = m_x[from];
    m_prevY[i] = m_y[from];
    m_x[i] = m_x[i - 1];
    m_y[i] = m_y[i - 1];
  }
  m_prevX[0] = m_x[0];
  m_prevY[0] = m_y[0];
  m_x[0] = (uint8_t)nx;
  m_y[0] = (uint8_t)ny;
  m_length = newLength;

  if (eats) {
    m_score++;
    m_eaten++;
    burst((float)nx, (float)ny, kApple, 10);
    popup((float)nx, (float)ny, "+1", kApple);
    placeFood();
    if (++m_foodsSinceBonus >= 6 && !m_bonus) {
      m_foodsSinceBonus = 0;
      placeBonus();
    }
  }
  if (eatsBonus) {
    m_score += 5;
    m_eaten++;
    m_bonus = false;
    burst((float)nx, (float)ny, kGold, 18);
    popup((float)nx, (float)ny, "+5", kGold);
  }
}

// --- Effets ---------------------------------------------------------------

void SnakeApp::burst(float gx, float gy, Color color, int count) {
  for (int i = 0; i < count && m_particleCount < kMaxParticles; i++) {
    Particle& p = m_particles[m_particleCount++];
    float angle = (float)(platform::random() % 628) / 100.0f;
    float speed = 30.0f + (float)(platform::random() % 60);
    p.x = gx + 0.5f;
    p.y = gy + 0.5f;
    p.vx = fcos(angle) * speed / kCell;
    p.vy = fsin(angle) * speed / kCell;
    p.maxLife = p.life = 0.35f + (float)(platform::random() % 30) / 100.0f;
    p.size = 1.2f + (float)(platform::random() % 10) / 10.0f;
    p.color = color;
  }
}

void SnakeApp::popup(float gx, float gy, const char* text, Color color) {
  if (m_popupCount >= kMaxPopups) {
    for (int i = 1; i < kMaxPopups; i++) m_popups[i - 1] = m_popups[i];
    m_popupCount--;
  }
  Popup& p = m_popups[m_popupCount++];
  p.x = gx + 0.5f;
  p.y = gy;
  p.age = 0;
  int n = 0;
  for (; text[n] && n < 3; n++) p.text[n] = text[n];
  p.text[n] = 0;
  p.color = color;
}

void SnakeApp::updateEffects(float dt) {
  for (int i = 0; i < m_particleCount;) {
    Particle& p = m_particles[i];
    p.life -= dt;
    if (p.life <= 0) {
      m_particles[i] = m_particles[--m_particleCount];
      continue;
    }
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    p.vx *= 1.0f - 3.0f * dt;  // freinage
    p.vy *= 1.0f - 3.0f * dt;
    i++;
  }
  for (int i = 0; i < m_popupCount;) {
    m_popups[i].age += dt;
    if (m_popups[i].age >= 0.8f) {
      for (int k = i + 1; k < m_popupCount; k++) m_popups[k - 1] = m_popups[k];
      m_popupCount--;
      continue;
    }
    i++;
  }
  if (m_shakeMs > 0) {
    m_shakeMs = max(0.0f, m_shakeMs - dt * 1000.0f);
    float amp = 3.5f * m_shakeMs / 380.0f;
    m_offsetX = fsin(m_time * 0.11f) * amp;
    m_offsetY = fcos(m_time * 0.13f) * amp;
  } else {
    m_offsetX = m_offsetY = 0;
  }
}

// --- Mise à jour ----------------------------------------------------------

// Demandé par le Shell (Retour, ON/OFF) pendant la partie. Pendant la mort
// (0,9 s), rien à mettre en pause : l'écran de fin arrive.
void SnakeApp::pause() {
  if (m_state == State::Countdown || m_state == State::Playing) {
    m_state = State::Paused;
    m_stateMs = 0;
  }
}

bool SnakeApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs * 0.001f;
  m_time += (float)dtMs;
  m_stateMs += (float)dtMs;
  m_foodAge += (float)dtMs;
  updateEffects(dt);

  static const Key kArrows[4] = {Key::Right, Key::Down, Key::Left, Key::Up};
  switch (m_state) {
    case State::Menu: {
      SettingsList::Result r = m_menu.update(in, dtMs);
      if (r.action == kPlay) {
        newGame();
      } else if (in.pressed(Key::Back) && !r.consumedBack) {
        finish(shell);
      }
      break;
    }
    case State::Countdown:
    case State::Playing:
      for (int d = 0; d < 4; d++) {
        if (in.pressed(kArrows[d])) queueDirection(d);
      }
      if (in.confirm() || in.pressed(Key::Back)) {
        m_state = State::Paused;
        m_stateMs = 0;
        break;
      }
      if (m_state == State::Countdown) {
        if (m_stateMs >= kCountdownMs) {
          m_state = State::Playing;
          m_stateMs = 0;
        }
        break;
      }
      if (m_bonus) {
        m_bonusLeft -= (float)dtMs;
        if (m_bonusLeft <= 0) m_bonus = false;
      }
      m_tickProgress += (float)dtMs;
      while (m_state == State::Playing && m_tickProgress >= tickMs()) {
        m_tickProgress -= tickMs();
        step();
      }
      if (m_state == State::Dying) m_tickProgress = tickMs();  // fige le serpent
      break;
    case State::Paused:
      if (in.confirm()) {
        m_state = State::Countdown;
        m_stateMs = kCountdownMs - 600.0f;  // reprise : un seul « 1 »
      } else if (in.pressed(Key::Back)) {
        openMenu();
      }
      break;
    case State::Dying:
      if (m_stateMs >= kDyingMs) {
        m_state = State::Over;
        m_stateMs = 0;
      }
      break;
    case State::Over:
      if (m_stateMs > 300.0f && in.confirm()) {
        newGame();
      } else if (in.pressed(Key::Back)) {
        openMenu();
      }
      break;
  }
  return true;  // fruits, langue, particules : animé en continu
}

// --- Dessin ---------------------------------------------------------------

SnakeApp::Point SnakeApp::wrappedDelta(Point from, Point to) const {
  Point d{to.x - from.x, to.y - from.y};
  if (d.x > 1.5f) d.x -= kCols;
  if (d.x < -1.5f) d.x += kCols;
  if (d.y > 1.5f) d.y -= kRows;
  if (d.y < -1.5f) d.y += kRows;
  return d;
}

SnakeApp::Point SnakeApp::toScreen(Point g) const {
  return Point{kBoardX + (g.x + 0.5f) * kCell + m_offsetX, kBoardY + (g.y + 0.5f) * kCell + m_offsetY};
}

// Tronçon droit entre deux centres de case : un rectangle arrondi de la
// largeur du corps (les bouts ronds font les virages).
void SnakeApp::drawLink(Canvas& c, Point a, Point b, float width, Color color, uint8_t a8) const {
  Point d = wrappedDelta(a, b);
  bool wrapped = absf(d.x - (b.x - a.x)) > 0.5f || absf(d.y - (b.y - a.y)) > 0.5f;
  Point ends[2][2] = {{a, Point{a.x + d.x, a.y + d.y}}, {Point{b.x - d.x, b.y - d.y}, b}};
  for (int k = 0; k < (wrapped ? 2 : 1); k++) {
    Point p = toScreen(ends[k][0]), q = toScreen(ends[k][1]);
    float r = width * 0.5f;
    c.fillRoundRect(min(p.x, q.x) - r, min(p.y, q.y) - r, absf(q.x - p.x) + width, absf(q.y - p.y) + width, r,
                    color, a8);
  }
}

void SnakeApp::drawBoard(Canvas& c, const Palette& p) const {
  float x = kBoardX - 4 + m_offsetX, y = kBoardY - 4 + m_offsetY;
  float w = kCols * kCell + 8, h = kRows * kCell + 8;
  c.fillRoundRect(x, y, w, h, 10, p.surface, 205);
  c.strokeRoundRect(x, y, w, h, 10, 1.0f, p.text, 60);
  int ox = (int)(m_offsetX + 0.5f), oy = (int)(m_offsetY + 0.5f);
  if (m_prefs->grid == 1) {
    for (int gy = 0; gy < kRows; gy++) {
      int py = kBoardY + gy * kCell + oy;
      if (!c.intersects(0, py, kScreenWidth, kCell)) continue;
      for (int gx = (gy & 1); gx < kCols; gx += 2) {
        c.fillRect(kBoardX + gx * kCell + ox, py, kCell, kCell, p.text, 14);
      }
    }
  } else if (m_prefs->grid == 2) {
    for (int gy = 1; gy < kRows; gy++) {
      int py = kBoardY + gy * kCell + oy;
      if (!c.intersects(0, py, kScreenWidth, 1)) continue;
      for (int gx = 1; gx < kCols; gx++) c.fillRect(kBoardX + gx * kCell + ox, py, 1, 1, p.text, 50);
    }
  }
}

void SnakeApp::drawFood(Canvas& c) const {
  // Pomme : ombre, fruit qui respire, reflet, feuille. Apparition en rebond.
  float pop = easeOutBack(m_foodAge / 260.0f);
  float s = pop * (1.0f + 0.07f * fsin(m_time * 0.006f));
  Point f = toScreen(Point{(float)m_foodX, (float)m_foodY});
  c.fillCircle(f.x + 0.8f, f.y + 1.6f, 4.2f * s, 0x0000, 70);
  c.fillCircle(f.x, f.y + 0.4f, 4.2f * s, kApple);
  c.fillCircle(f.x - 1.4f * s, f.y - 0.8f * s, 1.2f * s, 0xFFFF, 150);
  c.fillCapsule(f.x + 0.3f, f.y - 3.6f * s, f.x + 2.6f * s, f.y - 5.6f * s, 1.0f * s, kLeaf);

  if (!m_bonus) return;
  // Fruit doré : étincelles qui tournent, minuteur en points autour.
  Point b = toScreen(Point{(float)m_bonusX, (float)m_bonusY});
  bool blink = m_bonusLeft < 1500.0f && (int)(m_time / 120.0f) % 2 == 0;
  float r = 4.6f + 0.5f * fsin(m_time * 0.01f);
  c.fillCircle(b.x, b.y, r + 3.0f, kGold, 50);
  if (!blink) c.fillCircle(b.x, b.y, r, kGold);
  c.fillCircle(b.x - 1.5f, b.y - 1.5f, 1.3f, 0xFFFF, 190);
  float spin = m_time * 0.004f;
  for (int i = 0; i < 4; i++) {
    float a = spin + (float)i * kPi * 0.5f;
    c.fillCapsule(b.x + fcos(a) * 6.5f, b.y + fsin(a) * 6.5f, b.x + fcos(a) * 8.5f, b.y + fsin(a) * 8.5f, 0.6f,
                  0xFFFF, 200);
  }
  int dots = iceil(m_bonusLeft / kBonusMs * 12.0f);
  for (int i = 0; i < dots; i++) {
    float a = -kPi * 0.5f + (float)i * (kPi / 6.0f);
    c.fillCircle(b.x + fcos(a) * 11.0f, b.y + fsin(a) * 11.0f, 0.9f, kGold, 220);
  }
}

void SnakeApp::drawHead(Canvas& c, const Palette& p, Point h, uint8_t a8) const {
  Point s = toScreen(h);
  float fx = (float)kDX[m_dir], fy = (float)kDY[m_dir];  // vers l'avant
  float sx = -fy, sy = fx;                                // vers le côté
  c.fillRoundRect(s.x - 5.0f, s.y - 5.0f, 10.0f, 10.0f, 4.5f, p.accent, a8);

  // Langue de temps en temps (pas pendant la mort).
  bool dead = m_state == State::Dying || m_state == State::Over;
  float tongue = (float)((int)m_time % 2300);
  if (!dead && tongue < 240.0f) {
    float len = 3.5f * fsin(tongue / 240.0f * kPi);
    c.fillCapsule(s.x + fx * 5.0f, s.y + fy * 5.0f, s.x + fx * (5.0f + len), s.y + fy * (5.0f + len), 0.7f, kTongue,
                  a8);
  }

  // Yeux : clignent parfois, en croix une fois mort.
  bool blink = (int)m_time % 3100 < 110;
  for (int side = -1; side <= 1; side += 2) {
    float ex = s.x + fx * 1.4f + sx * 2.4f * (float)side, ey = s.y + fy * 1.4f + sy * 2.4f * (float)side;
    if (dead) {
      c.fillCapsule(ex - 1.3f, ey - 1.3f, ex + 1.3f, ey + 1.3f, 0.55f, kPupil, a8);
      c.fillCapsule(ex - 1.3f, ey + 1.3f, ex + 1.3f, ey - 1.3f, 0.55f, kPupil, a8);
    } else if (blink) {
      c.fillCapsule(ex - sx * 1.4f, ey - sy * 1.4f, ex + sx * 1.4f, ey + sy * 1.4f, 0.5f, kPupil, a8);
    } else {
      c.fillCircle(ex, ey, 1.9f, 0xFFFF, a8);
      c.fillCircle(ex + fx * 0.7f, ey + fy * 0.7f, 1.0f, kPupil, a8);
    }
  }
}

void SnakeApp::drawSnake(Canvas& c, const Palette& p) const {
  // Points du corps : tête interpolée, centres des cases, queue interpolée.
  float t = saturate(m_tickProgress / tickMs());
  Point cur0{(float)m_x[0], (float)m_y[0]};
  Point d0 = wrappedDelta(cur0, Point{(float)m_prevX[0], (float)m_prevY[0]});
  Point head{cur0.x + d0.x * (1.0f - t), cur0.y + d0.y * (1.0f - t)};
  int last = m_length - 1;
  Point curT{(float)m_x[last], (float)m_y[last]};
  Point dT = wrappedDelta(curT, Point{(float)m_prevX[last], (float)m_prevY[last]});
  Point tail{curT.x + dT.x * (1.0f - t), curT.y + dT.y * (1.0f - t)};

  Color tailColor = mix(p.accent, toColor(p.bgBottom), 0.5f);
  bool dying = m_state == State::Dying || m_state == State::Over;
  // Tronçon k relie le point k au point k+1 (0 = tête). Dessin de la queue vers la tête.
  for (int k = m_length - 1; k >= 0; k--) {
    Point a = k == 0 ? head : Point{(float)m_x[k], (float)m_y[k]};
    Point b = k == m_length - 1 ? tail : Point{(float)m_x[k + 1], (float)m_y[k + 1]};
    float f = (float)k / (float)max(m_length - 1, 1);
    float opacity = 1.0f;
    if (dying) opacity = 1.0f - saturate((m_stateMs - 120.0f - (float)k * 18.0f) / 260.0f) * 0.75f;
    drawLink(c, a, b, lerp(8.6f, 5.0f, f), mix(p.accent, tailColor, f), alpha(opacity));
  }
  drawHead(c, p, head, 255);
}

static void appendInt(char*& q, int v) {
  char d[8];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 7);
  while (n > 0) *q++ = d[--n];
}

void SnakeApp::drawHud(Canvas& c, const Palette& p) const {
  if (!c.intersects(0, 0, kScreenWidth, 26)) return;
  char score[8], best[8];
  char* q = score;
  appendInt(q, m_score);
  *q = 0;
  q = best;
  appendInt(q, m_prefs->best);
  *q = 0;
  c.drawText("Score", 12, 11, 1, p.textDim);
  c.drawText(score, 48, 7, 2, p.text);
  c.drawTextRight(best, 308, 7, 2, p.text);
  c.drawTextRight("Record", 302 - Canvas::textWidth(best, 2), 11, 1, p.textDim);
  if (m_bonus) {
    float w = 70.0f * m_bonusLeft / kBonusMs;
    c.fillRoundRect(125, 12, 70, 4, 2, p.textDim, 60);
    c.fillRoundRect(125, 12, w, 4, 2, kGold);
  }
}

void SnakeApp::drawCard(Canvas& c, const Palette& p, const char* title, const char* line1, const char* line2,
                        float opacity, bool highlight) const {
  float lift = (1.0f - easeOutCubic(opacity)) * 14.0f;
  float x = 60, y = 78 + lift, w = 200, h = 92;
  drawGlass(c, p, x, y, w, h, 16, opacity);
  c.fillRoundRect(x, y, w, h, 16, p.surface, alpha(opacity * 0.45f));
  c.strokeRoundRect(x, y, w, h, 16, 1.5f, p.accent, alpha(opacity * 0.8f));
  c.drawTextCentered(title, 160, (int)(y + 14), 2, p.text, alpha(opacity));
  Color lineColor = highlight ? (((int)(m_time / 260.0f) % 2) ? kGold : p.accent) : p.text;
  c.drawTextCentered(line1, 160, (int)(y + 42), 1, lineColor, alpha(opacity));
  c.drawTextCentered(line2, 160, (int)(y + 66), 1, p.textDim, alpha(opacity));
}

void SnakeApp::drawMenu(Canvas& c, const Palette& p) const {
  float intro = easeOutCubic(m_stateMs / 400.0f);
  c.drawTextCentered("SNAKE", 160, (int)(18 - (1.0f - intro) * 10), 5, p.accent, alpha(intro));
  if (m_prefs->best > 0) {
    char text[24] = "Record : ";
    char* q = text + 9;
    appendInt(q, m_prefs->best);
    *q = 0;
    c.drawTextCentered(text, 160, 62, 1, p.textDim, alpha(intro));
  }
  // Petit serpent décoratif qui ondule de gauche à droite.
  float phase = m_time * 0.0035f;
  float baseX = -60.0f + (float)((int)(m_time * 0.06f) % 440);
  for (int i = 13; i >= 0; i--) {
    float x = baseX - (float)i * 7.0f;
    float y = 100.0f + fsin(phase - (float)i * 0.45f) * 9.0f;
    float r = lerp(5.2f, 2.6f, (float)i / 13.0f);
    c.fillCircle(x, y, r, mix(p.accent, toColor(p.bgBottom), (float)i / 26.0f), alpha(intro));
  }
  float hy = 100.0f + fsin(phase) * 9.0f;
  c.fillCircle(baseX + 2.0f, hy - 2.0f, 1.4f, 0xFFFF, alpha(intro));
  m_menu.draw(c, p, intro);
}

void SnakeApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_state == State::Menu) {
    drawMenu(c, p);
    return;
  }
  drawHud(c, p);
  drawBoard(c, p);
  Rect saved = c.clip();
  c.setClip(Rect{kBoardX + (int)m_offsetX, kBoardY + (int)m_offsetY, kCols * kCell, kRows * kCell}.intersected(saved));
  drawFood(c);
  drawSnake(c, p);
  c.setClip(saved);

  for (int i = 0; i < m_particleCount; i++) {
    const Particle& pt = m_particles[i];
    Point s = toScreen(Point{pt.x - 0.5f, pt.y - 0.5f});
    float life = pt.life / pt.maxLife;
    c.fillCircle(s.x, s.y, pt.size * (0.5f + 0.5f * life), pt.color, alpha(life));
  }
  for (int i = 0; i < m_popupCount; i++) {
    const Popup& pp = m_popups[i];
    Point s = toScreen(Point{pp.x - 0.5f, pp.y - 0.5f});
    float k = pp.age / 0.8f;
    bool big = pp.text[1] == '5';
    c.drawTextCentered(pp.text, (int)s.x, (int)(s.y - 10.0f - k * 18.0f), big ? 2 : 1, pp.color, alpha(1.0f - k * k));
  }

  switch (m_state) {
    case State::Countdown: {
      float k = m_stateMs / 500.0f;
      int n = 3 - (int)k;
      if (n >= 1) {
        float f = k - (float)(int)k;
        char digit[2] = {(char)('0' + n), 0};
        int scale = (int)lerp(9.0f, 6.0f, easeOutCubic(f));
        c.drawTextCentered(digit, 160, 130 - scale * 4, scale, p.text, alpha(1.0f - f * f));
      }
      break;
    }
    case State::Paused:
      drawCard(c, p, "Pause", "OK : reprendre", "Retour : menu", saturate(m_stateMs / 180.0f), false);
      break;
    case State::Over: {
      char text[24] = "Score : ";
      char* q = text + 8;
      appendInt(q, m_score);
      *q = 0;
      drawCard(c, p, m_newRecord ? "Nouveau record !" : "Partie finie", text, "OK : rejouer   Retour : menu",
               saturate(m_stateMs / 260.0f), m_newRecord);
      break;
    }
    default:
      break;
  }
}

}  // namespace lw
