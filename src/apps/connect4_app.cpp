#include "apps/connect4_app.h"

#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static const char* const kModes[] = {"Contre l'ordi", "Deux joueurs"};
static const char* const kLevels[] = {"1 Facile", "2 Moyen", "3 Difficile", "4 Expert", "5 Imbattable ?"};
static const char* const kFirsts[] = {"Vous", "L'ordi", "Chacun son tour"};
static const char* const kColorSets[] = {"Rouge / Jaune", "Rose / Cyan", "Orange / Violet"};
static const Rgb kDiscs[3][2] = {{0xEF4444, 0xFACC15}, {0xF472B6, 0x22D3EE}, {0xFB923C, 0xA78BFA}};
static const int kOrder[7] = {3, 2, 4, 1, 5, 0, 6};
static const int kDepths[5] = {1, 2, 4, 5, 7};
static constexpr int kWin = 100000;
static constexpr int kInf = 1000000;
enum { kActPlay = 1 };

static void appendText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}
static void appendInt(char*& q, int v) {
  char d[10];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 9);
  while (n > 0) *q++ = d[--n];
}

static float easeOutBounce(float t) {
  t = saturate(t);
  const float n = 7.5625f, d = 2.75f;
  if (t < 1 / d) return n * t * t;
  if (t < 2 / d) {
    t -= 1.5f / d;
    return n * t * t + 0.75f;
  }
  if (t < 2.5f / d) {
    t -= 2.25f / d;
    return n * t * t + 0.9375f;
  }
  t -= 2.625f / d;
  return n * t * t + 0.984375f;
}

void Connect4App::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  float cell = size * 0.2f;
  c.fillRoundRect(cx - cell * 2.2f, cy - cell * 1.7f, cell * 4.4f, cell * 3.6f, cell * 0.5f, 0xFFFF,
                  (uint8_t)(alpha * 0.25f));
  static const uint8_t kPattern[3][4] = {{0, 0, 2, 0}, {0, 1, 2, 0}, {1, 2, 1, 1}};
  for (int r = 0; r < 3; r++) {
    for (int col = 0; col < 4; col++) {
      float x = cx + (col - 1.5f) * cell, y = cy + (r - 1.0f) * cell;
      int v = kPattern[r][col];
      Color color = v == 0 ? (Color)0x0000 : toColor(kDiscs[0][v - 1]);
      c.fillCircle(x, y, cell * 0.38f, color, v == 0 ? (uint8_t)(alpha * 0.25f) : alpha);
    }
  }
}

void Connect4App::enter(Shell& shell) {
  m_prefs = &shell.games().connect4;
  m_time = 0;
  m_state = State::Menu;
  m_stateMs = 0;
  m_thinking = false;
  buildMenu(false);
}

void Connect4App::buildMenu(bool keep) {
  Connect4Prefs& p = *m_prefs;
  int n = 0;
  m_items[n++] = SettingItem::button("Jouer", kActPlay);
  m_items[n++] = SettingItem::choice("Mode", &p.mode, kModes, 2);
  if (p.mode == 0) {
    m_items[n++] = SettingItem::choice("Niveau", &p.level, kLevels, 5);
    m_items[n++] = SettingItem::choice("Premier joueur", &p.first, kFirsts, 3);
  }
  m_items[n++] = SettingItem::choice("Couleurs", &p.colors, kColorSets, 3);
  if (p.mode == 0) {
    const GameStats& s = p.stats[clamp((int)p.level, 0, 4)];
    char* q = m_statsText;
    appendText(q, "Ce niveau : ");
    appendInt(q, s.wins);
    appendText(q, " V · ");
    appendInt(q, s.draws);
    appendText(q, " N · ");
    appendInt(q, s.losses);
    appendText(q, " D");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
  }
  m_menu.setViewport(96, 236);
  m_menu.setItems(m_items, n, keep);
}

void Connect4App::newGame() {
  for (int c = 0; c < kCols; c++) {
    for (int r = 0; r < kRows; r++) m_board[c][r] = 0;
  }
  m_moves = 0;
  m_turn = 1;
  m_winner = 0;
  m_draw = false;
  m_mode = clamp((int)m_prefs->mode, 0, 1);
  m_level = clamp((int)m_prefs->level, 0, 4);
  bool botFirst = m_prefs->first == 1;
  if (m_prefs->first == 2) {
    botFirst = m_prefs->nextFirst != 0;
    m_prefs->nextFirst ^= 1;
  }
  m_botPlayer = m_mode == 0 ? (botFirst ? 1 : 2) : 0;
  m_column = 3;
  m_selector.snap((float)m_column);
  m_dropCol = -1;
  m_thinking = false;
  m_state = State::Playing;
  m_stateMs = 0;
}

int Connect4App::heightOf(int col) const {
  int h = 0;
  while (h < kRows && m_board[col][h]) h++;
  return h;
}

bool Connect4App::wins(int player, int col, int row) const {
  static const int kDirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
  for (int d = 0; d < 4; d++) {
    int n = 1;
    for (int s = -1; s <= 1; s += 2) {
      int x = col + kDirs[d][0] * s, y = row + kDirs[d][1] * s;
      while (x >= 0 && x < kCols && y >= 0 && y < kRows && m_board[x][y] == player) {
        n++;
        x += kDirs[d][0] * s;
        y += kDirs[d][1] * s;
      }
    }
    if (n >= 4) return true;
  }
  return false;
}

bool Connect4App::humanTurn() const {
  return m_state == State::Playing && m_winner == 0 && !m_draw && m_turn != m_botPlayer;
}

void Connect4App::drop(int col) {
  int h = heightOf(col);
  if (h >= kRows) return;
  m_board[col][h] = (uint8_t)m_turn;
  m_history[m_moves++] = (uint8_t)col;
  m_dropCol = col;
  m_dropRow = h;
  m_dropMs = 0;
  if (wins(m_turn, col, h)) {
    m_winner = m_turn;
    // Ligne gagnante (pour la faire briller).
    static const int kDirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
    for (int d = 0; d < 4; d++) {
      int x = col, y = h;
      while (x - kDirs[d][0] >= 0 && x - kDirs[d][0] < kCols && y - kDirs[d][1] >= 0 && y - kDirs[d][1] < kRows &&
             m_board[x - kDirs[d][0]][y - kDirs[d][1]] == m_turn) {
        x -= kDirs[d][0];
        y -= kDirs[d][1];
      }
      int n = 0;
      int lx = x, ly = y;
      while (lx >= 0 && lx < kCols && ly >= 0 && ly < kRows && m_board[lx][ly] == m_turn) {
        n++;
        lx += kDirs[d][0];
        ly += kDirs[d][1];
      }
      if (n >= 4) {
        for (int k = 0; k < 4; k++) {
          m_line[k][0] = (uint8_t)(x + kDirs[d][0] * k);
          m_line[k][1] = (uint8_t)(y + kDirs[d][1] * k);
        }
        break;
      }
    }
  } else if (m_moves == kMaxMoves) {
    m_draw = true;
  }
  if (m_winner || m_draw) {
    if (m_mode == 0) {
      GameStats& s = m_prefs->stats[m_level];
      if (m_draw) {
        s.draws++;
      } else if (m_winner == m_botPlayer) {
        s.losses++;
      } else {
        s.wins++;
      }
    }
  } else {
    m_turn = 3 - m_turn;
  }
}

void Connect4App::undo() {
  if (m_moves == 0 || m_thinking) return;
  int steps = m_mode == 0 ? 2 : 1;
  if (m_mode == 0 && m_turn == m_botPlayer) steps = 1;
  for (int i = 0; i < steps && m_moves > 0; i++) {
    int col = m_history[--m_moves];
    int h = heightOf(col);
    m_board[col][h - 1] = 0;
    m_turn = 3 - m_turn;
  }
  m_dropCol = -1;
}

// --- Ordi -------------------------------------------------------------------

int Connect4App::evaluate(int player) const {
  static const int kWeights[5] = {0, 1, 6, 40, 0};
  int score = 0;
  int other = 3 - player;
  static const int kDirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
  for (int d = 0; d < 4; d++) {
    for (int x = 0; x < kCols; x++) {
      for (int y = 0; y < kRows; y++) {
        int ex = x + kDirs[d][0] * 3, ey = y + kDirs[d][1] * 3;
        if (ex < 0 || ex >= kCols || ey < 0 || ey >= kRows) continue;
        int mine = 0, theirs = 0;
        for (int k = 0; k < 4; k++) {
          int v = m_board[x + kDirs[d][0] * k][y + kDirs[d][1] * k];
          if (v == player) mine++;
          if (v == other) theirs++;
        }
        if (theirs == 0) score += kWeights[mine];
        if (mine == 0) score -= kWeights[theirs];
      }
    }
  }
  for (int y = 0; y < kRows; y++) {
    if (m_board[3][y] == player) score += 3;
    if (m_board[3][y] == other) score -= 3;
  }
  return score;
}

int Connect4App::negamax(int player, int depth, int alpha, int beta, int) {
  if (depth == 0) return evaluate(player);
  int best = -kInf;
  bool any = false;
  for (int i = 0; i < kCols; i++) {
    int col = kOrder[i];
    int h = heightOf(col);
    if (h >= kRows) continue;
    any = true;
    m_board[col][h] = (uint8_t)player;
    int score = wins(player, col, h) ? kWin + depth : -negamax(3 - player, depth - 1, -beta, -alpha, col);
    m_board[col][h] = 0;
    if (score > best) best = score;
    if (score > alpha) alpha = score;
    if (alpha >= beta) break;
  }
  return any ? best : 0;
}

void Connect4App::startBot() {
  m_thinking = true;
  m_botIndex = 0;
  m_botMs = 0;
}

// Une colonne de la racine par appel. true : coup choisi et joué.
bool Connect4App::stepBot() {
  if (m_botIndex < kCols) {
    int col = kOrder[m_botIndex];
    int h = heightOf(col);
    int score = -kInf * 2;
    if (h < kRows) {
      m_board[col][h] = (uint8_t)m_turn;
      int best = -kInf;
      for (int k = 0; k < m_botIndex; k++) best = max(best, m_botScores[kOrder[k]]);
      score = wins(m_turn, col, h) ? kWin * 2
                                   : -negamax(3 - m_turn, kDepths[m_level] - 1, -kInf, -(best - 1), col);
      m_board[col][h] = 0;
    }
    m_botScores[col] = score;
    m_botIndex++;
    return false;
  }
  if (m_botMs < 450.0f) return false;
  int best = -kInf * 2;
  for (int c = 0; c < kCols; c++) best = max(best, m_botScores[c]);
  int choices[kCols], n = 0;
  for (int c = 0; c < kCols; c++) {
    if (m_botScores[c] == best && heightOf(c) < kRows) choices[n++] = c;
  }
  // Niveau 1 : de temps en temps un coup au hasard.
  if (m_level == 0 && platform::random() % 100 < 35) {
    n = 0;
    for (int c = 0; c < kCols; c++) {
      if (heightOf(c) < kRows) choices[n++] = c;
    }
  }
  m_thinking = false;
  if (n == 0) return false;
  int col = choices[platform::random() % (uint32_t)n];
  m_column = col;
  drop(col);
  return true;
}

// --- Mise à jour --------------------------------------------------------------

// Retour / ON/OFF pendant la partie (Shell) : carte « Pause ». La réflexion
// de l'ordi est suspendue (elle reprend où elle en était).
void Connect4App::pause() {
  if (m_state != State::Playing) return;
  m_state = State::Paused;
  m_stateMs = 0;
}

bool Connect4App::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_time += dt;
  m_stateMs += dt;
  bool redraw = in.any();
  if (dropping()) {
    m_dropMs += dt;
    float dur = 160.0f + 45.0f * (float)(kRows - m_dropRow);
    if (m_dropMs >= dur + 120.0f) m_dropCol = -1;
    redraw = true;
  }

  switch (m_state) {
    case State::Menu: {
      SettingsList::Result r = m_menu.update(in, dtMs);
      if (r.changed) buildMenu(true);
      if (r.action == kActPlay) {
        newGame();
      } else if (in.pressed(Key::Back) && !r.consumedBack) {
        finish(shell);
      }
      return true;
    }
    case State::Playing: {
      if (in.pressed(Key::Back)) {  // normalement intercepté par le Shell
        pause();
        return true;
      }
      if (in.pressed(Key::Backspace)) undo();
      if (humanTurn()) {
        if (in.pressed(Key::Left)) m_column = (m_column + kCols - 1) % kCols;
        if (in.pressed(Key::Right)) m_column = (m_column + 1) % kCols;
        // Touches 1 à 7 : colonne directe.
        static const Key kDigits[7] = {Key::One, Key::Two, Key::Three, Key::Four, Key::Five, Key::Six, Key::Seven};
        for (int i = 0; i < 7; i++) {
          if (in.pressed(kDigits[i])) {
            m_column = i;
            if (heightOf(i) < kRows && !dropping()) drop(i);
          }
        }
        if (in.confirm() && !dropping() && heightOf(m_column) < kRows) drop(m_column);
      } else if (m_winner == 0 && !m_draw && !dropping()) {
        if (!m_thinking) startBot();
        m_botMs += dt;
        stepBot();
        redraw = true;
      }
      if (m_winner || m_draw) {
        if (!dropping()) {
          m_state = State::Over;
          m_stateMs = 0;
        }
      }
      break;
    }
    case State::Paused:
      if (in.confirm()) {
        m_state = State::Playing;
        m_stateMs = 0;
      } else if (in.pressed(Key::Back)) {
        m_state = State::Menu;
        m_stateMs = 0;
        m_thinking = false;
        buildMenu(true);
        return true;
      }
      break;
    case State::Over:
      if (in.pressed(Key::Backspace) && m_moves > 0) {
        // Annuler une partie finie : elle ne compte plus dans les statistiques.
        if (m_mode == 0) {
          GameStats& st = m_prefs->stats[m_level];
          int& field = m_draw ? st.draws : (m_winner == m_botPlayer ? st.losses : st.wins);
          if (field > 0) field--;
        }
        int lastCol = m_history[m_moves - 1];
        int lastPlayer = m_board[lastCol][heightOf(lastCol) - 1];
        m_winner = 0;
        m_draw = false;
        m_turn = 3 - lastPlayer;
        undo();
        m_state = State::Playing;
      } else if (m_stateMs > 300.0f && in.confirm()) {
        newGame();
      } else if (in.pressed(Key::Back)) {
        m_state = State::Menu;
        m_stateMs = 0;
        buildMenu(true);
      }
      redraw = true;
      break;
  }
  m_selector.target = (float)m_column;
  if (m_selector.step(dt * 0.001f)) redraw = true;
  if (m_state == State::Over || m_state == State::Paused) redraw = true;
  return redraw || m_stateMs < 400.0f;
}

// --- Dessin -------------------------------------------------------------------

Color Connect4App::discColor(int player) const {
  return toColor(kDiscs[clamp((int)m_prefs->colors, 0, 2)][player - 1]);
}

void Connect4App::drawDisc(Canvas& c, float cx, float cy, int player, uint8_t a, bool glow) const {
  Color col = discColor(player);
  float r = kCell * 0.4f;
  if (glow) c.fillCircle(cx, cy, r + 4, 0xFFFF, (uint8_t)(a * 0.45f));
  c.fillCircle(cx, cy, r, mix(col, 0x0000, 0.3f), a);
  c.fillCircle(cx, cy - 0.5f, r - 1.6f, col, a);
  c.strokeCircle(cx, cy, r * 0.62f, 1.2f, mix(col, 0x0000, 0.22f), a);
  c.fillCircle(cx - r * 0.35f, cy - r * 0.38f, r * 0.18f, 0xFFFF, (uint8_t)(a * 0.55f));
}

void Connect4App::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_state == State::Menu) {
    float intro = easeOutCubic(m_stateMs / 400.0f);
    c.drawTextCentered("PUISSANCE 4", 160, (int)(16 - (1.0f - intro) * 10), 3, p.accent, alpha(intro));
    for (int i = 0; i < 7; i++) {
      float x = 160 + (i - 3) * 26.0f;
      float y = 66 + fsin(m_time * 0.005f - i * 0.8f) * 4.0f;
      drawDisc(c, x, y, (i & 1) + 1, alpha(intro), false);
    }
    m_menu.draw(c, p, intro);
    return;
  }

  // Statut.
  char text[40];
  char* q = text;
  if (m_winner) {
    if (m_mode == 0) {
      appendText(q, m_winner == m_botPlayer ? "L'ordi gagne !" : "Vous gagnez !");
    } else {
      appendText(q, m_winner == 1 ? "Joueur 1 gagne !" : "Joueur 2 gagne !");
    }
  } else if (m_draw) {
    appendText(q, "Match nul");
  } else if (m_mode == 0) {
    appendText(q, m_turn == m_botPlayer ? "L'ordi réfléchit..." : "À vous de jouer");
  } else {
    appendText(q, m_turn == 1 ? "Joueur 1" : "Joueur 2");
  }
  *q = 0;
  if (c.intersects(0, 4, kScreenWidth, 16)) {
    c.drawTextCentered(text, 160, 6, 1, p.text);
    if (!m_winner && !m_draw) c.fillCircle(160 - Canvas::textWidth(text, 1) / 2 - 10, 9.5f, 4, discColor(m_turn));
  }

  // Jeton en attente au-dessus de la colonne.
  if (humanTurn() && !dropping()) {
    float x = kBoardX + (m_selector.value + 0.5f) * kCell;
    float bob = fsin(m_time * 0.006f) * 1.5f;
    drawDisc(c, x, kBoardY - 16 + bob, m_turn, 255, false);
  }

  // Plateau : jetons posés, puis le cadre perforé par-dessus.
  const float bw = kCols * kCell, bh = kRows * kCell;
  c.fillRoundRect(kBoardX - 6 + 2, kBoardY - 6 + 4, bw + 12, bh + 12, 12, 0x0000, 70);
  Color frame = toColor(0x1D4ED8);
  c.fillRoundRect(kBoardX - 6, kBoardY - 6, bw + 12, bh + 12, 12, frame);
  c.fillRoundRect(kBoardX - 6, kBoardY - 6, bw + 12, 6, 6, toColor(0x3B82F6), 160);
  for (int col = 0; col < kCols; col++) {
    for (int row = 0; row < kRows; row++) {
      float cx = kBoardX + (col + 0.5f) * kCell, cy = kBoardY + (kRows - 1 - row + 0.5f) * kCell;
      if (!c.intersects((int)cx - 15, (int)cy - 15, 30, 30)) continue;
      c.fillCircle(cx, cy + 1, kCell * 0.41f, toColor(0x0B1F5C));
      int v = m_board[col][row];
      if (!v || (col == m_dropCol && row == m_dropRow)) continue;
      bool glow = false;
      if (m_winner) {
        for (int k = 0; k < 4; k++) glow |= m_line[k][0] == col && m_line[k][1] == row;
      }
      if (glow) glow = fsin(m_time * 0.01f) > -0.3f;
      drawDisc(c, cx, cy, v, 255, glow);
    }
  }
  if (dropping()) {
    float dur = 160.0f + 45.0f * (float)(kRows - m_dropRow);
    float t = easeOutBounce(m_dropMs / dur);
    float cx = kBoardX + (m_dropCol + 0.5f) * kCell;
    float y0 = kBoardY - 16, y1 = kBoardY + (kRows - 1 - m_dropRow + 0.5f) * kCell;
    drawDisc(c, cx, lerp(y0, y1, t), m_board[m_dropCol][m_dropRow], 255, false);
  }

  if (c.intersects(0, 226, kScreenWidth, 12)) {
    c.drawTextCentered("OK : jouer   Suppr : annuler   Retour : pause", 160, 228, 1, p.textDim);
  }

  if (m_state == State::Paused) {
    float o = saturate(m_stateMs / 200.0f);
    float w = 210, h = 60, x = 160 - w / 2, y = 90 + (1.0f - easeOutCubic(o)) * 12;
    drawGlass(c, p, x, y, w, h, 14, o);
    c.strokeRoundRect(x, y, w, h, 14, 1.5f, p.accent, alpha(o));
    c.drawTextCentered("Pause", 160, (int)y + 8, 2, p.text, alpha(o));
    c.drawTextCentered("OK : reprendre", 160, (int)y + 30, 1, p.textDim, alpha(o));
    c.drawTextCentered("Retour : menu du jeu", 160, (int)y + 43, 1, p.textDim, alpha(o));
  }
  if (m_state == State::Over) {
    float o = saturate(m_stateMs / 260.0f);
    float w = 210, h = 44, x = 160 - w / 2, y = 100 + (1.0f - easeOutCubic(o)) * 12;
    drawGlass(c, p, x, y, w, h, 14, o);
    c.strokeRoundRect(x, y, w, h, 14, 1.5f, p.accent, alpha(o));
    c.drawTextCentered(text, 160, (int)y + 9, 1, p.text, alpha(o));
    c.drawTextCentered("OK : rejouer   Retour : menu", 160, (int)y + 26, 1, p.textDim, alpha(o));
  }
}

}  // namespace lw
