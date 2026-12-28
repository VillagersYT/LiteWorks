#include "apps/notes_app.h"

#include <string.h>

#include <new>

#include "core/font.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

namespace {

const char kFileName[] = "lwnotes.sav";

struct KeyChar {
  Key key;
  char c;
};
// Lettres comme en mode Alpha de la calculatrice ; 0 = espace.
const KeyChar kLetters[] = {
    {Key::Exp, 'a'},   {Key::Ln, 'b'},     {Key::Log, 'c'},        {Key::Imaginary, 'd'}, {Key::Comma, 'e'},
    {Key::Power, 'f'}, {Key::Sine, 'g'},   {Key::Cosine, 'h'},     {Key::Tangent, 'i'},   {Key::Pi, 'j'},
    {Key::Sqrt, 'k'},  {Key::Square, 'l'}, {Key::Seven, 'm'},      {Key::Eight, 'n'},     {Key::Nine, 'o'},
    {Key::LeftParenthesis, 'p'}, {Key::RightParenthesis, 'q'},     {Key::Four, 'r'},      {Key::Five, 's'},
    {Key::Six, 't'},   {Key::Multiplication, 'u'}, {Key::Division, 'v'}, {Key::One, 'w'},  {Key::Two, 'x'},
    {Key::Three, 'y'}, {Key::Plus, 'z'},   {Key::Zero, ' '},       {Key::Dot, '.'},       {Key::Minus, '-'},
    {Key::Ans, '\''},
};
// Mode chiffres : ce qui est écrit sur les touches ; Ans = espace.
const KeyChar kDigits[] = {
    {Key::Zero, '0'},  {Key::One, '1'},   {Key::Two, '2'},    {Key::Three, '3'}, {Key::Four, '4'},
    {Key::Five, '5'},  {Key::Six, '6'},   {Key::Seven, '7'},  {Key::Eight, '8'}, {Key::Nine, '9'},
    {Key::Dot, '.'},   {Key::Comma, ','}, {Key::Plus, '+'},   {Key::Minus, '-'}, {Key::Multiplication, '*'},
    {Key::Division, '/'}, {Key::LeftParenthesis, '('}, {Key::RightParenthesis, ')'}, {Key::Power, '^'},
    {Key::EE, 'E'},    {Key::Ans, ' '},
};
// Palette (Boîte à outils) : accents, ponctuation, symboles. Seuls ceux que
// la police sait dessiner sont proposés.
const uint32_t kPaletteChars[] = {
    0xE9, 0xE8, 0xEA, 0xEB, 0xE0, 0xE2, 0xE7, 0xF9, 0xFB, 0xF4, 0xEE, 0xEF, 0x153, 0xC7,
    '!', '?', ';', ':', '"', '\'', '(', ')', '[', ']', '{', '}', '<', '>', '=', '+', '-', '*', '/', '%',
    '@', '#', '&', '_', '~', '|', '\\', '$', 0xB0, 0xAB, 0xBB, 0x2192, 0x2190, 0x2191, 0x2193, 0xB2, 0x3C0,
    0x221A, 0x2264, 0x2265, 0x2260, 0x2665, 0x20AC,
};

int utf8Encode(uint32_t cp, char* out) {
  if (cp < 0x80) {
    out[0] = (char)cp;
    return 1;
  }
  if (cp < 0x800) {
    out[0] = (char)(0xC0 | (cp >> 6));
    out[1] = (char)(0x80 | (cp & 0x3F));
    return 2;
  }
  out[0] = (char)(0xE0 | (cp >> 12));
  out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
  out[2] = (char)(0x80 | (cp & 0x3F));
  return 3;
}

inline bool isCont(char c) { return ((uint8_t)c & 0xC0) == 0x80; }

void appendText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}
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

// --- Tuile ----------------------------------------------------------------------

void NotesApp::icon(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Feuille à lignes, coin corné, crayon en biais.
  float w = s * 0.56f, h = s * 0.7f, x = cx - w / 2 - s * 0.05f, y = cy - h / 2;
  c.fillRoundRect(x, y, w, h, s * 0.07f, 0xFFFF, a);
  for (int i = 0; i < 4; i++) {
    float ly = y + h * (0.28f + i * 0.17f);
    c.fillRoundRect(x + w * 0.16f, ly, w * (i == 3 ? 0.4f : 0.68f), s * 0.035f, s * 0.017f, toColor(0x94A3B8), a);
  }
  float px = cx + s * 0.2f, py = cy + s * 0.12f;
  c.fillCapsule(px - s * 0.14f, py + s * 0.2f, px + s * 0.12f, py - s * 0.22f, s * 0.06f, toColor(0xF59E0B), a);
  c.fillCapsule(px - s * 0.14f, py + s * 0.2f, px - s * 0.1f, py + s * 0.13f, s * 0.045f, toColor(0x1F2937), a);
}

const ArenaApp::Info NotesApp::kTile = {
    "Bloc-notes", "Notes et listes, enregistrées", 0xF59E0B, NotesApp::icon, "Outils",
    [](void* arena) -> App* { return new (arena) NotesApp(); },
};

// --- Données ----------------------------------------------------------------------

void NotesApp::load(Shell& shell) {
  memset(&m_file, 0, sizeof(m_file));
  memcpy(m_file.magic, "LWN1", 4);
  size_t length = 0;
  const uint8_t* data = shell.persistence().readRecord(kFileName, length);
  m_storageOk = shell.persistence().status() == Persistence::Status::Active;
  if (!data || length != sizeof(File) || memcmp(data, "LWN1", 4) != 0) return;
  memcpy(&m_file, data, sizeof(File));
  // Contrôle de cohérence : sinon, on repart d'un bloc vide.
  int total = 0;
  bool ok = m_file.count <= kMaxNotes;
  for (int i = 0; ok && i < m_file.count; i++) total += m_file.len[i];
  if (!ok || total != m_file.total || total > kCap) {
    memset(&m_file, 0, sizeof(m_file));
    memcpy(m_file.magic, "LWN1", 4);
  }
}

bool NotesApp::save(Shell& shell) {
  m_dirty = false;
  if (!m_storageOk) return false;
  bool ok = shell.persistence().writeRecord(kFileName, (const uint8_t*)&m_file, sizeof(File));
  m_full = !ok;
  return ok;
}

int NotesApp::offsetOf(int note) const {
  int o = 0;
  for (int i = 0; i < note; i++) o += m_file.len[i];
  return o;
}

int NotesApp::newNote() {
  if (m_file.count >= kMaxNotes) return -1;
  // Nouvelle note en tête : les autres glissent d'un rang.
  for (int i = m_file.count; i > 0; i--) m_file.len[i] = m_file.len[i - 1];
  m_file.len[0] = 0;
  m_file.count++;
  return 0;
}

void NotesApp::deleteNote(int note) {
  int o = offsetOf(note), n = m_file.len[note];
  memmove(m_file.text + o, m_file.text + o + n, (size_t)(m_file.total - o - n));
  m_file.total = (uint16_t)(m_file.total - n);
  for (int i = note; i < m_file.count - 1; i++) m_file.len[i] = m_file.len[i + 1];
  m_file.count--;
}

// La note modifiée remonte en tête (la plus récente d'abord).
void NotesApp::moveToFront(int note) {
  if (note <= 0) return;
  int o = offsetOf(note), n = m_file.len[note];
  // Rotation du texte [0, o + n) par trois renversements (temps linéaire) :
  // la note passe devant les précédentes.
  auto reverse = [this](int a, int b) {
    for (b--; a < b; a++, b--) {
      char t = m_file.text[a];
      m_file.text[a] = m_file.text[b];
      m_file.text[b] = t;
    }
  };
  reverse(0, o);
  reverse(o, o + n);
  reverse(0, o + n);
  uint16_t len = m_file.len[note];
  for (int i = note; i > 0; i--) m_file.len[i] = m_file.len[i - 1];
  m_file.len[0] = len;
}

bool NotesApp::insert(const char* utf8, int bytes) {
  if (m_file.total + bytes > kCap) {
    int k = 0;
    for (const char* s = "Bloc-notes plein"; *s; s++) m_toast[k++] = *s;
    m_toast[k] = 0;
    m_toastMs = 1500;
    return false;
  }
  int at = offsetOf(m_note) + m_cursor;
  memmove(m_file.text + at + bytes, m_file.text + at, (size_t)(m_file.total - at));
  memcpy(m_file.text + at, utf8, (size_t)bytes);
  m_file.total = (uint16_t)(m_file.total + bytes);
  m_file.len[m_note] = (uint16_t)(m_file.len[m_note] + bytes);
  m_cursor += bytes;
  m_modified = m_dirty = true;
  m_saveMs = 0;
  layout();
  return true;
}

void NotesApp::erase() {
  if (m_cursor == 0) return;
  const char* note = m_file.text + offsetOf(m_note);
  int start = m_cursor - 1;
  while (start > 0 && isCont(note[start])) start--;
  int n = m_cursor - start;
  int at = offsetOf(m_note) + start;
  memmove(m_file.text + at, m_file.text + at + n, (size_t)(m_file.total - at - n));
  m_file.total = (uint16_t)(m_file.total - n);
  m_file.len[m_note] = (uint16_t)(m_file.len[m_note] - n);
  m_cursor = start;
  m_modified = m_dirty = true;
  m_saveMs = 0;
  layout();
}

// Ligne `line` (0 : titre) d'une note, limitée à maxChars caractères.
void NotesApp::title(int note, char* out, int maxChars, int line) const {
  const char* s = m_file.text + offsetOf(note);
  int n = m_file.len[note], i = 0;
  for (int l = 0; l < line && i < n; l++) {
    while (i < n && s[i] != '\n') i++;
    if (i < n) i++;
  }
  int chars = 0, o = 0;
  while (i < n && s[i] != '\n' && chars < maxChars && o < 60) {
    out[o++] = s[i++];
    while (i < n && isCont(s[i]) && o < 62) out[o++] = s[i++];
    chars++;
  }
  if (i < n && s[i] != '\n' && o < 60) {
    out[o++] = '.';
    out[o++] = '.';
  }
  out[o] = 0;
}

// --- Éditeur ---------------------------------------------------------------------------

void NotesApp::openNote(int note) {
  m_note = note;
  m_cursor = m_file.len[note];
  m_modified = false;
  m_mode = Mode::Lower;
  m_shiftOnce = m_file.len[note] == 0;  // majuscule au début d'une note neuve
  m_paletteOpen = false;
  m_screen = Screen::Edit;
  m_screenMs = 0;
  layout();
  int line = lineOf(m_cursor);
  m_scroll.snap((float)max(0, line - kVisibleLines + 1) * kLineH);
}

void NotesApp::closeNote(Shell& shell) {
  // Note vide : supprimée en sortant.
  if (m_file.len[m_note] == 0) {
    deleteNote(m_note);
    m_dirty = true;
  } else if (m_modified) {
    moveToFront(m_note);
    m_dirty = true;
  }
  if (m_dirty) save(shell);
  // Sélection : la note éditée (remontée en tête si modifiée).
  if (m_file.count == 0) m_sel = 0;
  else if (m_modified && m_file.len[0]) m_sel = 1;
  else m_sel = clamp(m_note + 1, 0, (int)m_file.count);
  m_screen = Screen::List;
  m_screenMs = 0;
  m_note = -1;
}

// Découpe la note en lignes affichées : retour à la ligne aux espaces, ou
// en plein mot si un mot dépasse la largeur.
void NotesApp::layout() {
  const char* s = m_file.text + offsetOf(m_note);
  int n = m_file.len[m_note];
  m_lineCount = 0;
  m_lines[m_lineCount++] = 0;
  int start = 0, col = 0, lastBreak = -1;
  int i = 0;
  while (i < n && m_lineCount < kMaxLines) {
    char c = s[i];
    if (c == '\n') {
      i++;
      m_lines[m_lineCount++] = (uint16_t)i;
      start = i;
      col = 0;
      lastBreak = -1;
      continue;
    }
    int len = 1;
    while (i + len < n && isCont(s[i + len])) len++;
    if (col == kCols) {
      int cut = lastBreak > start ? lastBreak : i;
      m_lines[m_lineCount++] = (uint16_t)cut;
      start = cut;
      // Recompte des caractères déjà posés sur la nouvelle ligne.
      col = 0;
      for (int k = cut; k < i; k++) col += isCont(s[k]) ? 0 : 1;
      lastBreak = -1;
      continue;
    }
    i += len;
    col++;
    if (c == ' ') lastBreak = i;
  }
}

int NotesApp::lineOf(int cursor) const {
  int line = 0;
  for (int l = 1; l < m_lineCount; l++) {
    if (m_lines[l] <= cursor) line = l;
  }
  return line;
}

int NotesApp::lineEnd(int line) const {
  const char* s = m_file.text + offsetOf(m_note);
  int end = line + 1 < m_lineCount ? m_lines[line + 1] : m_file.len[m_note];
  if (end > m_lines[line] && line + 1 < m_lineCount && s[end - 1] == '\n') end--;
  return end;
}

int NotesApp::columnOf(int cursor, int line) const {
  const char* s = m_file.text + offsetOf(m_note);
  int col = 0;
  for (int k = m_lines[line]; k < cursor; k++) col += isCont(s[k]) ? 0 : 1;
  return col;
}

int NotesApp::offsetAt(int line, int column) const {
  const char* s = m_file.text + offsetOf(m_note);
  int i = m_lines[line], end = lineEnd(line), col = 0;
  while (i < end && col < column) {
    i++;
    while (i < end && isCont(s[i])) i++;
    col++;
  }
  return i;
}

void NotesApp::buildPalette() {
  m_paletteCount = 0;
  const uint8_t* unknown = font::glyph('?');
  for (uint32_t cp : kPaletteChars) {
    if (m_paletteCount >= kMaxPalette) break;
    if (cp != '?' && font::glyph(cp) == unknown) continue;  // non dessinable
    m_palette[m_paletteCount++] = cp;
  }
}

void NotesApp::typeKey(const Input& in) {
  const KeyChar* map = m_mode == Mode::Digits ? kDigits : kLetters;
  int count = m_mode == Mode::Digits ? (int)(sizeof(kDigits) / sizeof(kDigits[0]))
                                     : (int)(sizeof(kLetters) / sizeof(kLetters[0]));
  for (int k = 0; k < count; k++) {
    if (!in.pressed(map[k].key)) continue;
    char c = map[k].c;
    bool upper = m_mode == Mode::Upper || (m_mode == Mode::Lower && m_shiftOnce);
    bool letter = c >= 'a' && c <= 'z';
    if (upper && letter) c = (char)(c - 32);
    if (!insert(&c, 1)) continue;
    if (letter) m_shiftOnce = false;
    // Majuscule automatique en début de phrase (après « . », « ! », « ? »).
    if (c == ' ' && m_mode == Mode::Lower && m_cursor >= 2) {
      char prev = m_file.text[offsetOf(m_note) + m_cursor - 2];
      if (prev == '.' || prev == '!' || prev == '?') m_shiftOnce = true;
    }
  }
}

void NotesApp::updateEdit(Shell& shell, const Input& in, uint32_t dtMs) {
  if (m_paletteOpen) {
    int cols = kPaletteCols, n = m_paletteCount;
    if (in.pressed(Key::Left)) m_paletteSel = (m_paletteSel + n - 1) % n;
    if (in.pressed(Key::Right)) m_paletteSel = (m_paletteSel + 1) % n;
    if (in.pressed(Key::Up)) m_paletteSel = (m_paletteSel - cols + n * 4) % n;
    if (in.pressed(Key::Down)) m_paletteSel = (m_paletteSel + cols) % n;
    if (in.confirm()) {
      char buf[4];
      insert(buf, utf8Encode(m_palette[m_paletteSel], buf));
      m_paletteOpen = false;
    }
    if (in.pressed(Key::Back) || in.pressed(Key::Toolbox)) m_paletteOpen = false;
    return;
  }
  if (in.pressed(Key::Back)) {
    closeNote(shell);
    return;
  }
  if (in.pressed(Key::Toolbox)) {
    m_paletteOpen = true;
    return;
  }
  // Modes de saisie : Alpha fait tourner abc → ABC → 123 ; Shift = une
  // majuscule.
  if (in.pressed(Key::Alpha)) {
    m_mode = m_mode == Mode::Lower ? Mode::Upper : (m_mode == Mode::Upper ? Mode::Digits : Mode::Lower);
    m_shiftOnce = false;
  }
  if (in.pressed(Key::Shift)) {
    if (m_mode == Mode::Digits) m_mode = Mode::Lower;
    m_shiftOnce = !m_shiftOnce;
  }
  if (in.pressed(Key::Backspace)) erase();
  if (in.pressed(Key::Exe) || in.pressed(Key::OK)) {
    char nl = '\n';
    if (insert(&nl, 1) && m_mode == Mode::Lower) m_shiftOnce = true;
  }
  typeKey(in);

  // Curseur.
  const char* s = m_file.text + offsetOf(m_note);
  if (in.pressed(Key::Left) && m_cursor > 0) {
    m_cursor--;
    while (m_cursor > 0 && isCont(s[m_cursor])) m_cursor--;
  }
  if (in.pressed(Key::Right) && m_cursor < m_file.len[m_note]) {
    m_cursor++;
    while (m_cursor < m_file.len[m_note] && isCont(s[m_cursor])) m_cursor++;
  }
  if (in.pressed(Key::Up) || in.pressed(Key::Down)) {
    int line = lineOf(m_cursor), col = columnOf(m_cursor, line);
    int target = line + (in.pressed(Key::Up) ? -1 : 1);
    if (target < 0) m_cursor = 0;
    else if (target >= m_lineCount) m_cursor = m_file.len[m_note];
    else m_cursor = offsetAt(target, col);
  }
  if (in.any()) m_blinkMs = 0;

  // Enregistrement après une courte pause dans la frappe.
  if (m_dirty) {
    m_saveMs += (float)dtMs;
    if (m_saveMs >= 700.0f) save(shell);
  }

  // Défilement : la ligne du curseur reste visible.
  int line = lineOf(m_cursor);
  float top = m_scroll.target;
  float y = (float)(line * kLineH);
  if (y < top) top = y;
  if (y > top + (kVisibleLines - 1) * kLineH) top = y - (kVisibleLines - 1) * kLineH;
  m_scroll.target = max(0.0f, top);
}

// --- App ------------------------------------------------------------------------------

void NotesApp::enter(Shell& shell) {
  m_shell = &shell;
  // Construite à l'instant (réserve) : on relit les notes ; sinon l'état est
  // intact (retour depuis l'accueil).
  if (memcmp(m_file.magic, "LWN1", 4) != 0) load(shell);
  if (m_screen == Screen::Edit && (m_note < 0 || m_note >= m_file.count)) m_screen = Screen::List;
  m_screenMs = 0;
  m_confirmDelete = false;
  buildPalette();
}

bool NotesApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_time += dt;
  m_screenMs += dt;
  m_blinkMs += dt;
  bool redraw = in.any() || m_screenMs < 400.0f;
  if (m_toastMs > 0) {
    m_toastMs = max(0.0f, m_toastMs - dt);
    redraw = true;
  }
  if (m_screen == Screen::Edit) {
    updateEdit(shell, in, dtMs);
    // Curseur clignotant : une image toutes les 500 ms suffit.
    if ((int)(m_blinkMs / 500.0f) != (int)((m_blinkMs - dt) / 500.0f)) redraw = true;
  } else {
    int rows = m_file.count + 1;
    if (m_confirmDelete) {
      if (in.confirm() || in.pressed(Key::Backspace)) {
        deleteNote(m_sel - 1);
        save(shell);
        m_sel = clamp(m_sel, 0, (int)m_file.count);
        m_confirmDelete = false;
      } else if (in.pressed(Key::Back)) {
        m_confirmDelete = false;
      }
    } else {
      if (in.pressed(Key::Up)) m_sel = (m_sel + rows - 1) % rows;
      if (in.pressed(Key::Down)) m_sel = (m_sel + 1) % rows;
      if (in.pressed(Key::Backspace) && m_sel > 0) m_confirmDelete = true;
      if (in.confirm()) {
        if (m_sel == 0) {
          int n = newNote();
          if (n >= 0) {
            openNote(n);
          } else {
            int k = 0;
            for (const char* s = "40 notes au maximum"; *s; s++) m_toast[k++] = *s;
            m_toast[k] = 0;
            m_toastMs = 1500;
          }
        } else {
          openNote(m_sel - 1);
        }
      } else if (in.pressed(Key::Back)) {
        if (m_dirty) save(shell);
        finish(shell);
        return true;
      }
    }
    m_listHl.target = (float)m_sel;
    float view = 6.0f;  // lignes de 28 px visibles
    float top = m_listScroll.target;
    if (m_sel < top) top = (float)m_sel;
    if (m_sel > top + view - 1) top = (float)m_sel - view + 1;
    m_listScroll.target = max(0.0f, top);
  }
  float s = dt * 0.001f;
  if (m_scroll.step(s)) redraw = true;
  if (m_listScroll.step(s)) redraw = true;
  if (m_listHl.step(s)) redraw = true;
  return redraw;
}

// --- Dessin ----------------------------------------------------------------------------

void NotesApp::drawList(Canvas& c, const Palette& p) const {
  float intro = easeOutCubic(m_screenMs / 350.0f);
  icon(c, 22, 18, 24, alpha(intro));
  c.drawText("Bloc-notes", 40, 10, 2, p.text, alpha(intro));
  char count[24];
  char* q = count;
  appendInt(q, m_file.count);
  appendText(q, m_file.count > 1 ? " notes" : " note");
  *q = 0;
  c.drawTextRight(count, 310, 16, 1, p.textDim, alpha(intro));

  const float top = 38, rowH = 28;
  drawGlass(c, p, 8, top - 4, 304, rowH * 6 + 8, 12, intro);
  Rect saved = c.clip();
  c.setClip(Rect{8, (int)top - 2, 304, (int)(rowH * 6 + 4)}.intersected(saved));
  float hy = top + (m_listHl.value - m_listScroll.value) * rowH;
  c.fillRoundRect(12, hy + 1, 296, rowH - 2, 8, p.accent, alpha(intro * 0.25f));
  c.strokeRoundRect(12, hy + 1, 296, rowH - 2, 8, 1.0f, p.accent, alpha(intro * 0.8f));
  for (int r = 0; r <= m_file.count; r++) {
    float y = top + (r - m_listScroll.value) * rowH;
    if (y < top - rowH || y > top + rowH * 6) continue;
    if (!c.intersects(0, (int)y, kScreenWidth, (int)rowH)) continue;
    if (r == 0) {
      c.fillCircle(26, y + rowH / 2, 8, p.accent, alpha(intro));
      c.fillCapsule(22, y + rowH / 2, 30, y + rowH / 2, 1.2f, 0xFFFF, alpha(intro));
      c.fillCapsule(26, y + rowH / 2 - 4, 26, y + rowH / 2 + 4, 1.2f, 0xFFFF, alpha(intro));
      c.drawText("Nouvelle note", 42, (int)y + 10, 1, p.accent, alpha(intro));
      continue;
    }
    int note = r - 1;
    char line[64];
    title(note, line, 38, 0);
    if (!line[0]) {
      char* t = line;
      appendText(t, "(sans titre)");
      *t = 0;
    }
    c.drawText(line, 18, (int)y + 5, 1, p.text, alpha(intro));
    title(note, line, 42, 1);
    c.drawText(line, 18, (int)y + 16, 1, p.textDim, alpha(intro));
    char size[16];
    char* t = size;
    appendInt(t, m_file.len[note]);
    appendText(t, " car.");
    *t = 0;
    c.drawTextRight(size, 302, (int)y + 5, 1, p.textDim, alpha(intro));
  }
  c.setClip(saved);

  // Place utilisée.
  float k = (float)m_file.total / (float)kCap;
  c.fillRoundRect(12, 212, 140, 5, 2.5f, p.textDim, alpha(intro * 0.3f));
  c.fillRoundRect(12, 212, 140 * k, 5, 2.5f, k > 0.9f ? toColor(0xEF4444) : p.accent, alpha(intro));
  char used[32];
  q = used;
  appendInt(q, m_file.total);
  appendText(q, " / ");
  appendInt(q, kCap);
  appendText(q, " car.");
  *q = 0;
  c.drawText(used, 158, 210, 1, p.textDim, alpha(intro));
  const char* hint = m_storageOk ? "OK : ouvrir  Suppr : supprimer" : "Sauvegarde indisponible";
  c.drawTextCentered(hint, 160, 226, 1, m_storageOk ? p.textDim : toColor(0xF87171), alpha(intro));

  if (m_confirmDelete) {
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, 110);
    drawGlass(c, p, 50, 84, 220, 72, 14);
    c.strokeRoundRect(50, 84, 220, 72, 14, 1.5f, toColor(0xEF4444));
    c.drawTextCentered("Supprimer cette note ?", 160, 98, 1, p.text);
    char t[48];
    title(m_sel - 1, t, 30, 0);
    c.drawTextCentered(t, 160, 114, 1, p.textDim);
    c.drawTextCentered("OK : supprimer   Retour : garder", 160, 136, 1, p.text);
  }
}

void NotesApp::drawEdit(Canvas& c, const Palette& p) const {
  // En-tête : titre de la note, mode de saisie, taille.
  char t[64];
  title(m_note, t, 30, 0);
  if (!t[0]) {
    char* q = t;
    appendText(q, "Nouvelle note");
    *q = 0;
  }
  if (c.intersects(0, 0, kScreenWidth, 26)) {
    c.drawText(t, 10, 9, 1, p.text);
    static const char* const kModes[3] = {"abc", "ABC", "123"};
    const char* mode = kModes[(int)m_mode];
    bool shift = m_shiftOnce && m_mode == Mode::Lower;
    int w = Canvas::textWidth(shift ? "Abc" : mode, 1) + 12;
    c.fillRoundRect(310 - (float)w, 6, (float)w, 15, 7.5f, p.accent, 230);
    c.drawTextCentered(shift ? "Abc" : mode, 310 - w / 2, 10, 1, 0xFFFF);
    char size[16];
    char* q = size;
    appendInt(q, m_file.len[m_note]);
    *q = 0;
    c.drawTextRight(size, 304 - w, 10, 1, p.textDim);
  }

  // Feuille.
  drawGlass(c, p, 4, kTextTop - 6, 312, kTextBottom - kTextTop + 10, 10);
  Rect saved = c.clip();
  c.setClip(Rect{4, kTextTop - 4, 312, kTextBottom - kTextTop + 6}.intersected(saved));
  const char* s = m_file.text + offsetOf(m_note);
  int first = max(0, (int)(m_scroll.value / kLineH) - 1);
  int curLine = lineOf(m_cursor);
  for (int l = first; l < m_lineCount && l < first + kVisibleLines + 2; l++) {
    float y = kTextTop + l * kLineH - m_scroll.value;
    if (!c.intersects(0, (int)y - 1, kScreenWidth, kLineH + 1)) continue;
    c.fillRect(10, (int)y + kLineH - 2, 300, 1, p.textDim, 28);  // lignes du cahier
    int a = m_lines[l], b = lineEnd(l);
    char buf[kCols * 3 + 2];
    int n = min(b - a, (int)sizeof(buf) - 1);
    memcpy(buf, s + a, (size_t)n);
    buf[n] = 0;
    c.drawText(buf, 10, (int)y + 1, 1, p.text);
    if (l == curLine && (int)(m_blinkMs / 500.0f) % 2 == 0) {
      int x = 10 + columnOf(m_cursor, l) * font::kAdvance;
      c.fillRect(x - 1, (int)y - 1, 2, kLineH - 1, p.accent);
    }
  }
  if (m_file.len[m_note] == 0) {
    c.drawText("Écrivez ici...", 14, kTextTop + 1, 1, p.textDim, 120);
    if ((int)(m_blinkMs / 500.0f) % 2 == 0) c.fillRect(9, kTextTop - 1, 2, kLineH - 1, p.accent);
  }
  c.setClip(saved);

  // Aide.
  if (c.intersects(0, 216, kScreenWidth, 24)) {
    c.drawTextCentered("Alpha : abc/ABC/123  Shift : Maj  Outils : symboles", 160, 218, 1, p.textDim);
    c.drawTextCentered("EXE : ligne  Suppr : effacer  0 : espace  Retour", 160, 229, 1, p.textDim);
  }
  if (m_paletteOpen) drawPalette(c, p);
  if (m_toastMs > 0) {
    int w = Canvas::textWidth(m_toast, 1) + 20;
    c.fillRoundRect(160 - w / 2.0f, 110, (float)w, 20, 10, 0x0000, 200);
    c.drawTextCentered(m_toast, 160, 116, 1, 0xFFFF);
  }
}

void NotesApp::drawPalette(Canvas& c, const Palette& p) const {
  const int cell = 26, cols = kPaletteCols;
  int rows = (m_paletteCount + cols - 1) / cols;
  float w = cols * cell + 16, h = rows * cell + 34, x = 160 - w / 2, y = 120 - h / 2;
  c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, 90);
  drawGlass(c, p, x, y, w, h, 14);
  c.strokeRoundRect(x, y, w, h, 14, 1.5f, p.accent);
  c.drawTextCentered("Symboles", 160, (int)y + 8, 1, p.textDim);
  for (int i = 0; i < m_paletteCount; i++) {
    float cx = x + 8 + (i % cols) * cell, cy = y + 24 + (i / cols) * cell;
    if (i == m_paletteSel) c.fillRoundRect(cx + 1, cy + 1, cell - 2, cell - 2, 6, p.accent, 220);
    char buf[4];
    int n = utf8Encode(m_palette[i], buf);
    buf[n] = 0;
    c.drawTextCentered(buf, (int)(cx + cell / 2), (int)(cy + 5), 2, i == m_paletteSel ? 0xFFFF : p.text);
  }
}

void NotesApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_screen == Screen::Edit) {
    drawEdit(c, p);
  } else {
    drawList(c, p);
    if (m_toastMs > 0) {
      int w = Canvas::textWidth(m_toast, 1) + 20;
      c.fillRoundRect(160 - w / 2.0f, 110, (float)w, 20, 10, 0x0000, 200);
      c.drawTextCentered(m_toast, 160, 116, 1, 0xFFFF);
    }
  }
}

}  // namespace lw
