#include "ui/home_organizer.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

namespace {

// Lettres comme en mode Alpha de la calculatrice.
struct LetterKey {
  Key key;
  char letter;
};
const LetterKey kLetters[] = {
    {Key::Exp, 'a'},         {Key::Ln, 'b'},       {Key::Log, 'c'},    {Key::Imaginary, 'd'},
    {Key::Comma, 'e'},       {Key::Power, 'f'},    {Key::Sine, 'g'},   {Key::Cosine, 'h'},
    {Key::Tangent, 'i'},     {Key::Pi, 'j'},       {Key::Sqrt, 'k'},   {Key::Square, 'l'},
    {Key::Seven, 'm'},       {Key::Eight, 'n'},    {Key::Nine, 'o'},   {Key::LeftParenthesis, 'p'},
    {Key::RightParenthesis, 'q'}, {Key::Four, 'r'}, {Key::Five, 's'},  {Key::Six, 't'},
    {Key::Multiplication, 'u'}, {Key::Division, 'v'}, {Key::One, 'w'}, {Key::Two, 'x'},
    {Key::Three, 'y'},       {Key::Plus, 'z'},     {Key::Minus, ' '},  {Key::Zero, '0'},
    {Key::Dot, '-'},
};

void appendInt(char*& q, int v) {
  char d[8];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 7);
  while (n > 0) *q++ = d[--n];
}

}  // namespace

void HomeOrganizer::open(Shell& shell) {
  m_shell = &shell;
  m_cursor = 0;
  m_holding = false;
  m_renaming = false;
  m_toastMs = 0;
  m_rowCount = 0;
  rebuild(shell);
  snapRows();
  m_scroll.snap(0);
  m_highlight.snap(0);
}

void HomeOrganizer::snapRows() {
  for (int r = 0; r < m_rowCount; r++) {
    m_rowPos[r] = (float)r;
    m_rowDepth[r] = (float)m_rows[r].depth;
  }
  m_rowsMoving = false;
}

void HomeOrganizer::flatten(const HomeLayout& l, uint8_t container, int depth) {
  for (int i = 0; i < l.count; i++) {
    if (l.nodes[i].parent != container) continue;
    if (m_rowCount >= HomeLayout::kMaxNodes) return;
    m_rows[m_rowCount++] = Row{(int8_t)i, (uint8_t)depth};
    if (l.nodes[i].folder && depth < HomeLayout::kMaxDepth) flatten(l, (uint8_t)l.nodes[i].key, depth + 1);
  }
}

void HomeOrganizer::rebuild(Shell& shell) {
  // Anciennes places, retrouvées par identité (empreinte de l'app ou
  // dossier) : les lignes qui changent de rang ou de niveau glissent.
  const int oldCount = m_rowCount;
  HomeLayout::Node oldId[HomeLayout::kMaxNodes + 1];
  float oldPos[HomeLayout::kMaxNodes + 1], oldDepth[HomeLayout::kMaxNodes + 1];
  for (int r = 0; r < oldCount; r++) {
    oldId[r] = m_rowId[r];
    oldPos[r] = m_rowPos[r];
    oldDepth[r] = m_rowDepth[r];
  }
  const HomeLayout& l = shell.layout();
  m_rowCount = 0;
  flatten(l, HomeLayout::kHome, 0);
  m_rows[m_rowCount++] = Row{-1, 0};  // « Nouveau dossier »
  m_cursor = clamp(m_cursor, 0, m_rowCount - 1);
  for (int r = 0; r < m_rowCount; r++) {
    HomeLayout::Node id{};
    if (m_rows[r].node >= 0) {
      id = l.nodes[m_rows[r].node];
      id.parent = 0;
    } else {
      id.folder = 2;
    }
    m_rowId[r] = id;
    m_rowPos[r] = (float)r;
    m_rowDepth[r] = (float)m_rows[r].depth;
    for (int o = 0; o < oldCount; o++) {
      if (oldId[o].key == id.key && oldId[o].folder == id.folder) {
        m_rowPos[r] = oldPos[o];
        m_rowDepth[r] = oldDepth[o];
        break;
      }
    }
    if (m_rowPos[r] != (float)r || m_rowDepth[r] != (float)m_rows[r].depth) m_rowsMoving = true;
  }
}

int HomeOrganizer::rowOfNode(int node) const {
  for (int r = 0; r < m_rowCount; r++) {
    if (m_rows[r].node == node) return r;
  }
  return -1;
}

int HomeOrganizer::findNode(const HomeLayout& l, const HomeLayout::Node& n) const {
  for (int i = 0; i < l.count; i++) {
    if (l.nodes[i].key == n.key && l.nodes[i].folder == n.folder) return i;
  }
  return -1;
}

void HomeOrganizer::applied(Shell& shell) {
  shell.applyExtensions();
  rebuild(shell);
}

void HomeOrganizer::startRename(int folder, bool fresh) {
  const HomeLayout& l = m_shell->layout();
  m_renameFolder = folder;
  m_renameFresh = fresh;
  m_renaming = true;
  m_len = 0;
  if (!fresh) {
    const char* n = l.folders[folder].name;
    while (n[m_len] && m_len < HomeLayout::kNameSize - 1) {
      m_text[m_len] = n[m_len];
      m_len++;
    }
  }
  m_text[m_len] = 0;
  m_upper = m_len == 0;
}

void HomeOrganizer::updateRename(Shell& shell, const Input& in) {
  HomeLayout& l = shell.layout();
  if (in.pressed(Key::Back)) {
    m_renaming = false;
    if (m_renameFresh) {
      l.deleteFolder(l.nodeOfFolder(m_renameFolder));  // création annulée
      applied(shell);
    }
    return;
  }
  if (in.pressed(Key::Shift)) m_upper = !m_upper;
  if (in.pressed(Key::Backspace) && m_len > 0) m_text[--m_len] = 0;
  for (const LetterKey& k : kLetters) {
    if (!in.pressed(k.key) || m_len >= HomeLayout::kNameSize - 1) continue;
    char ch = k.letter;
    if (m_upper && ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    m_text[m_len++] = ch;
    m_text[m_len] = 0;
    m_upper = false;
  }
  if (in.confirm() && m_len > 0) {
    char* name = l.folders[m_renameFolder].name;
    for (int i = 0; i < HomeLayout::kNameSize; i++) name[i] = i < m_len ? m_text[i] : 0;
    m_renaming = false;
    applied(shell);
  }
}

bool HomeOrganizer::update(Shell& shell, const Input& in, uint32_t dtMs, bool& redraw) {
  float dt = (float)dtMs;
  m_time += dt;
  if (m_toastMs > 0) {
    m_toastMs = max(0.0f, m_toastMs - dt);
    redraw = true;
  }
  if (in.any()) redraw = true;
  if (m_renaming) {
    updateRename(shell, in);
    return false;
  }
  HomeLayout& l = shell.layout();
  const Row& row = m_rows[m_cursor];

  if (m_holding) {
    int node = findNode(l, m_held);
    bool moved = false;
    if (node >= 0) {
      if (in.pressed(Key::Up)) moved = l.moveUp(node);
      if (in.pressed(Key::Down)) moved = l.moveDown(node);
      if (in.pressed(Key::Left)) moved = l.moveOut(node);
    }
    if (moved) {
      applied(shell);
      int r = rowOfNode(findNode(l, m_held));
      if (r >= 0) m_cursor = r;
    }
    if (in.confirm() || in.pressed(Key::Back) || node < 0) m_holding = false;
  } else {
    if (in.pressed(Key::Up)) m_cursor = (m_cursor + m_rowCount - 1) % m_rowCount;
    if (in.pressed(Key::Down)) m_cursor = (m_cursor + 1) % m_rowCount;
    if (in.pressed(Key::Back)) return true;
    if (row.node < 0) {
      if (in.confirm()) {
        // Nouveau dossier, nommé tout de suite.
        int n = l.createFolder("Dossier", (int)(m_time / 97.0f) % kFolderColorCount);
        if (n < 0) {
          int k = 0;
          for (const char* s = "Plus de place pour un dossier"; *s; s++) m_toast[k++] = *s;
          m_toast[k] = 0;
          m_toastMs = 1600;
        } else {
          applied(shell);
          m_cursor = max(0, rowOfNode(n));
          startRename((int)l.nodes[n].key, true);
        }
      }
    } else {
      const HomeLayout::Node& n = l.nodes[row.node];
      if (in.pressed(Key::Exe)) {
        m_holding = true;
        m_held = n;
      } else if (n.folder) {
        HomeLayout::Folder& f = l.folders[n.key];
        if (in.pressed(Key::OK)) startRename((int)n.key, false);
        if (in.pressed(Key::Left) || in.pressed(Key::Right)) {
          f.color = (f.color + (in.pressed(Key::Left) ? kFolderColorCount - 1 : 1)) % kFolderColorCount;
          applied(shell);
        }
        if (in.pressed(Key::Backspace)) {
          l.deleteFolder(row.node);
          applied(shell);
        }
      } else if (in.pressed(Key::OK) || in.pressed(Key::Left) || in.pressed(Key::Right)) {
        int ext = shell.nodeExtension(row.node);
        if (ext >= 0) {
          shell.setExtensionEnabled(ext, !shell.extensionEnabled(ext));
          rebuild(shell);
        }
      }
    }
  }

  // Défilement : la ligne choisie reste visible.
  float view = (float)(kBottom - kTop);
  float y = (float)(m_cursor * kRowH);
  float target = m_scroll.target;
  if (y - target > view - kRowH) target = y - view + kRowH;
  if (y < target) target = y;
  m_scroll.target = max(0.0f, target);
  m_highlight.target = (float)m_cursor;
  float s = dt * 0.001f;
  if (m_scroll.step(s)) redraw = true;
  if (m_highlight.step(s)) redraw = true;
  if (m_holding) redraw = true;
  // Lignes qui glissent vers leur nouvelle place (amorti, ~150 ms).
  if (m_rowsMoving) {
    float k = min(1.0f, dt * 0.016f);
    bool moving = false;
    for (int r = 0; r < m_rowCount; r++) {
      float tp = (float)r, td = (float)m_rows[r].depth;
      m_rowPos[r] += (tp - m_rowPos[r]) * k;
      m_rowDepth[r] += (td - m_rowDepth[r]) * k;
      if (absf(tp - m_rowPos[r]) < 0.01f) m_rowPos[r] = tp;
      if (absf(td - m_rowDepth[r]) < 0.01f) m_rowDepth[r] = td;
      if (m_rowPos[r] != tp || m_rowDepth[r] != td) moving = true;
    }
    m_rowsMoving = moving;
    redraw = true;
  }
  return false;
}

void HomeOrganizer::drawRow(Canvas& c, const Palette& p, int index, float y, uint8_t a) const {
  const Row& row = m_rows[index];
  Shell& shell = *m_shell;
  const HomeLayout& l = shell.layout();
  float x = 22.0f + m_rowDepth[index] * 16.0f;
  // Fil d'arborescence.
  for (int d = 0; d < row.depth; d++) {
    c.fillRect((int)(24 + d * 16.0f + 3), (int)y, 1, kRowH, p.textDim, (uint8_t)(a * 0.35f));
  }
  if (row.node < 0) {
    c.strokeRoundRect(x, y + 3, 16, 16, 4, 1.2f, p.accent, a);
    c.fillCapsule(x + 8, y + 7, x + 8, y + 15, 1.0f, p.accent, a);
    c.fillCapsule(x + 4, y + 11, x + 12, y + 11, 1.0f, p.accent, a);
    c.drawText("Nouveau dossier", (int)x + 24, (int)y + 7, 1, p.accent, a);
    return;
  }
  const HomeLayout::Node& n = l.nodes[row.node];
  if (n.folder) {
    const HomeLayout::Folder& f = l.folders[n.key];
    Color col = toColor(kFolderColors[clamp((int)f.color, 0, kFolderColorCount - 1)]);
    c.fillRoundRect(x, y + 5, 8, 4, 1.5f, col, a);
    c.fillRoundRect(x, y + 7, 17, 12, 3, col, a);
    c.drawText(f.name, (int)x + 24, (int)y + 7, 1, p.text, a);
    int items = 0;
    for (int i = 0; i < l.count; i++) items += l.nodes[i].parent == (uint8_t)n.key;
    char s[16];
    char* q = s;
    appendInt(q, items);
    *q = 0;
    c.drawTextRight(s, 296, (int)y + 7, 1, p.textDim, a);
    return;
  }
  int ext = shell.nodeExtension(row.node);
  if (ext < 0) return;
  const App* app = shell.extension(ext);
  bool on = shell.extensionEnabled(ext);
  uint8_t ia = on ? a : (uint8_t)(a / 2);
  c.fillRoundRect(x, y + 3, 17, 17, 4, app->tint(), ia);
  app->drawIcon(c, x + 8.5f, y + 11.5f, 12, ia);
  c.drawText(app->name(), (int)x + 24, (int)y + 7, 1, on ? p.text : p.textDim, a);
  // Interrupteur.
  float sx = 272, sy = y + 6;
  c.fillRoundRect(sx, sy, 24, 12, 6, on ? p.accent : p.textDim, (uint8_t)(a * (on ? 0.9f : 0.4f)));
  c.fillCircle(on ? sx + 18 : sx + 6, sy + 6, 4.5f, 0xFFFF, a);
}

void HomeOrganizer::draw(Canvas& c, const Palette& p, float opacity) const {
  uint8_t a = alpha(opacity);
  drawGlass(c, p, 10, kTop - 4, 300, kBottom - kTop + 8, -1, opacity);
  Rect saved = c.clip();
  c.setClip(Rect{10, kTop - 2, 300, kBottom - kTop + 4}.intersected(saved));
  float hy = kTop + m_highlight.value * kRowH - m_scroll.value;
  Color hl = m_holding ? toColor(0xF59E0B) : p.accent;
  c.fillRoundRect(14, hy, 292, kRowH, 7, hl, alpha(opacity * (m_holding ? 0.4f : 0.22f)));
  c.strokeRoundRect(14, hy, 292, kRowH, 7, m_holding ? 2.0f : 1.0f, hl, alpha(opacity * 0.8f));
  // La ligne tenue est dessinée en dernier (par-dessus celles qui glissent).
  for (int pass = 0; pass < 2; pass++) {
    for (int r = 0; r < m_rowCount; r++) {
      bool held = m_holding && r == m_cursor;
      if (held != (pass == 1)) continue;
      float y = kTop + m_rowPos[r] * kRowH - m_scroll.value;
      if (y > kBottom || y + kRowH < kTop - 2) continue;
      if (!c.intersects(0, (int)y, kScreenWidth, kRowH)) continue;
      drawRow(c, p, r, y, a);
    }
  }
  c.setClip(saved);

  // Aide selon la ligne.
  const char* l1;
  const char* l2;
  const Row& row = m_rows[m_cursor];
  const HomeLayout& lay = m_shell->layout();
  if (m_holding) {
    l1 = "↑↓ déplacer (entre dans les dossiers)  ← sortir";
    l2 = "OK : poser";
  } else if (row.node < 0) {
    l1 = "OK : créer un dossier";
    l2 = "Retour : Paramètres";
  } else if (lay.nodes[row.node].folder) {
    l1 = "OK : renommer   ←→ couleur   Suppr : supprimer";
    l2 = "EXE : déplacer   Retour : Paramètres";
  } else {
    l1 = "OK : activer / désactiver";
    l2 = "EXE : déplacer   Retour : Paramètres";
  }
  c.drawTextCentered(l1, 160, 214, 1, p.text, a);
  c.drawTextCentered(l2, 160, 226, 1, p.textDim, a);

  if (m_toastMs > 0) {
    int w = Canvas::textWidth(m_toast, 1) + 20;
    c.fillRoundRect(160 - w / 2.0f, 110, (float)w, 20, 10, 0x0000, 190);
    c.drawTextCentered(m_toast, 160, 116, 1, 0xFFFF);
  }

  if (m_renaming) {
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, 110);
    drawGlass(c, p, 16, 66, 288, 108, 16);
    c.strokeRoundRect(16, 66, 288, 108, 16, 1.5f, p.accent);
    c.drawTextCentered("Nom du dossier", 160, 76, 1, p.textDim);
    c.fillRoundRect(30, 92, 260, 26, 8, p.surface, 220);
    c.drawText(m_text, 38, 98, 2, p.text);
    if ((int)(m_time / 450.0f) % 2 == 0) {
      int cx = 38 + Canvas::textWidth(m_text, 2) + 1;
      c.fillRect(cx, 96, 2, 18, p.accent);
    }
    c.drawTextCentered(m_upper ? "Lettres (comme Alpha)  · MAJ" : "Lettres (comme Alpha)", 160, 126, 1, p.textDim);
    c.drawTextCentered("Shift : Maj   - : espace   Suppr : effacer", 160, 140, 1, p.textDim);
    c.drawTextCentered("OK : valider   Retour : annuler", 160, 156, 1, p.text);
  }
}

}  // namespace lw
