// Blocs : des pièces de 4 carrés tombent, on les tourne et les range ;
// une ligne pleine disparaît. Sac de 7 pièces, pièce fantôme, chute rapide,
// délai de verrouillage, niveaux qui accélèrent, record.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

// 4 rotations par pièce, grille 4x4 (bit 15 = coin haut gauche).
const uint16_t kShapes[7][4] = {
    {0x0F00, 0x2222, 0x00F0, 0x4444},  // I
    {0x8E00, 0x6440, 0x0E20, 0x44C0},  // J
    {0x2E00, 0x4460, 0x0E80, 0xC440},  // L
    {0x6600, 0x6600, 0x6600, 0x6600},  // O
    {0x6C00, 0x4620, 0x06C0, 0x8C40},  // S
    {0x4E00, 0x4640, 0x0E40, 0x4C40},  // T
    {0xC600, 0x2640, 0x0C60, 0x4C80},  // Z
};
const Rgb kColors[7] = {0x22D3EE, 0x3B82F6, 0xF97316, 0xFACC15, 0x22C55E, 0xA855F7, 0xEF4444};
const char* const kStartLevels[] = {"1", "3", "5", "8", "10"};
const int kStartLevelValues[] = {0, 2, 4, 7, 9};
enum { kActPlay = 1 };

class BlocksGame final : public MiniGame {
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
    m_time += dt;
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
        return true;
      case State::Paused:
        if (in.confirm()) {
          m_state = State::Playing;
        } else if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        return true;
      case State::Over:
        if (m_stateMs > 600.0f && in.confirm()) newGame();
        if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        return true;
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
    // Puits.
    c.fillRoundRect(kX - 4, kY - 4, kW * kCell + 8, kH * kCell + 8, 8, toColor(0x0B1020), 230);
    for (int y = 0; y < kH; y++) {
      int py = kY + y * kCell;
      if (!c.intersects(kX, py, kW * kCell, kCell)) continue;
      bool clearing = m_clearMs >= 0 && (m_clearMask >> y) & 1;
      for (int x = 0; x < kW; x++) {
        int v = m_cells[y][x];
        if (v) {
          if (clearing) {
            float k = saturate(m_clearMs / kClearMs);
            drawBlock(c, kX + x * kCell, py, mix(toColor(kColors[v - 1]), 0xFFFF, 1.0f - k * 0.3f), alpha(1.0f - k));
          } else {
            drawBlock(c, kX + x * kCell, py, toColor(kColors[v - 1]), 255);
          }
        } else if ((x + y) & 1) {
          c.fillRect(kX + x * kCell, py, kCell, kCell, 0xFFFF, 6);
        }
      }
    }
    if (m_state != State::Over && m_clearMs < 0) {
      // Pièce fantôme puis pièce active.
      if (m_data->blocksGhost) {
        int gy = m_py;
        while (fits(m_piece, m_rot, m_px, gy + 1)) gy++;
        forCells(m_piece, m_rot, [&](int cx, int cy) {
          int x = kX + (m_px + cx) * kCell, y = kY + (gy + cy) * kCell;
          if (gy + cy >= 0) c.strokeRoundRect(x + 1, y + 1, kCell - 2, kCell - 2, 2, 1.2f, toColor(kColors[m_piece]), 140);
        });
      }
      forCells(m_piece, m_rot, [&](int cx, int cy) {
        if (m_py + cy >= 0) drawBlock(c, kX + (m_px + cx) * kCell, kY + (m_py + cy) * kCell, toColor(kColors[m_piece]), 255);
      });
    }
    // Panneau : suivante, score, lignes, niveau, record.
    drawGlass(c, p, 228, 10, 84, 64, 12);
    c.drawTextCentered("Suivante", 270, 15, 1, p.textDim);
    forCells(m_next, 0, [&](int cx, int cy) {
      float ox = m_next == 0 || m_next == 3 ? 248 : 253;
      drawBlock(c, (int)ox + cx * 10, 34 + cy * 10, toColor(kColors[m_next]), 255, 10);
    });
    const char* labels[4] = {"Score", "Lignes", "Niveau", "Record"};
    int values[4] = {m_score, m_lines, m_level + 1, max(m_score, m_data->blocksBest)};
    for (int i = 0; i < 4; i++) {
      int y = 82 + i * 36;
      drawGlass(c, p, 228, (float)y, 84, 30, 10);
      c.drawText(labels[i], 234, y + 4, 1, p.textDim);
      char s[12];
      char* q = s;
      mgAppendInt(q, values[i]);
      *q = 0;
      c.drawTextRight(s, 306, y + 17, 1, p.text);
    }
    c.drawText("Haut : tourner", 8, 160, 1, p.textDim);
    c.drawText("Bas : accélérer", 8, 174, 1, p.textDim);
    c.drawText("OK : poser", 8, 188, 1, p.textDim);
    c.drawText("Retour : pause", 8, 202, 1, p.textDim);
    if (m_state == State::Paused) {
      drawPauseCard(c, p, saturate(m_stateMs / 180.0f), kX + kW * kCell / 2.0f, 120);
    } else if (m_state == State::Over) {
      char line[32];
      char* q = line;
      mgAppend(q, "Score : ");
      mgAppendInt(q, m_score);
      if (m_record) mgAppend(q, "  Record !");
      *q = 0;
      drawCard(c, p, saturate((m_stateMs - 300.0f) / 250.0f), "Perdu !", line, "OK : rejouer  Retour : menu",
               kX + kW * kCell / 2.0f, 120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kW = 10, kH = 20, kCell = 11;
  static constexpr int kX = 160 - kW * kCell / 2, kY = 10;
  static constexpr float kClearMs = 260.0f;

  template <class F>
  static void forCells(int piece, int rot, F f) {
    uint16_t m = kShapes[piece][rot & 3];
    for (int k = 0; k < 16; k++) {
      if (m & (0x8000 >> k)) f(k % 4, k / 4);
    }
  }

  static void drawBlock(Canvas& c, int x, int y, Color col, uint8_t a, int size = kCell) {
    c.fillRect(x, y, size - 1, size - 1, col, a);
    c.fillRect(x, y, size - 1, 2, 0xFFFF, (uint8_t)(a * 0.35f));
    c.fillRect(x, y + size - 3, size - 1, 2, 0x0000, (uint8_t)(a * 0.3f));
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Niveau de départ", &m_data->blocksStartLevel, kStartLevels, 5);
    m_items[n++] = SettingItem::toggle("Pièce fantôme", &m_data->blocksGhost);
    char* q = m_bestText;
    mgAppend(q, "Record : ");
    mgAppendInt(q, m_data->blocksBest);
    *q = 0;
    m_items[n++] = SettingItem::header(m_bestText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  bool fits(int piece, int rot, int px, int py) const {
    bool ok = true;
    forCells(piece, rot, [&](int cx, int cy) {
      int x = px + cx, y = py + cy;
      if (x < 0 || x >= kW || y >= kH) ok = false;
      else if (y >= 0 && m_cells[y][x]) ok = false;
    });
    return ok;
  }

  int nextFromBag() {
    if (m_bagLeft == 0) {
      for (int i = 0; i < 7; i++) m_bag[i] = (uint8_t)i;
      for (int k = 6; k > 0; k--) {
        int j = (int)(mgRandom() % (uint32_t)(k + 1));
        uint8_t t = m_bag[k];
        m_bag[k] = m_bag[j];
        m_bag[j] = t;
      }
      m_bagLeft = 7;
    }
    return m_bag[--m_bagLeft];
  }

  void newGame() {
    for (int y = 0; y < kH; y++) {
      for (int x = 0; x < kW; x++) m_cells[y][x] = 0;
    }
    m_bagLeft = 0;
    m_score = m_lines = 0;
    m_level = kStartLevelValues[clamp(m_data->blocksStartLevel, 0, 4)];
    m_record = false;
    m_clearMs = -1;
    m_next = nextFromBag();
    spawn();
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void spawn() {
    m_piece = m_next;
    m_next = nextFromBag();
    m_rot = 0;
    m_px = 3;
    m_py = -1;
    m_fallMs = 0;
    m_lockMs = 0;
    m_lockResets = 0;
    if (!fits(m_piece, m_rot, m_px, m_py)) gameOver();
  }

  void gameOver() {
    m_state = State::Over;
    m_stateMs = 0;
    if (m_score > m_data->blocksBest) {
      m_data->blocksBest = m_score;
      m_record = true;
    }
  }

  void lock() {
    bool above = false;
    forCells(m_piece, m_rot, [&](int cx, int cy) {
      int y = m_py + cy;
      if (y < 0) above = true;
      else m_cells[y][m_px + cx] = (uint8_t)(m_piece + 1);
    });
    if (above) {
      gameOver();
      return;
    }
    m_clearMask = 0;
    int n = 0;
    for (int y = 0; y < kH; y++) {
      bool full = true;
      for (int x = 0; x < kW; x++) full &= m_cells[y][x] != 0;
      if (full) {
        m_clearMask |= 1u << y;
        n++;
      }
    }
    if (n) {
      static const int kPoints[5] = {0, 100, 300, 500, 800};
      m_score += kPoints[n] * (m_level + 1);
      m_lines += n;
      m_level = max(m_level, kStartLevelValues[clamp(m_data->blocksStartLevel, 0, 4)] + m_lines / 10);
      m_clearMs = 0;  // effacement animé, puis tassement
    } else {
      spawn();
    }
  }

  void collapse() {
    int dst = kH - 1;
    for (int y = kH - 1; y >= 0; y--) {
      if ((m_clearMask >> y) & 1) continue;
      for (int x = 0; x < kW; x++) m_cells[dst][x] = m_cells[y][x];
      dst--;
    }
    for (; dst >= 0; dst--) {
      for (int x = 0; x < kW; x++) m_cells[dst][x] = 0;
    }
    m_clearMs = -1;
    spawn();
  }

  void tryMove(int dx, int drot) {
    int rot = (m_rot + drot) & 3;
    static const int kKicks[5] = {0, -1, 1, -2, 2};
    for (int k = 0; k < (drot ? 5 : 1); k++) {
      if (fits(m_piece, rot, m_px + dx + kKicks[k], m_py)) {
        m_px += dx + kKicks[k];
        m_rot = rot;
        if (m_lockResets < 15 && !fits(m_piece, m_rot, m_px, m_py + 1)) {
          m_lockMs = 0;
          m_lockResets++;
        }
        return;
      }
    }
  }

  void play(const Input& in, float dt) {
    if (m_clearMs >= 0) {
      m_clearMs += dt;
      if (m_clearMs >= kClearMs) collapse();
      return;
    }
    if (in.pressed(Key::Left)) tryMove(-1, 0);
    if (in.pressed(Key::Right)) tryMove(1, 0);
    if (in.pressed(Key::Up)) tryMove(0, 1);
    if (in.pressed(Key::OK) || in.pressed(Key::Exe)) {
      while (fits(m_piece, m_rot, m_px, m_py + 1)) {
        m_py++;
        m_score += 2;
      }
      lock();
      return;
    }
    float step = in.down(Key::Down) ? 35.0f : max(55.0f, 800.0f - (float)m_level * 72.0f);
    m_fallMs += dt;
    while (m_fallMs >= step) {
      m_fallMs -= step;
      if (fits(m_piece, m_rot, m_px, m_py + 1)) {
        m_py++;
        m_lockMs = 0;
        if (in.down(Key::Down)) m_score += 1;
      } else {
        m_fallMs = 0;
        break;
      }
    }
    if (!fits(m_piece, m_rot, m_px, m_py + 1)) {
      m_lockMs += dt;
      if (m_lockMs >= 420.0f) lock();
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0;
  SettingItem m_items[5];
  SettingsList m_menu;
  char m_bestText[32] = {};
  uint8_t m_cells[kH][kW];
  uint8_t m_bag[7];
  int m_bagLeft = 0;
  int m_piece = 0, m_next = 0, m_rot = 0, m_px = 3, m_py = 0;
  float m_fallMs = 0, m_lockMs = 0, m_clearMs = -1;
  int m_lockResets = 0;
  uint32_t m_clearMask = 0;
  int m_score = 0, m_lines = 0, m_level = 0;
  bool m_record = false;
};

}  // namespace

void iconBlocks(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Puits 4x4 : deux lignes posées (incomplètes) et une pièce en T qui tombe.
  float b = s * 0.22f, x0 = cx - b * 2, y0 = cy - b * 2;
  struct Cell { int x, y; uint32_t rgb; };
  static const Cell kCells[] = {
      {1, 0, 0xFFFFFF}, {0, 1, 0xFFFFFF}, {1, 1, 0xFFFFFF}, {2, 1, 0xFFFFFF},  // T qui tombe
      {0, 3, 0xFACC15}, {1, 3, 0xFACC15}, {3, 3, 0x22D3EE}, {3, 2, 0x22D3EE},
      {0, 2, 0xF472B6}, {2, 3, 0xF472B6}, {2, 2, 0xF472B6},
  };
  c.fillRoundRect(x0 - 2, y0 - 2, b * 4 + 4, b * 4 + 4, s * 0.06f, 0x0000, (uint8_t)(a * 0.2f));
  for (const Cell& k : kCells) {
    float x = x0 + k.x * b, y = y0 + k.y * b;
    c.fillRoundRect(x + 0.5f, y + 0.5f, b - 1, b - 1, b * 0.18f, toColor(k.rgb), a);
    c.fillRect((int)(x + 1.5f), (int)(y + 1.5f), (int)(b * 0.35f), 1, 0xFFFF, (uint8_t)(a * 0.5f));
  }
}

App* createBlocks(void* m) {
  static_assert(sizeof(BlocksGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) BlocksGame();
}

}  // namespace lw
