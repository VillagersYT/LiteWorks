#include "apps/python_app.h"

#include <new>

#include "platform/platform.h"
#include "script/console_help.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

namespace {

constexpr int kPanelX = 6, kPanelY = 26, kPanelW = 308, kPanelH = 176;
constexpr int kTextX = 12, kTextY = 31, kRow = 10, kVisible = 16;
constexpr int kAdvance = 6;
constexpr uint32_t kErrorColor = 0xEF4444;
constexpr uint32_t kSlice = 20000;   // instructions par tranche
constexpr uint32_t kFrameMs = 12;    // calcul par image au plus

struct KeyChar {
  Key key;
  char c;
};
// Lettres (alpha) : disposition du clavier NumWorks.
constexpr KeyChar kLetters[] = {
    {Key::Exp, 'a'},   {Key::Ln, 'b'},    {Key::Log, 'c'},    {Key::Imaginary, 'd'}, {Key::Comma, 'e'},
    {Key::Power, 'f'}, {Key::Sine, 'g'},  {Key::Cosine, 'h'}, {Key::Tangent, 'i'},   {Key::Pi, 'j'},
    {Key::Sqrt, 'k'},  {Key::Square, 'l'}, {Key::Seven, 'm'}, {Key::Eight, 'n'},     {Key::Nine, 'o'},
    {Key::LeftParenthesis, 'p'}, {Key::RightParenthesis, 'q'}, {Key::Four, 'r'},     {Key::Five, 's'},
    {Key::Six, 't'},   {Key::Multiplication, 'u'}, {Key::Division, 'v'}, {Key::One, 'w'}, {Key::Two, 'x'},
    {Key::Three, 'y'}, {Key::Plus, 'z'},
};
struct KeyText {
  Key key;
  const char* text;
};
// Alpha : quelques symboles en plus des lettres.
constexpr KeyText kAlphaExtra[] = {{Key::Minus, " "}, {Key::Dot, "_"}, {Key::Zero, "\""}};
// Shift : symboles de Python.
constexpr KeyText kShifted[] = {
    {Key::LeftParenthesis, "["}, {Key::RightParenthesis, "]"}, {Key::Dot, ":"},   {Key::Zero, " "},
    {Key::Plus, "\""},           {Key::Minus, "_"},            {Key::Multiplication, "%"},
    {Key::Division, "#"},        {Key::Power, "<"},            {Key::Square, ">"},
};
// Touches ordinaires.
constexpr KeyText kKeys[] = {
    {Key::Zero, "0"},  {Key::One, "1"},   {Key::Two, "2"},   {Key::Three, "3"}, {Key::Four, "4"},
    {Key::Five, "5"},  {Key::Six, "6"},   {Key::Seven, "7"}, {Key::Eight, "8"}, {Key::Nine, "9"},
    {Key::Dot, "."},   {Key::Comma, ","}, {Key::Plus, "+"},  {Key::Minus, "-"}, {Key::Multiplication, "*"},
    {Key::Division, "/"}, {Key::LeftParenthesis, "("}, {Key::RightParenthesis, ")"}, {Key::Power, "**"},
    {Key::Square, "**2"}, {Key::XNT, "x"}, {Key::EE, "e"}, {Key::Ans, "_"}, {Key::Imaginary, "="},
    {Key::Sqrt, "sqrt("}, {Key::Sine, "sin("}, {Key::Cosine, "cos("}, {Key::Tangent, "tan("},
    {Key::Exp, "exp("}, {Key::Ln, "log("}, {Key::Log, "log10("}, {Key::Pi, "pi"},
};
// Palette (touche var).
constexpr const char* kSymbols[] = {"=", "==", "!=", "<", ">", "<=", ">=", ":",
                                    "[", "]", "\"", "'", "_", "%", "#", " "};
constexpr int kSymbolCount = (int)(sizeof(kSymbols) / sizeof(kSymbols[0]));

bool isCont(char c) { return ((uint8_t)c & 0xC0) == 0x80; }
int chars(const char* s, int n) {
  int k = 0;
  for (int i = 0; i < n; i++) k += isCont(s[i]) ? 0 : 1;
  return k;
}
// Position (octets) du k-ième caractère.
int byteOf(const char* s, int n, int k) {
  int i = 0;
  while (i < n && k > 0) {
    i++;
    while (i < n && isCont(s[i])) i++;
    k--;
  }
  return i;
}
bool sameText(const char* a, int n, const char* b) {
  int i = 0;
  for (; i < n; i++) {
    if (b[i] != a[i]) return false;
  }
  return b[i] == 0;
}
void trim(const char* s, int n, int& a, int& b) {
  a = 0;
  b = n;
  while (a < b && s[a] == ' ') a++;
  while (b > a && s[b - 1] == ' ') b--;
}

// La ligne appelle une suite : « : » final, parenthèse ouverte, « \ » final.
bool needsMore(const char* s, int n) {
  int depth = 0, end = n;
  char quote = 0;
  for (int i = 0; i < n; i++) {
    char c = s[i];
    if (quote) {
      if (c == '\\') i++;
      else if (c == quote) quote = 0;
      continue;
    }
    if (c == '#') {
      end = i;
      break;
    }
    if (c == '"' || c == '\'') quote = c;
    else if (c == '(' || c == '[') depth++;
    else if (c == ')' || c == ']') depth--;
  }
  while (end > 0 && s[end - 1] == ' ') end--;
  return depth > 0 || (end > 0 && (s[end - 1] == ':' || s[end - 1] == '\\'));
}

int indentOf(const char* s, int n) {
  int k = 0;
  while (k < n && s[k] == ' ') k++;
  return k;
}

}  // namespace

// --- Icône ------------------------------------------------------------------------

// Fenêtre de terminal : invite « >>> » et curseur.
const ArenaApp::Info PythonApp::kTile = {"Python", "Console Python (LiteScript)", 0x3776AB, PythonApp::icon, nullptr,
                                         PythonApp::create};

App* PythonApp::create(void* arena) {
  // [machine virtuelle][PythonApp][réserve de travail] (sharedVm() = début).
  uint8_t* base = (uint8_t*)arena;
  uint8_t* self = base + kArenaAlign(sizeof(script::Vm));
  PythonApp* app = new (self) PythonApp();
  app->setArena(self + kArenaAlign(sizeof(PythonApp)), kArenaSize);
  return app;
}

void PythonApp::icon(Canvas& c, float cx, float cy, float size, uint8_t alpha) {
  float w = size * 0.74f, h = size * 0.6f, t = size * 0.035f;
  float x = cx - w * 0.5f, y = cy - h * 0.5f;
  c.strokeRoundRect(x, y, w, h, size * 0.09f, t * 1.6f, 0xFFFF, alpha);
  c.fillRect((int)(x + t), (int)(y + h * 0.2f), (int)(w - 2 * t), (int)(t * 1.4f + 0.5f) + 1, 0xFFFF, alpha);
  float s = h * 0.17f, by = cy + h * 0.1f;
  for (int i = 0; i < 3; i++) {
    float px = x + w * 0.16f + (float)i * s * 1.15f;
    c.fillCapsule(px, by - s, px + s * 0.8f, by, t, 0xFFFF, alpha);
    c.fillCapsule(px + s * 0.8f, by, px, by + s, t, 0xFFFF, alpha);
  }
  float ux = x + w * 0.16f + 3.6f * s;
  c.fillCapsule(ux, by + s, ux + s * 1.2f, by + s, t, 0xFFFF, alpha);
}

// --- Historique -------------------------------------------------------------------

void PythonApp::add(Kind kind, const char* text, int length) {
  // Un texte long est coupé en plusieurs enregistrements de 250 octets.
  while (length > 250) {
    int cut = 250;
    while (cut > 0 && isCont(text[cut])) cut--;
    add(kind, text, cut);
    text += cut;
    length -= cut;
  }
  int need = length + 2;
  while (m_historyUsed + need > kHistory && m_historyUsed > 0) {
    int first = 2 + (uint8_t)m_history[1];
    __builtin_memmove(m_history, m_history + first, m_historyUsed - first);
    m_historyUsed -= first;
  }
  m_history[m_historyUsed] = (char)kind;
  m_history[m_historyUsed + 1] = (char)length;
  __builtin_memcpy(m_history + m_historyUsed + 2, text, length);
  m_historyUsed += need;
  m_recall = -1;
  relayout();
}

int PythonApp::rowsOf(int at) const {
  Kind kind = (Kind)m_history[at];
  int n = (uint8_t)m_history[at + 1];
  int total = chars(m_history + at + 2, n) + (kind == kInput || kind == kMore ? 4 : 0);
  return total == 0 ? 1 : (total + kCols - 1) / kCols;
}

void PythonApp::relayout() {
  m_rows = 0;
  for (int at = 0; at < m_historyUsed; at += 2 + (uint8_t)m_history[at + 1]) m_rows += rowsOf(at);
}

void PythonApp::write(const char* text, int length) {
  int start = 0;
  for (int i = 0; i <= length; i++) {
    if (i == length || text[i] == '\n') {
      add(kOutput, text + start, i - start);
      start = i + 1;
    }
  }
}

void PythonApp::clearScreen() {
  m_historyUsed = 0;
  m_rows = 0;
  m_scroll = 0;
  m_recall = -1;
}

uint32_t PythonApp::checksum() const {
  uint32_t h = 2166136261u;
  const script::Image& im = m_session.image();
  for (uint32_t i = 0; i < im.size(); i++) h = (h ^ im.data()[i]) * 16777619u;
  for (int i = 0; i < m_blockLength; i++) h = (h ^ (uint8_t)block()[i]) * 16777619u;
  return h;
}

// --- Ouverture -------------------------------------------------------------------

void PythonApp::enter(Shell&) {
  m_catOpen = m_paletteOpen = false;
  m_catAnim.snap(0);
  m_scroll = 0;
  m_blink = 0;
  if (!m_arena || m_arenaSize < kArenaSize) {
    clearScreen();
    add(kError, "Mémoire de la console non disponible.", 37);
    return;
  }
  bool lost = script::sharedVmOwner() != this || (m_started && checksum() != m_sum);
  script::sharedVmOwner() = this;
  if (!m_started) {
    m_started = m_session.begin(m_arena, script::ReplSession::kArenaSize, script::sharedVm(), *this);
    clearScreen();
    add(kInfo, "Console Python (LiteScript). help() : outils,", 46);
    add(kInfo, "boîte à outils : catalogue. reset : tout oublier.", 50);
  } else if (lost || m_running) {
    m_session.reset();
    m_blockLength = 0;
    m_running = false;
    add(kInfo, "Session réinitialisée (mémoire reprise par une autre app).", 59);
  }
  remember();
}

// --- Saisie -----------------------------------------------------------------------

void PythonApp::insert(const char* s) {
  int n = 0;
  while (s[n]) n++;
  if (m_length + n > kLine) return;
  for (int i = m_length; i >= m_cursor; i--) m_line[i + n] = m_line[i];
  for (int i = 0; i < n; i++) m_line[m_cursor + i] = s[i];
  m_length += n;
  m_cursor += n;
  m_line[m_length] = 0;
}

void PythonApp::erase() {
  if (m_cursor == 0) return;
  int n = 1;
  bool spaces = true;
  for (int i = 0; i < m_cursor; i++) spaces = spaces && m_line[i] == ' ';
  if (spaces && m_cursor >= 2) {
    n = m_cursor % 2 ? 1 : 2;  // retrait : deux espaces d'un coup
  } else {
    while (m_cursor - n > 0 && isCont(m_line[m_cursor - n])) n++;
  }
  for (int i = m_cursor - n; i <= m_length - n; i++) m_line[i] = m_line[i + n];
  m_length -= n;
  m_cursor -= n;
}

void PythonApp::recall(int dir) {
  int found = -1;
  for (int at = 0; at < m_historyUsed; at += 2 + (uint8_t)m_history[at + 1]) {
    Kind k = (Kind)m_history[at];
    int n = (uint8_t)m_history[at + 1];
    if ((k != kInput && k != kMore) || n == 0) continue;
    int a, b;
    trim(m_history + at + 2, n, a, b);
    if (a == b) continue;
    if (dir < 0 && (m_recall < 0 || at < m_recall)) found = at;
    if (dir > 0 && m_recall >= 0 && at > m_recall) {
      found = at;
      break;
    }
  }
  if (found < 0) {
    if (dir > 0) {
      m_recall = -1;
      m_length = m_cursor = 0;
      m_line[0] = 0;
    }
    return;
  }
  m_recall = found;
  int n = (uint8_t)m_history[found + 1];
  if (n > kLine) n = kLine;
  __builtin_memcpy(m_line, m_history + found + 2, n);
  m_line[n] = 0;
  m_length = m_cursor = n;
}

void PythonApp::execute(const char* source, int length) {
  script::ReplSession::Status st = m_session.submit(source, length);
  if (st == script::ReplSession::Status::Error) {
    const char* e = m_session.error();
    int n = 0;
    while (e[n]) n++;
    add(kError, e, n);
    remember();
    return;
  }
  m_running = true;
  m_runMs = 0;
}

void PythonApp::finishRun() {
  m_running = false;
  if (m_session.status() == script::ReplSession::Status::Error) {
    const char* e = m_session.error();
    int n = 0;
    while (e[n]) n++;
    add(kError, e, n);
  }
  remember();
}

void PythonApp::submit() {
  int a, b;
  trim(m_line, m_length, a, b);
  bool blank = a == b;
  int indent = 0;
  m_recall = -1;
  m_scroll = 0;
  if (m_blockLength == 0) {
    add(kInput, m_line, m_length);
    if (blank) {
      // Rien.
    } else if (sameText(m_line + a, b - a, "clear") || sameText(m_line + a, b - a, "clear()")) {
      clearScreen();
    } else if (sameText(m_line + a, b - a, "reset") || sameText(m_line + a, b - a, "reset()")) {
      m_session.reset();
      add(kInfo, "Session réinitialisée : variables et fonctions oubliées.", 57);
      remember();
    } else if (needsMore(m_line, m_length)) {
      __builtin_memcpy(block(), m_line, m_length);
      block()[m_length] = '\n';
      m_blockLength = m_length + 1;
      indent = indentOf(m_line, m_length) + (needsMore(m_line, m_length) && m_line[b - 1] == ':' ? 2 : 0);
      remember();
    } else {
      execute(m_line, m_length);
    }
  } else {
    add(kMore, m_line, m_length);
    if (blank) {
      int n = m_blockLength;
      m_blockLength = 0;
      execute(block(), n);
    } else if (m_blockLength + m_length + 1 > (int)kBlockCapacity) {
      m_blockLength = 0;
      add(kError, "Bloc trop long (768 octets au plus).", 36);
      remember();
    } else {
      __builtin_memcpy(block() + m_blockLength, m_line, m_length);
      m_blockLength += m_length;
      block()[m_blockLength++] = '\n';
      indent = indentOf(m_line, m_length) + (m_line[b - 1] == ':' ? 2 : 0);
      remember();
    }
  }
  if (indent > 40) indent = 40;
  for (int i = 0; i < indent; i++) m_line[i] = ' ';
  m_length = m_cursor = indent;
  m_line[m_length] = 0;
}

bool PythonApp::handleKey(const Input& in) {
  if (in.pressed(Key::Up) || in.pressed(Key::Down)) {
    int dir = in.pressed(Key::Up) ? -1 : 1;
    if (m_shift) {
      m_scroll -= dir * 4;
      m_shift = false;
    } else {
      recall(dir);
    }
    return true;
  }
  if (in.pressed(Key::Left)) {
    if (m_cursor > 0) {
      m_cursor--;
      while (m_cursor > 0 && isCont(m_line[m_cursor])) m_cursor--;
    }
    return true;
  }
  if (in.pressed(Key::Right)) {
    if (m_cursor < m_length) {
      m_cursor++;
      while (m_cursor < m_length && isCont(m_line[m_cursor])) m_cursor++;
    }
    return true;
  }
  if (in.pressed(Key::Shift)) {
    m_shift = !m_shift;
    return true;
  }
  if (in.pressed(Key::Alpha)) {
    if (m_shift) {
      m_alpha = m_alpha == Alpha::Upper ? Alpha::Off : Alpha::Upper;
      m_shift = false;
    } else {
      m_alpha = m_alpha == Alpha::Off    ? Alpha::Once
                : m_alpha == Alpha::Once ? Alpha::Locked
                                         : Alpha::Off;
    }
    return true;
  }
  if (in.pressed(Key::Toolbox)) {
    m_catOpen = true;
    m_shift = false;
    return true;
  }
  if (in.pressed(Key::Var)) {
    m_paletteOpen = true;
    m_shift = false;
    return true;
  }
  if (in.pressed(Key::Backspace)) {
    erase();
    return true;
  }
  if (in.confirm()) {
    submit();
    return true;
  }
  // Caractères.
  const char* text = nullptr;
  char letter[2] = {0, 0};
  if (m_alpha != Alpha::Off) {
    for (const KeyChar& k : kLetters) {
      if (in.pressed(k.key)) {
        bool upper = m_alpha == Alpha::Upper || m_shift;
        letter[0] = upper ? (char)(k.c - 32) : k.c;
        text = letter;
      }
    }
    for (const KeyText& k : kAlphaExtra) {
      if (!text && in.pressed(k.key)) text = k.text;
    }
    if (text && m_alpha == Alpha::Once) m_alpha = Alpha::Off;
  }
  if (!text && m_shift) {
    for (const KeyText& k : kShifted) {
      if (in.pressed(k.key)) text = k.text;
    }
  }
  if (!text) {
    for (const KeyText& k : kKeys) {
      if (in.pressed(k.key)) text = k.text;
    }
  }
  if (!text) return false;
  insert(text);
  m_shift = false;
  m_scroll = 0;
  return true;
}

// --- Catalogue et palette -----------------------------------------------------------

int PythonApp::catalogRows() const {
  if (m_catLevel == 0) return script::helpCategoryCount();
  int n = 0;
  for (int i = 0; i < script::helpCount(); i++) n += script::helpEntry(i).category == m_catCat ? 1 : 0;
  return n;
}

int PythonApp::entryIn(int category, int k) const {
  for (int i = 0; i < script::helpCount(); i++) {
    if (script::helpEntry(i).category != category) continue;
    if (k-- == 0) return i;
  }
  return 0;
}

bool PythonApp::updateCatalog(const Input& in) {
  if (!in.any()) return false;
  int rows = catalogRows();
  int& row = m_catLevel == 0 ? m_catCat : m_catRow;
  if (in.pressed(Key::Toolbox) || (in.pressed(Key::Back) && m_catLevel == 0)) {
    m_catOpen = false;
  } else if (in.pressed(Key::Up)) {
    row = (row + rows - 1) % rows;
  } else if (in.pressed(Key::Down)) {
    row = (row + 1) % rows;
  } else if (m_catLevel == 0 && (in.confirm() || in.pressed(Key::Right))) {
    m_catLevel = 1;
    m_catRow = 0;
  } else if (m_catLevel == 1 && (in.pressed(Key::Back) || in.pressed(Key::Left))) {
    m_catLevel = 0;
  } else if (m_catLevel == 1 && in.confirm()) {
    insert(script::helpEntry(entryIn(m_catCat, m_catRow)).insert);
    m_catOpen = false;
  }
  return true;
}

bool PythonApp::updatePalette(const Input& in) {
  if (!in.any()) return false;
  if (in.pressed(Key::Var) || in.pressed(Key::Back)) {
    m_paletteOpen = false;
  } else if (in.pressed(Key::Left)) {
    m_paletteChoice = (m_paletteChoice + kSymbolCount - 1) % kSymbolCount;
  } else if (in.pressed(Key::Right)) {
    m_paletteChoice = (m_paletteChoice + 1) % kSymbolCount;
  } else if (in.pressed(Key::Up) || in.pressed(Key::Down)) {
    m_paletteChoice = (m_paletteChoice + kSymbolCount / 2) % kSymbolCount;
  } else if (in.confirm()) {
    insert(kSymbols[m_paletteChoice]);
    m_paletteOpen = false;
  }
  return true;
}

// --- Mise à jour ---------------------------------------------------------------------

bool PythonApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  bool redraw = false;
  uint32_t phase = m_blink / 530;
  m_blink += dtMs;
  if (m_blink / 530 != phase) redraw = true;
  m_catAnim.target = m_catOpen ? 1.0f : 0.0f;
  if (m_catAnim.step((float)dtMs * 0.001f)) redraw = true;

  if (!m_started) {
    if (in.pressed(Key::Back)) finish(shell);
    return redraw;
  }
  if (m_running) {
    if (in.pressed(Key::Back)) {
      m_session.interrupt();
      finishRun();
      return true;
    }
    int before = m_historyUsed + m_rows;
    uint32_t start = platform::millis();
    script::ReplSession::Status st;
    do {
      st = m_session.run(kSlice);
    } while (st == script::ReplSession::Status::Running && platform::millis() - start < kFrameMs);
    uint32_t spin = m_runMs / 250;
    m_runMs += dtMs;
    if (st != script::ReplSession::Status::Running) {
      finishRun();
      return true;
    }
    return redraw || before != m_historyUsed + m_rows || spin != m_runMs / 250;
  }
  if (m_catOpen) return updateCatalog(in) || redraw;
  if (m_paletteOpen) return updatePalette(in) || redraw;
  if (in.pressed(Key::Back)) {
    m_shift = false;
    if (m_length > 0 && indentOf(m_line, m_length) < m_length) {
      m_length = m_cursor = 0;
      m_line[0] = 0;
    } else if (m_blockLength > 0) {
      m_blockLength = 0;
      m_length = m_cursor = 0;
      m_line[0] = 0;
      add(kInfo, "(bloc annulé)", 14);
      remember();
    } else {
      finish(shell);
    }
    return true;
  }
  if (in.any()) {
    if (handleKey(in)) {
      m_blink = 0;
      redraw = true;
    }
  }
  // Défilement borné.
  int editorRows = (4 + chars(m_line, m_length) + 1 + kCols - 1) / kCols;
  int maxScroll = max(0, m_rows + editorRows - kVisible);
  m_scroll = clamp(m_scroll, 0, maxScroll);
  return redraw;
}

// --- Dessin --------------------------------------------------------------------------

void PythonApp::drawText(Canvas& c, const char* s, int n, int x, int y, Color color) const {
  char buf[kCols * 4 + 1];
  if (n > kCols * 4) n = kCols * 4;
  __builtin_memcpy(buf, s, n);
  buf[n] = 0;
  c.drawText(buf, x, y, 1, color);
}

void PythonApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  FontStyle font = c.font();
  if (font == FontStyle::Segments) c.setFont(FontStyle::Smooth);
  c.drawText("Python", 12, 6, 2, p.text);
  c.drawText("LiteScript", 12 + Canvas::textWidth("Python", 2) + 8, 12, 1, p.textDim);
  // Modificateurs.
  const char* badge = m_alpha == Alpha::Upper    ? "ABC"
                      : m_alpha == Alpha::Locked ? "abc"
                      : m_alpha == Alpha::Once   ? "a"
                                                 : nullptr;
  float right = 312;
  if (badge) {
    float w = (float)Canvas::textWidth(badge, 1) + 12;
    c.fillRoundRect(right - w, 8, w, 13, 6.5f, p.accent);
    c.drawText(badge, (int)(right - w + 6), 11, 1, 0xFFFF);
    right -= w + 4;
  }
  if (m_shift) {
    float w = (float)Canvas::textWidth("shift", 1) + 12;
    c.fillRoundRect(right - w, 8, w, 13, 6.5f, p.textDim);
    c.drawText("shift", (int)(right - w + 6), 11, 1, 0xFFFF);
  }

  drawGlass(c, p, kPanelX, kPanelY, kPanelW, kPanelH);
  Rect saved = c.clip();
  c.setClip(Rect{kPanelX + 2, kPanelY + 3, kPanelW - 4, kPanelH - 6}.intersected(saved));

  int editorRows = m_running ? 1 : (4 + chars(m_line, m_length) + 1 + kCols - 1) / kCols;
  int total = m_rows + editorRows;
  int first = max(0, total - kVisible - m_scroll);
  Color red = toColor(kErrorColor);
  int row = 0;
  // Historique.
  for (int at = 0; at < m_historyUsed && row < first + kVisible; at += 2 + (uint8_t)m_history[at + 1]) {
    int rows = rowsOf(at);
    if (row + rows <= first) {
      row += rows;
      continue;
    }
    Kind kind = (Kind)m_history[at];
    const char* s = m_history + at + 2;
    int n = (uint8_t)m_history[at + 1];
    int prefix = kind == kInput || kind == kMore ? 4 : 0;
    Color color = kind == kError ? red : kind == kInfo ? p.textDim : p.text;
    for (int k = 0; k < rows; k++, row++) {
      if (row < first || row >= first + kVisible) continue;
      int y = kTextY + (row - first) * kRow;
      int from = k * kCols - (k ? prefix : 0), count = kCols - (k ? 0 : prefix);
      if (k == 0 && prefix) c.drawText(kind == kInput ? ">>>" : "...", kTextX, y, 1, p.accent);
      int a = byteOf(s, n, from), b = byteOf(s, n, from + count);
      drawText(c, s + a, b - a, kTextX + (k ? 0 : prefix) * kAdvance, y, color);
    }
  }
  // Saisie (ou calcul en cours).
  int y0 = kTextY + (m_rows - first) * kRow;
  if (m_running) {
    static const char* const kDots[] = {"   ", ".  ", ".. ", "..."};
    char text[64] = "Calcul en cours";
    int n = 15;
    for (const char* d = kDots[(m_runMs / 250) % 4]; *d; d++) text[n++] = *d;
    const char* tail = "  (Retour : interrompre)";
    while (*tail) text[n++] = *tail++;
    text[n] = 0;
    c.drawText(text, kTextX, y0, 1, p.textDim);
  } else {
    if (y0 > -kRow && y0 < kPanelY + kPanelH) c.drawText(m_blockLength ? "..." : ">>>", kTextX, y0, 1, p.accent);
    for (int k = 0; k < editorRows; k++) {
      int y = y0 + k * kRow;
      int from = k * kCols - (k ? 4 : 0), count = kCols - (k ? 0 : 4);
      int a = byteOf(m_line, m_length, from), b = byteOf(m_line, m_length, from + count);
      drawText(c, m_line + a, b - a, kTextX + (k ? 0 : 4) * kAdvance, y, p.text);
    }
    if (!m_catOpen && !m_paletteOpen && (m_blink / 530) % 2 == 0) {
      int pos = 4 + chars(m_line, m_cursor);
      int cy = y0 + (pos / kCols) * kRow, cx = kTextX + (pos % kCols) * kAdvance;
      c.fillRect(cx - 1, cy - 1, 1, 10, p.accent);
    }
  }
  c.setClip(saved);
  // Ascenseur.
  if (total > kVisible) {
    float vh = (float)(kPanelH - 8), barH = max(vh * kVisible / (float)total, 12.0f);
    float barY = (float)kPanelY + 4 + (vh - barH) * (float)first / (float)(total - kVisible);
    c.fillRoundRect(kPanelX + kPanelW - 5, barY, 3, barH, 1.5f, p.textDim, 150);
  }

  // Rappel des touches.
  const char* l1 = m_running ? "Retour : interrompre le calcul"
                             : "OK : exécuter   ↑↓ : rappel   shift ↑↓ : défiler";
  const char* l2 = "alpha : abc   var : symboles   boîte à outils : aide";
  c.drawTextCentered(l1, 160, 208, 1, p.text, 230);
  c.drawTextCentered(l2, 160, 222, 1, p.textDim);

  if (m_paletteOpen) drawPalette(c, p);
  drawCatalog(c, p);
  c.setFont(font);
}

void PythonApp::drawPalette(Canvas& c, const Palette& p) const {
  const float cell = 30, pad = 6;
  float w = cell * (kSymbolCount / 2) + pad * 2, h = cell * 2 + pad * 2 + 14;
  float x = 160 - w * 0.5f, y = 112;
  drawGlass(c, p, x, y, w, h);
  c.fillRoundRect(x, y, w, h, p.radius, p.surface, 235);
  c.strokeRoundRect(x, y, w, h, p.radius, 1, p.accent, 150);
  c.drawTextCentered("Symboles", (int)(x + w * 0.5f), (int)y + 6, 1, p.textDim);
  for (int i = 0; i < kSymbolCount; i++) {
    int col = i % (kSymbolCount / 2), r = i / (kSymbolCount / 2);
    float cx = x + pad + col * cell, cy = y + pad + 14 + r * cell;
    bool on = i == m_paletteChoice;
    if (on) c.fillRoundRect(cx + 2, cy + 2, cell - 4, cell - 4, 7, p.accent);
    const char* label = kSymbols[i][0] == ' ' ? "␣" : kSymbols[i];
    if (kSymbols[i][0] == ' ') label = "esp";
    int scale = Canvas::textWidth(label, 2) <= (int)cell - 6 ? 2 : 1;
    c.drawTextCentered(label, (int)(cx + cell * 0.5f), (int)(cy + cell * 0.5f - 4 * scale), scale,
                       on ? (Color)0xFFFF : p.text);
  }
}

void PythonApp::drawCatalog(Canvas& c, const Palette& p) const {
  float e = m_catAnim.value;
  if (e <= 0.01f) return;
  float o = saturate(e);
  uint8_t a = alpha(o);
  float x = 14, y = 8 + (1.0f - e) * 16.0f, w = 292, h = 216;
  c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(o * 0.3f));
  drawGlass(c, p, x, y, w, h, -1, o);
  c.fillRoundRect(x, y, w, h, p.radius, p.surface, alpha(o * 0.9f));
  c.strokeRoundRect(x, y, w, h, p.radius, 1, p.accent, alpha(o * 0.6f));
  bool level1 = m_catLevel == 1;
  int rows = catalogRows();
  int sel = level1 ? m_catRow : m_catCat;
  int hy = (int)y + 7;
  if (level1) {
    c.drawText("‹", (int)x + 10, hy, 1, p.accent, a);
    c.drawText(script::helpCategory(m_catCat), (int)x + 20, hy, 1, p.accent, a);
  } else {
    c.drawText("Outils de la console", (int)x + 10, hy, 1, p.accent, a);
  }
  const int rowH = 15, visible = level1 ? 7 : 11, top = (int)y + 22;
  int firstRow = clamp(sel - visible / 2, 0, max(0, rows - visible));
  for (int r = firstRow; r < rows && r < firstRow + visible; r++) {
    int ry = top + (r - firstRow) * rowH;
    bool on = r == sel;
    if (on) c.fillRoundRect(x + 8, (float)ry, w - 16, rowH, 7, p.accent, alpha(o * 0.85f));
    Color color = on ? (Color)0xFFFF : p.text;
    if (!level1) {
      c.drawText(script::helpCategory(r), (int)x + 16, ry + 4, 1, color, a);
      c.drawTextRight("›", (int)(x + w) - 16, ry + 4, 1, on ? (Color)0xFFFF : p.textDim, a);
    } else {
      const script::HelpEntry& en = script::helpEntry(entryIn(m_catCat, r));
      c.drawText(en.syntax, (int)x + 16, ry + 4, 1, color, a);
    }
  }
  if (level1 && rows > 0) {
    // Explication, coupée aux espaces.
    const script::HelpEntry& en = script::helpEntry(entryIn(m_catCat, sel));
    float by = (float)(top + visible * rowH + 4);
    c.fillRoundRect(x + 8, by, w - 16, 58, 8, p.surface, alpha(o * 0.6f));
    const char* s = en.text;
    int n = 0;
    while (s[n]) n++;
    int at = 0, line = 0;
    const int cap = 44;
    while (at < n && line < 4) {
      int end = at, k = 0, space = -1;
      while (end < n && k < cap) {
        if (s[end] == ' ') space = end;
        end++;
        while (end < n && isCont(s[end])) end++;
        k++;
      }
      if (end < n && space > at) end = space;
      if (line == 3 && end < n) end = byteOf(s + at, n - at, cap - 1) + at;
      drawText(c, s + at, end - at, (int)x + 16, (int)by + 5 + line * 12, p.text);
      at = end;
      while (at < n && s[at] == ' ') at++;
      line++;
    }
  }
  const char* hint = level1 ? "OK : insérer   ← : catégories" : "OK : ouvrir   Retour : fermer";
  c.drawTextCentered(hint, (int)(x + w * 0.5f), (int)(y + h) - 14, 1, p.textDim, a);
}

}  // namespace lw
