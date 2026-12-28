// Code secret : trouver une combinaison de 4 couleurs en 10 essais. Après
// chaque essai : pions pleins = bien placés, anneaux = bonne couleur mal
// placée. Chaque couleur porte aussi un symbole (lisible sans les couleurs).
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kLevels[] = {"6 couleurs", "7 couleurs", "8 couleurs"};
const Rgb kColors[8] = {0xEF4444, 0x3B82F6, 0x22C55E, 0xFACC15, 0xA855F7, 0xF97316, 0x06B6D4, 0xF472B6};
enum { kActPlay = 1 };
constexpr int kSlots = 4, kTries = 10;

// Pion : disque coloré + symbole sombre (point, barre, croix, plus, anneau,
// carré, deux points, chevron).
void drawPeg(Canvas& c, float cx, float cy, float r, int color, uint8_t a) {
  if (color < 0) {
    c.strokeCircle(cx, cy, r - 1, 1.2f, 0xFFFF, (uint8_t)(a * 0.35f));
    return;
  }
  c.fillCircle(cx, cy + 1, r, 0x0000, (uint8_t)(a * 0.3f));
  c.fillCircle(cx, cy, r, toColor(kColors[color]), a);
  c.fillCircle(cx - r * 0.3f, cy - r * 0.35f, r * 0.32f, 0xFFFF, (uint8_t)(a * 0.35f));
  Color ink = toColor(0x111827);
  uint8_t ia = (uint8_t)(a * 0.8f);
  float s = r * 0.45f, t = max(1.0f, r * 0.13f);
  switch (color) {
    case 0: c.fillCircle(cx, cy, r * 0.22f, ink, ia); break;
    case 1: c.fillCapsule(cx - s, cy, cx + s, cy, t, ink, ia); break;
    case 2:
      c.fillCapsule(cx - s, cy - s, cx + s, cy + s, t, ink, ia);
      c.fillCapsule(cx - s, cy + s, cx + s, cy - s, t, ink, ia);
      break;
    case 3:
      c.fillCapsule(cx - s, cy, cx + s, cy, t, ink, ia);
      c.fillCapsule(cx, cy - s, cx, cy + s, t, ink, ia);
      break;
    case 4: c.strokeCircle(cx, cy, s, t * 1.6f, ink, ia); break;
    case 5: c.fillRoundRect(cx - s * 0.8f, cy - s * 0.8f, s * 1.6f, s * 1.6f, 1, ink, ia); break;
    case 6:
      c.fillCircle(cx - s * 0.6f, cy, r * 0.17f, ink, ia);
      c.fillCircle(cx + s * 0.6f, cy, r * 0.17f, ink, ia);
      break;
    default:
      c.fillCapsule(cx - s, cy + s * 0.5f, cx, cy - s * 0.5f, t, ink, ia);
      c.fillCapsule(cx, cy - s * 0.5f, cx + s, cy + s * 0.5f, t, ink, ia);
      break;
  }
}

class CodeGame final : public MiniGame {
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
      m_rowMs += dt;
      if (m_shakeMs > 0) m_shakeMs -= dt;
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
        handlePlay(in);
        break;
      case State::Paused:
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Over:
        if (m_stateMs > 900.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    m_curX.target = (float)m_slot;
    m_curX.step(dt * 0.001f);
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
      if (m_won) {
        mgAppend(q, "Trouvé en ");
        mgAppendInt(q, m_row + 1);
        mgAppend(q, m_row ? " essais" : " essai");
        if (m_record) mgAppend(q, " · Record !");
      } else {
        mgAppend(q, "Le code est dévoilé à droite");
      }
      *q = 0;
      drawCard(c, p, saturate((m_stateMs - 600.0f) / 250.0f), m_won ? "Bravo !" : "Perdu...", line,
               "OK : rejouer  Retour : menu", 112, 120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kRowH = 21, kBoardX = 8, kBoardY = 8, kBoardW = 196;
  static constexpr int kPegX = 44, kPegGap = 26;

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Difficulté", &m_data2->codeLevel, kLevels, 3);
    m_items[n++] = SettingItem::toggle("Couleurs répétées", &m_data2->codeRepeat);
    int lv = clamp(m_data2->codeLevel, 0, 2);
    char* q = m_statsText;
    mgAppend(q, "Record : ");
    if (m_data2->codeBest[lv] > 0) {
      mgAppendInt(q, m_data2->codeBest[lv]);
      mgAppend(q, " essais");
    } else {
      mgAppend(q, "aucun");
    }
    mgAppend(q, " · ");
    mgAppendInt(q, m_data2->codeWon);
    mgAppend(q, "/");
    mgAppendInt(q, m_data2->codePlayed);
    mgAppend(q, " trouvés");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void newGame() {
    m_level = clamp(m_data2->codeLevel, 0, 2);
    m_colors = 6 + m_level;
    bool repeat = m_data2->codeRepeat != 0;
    for (int i = 0; i < kSlots; i++) {
      int v;
      bool again;
      do {
        v = (int)(mgRandom() % (uint32_t)m_colors);
        again = false;
        for (int j = 0; j < i && !repeat; j++) again |= m_secret[j] == v;
      } while (again);
      m_secret[i] = (int8_t)v;
    }
    for (int r = 0; r < kTries; r++) {
      for (int i = 0; i < kSlots; i++) m_guess[r][i] = -1;
      m_black[r] = m_white[r] = 0;
    }
    m_row = 0;
    m_slot = 0;
    m_curX.snap(0);
    m_rowMs = 0;
    m_won = m_record = false;
    m_data2->codePlayed++;
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void handlePlay(const Input& in) {
    int8_t* g = m_guess[m_row];
    if (in.pressed(Key::Left)) m_slot = (m_slot + kSlots - 1) % kSlots;
    if (in.pressed(Key::Right)) m_slot = (m_slot + 1) % kSlots;
    if (in.pressed(Key::Up)) g[m_slot] = (int8_t)(g[m_slot] < 0 ? 0 : (g[m_slot] + 1) % m_colors);
    if (in.pressed(Key::Down)) g[m_slot] = (int8_t)(g[m_slot] <= 0 ? m_colors - 1 : g[m_slot] - 1);
    if (in.pressed(Key::Backspace)) {
      g[m_slot] = -1;
      if (m_slot > 0) m_slot--;
    }
    static const Key kDigits[8] = {Key::One, Key::Two, Key::Three, Key::Four,
                                   Key::Five, Key::Six, Key::Seven, Key::Eight};
    for (int k = 0; k < m_colors; k++) {
      if (in.pressed(kDigits[k])) {
        g[m_slot] = (int8_t)k;
        if (m_slot < kSlots - 1) m_slot++;
      }
    }
    // Essai précédent recopié (touche Ans), pour ne changer que quelques pions.
    if (in.pressed(Key::Ans) && m_row > 0) {
      for (int i = 0; i < kSlots; i++) g[i] = m_guess[m_row - 1][i];
    }
    if (in.confirm()) submit();
  }

  void submit() {
    int8_t* g = m_guess[m_row];
    for (int i = 0; i < kSlots; i++) {
      if (g[i] < 0) {
        m_slot = i;
        m_shakeMs = 300;
        return;
      }
    }
    int black = 0, white = 0, countS[8] = {}, countG[8] = {};
    for (int i = 0; i < kSlots; i++) {
      if (g[i] == m_secret[i]) {
        black++;
      } else {
        countS[m_secret[i]]++;
        countG[g[i]]++;
      }
    }
    for (int k = 0; k < 8; k++) white += min(countS[k], countG[k]);
    m_black[m_row] = (uint8_t)black;
    m_white[m_row] = (uint8_t)white;
    m_rowMs = 0;
    if (black == kSlots || m_row == kTries - 1) {
      m_won = black == kSlots;
      if (m_won) {
        m_data2->codeWon++;
        int& best = m_data2->codeBest[m_level];
        if (best == 0 || m_row + 1 < best) {
          best = m_row + 1;
          m_record = true;
        }
      }
      m_state = State::Over;
      m_stateMs = 0;
      return;
    }
    m_row++;
    m_slot = 0;
    m_curX.snap(0);
  }

  void drawBoard(Canvas& c, const Palette& p) const {
    drawGlass(c, p, kBoardX, kBoardY, kBoardW, kRowH * kTries + 14, 14);
    for (int r = 0; r < kTries; r++) {
      float y = kBoardY + 7 + r * kRowH;
      if (!c.intersects(kBoardX, (int)y, kBoardW, kRowH)) continue;
      bool current = m_state != State::Over && r == m_row;
      bool done = r < m_row || (m_state == State::Over && r == m_row);
      if (current) {
        float shake = m_shakeMs > 0 ? fsin(m_shakeMs * 0.08f) * 3.0f * (m_shakeMs / 300.0f) : 0;
        c.fillRoundRect(kBoardX + 4 + shake, y, kBoardW - 8, kRowH - 1, 9, p.accent, 50);
      }
      char num[4];
      char* q = num;
      mgAppendInt(q, r + 1);
      *q = 0;
      c.drawTextRight(num, kBoardX + 24, (int)y + 7, 1, current ? p.text : p.textDim);
      for (int i = 0; i < kSlots; i++) {
        float cx = kBoardX + kPegX + i * kPegGap, cy = y + kRowH * 0.5f - 0.5f;
        int col = m_guess[r][i];
        if (r > m_row) {
          c.fillCircle(cx, cy, 2, p.textDim, 90);
        } else {
          drawPeg(c, cx, cy, 8, col, 255);
        }
      }
      if (current && m_state == State::Playing) {
        float cx = kBoardX + kPegX + m_curX.value * kPegGap, cy = y + kRowH * 0.5f - 0.5f;
        c.strokeCircle(cx, cy, 10.5f, 1.8f, 0xFFFF, alpha(0.65f + 0.35f * fsin(m_time * 0.008f)));
      }
      if (done) {
        // Indices : 2x2 petits pions qui apparaissent un à un.
        float fx = kBoardX + 156, fy = y + 4;
        bool fresh = r == m_row;
        for (int k = 0; k < kSlots; k++) {
          float px = fx + (k % 2) * 11, py = fy + (k / 2) * 11 + 1;
          float t = fresh ? saturate((m_rowMs - k * 110.0f) / 160.0f) : 1.0f;
          if (k < m_black[r]) {
            c.fillCircle(px, py, 4.0f * easeOutBack(t), 0xFFFF, alpha(t));
          } else if (k < m_black[r] + m_white[r]) {
            if (t > 0) c.strokeCircle(px, py, 3.4f * easeOutBack(t), 1.5f, 0xFFFF, alpha(t));
          } else {
            c.fillCircle(px, py, 1.4f, p.textDim, 120);
          }
        }
      } else {
        for (int k = 0; k < kSlots; k++) c.fillCircle(kBoardX + 156 + (k % 2) * 11, y + 5 + (k / 2) * 11, 1.4f, p.textDim, 80);
      }
    }
  }

  void drawSide(Canvas& c, const Palette& p) const {
    const float x = 212, w = 102;
    // Code caché (dévoilé à la fin).
    drawGlass(c, p, x, 8, w, 46, 12);
    c.drawTextCentered("Code", (int)(x + w / 2), 13, 1, p.textDim);
    for (int i = 0; i < kSlots; i++) {
      float cx = x + 18 + i * 22, cy = 36;
      if (m_state == State::Over) {
        float t = saturate((m_stateMs - i * 120.0f) / 220.0f);
        float sc = absf(fcos(t * kPi));
        if (t < 0.5f) {
          c.fillRoundRect(cx - 8 * sc, cy - 8, 16 * sc + 0.5f, 16, 4, p.surface);
        } else {
          drawPeg(c, cx, cy, 8, m_secret[i], 255);
        }
      } else {
        c.fillRoundRect(cx - 8, cy - 8, 16, 16, 4, p.surface, 200);
        c.drawTextCentered("?", (int)cx + 1, (int)cy - 4, 1, p.textDim);
      }
    }
    // Couleurs disponibles (touches 1 à 8).
    drawGlass(c, p, x, 60, w, 116, 12);
    for (int k = 0; k < m_colors; k++) {
      float cx = x + 18 + (k % 2) * 50, cy = 76 + (k / 2) * 26;
      drawPeg(c, cx, cy, 9, k, 255);
      char d[2] = {(char)('1' + k), 0};
      c.drawText(d, (int)cx + 14, (int)cy - 4, 1, p.text);
    }
    const char* help[4] = {"↑↓ couleur  ←→ case", "1-8 : choisir", "Ans : recopier", "OK : valider"};
    for (int k = 0; k < 4; k++) c.drawTextCentered(help[k], (int)(x + w / 2), 184 + k * 13, 1, p.textDim);
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_rowMs = 0, m_shakeMs = 0;
  SettingItem m_items[5];
  SettingsList m_menu;
  char m_statsText[48] = {};
  int m_level = 0, m_colors = 6, m_row = 0, m_slot = 0;
  int8_t m_secret[kSlots] = {};
  int8_t m_guess[kTries][kSlots] = {};
  uint8_t m_black[kTries] = {}, m_white[kTries] = {};
  bool m_won = false, m_record = false;
  Spring m_curX;
};

}  // namespace

void iconCode(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Une rangée de 4 pions de couleur dans sa réglette, et les 4 indices
  // (2 noirs = bien placés, 2 blancs = bonne couleur).
  c.fillRoundRect(cx - s * 0.46f, cy - s * 0.3f, s * 0.92f, s * 0.32f, s * 0.16f, 0x0000, (uint8_t)(a * 0.25f));
  for (int i = 0; i < 4; i++) drawPeg(c, cx - s * 0.33f + i * s * 0.22f, cy - s * 0.14f, s * 0.1f, i * 2 % 8, a);
  for (int k = 0; k < 4; k++) {
    float x = cx - s * 0.21f + k * s * 0.14f, y = cy + s * 0.24f;
    if (k < 2) c.fillCircle(x, y, s * 0.05f, toColor(0x111827), a);
    else c.fillCircle(x, y, s * 0.05f, 0xFFFF, a);
  }
}

App* createCode(void* m) {
  static_assert(sizeof(CodeGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) CodeGame();
}

}  // namespace lw
