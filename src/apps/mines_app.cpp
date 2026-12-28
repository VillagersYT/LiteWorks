#include "apps/mines_app.h"

#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static const char* const kLevelNames[] = {"Facile (9x9, 10)", "Moyen (14x11, 24)", "Difficile (20x14, 50)"};
struct LevelSpec {
  int cols, rows, cell, mines;
};
static const LevelSpec kSpecs[3] = {{9, 9, 22, 10}, {14, 11, 18, 24}, {20, 14, 15, 50}};
static const Rgb kNumberColors[9] = {0, 0x60A5FA, 0x4ADE80, 0xF87171, 0xC084FC, 0xFB923C, 0x2DD4BF, 0xF472B6, 0xE5E7EB};
static constexpr Color kFlagRed = toColor(0xEF4444);
enum { kActPlay = 1, kActResume };

static inline int absInt(int v) { return v < 0 ? -v : v; }

static void appendText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}
static void appendInt(char*& q, int v) {
  char d[12];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 11);
  while (n > 0) *q++ = d[--n];
}
static void appendTenths(char*& q, int tenths) {
  appendInt(q, tenths / 10);
  *q++ = ',';
  *q++ = (char)('0' + tenths % 10);
  appendText(q, " s");
}

void MinesApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t a) const {
  // Grille 3x3 : cases fermées (claires, en relief) et ouvertes (sombres) ;
  // drapeau, mine et chiffres chacun centré dans sa case.
  float cell = size * 0.31f, g = max(1.0f, size * 0.025f);
  static const bool kOpen[9] = {false, true, true, true, true, false, false, true, false};
  for (int i = 0; i < 9; i++) {
    float tx = cx + (i % 3 - 1.5f) * cell + g, ty = cy + (i / 3 - 1.5f) * cell + g, w = cell - 2 * g;
    if (kOpen[i]) {
      c.fillRoundRect(tx, ty, w, w, w * 0.2f, 0x0000, (uint8_t)(a * 0.25f));
    } else {
      c.fillRoundRect(tx, ty, w, w, w * 0.2f, 0xFFFF, (uint8_t)(a * 0.85f));
      c.fillRoundRect(tx, ty + w * 0.72f, w, w * 0.28f, w * 0.2f, 0x0000, (uint8_t)(a * 0.12f));
    }
  }
  drawFlag(c, cx - cell, cy - cell, cell * 0.95f, a);
  drawMine(c, cx, cy, cell * 0.24f, a);
  if (cell >= 10) {
    c.drawTextCentered("1", (int)(cx + cell + 0.5f), (int)(cy - cell - 3.5f * 1 + 0.5f), 1, toColor(0x60A5FA), a);
    c.drawTextCentered("2", (int)(cx - cell + 0.5f), (int)(cy - 3.5f * 1 + 0.5f), 1, toColor(0x4ADE80), a);
    c.drawTextCentered("1", (int)(cx + 0.5f), (int)(cy + cell - 3.5f * 1 + 0.5f), 1, toColor(0x60A5FA), a);
  }
}

void MinesApp::enter(Shell& shell) {
  m_prefs = &shell.games().mines;
  m_time = 0;
  m_state = State::Menu;
  m_stateMs = 0;
  buildMenu(false);
}

void MinesApp::buildMenu(bool keep) {
  int n = 0;
  if (m_inGame) m_items[n++] = SettingItem::button("Continuer la partie", kActResume);
  m_items[n++] = SettingItem::button("Nouvelle partie", kActPlay);
  m_items[n++] = SettingItem::choice("Niveau", &m_prefs->level, kLevelNames, 3);
  int lv = clamp((int)m_prefs->level, 0, 2);
  char* q = m_bestText;
  appendText(q, "Record : ");
  if (m_prefs->best[lv] > 0) {
    appendTenths(q, m_prefs->best[lv]);
  } else {
    appendText(q, "aucun");
  }
  appendText(q, " · ");
  appendInt(q, m_prefs->won[lv]);
  appendText(q, "/");
  appendInt(q, m_prefs->played[lv]);
  appendText(q, " gagnées");
  *q = 0;
  m_items[n++] = SettingItem::header(m_bestText);
  m_menu.setViewport(100, 236);
  m_menu.setItems(m_items, n, keep);
}

void MinesApp::newGame() {
  m_level = clamp((int)m_prefs->level, 0, 2);
  const LevelSpec& s = kSpecs[m_level];
  m_cols = s.cols;
  m_rows = s.rows;
  m_cell = s.cell;
  m_mines = s.mines;
  for (int i = 0; i < kMaxCells; i++) {
    m_cells[i] = 0;
    m_openAt[i] = 0;
  }
  m_placed = false;
  m_flags = m_opened = 0;
  m_elapsed = 0;
  m_clock = 0;
  m_cx = m_cols / 2;
  m_cy = m_rows / 2;
  m_curX.snap(boardX() + m_cx * m_cell);
  m_curY.snap(boardY() + m_cy * m_cell);
  m_hitX = m_hitY = -1;
  m_shakeMs = 0;
  m_record = false;
  m_inGame = true;
  m_state = State::Playing;
  m_stateMs = 0;
}

void MinesApp::placeMines(int safeX, int safeY) {
  int total = m_cols * m_rows;
  int placed = 0;
  // Premier coup sûr : ni mine sur la case, ni autour (une ouverture).
  while (placed < m_mines) {
    int k = (int)(platform::random() % (uint32_t)total);
    int x = k % m_cols, y = k / m_cols;
    if (m_cells[k] & kMine) continue;
    if (x >= safeX - 1 && x <= safeX + 1 && y >= safeY - 1 && y <= safeY + 1) continue;
    m_cells[k] |= kMine;
    placed++;
  }
  for (int y = 0; y < m_rows; y++) {
    for (int x = 0; x < m_cols; x++) {
      int n = 0;
      for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
          int nx = x + dx, ny = y + dy;
          if (nx >= 0 && ny >= 0 && nx < m_cols && ny < m_rows && (m_cells[index(nx, ny)] & kMine)) n++;
        }
      }
      m_cells[index(x, y)] = (uint8_t)((m_cells[index(x, y)] & ~kCountMask) | n);
    }
  }
  m_placed = true;
  m_prefs->played[m_level]++;
}

void MinesApp::reveal(int x, int y) {
  int i = index(x, y);
  if (m_cells[i] & (kOpen | kFlag)) return;
  if (!m_placed) placeMines(x, y);
  if (m_cells[i] & kMine) {
    lose(x, y);
    return;
  }
  // Ouverture en vague (parcours en largeur) : délai selon la distance.
  int16_t queue[kMaxCells];
  uint8_t wave[kMaxCells];
  int head = 0, tail = 0;
  queue[tail++] = (int16_t)i;
  wave[i] = 0;
  m_cells[i] |= kOpen;
  m_openAt[i] = m_clock;
  m_opened++;
  while (head < tail) {
    int k = queue[head++];
    if ((m_cells[k] & kCountMask) != 0) continue;
    int kx = k % m_cols, ky = k / m_cols;
    for (int dy = -1; dy <= 1; dy++) {
      for (int dx = -1; dx <= 1; dx++) {
        int nx = kx + dx, ny = ky + dy;
        if (nx < 0 || ny < 0 || nx >= m_cols || ny >= m_rows) continue;
        int n = index(nx, ny);
        if (m_cells[n] & (kOpen | kFlag | kMine)) continue;
        m_cells[n] |= kOpen;
        wave[n] = (uint8_t)min(wave[k] + 1, 255);
        m_openAt[n] = m_clock + wave[n] * 22.0f;
        m_opened++;
        queue[tail++] = (int16_t)n;
      }
    }
  }
  checkWin();
}

int MinesApp::flagsAround(int x, int y) const {
  int n = 0;
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      int nx = x + dx, ny = y + dy;
      if (nx >= 0 && ny >= 0 && nx < m_cols && ny < m_rows && (m_cells[index(nx, ny)] & kFlag)) n++;
    }
  }
  return n;
}

// Sur un chiffre dont tous les drapeaux sont posés : ouvre les voisines.
void MinesApp::chord(int x, int y) {
  int count = m_cells[index(x, y)] & kCountMask;
  if (count == 0 || flagsAround(x, y) != count) return;
  for (int dy = -1; dy <= 1 && m_state == State::Playing; dy++) {
    for (int dx = -1; dx <= 1 && m_state == State::Playing; dx++) {
      int nx = x + dx, ny = y + dy;
      if (nx >= 0 && ny >= 0 && nx < m_cols && ny < m_rows) reveal(nx, ny);
    }
  }
}

void MinesApp::toggleFlag(int x, int y) {
  int i = index(x, y);
  if (m_cells[i] & kOpen) return;
  m_cells[i] ^= kFlag;
  m_flags += (m_cells[i] & kFlag) ? 1 : -1;
}

void MinesApp::lose(int x, int y) {
  m_hitX = x;
  m_hitY = y;
  m_shakeMs = 420.0f;
  m_state = State::Lost;
  m_stateMs = 0;
  m_inGame = false;
  // Les autres mines apparaissent en vague autour de celle qui a sauté.
  for (int cy = 0; cy < m_rows; cy++) {
    for (int cx = 0; cx < m_cols; cx++) {
      int i = index(cx, cy);
      if (!(m_cells[i] & kMine)) continue;
      int d = max(absInt(cx - x), absInt(cy - y));
      m_openAt[i] = m_clock + 120.0f + d * 55.0f;
    }
  }
}

void MinesApp::checkWin() {
  if (m_opened < m_cols * m_rows - m_mines) return;
  for (int i = 0; i < m_cols * m_rows; i++) {
    if ((m_cells[i] & kMine) && !(m_cells[i] & kFlag)) {
      m_cells[i] |= kFlag;
      m_flags++;
    }
  }
  m_state = State::Won;
  m_stateMs = 0;
  m_inGame = false;
  m_prefs->won[m_level]++;
  int tenths = (int)(m_elapsed / 100.0f);
  if (m_prefs->best[m_level] == 0 || tenths < m_prefs->best[m_level]) {
    m_prefs->best[m_level] = max(1, tenths);
    m_record = true;
  }
}

// Retour / ON/OFF pendant la partie (Shell) : carte « Pause », chrono et
// vague d'ouverture figés (m_clock n'avance plus).
void MinesApp::pause() {
  if (m_state != State::Playing) return;
  m_state = State::Paused;
  m_stateMs = 0;
}

bool MinesApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_time += dt;
  m_stateMs += dt;
  bool redraw = in.any() || m_stateMs < 1600.0f;

  if (m_state == State::Menu) {
    SettingsList::Result r = m_menu.update(in, dtMs);
    if (r.changed) buildMenu(true);
    if (r.action == kActPlay) {
      newGame();
    } else if (r.action == kActResume) {
      m_state = State::Playing;
      m_stateMs = 0;
    } else if (in.pressed(Key::Back) && !r.consumedBack) {
      finish(shell);
    }
    return true;
  }

  if (m_state == State::Paused) {
    if (in.confirm()) {
      m_state = State::Playing;
      m_stateMs = 1600.0f;  // pas de nouvelle intro
    } else if (in.pressed(Key::Back)) {
      m_state = State::Menu;  // la partie reste à reprendre (« Continuer la partie »)
      m_stateMs = 0;
      buildMenu(false);
      return true;
    }
    return redraw || m_stateMs < 400.0f;
  }

  m_clock += dt;
  if (m_clock - dt < 900.0f || m_shakeMs > 0) redraw = true;
  if (m_shakeMs > 0) m_shakeMs = max(0.0f, m_shakeMs - dt);

  if (in.pressed(Key::Back) && m_state == State::Playing) {  // normalement intercepté par le Shell
    pause();
    return true;
  }
  if (in.pressed(Key::Back)) {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu(false);
    return true;
  }
  if (m_state == State::Playing) {
    if (m_placed) {
      int before = (int)(m_elapsed / 1000.0f);
      m_elapsed += dt;
      if ((int)(m_elapsed / 1000.0f) != before) redraw = true;
    }
    if (in.pressed(Key::Left)) m_cx = (m_cx + m_cols - 1) % m_cols;
    if (in.pressed(Key::Right)) m_cx = (m_cx + 1) % m_cols;
    if (in.pressed(Key::Up)) m_cy = (m_cy + m_rows - 1) % m_rows;
    if (in.pressed(Key::Down)) m_cy = (m_cy + 1) % m_rows;
    if (in.pressed(Key::OK)) {
      int i = index(m_cx, m_cy);
      if (m_cells[i] & kOpen) {
        chord(m_cx, m_cy);
      } else {
        reveal(m_cx, m_cy);
      }
    } else if (in.pressed(Key::Exe) || in.pressed(Key::Backspace)) {
      toggleFlag(m_cx, m_cy);
    }
  } else if (m_stateMs > 500.0f && in.confirm()) {
    newGame();
  }
  // Animations de la vague en cours ?
  for (int i = 0; i < m_cols * m_rows && !redraw; i++) {
    if (m_openAt[i] > m_clock - 200.0f && m_openAt[i] > 0) redraw = true;
  }

  m_curX.target = boardX() + m_cx * m_cell;
  m_curY.target = boardY() + m_cy * m_cell;
  if (m_curX.step(dt * 0.001f)) redraw = true;
  if (m_curY.step(dt * 0.001f)) redraw = true;
  return redraw;
}

void MinesApp::drawMine(Canvas& c, float cx, float cy, float r, uint8_t a) const {
  for (int k = 0; k < 4; k++) {
    float ang = k * kPi * 0.25f;
    float dx = fcos(ang) * r * 1.45f, dy = fsin(ang) * r * 1.45f;
    c.fillCapsule(cx - dx, cy - dy, cx + dx, cy + dy, max(0.6f, r * 0.16f), toColor(0x111111), a);
  }
  c.fillCircle(cx, cy, r, toColor(0x111111), a);
  c.fillCircle(cx - r * 0.35f, cy - r * 0.35f, r * 0.28f, 0xFFFF, (uint8_t)(a * 0.7f));
}

void MinesApp::drawFlag(Canvas& c, float cx, float cy, float s, uint8_t a) const {
  float px = cx - s * 0.12f;
  c.fillCapsule(px, cy - s * 0.38f, px, cy + s * 0.34f, max(0.6f, s * 0.05f), toColor(0x1F2937), a);
  c.fillRect((int)(cx - s * 0.32f), (int)(cy + s * 0.3f), (int)(s * 0.5f) + 1, max(1, (int)(s * 0.09f)),
             toColor(0x1F2937), a);
  // Fanion : trois traits qui s'affinent.
  for (int k = 0; k < 4; k++) {
    float y = cy - s * 0.34f + k * s * 0.07f;
    float len = s * (0.42f - k * 0.1f);
    c.fillCapsule(px, y, px + len, y + s * 0.03f, max(0.6f, s * 0.06f), kFlagRed, a);
  }
}

void MinesApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_state == State::Menu) {
    float intro = easeOutCubic(m_stateMs / 400.0f);
    c.drawTextCentered("DÉMINEUR", 160, (int)(16 - (1.0f - intro) * 10), 4, p.accent, alpha(intro));
    for (int i = 0; i < 5; i++) {
      float x = 160 + (i - 2) * 30.0f;
      float y = 70 + fsin(m_time * 0.005f - i * 0.9f) * 3.0f;
      if (i % 2 == 0) {
        drawMine(c, x, y, 6, alpha(intro));
      } else {
        drawFlag(c, x, y, 18, alpha(intro));
      }
    }
    m_menu.draw(c, p, intro);
    return;
  }

  bool live = m_state == State::Playing || m_state == State::Paused;  // partie en cours
  float shake = m_shakeMs > 0 ? fsin(m_time * 0.09f) * 3.0f * (m_shakeMs / 420.0f) : 0.0f;
  float bx = boardX() + shake, by = boardY();

  // Barre du haut : mines restantes, état, chrono.
  if (c.intersects(0, 0, kScreenWidth, 24)) {
    drawFlag(c, 16, 12, 16, 255);
    char text[24];
    char* q = text;
    appendInt(q, max(0, m_mines - m_flags));
    *q = 0;
    c.drawText(text, 28, 5, 2, p.text);
    const char* status = m_state == State::Won ? (m_record ? "Record !" : "Gagné !")
                                                : (m_state == State::Lost ? "Boum !" : "OK ouvrir · EXE drapeau");
    Color sc = m_state == State::Won ? toColor(0x4ADE80) : (m_state == State::Lost ? kFlagRed : p.textDim);
    c.drawTextCentered(status, 160, live ? 9 : 5, live ? 1 : 2, sc);
    q = text;
    if (live) {
      appendInt(q, (int)(m_elapsed / 1000.0f));
      appendText(q, " s");
    } else {
      appendTenths(q, (int)(m_elapsed / 100.0f));
    }
    *q = 0;
    c.drawTextRight(text, 312, 5, 2, p.text);
  }

  // Grille.
  float w = (float)(m_cols * m_cell), h = (float)(m_rows * m_cell);
  c.fillRoundRect(bx - 4, by - 4, w + 8, h + 8, 8, p.surface, 210);
  int scale = m_cell >= 18 ? 2 : 1;
  Color hidden = mix(p.accent, p.surface, 0.45f);
  Color hiddenTop = mix(hidden, 0xFFFF, 0.25f);
  Color openBg = mix(p.surface, toColor(0x000000), 0.35f);
  for (int y = 0; y < m_rows; y++) {
    float cy = by + y * m_cell;
    if (!c.intersects(0, (int)cy - 1, kScreenWidth, m_cell + 2)) continue;
    for (int x = 0; x < m_cols; x++) {
      float cx = bx + x * m_cell;
      int i = index(x, y);
      uint8_t v = m_cells[i];
      bool open = (v & kOpen) && m_clock >= m_openAt[i];
      bool lostMine = m_state == State::Lost && (v & kMine) && m_clock >= m_openAt[i];
      if (open || lostMine) {
        bool hit = x == m_hitX && y == m_hitY;
        c.fillRect((int)cx, (int)cy, m_cell, m_cell, hit ? kFlagRed : openBg, hit ? 255 : 200);
        c.fillRect((int)cx, (int)cy, m_cell, 1, 0x0000, 40);
        c.fillRect((int)cx, (int)cy, 1, m_cell, 0x0000, 40);
        if (lostMine && !(v & kFlag)) {
          float k = saturate((m_clock - m_openAt[i]) / 160.0f);
          drawMine(c, cx + m_cell * 0.5f, cy + m_cell * 0.5f, m_cell * 0.24f * easeOutBack(k), 255);
        } else if (open) {
          int n = v & kCountMask;
          if (n > 0) {
            char d[2] = {(char)('0' + n), 0};
            c.drawTextCentered(d, (int)(cx + m_cell / 2.0f + 0.5f), (int)(cy + m_cell / 2.0f - scale * 4 + 0.5f),
                               scale, toColor(kNumberColors[n]));
          }
        }
      }
      // Case fermée (ou qui s'ouvre : elle rétrécit).
      float k = 1.0f;
      if ((v & kOpen) || lostMine) {
        k = 1.0f - saturate((m_clock - m_openAt[i]) / 140.0f);
        if (lostMine && (v & kFlag)) k = 1.0f;
      }
      if (k > 0.0f) {
        float s = (m_cell - 2) * (0.4f + 0.6f * k);
        float ox = cx + (m_cell - s) / 2, oy = cy + (m_cell - s) / 2;
        uint8_t a = alpha(k);
        c.fillRoundRect(ox, oy, s, s, 3, hidden, a);
        c.fillRoundRect(ox, oy, s, s * 0.45f, 3, hiddenTop, (uint8_t)(a * 0.5f));
        if (v & kFlag) {
          drawFlag(c, cx + m_cell * 0.5f, cy + m_cell * 0.5f, m_cell * 0.8f, a);
          // Drapeau posé sur une case sans mine : barré à la fin.
          if (m_state == State::Lost && !(v & kMine)) {
            c.fillCapsule(cx + 3, cy + 3, cx + m_cell - 3, cy + m_cell - 3, 1.2f, kFlagRed, 255);
          }
        }
      }
    }
  }

  // Curseur.
  if (m_state == State::Playing) {
    float pulse = 0.7f + 0.3f * fsin(m_time * 0.007f);
    c.strokeRoundRect(m_curX.value + shake - 1, m_curY.value - 1, m_cell + 2, m_cell + 2, 4, 2.0f, 0xFFFF,
                      alpha(pulse));
  }

  if (m_state == State::Paused) {
    float o = saturate(m_stateMs / 200.0f);
    float cw = 190, ch = 64, x = 160 - cw / 2, y = 88 + (1.0f - easeOutCubic(o)) * 12;
    drawGlass(c, p, x, y, cw, ch, 14, o);
    c.strokeRoundRect(x, y, cw, ch, 14, 1.5f, p.accent, alpha(o));
    c.drawTextCentered("Pause", 160, (int)y + 9, 2, p.text, alpha(o));
    c.drawTextCentered("OK : reprendre", 160, (int)y + 32, 1, p.textDim, alpha(o));
    c.drawTextCentered("Retour : menu du jeu", 160, (int)y + 45, 1, p.textDim, alpha(o));
  }

  if (!live && m_stateMs > 700.0f && c.intersects(0, 226, kScreenWidth, 14)) {
    float o = saturate((m_stateMs - 700.0f) / 250.0f);
    c.fillRoundRect(70, 222, 180, 16, 8, 0x0000, alpha(o * 0.6f));
    c.drawTextCentered("OK : rejouer   Retour : menu", 160, 226, 1, 0xFFFF, alpha(o));
  }
}

}  // namespace lw
