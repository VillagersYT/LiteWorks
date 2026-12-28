// Reversi : plateau 8x8, contre l'ordi (3 niveaux, recherche alpha-bêta
// répartie sur plusieurs images : un coup racine par image) ou à deux.
// Coups possibles affichés, passe automatique, pions qui se retournent.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kModes[] = {"Contre l'ordi", "Deux joueurs"};
const char* const kLevels[] = {"Facile", "Moyen", "Difficile"};
const char* const kFirst[] = {"Vous (noirs)", "L'ordi (noirs)"};
constexpr Color kDark = toColor(0x111827);
constexpr Color kLight = toColor(0xF8FAFC);
constexpr Color kFelt = toColor(0x065F46);
constexpr Color kFeltLine = toColor(0x022C22);
enum { kActPlay = 1 };

// Plateau en bits : case n = y * 8 + x.
constexpr uint64_t kNotA = 0xFEFEFEFEFEFEFEFEull;  // sans la colonne x = 0
constexpr uint64_t kNotH = 0x7F7F7F7F7F7F7F7Full;  // sans la colonne x = 7

inline uint64_t shiftDir(uint64_t b, int d) {
  switch (d) {
    case 0: return (b << 1) & kNotA;
    case 1: return (b >> 1) & kNotH;
    case 2: return b << 8;
    case 3: return b >> 8;
    case 4: return (b << 9) & kNotA;
    case 5: return (b << 7) & kNotH;
    case 6: return (b >> 7) & kNotA;
    default: return (b >> 9) & kNotH;
  }
}

uint64_t legalMoves(uint64_t me, uint64_t op) {
  uint64_t empty = ~(me | op), out = 0;
  for (int d = 0; d < 8; d++) {
    uint64_t t = shiftDir(me, d) & op;
    for (int k = 0; k < 5; k++) t |= shiftDir(t, d) & op;
    out |= shiftDir(t, d) & empty;
  }
  return out;
}

uint64_t flipsFor(uint64_t me, uint64_t op, uint64_t move) {
  uint64_t out = 0;
  for (int d = 0; d < 8; d++) {
    uint64_t f = 0, x = shiftDir(move, d);
    while (x & op) {
      f |= x;
      x = shiftDir(x, d);
    }
    if (x & me) out |= f;
  }
  return out;
}

inline int popcount(uint64_t b) { return __builtin_popcountll(b); }
inline int lowBit(uint64_t b) { return __builtin_ctzll(b); }

// Valeur des cases (coins précieux, cases voisines des coins risquées).
const int8_t kWeights[64] = {
    100, -20, 10, 5, 5, 10, -20, 100, -20, -40, -2, -2, -2, -2, -40, -20, 10, -2, 1, 1, 1, 1, -2, 10,
    5,   -2,  1,  0, 0, 1,  -2,  5,   5,   -2,  1,  0,  0,  1,  -2,  5,   10, -2, 1, 1, 1, 1, -2, 10,
    -20, -40, -2, -2, -2, -2, -40, -20, 100, -20, 10, 5, 5, 10, -20, 100};

int evaluate(uint64_t me, uint64_t op) {
  if (!(me | op)) return 0;
  int s = 0;
  for (uint64_t b = me; b; b &= b - 1) s += kWeights[lowBit(b)];
  for (uint64_t b = op; b; b &= b - 1) s -= kWeights[lowBit(b)];
  int mob = popcount(legalMoves(me, op)) - popcount(legalMoves(op, me));
  return s + mob * 8;
}

int negamax(uint64_t me, uint64_t op, int depth, int alpha, int beta, bool passed) {
  uint64_t moves = legalMoves(me, op);
  if (!moves) {
    if (passed || !legalMoves(op, me)) {
      int diff = popcount(me) - popcount(op);
      return diff > 0 ? 10000 + diff : (diff < 0 ? -10000 + diff : 0);
    }
    return -negamax(op, me, depth, -beta, -alpha, true);
  }
  if (depth <= 0) return evaluate(me, op);
  int best = -30000;
  // Coins d'abord : meilleures coupes.
  uint64_t order[2] = {moves & 0x8100000000000081ull, moves & ~0x8100000000000081ull};
  for (int pass = 0; pass < 2; pass++) {
    for (uint64_t b = order[pass]; b; b &= b - 1) {
      uint64_t m = b & (~b + 1);
      uint64_t f = flipsFor(me, op, m);
      int s = -negamax(op & ~f, me | f | m, depth - 1, -beta, -alpha, false);
      if (s > best) best = s;
      if (s > alpha) alpha = s;
      if (alpha >= beta) return best;
    }
  }
  return best;
}

class ReversiGame final : public MiniGame {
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
    if (m_state != State::Paused) {
      m_time += dt;
      m_animMs += dt;
      if (m_passMs > 0) m_passMs -= dt;
    }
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
        if (botTurn()) {
          botStep(dt);
        } else {
          int x = m_cursor % 8, y = m_cursor / 8;
          if (in.pressed(Key::Left)) x = (x + 7) % 8;
          if (in.pressed(Key::Right)) x = (x + 1) % 8;
          if (in.pressed(Key::Up)) y = (y + 7) % 8;
          if (in.pressed(Key::Down)) y = (y + 1) % 8;
          m_cursor = y * 8 + x;
          if (in.confirm()) {
            if ((m_moves >> m_cursor) & 1) {
              play(m_cursor);
            } else {
              m_shakeMs = 260;
            }
          }
        }
        break;
      case State::Paused:
        if (in.confirm()) {
          m_state = State::Playing;
        } else if (in.pressed(Key::Back)) {
          toMenu();
        }
        break;
      case State::Over:
        if (m_stateMs > 600.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    if (m_shakeMs > 0 && m_state != State::Paused) m_shakeMs -= dt;
    m_curX.target = (float)(m_cursor % 8);
    m_curY.target = (float)(m_cursor / 8);
    m_curX.step(dt * 0.001f);
    m_curY.step(dt * 0.001f);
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
      int b = popcount(m_disc[0]), w = popcount(m_disc[1]);
      const char* title;
      if (b == w) {
        title = "Égalité";
      } else if (m_mode == 0) {
        title = (b > w) == (m_human == 0) ? "Gagné !" : "Perdu...";
      } else {
        title = b > w ? "Les noirs gagnent" : "Les blancs gagnent";
      }
      char line[32];
      char* q = line;
      mgAppend(q, "Noirs ");
      mgAppendInt(q, b);
      mgAppend(q, " - ");
      mgAppendInt(q, w);
      mgAppend(q, " Blancs");
      *q = 0;
      drawCard(c, p, saturate((m_stateMs - 500.0f) / 250.0f), title, line, "OK : rejouer  Retour : menu", 116, 120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kCell = 27, kX = 8, kY = 12;

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Mode", &m_data2->reversiMode, kModes, 2);
    if (m_data2->reversiMode == 0) {
      m_items[n++] = SettingItem::choice("Niveau", &m_data2->reversiLevel, kLevels, 3);
      m_items[n++] = SettingItem::choice("Commence", &m_data2->reversiFirst, kFirst, 2);
    }
    m_items[n++] = SettingItem::toggle("Coups possibles", &m_data2->reversiHints);
    char* q = m_statsText;
    mgAppend(q, "Contre l'ordi : ");
    mgAppendInt(q, m_data2->reversi.wins);
    mgAppend(q, " V · ");
    mgAppendInt(q, m_data2->reversi.draws);
    mgAppend(q, " N · ");
    mgAppendInt(q, m_data2->reversi.losses);
    mgAppend(q, " D");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  bool botTurn() const { return m_mode == 0 && m_turn != m_human; }

  void newGame() {
    m_mode = clamp(m_data2->reversiMode, 0, 1);
    m_level = clamp(m_data2->reversiLevel, 0, 2);
    m_human = m_mode == 0 ? clamp(m_data2->reversiFirst, 0, 1) : 0;
    // Position de départ : d4 et e5 blancs, d5 et e4 noirs.
    m_disc[1] = (1ull << 27) | (1ull << 36);
    m_disc[0] = (1ull << 28) | (1ull << 35);
    m_turn = 0;
    m_cursor = m_human == 0 ? 19 : 44;
    m_curX.snap((float)(m_cursor % 8));
    m_curY.snap((float)(m_cursor / 8));
    m_last = -1;
    m_flipped = 0;
    m_placed = -1;
    m_animMs = 1000;
    m_passMs = 0;
    m_thinking = false;
    m_state = State::Playing;
    m_stateMs = 0;
    m_moves = legalMoves(m_disc[0], m_disc[1]);
  }

  void play(int sq) {
    uint64_t m = 1ull << sq;
    uint64_t& me = m_disc[m_turn];
    uint64_t& op = m_disc[1 - m_turn];
    uint64_t f = flipsFor(me, op, m);
    me |= f | m;
    op &= ~f;
    m_flipped = f;
    m_placed = sq;
    m_last = sq;
    m_animMs = 0;
    m_turn = 1 - m_turn;
    m_moves = legalMoves(m_disc[m_turn], m_disc[1 - m_turn]);
    if (!m_moves) {
      if (!legalMoves(m_disc[1 - m_turn], m_disc[m_turn])) {
        gameOver();
        return;
      }
      // Passe : l'autre joueur rejoue.
      m_passWho = m_turn;
      m_passMs = 1500;
      m_turn = 1 - m_turn;
      m_moves = legalMoves(m_disc[m_turn], m_disc[1 - m_turn]);
    }
    if (!botTurn() && !((m_moves >> m_cursor) & 1)) {
      // Curseur sur le coup possible le plus proche.
      int best = -1, bestD = 99;
      for (uint64_t b = m_moves; b; b &= b - 1) {
        int s = lowBit(b);
        int d = mgAbs(s % 8 - m_cursor % 8) + mgAbs(s / 8 - m_cursor / 8);
        if (d < bestD) {
          bestD = d;
          best = s;
        }
      }
      if (best >= 0) m_cursor = best;
    }
  }

  void gameOver() {
    int b = popcount(m_disc[0]), w = popcount(m_disc[1]);
    if (m_mode == 0) {
      int mine = m_human == 0 ? b : w, theirs = m_human == 0 ? w : b;
      if (mine > theirs) {
        m_data2->reversi.wins++;
      } else if (mine < theirs) {
        m_data2->reversi.losses++;
      } else {
        m_data2->reversi.draws++;
      }
    }
    m_state = State::Over;
    m_stateMs = 0;
  }

  // Ordi : un coup racine évalué par image (fenêtre resserrée par le
  // meilleur score déjà trouvé), puis le coup joué après un court délai.
  void botStep(float dt) {
    if (!m_thinking) {
      m_thinking = true;
      m_botMs = 0;
      m_rootMoves = m_moves;
      m_bestScore = -32000;
      m_bestMove = lowBit(m_moves);
      m_bestCount = 0;
    }
    m_botMs += dt;
    if (m_rootMoves) {
      int sq = lowBit(m_rootMoves);
      m_rootMoves &= m_rootMoves - 1;
      uint64_t me = m_disc[m_turn], op = m_disc[1 - m_turn];
      uint64_t mv = 1ull << sq;
      uint64_t f = flipsFor(me, op, mv);
      int empties = 64 - popcount(me | op);
      static const int kDepth[3] = {1, 3, 5};
      int depth = kDepth[m_level];
      if (m_level == 2 && empties <= 9) depth = empties;  // fin de partie exacte
      int s;
      if (m_level == 0) {
        s = -negamax(op & ~f, me | f | mv, depth - 1, -30000, 30000, false) + (int)(mgRandom() % 60);
      } else {
        s = -negamax(op & ~f, me | f | mv, depth - 1, -30000, -(m_bestScore - 1), false);
      }
      if (s > m_bestScore) {
        m_bestScore = s;
        m_bestMove = sq;
        m_bestCount = 1;
      } else if (s == m_bestScore && m_level == 1) {
        // Égalités : au hasard (niveau moyen seulement, pour varier).
        m_bestCount++;
        if (mgRandom() % (uint32_t)m_bestCount == 0) m_bestMove = sq;
      }
      return;
    }
    if (m_botMs < 500.0f || m_animMs < 350.0f) return;
    m_thinking = false;
    play(m_bestMove);
  }

  // --- Dessin -----------------------------------------------------------------

  void drawDisc(Canvas& c, float cx, float cy, float r, int who, float flip, uint8_t a = 255) const {
    // flip : 0..1, demi-tour (largeur en cosinus), la couleur change à mi-course.
    float k = fcos(flip * kPi);
    int shown = k < 0 ? who : 1 - who;
    if (flip >= 1.0f) shown = who;
    float w = r * absf(k);
    if (flip >= 1.0f) w = r;
    if (w < 0.6f) w = 0.6f;
    c.fillRoundRect(cx - w, cy - r + 1.5f, 2 * w, 2 * r, w, 0x0000, (uint8_t)(a * 0.35f));
    Color col = shown == 0 ? kDark : kLight;
    c.fillRoundRect(cx - w, cy - r, 2 * w, 2 * r, w, col, a);
    if (w > 3) {
      c.fillRoundRect(cx - w * 0.55f, cy - r * 0.7f, w * 0.9f, r * 0.55f, r * 0.27f, shown == 0 ? toColor(0x4B5563) : 0xFFFF,
                      (uint8_t)(a * 0.55f));
    }
  }

  void drawBoard(Canvas& c, const Palette& p) const {
    const float size = kCell * 8;
    drawGlass(c, p, kX - 4, kY - 4, size + 8, size + 8, 10);
    c.fillRoundRect(kX, kY, size, size, 6, kFelt);
    for (int k = 1; k < 8; k++) {
      c.fillRect(kX + k * kCell, kY + 2, 1, (int)size - 4, kFeltLine);
      c.fillRect(kX + 2, kY + k * kCell, (int)size - 4, 1, kFeltLine);
    }
    for (int k = 0; k < 4; k++) {
      float hx = kX + (k & 1 ? 6 : 2) * kCell, hy = kY + (k & 2 ? 6 : 2) * kCell;
      c.fillCircle(hx, hy, 2.2f, kFeltLine);
    }
    bool human = m_state == State::Playing && !botTurn();
    for (int y = 0; y < 8; y++) {
      int py = kY + y * kCell;
      if (!c.intersects(kX, py, (int)size, kCell)) continue;
      for (int x = 0; x < 8; x++) {
        int sq = y * 8 + x;
        float cx = kX + x * kCell + kCell * 0.5f, cy = py + kCell * 0.5f;
        int who = (m_disc[0] >> sq) & 1 ? 0 : ((m_disc[1] >> sq) & 1 ? 1 : -1);
        if (who < 0) {
          if (human && m_data2->reversiHints && ((m_moves >> sq) & 1)) {
            c.fillCircle(cx, cy, 3.2f, m_turn == 0 ? kDark : kLight, 150);
          }
          continue;
        }
        float r = kCell * 0.4f;
        if (sq == m_placed) {
          float t = saturate(m_animMs / 220.0f);
          drawDisc(c, cx, cy, r * easeOutBack(t), who, 1.0f, alpha(t * 3));
        } else if ((m_flipped >> sq) & 1) {
          int d = max(mgAbs(x - m_placed % 8), mgAbs(y - m_placed / 8));
          float t = saturate((m_animMs - 80.0f - d * 70.0f) / 260.0f);
          drawDisc(c, cx, cy, r, who, t);
        } else {
          drawDisc(c, cx, cy, r, who, 1.0f);
        }
        if (sq == m_last && m_animMs > 400.0f) c.fillCircle(cx, cy, 2.0f, toColor(0xF43F5E));
      }
    }
    if (human) {
      float shake = m_shakeMs > 0 ? fsin(m_shakeMs * 0.09f) * 3.0f * (m_shakeMs / 260.0f) : 0;
      float x = kX + m_curX.value * kCell + shake, y = kY + m_curY.value * kCell;
      bool ok = (m_moves >> m_cursor) & 1;
      c.strokeRoundRect(x + 1.5f, y + 1.5f, kCell - 3, kCell - 3, 6, 2.0f, ok ? toColor(0xFACC15) : p.textDim,
                        alpha(0.7f + 0.3f * fsin(m_time * 0.007f)));
    }
  }

  void drawSide(Canvas& c, const Palette& p) const {
    const float x = 234, w = 80;
    for (int k = 0; k < 2; k++) {
      float y = 12 + k * 78;
      drawGlass(c, p, x, y, w, 70, 12);
      bool active = m_state == State::Playing && m_turn == k;
      if (active) c.strokeRoundRect(x, y, w, 70, 12, 2.0f, p.accent, alpha(0.6f + 0.4f * fsin(m_time * 0.006f)));
      drawDisc(c, x + 20, y + 22, 10, k, 1.0f);
      char s[8];
      char* q = s;
      mgAppendInt(q, popcount(m_disc[k]));
      *q = 0;
      c.drawTextRight(s, (int)(x + w - 10), (int)y + 14, 2, p.text);
      const char* name;
      if (m_mode == 0) {
        name = k == m_human ? "Vous" : "Ordi";
      } else {
        name = k == 0 ? "Noirs" : "Blancs";
      }
      c.drawTextCentered(name, (int)(x + w / 2), (int)y + 44, 1, active ? p.text : p.textDim);
      if (active && botTurn()) {
        for (int d = 0; d < 3; d++) {
          float ph = fsin(m_time * 0.008f - d * 0.9f);
          c.fillCircle(x + w / 2 - 8 + d * 8, y + 60, 2.0f, p.accent, alpha(0.4f + 0.5f * ph));
        }
      }
    }
    if (m_passMs > 0 && m_state == State::Playing) {
      float o = saturate(m_passMs / 300.0f);
      drawGlass(c, p, x, 172, w, 40, 12, o);
      c.drawTextCentered(m_passWho == 0 ? "Noirs :" : "Blancs :", (int)(x + w / 2), 180, 1, p.text, alpha(o));
      c.drawTextCentered("passe", (int)(x + w / 2), 194, 1, p.accent, alpha(o));
    } else {
      c.drawTextCentered("OK : jouer", (int)(x + w / 2), 214, 1, p.textDim);
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_botMs = 0, m_animMs = 0, m_passMs = 0, m_shakeMs = 0;
  SettingItem m_items[6];
  SettingsList m_menu;
  char m_statsText[48] = {};
  int m_mode = 0, m_level = 1, m_human = 0;
  uint64_t m_disc[2] = {0, 0};  // 0 noirs, 1 blancs
  uint64_t m_moves = 0, m_flipped = 0;
  int m_turn = 0, m_cursor = 19, m_last = -1, m_placed = -1, m_passWho = 0;
  bool m_thinking = false;
  uint64_t m_rootMoves = 0;
  int m_bestScore = 0, m_bestMove = 0, m_bestCount = 0;
  Spring m_curX, m_curY;
};

}  // namespace

void iconReversi(Canvas& c, float cx, float cy, float s, uint8_t a) {
  float r = s * 0.17f, g = s * 0.2f;
  c.strokeRoundRect(cx - s * 0.42f, cy - s * 0.42f, s * 0.84f, s * 0.84f, s * 0.1f, s * 0.03f, 0xFFFF, a);
  c.fillCircle(cx - g, cy - g, r, kDark, a);
  c.fillCircle(cx + g, cy + g, r, kDark, a);
  c.fillCircle(cx + g, cy - g, r, kLight, a);
  c.fillCircle(cx - g, cy + g, r, kLight, a);
}

App* createReversi(void* m) {
  static_assert(sizeof(ReversiGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) ReversiGame();
}

}  // namespace lw
