// Morpion : contre l'ordi (3 niveaux, le dernier imbattable) ou à deux,
// tracés animés, ligne gagnante, score de la séance.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kModes[] = {"Contre l'ordi", "Deux joueurs"};
const char* const kLevels[] = {"Facile", "Moyen", "Imbattable"};
const int kLines[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
constexpr Color kXColor = toColor(0x38BDF8);
constexpr Color kOColor = toColor(0xF472B6);
enum { kActPlay = 1 };

class TicTacToeGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    m_score[0] = m_score[1] = m_score[2] = 0;
    m_starter = 1;
    buildMenu();
  }

  // Compte aussi pendant que l'ordi réfléchit.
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
      for (int i = 0; i < 9; i++) m_age[i] += dt;
    }
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.changed) buildMenu();
        if (r.action == kActPlay) {
          m_score[0] = m_score[1] = m_score[2] = 0;
          newRound();
        } else if (in.pressed(Key::Back) && !r.consumedBack) {
          finish(shell);
        }
        return true;
      }
      case State::Playing: {
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        bool botTurn = m_mode == 0 && m_turn == 2;
        if (!botTurn) {
          int x = m_cursor % 3, y = m_cursor / 3;
          if (in.pressed(Key::Left)) x = (x + 2) % 3;
          if (in.pressed(Key::Right)) x = (x + 1) % 3;
          if (in.pressed(Key::Up)) y = (y + 2) % 3;
          if (in.pressed(Key::Down)) y = (y + 1) % 3;
          m_cursor = y * 3 + x;
          // Pavé numérique : la disposition des touches 1 à 9.
          static const Key kPad[9] = {Key::Seven, Key::Eight, Key::Nine, Key::Four, Key::Five,
                                      Key::Six,   Key::One,   Key::Two,  Key::Three};
          for (int i = 0; i < 9; i++) {
            if (in.pressed(kPad[i])) {
              m_cursor = i;
              play(i);
            }
          }
          if (in.confirm()) play(m_cursor);
        } else {
          m_botMs += dt;
          if (m_botMs > 420.0f) play(botMove());
        }
        break;
      }
      case State::Paused:
        if (in.confirm()) {
          m_state = State::Playing;
        } else if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
        }
        break;
      case State::Over:
        if (m_stateMs > 500.0f && in.confirm()) newRound();
        if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
        }
        break;
    }
    m_curX.target = (float)(m_cursor % 3);
    m_curY.target = (float)(m_cursor / 3);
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
    // Plateau.
    drawGlass(c, p, kX - 10, kY - 10, kCell * 3 + 20, kCell * 3 + 20, 18);
    for (int k = 1; k < 3; k++) {
      c.fillCapsule(kX + k * kCell, kY + 6, kX + k * kCell, kY + kCell * 3 - 6, 2.0f, p.text, 160);
      c.fillCapsule(kX + 6, kY + k * kCell, kX + kCell * 3 - 6, kY + k * kCell, 2.0f, p.text, 160);
    }
    for (int i = 0; i < 9; i++) {
      if (!m_board[i]) continue;
      float cx = kX + (i % 3 + 0.5f) * kCell, cy = kY + (i / 3 + 0.5f) * kCell;
      float t = saturate(m_age[i] / 260.0f);
      bool glow = m_winLine >= 0 && (kLines[m_winLine][0] == i || kLines[m_winLine][1] == i || kLines[m_winLine][2] == i);
      drawMark(c, m_board[i], cx, cy, t, glow);
    }
    if (m_state == State::Playing && !(m_mode == 0 && m_turn == 2)) {
      float x = kX + m_curX.value * kCell, y = kY + m_curY.value * kCell;
      c.strokeRoundRect(x + 5, y + 5, kCell - 10, kCell - 10, 10, 2.0f, m_turn == 1 ? kXColor : kOColor,
                        alpha(0.6f + 0.3f * fsin(m_time * 0.007f)));
    }
    if (m_winLine >= 0) {
      float t = easeOutCubic(saturate(m_stateMs / 350.0f));
      int a = kLines[m_winLine][0], b = kLines[m_winLine][2];
      float ax = kX + (a % 3 + 0.5f) * kCell, ay = kY + (a / 3 + 0.5f) * kCell;
      float bx = kX + (b % 3 + 0.5f) * kCell, by = kY + (b / 3 + 0.5f) * kCell;
      c.fillCapsule(ax, ay, lerp(ax, bx, t), lerp(ay, by, t), 3.0f, 0xFFFF, 230);
    }
    // Score.
    const char* names[2] = {m_mode == 0 ? "Vous" : "Joueur X", m_mode == 0 ? "Ordi" : "Joueur O"};
    for (int k = 0; k < 2; k++) {
      float x = k == 0 ? 8 : 246, y = 60;
      drawGlass(c, p, x, y, 66, 70, 12);
      if (m_state == State::Playing && m_turn == k + 1) c.strokeRoundRect(x, y, 66, 70, 12, 2.0f, k ? kOColor : kXColor);
      drawMark(c, k + 1, x + 33, y + 22, 1.0f, false, 0.45f);
      c.drawTextCentered(names[k], (int)x + 33, (int)y + 40, 1, p.textDim);
      char s[8];
      char* q = s;
      mgAppendInt(q, m_score[k]);
      *q = 0;
      c.drawTextCentered(s, (int)x + 33, (int)y + 52, 1, p.text);
    }
    char nul[16];
    char* q = nul;
    mgAppend(q, "Nulles : ");
    mgAppendInt(q, m_score[2]);
    *q = 0;
    c.drawTextCentered(nul, 160, 228, 1, p.textDim);
    if (m_state == State::Paused) drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    if (m_state == State::Over) {
      const char* title = m_winner == 0 ? "Match nul" : (m_mode == 0 ? (m_winner == 1 ? "Gagné !" : "Perdu...")
                                                                   : (m_winner == 1 ? "X gagne !" : "O gagne !"));
      float o = saturate((m_stateMs - 350.0f) / 250.0f);
      drawCard(c, p, o, title, "OK : manche suivante", "Retour : menu", 160, 120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kCell = 56, kX = 160 - kCell * 3 / 2, kY = 30;

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Mode", &m_data->tttMode, kModes, 2);
    if (m_data->tttMode == 0) m_items[n++] = SettingItem::choice("Niveau", &m_data->tttLevel, kLevels, 3);
    char* q = m_statsText;
    mgAppend(q, "Contre l'ordi : ");
    mgAppendInt(q, m_data->ttt.wins);
    mgAppend(q, " V · ");
    mgAppendInt(q, m_data->ttt.draws);
    mgAppend(q, " N · ");
    mgAppendInt(q, m_data->ttt.losses);
    mgAppend(q, " D");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void newRound() {
    m_mode = clamp(m_data->tttMode, 0, 1);
    m_level = clamp(m_data->tttLevel, 0, 2);
    for (int i = 0; i < 9; i++) {
      m_board[i] = 0;
      m_age[i] = 0;
    }
    m_turn = m_starter;
    m_starter = 3 - m_starter;  // on alterne qui commence
    m_cursor = 4;
    m_winLine = -1;
    m_winner = 0;
    m_botMs = 0;
    m_state = State::Playing;
    m_stateMs = 0;
  }

  int lineWinner(const uint8_t* b, int* line = nullptr) const {
    for (int k = 0; k < 8; k++) {
      int v = b[kLines[k][0]];
      if (v && v == b[kLines[k][1]] && v == b[kLines[k][2]]) {
        if (line) *line = k;
        return v;
      }
    }
    return 0;
  }

  int minimax(uint8_t* b, int player, int depth) const {
    int w = lineWinner(b);
    if (w) return w == 2 ? 10 - depth : depth - 10;
    bool any = false;
    int best = player == 2 ? -100 : 100;
    for (int i = 0; i < 9; i++) {
      if (b[i]) continue;
      any = true;
      b[i] = (uint8_t)player;
      int s = minimax(b, 3 - player, depth + 1);
      b[i] = 0;
      best = player == 2 ? max(best, s) : min(best, s);
    }
    return any ? best : 0;
  }

  int botMove() {
    int free[9], n = 0;
    for (int i = 0; i < 9; i++) {
      if (!m_board[i]) free[n++] = i;
    }
    bool perfect = m_level == 2 || (m_level == 1 && mgRandom() % 100 < 65) || (m_level == 0 && mgRandom() % 100 < 25);
    if (!perfect) return free[mgRandom() % (uint32_t)n];
    uint8_t b[9];
    for (int i = 0; i < 9; i++) b[i] = m_board[i];
    int bestScore = -1000, choices[9], k = 0;
    for (int j = 0; j < n; j++) {
      b[free[j]] = 2;
      int s = minimax(b, 1, 1);
      b[free[j]] = 0;
      if (s > bestScore) {
        bestScore = s;
        k = 0;
      }
      if (s == bestScore) choices[k++] = free[j];
    }
    return choices[mgRandom() % (uint32_t)k];
  }

  void play(int i) {
    if (m_board[i] || m_state != State::Playing) return;
    m_board[i] = (uint8_t)m_turn;
    m_age[i] = 0;
    m_botMs = 0;
    int line = -1;
    int w = lineWinner(m_board, &line);
    bool full = true;
    for (int k = 0; k < 9; k++) full &= m_board[k] != 0;
    if (w || full) {
      m_winner = w;
      m_winLine = line;
      m_score[w ? w - 1 : 2]++;
      if (m_mode == 0) {
        if (!w) {
          m_data->ttt.draws++;
        } else if (w == 1) {
          m_data->ttt.wins++;
        } else {
          m_data->ttt.losses++;
        }
      }
      m_state = State::Over;
      m_stateMs = 0;
      return;
    }
    m_turn = 3 - m_turn;
  }

  void drawMark(Canvas& c, int who, float cx, float cy, float t, bool glow, float scale = 1.0f) const {
    float r = kCell * 0.3f * scale;
    if (glow) c.fillCircle(cx, cy, r + 8, 0xFFFF, 60);
    if (who == 1) {
      float k1 = easeOutCubic(saturate(t * 2.0f)), k2 = easeOutCubic(saturate(t * 2.0f - 1.0f));
      c.fillCapsule(cx - r, cy - r, cx - r + 2 * r * k1, cy - r + 2 * r * k1, 4.0f * scale + 0.5f, kXColor);
      if (k2 > 0) c.fillCapsule(cx + r, cy - r, cx + r - 2 * r * k2, cy - r + 2 * r * k2, 4.0f * scale + 0.5f, kXColor);
    } else {
      float k = easeOutBack(t);
      c.strokeCircle(cx, cy, r * k, 7.0f * scale + 0.5f, kOColor);
    }
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_botMs = 0;
  SettingItem m_items[5];
  SettingsList m_menu;
  char m_statsText[48] = {};
  int m_mode = 0, m_level = 1;
  uint8_t m_board[9] = {};
  float m_age[9] = {};
  int m_turn = 1, m_starter = 1, m_cursor = 4;
  int m_winLine = -1, m_winner = 0;
  int m_score[3] = {0, 0, 0};
  Spring m_curX, m_curY;
};

}  // namespace

void iconTicTacToe(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Grille et trois coups, chacun au centre de sa case.
  float cell = s * 0.28f, len = cell * 1.45f, w = s * 0.035f;
  for (int k = -1; k <= 1; k += 2) {
    float o = k * cell / 2;
    c.fillCapsule(cx + o, cy - len, cx + o, cy + len, w, 0xFFFF, a);
    c.fillCapsule(cx - len, cy + o, cx + len, cy + o, w, 0xFFFF, a);
  }
  float r = cell * 0.3f;
  auto cross = [&](float x, float y) {
    c.fillCapsule(x - r, y - r, x + r, y + r, w * 1.2f, kXColor, a);
    c.fillCapsule(x + r, y - r, x - r, y + r, w * 1.2f, kXColor, a);
  };
  cross(cx - cell, cy - cell);
  c.strokeCircle(cx, cy, r * 1.05f, w * 1.3f, kOColor, a);
  cross(cx + cell, cy + cell);
  c.strokeCircle(cx + cell, cy - cell, r * 1.05f, w * 1.3f, kOColor, a);
}

App* createTicTacToe(void* m) {
  static_assert(sizeof(TicTacToeGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) TicTacToeGame();
}

}  // namespace lw
