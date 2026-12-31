#include "ui/math_editor.h"

#include "ui/backdrop.h"

namespace lw {

namespace {

struct KeyChar {
  Key key;
  char c;
};

// Touche alpha : disposition des lettres du clavier NumWorks.
constexpr KeyChar kLetters[] = {
    {Key::Exp, 'a'},          {Key::Ln, 'b'},          {Key::Log, 'c'},
    {Key::Imaginary, 'd'},    {Key::Comma, 'e'},       {Key::Power, 'f'},
    {Key::Sine, 'g'},         {Key::Cosine, 'h'},      {Key::Tangent, 'i'},
    {Key::Pi, 'j'},           {Key::Sqrt, 'k'},        {Key::Square, 'l'},
    {Key::Seven, 'm'},        {Key::Eight, 'n'},       {Key::Nine, 'o'},
    {Key::LeftParenthesis, 'p'}, {Key::RightParenthesis, 'q'}, {Key::Four, 'r'},
    {Key::Five, 's'},         {Key::Six, 't'},         {Key::Multiplication, 'u'},
    {Key::Division, 'v'},     {Key::One, 'w'},         {Key::Two, 'x'},
    {Key::Three, 'y'},        {Key::Plus, 'z'},
};

// Touches ordinaires (x² est traité à part : deux caractères).
constexpr KeyChar kChars[] = {
    {Key::Zero, '0'},  {Key::One, '1'},   {Key::Two, '2'},   {Key::Three, '3'},
    {Key::Four, '4'},  {Key::Five, '5'},  {Key::Six, '6'},   {Key::Seven, '7'},
    {Key::Eight, '8'}, {Key::Nine, '9'},  {Key::Dot, '.'},   {Key::Comma, '.'},
    {Key::Plus, '+'},  {Key::Minus, '-'}, {Key::Multiplication, '*'},
    {Key::Division, '/'}, {Key::LeftParenthesis, '('}, {Key::RightParenthesis, ')'},
    {Key::Power, '^'}, {Key::XNT, 'x'},
};

// Palette par défaut : relations.
constexpr char kLe[2] = {math::kLessEqual, 0};
constexpr char kGe[2] = {math::kGreaterEqual, 0};
constexpr MathEditor::PaletteEntry kRelations[5] = {
    {"=", "="}, {"<", "<"}, {">", ">"}, {kLe, "≤"}, {kGe, "≥"},
};

// Touches de fonctions (outils d'analyse).
constexpr char kSqrtParen[3] = {math::kSqrt, '(', 0};
struct KeyText {
  Key key;
  const char* text;
};
constexpr KeyText kFunctions[] = {
    {Key::Exp, "e^("}, {Key::Ln, "ln("}, {Key::Sqrt, kSqrtParen}, {Key::Sine, "sin("}, {Key::Cosine, "cos("},
    {Key::Tangent, "tan("}, {Key::Pi, "pi"},
};
// Effacées d'un coup (curseur juste après).
constexpr const char* kTokens[] = {"e^(", "ln(", "exp(", "sin(", "cos(", "tan(", "sqrt(", "pi", kSqrtParen};

const char* displayOf(char c) {
  switch (c) {
    case '*':
      return "×";
    case math::kLessEqual:
      return "≤";
    case math::kGreaterEqual:
      return "≥";
    case math::kSqrt:
      return "√";
    case math::kInfinity:
      return "∞";
    default:
      return nullptr;
  }
}

}  // namespace

void mathDisplayText(const char* in, char* out, int outSize) {
  int n = 0;
  for (; *in && n < outSize - 4; in++) {
    const char* s = displayOf(*in);
    if (s) {
      while (*s) out[n++] = *s++;
    } else {
      out[n++] = *in;
    }
  }
  out[n] = 0;
}

char MathEditor::alphaLetter(const Input& in) {
  for (const KeyChar& k : kLetters) {
    if (in.pressed(k.key)) return k.c;
  }
  return 0;
}

void MathEditor::setText(const char* text) {
  m_length = 0;
  while (text && text[m_length] && m_length < math::kInputCapacity) {
    m_text[m_length] = text[m_length];
    m_length++;
  }
  m_text[m_length] = 0;
  m_cursor = m_length;
  reset();
}

void MathEditor::normalizeParentheses() {
  int depth = 0;
  for (int i = 0; i < m_length; i++) {
    if (m_text[i] == '(') {
      depth++;
    } else if (m_text[i] == ')') {
      if (depth > 0) {
        depth--;
        continue;
      }
      // Retire seulement un suffixe composé de fermantes en trop. Une
      // fermante suivie d'autre chose reste une erreur de syntaxe.
      int end = i;
      while (end < m_length && m_text[end] == ')') end++;
      if (end != m_length) return;
      m_length = i;
      m_text[m_length] = 0;
      m_cursor = min(m_cursor, m_length);
      reset();
      return;
    }
  }
  if (depth == 0 || m_length + depth > math::kInputCapacity) return;
  for (int i = 0; i < depth; i++) m_text[m_length++] = ')';
  m_text[m_length] = 0;
  m_cursor = m_length;
  reset();
}

void MathEditor::reset() {
  m_blink = 0;
  m_paletteOpen = false;
  m_palette.snap(0);
  m_shake.snap(0);
  m_caret.snap((float)(m_cursor * kAdvance));
  follow(true);
}

void MathEditor::follow(bool instant) {
  float view = (float)(m_viewWidth - 16);
  float caret = (float)(m_cursor * kAdvance);
  float t = m_scroll.target;
  // Garde un caractère de marge de chaque côté du curseur.
  if (caret - t < kAdvance) t = caret - kAdvance * 2;
  if (caret - t > view - kAdvance) t = caret - view + kAdvance * 2;
  t = clamp(t, 0.0f, max(0.0f, (float)(m_length * kAdvance) + 4.0f - view));
  if (instant) {
    m_scroll.snap(t);
  } else {
    m_scroll.target = t;
  }
}

bool MathEditor::insert(const char* s) {
  int n = 0;
  while (s[n]) n++;
  if (m_length + n > math::kInputCapacity) {
    m_shake.velocity += 260.0f;  // plein : petite secousse
    return false;
  }
  for (int i = m_length; i >= m_cursor; i--) m_text[i + n] = m_text[i];
  for (int i = 0; i < n; i++) m_text[m_cursor + i] = s[i];
  m_length += n;
  m_cursor += n;
  return true;
}

bool MathEditor::insertText(const char* s) {
  bool ok = insert(s);
  m_blink = 0;
  follow(false);
  return ok;
}

void MathEditor::openPalette() {
  if (!m_paletteEnabled) return;
  m_paletteOpen = true;
  m_paletteCursor.snap((float)m_paletteChoice);
  m_blink = 0;
}

void MathEditor::setPalette(const PaletteEntry* entries, int count) {
  m_paletteEnabled = true;
  m_entries = entries;
  m_paletteCount = entries ? (count < kMaxPalette ? count : kMaxPalette) : 0;
  int n = m_entries ? m_paletteCount : 5;
  if (m_paletteChoice >= n) m_paletteChoice = 0;
}

void MathEditor::setPaletteEnabled(bool on) {
  m_paletteEnabled = on;
  if (!on) m_paletteOpen = false;
}

void MathEditor::erase() {
  if (m_cursor == 0) {
    m_shake.velocity -= 200.0f;
    return;
  }
  int n = 1;
  if (m_functions) {
    for (const char* tok : kTokens) {
      int l = 0;
      while (tok[l]) l++;
      if (l > m_cursor) continue;
      bool match = true;
      for (int i = 0; i < l && match; i++) match = m_text[m_cursor - l + i] == tok[i];
      if (match && l > n) n = l;
    }
  }
  for (int i = m_cursor - n; i <= m_length - n; i++) m_text[i] = m_text[i + n];
  m_length -= n;
  m_cursor -= n;
}

// Une touche de caractère : renvoie true si quelque chose a été saisi.
bool MathEditor::handleChar(const Input& in) {
  if (m_alpha != AlphaMode::Off) {
    for (const KeyChar& k : kLetters) {
      if (!in.pressed(k.key)) continue;
      char s[2] = {k.c, 0};
      insert(s);
      if (m_alpha == AlphaMode::Once) m_alpha = AlphaMode::Off;
      return true;
    }
  }
  if (m_functions) {
    for (const KeyText& k : kFunctions) {
      if (!in.pressed(k.key)) continue;
      insert(k.text);
      if (m_alpha == AlphaMode::Once) m_alpha = AlphaMode::Off;
      return true;
    }
  }
  // Virgule : séparateur choisi par l'outil (« . » décimal par défaut) ; i.
  if (in.pressed(Key::Comma) && m_comma) {
    char s[2] = {m_comma, 0};
    insert(s);
    if (m_alpha == AlphaMode::Once) m_alpha = AlphaMode::Off;
    return true;
  }
  if (in.pressed(Key::Imaginary)) {
    insert("i");
    if (m_alpha == AlphaMode::Once) m_alpha = AlphaMode::Off;
    return true;
  }
  if (in.pressed(Key::Square)) {
    insert("^2");
    if (m_alpha == AlphaMode::Once) m_alpha = AlphaMode::Off;
    return true;
  }
  for (const KeyChar& k : kChars) {
    if (!in.pressed(k.key)) continue;
    char s[2] = {k.c, 0};
    insert(s);
    if (m_alpha == AlphaMode::Once) m_alpha = AlphaMode::Off;
    return true;
  }
  return false;
}

MathEditor::Result MathEditor::update(const Input& in, uint32_t dtMs) {
  Result r;
  uint32_t phase = m_blink / kBlinkMs;
  m_blink += dtMs;
  if (m_blink / kBlinkMs != phase) r.redraw = true;

  if (in.pressed(Key::Backspace) && in.down(Key::Shift)) {
    if (m_length > 0) setText("");
    m_paletteOpen = false;
    m_blink = 0;
    r.redraw = true;
  } else if (m_paletteOpen) {
    if (in.pressed(Key::Back) || in.pressed(Key::Toolbox)) {
      m_paletteOpen = false;
      r.consumedBack = in.pressed(Key::Back);
    } else if (in.confirm()) {
      const PaletteEntry* entries = m_entries ? m_entries : kRelations;
      insert(entries[m_paletteChoice].insert);
      m_paletteOpen = false;
    } else {
      int count = m_entries ? m_paletteCount : 5;
      if (in.pressed(Key::Left)) m_paletteChoice = (m_paletteChoice + count - 1) % count;
      if (in.pressed(Key::Right)) m_paletteChoice = (m_paletteChoice + 1) % count;
    }
    if (in.any()) {
      r.redraw = true;
      m_blink = 0;
    }
  } else if (in.any()) {
    bool key = true;
    if (in.pressed(Key::Alpha)) {
      m_alpha = m_alpha == AlphaMode::Off    ? AlphaMode::Once
                : m_alpha == AlphaMode::Once ? AlphaMode::Locked
                                             : AlphaMode::Off;
    } else if (in.pressed(Key::Toolbox) && m_paletteEnabled) {
      m_paletteOpen = true;
      m_paletteCursor.snap((float)m_paletteChoice);
    } else if (in.pressed(Key::Left)) {
      if (m_cursor > 0) m_cursor--;
      else m_shake.velocity -= 200.0f;
    } else if (in.pressed(Key::Right)) {
      if (m_cursor < m_length) m_cursor++;
      else m_shake.velocity += 200.0f;
    } else if (in.pressed(Key::Backspace)) {
      erase();
    } else if (in.confirm()) {
      normalizeParentheses();
      r.submit = true;
    } else if (!handleChar(in)) {
      key = false;
    }
    if (key) {
      r.redraw = true;
      m_blink = 0;  // curseur visible pendant la frappe
    }
  }

  follow(false);
  m_caret.target = (float)(m_cursor * kAdvance);
  m_palette.target = m_paletteOpen ? 1.0f : 0.0f;
  m_paletteCursor.target = (float)m_paletteChoice;
  float dt = (float)dtMs * 0.001f;
  m_shake.target = 0;
  m_shake.stiffness = 900.0f;
  m_shake.damping = 22.0f;
  if (m_scroll.step(dt)) r.redraw = true;
  if (m_caret.step(dt)) r.redraw = true;
  if (m_shake.step(dt)) r.redraw = true;
  if (m_palette.step(dt)) r.redraw = true;
  if (m_paletteCursor.step(dt)) r.redraw = true;
  return r;
}

void MathEditor::draw(Canvas& c, const Palette& p, float x, float y, float w, float h, bool focused, float opacity,
                      const char* placeholder) const {
  if (opacity <= 0) return;
  if (!c.intersects((int)x - 2, (int)y - 2, (int)w + 4, (int)h + 4)) return;
  uint8_t a = alpha(opacity);
  c.fillRoundRect(x, y, w, h, 9, p.surface, alpha(opacity * (focused ? 0.7f : 0.45f)));
  c.strokeRoundRect(x, y, w, h, 9, focused ? 1.5f : 1.0f, focused ? p.accent : p.textDim,
                    alpha(opacity * (focused ? 0.9f : 0.35f)));

  Rect saved = c.clip();
  c.setClip(Rect{(int)x + 4, (int)y + 2, (int)w - 8, (int)h - 4}.intersected(saved));
  float shake = m_shake.value;
  float tx = x + 8 - m_scroll.value + shake;
  int ty = (int)(y + (h - 8 * kScale) * 0.5f + 0.5f);
  if (m_length == 0 && placeholder) {
    c.drawText(placeholder, (int)(x + 10 + shake), (int)(y + (h - 8) * 0.5f + 0.5f), 1, p.textDim,
               alpha(opacity * 0.8f));
  } else {
    char display[math::kInputCapacity * 3 + 1];
    mathDisplayText(m_text, display, (int)sizeof(display));
    FontStyle font = c.font();
    if (font == FontStyle::Segments) c.setFont(FontStyle::Smooth);  // pas d'afficheur 7 segments ici
    c.drawText(display, (int)(tx + 0.5f), ty, kScale, p.text, a);
    c.setFont(font);
  }
  if (focused && (m_blink / kBlinkMs) % 2 == 0) {
    float cx = tx + m_caret.value - 2.0f;
    c.fillRoundRect(cx - 0.5f, (float)ty - 3, 2.0f, 8 * kScale + 5, 1.0f, p.accent, a);
  }
  c.setClip(saved);

  // Défilement : petites flèches si du texte est caché.
  float view = w - 16;
  if (m_scroll.value > 1.0f) c.drawText("‹", (int)x + 1, ty + 4, 1, p.accent, a);
  if ((float)(m_length * kAdvance) - m_scroll.value > view + 2.0f) {
    c.drawText("›", (int)(x + w) - 6, ty + 4, 1, p.accent, a);
  }
}

void MathEditor::drawPalette(Canvas& c, const Palette& p, float cx, float y, float opacity) const {
  float e = m_palette.value;
  if (!m_paletteEnabled || e <= 0.01f) return;
  float o = saturate(e) * opacity;
  const PaletteEntry* entries = m_entries ? m_entries : kRelations;
  int count = m_entries ? m_paletteCount : 5;
  // Cases plus larges si un libellé dépasse deux caractères.
  int widest = 0;
  for (int i = 0; i < count; i++) widest = max(widest, Canvas::textWidth(entries[i].label, 1));
  const float kCell = widest > 12 ? 36.0f : 34.0f, kPad = 6;
  float w = kCell * (float)count + kPad * 2, h = kCell + kPad * 2 + 14;
  float x = cx - w * 0.5f, py = y + (1.0f - e) * 14.0f;
  drawGlass(c, p, x, py, w, h, -1, o);
  c.fillRoundRect(x, py, w, h, p.radius, p.surface, alpha(o * 0.92f));
  c.strokeRoundRect(x, py, w, h, p.radius, 1, p.accent, alpha(o * 0.6f));
  c.drawTextCentered("Boîte à outils", (int)cx, (int)py + 6, 1, p.textDim, alpha(o));
  float top = py + kPad + 14;
  float hx = x + kPad + m_paletteCursor.value * kCell;
  c.fillRoundRect(hx + 2, top + 2, kCell - 4, kCell - 4, 8, p.accent, alpha(o * 0.85f));
  for (int i = 0; i < count; i++) {
    float sx = x + kPad + (float)i * kCell + kCell * 0.5f;
    const char* label = entries[i].label;
    int scale = Canvas::textWidth(label, 2) <= (int)kCell - 6 ? 2 : 1;
    c.drawTextCentered(label, (int)sx, (int)(top + kCell * 0.5f - 4 * scale), scale,
                       i == m_paletteChoice ? 0xFFFF : p.text, alpha(o));
  }
}

}  // namespace lw
