#include "ui/folder_app.h"

#include "ui/marquee.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static void appendInt(char*& q, int v) {
  char d[8];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 7);
  while (n > 0) *q++ = d[--n];
}

void FolderApp::configure(const char* name, uint32_t color) {
  m_name = name;
  m_color = color;
  m_count = 0;
  m_desc[0] = 0;
}

bool FolderApp::add(App* app) {
  if (m_count >= kMaxItems) return false;
  m_items[m_count++] = app;
  char* q = m_desc;
  appendInt(q, m_count);
  const char* s = m_count > 1 ? " éléments" : " élément";
  while (*s) *q++ = *s++;
  *q = 0;
  return true;
}

void FolderApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // Les 4 premières apps en miniature, sur un fond assombri.
  float inner = size * 0.78f;
  c.fillRoundRect(cx - inner / 2, cy - inner / 2, inner, inner, inner * 0.2f, 0x0000, (uint8_t)(alpha * 0.22f));
  float cell = inner / 2, mini = cell * 0.78f;
  for (int i = 0; i < 4 && i < m_count; i++) {
    float x = cx - inner / 2 + (i % 2) * cell + (cell - mini) / 2, y = cy - inner / 2 + (i / 2) * cell + (cell - mini) / 2;
    c.fillRoundRect(x, y, mini, mini, mini * 0.24f, m_items[i]->tint(), alpha);
    m_items[i]->drawIcon(c, x + mini / 2, y + mini / 2, mini * 0.8f, alpha);
  }
}

void FolderApp::enter(Shell& shell) {
  m_selected = 0;
  m_stateMs = 0;
  m_child = nullptr;
  m_childDone = false;
  m_phase = Phase::Grid;
  m_animScale = shell.animScale();
  m_scroll.snap(0);
  m_selX.snap(0);
  m_selY.snap(0);
}

void FolderApp::openItem(Shell& shell, int index) {
  m_child = m_items[index];
  m_childDone = false;
  m_openIndex = index;
  m_child->embedIn(&m_childDone);
  m_child->enter(shell);
  m_phase = Phase::Opening;
  m_phaseMs = 0;
}

bool FolderApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_time += dt;
  m_stateMs += dt;
  m_animScale = shell.animScale();
  if (m_phase == Phase::Opening) {
    m_phaseMs += dt;
    if (m_phaseMs >= kOpenMs * m_animScale) m_phase = Phase::InChild;
    return true;
  }
  if (m_phase == Phase::Closing) {
    m_phaseMs += dt;
    if (m_phaseMs >= kCloseMs * m_animScale) {
      m_child->embedIn(nullptr);
      m_child = nullptr;
      m_phase = Phase::Grid;
    }
    return true;
  }
  if (m_child) {
    bool r = m_child->update(shell, in, dtMs);
    if (m_childDone) {
      // Retour à la grille : l'app rétrécit vers sa tuile.
      m_phase = Phase::Closing;
      m_phaseMs = 0;
      m_stateMs = 1000.0f;  // tuiles déjà en place (pas de nouvelle entrée en cascade)
      return true;
    }
    return r;
  }
  bool redraw = in.any() || m_stateMs < 450.0f;
  int x = m_selected % kCols, y = m_selected / kCols;
  int rows = (m_count + kCols - 1) / kCols;
  if (in.pressed(Key::Left)) m_selected = max(0, m_selected - 1);
  if (in.pressed(Key::Right)) m_selected = min(m_count - 1, m_selected + 1);
  if (in.pressed(Key::Up) && y > 0) m_selected -= kCols;
  if (in.pressed(Key::Down) && y < rows - 1) m_selected = min(m_count - 1, m_selected + kCols);
  (void)x;
  static const Key kDigits[9] = {Key::One, Key::Two, Key::Three, Key::Four, Key::Five,
                                 Key::Six, Key::Seven, Key::Eight, Key::Nine};
  for (int i = 0; i < 9 && i < m_count; i++) {
    if (in.pressed(kDigits[i])) {
      if (m_selected == i) {
        openItem(shell, i);
        return true;
      }
      m_selected = i;
    }
  }
  if (m_count > 0 && in.confirm()) {
    openItem(shell, m_selected);
    return true;
  }
  if (in.pressed(Key::Back)) {
    finish(shell);
    return true;
  }
  // Défilement : la ligne choisie reste visible (2 lignes à l'écran).
  int row = m_selected / kCols;
  float target = m_scroll.target;
  if (row * kCellH - target > kCellH) target = (float)((row - 1) * kCellH);
  if (row * kCellH < target) target = (float)(row * kCellH);
  m_scroll.target = target;
  if (m_selected != m_labelSel) {
    m_labelSel = m_selected;
    m_labelMs = 0;
  }
  m_labelMs += dt;
  // Nom trop long pour sa cellule : il défile, l'écran est redessiné.
  if (m_count > 0 && Canvas::textWidth(m_items[m_selected]->name(), 1) > kCellW - 4) redraw = true;
  m_selX.target = (float)(m_selected % kCols);
  m_selY.target = (float)(m_selected / kCols);
  float s = dt * 0.001f;
  if (m_scroll.step(s)) redraw = true;
  if (m_selX.step(s)) redraw = true;
  if (m_selY.step(s)) redraw = true;
  return redraw;
}

RectF FolderApp::tileRect(int index) const {
  float x0 = (kScreenWidth - kCols * kCellW) / 2.0f;
  float x = x0 + (index % kCols) * kCellW + (kCellW - kTile) / 2.0f;
  float y = kTop + (index / kCols) * kCellH - m_scroll.value;
  return RectF{x, y, (float)kTile, (float)kTile};
}

void FolderApp::drawItem(Canvas& c, const Palette& p, int index, float x, float y) const {
  App* app = m_items[index];
  bool selected = index == m_selected;
  float k = easeOutCubic(saturate((m_stateMs - index * 25.0f) / 280.0f));
  // La tuile grossit à mesure que la sélection (animée) s'en approche.
  float dx = absf((float)(index % kCols) - m_selX.value), dy = absf((float)(index / kCols) - m_selY.value);
  float focus = easeOutCubic(saturate(1.0f - max(dx, dy)));
  float grow = focus * (4.0f + fsin(m_time * 0.005f) * 1.0f);
  float size = (kTile + grow) * (0.7f + 0.3f * k);
  float cx = x + kCellW / 2.0f, cy = y + kTile / 2.0f;
  uint8_t a = alpha(k);
  c.fillRoundRect(cx - size / 2 + 2, cy - size / 2 + 3, size, size, size * 0.24f, 0x0000, (uint8_t)(a * 0.3f));
  c.fillRoundRect(cx - size / 2, cy - size / 2, size, size, size * 0.24f, app->tint(), a);
  c.fillRoundRect(cx - size / 2, cy - size / 2, size, size * 0.45f, size * 0.24f, 0xFFFF, (uint8_t)(a * 0.12f));
  app->drawIcon(c, cx, cy, size * 0.62f, a);
  // Nom sous la tuile : celui de la tuile choisie défile s'il dépasse la
  // cellule, les autres sont raccourcis.
  if (selected) {
    drawMarquee(c, app->name(), cx, (int)(y + kTile + 6), kCellW - 4, 1, p.text, a, m_labelMs);
    return;
  }
  char label[16];
  const char* n = app->name();
  int len = 0;
  while (n[len] && len < 15) {
    label[len] = n[len];
    len++;
  }
  label[len] = 0;
  while (len > 3 && Canvas::textWidth(label, 1) > kCellW - 2) {
    label[--len] = 0;
    label[len - 1] = '.';
  }
  c.drawTextCentered(label, (int)cx, (int)(y + kTile + 6), 1, selected ? p.text : p.textDim, a);
}

// Zoom de la tuile ouverte : 0 = taille de la tuile, 1 = plein écran.
void FolderApp::drawZoom(Canvas& c, float zoom) const {
  RectF from = tileRect(m_openIndex);
  RectF r = lerp(from, RectF{0, 0, (float)kScreenWidth, (float)kScreenHeight}, zoom);
  float radius = lerp(from.w * 0.24f, 0.0f, zoom);
  c.fillRoundRect(r.x, r.y, r.w, r.h, radius, m_child->tint());
  float iconSize = lerp(from.w * 0.62f, 130.0f, zoom);
  m_child->drawIcon(c, r.x + r.w * 0.5f, r.y + r.h * 0.5f, iconSize, alpha(1.0f - zoom * 1.2f));
}

void FolderApp::draw(Canvas& c, const Palette& p) const {
  if (m_child && m_phase == Phase::Opening) {
    float k = m_phaseMs / (kOpenMs * m_animScale);
    if (k < kOpenSplit) {
      drawGrid(c, p);
      drawZoom(c, easeInOutCubic(k / kOpenSplit));
    } else {
      m_child->draw(c, p);
      float veil = 1.0f - easeOutCubic((k - kOpenSplit) / (1.0f - kOpenSplit));
      c.fillRect(0, 0, kScreenWidth, kScreenHeight, m_child->tint(), alpha(veil));
    }
    return;
  }
  if (m_child && m_phase == Phase::Closing) {
    float k = m_phaseMs / (kCloseMs * m_animScale);
    if (k < kCloseSplit) {
      m_child->draw(c, p);
      c.fillRect(0, 0, kScreenWidth, kScreenHeight, m_child->tint(), alpha(easeInOutCubic(k / kCloseSplit)));
    } else {
      drawGrid(c, p);
      drawZoom(c, 1.0f - easeInOutCubic((k - kCloseSplit) / (1.0f - kCloseSplit)));
    }
    return;
  }
  if (m_child) {
    m_child->draw(c, p);
    return;
  }
  drawGrid(c, p);
}

void FolderApp::drawGrid(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  float intro = easeOutCubic(m_stateMs / 350.0f);
  // En-tête : pastille de couleur, nom, nombre d'éléments.
  if (c.intersects(0, 0, kScreenWidth, 34)) {
    c.fillRoundRect(12, 10, 18, 18, 5, toColor(m_color), alpha(intro));
    int scale = Canvas::textWidth(m_name, 2) <= 200 ? 2 : 1;
    c.drawText(m_name, 38, scale == 2 ? 11 : 15, scale, p.text, alpha(intro));
    c.drawTextRight(m_desc, 308, 16, 1, p.textDim, alpha(intro));
  }
  Rect saved = c.clip();
  c.setClip(Rect{0, kTop - 6, kScreenWidth, 222 - kTop}.intersected(saved));
  float x0 = (kScreenWidth - kCols * kCellW) / 2.0f;
  for (int i = 0; i < m_count; i++) {
    float x = x0 + (i % kCols) * kCellW, y = kTop + (i / kCols) * kCellH - m_scroll.value;
    if (y > 222 || y + kCellH < kTop - 6) continue;
    drawItem(c, p, i, x, y);
  }
  // Cadre de sélection qui glisse d'une tuile à l'autre.
  if (m_count > 0) {
    float intro = easeOutCubic(saturate(m_stateMs / 300.0f));
    float size = kTile + 8.0f + fsin(m_time * 0.005f) * 1.0f;
    float cx = x0 + m_selX.value * kCellW + kCellW / 2.0f;
    float cy = kTop + m_selY.value * kCellH - m_scroll.value + kTile / 2.0f;
    c.strokeRoundRect(cx - size / 2, cy - size / 2, size, size, size * 0.26f, 2.0f, 0xFFFF, alpha(intro));
  }
  c.setClip(saved);
  if (m_count == 0) {
    c.drawTextCentered("Dossier vide", 160, 110, 1, p.textDim);
  } else if (c.intersects(0, 222, kScreenWidth, 18)) {
    c.drawTextCentered(m_items[m_selected]->description(), 160, 226, 1, p.textDim, alpha(intro));
  }
}

}  // namespace lw
