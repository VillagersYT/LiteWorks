#include "apps/maths_app.h"

#include <new>

#include "apps/maths_ui.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

using math::Report;
using math::Tool;

namespace {

// Zone du compte rendu (panneau de verre) et du texte à l'intérieur.
constexpr int kPanelX = 10, kPanelY = 40, kPanelW = 300, kPanelH = 172;
constexpr int kTextX = 20, kTextW = 280;
constexpr int kContentTop = kPanelY + 8;
constexpr int kViewHeight = kPanelH - 16;
constexpr int kLineHeight = 11;  // échelle 1
constexpr int kBoxPad = 7;       // marge intérieure des cadres résultat / erreur
constexpr int kRowHeight = 14;   // lignes des tableaux
constexpr float kScrollStep = 33.0f;

// Champs de saisie.
constexpr float kEditorX = 26, kEditorW = 268, kEditorH = 34;

constexpr uint32_t kErrorColor = 0xEF4444;

constexpr const char* kCategoryNames[] = {
    "Calculs et équations",
    "Fonctions",
    "Géométrie",
    "Algèbre avancée",
};

bool isPercent(Tool t) { return t == Tool::Percentages; }

// L'entrée unique « Résoudre » utilise le solveur symbolique pour les
// exponentielles et logarithmes, et le solveur polynomial sinon.
bool needsExpLnSolver(const char* text) {
  for (int i = 0; text[i]; i++) {
    if (text[i] == 'e' && text[i + 1] == '^' && text[i + 2] == '(') return true;
    if (text[i] == 'l' && text[i + 1] == 'n' && text[i + 2] == '(') return true;
    if (text[i] == 'e' && text[i + 1] == 'x' && text[i + 2] == 'p' && text[i + 3] == '(') return true;
  }
  return false;
}

bool hasRelation(const char* text) {
  for (int i = 0; text[i]; i++) {
    char c = text[i];
    if (c == '=' || c == '<' || c == '>' || c == math::kLessEqual || c == math::kGreaterEqual) return true;
  }
  return false;
}

// Boîtes à outils des outils d'analyse.
using Entry = MathEditor::PaletteEntry;
constexpr char kSqrtParen[3] = {math::kSqrt, '(', 0};
constexpr char kLe[2] = {math::kLessEqual, 0};
constexpr char kGe[2] = {math::kGreaterEqual, 0};
constexpr char kPlusInf[3] = {'+', math::kInfinity, 0};
constexpr char kMinusInf[3] = {'-', math::kInfinity, 0};
constexpr Entry kFunctionPalette[] = {
    {"e", "e"}, {"e^(", "e^"}, {"ln(", "ln"}, {kSqrtParen, "√"}, {"sin(", "sin"}, {"cos(", "cos"},
};
constexpr Entry kValuePalette[] = {{"e", "e"}, {"e^(", "e^"}, {"ln(", "ln"}, {kSqrtParen, "√"}};
constexpr Entry kPointPalette[] = {{kPlusInf, "+∞"}, {kMinusInf, "-∞"}, {"e", "e"}, {"ln(", "ln"}};
constexpr Entry kOdePalette[] = {{"y'", "y'"}, {"y", "y"}, {"=", "="}, {"e", "e"}};
// e^x et ln sont des touches dédiées : inutile de les répéter ici.
constexpr Entry kEquationPalette[] = {
    {"=", "="}, {"<", "<"}, {">", ">"}, {kLe, "≤"}, {kGe, "≥"}, {"e", "e"},
};
template <int N>
constexpr int countOf(const Entry (&)[N]) {
  return N;
}

// Champs 2 et 3 des outils à plusieurs champs : index dans m_extra.
int extraIndex(Tool t, int field) {
  int i = ((int)t - (int)Tool::Derivative) * 2 + clamp(field, 1, 2) - 1;
  return i < 0 ? 0 : i;
}

// Interface propre aux outils des phases 3 et 4 (apps/maths_ui.h).
bool phaseUi(Tool t, mathsui::ToolUi& ui) {
  ui = mathsui::ToolUi();
  return mathsui::phase3Ui(t, ui) || mathsui::phase4Ui(t, ui);
}

// Copie `len` octets de `s` (terminée par un zéro) dans `out`.
void copyText(char* out, const char* s, int len) {
  for (int i = 0; i < len; i++) out[i] = s[i];
  out[len] = 0;
}

// Avance d'un point de code UTF-8.
int nextChar(const char* s, int i) {
  i++;
  while (s[i] && ((uint8_t)s[i] & 0xC0) == 0x80) i++;
  return i;
}

const char* toolTip(Tool t) {
  mathsui::ToolUi ui;
  if (phaseUi(t, ui)) return ui.tip ? ui.tip : "↑↓ : champ   OK : calculer";
  switch (t) {
    case Tool::Expand:
      return "Produits implicites : 2x, 3(x+1), (x+1)(x-2)";
    case Tool::Factor:
      return "Facteur commun, identités remarquables…";
    case Tool::Solve:
      return "Signes = < > ≤ ≥ : boîte à outils";
    case Tool::Quadratic:
      return "Saisir f(x) : Δ, racines, signe, variations";
    case Tool::Fractions:
      return "÷ : fraction   ( ) pour grouper";
    case Tool::Derivative:
      return "Dérivée, signe de f'(x), variations";
    case Tool::ExpLn:
      return "= < > ≤ ≥ : boîte à outils";
    case Tool::Tangent:
    case Tool::Primitive:
    case Tool::Limits:
      return "↑↓ : champ   Boîte à outils : e, ln, √";
    case Tool::Differential:
      return "↑↓ : champ   Boîte à outils : y', y, =";
    default:
      return "↑↓ : changer de ligne";
  }
}

// Flèche épaisse de (ax, ay) à (bx, by), pointe en b.
void drawArrow(Canvas& c, float ax, float ay, float bx, float by, Color color, uint8_t a) {
  float dx = bx - ax, dy = by - ay, len = fsqrt(dx * dx + dy * dy);
  if (len < 1.0f) return;
  dx /= len;
  dy /= len;
  c.fillCapsule(ax, ay, bx - dx * 1.5f, by - dy * 1.5f, 0.9f, color, a);
  float hx = bx - dx * 6.0f, hy = by - dy * 6.0f;
  c.fillCapsule(bx, by, hx - dy * 3.5f, hy + dx * 3.5f, 0.9f, color, a);
  c.fillCapsule(bx, by, hx + dy * 3.5f, hy - dx * 3.5f, 0.9f, color, a);
}

}  // namespace

// --- Icône ------------------------------------------------------------------

static App* createMaths(void* arena) { return new (arena) MathsApp(); }
const ArenaApp::Info MathsApp::kTile = {"Maths", "Calcul littéral, équations, analyse…", 0x8B5CF6, MathsApp::icon,
                                        nullptr, createMaths};

void MathsApp::icon(Canvas& c, float cx, float cy, float size, uint8_t alpha) {
  // Racine carrée de x : coche, grand trait, barre ; un x dessous.
  float s = size, t = s * 0.055f;
  float x0 = cx - s * 0.42f, y0 = cy + s * 0.02f;
  float x1 = cx - s * 0.33f, y1 = cy - s * 0.03f;
  float x2 = cx - s * 0.19f, y2 = cy + s * 0.30f;
  float x3 = cx - s * 0.03f, y3 = cy - s * 0.30f;
  float x4 = cx + s * 0.42f;
  c.fillCapsule(x0, y0, x1, y1, t * 0.8f, 0xFFFF, alpha);
  c.fillCapsule(x1, y1, x2, y2, t, 0xFFFF, alpha);
  c.fillCapsule(x2, y2, x3, y3, t, 0xFFFF, alpha);
  c.fillCapsule(x3, y3, x4, y3, t, 0xFFFF, alpha);
  float ax = cx + s * 0.07f, bx = cx + s * 0.31f, ty = cy - s * 0.15f, by = cy + s * 0.17f;
  c.fillCapsule(ax, ty, bx, by, t, 0xFFFF, alpha);
  c.fillCapsule(bx, ty, ax, by, t, 0xFFFF, alpha);
}

// --- Écrans -----------------------------------------------------------------

void MathsApp::enter(Shell&) {
  m_menuCategory = -1;
  if (!m_menuReady) {
    int n = 0;
    m_rootItems[n++] = SettingItem::button("Console", kConsoleAction);
    for (int i = 0; i < kCategoryCount; i++) {
      m_rootItems[n++] = SettingItem::button(kCategoryNames[i], kCategoryAction + i);
    }
    m_rootCount = n;
    configureEditors();
    m_console.init();
    m_menuReady = true;
    openMenu(false);
    return;
  }
  openMenu(true);
}

void MathsApp::configureEditors() {
  for (MathEditor& e : m_editors) e.setViewWidth((int)kEditorW);
  for (MathEditor& e : m_fields) e.setViewWidth((int)kEditorW);
  for (MathEditor& e : m_extra) {
    e.setViewWidth((int)kEditorW);
    e.setFunctions(true);
    e.setPalette(kValuePalette, countOf(kValuePalette));
  }
  MathEditor& solveEditor = m_editors[(int)Tool::Solve];
  solveEditor.setFunctions(true);  // touches physiques e^x et ln
  solveEditor.setPalette(kEquationPalette, countOf(kEquationPalette));
  for (int i = 0; i < kToolCount; i++) {
    Tool t = (Tool)i;
    if (!math::isAnalysisTool(t)) continue;
    MathEditor& e = m_editors[i];
    e.setFunctions(true);
    if (t == Tool::ExpLn)
      e.setPalette(kEquationPalette, countOf(kEquationPalette));
    else if (t == Tool::Differential)
      e.setPalette(kOdePalette, countOf(kOdePalette));
    else
      e.setPalette(kFunctionPalette, countOf(kFunctionPalette));
  }
  m_extra[extraIndex(Tool::Limits, 1)].setPalette(kPointPalette, countOf(kPointPalette));
  // Phases 3 et 4 : réglages fournis par chaque phase.
  for (int i = 0; i < kToolCount; i++) {
    mathsui::ToolUi ui;
    if (!phaseUi((Tool)i, ui)) continue;
    m_editors[i].setFunctions(ui.functions);
    m_editors[i].setComma(ui.comma);
    if (ui.palette) m_editors[i].setPalette(ui.palette, ui.paletteCount);
    for (int f = 1; f <= 2; f++) {
      MathEditor& e = m_extra[extraIndex((Tool)i, f)];
      e.setFunctions(ui.functions);
      e.setComma(ui.comma);
      if (ui.extraPalette[f - 1]) e.setPalette(ui.extraPalette[f - 1], ui.extraCount[f - 1]);
    }
  }
}

bool MathsApp::isMulti() const { return math::isAnalysisTool(m_tool) && math::toolFieldCount(m_tool) > 1; }

int MathsApp::fieldCount() const { return isMulti() ? math::toolFieldCount(m_tool) : 1; }

MathEditor& MathsApp::field(int i) { return i <= 0 ? m_editors[(int)m_tool] : m_extra[extraIndex(m_tool, i)]; }

const MathEditor& MathsApp::field(int i) const {
  return i <= 0 ? m_editors[(int)m_tool] : m_extra[extraIndex(m_tool, i)];
}

void MathsApp::buildCategoryItems() {
  int n = 0;
  auto add = [&](Tool tool) {
    m_categoryItems[n++] = SettingItem::button(math::toolName(tool), 1 + (int)tool);
  };
  switch (m_menuCategory) {
    case kCalculationsCategory:
      add(Tool::Expand);
      add(Tool::Factor);
      m_categoryItems[n++] = SettingItem::button(math::toolName(Tool::Solve), kMergedSolveAction);
      add(Tool::Quadratic);
      add(Tool::Percentages);
      break;
    case kFunctionsCategory:
      add(Tool::Limits);
      add(Tool::Derivative);
      add(Tool::Tangent);
      add(Tool::Primitive);
      add(Tool::Differential);
      break;
    case kGeometryCategory:
      add(Tool::Triangle);
      add(Tool::Trigonometry);
      add(Tool::Vectors);
      break;
    case kAdvancedCategory:
      add(Tool::Arithmetic);
      add(Tool::Complex);
      add(Tool::Matrix);
      break;
    default:
      break;
  }
  m_categoryCount = n;
}

void MathsApp::openCategory(int category) {
  m_menuCategory = category;
  buildCategoryItems();
  openMenu(false);
}

void MathsApp::openMenu(bool keepCursor) {
  m_screen = Screen::Menu;
  m_screenTime = 0;
  if (m_menuCategory < 0) {
    m_menu.setViewport(40, 236);
    m_menu.setItems(m_rootItems, m_rootCount, keepCursor);
  } else {
    m_submenu.setViewport(40, 236);
    m_submenu.setItems(m_categoryItems, m_categoryCount, keepCursor);
  }
}

void MathsApp::openConsole() {
  m_screen = Screen::Console;
  m_screenTime = 0;
  m_fromConsole = false;
  m_mergedSolve = false;
  m_menuCategory = -1;
  m_console.resume();
}

void MathsApp::openInput(Tool tool) {
  m_fromConsole = false;
  m_tool = tool;
  m_mergedSolve = false;
  m_screen = Screen::Input;
  m_screenTime = 0;
  if (isPercent(tool)) {
    m_focus = clamp(m_focus, 1, math::percentFieldCount((math::PercentMode)m_percentMode));
    for (MathEditor& e : m_fields) e.reset();
  } else {
    m_fieldFocus = 0;
    for (int i = 0; i < fieldCount(); i++) field(i).reset();
  }
}

void MathsApp::compute() {
  m_report.clear();
  if (m_mergedSolve) {
    const char* input = m_editors[(int)Tool::Solve].text();
    char normalized[math::kInputCapacity + 1];
    if (input[0] && !hasRelation(input)) {
      int n = 0;
      while (input[n]) n++;
      if (n <= math::kInputCapacity - 2) {
        for (int i = 0; i < n; i++) normalized[i] = input[i];
        normalized[n] = '=';
        normalized[n + 1] = '0';
        normalized[n + 2] = 0;
        m_editors[(int)Tool::Solve].setText(normalized);
        input = normalized;
      }
    }
    if (needsExpLnSolver(input)) {
      const char* fields[math::kMaxFields] = {input, "", ""};
      math::runFields(Tool::ExpLn, fields, m_report);
    } else {
      math::run(Tool::Solve, input, m_report);
    }
  } else if (isPercent(m_tool)) {
    const char* const fields[2] = {m_fields[0].text(), m_fields[1].text()};
    math::runPercent((math::PercentMode)m_percentMode, fields, m_report);
  } else if (math::isAnalysisTool(m_tool)) {
    const char* fields[math::kMaxFields] = {"", "", ""};
    for (int i = 0; i < fieldCount() && i < math::kMaxFields; i++) fields[i] = field(i).text();
    math::runFields(m_tool, fields, m_report);
  } else {
    math::run(m_tool, m_editors[(int)m_tool].text(), m_report);
  }
  layout();
  m_screen = Screen::Result;
  m_screenTime = 0;
  m_scroll.snap(0);
}

// --- Mise en page du compte rendu -------------------------------------------

// Replie `text` à `width` px (coupure aux espaces, suite en retrait) ; renvoie
// le y sous la dernière ligne.
int MathsApp::wrap(uint8_t item, const char* text, int y, int width, int scale, int indent, int lineHeight) {
  const int advance = 6 * scale;
  const int contIndent = scale == 1 ? 12 : 0;
  int pos = 0;
  bool first = true;
  while (text[pos] == ' ') pos++;
  do {
    int avail = (width - (first ? 0 : contIndent) + 1) / advance;
    int i = pos, n = 0, lastSpace = -1;
    while (text[i] && text[i] != '\n' && n < avail) {
      if (text[i] == ' ') lastSpace = i;
      i = nextChar(text, i);
      n++;
    }
    int end, next;
    if (!text[i] || text[i] == '\n') {
      end = i;
      next = text[i] ? i + 1 : i;
    } else if (text[i] == ' ') {
      end = i;
      next = i + 1;
    } else if (lastSpace > pos) {
      end = lastSpace;
      next = lastSpace + 1;
    } else {
      end = i;
      next = i;
    }
    if (m_lineCount < kMaxLines) {
      Line& l = m_lines[m_lineCount++];
      l.item = item;
      l.scale = (uint8_t)scale;
      l.indent = (uint8_t)(indent + (first ? 0 : contIndent));
      l.start = (uint16_t)pos;
      l.length = (uint8_t)min(end - pos, 255);
      l.y = (int16_t)y;
    }
    y += lineHeight;
    first = false;
    pos = next;
    while (text[pos] == ' ') pos++;
  } while (text[pos]);
  return y;
}

void MathsApp::layout() {
  m_lineCount = 0;
  int y = 0;
  int count = clamp(m_report.count, 0, (int)Report::kMaxItems);
  for (int i = 0; i < count; i++) {
    const Report::Item& it = m_report.items[i];
    Block& b = m_blocks[i];
    b.y = b.h = 0;
    uint8_t item = (uint8_t)i;
    switch (it.kind) {
      case Report::Kind::Title:
        if (y > 0) y += 7;
        y = wrap(item, it.text, y, kTextW - 8, 1, 8, kLineHeight) + 2;
        break;
      case Report::Kind::Step:
        y = wrap(item, it.text, y, kTextW, 1, 0, kLineHeight);
        break;
      case Report::Kind::Note:
        y = wrap(item, it.text, y, kTextW, 1, 0, kLineHeight);
        break;
      case Report::Kind::Result:
      case Report::Kind::Error: {
        y += 3;
        b.y = (int16_t)y;
        int inner = kTextW - 2 * kBoxPad;
        int end;
        if (it.kind == Report::Kind::Result && Canvas::textWidth(it.text, 2) <= inner && it.text[0]) {
          end = wrap(item, it.text, y + kBoxPad, inner, 2, kBoxPad, 18) - 2;
        } else {
          end = wrap(item, it.text, y + kBoxPad, inner, 1, kBoxPad, kLineHeight) - 3;
        }
        b.h = (int16_t)(end + kBoxPad - y);
        y += b.h + 5;
        break;
      }
      case Report::Kind::SignTable: {
        y += 4;
        int t = it.table;
        int rows = t < m_report.signTableCount ? m_report.signTables[t].rowCount : 0;
        b.y = (int16_t)y;
        b.h = (int16_t)(kRowHeight * (rows + 1) + 1);
        y += b.h + 7;
        break;
      }
      case Report::Kind::VarTable:
        y += 4;
        b.y = (int16_t)y;
        b.h = m_report.hasVarTable ? (int16_t)(kRowHeight + 46) : 0;
        y += b.h + 7;
        break;
    }
  }
  if (m_report.truncated) {
    y += 4;
    y = wrap(kTruncatedItem, "(résultat tronqué)", y, kTextW, 1, 0, kLineHeight);
  }
  m_contentHeight = y;
}

float MathsApp::maxScroll() const { return max(0.0f, (float)(m_contentHeight - kViewHeight + 4)); }

// --- Mise à jour ------------------------------------------------------------

bool MathsApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  bool redraw = m_screenTime < 300.0f;
  m_screenTime += (float)dtMs;
  switch (m_screen) {
    case Screen::Menu: {
      SettingsList& menu = m_menuCategory < 0 ? m_menu : m_submenu;
      SettingsList::Result r = menu.update(in, dtMs);
      if (r.action >= kCategoryAction && r.action < kCategoryAction + kCategoryCount) {
        openCategory(r.action - kCategoryAction);
        return true;
      }
      if (r.action == kConsoleAction) {
        openConsole();
        return true;
      }
      if (r.action == kMergedSolveAction) {
        openInput(Tool::Solve);
        m_mergedSolve = true;
        return true;
      }
      if (r.action > 0) {
        openInput((Tool)(r.action - 1));
        return true;
      }
      if (in.pressed(Key::Back) && !r.consumedBack) {
        if (m_menuCategory >= 0) {
          m_menuCategory = -1;
          openMenu(true);
        } else {
          finish(shell);
        }
        return true;
      }
      return redraw || r.redraw;
    }
    case Screen::Input:
      return updateInput(shell, in, dtMs) || redraw;
    case Screen::Result:
      return updateResult(in, dtMs) || redraw;
    case Screen::Console: {
      MathsConsole::Result r = m_console.update(in, dtMs, m_report);
      if (r.exit) {
        openMenu(true);
        return true;
      }
      if (r.steps >= 0) {
        m_console.runSteps(r.steps, m_report, m_stepsTitle, (int)sizeof(m_stepsTitle));
        layout();
        m_fromConsole = true;
        m_screen = Screen::Result;
        m_screenTime = 0;
        m_scroll.snap(0);
        return true;
      }
      return r.redraw || redraw;
    }
  }
  return redraw;
}

bool MathsApp::updateInput(Shell&, const Input& in, uint32_t dtMs) {
  if (isMulti()) {
    MathEditor& ed = field(m_fieldFocus);
    bool palette = ed.paletteOpen();
    if (!palette && in.pressed(Key::Up) && m_fieldFocus > 0) {
      m_fieldFocus--;
      field(m_fieldFocus).reset();
      return true;
    }
    if (!palette && in.pressed(Key::Down) && m_fieldFocus < fieldCount() - 1) {
      m_fieldFocus++;
      field(m_fieldFocus).reset();
      return true;
    }
    MathEditor::Result r = ed.update(in, dtMs);
    if (r.submit) {
      compute();
      return true;
    }
    if (in.pressed(Key::Back) && !r.consumedBack) {
      openMenu(true);
      return true;
    }
    return r.redraw;
  }
  if (!isPercent(m_tool)) {
    MathEditor::Result r = m_editors[(int)m_tool].update(in, dtMs);
    if (r.submit) {
      compute();
      return true;
    }
    if (in.pressed(Key::Back) && !r.consumedBack) {
      openMenu(true);
      return true;
    }
    return r.redraw;
  }

  // Pourcentages : ligne 0 = type de calcul, puis un ou deux champs.
  int fields = math::percentFieldCount((math::PercentMode)m_percentMode);
  bool redraw = false;
  if (m_focus == 0) {
    if (in.pressed(Key::Back)) {
      openMenu(true);
      return true;
    }
    if (in.confirm()) {
      compute();
      return true;
    }
    int dir = (in.pressed(Key::Right) ? 1 : 0) - (in.pressed(Key::Left) ? 1 : 0);
    if (dir != 0) {
      m_percentMode = (m_percentMode + dir + kPercentModes) % kPercentModes;
      return true;
    }
    if (in.pressed(Key::Down)) {
      m_focus = 1;
      m_fields[0].reset();
      return true;
    }
    if (!in.any() || in.pressed(Key::Up)) return false;
    // Une autre touche : on passe au premier champ, qui la reçoit.
    m_focus = 1;
    m_fields[0].reset();
    redraw = true;
  } else {
    bool fieldPalette = m_fields[m_focus - 1].paletteOpen();
    if (!fieldPalette && in.pressed(Key::Up)) {
      m_focus--;
      if (m_focus > 0) m_fields[m_focus - 1].reset();
      return true;
    }
    if (!fieldPalette && in.pressed(Key::Down) && m_focus < fields) {
      m_focus++;
      m_fields[m_focus - 1].reset();
      return true;
    }
  }
  MathEditor::Result r = m_fields[m_focus - 1].update(in, dtMs);
  if (r.submit) {
    compute();
    return true;
  }
  if (in.pressed(Key::Back) && !r.consumedBack) {
    openMenu(true);
    return true;
  }
  return redraw || r.redraw;
}

bool MathsApp::updateResult(const Input& in, uint32_t dtMs) {
  if (in.pressed(Key::Back) || in.confirm()) {
    if (m_fromConsole) {
      openConsole();
      return true;
    }
    m_screen = Screen::Input;
    m_screenTime = 0;
    if (isPercent(m_tool)) {
      if (m_focus > 0) m_fields[m_focus - 1].reset();
    } else {
      field(m_fieldFocus).reset();
    }
    return true;
  }
  float target = m_scroll.target;
  if (in.pressed(Key::Down)) target += kScrollStep;
  if (in.pressed(Key::Up)) target -= kScrollStep;
  float limit = maxScroll();
  if (target != m_scroll.target) {
    // Rebond en bout de compte rendu.
    if (target < 0 || target > limit) m_scroll.velocity += target < 0 ? -90.0f : 90.0f;
    m_scroll.target = clamp(target, 0.0f, limit);
  }
  bool moved = m_scroll.step((float)dtMs * 0.001f);
  // Apparition en cascade des lignes.
  bool cascade = m_screenTime < 300.0f + (float)min(m_contentHeight, kViewHeight + 40) * 1.4f;
  return moved || cascade || in.any();
}

// --- Dessin -----------------------------------------------------------------

const char* MathsApp::menuTitle() const {
  return m_menuCategory < 0 ? "Maths" : kCategoryNames[m_menuCategory];
}

const char* MathsApp::toolTitle() const {
  return m_mergedSolve ? math::toolName(Tool::Solve) : math::toolName(m_tool);
}

const char* MathsApp::toolExample() const {
  return m_mergedSolve ? "x^2-5x+6=0  ou  e^(2x)=1" : math::toolHint(m_tool);
}

void MathsApp::drawTitle(Canvas& c, const Palette& p, const char* title, uint8_t a) const {
  if (Canvas::textWidth(title, 2) <= 292) {
    c.drawText(title, 18, 14, 2, p.text, a);
  } else {
    c.drawText(title, 18, 18, 1, p.text, a);
  }
}

void MathsApp::draw(Canvas& c, const Palette& p) const {
  float o = saturate(m_screenTime / 220.0f);
  if (m_screen == Screen::Console) {
    // Catalogue ouvert : on ne dessine pas ce qu'il recouvre (fond, historique,
    // voile) — près de la moitié du travail par image. Rendu identique.
    Rect hidden{0, 0, 0, 0};
    if (m_console.hiddenRect(p, o, hidden)) {
      Rect saved = c.clip();
      Rect parts[4];
      int n = subtractRect(saved, hidden, parts);
      for (int i = 0; i < n; i++) {
        c.setClip(parts[i]);
        drawBackdrop(c, p);
        m_console.drawBody(c, p, o);
      }
      c.setClip(saved);
    } else {
      drawBackdrop(c, p);
      m_console.drawBody(c, p, o);
    }
    m_console.drawOverlay(c, p, o, hidden);
    return;
  }
  drawBackdrop(c, p);
  switch (m_screen) {
    case Screen::Menu:
      drawTitle(c, p, menuTitle(), 255);
      if (m_menuCategory < 0)
        m_menu.draw(c, p, o);
      else
        m_submenu.draw(c, p, o);
      return;
    case Screen::Input:
      if (isPercent(m_tool)) {
        drawPercentInput(c, p, o);
      } else if (isMulti()) {
        drawFieldsInput(c, p, o);
      } else {
        drawInput(c, p, o);
      }
      return;
    case Screen::Result:
      drawResult(c, p, o);
      return;
    case Screen::Console:
      m_console.draw(c, p, o);
      return;
  }
}

static void drawAlphaBadge(Canvas& c, const Palette& p, MathEditor::AlphaMode mode, float right, float y, float o) {
  if (mode == MathEditor::AlphaMode::Off) return;
  const char* label = mode == MathEditor::AlphaMode::Locked ? "alpha verrouillé" : "alpha";
  float w = (float)Canvas::textWidth(label, 1) + 12;
  c.fillRoundRect(right - w, y, w, 13, 6.5f, p.accent, alpha(o));
  c.drawText(label, (int)(right - w + 6), (int)y + 3, 1, 0xFFFF, alpha(o));
}

static void drawInputHints(Canvas& c, const Palette& p, const char* tip, float o) {
  c.drawTextCentered("OK : calculer   ←→ curseur   Retour : menu", 160, 208, 1, p.text, alpha(o * 0.9f));
  c.drawTextCentered(tip, 160, 222, 1, p.textDim, alpha(o));
}

void MathsApp::drawInput(Canvas& c, const Palette& p, float o) const {
  float e = easeOutCubic(o), dy = (1.0f - e) * 10.0f;
  uint8_t a = alpha(o);
  const MathEditor& ed = m_editors[(int)m_tool];
  drawTitle(c, p, toolTitle(), 255);
  drawGlass(c, p, 14, 44 + dy, 292, 150, -1, o);
  c.drawText("Exemple :", 26, (int)(56 + dy), 1, p.textDim, a);
  char hint[Report::kTextSize];
  mathDisplayText(toolExample(), hint, (int)sizeof(hint));
  c.drawText(hint, 26 + Canvas::textWidth("Exemple : ", 1), (int)(56 + dy), 1, p.text, a);
  drawAlphaBadge(c, p, ed.alphaMode(), 294, 53 + dy, o);
  float boxY = 74 + dy;
  ed.draw(c, p, kEditorX, boxY, kEditorW, kEditorH, true, o, "Tapez votre expression");
  // Rappel des touches dans le panneau.
  c.drawText("Touches", 26, (int)(122 + dy), 1, p.accent, a);
  mathsui::ToolUi ui;
  if (m_mergedSolve) {
    c.drawText("x,n,t : x    e^x : e^(    ln : ln(", 26, (int)(138 + dy), 1, p.textDim, a);
    c.drawText("Boîte à outils : = < > ≤ ≥ e", 26, (int)(151 + dy), 1, p.textDim, a);
    c.drawText("Polynôme ou exp/ln : détection automatique", 26, (int)(164 + dy), 1, p.textDim, a);
    c.drawText("Sans relation : = 0 ajouté automatiquement", 26, (int)(177 + dy), 1, p.textDim, a);
  } else if (phaseUi(m_tool, ui) && ui.keys[0]) {
    for (int k = 0; k < 3; k++) {
      if (ui.keys[k]) c.drawText(ui.keys[k], 26, (int)(138 + 13 * k + dy), 1, p.textDim, a);
    }
  } else if (math::isAnalysisTool(m_tool)) {
    c.drawText("x,n,t : x    e^x : e^(    ln : ln(", 26, (int)(138 + dy), 1, p.textDim, a);
    c.drawText("√ : √(       x^y : puissance   sin, cos", 26, (int)(151 + dy), 1, p.textDim, a);
    c.drawText(m_tool == Tool::ExpLn ? "Boîte à outils : = < > ≤ ≥ e"
                                     : "Boîte à outils : e (constante), e^, ln, √",
               26, (int)(164 + dy), 1, p.textDim, a);
  } else {
    c.drawText("x,n,t : x         alpha : une lettre", 26, (int)(138 + dy), 1, p.textDim, a);
    c.drawText("x^y : puissance   alpha x2 : verrouillé", 26, (int)(151 + dy), 1, p.textDim, a);
    c.drawText("x² : carré        Boîte à outils : = < > ≤ ≥", 26, (int)(164 + dy), 1, p.textDim, a);
  }
  drawInputHints(c, p, toolTip(m_tool), o);
  ed.drawPalette(c, p, 160, boxY + kEditorH + 6, o);
}

void MathsApp::drawPercentInput(Canvas& c, const Palette& p, float o) const {
  float e = easeOutCubic(o), dy = (1.0f - e) * 10.0f;
  uint8_t a = alpha(o);
  math::PercentMode mode = (math::PercentMode)m_percentMode;
  drawTitle(c, p, toolTitle(), 255);
  drawGlass(c, p, 14, 44 + dy, 292, 150, -1, o);

  // Type de calcul.
  float my = 52 + dy;
  bool modeFocus = m_focus == 0;
  c.fillRoundRect(kEditorX, my, kEditorW, 22, 9, modeFocus ? p.accent : p.surface,
                  alpha(o * (modeFocus ? 0.25f : 0.45f)));
  if (modeFocus) c.strokeRoundRect(kEditorX, my, kEditorW, 22, 9, 1.5f, p.accent, alpha(o * 0.9f));
  const char* name = math::percentModeName(mode);
  c.drawTextCentered(name, 160, (int)my + 7, 1, p.text, a);
  int nw = Canvas::textWidth(name, 1);
  c.drawText("‹", 160 - nw / 2 - 14, (int)my + 7, 1, modeFocus ? p.accent : p.textDim, a);
  c.drawText("›", 160 + nw / 2 + 9, (int)my + 7, 1, modeFocus ? p.accent : p.textDim, a);
  // Points : position du type de calcul.
  for (int i = 0; i < kPercentModes; i++) {
    float px = 160 + ((float)i - (kPercentModes - 1) * 0.5f) * 8.0f;
    c.fillCircle(px, my + 27, i == m_percentMode ? 2.2f : 1.6f, i == m_percentMode ? p.accent : p.textDim,
                 alpha(o * (i == m_percentMode ? 1.0f : 0.5f)));
  }

  int fields = math::percentFieldCount(mode);
  for (int f = 0; f < fields && f < 2; f++) {
    float fy = 90 + dy + (float)f * 52;
    const char* label = math::percentFieldName(mode, f);
    bool focused = m_focus == f + 1;
    c.drawText(label ? label : "", 26, (int)fy, 1, focused ? p.accent : p.textDim, a);
    m_fields[f].draw(c, p, kEditorX, fy + 12, kEditorW, kEditorH, focused, o, "Valeur");
  }
  if (m_focus > 0) {
    const MathEditor& ed = m_fields[m_focus - 1];
    drawAlphaBadge(c, p, ed.alphaMode(), 294, 90 + dy + (float)(m_focus - 1) * 52 - 3, o);
  }
  drawInputHints(c, p, m_focus == 0 ? "←→ : type de calcul   ↓ : valeurs" : "↑↓ : changer de ligne", o);
  if (m_focus > 0) {
    m_fields[m_focus - 1].drawPalette(c, p, 160, 90 + dy + (float)(m_focus - 1) * 52 + 12 + kEditorH + 4, o);
  }
}

// Outils d'analyse à plusieurs champs : libellé + exemple, puis la case.
void MathsApp::drawFieldsInput(Canvas& c, const Palette& p, float o) const {
  float e = easeOutCubic(o), dy = (1.0f - e) * 10.0f;
  uint8_t a = alpha(o);
  drawTitle(c, p, toolTitle(), 255);
  drawGlass(c, p, 14, 44 + dy, 292, 150, -1, o);
  int n = fieldCount();
  float step = n >= 3 ? 46.0f : 56.0f, boxH = n >= 3 ? 28.0f : kEditorH;
  float top = n >= 3 ? 50.0f : 54.0f;
  char hint[Report::kTextSize];
  for (int f = 0; f < n; f++) {
    float fy = top + dy + (float)f * step;
    bool focused = m_fieldFocus == f;
    const char* label = math::toolFieldName(m_tool, f);
    c.drawText(label ? label : "", 26, (int)fy, 1, focused ? p.accent : p.textDim, a);
    // Exemple à droite du libellé.
    char ex[48] = "ex. ";
    mathDisplayText(math::toolFieldHint(m_tool, f), hint, (int)sizeof(hint));
    int k = 4;
    for (int i = 0; hint[i] && k < (int)sizeof(ex) - 1; i++) ex[k++] = hint[i];
    ex[k] = 0;
    int lw = Canvas::textWidth(label ? label : "", 1);
    int ew = Canvas::textWidth(ex, 1);
    if (26 + lw + 10 + ew <= 294) c.drawText(ex, 294 - ew, (int)fy, 1, p.textDim, alpha(o * 0.8f));
    bool optional = f > 0 && (m_tool == Tool::Primitive || m_tool == Tool::Differential);
    const char* empty = optional ? "Facultatif" : (f == 0 ? "Tapez f(x)" : "Valeur");
    mathsui::ToolUi ui;
    if (phaseUi(m_tool, ui)) empty = ui.placeholder[f] ? ui.placeholder[f] : "Saisir";
    field(f).draw(c, p, kEditorX, fy + 11, kEditorW, boxH, focused, o, empty);
  }
  float fy = top + dy + (float)m_fieldFocus * step;
  drawAlphaBadge(c, p, field(m_fieldFocus).alphaMode(), 294, fy - 3, o);
  drawInputHints(c, p, toolTip(m_tool), o);
  // Boîte à outils sous la case (au-dessus si la place manque).
  float py = fy + 11 + boxH + 4;
  if (py + 62 > 238) py = fy - 66;
  field(m_fieldFocus).drawPalette(c, p, 160, py, o);
}

void MathsApp::drawResult(Canvas& c, const Palette& p, float o) const {
  drawTitle(c, p, m_fromConsole ? m_stepsTitle : toolTitle(), 255);
  drawGlass(c, p, kPanelX, kPanelY, kPanelW, kPanelH, -1, o);

  Rect saved = c.clip();
  c.setClip(Rect{kPanelX + 2, kPanelY + 3, kPanelW - 4, kPanelH - 6}.intersected(saved));
  float base = (float)kContentTop - m_scroll.value;
  // Cascade : chaque ligne apparaît un peu après celle du dessus.
  auto lineAlpha = [&](int y) -> uint8_t {
    float delay = 60.0f + (float)min(max(y, 0), kViewHeight + 40) * 1.4f;
    return alpha(saturate((m_screenTime - delay) / 200.0f));
  };
  const Color red = toColor(kErrorColor);

  int count = clamp(m_report.count, 0, (int)Report::kMaxItems);
  for (int i = 0; i < count; i++) {
    const Block& b = m_blocks[i];
    if (b.h <= 0) continue;
    int y = (int)(base + (float)b.y + 0.5f);
    if (!c.intersects(kPanelX, y - 2, kPanelW, b.h + 4)) continue;
    uint8_t a = lineAlpha(b.y);
    if (a == 0) continue;
    const Report::Item& it = m_report.items[i];
    switch (it.kind) {
      case Report::Kind::Result:
        c.fillRoundRect(kTextX - 2, (float)y, kTextW + 4, b.h, 9, p.accent, (uint8_t)(a * 0.24f));
        c.strokeRoundRect(kTextX - 2, (float)y, kTextW + 4, b.h, 9, 1.5f, p.accent, (uint8_t)(a * 0.85f));
        break;
      case Report::Kind::Error:
        c.fillRoundRect(kTextX - 2, (float)y, kTextW + 4, b.h, 9, red, (uint8_t)(a * 0.22f));
        c.strokeRoundRect(kTextX - 2, (float)y, kTextW + 4, b.h, 9, 1.5f, red, (uint8_t)(a * 0.85f));
        break;
      case Report::Kind::SignTable:
        if (it.table < m_report.signTableCount) drawSignTable(c, p, m_report.signTables[it.table], y, a);
        break;
      case Report::Kind::VarTable:
        if (m_report.hasVarTable) drawVarTable(c, p, m_report.varTable, y, a);
        break;
      default:
        break;
    }
  }

  char buf[Report::kTextSize + 1];
  for (int l = 0; l < m_lineCount; l++) {
    const Line& line = m_lines[l];
    int y = (int)(base + (float)line.y + 0.5f);
    if (!c.intersects(kPanelX, y - 2, kPanelW, 9 * line.scale + 4)) continue;
    uint8_t a = lineAlpha(line.y);
    if (a == 0) continue;
    Color color = p.text;
    if (line.item == kTruncatedItem) {
      c.drawText("(résultat tronqué)", kTextX, y, 1, p.textDim, a);
      continue;
    }
    const Report::Item& it = m_report.items[line.item];
    copyText(buf, it.text + line.start, line.length);
    switch (it.kind) {
      case Report::Kind::Title:
        color = p.accent;
        c.fillRoundRect(kTextX - 4, (float)y, 3, 8, 1.5f, p.accent, a);
        break;
      case Report::Kind::Note:
        color = p.textDim;
        break;
      default:
        break;
    }
    c.drawText(buf, kTextX + line.indent, y, line.scale, color, a);
  }
  c.setClip(saved);

  // Ascenseur.
  float limit = maxScroll();
  if (limit > 0) {
    float view = (float)kViewHeight, content = (float)m_contentHeight;
    float barH = max(view * view / content, 16.0f);
    float barY = (float)kPanelY + 8 + (view - barH) * saturate(m_scroll.value / limit);
    c.fillRoundRect(kPanelX + kPanelW - 6, barY, 3, barH, 1.5f, p.textDim, alpha(o * 0.6f));
  }
  const char* hint = m_fromConsole ? (limit > 0 ? "↑↓ défiler   OK / Retour : console" : "OK / Retour : console")
                     : (limit > 0 ? "↑↓ défiler   OK / Retour : modifier la saisie" : "OK / Retour : modifier la saisie");
  c.drawTextCentered(hint, 160, 220, 1, p.textDim, alpha(o));
}

// Tableau de signes : ligne des x (-∞, valeurs remarquables, +∞), puis une
// ligne par facteur ; la dernière (le produit) est séparée par un trait plein.
void MathsApp::drawSignTable(Canvas& c, const Palette& p, const math::SignTable& t, int y, uint8_t a) const {
  int roots = clamp(t.rootCount, 0, math::SignTable::kMaxRoots);
  int rows = clamp(t.rowCount, 0, math::SignTable::kMaxRows);
  int labelW = Canvas::textWidth("x", 1);
  for (int r = 0; r < rows; r++) labelW = max(labelW, Canvas::textWidth(t.labels[r], 1));
  labelW = clamp(labelW + 10, 34, 110);
  int x0 = kTextX - 2, w = kTextW + 4, h = kRowHeight * (rows + 1);
  float xa = (float)(x0 + labelW), xb = (float)(x0 + w);
  float p0 = xa + 12, pn = xb - 12;
  auto column = [&](int i) { return p0 + (pn - p0) * (float)i / (float)(roots + 1); };  // 0 : -∞, roots+1 : +∞
  uint8_t line = (uint8_t)(a * 0.45f), faint = (uint8_t)(a * 0.25f);

  c.fillRoundRect((float)x0, (float)y, (float)w, (float)h, 6, p.surface, (uint8_t)(a * 0.4f));
  c.strokeRoundRect((float)x0, (float)y, (float)w, (float)h, 6, 1, p.textDim, line);
  c.fillRect((int)xa, y + 1, 1, h - 2, p.textDim, line);
  for (int r = 1; r <= rows; r++) {
    bool last = r == rows && rows > 1;
    c.fillRect(x0 + 1, y + r * kRowHeight, w - 2, 1, last ? p.text : p.textDim, last ? (uint8_t)(a * 0.6f) : line);
  }

  // Ligne des x.
  c.drawText("x", x0 + 5, y + 3, 1, p.accent, a);
  c.drawTextCentered(t.ends[0][0] ? t.ends[0] : "-∞", (int)p0, y + 3, 1, p.text, a);
  c.drawTextCentered(t.ends[1][0] ? t.ends[1] : "+∞", (int)pn, y + 3, 1, p.text, a);
  for (int i = 0; i < roots; i++) c.drawTextCentered(t.roots[i], (int)column(i + 1), y + 3, 1, p.text, a);

  // Lignes de signes.
  for (int r = 0; r < rows; r++) {
    int ry = y + (r + 1) * kRowHeight;
    bool last = r == rows - 1 && rows > 1;
    Rect saved = c.clip();
    c.setClip(Rect{x0 + 2, ry, labelW - 4, kRowHeight}.intersected(saved));
    c.drawText(t.labels[r], x0 + 5, ry + 3, 1, last ? p.accent : p.text, a);
    c.setClip(saved);
    for (int k = 0; k < 2 * roots + 1; k++) {
      char cell = t.cells[r][k];
      if (k % 2 == 0) {
        float cx = (column(k / 2) + column(k / 2 + 1)) * 0.5f;
        const char* s = cell == '+' ? "+" : cell == '-' ? "−" : nullptr;
        if (s) c.drawTextCentered(s, (int)(cx + 0.5f), ry + 3, 1, last ? p.accent : p.text, a);
        continue;
      }
      int cx = (int)(column(k / 2 + 1) + 0.5f);
      if (cell == '0') {
        c.fillRect(cx, ry + 1, 1, 2, p.textDim, faint);
        c.fillRect(cx, ry + 12, 1, 2, p.textDim, faint);
        c.drawTextCentered("0", cx + 1, ry + 3, 1, p.text, a);
      } else if (cell == '|') {
        c.fillRect(cx, ry + 1, 1, kRowHeight - 1, p.textDim, faint);
      } else if (cell == 'D') {
        // Valeur interdite : double barre.
        c.fillRect(cx - 1, ry + 1, 1, kRowHeight - 1, p.text, line);
        c.fillRect(cx + 2, ry + 1, 1, kRowHeight - 1, p.text, line);
      } else if (cell && cell != ' ') {
        char s[2] = {cell, 0};
        c.drawTextCentered(s, cx + 1, ry + 3, 1, p.text, a);
      }
    }
  }
}

// Tableau de variations : colonnes régulières (bornes comprises), valeurs en
// haut (fin de montée / début de descente), en bas, ou au milieu (pas
// d'extremum) ; flèches entre deux valeurs ; double barre pour une valeur
// interdite (limite à gauche et à droite de part et d'autre).
void MathsApp::drawVarTable(Canvas& c, const Palette& p, const math::VariationTable& t, int y, uint8_t a) const {
  constexpr int kMaxCols = math::VariationTable::kMaxCols;
  int n = clamp(t.count, 2, kMaxCols);
  int labelW = clamp(max(Canvas::textWidth(t.label, 1), Canvas::textWidth("x", 1)) + 10, 34, 110);
  int x0 = kTextX - 2, w = kTextW + 4, fh = 46, h = kRowHeight + fh;
  float xa = (float)(x0 + labelW), xb = (float)(x0 + w);
  float p0 = xa + 14, pn = xb - 14;
  auto col = [&](int i) { return p0 + (pn - p0) * (float)i / (float)(n - 1); };
  uint8_t line = (uint8_t)(a * 0.45f);

  c.fillRoundRect((float)x0, (float)y, (float)w, (float)h, 6, p.surface, (uint8_t)(a * 0.4f));
  c.strokeRoundRect((float)x0, (float)y, (float)w, (float)h, 6, 1, p.textDim, line);
  c.fillRect((int)xa, y + 1, 1, h - 2, p.textDim, line);
  c.fillRect(x0 + 1, y + kRowHeight, w - 2, 1, p.textDim, line);

  c.drawText("x", x0 + 5, y + 3, 1, p.accent, a);
  for (int i = 0; i < n; i++) {
    int tw = Canvas::textWidth(t.x[i], 1);
    float cx = col(i);
    cx = clamp(cx, xa + 3 + (float)tw * 0.5f, xb - 3 - (float)tw * 0.5f);
    c.drawTextCentered(t.x[i], (int)(cx + 0.5f), y + 3, 1, p.text, a);
  }

  int fy = y + kRowHeight;
  c.drawText(t.label, x0 + 5, fy + fh / 2 - 4, 1, p.accent, a);
  // Niveaux : 0 haut, 1 milieu, 2 bas (texte et extrémité des flèches).
  const int textY[3] = {fy + 4, fy + fh / 2 - 4, fy + fh - 12};
  const float arrowY[3] = {(float)fy + 8, (float)fy + fh * 0.5f, (float)(fy + fh) - 8};
  auto level = [&](int i, bool right) {
    int before = i > 0 ? t.dir[i - 1] : 0, after = i < n - 1 ? t.dir[i] : 0;
    if (!t.forbidden[i] && before && before == after) return 1;
    int d = right ? after : before;
    if (right) {
      if (d) return d > 0 ? 2 : 0;
      return before > 0 ? 0 : (before < 0 ? 2 : 1);
    }
    if (d) return d > 0 ? 0 : 2;
    return after > 0 ? 2 : (after < 0 ? 0 : 1);
  };
  // Bord gauche / droit occupé par le texte de chaque colonne.
  float leftEdge[kMaxCols], rightEdge[kMaxCols];
  for (int i = 0; i < n; i++) {
    float cx = col(i);
    if (t.forbidden[i]) {
      c.fillRect((int)cx - 2, fy + 1, 1, fh - 2, p.text, (uint8_t)(a * 0.6f));
      c.fillRect((int)cx + 1, fy + 1, 1, fh - 2, p.text, (uint8_t)(a * 0.6f));
      int wl = Canvas::textWidth(t.y[i], 1), wr = Canvas::textWidth(t.y2[i], 1);
      c.drawText(t.y[i], (int)cx - 4 - wl, textY[level(i, false)], 1, p.text, a);
      c.drawText(t.y2[i], (int)cx + 5, textY[level(i, true)], 1, p.text, a);
      leftEdge[i] = cx - 6 - (float)wl;
      rightEdge[i] = cx + 7 + (float)wr;
      continue;
    }
    int tw = Canvas::textWidth(t.y[i], 1);
    float tx = clamp(cx, xa + 3 + (float)tw * 0.5f, xb - 3 - (float)tw * 0.5f);
    if (tw) c.drawTextCentered(t.y[i], (int)(tx + 0.5f), textY[level(i, false)], 1, p.text, a);
    leftEdge[i] = tw ? tx - (float)tw * 0.5f - 4 : cx;
    rightEdge[i] = tw ? tx + (float)tw * 0.5f + 4 : cx;
  }
  Color arrow = p.accent;
  for (int i = 0; i < n - 1; i++) {
    if (!t.dir[i]) continue;
    float ax = rightEdge[i] + 1, bx = leftEdge[i + 1] - 1;
    if (bx - ax < 6) continue;
    drawArrow(c, ax, arrowY[level(i, true)], bx, arrowY[level(i + 1, false)], arrow, a);
  }
}
}  // namespace lw
