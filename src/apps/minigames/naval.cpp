// Bataille navale contre l'ordi : flottes placées au hasard (on peut
// redistribuer la sienne), tirs à tour de rôle, « touché », « coulé » ;
// ordi en 3 niveaux (au hasard, chasse autour des touches, carte de
// probabilités).
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kLevels[] = {"Facile", "Moyen", "Difficile"};
const int kShipSizes[5] = {5, 4, 3, 3, 2};
const char* const kShipNames[5] = {"Porte-avions", "Croiseur", "Contre-torpilleur", "Sous-marin", "Torpilleur"};
enum { kActPlay = 1 };
constexpr uint8_t kShot = 0x80;
constexpr uint8_t kShipMask = 0x07;  // 1..5 : navire (index + 1)
constexpr Color kSea = toColor(0x0C4A6E);
constexpr Color kHit = toColor(0xF97316);

struct Fleet {
  uint8_t cell[100];
  uint8_t hits[5];

  void place() {
    for (int i = 0; i < 100; i++) cell[i] = 0;
    for (int s = 0; s < 5; s++) {
      hits[s] = 0;
      for (int tries = 0; tries < 500; tries++) {
        bool horizontal = mgRandom() & 1;
        int len = kShipSizes[s];
        int x = (int)(mgRandom() % (uint32_t)(horizontal ? 11 - len : 10));
        int y = (int)(mgRandom() % (uint32_t)(horizontal ? 10 : 11 - len));
        bool ok = true;
        for (int k = 0; k < len && ok; k++) ok = cell[(y + (horizontal ? 0 : k)) * 10 + x + (horizontal ? k : 0)] == 0;
        if (!ok) continue;
        for (int k = 0; k < len; k++) cell[(y + (horizontal ? 0 : k)) * 10 + x + (horizontal ? k : 0)] = (uint8_t)(s + 1);
        break;
      }
    }
  }
  bool sunk(int s) const { return hits[s] >= kShipSizes[s]; }
  bool allSunk() const {
    for (int s = 0; s < 5; s++) {
      if (!sunk(s)) return false;
    }
    return true;
  }
  // 0 dans l'eau, 1 touché, 2 coulé, -1 déjà joué.
  int fire(int i) {
    if (cell[i] & kShot) return -1;
    cell[i] |= kShot;
    int s = cell[i] & kShipMask;
    if (!s) return 0;
    hits[s - 1]++;
    return sunk(s - 1) ? 2 : 1;
  }
};

class NavalGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  // Tour du joueur ou de l'ordi (le placement de la flotte n'est pas encore la partie).
  bool playing() const override { return m_state == State::Player || m_state == State::Bot; }
  void pause() override {
    if (!playing()) return;
    m_resume = m_state;
    m_resumeMs = m_stateMs;
    m_state = State::Paused;
    m_stateMs = 0;
  }

  bool update(Shell& shell, const Input& in, uint32_t dtMs) override {
    float dt = (float)dtMs;
    m_stateMs += dt;
    if (m_state != State::Paused) {
      m_time += dt;
      if (m_fxMs < 900.0f) m_fxMs += dt;
    }
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.action == kActPlay) setup();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Setup:
        if (in.pressed(Key::Exe) || in.pressed(Key::Toolbox)) m_mine.place();
        if (in.pressed(Key::OK)) {
          m_state = State::Player;
          m_stateMs = 0;
          setMessage("À vous de tirer");
        }
        if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Player: {
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        int x = m_cursor % 10, y = m_cursor / 10;
        if (in.pressed(Key::Left)) x = (x + 9) % 10;
        if (in.pressed(Key::Right)) x = (x + 1) % 10;
        if (in.pressed(Key::Up)) y = (y + 9) % 10;
        if (in.pressed(Key::Down)) y = (y + 1) % 10;
        m_cursor = y * 10 + x;
        if (in.confirm()) {
          int r = m_theirs.fire(m_cursor);
          if (r < 0) {
            setMessage("Déjà visé !");
          } else {
            effect(m_cursor, true, r);
            m_shots++;
            if (m_theirs.allSunk()) {
              endGame(true);
            } else {
              m_state = State::Bot;
              m_stateMs = 0;
            }
          }
        }
        break;
      }
      case State::Bot:
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        if (m_stateMs > 750.0f) {
          int target = botTarget();
          int r = m_mine.fire(target);
          effect(target, false, r);
          if (r == 1 || r == 2) m_hunt[target] = 1;
          if (m_mine.allSunk()) {
            endGame(false);
          } else {
            m_state = State::Player;
            m_stateMs = 0;
          }
        }
        break;
      case State::Paused:
        if (in.confirm()) {
          m_state = m_resume;
          m_stateMs = m_resumeMs;
        } else if (in.pressed(Key::Back)) {
          toMenu();
        }
        break;
      case State::Over:
        if (m_stateMs > 600.0f && in.confirm()) setup();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    m_curX.target = (float)(m_cursor % 10);
    m_curY.target = (float)(m_cursor / 10);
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
    if (m_state == State::Setup) {
      c.drawTextCentered("Votre flotte", 160, 8, 2, p.text);
      drawGrid(c, m_mine, 60, 30, 20, true);
      c.drawTextCentered("OK : au combat   EXE : redistribuer   Retour : menu", 160, 232, 1, p.textDim);
      return;
    }
    // Grille adverse (grande), la vôtre (petite), infos.
    c.drawText("Flotte ennemie", 8, 4, 1, p.text);
    drawGrid(c, m_theirs, 8, 16, kBig, false);
    if (m_state == State::Player) {
      float pulse = 0.6f + 0.4f * fsin(m_time * 0.01f);
      c.strokeRoundRect(8 + m_curX.value * kBig, 16 + m_curY.value * kBig, kBig, kBig, 3, 2.0f, toColor(0xFDE047), alpha(pulse));
    }
    c.drawText("Vos navires", 226, 4, 1, p.text);
    drawGrid(c, m_mine, 226, 16, kSmall, true);
    // Navires adverses restants.
    drawGlass(c, p, 222, 112, 94, 92, 10);
    for (int s = 0; s < 5; s++) {
      int y = 118 + s * 17;
      bool sunk = m_theirs.sunk(s);
      for (int k = 0; k < kShipSizes[s]; k++) {
        c.fillRoundRect(228 + k * 9.0f, (float)y, 8, 8, 2, sunk ? toColor(0x7F1D1D) : toColor(0x94A3B8));
      }
      if (sunk) c.fillRect(226, y + 4, kShipSizes[s] * 9 + 2, 1, toColor(0xF87171));
    }
    c.drawTextCentered(m_message, 268, 210, 1, p.accent);
    char s[16];
    char* q = s;
    mgAppendInt(q, m_shots);
    mgAppend(q, " tirs");
    *q = 0;
    c.drawTextCentered(s, 268, 224, 1, p.textDim);
    // Effet du dernier tir.
    if (m_fxMs < 900.0f) {
      int gx = m_fxOnEnemy ? 8 : 226, gy = 16, cell = m_fxOnEnemy ? kBig : kSmall;
      float cx = gx + (m_fxCell % 10 + 0.5f) * cell, cy = gy + (m_fxCell / 10 + 0.5f) * cell;
      float k = m_fxMs / 900.0f;
      Color col = m_fxResult == 0 ? toColor(0x7DD3FC) : kHit;
      c.strokeCircle(cx, cy, 3 + k * cell * 1.4f, 2.0f, col, alpha(1.0f - k));
    }
    if (m_state == State::Paused) drawPauseCard(c, p, saturate(m_stateMs / 180.0f), 110, 120);
    if (m_state == State::Over) {
      char line[32];
      q = line;
      mgAppend(q, "En ");
      mgAppendInt(q, m_shots);
      mgAppend(q, " tirs");
      *q = 0;
      drawCard(c, p, saturate(m_stateMs / 260.0f), m_won ? "Victoire !" : "Flotte coulée...", line,
               "OK : rejouer  Retour : menu", 110, 120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Setup, Player, Bot, Paused, Over };
  static constexpr int kBig = 20, kSmall = 9;

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Niveau", &m_data->navalLevel, kLevels, 3);
    char* q = m_statsText;
    mgAppendInt(q, m_data->naval.wins);
    mgAppend(q, " victoires · ");
    mgAppendInt(q, m_data->naval.losses);
    mgAppend(q, " défaites");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void setMessage(const char* text) {
    int n = 0;
    for (; text[n] && n < (int)sizeof(m_message) - 1; n++) m_message[n] = text[n];
    m_message[n] = 0;
  }

  void setup() {
    m_mine.place();
    m_theirs.place();
    for (int i = 0; i < 100; i++) m_hunt[i] = 0;
    m_cursor = 44;
    m_shots = 0;
    m_level = clamp(m_data->navalLevel, 0, 2);
    m_fxMs = 1000;
    m_state = State::Setup;
    m_stateMs = 0;
  }

  void effect(int cell, bool onEnemy, int result) {
    m_fxCell = cell;
    m_fxOnEnemy = onEnemy;
    m_fxResult = result;
    m_fxMs = 0;
    if (onEnemy) {
      setMessage(result == 0 ? "Dans l'eau" : (result == 1 ? "Touché !" : "Coulé !"));
    } else {
      setMessage(result == 0 ? "L'ordi rate" : (result == 1 ? "L'ordi touche !" : "L'ordi coule !"));
    }
  }

  void endGame(bool won) {
    m_won = won;
    if (won) m_data->naval.wins++;
    else m_data->naval.losses++;
    m_state = State::Over;
    m_stateMs = 0;
  }

  bool shot(int i) const { return m_mine.cell[i] & kShot; }
  // Touché sur un navire pas encore coulé.
  bool openHit(int i) const {
    if (!(m_mine.cell[i] & kShot)) return false;
    int s = m_mine.cell[i] & kShipMask;
    return s && !m_mine.sunk(s - 1);
  }

  int botTarget() {
    int free[100], n = 0;
    for (int i = 0; i < 100; i++) {
      if (!shot(i)) free[n++] = i;
    }
    if (m_level == 0) return free[mgRandom() % (uint32_t)n];
    // Chasse : autour des touches d'un navire encore à flot.
    if (m_level == 1) {
      int cand[100], k = 0;
      for (int i = 0; i < 100; i++) {
        if (!openHit(i)) continue;
        static const int kD[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int d = 0; d < 4; d++) {
          int x = i % 10 + kD[d][0], y = i / 10 + kD[d][1];
          if (x >= 0 && y >= 0 && x < 10 && y < 10 && !shot(y * 10 + x)) cand[k++] = y * 10 + x;
        }
      }
      if (k) return cand[mgRandom() % (uint32_t)k];
      // Sinon en damier (un navire fait au moins 2 cases).
      int parity[100], m = 0;
      for (int j = 0; j < n; j++) {
        if (((free[j] % 10) + (free[j] / 10)) % 2 == 0) parity[m++] = free[j];
      }
      return m ? parity[mgRandom() % (uint32_t)m] : free[mgRandom() % (uint32_t)n];
    }
    // Carte de probabilités : chaque position encore possible d'un navire à
    // flot compte pour ses cases ; forte prime si elle passe par une touche.
    int16_t score[100] = {};
    for (int s = 0; s < 5; s++) {
      if (m_mine.sunk(s)) continue;
      int len = kShipSizes[s];
      for (int dir = 0; dir < 2; dir++) {
        for (int y = 0; y < (dir ? 11 - len : 10); y++) {
          for (int x = 0; x < (dir ? 10 : 11 - len); x++) {
            bool ok = true;
            int hits = 0;
            for (int k = 0; k < len && ok; k++) {
              int i = (y + (dir ? k : 0)) * 10 + x + (dir ? 0 : k);
              if (shot(i) && !openHit(i)) ok = false;
              if (openHit(i)) hits++;
            }
            if (!ok) continue;
            for (int k = 0; k < len; k++) {
              int i = (y + (dir ? k : 0)) * 10 + x + (dir ? 0 : k);
              if (!shot(i)) score[i] = (int16_t)(score[i] + 1 + hits * 20);
            }
          }
        }
      }
    }
    int best = free[0];
    for (int j = 0; j < n; j++) {
      int i = free[j];
      if (score[i] > score[best] || (score[i] == score[best] && (mgRandom() & 1))) best = i;
    }
    return best;
  }

  void drawGrid(Canvas& c, const Fleet& f, int x0, int y0, int cell, bool showShips) const {
    int size = cell * 10;
    if (!c.intersects(x0, y0, size, size)) return;
    c.fillRect(x0, y0, size, size, kSea);
    for (int k = 1; k < 10; k++) {
      c.fillRect(x0 + k * cell, y0, 1, size, 0xFFFF, 30);
      c.fillRect(x0, y0 + k * cell, size, 1, 0xFFFF, 30);
    }
    for (int i = 0; i < 100; i++) {
      int s = f.cell[i] & kShipMask;
      bool hit = f.cell[i] & kShot;
      int px = x0 + (i % 10) * cell, py = y0 + (i / 10) * cell;
      bool sunk = s && f.sunk(s - 1);
      if (s && (showShips || sunk)) {
        c.fillRoundRect(px + 1.0f, py + 1.0f, cell - 2.0f, cell - 2.0f, 2, sunk ? toColor(0x7F1D1D) : toColor(0x94A3B8));
      }
      if (hit) {
        float cx = px + cell / 2.0f, cy = py + cell / 2.0f;
        if (s) {
          c.fillCircle(cx, cy, cell * 0.3f, kHit);
          c.fillCircle(cx, cy, cell * 0.14f, toColor(0xFDE047));
        } else {
          c.fillCircle(cx, cy, cell * 0.14f, 0xFFFF, 170);
        }
      }
    }
    (void)kShipNames;
  }

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_fxMs = 1000, m_resumeMs = 0;
  State m_resume = State::Player;
  SettingItem m_items[4];
  SettingsList m_menu;
  char m_statsText[48] = {};
  char m_message[24] = {};
  Fleet m_mine, m_theirs;
  uint8_t m_hunt[100];
  int m_cursor = 44, m_shots = 0, m_level = 1;
  int m_fxCell = 0, m_fxResult = 0;
  bool m_fxOnEnemy = true, m_won = false;
  Spring m_curX, m_curY;
};

}  // namespace

void iconNaval(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Mer quadrillée, navire, et un tir réussi marqué d'une cible rouge.
  float x0 = cx - s * 0.44f, y0 = cy - s * 0.44f, w = s * 0.88f;
  for (int k = 1; k < 4; k++) {
    c.fillRect((int)(x0 + k * w / 4), (int)y0, 1, (int)w, 0xFFFF, a / 5);
    c.fillRect((int)x0, (int)(y0 + k * w / 4), (int)w, 1, 0xFFFF, a / 5);
  }
  float hy = cy + s * 0.1f;
  c.fillRoundRect(cx - s * 0.36f, hy, s * 0.72f, s * 0.13f, s * 0.065f, 0xFFFF, a);
  c.fillRoundRect(cx - s * 0.18f, hy - s * 0.12f, s * 0.32f, s * 0.13f, s * 0.03f, 0xFFFF, a);
  c.fillRoundRect(cx + s * 0.0f, hy - s * 0.26f, s * 0.08f, s * 0.15f, s * 0.02f, 0xFFFF, a);
  for (int k = -1; k <= 1; k++) {
    c.fillCapsule(cx + k * s * 0.24f - s * 0.08f, hy + s * 0.26f, cx + k * s * 0.24f + s * 0.08f, hy + s * 0.26f,
                  s * 0.025f, toColor(0x7DD3FC), a);
  }
  float tx = cx + s * 0.3f, ty = cy - s * 0.3f;
  c.strokeCircle(tx, ty, s * 0.1f, max(0.8f, s * 0.03f), toColor(0xEF4444), a);
  c.fillCircle(tx, ty, s * 0.035f, toColor(0xEF4444), a);
}

App* createNaval(void* m) {
  static_assert(sizeof(NavalGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) NavalGame();
}

}  // namespace lw
