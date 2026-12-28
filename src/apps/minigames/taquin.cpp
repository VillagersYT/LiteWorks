// Taquin : remettre les tuiles dans l'ordre en les faisant glisser dans la
// case vide. 3x3, 4x4 ou 5x5, mélange toujours soluble, coups et temps,
// records (moins de coups, meilleur temps) par taille.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kSizes[] = {"3x3", "4x4", "5x5"};
enum { kActPlay = 1 };
constexpr int kMaxN = 5;

class TaquinGame final : public MiniGame {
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
    if (m_state != State::Paused) m_time += dt;
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.changed) buildMenu();
        if (r.action == kActPlay) newGame();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing:
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        if (m_moves > 0) m_playMs += dt;  // le chrono part au premier coup
        // La flèche pousse la tuile voisine de la case vide dans ce sens.
        if (in.pressed(Key::Up)) slide(0, 1);
        if (in.pressed(Key::Down)) slide(0, -1);
        if (in.pressed(Key::Left)) slide(1, 0);
        if (in.pressed(Key::Right)) slide(-1, 0);
        break;
      case State::Paused:
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Over:
        if (m_stateMs > 800.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    if (m_state != State::Paused) {
      // Glissement : décalage qui revient à zéro.
      float k = saturate(dt / 70.0f);
      for (int i = 0; i < m_n * m_n; i++) {
        m_offX[i] -= m_offX[i] * k;
        m_offY[i] -= m_offY[i] * k;
        if (absf(m_offX[i]) < 0.01f) m_offX[i] = 0;
        if (absf(m_offY[i]) < 0.01f) m_offY[i] = 0;
      }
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
    drawBoard(c, p);
    drawSide(c, p);
    if (m_state == State::Paused) {
      drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    } else if (m_state == State::Over) {
      char line[40];
      char* q = line;
      mgAppendInt(q, m_moves);
      mgAppend(q, " coups · ");
      mgAppendTenths(q, (int)(m_playMs / 100.0f));
      if (m_recordMoves || m_recordTime) mgAppend(q, " · Record !");
      *q = 0;
      drawCard(c, p, saturate((m_stateMs - 500.0f) / 250.0f), "Résolu !", line, "OK : rejouer  Retour : menu", 120,
               120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kBoard = 216, kX = 8, kY = 12;

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Mélanger et jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Taille", &m_data2->taquinSize, kSizes, 3);
    int s = clamp(m_data2->taquinSize, 0, 2);
    char* q = m_statsText;
    mgAppend(q, "Records : ");
    if (m_data2->taquinBestMoves[s] > 0) {
      mgAppendInt(q, m_data2->taquinBestMoves[s]);
      mgAppend(q, " coups · ");
      mgAppendTenths(q, m_data2->taquinBestTime[s]);
    } else {
      mgAppend(q, "aucun");
    }
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void newGame() {
    m_size = clamp(m_data2->taquinSize, 0, 2);
    m_n = 3 + m_size;
    int count = m_n * m_n;
    // Permutation paire au hasard, case vide en bas à droite : toujours soluble.
    do {
      for (int i = 0; i < count - 1; i++) m_tiles[i] = (uint8_t)(i + 1);
      for (int i = count - 2; i > 0; i--) {
        int j = (int)(mgRandom() % (uint32_t)(i + 1));
        uint8_t t = m_tiles[i];
        m_tiles[i] = m_tiles[j];
        m_tiles[j] = t;
      }
      int inversions = 0;
      for (int i = 0; i < count - 1; i++) {
        for (int j = i + 1; j < count - 1; j++) inversions += m_tiles[i] > m_tiles[j];
      }
      if (inversions & 1) {
        uint8_t t = m_tiles[0];
        m_tiles[0] = m_tiles[1];
        m_tiles[1] = t;
      }
      m_tiles[count - 1] = 0;
    } while (solved());
    m_blank = count - 1;
    for (int i = 0; i < count; i++) {
      // Tuiles qui arrivent en cascade.
      m_offX[i] = 0;
      m_offY[i] = -(float)(m_n - i / m_n) * 0.6f - 0.2f * (i % m_n);
    }
    m_moves = 0;
    m_playMs = 0;
    m_recordMoves = m_recordTime = false;
    m_state = State::Playing;
    m_stateMs = 0;
  }

  bool solved() const {
    int count = m_n * m_n;
    for (int i = 0; i < count - 1; i++) {
      if (m_tiles[i] != i + 1) return false;
    }
    return true;
  }

  // Déplace dans la case vide la tuile située en (vide + dx, vide + dy).
  void slide(int dx, int dy) {
    int bx = m_blank % m_n, by = m_blank / m_n;
    int tx = bx + dx, ty = by + dy;
    if (tx < 0 || ty < 0 || tx >= m_n || ty >= m_n) {
      m_bumpMs = m_time;
      m_bumpX = (float)-dx;
      m_bumpY = (float)-dy;
      return;
    }
    int from = ty * m_n + tx;
    m_tiles[m_blank] = m_tiles[from];
    m_tiles[from] = 0;
    m_offX[m_blank] = (float)dx + m_offX[from];
    m_offY[m_blank] = (float)dy + m_offY[from];
    m_offX[from] = m_offY[from] = 0;
    m_blank = from;
    m_moves++;
    if (solved()) {
      int tenths = (int)(m_playMs / 100.0f);
      int& bm = m_data2->taquinBestMoves[m_size];
      int& bt = m_data2->taquinBestTime[m_size];
      if (bm == 0 || m_moves < bm) {
        bm = m_moves;
        m_recordMoves = true;
      }
      if (bt == 0 || tenths < bt) {
        bt = tenths;
        m_recordTime = true;
      }
      m_state = State::Over;
      m_stateMs = 0;
    }
  }

  void drawBoard(Canvas& c, const Palette& p) const {
    drawGlass(c, p, kX - 4, kY - 4, kBoard + 8, kBoard + 8, 14);
    float cell = (float)kBoard / m_n;
    float gap = m_n == 5 ? 2.5f : 3.0f;
    // Petit rebond quand on pousse contre le bord.
    float bump = 0;
    float since = m_time - m_bumpMs;
    if (since < 200.0f) bump = fsin(since / 200.0f * kPi) * 3.0f;
    int scale = m_n == 3 ? 4 : (m_n == 4 ? 3 : 2);
    bool won = m_state == State::Over;
    for (int i = 0; i < m_n * m_n; i++) {
      int v = m_tiles[i];
      if (!v) continue;
      float x = kX + (i % m_n + m_offX[i]) * cell + gap, y = kY + (i / m_n + m_offY[i]) * cell + gap;
      float w = cell - 2 * gap;
      if (!c.intersects((int)x - 5, (int)y - 5, (int)w + 10, (int)w + 12)) continue;
      // Couleur selon la place visée (dégradé de teintes, ligne par ligne).
      int target = v - 1;
      float hue = (float)(target / m_n) / m_n * 300.0f + (float)(target % m_n) / m_n * 40.0f;
      Rgb rgb = hsvToRgb(Hsv{hue, 0.55f, 0.92f});
      bool home = target == i && m_offX[i] == 0 && m_offY[i] == 0;
      float pulse = won ? 0.5f + 0.5f * fsin(m_stateMs * 0.006f - i * 0.4f) : 0;
      float bx = x + m_bumpX * bump, by = y + m_bumpY * bump;
      c.fillRoundRect(bx, by + 2, w, w, cell * 0.16f, 0x0000, 70);
      c.fillRoundRect(bx, by, w, w, cell * 0.16f, toColor(rgb));
      c.fillRoundRect(bx + 3, by + 2, w - 6, w * 0.35f, cell * 0.12f, 0xFFFF, (uint8_t)(50 + pulse * 60));
      if (home) c.strokeRoundRect(bx + 1, by + 1, w - 2, w - 2, cell * 0.15f, 1.5f, 0xFFFF, 130);
      char s[4];
      char* q = s;
      mgAppendInt(q, v);
      *q = 0;
      int tw = Canvas::textWidth(s, scale);
      c.drawText(s, (int)(bx + w / 2) - tw / 2 + 1, (int)(by + w / 2) - scale * 4 + 1, scale, 0x0000, 70);
      c.drawText(s, (int)(bx + w / 2) - tw / 2, (int)(by + w / 2) - scale * 4, scale, toColor(0x1F2937));
    }
  }

  void drawSide(Canvas& c, const Palette& p) const {
    const float x = 236, w = 78;
    drawGlass(c, p, x, 8, w, 104, 12);
    char s[24];
    char* q = s;
    c.drawTextCentered("Coups", (int)(x + w / 2), 16, 1, p.textDim);
    mgAppendInt(q, m_moves);
    *q = 0;
    c.drawTextCentered(s, (int)(x + w / 2), 30, 2, p.text);
    c.drawTextCentered("Temps", (int)(x + w / 2), 60, 1, p.textDim);
    q = s;
    mgAppendTenths(q, (int)(m_playMs / 100.0f));
    *q = 0;
    c.drawTextCentered(s, (int)(x + w / 2), 76, 1, p.text);
    // Records.
    drawGlass(c, p, x, 118, w, 64, 12);
    c.drawTextCentered("Records", (int)(x + w / 2), 125, 1, p.accent);
    int bm = m_data2->taquinBestMoves[m_size], bt = m_data2->taquinBestTime[m_size];
    q = s;
    if (bm > 0) {
      mgAppendInt(q, bm);
      mgAppend(q, " coups");
    } else {
      mgAppend(q, "-");
    }
    *q = 0;
    c.drawTextCentered(s, (int)(x + w / 2), 143, 1, p.text);
    q = s;
    if (bt > 0) mgAppendTenths(q, bt);
    else mgAppend(q, "-");
    *q = 0;
    c.drawTextCentered(s, (int)(x + w / 2), 160, 1, p.text);
    c.drawTextCentered("Flèches :", (int)(x + w / 2), 196, 1, p.textDim);
    c.drawTextCentered("glisser", (int)(x + w / 2), 210, 1, p.textDim);
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_playMs = 0;
  float m_bumpMs = -1000, m_bumpX = 0, m_bumpY = 0;
  SettingItem m_items[4];
  SettingsList m_menu;
  char m_statsText[48] = {};
  int m_size = 1, m_n = 4, m_blank = 15, m_moves = 0;
  uint8_t m_tiles[kMaxN * kMaxN] = {};
  float m_offX[kMaxN * kMaxN] = {}, m_offY[kMaxN * kMaxN] = {};  // en cases
  bool m_recordMoves = false, m_recordTime = false;
};

}  // namespace

void iconTaquin(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // 3x3 tuiles, la case vide en bas à droite, une tuile en train de glisser.
  float cell = s * 0.27f, g = s * 0.025f;
  float x0 = cx - cell * 1.5f, y0 = cy - cell * 1.5f;
  for (int i = 0; i < 8; i++) {
    float x = x0 + (i % 3) * cell + g, y = y0 + (i / 3) * cell + g;
    if (i == 7) x += cell * 0.35f;
    c.fillRoundRect(x, y, cell - 2 * g, cell - 2 * g, cell * 0.22f, 0xFFFF, (uint8_t)(a * (i == 7 ? 1.0f : 0.8f)));
    c.fillCircle(x + cell / 2 - g, y + cell / 2 - g, cell * 0.12f, toColor(0xCA8A04), a);
  }
}

App* createTaquin(void* m) {
  static_assert(sizeof(TaquinGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) TaquinGame();
}

}  // namespace lw
