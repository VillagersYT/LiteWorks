// Sudoku : grilles générées à solution unique (génération répartie sur
// plusieurs images), 3 niveaux, notes, erreurs visibles au choix, indice,
// chrono et meilleurs temps.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kLevels[] = {"Facile", "Moyen", "Difficile"};
const int kTargetGivens[3] = {38, 31, 25};
enum { kActPlay = 1, kActResume };

// Solveur à masques : compte les solutions (jusqu'à `limit`).
struct Solver {
  uint8_t cell[81];
  uint16_t row[9], col[9], box[9];
  int count, limit;
  uint8_t* out;  // première solution trouvée (facultatif)

  void load(const uint8_t* g) {
    for (int i = 0; i < 9; i++) row[i] = col[i] = box[i] = 0;
    for (int i = 0; i < 81; i++) {
      cell[i] = g[i];
      if (g[i]) place(i, g[i]);
    }
  }
  void place(int i, int v) {
    uint16_t b = (uint16_t)(1u << v);
    row[i / 9] |= b;
    col[i % 9] |= b;
    box[(i / 27) * 3 + (i % 9) / 3] |= b;
  }
  void remove(int i, int v) {
    uint16_t b = (uint16_t)~(1u << v);
    row[i / 9] &= b;
    col[i % 9] &= b;
    box[(i / 27) * 3 + (i % 9) / 3] &= b;
  }
  uint16_t candidates(int i) const {
    return (uint16_t)(~(row[i / 9] | col[i % 9] | box[(i / 27) * 3 + (i % 9) / 3]) & 0x3FE);
  }
  // shuffle : ordre des chiffres au hasard (pour remplir une grille).
  void solve(bool shuffle) {
    if (count >= limit) return;
    int best = -1, bestN = 10;
    uint16_t bestMask = 0;
    for (int i = 0; i < 81; i++) {
      if (cell[i]) continue;
      uint16_t m = candidates(i);
      int n = __builtin_popcount(m);
      if (n < bestN) {
        best = i;
        bestN = n;
        bestMask = m;
        if (n <= 1) break;
      }
    }
    if (best < 0) {
      if (count == 0 && out) {
        for (int i = 0; i < 81; i++) out[i] = cell[i];
      }
      count++;
      return;
    }
    if (bestN == 0) return;
    uint8_t digits[9];
    int n = 0;
    for (int v = 1; v <= 9; v++) {
      if (bestMask & (1u << v)) digits[n++] = (uint8_t)v;
    }
    if (shuffle) {
      for (int k = n - 1; k > 0; k--) {
        int j = (int)(mgRandom() % (uint32_t)(k + 1));
        uint8_t t = digits[k];
        digits[k] = digits[j];
        digits[j] = t;
      }
    }
    for (int k = 0; k < n && count < limit; k++) {
      cell[best] = (uint8_t)digits[k];
      place(best, digits[k]);
      solve(shuffle);
      remove(best, digits[k]);
      cell[best] = 0;
    }
  }
};

class SudokuGame final : public MiniGame {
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
    bool redraw = in.any() || m_stateMs < 500.0f;
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.changed) buildMenu();
        if (r.action == kActPlay) {
          startGeneration();
        } else if (r.action == kActResume) {
          m_state = State::Playing;
          m_stateMs = 0;
        } else if (in.pressed(Key::Back) && !r.consumedBack) {
          finish(shell);
        }
        return true;
      }
      case State::Generating:
        generateStep();
        return true;
      case State::Playing:
        updatePlay(in, dt);
        if ((int)(m_elapsed / 1000.0f) != (int)((m_elapsed - dt) / 1000.0f)) redraw = true;
        break;
      case State::Paused:
        // Retour : menu (« Continuer la grille » y reprend la partie).
        if (in.confirm()) {
          m_state = State::Playing;
          m_stateMs = 500.0f;
        } else if (in.pressed(Key::Back)) {
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        break;
      case State::Won:
        if (m_stateMs > 400.0f && in.confirm()) startGeneration();
        if (in.pressed(Key::Back)) {
          m_inGame = false;
          m_state = State::Menu;
          m_stateMs = 0;
          buildMenu();
        }
        redraw = true;
        break;
    }
    m_curX.target = (float)(m_cursor % 9);
    m_curY.target = (float)(m_cursor / 9);
    if (m_curX.step(dt * 0.001f)) redraw = true;
    if (m_curY.step(dt * 0.001f)) redraw = true;
    return redraw;
  }

  void draw(Canvas& c, const Palette& p) const override {
    drawBackdrop(c, p);
    if (m_state == State::Menu) {
      float intro = easeOutCubic(m_stateMs / 400.0f);
      drawMenuTitle(c, p, intro);
      m_menu.draw(c, p, intro);
      return;
    }
    if (m_state == State::Generating) {
      c.drawTextCentered("Création de la grille...", 160, 112, 1, p.text);
      float w = 120.0f * saturate((float)m_removeIndex / 81.0f);
      c.fillRoundRect(100, 128, 120, 6, 3, p.textDim, 60);
      c.fillRoundRect(100, 128, w, 6, 3, p.accent);
      return;
    }
    drawGrid(c, p);
    drawPanel(c, p);
    if (m_state == State::Paused) drawPauseCard(c, p, saturate(m_stateMs / 180.0f), 116, 120);
    if (m_state == State::Won) {
      char line[40];
      char* q = line;
      mgAppend(q, "Temps : ");
      mgAppendTenths(q, (int)(m_elapsed / 100.0f));
      if (m_record) mgAppend(q, "  Record !");
      *q = 0;
      drawCard(c, p, saturate(m_stateMs / 260.0f), "Grille résolue !", line, "OK : nouvelle grille  Retour : menu",
               116, 120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Generating, Playing, Paused, Won };
  static constexpr int kCell = 24, kX = 8, kY = 12;

  void buildMenu() {
    int n = 0;
    if (m_inGame) m_items[n++] = SettingItem::button("Continuer la grille", kActResume);
    m_items[n++] = SettingItem::button("Nouvelle grille", kActPlay);
    m_items[n++] = SettingItem::choice("Niveau", &m_data->sudokuLevel, kLevels, 3);
    m_items[n++] = SettingItem::toggle("Erreurs visibles", &m_data->sudokuErrors);
    int lv = clamp(m_data->sudokuLevel, 0, 2);
    char* q = m_bestText;
    mgAppend(q, "Record : ");
    if (m_data->sudokuBest[lv] > 0) {
      mgAppendTenths(q, m_data->sudokuBest[lv]);
    } else {
      mgAppend(q, "aucun");
    }
    mgAppend(q, " · ");
    mgAppendInt(q, m_data->sudokuSolved[lv]);
    mgAppend(q, " résolues");
    *q = 0;
    m_items[n++] = SettingItem::header(m_bestText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void startGeneration() {
    m_level = clamp(m_data->sudokuLevel, 0, 2);
    // Grille pleine au hasard.
    Solver s;
    uint8_t empty[81] = {};
    s.load(empty);
    s.count = 0;
    s.limit = 1;
    s.out = m_solution;
    s.solve(true);
    for (int i = 0; i < 81; i++) {
      m_grid[i] = m_solution[i];
      m_given[i] = 1;
      m_notes[i] = 0;
      m_order[i] = (uint8_t)i;
    }
    for (int k = 80; k > 0; k--) {
      int j = (int)(mgRandom() % (uint32_t)(k + 1));
      uint8_t t = m_order[k];
      m_order[k] = m_order[j];
      m_order[j] = t;
    }
    m_removeIndex = 0;
    m_givens = 81;
    m_state = State::Generating;
    m_stateMs = 0;
  }

  // Retire quelques cases par image, tant que la solution reste unique.
  void generateStep() {
    for (int k = 0; k < 5 && m_removeIndex < 81 && m_givens > kTargetGivens[m_level]; k++) {
      int i = m_order[m_removeIndex++];
      uint8_t v = m_grid[i];
      m_grid[i] = 0;
      Solver s;
      s.load(m_grid);
      s.count = 0;
      s.limit = 2;
      s.out = nullptr;
      s.solve(false);
      if (s.count != 1) {
        m_grid[i] = v;
      } else {
        m_givens--;
      }
    }
    if (m_removeIndex >= 81 || m_givens <= kTargetGivens[m_level]) {
      for (int i = 0; i < 81; i++) m_given[i] = m_grid[i] != 0;
      m_cursor = 40;
      m_curX.snap(4);
      m_curY.snap(4);
      m_elapsed = 0;
      m_notesMode = false;
      m_hints = 0;
      m_record = false;
      m_inGame = true;
      m_state = State::Playing;
      m_stateMs = 0;
    }
  }

  void setValue(int v) {
    int i = m_cursor;
    if (m_given[i]) return;
    if (m_notesMode && v) {
      if (!m_grid[i]) m_notes[i] ^= (uint16_t)(1u << v);
      return;
    }
    m_grid[i] = (uint8_t)v;
    if (v) {
      // Retire ce chiffre des notes de la ligne, de la colonne et du carré.
      for (int k = 0; k < 81; k++) {
        bool same = k / 9 == i / 9 || k % 9 == i % 9 || ((k / 27) == (i / 27) && (k % 9) / 3 == (i % 9) / 3);
        if (same) m_notes[k] &= (uint16_t)~(1u << v);
      }
    }
    checkWin();
  }

  void checkWin() {
    for (int i = 0; i < 81; i++) {
      if (m_grid[i] != m_solution[i]) return;
    }
    m_state = State::Won;
    m_stateMs = 0;
    m_inGame = false;
    m_data->sudokuSolved[m_level]++;
    int tenths = max(1, (int)(m_elapsed / 100.0f));
    if (m_hints == 0 && (m_data->sudokuBest[m_level] == 0 || tenths < m_data->sudokuBest[m_level])) {
      m_data->sudokuBest[m_level] = tenths;
      m_record = true;
    }
  }

  void hint() {
    // Corrige la case du curseur si elle est vide ou fausse, sinon une autre.
    int target = -1;
    if (!m_given[m_cursor] && m_grid[m_cursor] != m_solution[m_cursor]) target = m_cursor;
    for (int i = 0; i < 81 && target < 0; i++) {
      int k = (m_cursor + i) % 81;
      if (m_grid[k] != m_solution[k]) target = k;
    }
    if (target < 0) return;
    m_hints++;
    m_cursor = target;
    bool notes = m_notesMode;
    m_notesMode = false;
    setValue(m_solution[target]);
    m_notesMode = notes;
  }

  void updatePlay(const Input& in, float dt) {
    m_elapsed += dt;
    if (in.pressed(Key::Back)) {
      pause();
      return;
    }
    int x = m_cursor % 9, y = m_cursor / 9;
    if (in.pressed(Key::Left)) x = (x + 8) % 9;
    if (in.pressed(Key::Right)) x = (x + 1) % 9;
    if (in.pressed(Key::Up)) y = (y + 8) % 9;
    if (in.pressed(Key::Down)) y = (y + 1) % 9;
    m_cursor = y * 9 + x;
    static const Key kDigits[10] = {Key::Zero, Key::One, Key::Two,   Key::Three, Key::Four,
                                    Key::Five, Key::Six, Key::Seven, Key::Eight, Key::Nine};
    for (int v = 0; v <= 9; v++) {
      if (in.pressed(kDigits[v])) setValue(v);
    }
    if (in.pressed(Key::Backspace)) {
      bool notes = m_notesMode;
      m_notesMode = false;
      if (!m_given[m_cursor]) {
        if (m_grid[m_cursor]) {
          setValue(0);
        } else {
          m_notes[m_cursor] = 0;
        }
      }
      m_notesMode = notes;
    }
    if (in.pressed(Key::Exe) || in.pressed(Key::OK)) m_notesMode = !m_notesMode;
    if (in.pressed(Key::Toolbox)) hint();
  }

  void drawGrid(Canvas& c, const Palette&) const {
    const int size = kCell * 9;
    c.fillRoundRect(kX - 3, kY - 3, size + 6, size + 6, 6, toColor(0x1E1B2E));
    int cur = m_cursor, cv = m_grid[cur];
    Color base = toColor(0xF7F5FB), soft = toColor(0xE6E0F5), same = toColor(0xC9B8F2);
    for (int y = 0; y < 9; y++) {
      int py = kY + y * kCell;
      if (!c.intersects(kX, py, size, kCell)) continue;
      for (int x = 0; x < 9; x++) {
        int i = y * 9 + x, px = kX + x * kCell;
        bool related = x == cur % 9 || y == cur / 9 || (y / 3 == cur / 27 && x / 3 == (cur % 9) / 3);
        Color bg = base;
        if (related) bg = soft;
        if (cv && m_grid[i] == cv) bg = same;
        c.fillRect(px + 1, py + 1, kCell - 1, kCell - 1, bg);
        int v = m_grid[i];
        if (v) {
          char d[2] = {(char)('0' + v), 0};
          Color ink = m_given[i] ? toColor(0x1E1B2E) : toColor(0x6D28D9);
          if (!m_given[i] && m_data->sudokuErrors && v != m_solution[i]) ink = toColor(0xDC2626);
          c.drawTextCentered(d, px + kCell / 2 + 1, py + 5, 2, ink);
        } else if (m_notes[i]) {
          for (int n = 1; n <= 9; n++) {
            if (!(m_notes[i] & (1u << n))) continue;
            char d[2] = {(char)('0' + n), 0};
            int nx = px + 2 + ((n - 1) % 3) * 7, ny = py + 1 + ((n - 1) / 3) * 7;
            c.drawText(d, nx + 1, ny, 1, toColor(0x7C6F99));
          }
        }
      }
    }
    // Traits épais des carrés 3x3.
    for (int k = 0; k <= 9; k += 3) {
      c.fillRect(kX + k * kCell - 1, kY - 1, 2, size + 2, toColor(0x1E1B2E));
      c.fillRect(kX - 1, kY + k * kCell - 1, size + 2, 2, toColor(0x1E1B2E));
    }
    if (m_state == State::Playing) {
      float x = kX + m_curX.value * kCell, y = kY + m_curY.value * kCell;
      Color col = m_notesMode ? toColor(0xF59E0B) : toColor(0x7C3AED);
      c.strokeRoundRect(x - 0.5f, y - 0.5f, kCell + 2, kCell + 2, 4, 2.5f, col);
    }
  }

  void drawPanel(Canvas& c, const Palette& p) const {
    const int x = 232, w = 82;
    if (!c.intersects(x, 0, w + 8, kScreenHeight)) return;
    drawGlass(c, p, x, 12, w, 52, 10);
    c.drawTextCentered(kLevels[m_level], x + w / 2, 18, 1, p.textDim);
    char t[16];
    char* q = t;
    int s = (int)(m_elapsed / 1000.0f);
    mgAppendInt(q, s / 60);
    *q++ = ':';
    *q++ = (char)('0' + (s % 60) / 10);
    *q++ = (char)('0' + s % 10);
    *q = 0;
    c.drawTextCentered(t, x + w / 2, 34, 2, p.text);
    // Chiffres restants (un chiffre placé 9 fois s'efface).
    drawGlass(c, p, x, 70, w, 72, 10);
    for (int v = 1; v <= 9; v++) {
      int n = 0;
      for (int i = 0; i < 81; i++) n += m_grid[i] == v;
      char d[2] = {(char)('0' + v), 0};
      int dx = x + 14 + ((v - 1) % 3) * 27, dy = 76 + ((v - 1) / 3) * 22;
      c.drawTextCentered(d, dx, dy, 2, n >= 9 ? p.textDim : p.text, n >= 9 ? 70 : 255);
    }
    drawGlass(c, p, x, 148, w, 80, 10);
    c.fillRoundRect(x + 6, 154, w - 12, 16, 8, m_notesMode ? toColor(0xF59E0B) : p.surface, 220);
    c.drawTextCentered(m_notesMode ? "Notes" : "Chiffres", x + w / 2, 158, 1, m_notesMode ? 0x0000 : p.text);
    c.drawText("OK : mode", x + 6, 178, 1, p.textDim);
    c.drawText("Suppr : effacer", x + 6, 192, 1, p.textDim);
    c.drawText("Outils : indice", x + 6, 206, 1, p.textDim);
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_elapsed = 0;
  SettingItem m_items[6];
  SettingsList m_menu;
  char m_bestText[48] = {};
  int m_level = 0;
  uint8_t m_solution[81], m_grid[81], m_given[81], m_order[81];
  uint16_t m_notes[81];
  int m_removeIndex = 0, m_givens = 81;
  int m_cursor = 40;
  Spring m_curX, m_curY;
  bool m_notesMode = false, m_inGame = false, m_record = false;
  int m_hints = 0;
};

}  // namespace

void iconSudoku(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Grille 3x3 blanche, traits fins, une case surlignée ; chiffres centrés
  // dans leur case (des points quand l'icône est petite).
  float cell = s * 0.29f, half = cell * 1.5f;
  float x0 = cx - half, y0 = cy - half;
  Color line = toColor(0xC4B5FD), ink = toColor(0x4C1D95);
  c.fillRoundRect(x0 - 2, y0 - 2, cell * 3 + 4, cell * 3 + 4, s * 0.08f, 0xFFFF, a);
  c.fillRect((int)(x0 + cell), (int)(y0 + cell), (int)cell, (int)cell, toColor(0xEDE9FE), a);
  for (int k = 1; k <= 2; k++) {
    c.fillRect((int)(x0 + k * cell), (int)y0, 1, (int)(cell * 3), line, a);
    c.fillRect((int)x0, (int)(y0 + k * cell), (int)(cell * 3), 1, line, a);
  }
  static const char* const kD[9] = {"5", "", "3", "", "7", "", "1", "", "9"};
  for (int i = 0; i < 9; i++) {
    if (!*kD[i]) continue;
    float x = x0 + (i % 3 + 0.5f) * cell + 0.5f, y = y0 + (i / 3 + 0.5f) * cell + 0.5f;
    if (cell >= 10) {
      c.drawTextCentered(kD[i], (int)(x + 0.5f), (int)(y - 3.5f * 1 + 0.5f), 1, i == 4 ? toColor(0x7C3AED) : ink, a);
    } else {
      c.fillCircle(x, y, cell * 0.18f, ink, a);
    }
  }
}

App* createSudoku(void* m) {
  static_assert(sizeof(SudokuGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) SudokuGame();
}

}  // namespace lw
