#include "apps/maths_console.h"

#include "ui/backdrop.h"

namespace lw {

using math::Report;

namespace {

// Historique (panneau de verre) et ligne de saisie.
constexpr int kPanelX = 8, kPanelY = 28, kPanelW = 304, kPanelH = 146;
constexpr int kInX = 16, kInW = 288;
constexpr int kViewTop = kPanelY + 4, kViewH = kPanelH - 8;
constexpr float kEditorX = 8, kEditorY = 178, kEditorW = 304, kEditorH = 28;
constexpr int kLine = 11;      // ligne en échelle 1
constexpr int kPromptW = 10;   // « > » devant la saisie
constexpr int kInLines = 2;    // saisie : 2 lignes au plus
constexpr int kAnsLines = 3;   // réponse en échelle 1 : 3 lignes au plus
constexpr int kAdvance = 6;    // font::kAdvance

// Catalogue.
constexpr float kCatX = 14, kCatY = 8, kCatW = 292, kCatH = 216;
constexpr int kCatList = 22;  // haut de la liste dans le panneau
constexpr int kCatRow = 15;
constexpr int kCatRows0 = 10, kCatRows1 = 6, kCatRowsSearch = 5;
constexpr int kCatListSearch = 42;
constexpr int kHelpTop = 26, kHelpBottom = 30, kHelpGap = 5;
constexpr int kHelpNameLine = 17;

constexpr uint32_t kErrorColor = 0xEF4444;

// Symboles (touche var) : la boîte à outils de l'éditeur.
using Entry = MathEditor::PaletteEntry;
constexpr char kLe[2] = {math::kLessEqual, 0};
constexpr char kGe[2] = {math::kGreaterEqual, 0};
constexpr Entry kSymbols[] = {
    {"=", "="}, {"<", "<"}, {">", ">"}, {kLe, "≤"}, {kGe, "≥"}, {";", ";"}, {"[", "["}, {"]", "]"},
};

bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isCont(char c) { return ((uint8_t)c & 0xC0) == 0x80; }

// Caractères ASCII ordinaires. Sans Shift, les touches du mapping Alpha sont
// d'abord lues comme des lettres ; Shift permet aussi de rechercher des chiffres.
char ordinarySearchChar(const Input& in) {
  if (in.pressed(Key::Zero)) return '0';
  if (in.pressed(Key::One)) return '1';
  if (in.pressed(Key::Two)) return '2';
  if (in.pressed(Key::Three)) return '3';
  if (in.pressed(Key::Four)) return '4';
  if (in.pressed(Key::Five)) return '5';
  if (in.pressed(Key::Six)) return '6';
  if (in.pressed(Key::Seven)) return '7';
  if (in.pressed(Key::Eight)) return '8';
  if (in.pressed(Key::Nine)) return '9';
  if (in.pressed(Key::Dot)) return '.';
  if (in.pressed(Key::Comma)) return ',';
  if (in.pressed(Key::Plus)) return '+';
  if (in.pressed(Key::Minus)) return '-';
  if (in.pressed(Key::Multiplication)) return '*';
  if (in.pressed(Key::Division)) return '/';
  if (in.pressed(Key::LeftParenthesis)) return '(';
  if (in.pressed(Key::RightParenthesis)) return ')';
  if (in.pressed(Key::Power)) return '^';
  if (in.pressed(Key::XNT)) return 'x';
  return 0;
}

char searchChar(const Input& in) {
  if (in.down(Key::Shift)) return ordinarySearchChar(in);
  char c = MathEditor::alphaLetter(in);
  return c ? c : ordinarySearchChar(in);
}

int nextChar(const char* s, int i) {
  i++;
  while (s[i] && isCont(s[i])) i++;
  return i;
}

// Copie `in` dans `out` (taille `size`) sans couper un caractère UTF-8.
void copyUtf8(char* out, const char* in, int size) {
  int n = 0;
  while (in[n] && n < size - 1) n++;
  if (in[n]) {
    while (n > 0 && isCont(in[n])) n--;
  }
  for (int i = 0; i < n; i++) out[i] = in[i];
  out[n] = 0;
}

// Tampon → texte affiché : x^2 → x², x^3 → x³, pi → π, puis '*' → ×, √, ≤…
void pretty(const char* in, char* out, int size) {
  char tmp[3 * (math::kInputCapacity + 8)];
  int n = 0;
  const int cap = (int)sizeof(tmp) - 4;
  for (int i = 0; in[i] && n < cap; i++) {
    char c = in[i];
    if (c == '^' && in[i + 1] >= '0' && in[i + 1] <= '9' && !isDigit(in[i + 2]) && in[i + 2] != '.') {
      char digit = in[i + 1];
      if (digit == '1' || digit == '2' || digit == '3') {
        tmp[n++] = (char)0xC2;
        tmp[n++] = digit == '1' ? (char)0xB9 : (digit == '2' ? (char)0xB2 : (char)0xB3);
      } else {
        tmp[n++] = (char)0xE2;
        tmp[n++] = (char)0x81;
        tmp[n++] = digit == '0' ? (char)0xB0 : (char)(0xB4 + digit - '4');
      }
      i++;
    } else if (c == 'p' && in[i + 1] == 'i' && (i == 0 || !isLetter(in[i - 1])) && !isLetter(in[i + 2])) {
      tmp[n++] = (char)0xCF;
      tmp[n++] = (char)0x80;
      i++;
    } else {
      tmp[n++] = c;
    }
  }
  tmp[n] = 0;
  mathDisplayText(tmp, out, size);
}

// Découpe `s` en lignes de `cap` caractères au plus (coupure aux espaces si
// `words`) ; `starts[k]` : début de la ligne k, `starts[lines]` : fin.
// `trunc` : le texte ne tient pas en `maxLines` lignes.
int splitText(const char* s, int cap, int maxLines, bool words, int* starts, bool* trunc) {
  int pos = 0, lines = 0;
  *trunc = false;
  while (lines < maxLines) {
    starts[lines] = pos;
    int i = pos, n = 0, space = -1;
    while (s[i] && n < cap) {
      if (s[i] == ' ') space = i;
      i = nextChar(s, i);
      n++;
    }
    lines++;
    if (!s[i]) {
      pos = i;
      break;
    }
    if (words && s[i] != ' ' && space > pos) i = space;
    pos = i;
    while (s[pos] == ' ') pos++;
    if (!s[pos]) break;
    if (lines == maxLines) {
      *trunc = true;
      // Dernière ligne : jusqu'au bout de la place.
      int j = starts[lines - 1], m = 0;
      while (s[j] && m < cap) {
        j = nextChar(s, j);
        m++;
      }
      pos = j;
    }
  }
  if (lines == 0) starts[lines++] = 0;
  starts[lines] = pos;
  return lines;
}

// Ligne suivante d'un texte replié, sans limite arbitraire de nombre de lignes.
// Les positions sont des indices d'octets ; `cap` compte les caractères UTF-8.
bool nextWrappedLine(const char* s, int cap, bool words, int& pos, int& start, int& end) {
  if (!s || !s[pos] || cap < 1) return false;
  start = pos;
  int i = pos, n = 0, space = -1;
  while (s[i] && n < cap) {
    if (s[i] == ' ') space = i;
    i = nextChar(s, i);
    n++;
  }
  end = i;
  if (s[i]) {
    if (words && s[i] != ' ' && space > pos) end = space;
    pos = end;
    while (s[pos] == ' ') pos++;
  } else {
    pos = i;
  }
  return true;
}

// Dessine s[start, end) ; `ellipsis` : dernier caractère remplacé par « … ».
void drawSpan(Canvas& c, const char* s, int start, int end, bool ellipsis, int x, int y, int scale, Color color,
              uint8_t a, bool right) {
  char buf[3 * (math::kInputCapacity + 8)];
  int n = 0;
  for (int i = start; i < end && n < (int)sizeof(buf) - 4; i++) buf[n++] = s[i];
  if (ellipsis) {
    if (n > 0) {
      n--;
      while (n > 0 && isCont(buf[n])) n--;
    }
    buf[n++] = (char)0xE2;
    buf[n++] = (char)0x80;
    buf[n++] = (char)0xA6;
  }
  buf[n] = 0;
  if (right) {
    c.drawTextRight(buf, x, y, scale, color, a);
  } else {
    c.drawText(buf, x, y, scale, color, a);
  }
}

const Report::Item* findItem(const Report& r, Report::Kind kind) {
  int count = clamp(r.count, 0, (int)Report::kMaxItems);
  for (int i = 0; i < count; i++) {
    if (r.items[i].kind == kind) return &r.items[i];
  }
  return nullptr;
}

}  // namespace

// --- État -------------------------------------------------------------------

MathsConsole::History MathsConsole::s_history;  // zéro au lancement : historique vide

void MathsConsole::init() {
  m_editor.setViewWidth((int)kEditorW);
  m_editor.setFunctions(true);
  m_editor.setComma(',');
  m_editor.setPalette(kSymbols, (int)(sizeof(kSymbols) / sizeof(kSymbols[0])));
  m_hlA.stiffness = m_catAnim.stiffness = 320.0f;
  m_bounce.stiffness = 700.0f;
  m_bounce.damping = 22.0f;
  m_helpScroll.stiffness = 320.0f;
  m_helpScroll.damping = 28.0f;
  math::commandInitSearch();
  buildCatalogCache();
}

void MathsConsole::resume() {
  m_catOpen = false;
  if (m_catMode == CatalogMode::Help) m_catMode = m_helpReturn;
  if (m_catMode == CatalogMode::Search) m_catMode = m_searchReturn;
  m_catAnim.snap(0);
  m_editor.reset();
  m_newAge = 1000;
  relayout();
  if (m_sel >= s_history.count) m_sel = -1;
  scrollToSelection(true);
  m_hlA.snap(m_sel >= 0 ? 1.0f : 0.0f);
}

const char* MathsConsole::ansBefore(int index) const {
  for (int j = index - 1; j >= 0; j--) {
    if (entry(j).kind == kValue) return entry(j).answer;
  }
  return "";
}

void MathsConsole::runSteps(int index, Report& out, char* title, int titleSize) const {
  index = clamp(index, 0, max(s_history.count - 1, 0));
  if (s_history.count == 0) {
    out.clear();
    title[0] = 0;
    return;
  }
  const Entry& e = entry(index);
  math::runCommand(e.input, ansBefore(index), out);
  // Titre : la saisie, 48 caractères au plus.
  char buf[3 * (math::kInputCapacity + 8)];
  pretty(e.input, buf, (int)sizeof(buf));
  int starts[2];
  bool trunc;
  splitText(buf, 48, 1, false, starts, &trunc);
  int n = 0, end = starts[1];
  if (trunc) {
    end = starts[0];
    for (int k = 0; k < 47 && buf[end]; k++) end = nextChar(buf, end);
  }
  for (int i = 0; i < end && n < titleSize - 4; i++) title[n++] = buf[i];
  if (trunc) {
    title[n++] = (char)0xE2;
    title[n++] = (char)0x80;
    title[n++] = (char)0xA6;
  }
  title[n] = 0;
}

void MathsConsole::relayout() {
  char buf[3 * (math::kInputCapacity + 8)];
  int starts[kAnsLines + 1];
  bool trunc;
  int y = 0;
  for (int i = 0; i < s_history.count; i++) {
    const Entry& e = entry(i);
    Layout& l = m_layout[i];
    pretty(e.input, buf, (int)sizeof(buf));
    l.inLines = (uint8_t)splitText(buf, (kInW - kPromptW + 1) / kAdvance, kInLines, false, starts, &trunc);
    if (e.kind == kValue) {
      pretty(e.answer, buf, (int)sizeof(buf));
    } else {
      copyUtf8(buf, e.answer, (int)sizeof(buf));
    }
    int ansH;
    if (e.kind != kError && Canvas::textWidth(buf, 2) <= kInW - 12) {
      l.ansScale = 2;
      l.ansLines = 1;
      ansH = 17;
    } else {
      l.ansScale = 1;
      int cap = (kInW - (e.kind == kError ? kPromptW : 12) + 1) / kAdvance;
      l.ansLines = (uint8_t)splitText(buf, cap, kAnsLines, e.kind != kValue, starts, &trunc);
      ansH = l.ansLines * kLine - 2;
    }
    l.y = (int16_t)y;
    l.h = (int16_t)(4 + l.inLines * kLine + 1 + ansH + 5);
    y += l.h;
  }
  m_contentHeight = y;
}

float MathsConsole::viewBottom() const { return max(0.0f, (float)(m_contentHeight - kViewH)); }

void MathsConsole::scrollToSelection(bool instant) {
  float t = viewBottom();
  if (m_sel >= 0 && m_sel < s_history.count) {
    const Layout& l = m_layout[m_sel];
    t = clamp(m_scroll.target, 0.0f, viewBottom());
    if ((float)l.y - 2 < t) t = (float)l.y - 2;
    if ((float)(l.y + l.h) + 2 > t + (float)kViewH) t = (float)(l.y + l.h + 2 - kViewH);
    t = clamp(t, 0.0f, viewBottom());
    m_hlY.target = (float)l.y;
    m_hlH.target = (float)l.h;
    if (instant) {
      m_hlY.snap((float)l.y);
      m_hlH.snap((float)l.h);
    }
  }
  if (instant) {
    m_scroll.snap(t);
  } else {
    m_scroll.target = t;
  }
}

void MathsConsole::select(int i) {
  if (i >= 0 && m_sel < 0) {
    // La surbrillance part du bas (de la saisie).
    m_hlY.snap((float)m_contentHeight);
    m_hlH.snap(20);
  }
  m_sel = i < s_history.count ? i : -1;
  if (m_sel < 0) m_editor.reset();
  scrollToSelection(false);
}

void MathsConsole::execute(Report& scratch) {
  math::runCommand(m_editor.text(), s_history.ans, scratch);
  if (s_history.count == kMaxEntries) {
    s_history.first = (s_history.first + 1) % kMaxEntries;
    s_history.count--;
  }
  Entry& e = entry(s_history.count);
  copyUtf8(e.input, m_editor.text(), (int)sizeof(e.input));
  const char* answer = math::commandAnswer();
  const Report::Item* result = findItem(scratch, Report::Kind::Result);
  const Report::Item* error = findItem(scratch, Report::Kind::Error);
  int answerLength = 0;
  while (answer && answer[answerLength]) answerLength++;
  if (error && !result) {
    e.kind = kError;
    copyUtf8(e.answer, error->text, kAnswerSize);
  } else if (answerLength > 0 && answerLength < kAnswerSize) {
    e.kind = kValue;
    copyUtf8(e.answer, answer, kAnswerSize);
    copyUtf8(s_history.ans, answer, kAnswerSize);
  } else if (result) {
    e.kind = kText;
    copyUtf8(e.answer, result->text, kAnswerSize);
  } else {
    e.kind = kText;
    copyUtf8(e.answer, answerLength ? "(réponse trop longue)" : "(pas de résultat)", kAnswerSize);
  }
  // Étapes : autre chose qu'une seule réponse.
  int count = clamp(scratch.count, 0, (int)Report::kMaxItems), main = 0;
  bool steps = false;
  for (int i = 0; i < count; i++) {
    Report::Kind k = scratch.items[i].kind;
    if (k == Report::Kind::Result || k == Report::Kind::Error) {
      main++;
    } else {
      steps = true;
    }
  }
  e.flags = (steps || main > 1) ? kSteps : 0;
  s_history.count++;
  m_editor.setText("");
  m_newAge = 0;
  relayout();
  scrollToSelection(false);
}

void MathsConsole::removeEntry(int i) {
  if (i < 0 || i >= s_history.count) return;
  for (int k = i; k < s_history.count - 1; k++) entry(k) = entry(k + 1);
  s_history.count--;
  relayout();
}

void MathsConsole::clearHistory() {
  s_history.count = s_history.first = 0;
  s_history.ans[0] = 0;
  m_sel = -1;
  m_editor.reset();
  relayout();
  scrollToSelection(true);
}

// --- Mise à jour ------------------------------------------------------------

MathsConsole::Result MathsConsole::update(const Input& in, uint32_t dtMs, Report& scratch) {
  Result r;
  if (m_catOpen) {
    r.redraw = updateCatalog(in);
  } else if (m_sel >= 0) {
    r.redraw = updateSelection(in, dtMs, scratch, r);
  } else {
    r.redraw = updateEditor(in, dtMs, scratch, r);
  }
  float dt = (float)dtMs * 0.001f;
  m_hlA.target = m_sel >= 0 ? 1.0f : 0.0f;
  m_catAnim.snap(m_catOpen ? 1.0f : 0.0f);  // catalogue instantané, sans fondu ni glissement
  m_bounce.target = 0;
  bool moved = false;
  moved |= m_scroll.step(dt);
  moved |= m_hlY.step(dt);
  moved |= m_hlH.step(dt);
  moved |= m_hlA.step(dt);
  moved |= m_bounce.step(dt);
  moved |= m_catHl.step(dt);
  moved |= m_catScroll.step(dt);
  moved |= m_helpScroll.step(dt);
  if (m_newAge < 400) {
    m_newAge += (float)dtMs;
    moved = true;
  }
  r.redraw = r.redraw || moved || in.any();
  return r;
}

bool MathsConsole::updateEditor(const Input& in, uint32_t dtMs, Report& scratch, Result& r) {
  if (!m_editor.paletteOpen()) {
    if (in.pressed(Key::Toolbox)) {
      openCatalog();
      return true;
    }
    if (in.pressed(Key::Var)) {
      m_editor.openPalette();
      return true;
    }
    if (in.pressed(Key::Up)) {
      if (s_history.count > 0) select(s_history.count - 1);
      return true;
    }
    if (in.pressed(Key::Back)) {
      if (m_editor.length() == 0) {
        r.exit = true;
      } else {
        m_editor.setText("");
      }
      return true;
    }
    if (in.pressed(Key::Ans)) {
      m_editor.insertText("ans");
      return true;
    }
    // Opérateur sur saisie vide : le calcul continue sur la réponse.
    if (m_editor.length() == 0 && s_history.ans[0] && m_editor.alphaMode() == MathEditor::AlphaMode::Off &&
        (in.pressed(Key::Plus) || in.pressed(Key::Multiplication) || in.pressed(Key::Division) ||
         in.pressed(Key::Power) || in.pressed(Key::Square))) {
      m_editor.insertText("ans");
    }
  }
  MathEditor::Result er = m_editor.update(in, dtMs);
  if (er.submit && m_editor.length() > 0) {
    execute(scratch);
    return true;
  }
  return er.redraw;
}

bool MathsConsole::updateSelection(const Input& in, uint32_t dtMs, Report& scratch, Result& r) {
  if (in.pressed(Key::Up)) {
    if (m_sel > 0) {
      select(m_sel - 1);
    } else {
      m_bounce.velocity += 140.0f;
    }
    return true;
  }
  if (in.pressed(Key::Down)) {
    select(m_sel + 1 < s_history.count ? m_sel + 1 : -1);
    return true;
  }
  if (in.pressed(Key::OK)) {
    int i = m_sel;
    select(-1);
    m_editor.insertText(entry(i).input);
    return true;
  }
  if (in.pressed(Key::Right)) {
    const Entry& e = entry(m_sel);
    if (e.kind == kValue) {
      select(-1);
      m_editor.insertText(e.answer);
    } else {
      m_bounce.velocity += 140.0f;
    }
    return true;
  }
  if (in.pressed(Key::Exe) || in.pressed(Key::Var)) {
    r.steps = m_sel;
    return true;
  }
  if (in.pressed(Key::Backspace) && in.down(Key::Shift)) {
    clearHistory();
    return true;
  }
  if (in.pressed(Key::Backspace)) {
    int i = m_sel;
    removeEntry(i);
    if (s_history.count == 0) {
      select(-1);
    } else {
      m_sel = min(i, s_history.count - 1);
      scrollToSelection(false);
    }
    return true;
  }
  if (in.pressed(Key::Back)) {
    select(-1);
    return true;
  }
  if (in.pressed(Key::Toolbox)) {
    openCatalog();
    return true;
  }
  if (in.any()) {
    // Une autre touche : retour à la saisie, qui la reçoit.
    select(-1);
    return updateEditor(in, dtMs, scratch, r) || true;
  }
  return false;
}

// --- Catalogue --------------------------------------------------------------

void MathsConsole::buildCatalogCache() {
  int total = 0;
  int categories = min(math::commandCategoryCount(), kMaxCategories);
  for (int category = 0; category < categories; category++) {
    m_catOffsets[category] = (uint8_t)total;
    for (int i = 0; i < math::commandCount() && total < kMaxCatalogCommands; i++) {
      if (math::commandInfo(i).category == category) m_catCommands[total++] = (uint8_t)i;
    }
  }
  m_catOffsets[categories] = (uint8_t)total;
}

int MathsConsole::categorySize(int category) const {
  if (category < 0 || category >= kMaxCategories) return 0;
  return m_catOffsets[category + 1] - m_catOffsets[category];
}

int MathsConsole::categoryCommand(int category, int row) const {
  if (row < 0 || row >= categorySize(category)) return -1;
  return m_catCommands[m_catOffsets[category] + row];
}

void MathsConsole::rebuildSearch() {
  m_searchCount = math::commandCollectMatches(m_query, m_searchIndices, kMaxCatalogCommands);
}

void MathsConsole::openCatalog() {
  if (m_catMode == CatalogMode::Help) m_catMode = m_helpReturn;
  if (m_catMode == CatalogMode::Search) m_catMode = m_searchReturn;
  m_catOpen = true;
  m_catCat = clamp(m_catCat, 0, math::commandCategoryCount());
  if (m_catMode == CatalogMode::Commands && m_catCat >= math::commandCategoryCount()) {
    m_catMode = CatalogMode::Categories;
  }
  int row = m_catMode == CatalogMode::Categories ? m_catCat : m_catRow;
  catalogMove(row, true);
}

void MathsConsole::closeCatalog() {
  if (m_catMode == CatalogMode::Help) m_catMode = m_helpReturn;
  if (m_catMode == CatalogMode::Search) m_catMode = m_searchReturn;
  m_catOpen = false;
}

int MathsConsole::catalogRows() const {
  switch (m_catMode) {
    case CatalogMode::Categories:
      return math::commandCategoryCount() + 1;
    case CatalogMode::Commands:
      return categorySize(m_catCat);
    case CatalogMode::Search:
      return m_searchCount;
    case CatalogMode::Help:
      return 0;
  }
  return 0;
}

int MathsConsole::catalogCommand(int row) const {
  if (m_catMode == CatalogMode::Commands) return categoryCommand(m_catCat, row);
  if (m_catMode != CatalogMode::Search || row < 0 || row >= m_searchCount) return -1;
  return m_searchIndices[row];
}

void MathsConsole::catalogMove(int row, bool instant) {
  int rows = catalogRows();
  row = rows > 0 ? clamp(row, 0, rows - 1) : 0;
  if (m_catMode == CatalogMode::Categories) {
    m_catCat = row;
  } else if (m_catMode == CatalogMode::Commands) {
    m_catRow = row;
  } else if (m_catMode == CatalogMode::Search) {
    m_searchRow = row;
  } else {
    return;
  }
  int visible = m_catMode == CatalogMode::Categories
                    ? kCatRows0
                    : m_catMode == CatalogMode::Search ? kCatRowsSearch : kCatRows1;
  float s = instant ? (float)row - (float)visible * 0.5f : m_catScroll.target;
  if ((float)row < s) s = (float)row;
  if ((float)row > s + (float)(visible - 1)) s = (float)(row - visible + 1);
  s = clamp(s, 0.0f, (float)max(rows - visible, 0));
  if (instant) {
    m_catScroll.snap(s);
    m_catHl.snap((float)row);
  } else {
    m_catScroll.target = s;
    m_catHl.target = (float)row;
  }
}

void MathsConsole::enterSearch() {
  if (m_catMode != CatalogMode::Categories && m_catMode != CatalogMode::Commands) return;
  m_searchReturn = m_catMode;
  m_catMode = CatalogMode::Search;
  rebuildSearch();
  catalogMove(m_searchRow, true);
}

void MathsConsole::exitSearch() {
  if (m_catMode != CatalogMode::Search) return;
  m_catMode = m_searchReturn;
  catalogMove(m_catMode == CatalogMode::Commands ? m_catRow : m_catCat, true);
}

void MathsConsole::resetSearch() {
  m_searchRow = 0;
  rebuildSearch();
  catalogMove(0, true);
}

void MathsConsole::openHelp(int index) {
  if (index < 0) return;
  m_helpReturn = m_catMode;
  m_helpIndex = index;
  buildHelpCache(index);
  m_helpScroll.snap(0);
  m_catMode = CatalogMode::Help;
}

void MathsConsole::closeHelp() {
  if (m_catMode != CatalogMode::Help) return;
  m_catMode = m_helpReturn;
  int row = m_catMode == CatalogMode::Search ? m_searchRow : m_catRow;
  catalogMove(row, true);
}

void MathsConsole::appendHelpBytes(const char* text, int length, int scale, HelpColor color, int lineHeight) {
  if (m_helpLineCount >= kMaxHelpLines || m_helpTextUsed + length > kHelpTextCapacity) {
    m_helpTruncated = true;
    return;
  }
  HelpLine& line = m_helpLines[m_helpLineCount++];
  line.start = (uint16_t)m_helpTextUsed;
  line.length = (uint8_t)length;
  line.y = (int16_t)m_helpY;
  line.scale = (uint8_t)scale;
  line.color = (uint8_t)color;
  for (int i = 0; i < length; i++) m_helpText[m_helpTextUsed + i] = text[i];
  m_helpTextUsed += length;
  m_helpY += lineHeight;
}

void MathsConsole::appendHelpLine(const char* text, int scale, HelpColor color, int lineHeight) {
  int length = 0;
  while (text[length]) length++;
  appendHelpBytes(text, length, scale, color, lineHeight);
}

void MathsConsole::appendHelpText(const char* text, int cap, bool words, bool prettyText, int scale,
                                  HelpColor color, int lineHeight) {
  char buffer[3 * (math::kInputCapacity + 8)];
  const char* source = text;
  if (prettyText) {
    pretty(text, buffer, (int)sizeof buffer);
    source = buffer;
  }
  int pos = 0, start, end;
  while (nextWrappedLine(source, cap, words, pos, start, end)) {
    appendHelpBytes(source + start, end - start, scale, color, lineHeight);
    if (m_helpTruncated) return;
  }
}

void MathsConsole::appendHelpSection(const char* label, const char* text, int cap, bool words, bool prettyText,
                                     HelpColor color) {
  appendHelpLine(label, 1, kHelpAccentColor, kLine);
  appendHelpText(text, cap, words, prettyText, 1, color, kLine);
  m_helpY += kHelpGap;
}

void MathsConsole::buildHelpCache(int index) {
  m_helpLineCount = 0;
  m_helpTextUsed = 0;
  m_helpY = 0;
  m_helpTruncated = false;
  const math::CommandInfo& info = math::commandInfo(index);
  const int width = (int)kCatW - 24;
  const int cap = (width + 1) / kAdvance;
  const int nameCap = (width + 1) / (2 * kAdvance);
  appendHelpText(info.name, nameCap, true, false, 2, kHelpTextColor, kHelpNameLine);
  m_helpY += kHelpGap;
  appendHelpSection("Syntaxe", info.syntax, cap, false, true, kHelpTextColor);
  const char* formula = math::commandFormula(index);
  if (formula) appendHelpSection("Formule", formula, cap, true, true, kHelpTextColor);
  appendHelpSection("Aide", info.help, cap, true, false, kHelpTextColor);
  appendHelpSection("Exemple", info.example, cap, false, true, kHelpDimColor);
  int viewH = (int)kCatH - kHelpTop - kHelpBottom;
  m_helpLimit = max(m_helpY - viewH, 0);
}

bool MathsConsole::updateCatalog(const Input& in) {
  if (!in.any()) return false;
  if (in.pressed(Key::Toolbox)) {
    closeCatalog();
    return true;
  }

  if (m_catMode == CatalogMode::Help) {
    if (in.pressed(Key::Var) || in.pressed(Key::Back)) {
      closeHelp();
    } else if (in.pressed(Key::Up) || in.pressed(Key::Down)) {
      int dir = in.pressed(Key::Down) ? 1 : -1;
      m_helpScroll.target = clamp(m_helpScroll.target + dir * kLine, 0.0f, (float)m_helpLimit);
    }
    return true;
  }

  if (m_catMode == CatalogMode::Search && (in.pressed(Key::Alpha) || in.pressed(Key::Back))) {
    exitSearch();
    return true;
  }
  if ((m_catMode == CatalogMode::Categories || m_catMode == CatalogMode::Commands) &&
      in.pressed(Key::Alpha)) {
    enterSearch();
    return true;
  }
  if (in.pressed(Key::Back)) {
    if (m_catMode == CatalogMode::Commands) {
      m_catMode = CatalogMode::Categories;
      catalogMove(m_catCat, true);
    } else if (m_catMode == CatalogMode::Categories) {
      closeCatalog();
    }
    return true;
  }

  int rows = catalogRows();
  int row = m_catMode == CatalogMode::Categories ? m_catCat
            : m_catMode == CatalogMode::Commands ? m_catRow
                                                  : m_searchRow;
  if (in.pressed(Key::Up) || in.pressed(Key::Down)) {
    int dir = in.pressed(Key::Down) ? 1 : -1;
    if (rows > 0) {
      int next = row + dir;
      if (m_catMode == CatalogMode::Categories) {
        catalogMove((next + rows) % rows, false);
      } else if (next >= 0 && next < rows) {
        catalogMove(next, false);
      } else {
        // Pas de long saut de la fin vers le début dans les commandes/recherche.
        m_catHl.velocity += 3.0f * dir;
      }
    }
    return true;
  }

  if (m_catMode == CatalogMode::Categories) {
    if (in.confirm() || in.pressed(Key::Right)) {
      if (row >= math::commandCategoryCount()) {
        clearHistory();
        closeCatalog();
      } else if (categorySize(row) > 0) {
        m_catMode = CatalogMode::Commands;
        catalogMove(0, true);
      }
    }
    return true;
  }

  if (m_catMode == CatalogMode::Commands && in.pressed(Key::Left)) {
    m_catMode = CatalogMode::Categories;
    catalogMove(m_catCat, true);
    return true;
  }
  if (in.pressed(Key::Var)) {
    openHelp(catalogCommand(row));
    return true;
  }
  if (rows > 0 && (in.confirm() || in.pressed(Key::Right))) {
    int index = catalogCommand(row);
    if (index >= 0) {
      const math::CommandInfo& info = math::commandInfo(index);
      if (m_sel >= 0) select(-1);
      m_editor.insertText(in.pressed(Key::Right) ? info.example : info.insert);
      closeCatalog();
    }
    return true;
  }

  if (m_catMode == CatalogMode::Search) {
    if (in.pressed(Key::Backspace)) {
      if (m_queryLength > 0) {
        m_query[--m_queryLength] = 0;
        resetSearch();
      }
      return true;
    }
    char c = searchChar(in);
    if (c && m_queryLength < kQueryCapacity) {
      m_query[m_queryLength++] = c;
      m_query[m_queryLength] = 0;
      resetSearch();
    }
  }
  return true;
}

// --- Dessin -----------------------------------------------------------------

void MathsConsole::draw(Canvas& c, const Palette& p, float o) const {
  drawBody(c, p, o);
  drawOverlay(c, p, o, Rect{0, 0, 0, 0});
}

bool MathsConsole::hiddenRect(const Palette& p, float o, Rect& out) const {
  if (m_catAnim.value < 0.999f || o < 0.999f) return false;
  // Coins arrondis exclus ; 1 px de marge pour l'anticrénelage des bords.
  int r = (int)p.radius + 2;
  out = Rect{(int)kCatX + 1, (int)kCatY + r, (int)kCatW - 2, (int)kCatH - 2 * r};
  return out.w > 0 && out.h > 0;
}

void MathsConsole::drawOverlay(Canvas& c, const Palette& p, float o, const Rect& hidden) const {
  m_editor.drawPalette(c, p, 160, kEditorY - 66, o);
  drawCatalog(c, p, o, hidden);
}

void MathsConsole::drawBody(Canvas& c, const Palette& p, float o) const {
  float e = easeOutCubic(o), dy = (1.0f - e) * 10.0f;
  uint8_t a = alpha(o);
  c.drawText("Console", 14, 7, 2, p.text);
  c.drawText("style KhiCAS", 14 + Canvas::textWidth("Console", 2) + 8, 13, 1, p.textDim, a);
  // Badge alpha.
  if (m_editor.alphaMode() != MathEditor::AlphaMode::Off) {
    const char* label = m_editor.alphaMode() == MathEditor::AlphaMode::Locked ? "alpha verrouillé" : "alpha";
    float w = (float)Canvas::textWidth(label, 1) + 12;
    c.fillRoundRect(310 - w, 9, w, 13, 6.5f, p.accent, a);
    c.drawText(label, (int)(310 - w + 6), 12, 1, 0xFFFF, a);
  }

  drawGlass(c, p, kPanelX, kPanelY + dy, kPanelW, kPanelH, -1, o);
  drawHistory(c, p, o);
  m_editor.draw(c, p, kEditorX, kEditorY + dy * 0.5f, kEditorW, kEditorH, m_sel < 0, o,
                "Commande ou expression, ex. factor(x^2-4)");

  // Rappel des touches.
  const char* l1;
  const char* l2;
  if (m_sel >= 0) {
    l1 = "OK : copier la saisie   → : copier la réponse";
    l2 = "EXE / var : étapes   Suppr : effacer   ↓ saisie";
  } else {
    l1 = s_history.count > 0 ? "OK : calculer   ↑ : historique   Ans : ans" : "OK : calculer   Ans : réponse précédente";
    l2 = "Boîte à outils : catalogue   var : = < > ; [ ]";
  }
  c.drawTextCentered(l1, 160, 212, 1, p.text, alpha(o * 0.9f));
  c.drawTextCentered(l2, 160, 225, 1, p.textDim, a);

}

void MathsConsole::drawHistory(Canvas& c, const Palette& p, float o) const {
  Rect saved = c.clip();
  Rect view{kPanelX + 2, kPanelY + 3, kPanelW - 4, kPanelH - 6};
  c.setClip(view.intersected(saved));
  float base = (float)kViewTop - m_scroll.value + m_bounce.value;

  if (s_history.count == 0) {
    uint8_t a = alpha(o);
    c.drawTextCentered("Tapez une commande ou une expression,", 160, kPanelY + 40, 1, p.text, a);
    c.drawTextCentered("puis OK. Exemples :", 160, kPanelY + 53, 1, p.text, a);
    c.drawTextCentered("factor(x^2-4)   solve(2x+1=5)   2/3+1/4", 160, kPanelY + 72, 1, p.accent, a);
    c.drawTextCentered("Boîte à outils : catalogue des commandes", 160, kPanelY + 98, 1, p.textDim, a);
    c.drawTextCentered("var : symboles   Ans : réponse précédente", 160, kPanelY + 111, 1, p.textDim, a);
    c.setClip(saved);
    return;
  }

  // Surbrillance de l'entrée choisie.
  if (m_hlA.value > 0.01f) {
    float y = base + m_hlY.value;
    float h = m_hlH.value;
    uint8_t ha = alpha(o * m_hlA.value);
    c.fillRoundRect(kInX - 5, y + 1, kInW + 10, h - 2, 8, p.accent, (uint8_t)(ha * 0.22f));
    c.strokeRoundRect(kInX - 5, y + 1, kInW + 10, h - 2, 8, 1.5f, p.accent, (uint8_t)(ha * 0.85f));
  }

  for (int i = 0; i < s_history.count; i++) {
    const Layout& l = m_layout[i];
    float fade = 1.0f, slide = 0;
    if (i == s_history.count - 1 && m_newAge < 400) {
      float t = saturate(m_newAge / 260.0f);
      fade = t;
      slide = (1.0f - easeOutCubic(t)) * 8.0f;
    }
    int y = (int)(base + (float)l.y + slide + 0.5f);
    if (!c.intersects(kPanelX, y, kPanelW, l.h)) continue;
    drawEntry(c, p, i, y, alpha(o * fade));
    if (i < s_history.count - 1 && i != m_sel && i + 1 != m_sel) {
      c.fillRect(kInX, y + l.h - 1, kInW, 1, p.textDim, alpha(o * 0.18f));
    }
  }
  c.setClip(saved);

  // Ascenseur.
  float limit = viewBottom();
  if (limit > 0) {
    float vh = (float)kViewH, content = (float)m_contentHeight;
    float barH = max(vh * vh / content, 14.0f);
    float barY = (float)kViewTop + (vh - barH) * saturate(m_scroll.value / limit);
    c.fillRoundRect(kPanelX + kPanelW - 5, barY, 3, barH, 1.5f, p.textDim, alpha(o * 0.6f));
  }
}

void MathsConsole::drawEntry(Canvas& c, const Palette& p, int i, int y, uint8_t a) const {
  const Entry& e = entry(i);
  const Layout& l = m_layout[i];
  char buf[3 * (math::kInputCapacity + 8)];
  int starts[kAnsLines + 1];
  bool trunc;
  bool selected = i == m_sel;

  // Saisie : « > » puis le texte, 2 lignes au plus.
  int ty = y + 4;
  c.drawText(">", kInX, ty, 1, p.accent, a);
  pretty(e.input, buf, (int)sizeof(buf));
  int lines = splitText(buf, (kInW - kPromptW + 1) / kAdvance, kInLines, false, starts, &trunc);
  for (int k = 0; k < lines; k++) {
    drawSpan(c, buf, starts[k], starts[k + 1], trunc && k == lines - 1, kInX + kPromptW, ty + k * kLine, 1,
             selected ? p.text : p.textDim, a, false);
  }

  // Réponse : à droite, en grand si elle tient.
  int ay = ty + l.inLines * kLine + 1;
  if (e.kind == kValue) {
    pretty(e.answer, buf, (int)sizeof(buf));
  } else {
    copyUtf8(buf, e.answer, (int)sizeof(buf));
  }
  const int right = kInX + kInW;
  int width;
  if (e.kind == kError) {
    Color red = toColor(kErrorColor);
    lines = splitText(buf, (kInW - kPromptW + 1) / kAdvance, kAnsLines, true, starts, &trunc);
    for (int k = 0; k < lines; k++) {
      drawSpan(c, buf, starts[k], starts[k + 1], trunc && k == lines - 1, kInX + kPromptW, ay + k * kLine, 1, red,
               a, false);
    }
    width = kInW;
  } else if (l.ansScale == 2) {
    c.drawTextRight(buf, right, ay, 2, p.text, a);
    width = Canvas::textWidth(buf, 2);
  } else {
    lines = splitText(buf, (kInW - 12 + 1) / kAdvance, kAnsLines, e.kind != kValue, starts, &trunc);
    width = 0;
    for (int k = 0; k < lines; k++) {
      drawSpan(c, buf, starts[k], starts[k + 1], trunc && k == lines - 1, right, ay + k * kLine, 1, p.text, a,
               true);
    }
    width = kInW;
  }
  // Étapes disponibles.
  if ((e.flags & kSteps) && width + 60 <= kInW) {
    c.drawText("étapes ›", kInX + kPromptW, ay + (l.ansScale == 2 ? 5 : 0), 1, p.accent,
               (uint8_t)(a * (selected ? 1.0f : 0.6f)));
  }
}

void MathsConsole::drawCatalogHelp(Canvas& c, const Palette& p, float x, float y, float w, float h, float op) const {
  uint8_t a = alpha(op);
  const math::CommandInfo& info = math::commandInfo(m_helpIndex);
  c.drawText("Aide", (int)x + 10, (int)y + 7, 1, p.accent, a);
  c.drawTextRight(math::commandCategory(info.category), (int)(x + w) - 10, (int)y + 7, 1, p.textDim, a);

  const int textX = (int)x + 12;
  const int top = (int)y + kHelpTop;
  const int viewH = (int)h - kHelpTop - kHelpBottom;
  const int limit = m_helpLimit;
  const float scroll = clamp(m_helpScroll.value, 0.0f, (float)limit);

  Rect saved = c.clip();
  c.setClip(Rect{(int)x + 5, top, (int)w - 10, viewH}.intersected(saved));
  for (int i = 0; i < m_helpLineCount; i++) {
    const HelpLine& line = m_helpLines[i];
    int ly = top + line.y - (int)scroll;
    int lineHeight = line.scale == 2 ? kHelpNameLine : kLine;
    if (!c.intersects(textX - 2, ly - 2, (int)w - 24, lineHeight + 4)) continue;
    char buffer[256];
    for (int j = 0; j < line.length; j++) buffer[j] = m_helpText[line.start + j];
    buffer[line.length] = 0;
    Color color = line.color == kHelpAccentColor ? p.accent
                  : line.color == kHelpDimColor  ? p.textDim
                                                 : p.text;
    c.drawText(buffer, textX, ly, line.scale, color, a);
  }
  c.setClip(saved);
  if (m_helpTruncated) c.drawTextRight("…", (int)(x + w) - 10, top + viewH - 11, 1, p.textDim, a);

  if (scroll > 0) c.drawTextCentered("↑", (int)(x + w) - 8, top + 2, 1, p.textDim, a);
  if (scroll < limit) {
    c.drawTextCentered("↓", (int)(x + w) - 8, top + viewH - 9, 1, p.textDim, a);
  }
  c.drawTextCentered("↑↓ : défiler   var / Retour : fermer", (int)(x + w * 0.5f), (int)(y + h) - 25, 1,
                     p.textDim, a);
  c.drawTextCentered("Boîte à outils : fermer le catalogue", (int)(x + w * 0.5f), (int)(y + h) - 12, 1,
                     p.textDim, a);
}

void MathsConsole::drawCatalog(Canvas& c, const Palette& p, float o, const Rect& hidden) const {
  float e = m_catAnim.value;
  if (e <= 0.01f) return;
  float op = saturate(e) * o;
  uint8_t a = alpha(op);
  // Voile sombre, sauf sous le panneau (recouvert de toute façon).
  {
    Rect saved = c.clip();
    Rect parts[4];
    int n = subtractRect(saved, hidden, parts);
    for (int i = 0; i < n; i++) {
      c.setClip(parts[i]);
      c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(op * 0.3f));
    }
    c.setClip(saved);
  }
  float x = kCatX, y = kCatY + (1.0f - e) * 16.0f, w = kCatW, h = kCatH;
  // Le catalogue est opaque : inutile de recalculer le verre à chaque bande.
  c.fillRoundRect(x, y, w, h, p.radius, p.surface, alpha(op));
  c.strokeRoundRect(x, y, w, h, p.radius, 1, p.accent, alpha(op * 0.6f));
  if (m_catMode == CatalogMode::Help) {
    drawCatalogHelp(c, p, x, y, w, h, op);
    return;
  }

  int cats = math::commandCategoryCount();
  bool categories = m_catMode == CatalogMode::Categories;
  bool searching = m_catMode == CatalogMode::Search;
  bool commands = !categories;
  int rows = catalogRows();
  int row = categories ? m_catCat : searching ? m_searchRow : m_catRow;
  // En-tête.
  int hy = (int)y + 7;
  if (searching) {
    c.drawText("Recherche", (int)x + 10, hy, 1, p.accent, a);
  } else if (commands) {
    c.drawText("‹", (int)x + 10, hy, 1, p.accent, a);
    c.drawText(math::commandCategory(m_catCat), (int)x + 20, hy, 1, p.accent, a);
  } else {
    c.drawText("Catalogue", (int)x + 10, hy, 1, p.accent, a);
  }
  char count[16];
  {
    // « n / total »
    int v[2] = {rows > 0 ? row + 1 : 0, rows}, n = 0;
    for (int k = 0; k < 2; k++) {
      char d[6];
      int m = 0, value = v[k];
      do {
        d[m++] = (char)('0' + value % 10);
        value /= 10;
      } while (value && m < 5);
      while (m) count[n++] = d[--m];
      if (k == 0) {
        count[n++] = ' ';
        count[n++] = '/';
        count[n++] = ' ';
      }
    }
    count[n] = 0;
  }
  c.drawTextRight(count, (int)(x + w) - 10, hy, 1, p.textDim, a);

  if (searching) {
    float qy = y + 19;
    c.fillRoundRect(x + 8, qy, w - 16, 17, 6, p.surface, alpha(op * 0.75f));
    c.strokeRoundRect(x + 8, qy, w - 16, 17, 6, 1, p.accent, alpha(op * 0.45f));
    c.drawText(">", (int)x + 14, (int)qy + 5, 1, p.accent, a);
    if (m_queryLength > 0) {
      c.drawText(m_query, (int)x + 24, (int)qy + 5, 1, p.text, a);
      c.drawText("_", (int)x + 25 + Canvas::textWidth(m_query, 1), (int)qy + 5, 1, p.accent, a);
    } else {
      c.drawText("taper du texte", (int)x + 24, (int)qy + 5, 1, p.textDim, a);
    }
  }

  // Liste.
  int visible = categories ? kCatRows0 : searching ? kCatRowsSearch : kCatRows1;
  int top = (int)y + (searching ? kCatListSearch : kCatList);
  Rect saved = c.clip();
  c.setClip(Rect{(int)x + 4, top, (int)w - 8, visible * kCatRow}.intersected(saved));
  float hl = (float)top + (m_catHl.value - m_catScroll.value) * kCatRow;
  if (rows > 0) c.fillRoundRect(x + 8, hl, w - 16, kCatRow, 7, p.accent, alpha(op * 0.85f));
  if (rows == 0) {
    c.drawTextCentered("Aucun résultat", (int)(x + w * 0.5f), top + visible * kCatRow / 2 - 4, 1,
                       p.textDim, a);
  }
  int first = max(0, (int)m_catScroll.value), last = min(rows - 1, (int)m_catScroll.value + visible);
  for (int r = first; r <= last; r++) {
    int ry = (int)((float)top + ((float)r - m_catScroll.value) * kCatRow + 0.5f) + 4;
    bool on = r == row;
    Color color = on ? (Color)0xFFFF : p.text;
    if (categories) {
      if (r >= cats) {
        c.fillRect((int)x + 12, ry - 4, (int)w - 24, 1, p.textDim, alpha(op * 0.3f));
        Color red = on ? (Color)0xFFFF : toColor(kErrorColor);
        c.drawText("Effacer l'historique", (int)x + 16, ry, 1, red, s_history.count > 0 ? a : alpha(op * 0.5f));
        continue;
      }
      c.drawText(math::commandCategory(r), (int)x + 16, ry, 1, color, a);
      char num[8];
      int value = categorySize(r), m = 0;
      char d[6];
      do {
        d[m++] = (char)('0' + value % 10);
        value /= 10;
      } while (value && m < 5);
      int n = 0;
      while (m) num[n++] = d[--m];
      num[n++] = ' ';
      num[n++] = (char)0xE2;  // ›
      num[n++] = (char)0x80;
      num[n++] = (char)0xBA;
      num[n] = 0;
      c.drawTextRight(num, (int)(x + w) - 16, ry, 1, on ? (Color)0xFFFF : p.textDim, a);
    } else {
      int command = catalogCommand(r);
      if (command < 0) continue;
      const math::CommandInfo& info = math::commandInfo(command);
      c.drawText(info.name, (int)x + 16, ry, 1, color, a);
      // Syntaxe à droite, si elle tient.
      char syn[3 * (math::kInputCapacity + 8)];
      pretty(info.syntax, syn, (int)sizeof(syn));
      int nw = Canvas::textWidth(info.name, 1), sw = Canvas::textWidth(syn, 1);
      if (16 + nw + 12 + sw + 16 <= (int)w) {
        c.drawTextRight(syn, (int)(x + w) - 16, ry, 1, on ? (Color)0xFFFF : p.textDim, alpha(op * 0.8f));
      }
    }
  }
  c.setClip(saved);
  // Défilement : flèches discrètes.
  if (m_catScroll.value > 0.05f) c.drawTextCentered("↑", (int)(x + w) - 8, top + 2, 1, p.textDim, a);
  if (m_catScroll.value + (float)visible < (float)rows - 0.05f) {
    c.drawTextCentered("↓", (int)(x + w) - 8, top + visible * kCatRow - 9, 1, p.textDim, a);
  }

  // Détail de la commande choisie.
  if (commands && rows > 0) {
    const math::CommandInfo& info = math::commandInfo(catalogCommand(row));
    float dyb = (float)(top + visible * kCatRow + 4);
    c.fillRoundRect(x + 8, dyb, w - 16, 62, 8, p.surface, alpha(op * 0.6f));
    c.strokeRoundRect(x + 8, dyb, w - 16, 62, 8, 1, p.textDim, alpha(op * 0.3f));
    char buf[3 * (math::kInputCapacity + 8)];
    int starts[3];
    bool trunc;
    const int cap = ((int)w - 32 + 1) / kAdvance;
    int ty = (int)dyb + 6;
    pretty(info.syntax, buf, (int)sizeof(buf));
    splitText(buf, cap, 1, false, starts, &trunc);
    drawSpan(c, buf, starts[0], starts[1], trunc, (int)x + 16, ty, 1, p.accent, a, false);
    copyUtf8(buf, info.help, (int)sizeof(buf));
    int lines = splitText(buf, cap, 2, true, starts, &trunc);
    for (int k = 0; k < lines; k++) {
      drawSpan(c, buf, starts[k], starts[k + 1], trunc && k == lines - 1, (int)x + 16, ty + 13 + k * 11, 1, p.text, a,
               false);
    }
    char ex[3 * (math::kInputCapacity + 8)] = "ex. ";
    pretty(info.example, ex + 4, (int)sizeof(ex) - 4);
    splitText(ex, cap, 1, false, starts, &trunc);
    drawSpan(c, ex, starts[0], starts[1], trunc, (int)x + 16, ty + 38, 1, p.textDim, a, false);
  }

  const char* l1;
  const char* l2;
  if (categories) {
    l1 = "OK : ouvrir   Alpha : recherche";
    l2 = "Retour : fermer   ↑↓ : choisir";
  } else if (searching) {
    l1 = "OK : insérer   → : exemple   var : aide";
    l2 = "Alpha/Retour : quitter   Suppr : effacer";
  } else {
    l1 = "OK : insérer   → : exemple   var : aide";
    l2 = "Alpha : recherche   Retour : catégories";
  }
  c.drawTextCentered(l1, (int)(x + w * 0.5f), (int)(y + h) - 25, 1, p.textDim, a);
  c.drawTextCentered(l2, (int)(x + w * 0.5f), (int)(y + h) - 12, 1, p.textDim, a);
}

}  // namespace lw
