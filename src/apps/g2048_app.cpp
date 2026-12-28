#include "apps/g2048_app.h"

#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static const char* const kSizes[] = {"3 x 3", "4 x 4", "5 x 5"};
enum { kActPlay = 1, kActResume };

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

static Color tileColor(int e) {
  static const Rgb kColors[12] = {0xCDC1B4, 0xEEE4DA, 0xEDE0C8, 0xF2B179, 0xF59563, 0xF67C5F,
                                  0xF65E3B, 0xEDCF72, 0xEDCC61, 0xEDC850, 0xEDC53F, 0xEDC22E};
  return e < 12 ? toColor(kColors[e]) : toColor(0x3C3A32);
}

void G2048App::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t a) const {
  // Plateau 2x2 aux couleurs du jeu : tuiles 2, 4, 8, 16, chiffres centrés
  // dans leur tuile (seulement s'ils y tiennent).
  float board = size * 0.92f, gap = size * 0.06f, cell = (board - 3 * gap) / 2;
  float x0 = cx - board / 2, y0 = cy - board / 2;
  c.fillRoundRect(x0, y0, board, board, board * 0.14f, toColor(0xBBADA0), a);
  static const int kExp[4] = {1, 2, 3, 4};
  static const char* const kText[4] = {"2", "4", "8", "16"};
  for (int i = 0; i < 4; i++) {
    float tx = x0 + gap + (i % 2) * (cell + gap), ty = y0 + gap + (i / 2) * (cell + gap);
    c.fillRoundRect(tx, ty, cell, cell, cell * 0.16f, tileColor(kExp[i]), a);
    if (cell >= 12) {
      Color ink = kExp[i] < 3 ? toColor(0x776E65) : (Color)0xFFFF;
      int scale = cell >= 30 ? 2 : 1;
      c.drawTextCentered(kText[i], (int)(tx + cell / 2 + 0.5f), (int)(ty + cell / 2 - 3.5f * scale + 0.5f), scale, ink, a);
    }
  }
}

void G2048App::enter(Shell& shell) {
  m_data = &shell.games().g2048;
  m_time = 0;
  m_state = State::Menu;
  m_stateMs = 0;
  buildMenu(false);
}

void G2048App::buildMenu(bool keep) {
  int n = 0;
  if (m_data->savedSize >= 0) m_items[n++] = SettingItem::button("Continuer la partie", kActResume);
  m_items[n++] = SettingItem::button("Nouvelle partie", kActPlay);
  m_items[n++] = SettingItem::choice("Taille", &m_data->size, kSizes, 3);
  m_items[n++] = SettingItem::toggle("Annulation (Suppr)", &m_data->undo);
  m_menu.setViewport(110, 236);
  m_menu.setItems(m_items, n, keep);
}

float G2048App::cellSize() const {
  const float gap = 6;
  return ((float)kBoardSize - gap * (float)(m_n + 1)) / (float)m_n;
}
float G2048App::cellX(float x) const { return kBoardX + 6 + x * (cellSize() + 6); }
float G2048App::cellY(float y) const { return kBoardY + 6 + y * (cellSize() + 6); }

void G2048App::newGame() {
  m_n = clamp((int)m_data->size, 0, 2) + 3;
  for (int x = 0; x < kMax; x++) {
    for (int y = 0; y < kMax; y++) m_cells[x][y] = m_merged[x][y] = 0;
  }
  m_score = 0;
  m_canUndo = false;
  m_won = false;
  m_wonMs = -1;
  m_animCount = 0;
  m_animMs = 1000;
  spawn();
  spawn();
  m_state = State::Playing;
  m_stateMs = 0;
  save();
}

void G2048App::resume() {
  m_n = clamp((int)m_data->savedSize, 0, 2) + 3;
  m_data->size = m_n - 3;
  for (int x = 0; x < kMax; x++) {
    for (int y = 0; y < kMax; y++) {
      m_cells[x][y] = x < m_n && y < m_n ? (uint8_t)min(m_data->cells[x * m_n + y], (uint8_t)17) : 0;
      m_merged[x][y] = 0;
      if (m_cells[x][y] >= 11) m_won = true;
    }
  }
  m_score = m_data->savedScore;
  m_canUndo = false;
  m_wonMs = -1;
  m_animCount = 0;
  m_animMs = 1000;
  m_spawnX = -1;
  m_state = canMove() ? State::Playing : State::Over;
  m_stateMs = 0;
}

void G2048App::save() {
  int s = m_n - 3;
  if (m_score > m_data->best[s]) m_data->best[s] = m_score;
  if (m_state == State::Over) {
    m_data->savedSize = -1;
    return;
  }
  m_data->savedSize = s;
  m_data->savedScore = m_score;
  for (int x = 0; x < m_n; x++) {
    for (int y = 0; y < m_n; y++) m_data->cells[x * m_n + y] = m_cells[x][y];
  }
}

void G2048App::spawn() {
  int free[kMax * kMax], n = 0;
  for (int x = 0; x < m_n; x++) {
    for (int y = 0; y < m_n; y++) {
      if (!m_cells[x][y]) free[n++] = x * kMax + y;
    }
  }
  if (n == 0) return;
  int k = free[platform::random() % (uint32_t)n];
  m_spawnX = k / kMax;
  m_spawnY = k % kMax;
  m_cells[m_spawnX][m_spawnY] = platform::random() % 10 == 0 ? 2 : 1;
}

bool G2048App::canMove() const {
  for (int x = 0; x < m_n; x++) {
    for (int y = 0; y < m_n; y++) {
      if (!m_cells[x][y]) return true;
      if (x + 1 < m_n && m_cells[x + 1][y] == m_cells[x][y]) return true;
      if (y + 1 < m_n && m_cells[x][y + 1] == m_cells[x][y]) return true;
    }
  }
  return false;
}

bool G2048App::move(int dir) {
  uint8_t before[kMax][kMax];
  for (int x = 0; x < kMax; x++) {
    for (int y = 0; y < kMax; y++) {
      before[x][y] = m_cells[x][y];
      m_merged[x][y] = 0;
    }
  }
  int beforeScore = m_score;
  bool moved = false;
  m_animCount = 0;
  m_gain = 0;
  for (int line = 0; line < m_n; line++) {
    // Cases de la ligne, de l'avant (côté où l'on pousse) vers l'arrière.
    int px[kMax], py[kMax];
    for (int k = 0; k < m_n; k++) {
      switch (dir) {
        case 0: px[k] = m_n - 1 - k; py[k] = line; break;
        case 1: px[k] = line; py[k] = m_n - 1 - k; break;
        case 2: px[k] = k; py[k] = line; break;
        default: px[k] = line; py[k] = k; break;
      }
    }
    uint8_t out[kMax] = {};
    int w = 0;
    bool canMerge = false;
    for (int k = 0; k < m_n; k++) {
      uint8_t v = before[px[k]][py[k]];
      if (!v) continue;
      int dest;
      if (canMerge && out[w - 1] == v) {
        dest = w - 1;
        out[dest] = (uint8_t)(v + 1);
        m_merged[px[dest]][py[dest]] = 1;
        m_gain += 1 << (v + 1);
        canMerge = false;
        moved = true;
      } else {
        dest = w++;
        out[dest] = v;
        canMerge = true;
      }
      if (dest != k) moved = true;
      m_anims[m_animCount++] = Anim{v, (int8_t)px[k], (int8_t)py[k], (int8_t)px[dest], (int8_t)py[dest]};
    }
    for (int k = 0; k < m_n; k++) m_cells[px[k]][py[k]] = out[k];
  }
  if (!moved) {
    m_animCount = 0;
    return false;
  }
  for (int x = 0; x < kMax; x++) {
    for (int y = 0; y < kMax; y++) m_prev[x][y] = before[x][y];
  }
  m_prevScore = beforeScore;
  m_canUndo = true;
  m_score += m_gain;
  if (m_gain > 0) m_gainMs = 0;
  m_animMs = 0;
  spawn();
  if (!m_won) {
    for (int x = 0; x < m_n; x++) {
      for (int y = 0; y < m_n; y++) {
        if (m_cells[x][y] >= 11) {
          m_won = true;
          m_wonMs = 0;
        }
      }
    }
  }
  int s = m_n - 3;
  for (int x = 0; x < m_n; x++) {
    for (int y = 0; y < m_n; y++) m_data->bestTile[s] = max<int>(m_data->bestTile[s], m_cells[x][y]);
  }
  if (!canMove()) {
    m_state = State::Over;
    m_stateMs = 0;
  }
  save();
  return true;
}

// Retour / ON/OFF pendant la partie (Shell) : carte « Pause ».
void G2048App::pause() {
  if (m_state != State::Playing) return;
  save();
  m_state = State::Paused;
  m_stateMs = 0;
}

bool G2048App::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_time += dt;
  m_stateMs += dt;
  bool redraw = in.any() || m_stateMs < 450.0f;
  if (m_animMs < kSlideMs + kPopMs) {
    m_animMs += dt;
    redraw = true;
  }
  if (m_gainMs < 700.0f) {
    m_gainMs += dt;
    redraw = true;
  }
  if (m_wonMs >= 0 && m_wonMs < 2200.0f && m_state != State::Paused) {
    m_wonMs += dt;
    redraw = true;
  }

  switch (m_state) {
    case State::Menu: {
      SettingsList::Result r = m_menu.update(in, dtMs);
      if (r.action == kActPlay) {
        newGame();
      } else if (r.action == kActResume) {
        resume();
      } else if (in.pressed(Key::Back) && !r.consumedBack) {
        finish(shell);
      }
      return true;
    }
    case State::Paused:
      if (in.confirm()) {
        m_state = State::Playing;
        m_stateMs = 0;
      } else if (in.pressed(Key::Back)) {
        save();
        m_state = State::Menu;
        m_stateMs = 0;
        buildMenu(false);
      }
      return true;
    case State::Playing:
    case State::Over: {
      if (in.pressed(Key::Back) && m_state == State::Playing) {  // normalement intercepté par le Shell
        pause();
        return true;
      }
      if (in.pressed(Key::Back)) {
        save();
        m_state = State::Menu;
        m_stateMs = 0;
        buildMenu(false);
        return true;
      }
      if (in.pressed(Key::Backspace) && m_canUndo && m_data->undo) {
        for (int x = 0; x < kMax; x++) {
          for (int y = 0; y < kMax; y++) {
            m_cells[x][y] = m_prev[x][y];
            m_merged[x][y] = 0;
          }
        }
        m_score = m_prevScore;
        m_canUndo = false;
        m_animCount = 0;
        m_animMs = 1000;
        m_spawnX = -1;
        m_state = State::Playing;
        save();
        return true;
      }
      if (m_state == State::Over) {
        if (m_stateMs > 400.0f && in.confirm()) newGame();
        break;
      }
      // Un nouveau coup termine aussitôt l'animation précédente.
      static const Key kKeys[4] = {Key::Right, Key::Down, Key::Left, Key::Up};
      for (int d = 0; d < 4; d++) {
        if (in.pressed(kKeys[d])) {
          move(d);
          break;
        }
      }
      break;
    }
  }
  return redraw;
}

void G2048App::drawTile(Canvas& c, float x, float y, float size, int value, uint8_t a) const {
  float r = size * 0.12f;
  c.fillRoundRect(x, y, size, size, r, tileColor(value), a);
  if (value >= 11) c.strokeRoundRect(x, y, size, size, r, 1.5f, 0xFFFF, (uint8_t)(a * 0.5f));
  char text[12];
  char* q = text;
  appendInt(q, 1 << value);
  *q = 0;
  int scale = 4;
  while (scale > 1 && Canvas::textWidth(text, scale) > size - 8) scale--;
  Color ink = value <= 2 ? toColor(0x776E65) : toColor(0xF9F6F2);
  c.drawTextCentered(text, (int)(x + size / 2 + 0.5f), (int)(y + size / 2 - scale * 4 + 0.5f), scale, ink, a);
}

void G2048App::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_state == State::Menu) {
    float intro = easeOutCubic(m_stateMs / 400.0f);
    c.drawTextCentered("2048", 160, (int)(14 - (1.0f - intro) * 10), 5, toColor(0xEDC22E), alpha(intro));
    for (int i = 0; i < 5; i++) {
      float x = 160 + (i - 2) * 30.0f - 12;
      float y = 66 + fsin(m_time * 0.004f - i * 0.9f) * 3.0f;
      drawTile(c, x, y, 24, i + 1, alpha(intro));
    }
    char text[48];
    char* q = text;
    appendText(q, "Records : ");
    for (int s = 0; s < 3; s++) {
      appendInt(q, m_data->best[s]);
      if (s < 2) appendText(q, " · ");
    }
    *q = 0;
    c.drawTextCentered(text, 160, 98, 1, p.textDim, alpha(intro));
    m_menu.draw(c, p, intro);
    return;
  }

  // Panneau de gauche : titre, score, record.
  int s = m_n - 3;
  c.drawTextCentered("2048", 46, 12, 3, toColor(0xEDC22E));
  const char* labels[2] = {"SCORE", "RECORD"};
  int values[2] = {m_score, max<int>(m_data->best[s], m_score)};
  for (int i = 0; i < 2; i++) {
    float y = 44 + i * 48;
    if (!c.intersects(8, (int)y, 78, 40)) continue;
    drawGlass(c, p, 8, y, 78, 40, 10);
    c.drawTextCentered(labels[i], 47, (int)y + 6, 1, p.textDim);
    char text[12];
    char* q = text;
    appendInt(q, values[i]);
    *q = 0;
    int scale = Canvas::textWidth(text, 2) <= 70 ? 2 : 1;
    c.drawTextCentered(text, 47, (int)y + 19, scale, p.text);
  }
  if (m_gainMs < 700.0f && m_gain > 0) {
    char text[12] = "+";
    char* q = text + 1;
    appendInt(q, m_gain);
    *q = 0;
    float k = m_gainMs / 700.0f;
    c.drawTextCentered(text, 47, (int)(56 - k * 16), 1, p.accent, alpha(1.0f - k));
  }
  c.drawText("Flèches", 10, 150, 1, p.text);
  c.drawText(" : jouer", 10, 160, 1, p.textDim);
  if (m_data->undo) {
    c.drawText("Suppr", 10, 176, 1, p.text);
    c.drawText(" : annuler", 10, 186, 1, p.textDim);
  }
  c.drawText("Retour", 10, 202, 1, p.text);
  c.drawText(m_state == State::Over ? " : menu" : " : pause", 10, 212, 1, p.textDim);

  // Plateau.
  c.fillRoundRect(kBoardX + 2, kBoardY + 3, kBoardSize, kBoardSize, 10, 0x0000, 70);
  c.fillRoundRect(kBoardX, kBoardY, kBoardSize, kBoardSize, 10, toColor(0xBBADA0));
  float size = cellSize();
  for (int x = 0; x < m_n; x++) {
    for (int y = 0; y < m_n; y++) c.fillRoundRect(cellX(x), cellY(y), size, size, size * 0.12f, tileColor(0), 255);
  }
  bool sliding = m_animMs < kSlideMs && m_animCount > 0;
  if (sliding) {
    float t = easeOutCubic(m_animMs / kSlideMs);
    for (int i = 0; i < m_animCount; i++) {
      const Anim& a = m_anims[i];
      drawTile(c, lerp(cellX(a.fx), cellX(a.tx), t), lerp(cellY(a.fy), cellY(a.ty), t), size, a.value, 255);
    }
  } else {
    float k = saturate((m_animMs - kSlideMs) / kPopMs);
    for (int x = 0; x < m_n; x++) {
      for (int y = 0; y < m_n; y++) {
        int v = m_cells[x][y];
        if (!v) continue;
        float scale = 1.0f;
        if (m_animMs < kSlideMs + kPopMs) {
          if (x == m_spawnX && y == m_spawnY) scale = easeOutBack(k) * 0.95f + 0.05f;
          else if (m_merged[x][y]) scale = 1.0f + 0.16f * fsin(k * kPi);
        }
        float sz = size * scale;
        drawTile(c, cellX(x) + (size - sz) / 2, cellY(y) + (size - sz) / 2, sz, v, 255);
      }
    }
  }

  if (m_wonMs >= 0 && m_wonMs < 2200.0f) {
    float o = saturate(m_wonMs / 200.0f) * saturate((2200.0f - m_wonMs) / 300.0f);
    c.fillRoundRect(kBoardX + 30, kBoardY + 90, kBoardSize - 60, 42, 14, toColor(0xEDC22E), alpha(o * 0.95f));
    c.drawTextCentered("2048 !", kBoardX + kBoardSize / 2, kBoardY + 100, 3, 0xFFFF, alpha(o));
  }
  if (m_state == State::Paused) {
    float o = saturate(m_stateMs / 200.0f);
    float w = 180, h = 64, x = kBoardX + (kBoardSize - w) / 2, y = kBoardY + 78 + (1.0f - easeOutCubic(o)) * 12;
    drawGlass(c, p, x, y, w, h, 14, o);
    c.strokeRoundRect(x, y, w, h, 14, 1.5f, p.accent, alpha(o));
    c.drawTextCentered("Pause", (int)(x + w / 2), (int)y + 9, 2, p.text, alpha(o));
    c.drawTextCentered("OK : reprendre", (int)(x + w / 2), (int)y + 32, 1, p.textDim, alpha(o));
    c.drawTextCentered("Retour : menu du jeu", (int)(x + w / 2), (int)y + 45, 1, p.textDim, alpha(o));
  }
  if (m_state == State::Over) {
    float o = saturate(m_stateMs / 300.0f);
    c.fillRoundRect(kBoardX, kBoardY, kBoardSize, kBoardSize, 10, toColor(0xEEE4DA), alpha(o * 0.7f));
    c.drawTextCentered("Perdu !", kBoardX + kBoardSize / 2, kBoardY + 80, 3, toColor(0x776E65), alpha(o));
    c.drawTextCentered("OK : rejouer", kBoardX + kBoardSize / 2, kBoardY + 116, 1, toColor(0x776E65), alpha(o));
    if (m_canUndo && m_data->undo) {
      c.drawTextCentered("Suppr : annuler le coup", kBoardX + kBoardSize / 2, kBoardY + 130, 1, toColor(0x776E65),
                         alpha(o));
    }
  }
}

}  // namespace lw
