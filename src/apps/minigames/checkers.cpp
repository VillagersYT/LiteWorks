// Dames : règles internationales (prise obligatoire, prises multiples, prise
// en arrière des pions, dames volantes, prise majoritaire au choix), plateau
// 10x10 ou 8x8, contre l'ordi (3 niveaux, recherche répartie sur plusieurs
// images) ou à deux. Sauts animés case par case.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kModes[] = {"Contre l'ordi", "Deux joueurs"};
const char* const kLevels[] = {"Facile", "Moyen", "Difficile"};
const char* const kSizes[] = {"10 x 10", "8 x 8"};
enum { kActPlay = 1 };
constexpr int kMaxN = 10;
constexpr int kMaxCaps = 12;

struct Move {
  uint8_t from, to, ncap, npath;
  uint8_t caps[kMaxCaps];
  uint8_t path[kMaxCaps];
};

inline int ownerOf(int v) { return v == 0 ? 0 : (v <= 2 ? 1 : 2); }
inline bool kingOf(int v) { return v == 2 || v == 4; }

class CheckersGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  // Compte aussi pendant que l'ordi réfléchit (sa recherche est suspendue en pause).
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
        if (r.action == kActPlay) newGame();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing:
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        if (m_animMove >= 0) {
          animate(dt);
        } else if (m_mode == 0 && m_turn == 2) {
          botStep(dt);
        } else {
          humanInput(in);
        }
        break;
      case State::Paused:
        if (in.confirm()) {
          m_state = State::Playing;
        } else if (in.pressed(Key::Back)) {
          m_selected = -1;
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        break;
      case State::Over:
        if (m_stateMs > 500.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        break;
    }
    m_curX.target = (float)(m_cursor % m_n);
    m_curY.target = (float)(m_cursor / m_n);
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
    int cell = cellSize(), bx = boardX(), by = boardY();
    c.fillRoundRect(bx - 4, by - 4, cell * m_n + 8, cell * m_n + 8, 6, toColor(0x431407));
    const Move* anim = m_animMove >= 0 ? &m_shown : nullptr;
    for (int y = 0; y < m_n; y++) {
      int py = by + y * cell;
      if (!c.intersects(bx, py, cell * m_n, cell)) continue;
      for (int x = 0; x < m_n; x++) {
        int sq = y * m_n + x, px = bx + x * cell;
        bool dark = (x + y) & 1;
        c.fillRect(px, py, cell, cell, dark ? toColor(0xB45309) : toColor(0xFDE7C2));
        if (!dark) continue;
        if (m_lastFrom == sq || m_lastTo == sq) c.fillRect(px, py, cell, cell, toColor(0xFACC15), 70);
        if (sq == m_selected) c.fillRect(px, py, cell, cell, p.accent, 140);
      }
    }
    // Pièces (la pièce en mouvement est dessinée à part).
    for (int sq = 0; sq < m_n * m_n; sq++) {
      int v = m_board[sq];
      if (!v) continue;
      if (anim && sq == anim->from) continue;
      float alphaK = 1.0f;
      if (anim) {
        for (int k = 0; k < anim->ncap; k++) {
          if (anim->caps[k] == sq && m_animStep > k) alphaK = 0.35f;
        }
      }
      drawPiece(c, bx + (sq % m_n + 0.5f) * cell, by + (sq / m_n + 0.5f) * cell, v, alpha(alphaK), cell);
    }
    if (anim) {
      int a = m_animStep == 0 ? anim->from : anim->path[m_animStep - 1];
      int b = anim->path[min(m_animStep, anim->npath - 1)];
      float t = easeInOutCubic(saturate(m_animMs / kHopMs));
      float x = lerp((float)(a % m_n), (float)(b % m_n), t), y = lerp((float)(a / m_n), (float)(b / m_n), t);
      float lift = anim->ncap ? fsin(t * kPi) * 4.0f : 0.0f;
      drawPiece(c, bx + (x + 0.5f) * cell, by + (y + 0.5f) * cell - lift, m_board[anim->from], 255, cell);
    }
    // Destinations possibles de la pièce choisie, pièces obligées de prendre.
    if (m_selected >= 0) {
      for (int i = 0; i < m_moveCount; i++) {
        if (m_moves[i].from != m_selected) continue;
        int t = m_moves[i].to;
        c.fillCircle(bx + (t % m_n + 0.5f) * cell, by + (t / m_n + 0.5f) * cell, cell * 0.16f, 0x0000, 110);
      }
    } else if (m_state == State::Playing && m_animMove < 0 && m_moveCount && m_moves[0].ncap && humanTurn()) {
      for (int i = 0; i < m_moveCount; i++) {
        int f = m_moves[i].from;
        c.strokeCircle(bx + (f % m_n + 0.5f) * cell, by + (f / m_n + 0.5f) * cell, cell * 0.46f, 1.6f,
                       toColor(0xEF4444), alpha(0.6f + 0.3f * fsin(m_time * 0.01f)));
      }
    }
    if (m_state == State::Playing && humanTurn()) {
      c.strokeRoundRect(bx + m_curX.value * cell, by + m_curY.value * cell, cell, cell, 3, 2.0f, 0xFFFF);
    }
    // Panneau.
    const int px = 236, pw = 78;
    drawGlass(c, p, px, 10, pw, 120, 12);
    for (int k = 1; k <= 2; k++) {
      int y = 18 + (k - 1) * 52;
      drawPiece(c, px + 16, y + 12, k == 1 ? 1 : 3, 255, 22);
      const char* name = m_mode == 0 ? (k == 1 ? "Vous" : "Ordi") : (k == 1 ? "Blancs" : "Noirs");
      c.drawText(name, px + 32, y + 2, 1, m_turn == k && m_state == State::Playing ? p.accent : p.text);
      char s[12];
      char* q = s;
      mgAppendInt(q, countPieces(k));
      mgAppend(q, " pièces");
      *q = 0;
      c.drawText(s, px + 32, y + 15, 1, p.textDim);
      if (m_turn == k && m_thinking) {
        for (int i = 0; i < 3; i++) c.fillCircle(px + 34 + i * 6, y + 33, 1.6f, p.accent, alpha(0.4f + 0.6f * fsin(m_time * 0.01f - i)));
      }
    }
    if (m_moveCount && m_moves[0].ncap && m_state == State::Playing) {
      c.drawTextCentered("Prise", px + pw / 2, 142, 1, toColor(0xF87171));
      c.drawTextCentered("obligatoire", px + pw / 2, 152, 1, toColor(0xF87171));
    }
    c.drawText("Retour :", px + 2, 206, 1, p.textDim);
    c.drawText(" pause", px + 2, 218, 1, p.textDim);
    if (m_state == State::Paused) drawPauseCard(c, p, saturate(m_stateMs / 180.0f), boardX() + cell * m_n / 2.0f);
    if (m_state == State::Over) {
      const char* title = m_winner == 0 ? "Partie nulle"
                                        : (m_mode == 0 ? (m_winner == 1 ? "Gagné !" : "Perdu...")
                                                       : (m_winner == 1 ? "Les Blancs gagnent" : "Les Noirs gagnent"));
      drawCard(c, p, saturate(m_stateMs / 260.0f), title, "OK : rejouer", "Retour : menu", boardX() + cell * m_n / 2.0f);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kPool = 150, kMaxRoot = 48;
  static constexpr float kHopMs = 150.0f;

  int cellSize() const { return m_n == 10 ? 22 : 27; }
  int boardX() const { return m_n == 10 ? 6 : 8; }
  int boardY() const { return m_n == 10 ? 10 : 12; }
  bool humanTurn() const { return m_mode == 1 || m_turn == 1; }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Mode", &m_data->checkersMode, kModes, 2);
    if (m_data->checkersMode == 0) m_items[n++] = SettingItem::choice("Niveau", &m_data->checkersLevel, kLevels, 3);
    m_items[n++] = SettingItem::choice("Plateau", &m_data->checkersSize, kSizes, 2);
    m_items[n++] = SettingItem::toggle("Prise majoritaire", &m_data->checkersMajority);
    char* q = m_statsText;
    mgAppend(q, "Contre l'ordi : ");
    mgAppendInt(q, m_data->checkers.wins);
    mgAppend(q, " V · ");
    mgAppendInt(q, m_data->checkers.draws);
    mgAppend(q, " N · ");
    mgAppendInt(q, m_data->checkers.losses);
    mgAppend(q, " D");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void newGame() {
    m_mode = clamp(m_data->checkersMode, 0, 1);
    m_level = clamp(m_data->checkersLevel, 0, 2);
    m_n = m_data->checkersSize ? 8 : 10;
    m_majority = m_data->checkersMajority != 0;
    int rows = m_n == 10 ? 4 : 3;
    for (int sq = 0; sq < kMaxN * kMaxN; sq++) m_board[sq] = 0;
    for (int y = 0; y < m_n; y++) {
      for (int x = 0; x < m_n; x++) {
        if (!((x + y) & 1)) continue;
        if (y < rows) m_board[y * m_n + x] = 3;
        if (y >= m_n - rows) m_board[y * m_n + x] = 1;
      }
    }
    m_turn = 1;
    m_quiet = 0;
    m_selected = -1;
    // Curseur sur la première rangée blanche, là où les pions peuvent bouger.
    int front = m_n - rows;
    m_cursor = front * m_n + ((front + 1) & 1) + 2;
    m_lastFrom = m_lastTo = -1;
    m_animMove = -1;
    m_thinking = false;
    m_state = State::Playing;
    m_stateMs = 0;
    refreshMoves();
  }

  int countPieces(int player) const {
    int n = 0;
    for (int sq = 0; sq < m_n * m_n; sq++) n += ownerOf(m_board[sq]) == player;
    return n;
  }

  // --- Génération des coups -------------------------------------------------

  struct Gen {
    const uint8_t* b;
    int n, player;
    Move* out;
    int count, cap;
    Move cur;
  };

  void captureDfs(Gen& g, int sq, bool king) const {
    static const int kD[4][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    bool extended = false;
    int opp = 3 - g.player;
    for (int d = 0; d < 4 && g.cur.ncap < kMaxCaps; d++) {
      int dx = kD[d][0], dy = kD[d][1];
      int x = sq % g.n + dx, y = sq / g.n + dy;
      // Dame : glisse sur les cases vides jusqu'à la première pièce.
      while (king && x >= 0 && y >= 0 && x < g.n && y < g.n && empty(g, y * g.n + x)) {
        x += dx;
        y += dy;
      }
      if (x < 0 || y < 0 || x >= g.n || y >= g.n) continue;
      int victim = y * g.n + x;
      if (ownerOf(g.b[victim]) != opp || taken(g.cur, victim)) continue;
      int lx = x + dx, ly = y + dy;
      while (lx >= 0 && ly >= 0 && lx < g.n && ly < g.n && empty(g, ly * g.n + lx)) {
        int land = ly * g.n + lx;
        g.cur.caps[g.cur.ncap++] = (uint8_t)victim;
        g.cur.path[g.cur.npath++] = (uint8_t)land;
        extended = true;
        captureDfs(g, land, king);
        g.cur.ncap--;
        g.cur.npath--;
        if (!king) break;  // un pion se pose juste derrière
        lx += dx;
        ly += dy;
      }
    }
    if (!extended && g.cur.ncap > 0 && g.count < g.cap) {
      Move m = g.cur;
      m.to = m.path[m.npath - 1];
      g.out[g.count++] = m;
    }
  }

  static bool empty(const Gen& g, int sq) { return g.b[sq] == 0 || sq == g.cur.from; }
  static bool taken(const Move& m, int sq) {
    for (int k = 0; k < m.ncap; k++) {
      if (m.caps[k] == sq) return true;
    }
    return false;
  }

  int generate(const uint8_t* b, int player, Move* out, int cap) const {
    Gen g{b, m_n, player, out, 0, cap, Move{}};
    for (int sq = 0; sq < m_n * m_n; sq++) {
      if (ownerOf(b[sq]) != player) continue;
      g.cur.from = (uint8_t)sq;
      g.cur.ncap = g.cur.npath = 0;
      captureDfs(g, sq, kingOf(b[sq]));
    }
    if (g.count) {
      if (m_majority) {
        int best = 0;
        for (int i = 0; i < g.count; i++) best = max(best, (int)out[i].ncap);
        int k = 0;
        for (int i = 0; i < g.count; i++) {
          if (out[i].ncap == best) out[k++] = out[i];
        }
        g.count = k;
      }
      return g.count;
    }
    int n = 0;
    int forward = player == 1 ? -1 : 1;
    for (int sq = 0; sq < m_n * m_n && n < cap; sq++) {
      int v = b[sq];
      if (ownerOf(v) != player) continue;
      bool king = kingOf(v);
      for (int dx = -1; dx <= 1; dx += 2) {
        for (int dy = -1; dy <= 1; dy += 2) {
          if (!king && dy != forward) continue;
          int x = sq % m_n + dx, y = sq / m_n + dy;
          while (x >= 0 && y >= 0 && x < m_n && y < m_n && b[y * m_n + x] == 0 && n < cap) {
            Move& m = out[n++];
            m.from = (uint8_t)sq;
            m.to = (uint8_t)(y * m_n + x);
            m.ncap = 0;
            m.npath = 1;
            m.path[0] = m.to;
            if (!king) break;
            x += dx;
            y += dy;
          }
        }
      }
    }
    return n;
  }

  void apply(uint8_t* b, const Move& m) const {
    uint8_t piece = b[m.from];
    b[m.from] = 0;
    for (int k = 0; k < m.ncap; k++) b[m.caps[k]] = 0;
    int y = m.to / m_n;
    if (piece == 1 && y == 0) piece = 2;
    if (piece == 3 && y == m_n - 1) piece = 4;
    b[m.to] = piece;
  }

  // --- Ordi -----------------------------------------------------------------

  int evaluate(const uint8_t* b, int player) const {
    int s = 0;
    for (int sq = 0; sq < m_n * m_n; sq++) {
      int v = b[sq];
      if (!v) continue;
      int y = sq / m_n, x = sq % m_n;
      int val = kingOf(v) ? 320 : 100 + 3 * (ownerOf(v) == 1 ? m_n - 1 - y : y);
      if (x > 1 && x < m_n - 2) val += 4;
      s += ownerOf(v) == player ? val : -val;
    }
    return s;
  }

  int negamax(const uint8_t* b, int player, int depth, int alpha, int beta) {
    if (m_poolTop + 40 > kPool) return evaluate(b, player);
    Move* list = m_pool + m_poolTop;
    int n = generate(b, player, list, kPool - m_poolTop);
    if (n == 0) return -20000 + (10 - depth);
    // Horizon : on poursuit tant que des prises sont en cours.
    if (depth <= 0 && (list[0].ncap == 0 || depth < -4)) return evaluate(b, player);
    m_poolTop += n;
    int best = -30000;
    for (int i = 0; i < n; i++) {
      uint8_t next[kMaxN * kMaxN];
      for (int k = 0; k < m_n * m_n; k++) next[k] = b[k];
      apply(next, list[i]);
      int s = -negamax(next, 3 - player, depth - 1, -beta, -alpha);
      if (s > best) best = s;
      if (s > alpha) alpha = s;
      if (alpha >= beta) break;
    }
    m_poolTop -= n;
    return best;
  }

  void botStep(float dt) {
    if (!m_thinking) {
      m_thinking = true;
      m_rootIndex = 0;
      m_botMs = 0;
      m_rootCount = min(m_moveCount, kMaxRoot);
    }
    m_botMs += dt;
    if (m_rootIndex < m_rootCount) {
      static const int kDepth[3] = {2, 4, 5};
      int depth = kDepth[m_level] + (m_n == 8 ? 1 : 0);
      uint8_t next[kMaxN * kMaxN];
      for (int k = 0; k < m_n * m_n; k++) next[k] = m_board[k];
      apply(next, m_moves[m_rootIndex]);
      m_poolTop = 0;
      int s = -negamax(next, 1, depth - 1, -30000, 30000);
      if (m_level == 0) s += (int)(mgRandom() % 90);
      m_rootScores[m_rootIndex++] = s;
      return;
    }
    if (m_botMs < 450.0f) return;
    int best = 0;
    for (int i = 1; i < m_rootCount; i++) {
      if (m_rootScores[i] > m_rootScores[best] || (m_rootScores[i] == m_rootScores[best] && (mgRandom() & 1))) best = i;
    }
    m_thinking = false;
    startMove(best);
  }

  // --- Partie ---------------------------------------------------------------

  void refreshMoves() { m_moveCount = generate(m_board, m_turn, m_moves, kMaxRoot * 2); }

  void startMove(int index) {
    m_shown = m_moves[index];
    m_animMove = index;
    m_animStep = 0;
    m_animMs = 0;
    m_selected = -1;
  }

  void animate(float dt) {
    m_animMs += dt;
    if (m_animMs < kHopMs) return;
    m_animMs = 0;
    m_animStep++;
    if (m_animStep < m_shown.npath) return;
    // Fin du coup.
    bool kingMove = kingOf(m_board[m_shown.from]);
    apply(m_board, m_shown);
    m_lastFrom = m_shown.from;
    m_lastTo = m_shown.to;
    m_animMove = -1;
    m_quiet = (m_shown.ncap == 0 && kingMove) ? m_quiet + 1 : 0;
    m_turn = 3 - m_turn;
    refreshMoves();
    if (m_moveCount == 0) {
      endGame(3 - m_turn);
    } else if (m_quiet >= 50) {
      endGame(0);
    } else if (m_mode == 1) {
      m_cursor = m_moves[0].from;
    }
  }

  void endGame(int winner) {
    m_winner = winner;
    if (m_mode == 0) {
      if (winner == 0) m_data->checkers.draws++;
      else if (winner == 1) m_data->checkers.wins++;
      else m_data->checkers.losses++;
    }
    m_state = State::Over;
    m_stateMs = 0;
  }

  void humanInput(const Input& in) {
    int x = m_cursor % m_n, y = m_cursor / m_n;
    if (in.pressed(Key::Left)) x = (x + m_n - 1) % m_n;
    if (in.pressed(Key::Right)) x = (x + 1) % m_n;
    if (in.pressed(Key::Up)) y = (y + m_n - 1) % m_n;
    if (in.pressed(Key::Down)) y = (y + 1) % m_n;
    m_cursor = y * m_n + x;
    if (!in.confirm()) return;
    if (m_selected >= 0) {
      int best = -1;
      for (int i = 0; i < m_moveCount; i++) {
        if (m_moves[i].from == m_selected && m_moves[i].to == m_cursor && (best < 0 || m_moves[i].ncap > m_moves[best].ncap)) {
          best = i;
        }
      }
      if (best >= 0) {
        startMove(best);
        return;
      }
    }
    m_selected = -1;
    for (int i = 0; i < m_moveCount; i++) {
      if (m_moves[i].from == m_cursor) m_selected = m_cursor;
    }
  }

  static void drawPiece(Canvas& c, float cx, float cy, int v, uint8_t a, int cell) {
    float r = cell * 0.4f;
    bool white = ownerOf(v) == 1;
    Color fill = white ? toColor(0xF5F5F4) : toColor(0x292524);
    Color rim = white ? toColor(0xA8A29E) : toColor(0x0C0A09);
    c.fillCircle(cx + 1, cy + 2, r, 0x0000, (uint8_t)(a * 0.35f));
    c.fillCircle(cx, cy, r, rim, a);
    c.fillCircle(cx, cy - 1, r - 1.5f, fill, a);
    c.strokeCircle(cx, cy - 1, r * 0.6f, 1.0f, rim, (uint8_t)(a * 0.6f));
    if (kingOf(v)) {
      c.fillCircle(cx, cy - 1, r * 0.42f, toColor(0xFACC15), a);
      c.fillCircle(cx, cy - 1, r * 0.2f, fill, a);
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_botMs = 0, m_animMs = 0;
  SettingItem m_items[7];
  SettingsList m_menu;
  char m_statsText[48] = {};
  int m_mode = 0, m_level = 1, m_n = 10;
  bool m_majority = true;
  uint8_t m_board[kMaxN * kMaxN];
  int m_turn = 1, m_quiet = 0, m_winner = 0;
  Move m_moves[kMaxRoot * 2];
  int m_moveCount = 0;
  int m_selected = -1, m_cursor = 0, m_lastFrom = -1, m_lastTo = -1;
  Spring m_curX, m_curY;
  int m_animMove = -1, m_animStep = 0;
  Move m_shown;
  bool m_thinking = false;
  int m_rootIndex = 0, m_rootCount = 0;
  int m_rootScores[kMaxRoot];
  Move m_pool[kPool];
  int m_poolTop = 0;
};

}  // namespace

void iconCheckers(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Damier 4x4, deux pions posés au centre de cases sombres, l'un couronné.
  float cell = s * 0.22f, x0 = cx - cell * 2, y0 = cy - cell * 2;
  c.fillRoundRect(x0 - 1, y0 - 1, cell * 4 + 2, cell * 4 + 2, s * 0.05f, toColor(0xFDE68A), a);
  for (int i = 0; i < 16; i++) {
    int x = i % 4, y = i / 4;
    if ((x + y) & 1) c.fillRect((int)(x0 + x * cell), (int)(y0 + y * cell), (int)(cell + 0.99f), (int)(cell + 0.99f), toColor(0x78350F), a);
  }
  auto piece = [&](int x, int y, Color body, Color rim) {
    float px = x0 + (x + 0.5f) * cell, py = y0 + (y + 0.5f) * cell;
    c.fillCircle(px, py + cell * 0.06f, cell * 0.42f, 0x0000, (uint8_t)(a * 0.35f));
    c.fillCircle(px, py, cell * 0.42f, body, a);
    c.strokeCircle(px, py, cell * 0.28f, max(0.7f, cell * 0.06f), rim, a);
  };
  piece(0, 3, toColor(0xF8FAFC), toColor(0xCBD5E1));
  piece(2, 1, toColor(0x1C1917), toColor(0x57534E));
  piece(3, 2, toColor(0xF8FAFC), toColor(0xCBD5E1));
  c.fillCircle(x0 + 2.5f * cell, y0 + 1.5f * cell, cell * 0.14f, toColor(0xFACC15), a);
}

App* createCheckers(void* m) {
  static_assert(sizeof(CheckersGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) CheckersGame();
}

}  // namespace lw
