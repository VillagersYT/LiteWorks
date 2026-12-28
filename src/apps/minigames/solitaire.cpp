// Solitaire (Klondike) : tirage 1 ou 3, déplacements au curseur, envoi
// automatique aux fondations (EXE), fin de partie automatique, coups,
// chrono, statistiques.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kDraws[] = {"1 carte", "3 cartes"};
const char* const kRanks[14] = {"", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "V", "D", "R"};
enum { kActPlay = 1, kActResume };
constexpr uint8_t kUp = 0x80;
constexpr Color kRed = toColor(0xDC2626);
constexpr Color kBlack = toColor(0x111827);

inline int rankOf(uint8_t c) { return c & 15; }
inline int suitOf(uint8_t c) { return (c >> 4) & 3; }
inline bool isRed(uint8_t c) { return suitOf(c) == 1 || suitOf(c) == 2; }

// Triangle plein, ligne par ligne : demi-largeur de w0 (en y0) à w1 (en y1).
void trapezoid(Canvas& c, float cx, float y0, float y1, float w0, float w1, Color col, uint8_t a) {
  int ya = (int)(y0 + 0.5f), yb = (int)(y1 + 0.5f);
  for (int y = ya; y < yb; y++) {
    float t = (yb - ya) > 1 ? (float)(y - ya) / (float)(yb - ya - 1) : 0.0f;
    float w = lerp(w0, w1, t);
    int x0 = (int)(cx - w + 0.5f), x1 = (int)(cx + w + 0.5f);
    if (x1 > x0) c.fillRect(x0, y, x1 - x0, 1, col, a);
  }
}

void drawSuit(Canvas& c, int suit, float cx, float cy, float s, uint8_t a) {
  Color col = (suit == 1 || suit == 2) ? kRed : kBlack;
  switch (suit) {
    case 0:  // pique
      c.fillCircle(cx - s * 0.22f, cy + s * 0.05f, s * 0.24f, col, a);
      c.fillCircle(cx + s * 0.22f, cy + s * 0.05f, s * 0.24f, col, a);
      trapezoid(c, cx, cy - s * 0.5f, cy + s * 0.12f, 0.0f, s * 0.44f, col, a);
      trapezoid(c, cx, cy + s * 0.1f, cy + s * 0.5f, s * 0.05f, s * 0.2f, col, a);
      break;
    case 1:  // cœur
      c.fillCircle(cx - s * 0.22f, cy - s * 0.16f, s * 0.25f, col, a);
      c.fillCircle(cx + s * 0.22f, cy - s * 0.16f, s * 0.25f, col, a);
      trapezoid(c, cx, cy - s * 0.12f, cy + s * 0.5f, s * 0.46f, 0.0f, col, a);
      break;
    case 2:  // carreau
      trapezoid(c, cx, cy - s * 0.5f, cy, 0.0f, s * 0.36f, col, a);
      trapezoid(c, cx, cy, cy + s * 0.5f, s * 0.36f, 0.0f, col, a);
      break;
    default:  // trèfle
      c.fillCircle(cx, cy - s * 0.24f, s * 0.22f, col, a);
      c.fillCircle(cx - s * 0.24f, cy + s * 0.06f, s * 0.22f, col, a);
      c.fillCircle(cx + s * 0.24f, cy + s * 0.06f, s * 0.22f, col, a);
      trapezoid(c, cx, cy, cy + s * 0.5f, s * 0.05f, s * 0.2f, col, a);
      break;
  }
}

class SolitaireGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  bool playing() const override { return m_state == State::Playing; }
  // Les cartes tenues restent en main pendant la pause.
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
        if (r.action == kActPlay) deal();
        else if (r.action == kActResume) m_state = State::Playing;
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing:
        m_elapsed += dt;
        play(in, dt);
        break;
      case State::Paused:
        // Retour : menu (« Continuer la partie » y reprend la donne).
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Won:
        if (m_stateMs > 600.0f && in.confirm()) deal();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    float x, y;
    cursorPoint(x, y);
    m_curX.target = x;
    m_curY.target = y;
    m_curX.step(dt * 0.001f);
    m_curY.step(dt * 0.001f);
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
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, toColor(0x166534));
    c.fillRect(0, 0, kScreenWidth, 66, toColor(0x15803D), 120);
    // Rangée du haut : talon, défausse, fondations.
    const Pile& stock = m_piles[0];
    if (stock.n) {
      drawBack(c, colX(0), kTopY);
    } else {
      drawSlot(c, colX(0), kTopY);
      c.strokeCircle(colX(0) + kW / 2.0f, kTopY + kH / 2.0f, 9, 2.0f, 0xFFFF, 120);
    }
    const Pile& waste = m_piles[1];
    int shown = m_data->solitaireDraw ? min(3, (int)waste.n) : min(1, (int)waste.n);
    if (!waste.n) drawSlot(c, colX(1), kTopY);
    for (int k = 0; k < shown; k++) {
      int idx = waste.n - shown + k;
      if (isHeld(1, idx)) continue;
      drawFace(c, colX(1) + k * 11, kTopY, waste.c[idx]);
    }
    for (int f = 0; f < 4; f++) {
      const Pile& fp = m_piles[2 + f];
      int x = colX(3 + f);
      if (fp.n == 0 || (fp.n == 1 && isHeld(2 + f, 0))) {
        drawSlot(c, x, kTopY);
        drawSuit(c, f, x + kW / 2.0f, kTopY + kH / 2.0f, 16, 60);
      } else {
        int top = isHeld(2 + f, fp.n - 1) ? fp.n - 2 : fp.n - 1;
        drawFace(c, x, kTopY, fp.c[top]);
      }
    }
    // Tableau.
    for (int t = 0; t < 7; t++) {
      const Pile& tp = m_piles[6 + t];
      int x = colX(t);
      if (!tp.n) drawSlot(c, x, kTabY);
      for (int k = 0; k < tp.n; k++) {
        if (isHeld(6 + t, k)) break;
        int y = cardY(t, k);
        if (tp.c[k] & kUp) {
          drawFace(c, x, y, tp.c[k]);
        } else {
          drawBack(c, x, y);
        }
      }
    }
    // Cartes tenues : soulevées au-dessus de la pile visée.
    if (m_held >= 0) {
      const Pile& src = m_piles[m_held];
      float x = m_curX.value, y = m_curY.value - 10;
      for (int k = m_heldFrom; k < src.n; k++) {
        float yy = y + (k - m_heldFrom) * 13.0f;
        c.fillRoundRect(x + 3, yy + 4, kW, kH, 4, 0x0000, 70);
        drawFace(c, (int)x, (int)yy, src.c[k]);
      }
    } else if (m_state == State::Playing) {
      float pulse = 0.65f + 0.35f * fsin(m_time * 0.008f);
      c.strokeRoundRect(m_curX.value - 2, m_curY.value - 2, kW + 4, kH + 4, 5, 2.0f, toColor(0xFDE047), alpha(pulse));
    }
    // Infos.
    char s[32];
    char* q = s;
    mgAppendInt(q, m_moves);
    mgAppend(q, " coups · ");
    int sec = (int)(m_elapsed / 1000.0f);
    mgAppendInt(q, sec / 60);
    *q++ = ':';
    *q++ = (char)('0' + (sec % 60) / 10);
    *q++ = (char)('0' + sec % 10);
    *q = 0;
    c.drawTextRight(s, 314, kTopY + kH + 2, 1, 0xFFFF, 200);
    if (m_state == State::Paused) drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    if (m_state == State::Won) {
      char line[32];
      q = line;
      mgAppend(q, "En ");
      mgAppendInt(q, m_moves);
      mgAppend(q, " coups");
      *q = 0;
      drawCard(c, p, saturate(m_stateMs / 260.0f), "Gagné !", line, "OK : rejouer  Retour : menu");
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Won };
  static constexpr int kW = 40, kH = 54, kTopY = 4, kTabY = 70;

  struct Pile {
    uint8_t n;
    uint8_t c[24];
  };

  static int colX(int col) { return 6 + col * 44; }

  void buildMenu() {
    int n = 0;
    if (m_inGame) m_items[n++] = SettingItem::button("Continuer la partie", kActResume);
    m_items[n++] = SettingItem::button("Nouvelle donne", kActPlay);
    m_items[n++] = SettingItem::choice("Tirage", &m_data->solitaireDraw, kDraws, 2);
    char* q = m_statsText;
    mgAppendInt(q, m_data->solitaireWon);
    mgAppend(q, " gagnées sur ");
    mgAppendInt(q, m_data->solitairePlayed);
    if (m_data->solitaireBestMoves) {
      mgAppend(q, " · mieux : ");
      mgAppendInt(q, m_data->solitaireBestMoves);
    }
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void toMenu() {
    m_held = -1;
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void deal() {
    uint8_t deck[52];
    for (int i = 0; i < 52; i++) deck[i] = (uint8_t)((i / 13) << 4 | (i % 13 + 1));
    for (int k = 51; k > 0; k--) {
      int j = (int)(mgRandom() % (uint32_t)(k + 1));
      uint8_t t = deck[k];
      deck[k] = deck[j];
      deck[j] = t;
    }
    for (int i = 0; i < 13; i++) m_piles[i].n = 0;
    int d = 0;
    for (int t = 0; t < 7; t++) {
      for (int k = 0; k <= t; k++) {
        uint8_t card = deck[d++];
        if (k == t) card |= kUp;
        push(6 + t, card);
      }
    }
    while (d < 52) push(0, deck[d++]);
    m_pile = 0;
    m_depth = 0;
    m_held = -1;
    m_moves = 0;
    m_elapsed = 0;
    m_autoMs = 0;
    m_inGame = true;
    m_data->solitairePlayed++;
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void push(int pile, uint8_t card) {
    Pile& p = m_piles[pile];
    if (p.n < 24) p.c[p.n++] = card;
  }

  bool isHeld(int pile, int idx) const { return m_held == pile && idx >= m_heldFrom; }

  int cardY(int t, int k) const {
    const Pile& p = m_piles[6 + t];
    int down = 0;
    while (down < p.n && !(p.c[down] & kUp)) down++;
    int up = p.n - down;
    int dy = 13;
    int room = 236 - kTabY - kH - down * 5;
    if (up > 1 && (up - 1) * dy > room) dy = max(6, room / (up - 1));
    if (k < down) return kTabY + k * 5;
    return kTabY + down * 5 + (k - down) * dy;
  }

  void cursorPoint(float& x, float& y) const {
    if (m_pile < 6) {
      static const int kCols[6] = {0, 1, 3, 4, 5, 6};
      x = (float)colX(kCols[m_pile]);
      y = kTopY;
      if (m_pile == 1 && m_piles[1].n && m_data->solitaireDraw) x += (min(3, (int)m_piles[1].n) - 1) * 11;
      return;
    }
    int t = m_pile - 6;
    x = (float)colX(t);
    const Pile& p = m_piles[m_pile];
    if (m_held >= 0) {
      y = (float)(p.n ? cardY(t, p.n - 1) + 13 : kTabY);
      return;
    }
    int k = p.n ? clamp(m_depth, 0, p.n - 1) : 0;
    y = (float)(p.n ? cardY(t, k) : kTabY);
  }

  int firstUp(int pile) const {
    const Pile& p = m_piles[pile];
    int k = 0;
    while (k < p.n && !(p.c[k] & kUp)) k++;
    return k;
  }

  bool canPlace(int pile, uint8_t card, int count) const {
    const Pile& p = m_piles[pile];
    if (pile >= 2 && pile <= 5) {
      if (count != 1) return false;
      if (suitOf(card) != pile - 2) return false;
      return p.n == 0 ? rankOf(card) == 1 : rankOf(p.c[p.n - 1]) == rankOf(card) - 1;
    }
    if (pile >= 6) {
      if (p.n == 0) return rankOf(card) == 13;
      uint8_t top = p.c[p.n - 1];
      return (top & kUp) && isRed(top) != isRed(card) && rankOf(top) == rankOf(card) + 1;
    }
    return false;
  }

  void move(int from, int fromIdx, int to) {
    Pile& src = m_piles[from];
    for (int k = fromIdx; k < src.n; k++) push(to, src.c[k]);
    src.n = (uint8_t)fromIdx;
    // Carte découverte en haut d'une colonne.
    if (from >= 6 && src.n && !(src.c[src.n - 1] & kUp)) src.c[src.n - 1] |= kUp;
    m_moves++;
    checkWin();
  }

  bool toFoundation(int pile) {
    Pile& p = m_piles[pile];
    if (!p.n || !(p.c[p.n - 1] & kUp)) return false;
    uint8_t card = p.c[p.n - 1];
    int f = 2 + suitOf(card);
    if (pile == f || !canPlace(f, card, 1)) return false;
    move(pile, p.n - 1, f);
    return true;
  }

  void drawFromStock() {
    Pile& stock = m_piles[0];
    Pile& waste = m_piles[1];
    if (!stock.n) {
      // Talon vide : la défausse y retourne.
      while (waste.n) push(0, (uint8_t)(waste.c[--waste.n] & ~kUp));
      m_moves++;
      return;
    }
    int n = m_data->solitaireDraw ? 3 : 1;
    for (int k = 0; k < n && stock.n; k++) push(1, (uint8_t)(stock.c[--stock.n] | kUp));
    m_moves++;
  }

  void checkWin() {
    for (int f = 2; f <= 5; f++) {
      if (m_piles[f].n < 13) return;
    }
    m_state = State::Won;
    m_stateMs = 0;
    m_inGame = false;
    m_data->solitaireWon++;
    if (m_data->solitaireBestMoves == 0 || m_moves < m_data->solitaireBestMoves) m_data->solitaireBestMoves = m_moves;
  }

  bool allRevealed() const {
    if (m_piles[0].n || m_piles[1].n) return false;
    for (int t = 6; t < 13; t++) {
      if (firstUp(t) != 0) return false;
    }
    return true;
  }

  void play(const Input& in, float dt) {
    // Fin automatique : tout est découvert, les cartes montent seules.
    if (m_held < 0 && allRevealed()) {
      m_autoMs += dt;
      if (m_autoMs > 90.0f) {
        m_autoMs = 0;
        for (int pile = 6; pile < 13; pile++) {
          if (toFoundation(pile)) break;
        }
      }
      if (in.pressed(Key::Back)) pause();
      return;
    }
    if (in.pressed(Key::Back)) {
      pause();
      return;
    }
    // Déplacements du curseur.
    static const int kTopCols[6] = {0, 1, 3, 4, 5, 6};
    if (in.pressed(Key::Left) || in.pressed(Key::Right)) {
      int dir = in.pressed(Key::Left) ? -1 : 1;
      if (m_pile < 6) {
        m_pile = (m_pile + dir + 6) % 6;
      } else {
        m_pile = 6 + (m_pile - 6 + dir + 7) % 7;
        m_depth = m_piles[m_pile].n - 1;
      }
    }
    if (in.pressed(Key::Up)) {
      if (m_pile >= 6 && m_held < 0 && m_depth > firstUp(m_pile) && m_depth > 0) {
        m_depth--;
      } else if (m_pile >= 6) {
        int col = m_pile - 6, best = 0;
        for (int k = 0; k < 6; k++) {
          if (mgAbs(kTopCols[k] - col) < mgAbs(kTopCols[best] - col)) best = k;
        }
        m_pile = best;
      }
    }
    if (in.pressed(Key::Down)) {
      if (m_pile < 6) {
        m_pile = 6 + kTopCols[m_pile];
        m_depth = m_piles[m_pile].n - 1;
      } else if (m_depth < m_piles[m_pile].n - 1) {
        m_depth++;
      }
    }
    if (m_pile >= 6 && m_held < 0) m_depth = clamp(m_depth, 0, max(0, m_piles[m_pile].n - 1));

    if (in.pressed(Key::Exe) && m_held < 0) {
      toFoundation(m_pile);
      if (m_pile >= 6) m_depth = m_piles[m_pile].n - 1;
      return;
    }
    if (!in.pressed(Key::OK)) return;
    if (m_held >= 0) {
      const Pile& src = m_piles[m_held];
      int count = src.n - m_heldFrom;
      if (m_pile != m_held && canPlace(m_pile, src.c[m_heldFrom], count)) move(m_held, m_heldFrom, m_pile);
      m_held = -1;
      if (m_pile >= 6) m_depth = m_piles[m_pile].n - 1;
      return;
    }
    if (m_pile == 0) {
      drawFromStock();
      return;
    }
    const Pile& p = m_piles[m_pile];
    if (!p.n) return;
    if (m_pile >= 6) {
      int k = clamp(m_depth, firstUp(m_pile), p.n - 1);
      m_held = m_pile;
      m_heldFrom = k;
    } else {
      m_held = m_pile;
      m_heldFrom = p.n - 1;
    }
  }

  static void drawSlot(Canvas& c, int x, int y) {
    c.strokeRoundRect((float)x, (float)y, kW, kH, 4, 1.5f, 0xFFFF, 70);
  }

  static void drawBack(Canvas& c, int x, int y) {
    c.fillRoundRect((float)x, (float)y, kW, kH, 4, 0xFFFF);
    c.fillRoundRect(x + 2.5f, y + 2.5f, kW - 5, kH - 5, 3, toColor(0x1D4ED8));
    c.strokeRoundRect(x + 6.0f, y + 6.0f, kW - 12, kH - 12, 3, 1.0f, toColor(0x93C5FD), 120);
    c.fillCircle(x + kW / 2.0f, y + kH / 2.0f, 6, toColor(0x93C5FD), 150);
  }

  static void drawFace(Canvas& c, int x, int y, uint8_t card) {
    if (!c.intersects(x, y, kW, kH)) return;
    c.fillRoundRect((float)x, (float)y, kW, kH, 4, 0xFFFF);
    c.strokeRoundRect((float)x, (float)y, kW, kH, 4, 1.0f, toColor(0x9CA3AF));
    Color col = isRed(card) ? kRed : kBlack;
    c.drawText(kRanks[rankOf(card)], x + 3, y + 3, 1, col);
    drawSuit(c, suitOf(card), x + kW - 8.0f, y + 7.0f, 9, 255);
    drawSuit(c, suitOf(card), x + kW / 2.0f, y + kH / 2.0f + 6, 20, 255);
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_elapsed = 0, m_autoMs = 0;
  SettingItem m_items[5];
  SettingsList m_menu;
  char m_statsText[48] = {};
  Pile m_piles[13];  // 0 talon, 1 défausse, 2-5 fondations, 6-12 tableau
  int m_pile = 0, m_depth = 0;
  int m_held = -1, m_heldFrom = 0;
  int m_moves = 0;
  bool m_inGame = false;
  Spring m_curX, m_curY;
};

}  // namespace

void iconSolitaire(Canvas& c, float cx, float cy, float s, uint8_t a) {
  float w = s * 0.42f, h = s * 0.58f;
  c.fillRoundRect(cx - w * 0.9f, cy - h / 2 + 2, w, h, 3, 0xFFFF, (uint8_t)(a * 0.7f));
  c.fillRoundRect(cx - w * 0.3f, cy - h / 2, w, h, 3, 0xFFFF, a);
  drawSuit(c, 1, cx - w * 0.3f + w / 2, cy + 2, s * 0.26f, a);
}

App* createSolitaire(void* m) {
  static_assert(sizeof(SolitaireGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) SolitaireGame();
}

}  // namespace lw
