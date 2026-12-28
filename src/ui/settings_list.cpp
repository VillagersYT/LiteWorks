#include "ui/settings_list.h"

#include "ui/backdrop.h"

namespace lw {

SettingItem SettingItem::header(const char* label) {
  SettingItem it;
  it.kind = Kind::Header;
  it.label = label;
  return it;
}

SettingItem SettingItem::choice(const char* label, int* value, const char* const* options, int count) {
  SettingItem it;
  it.kind = Kind::Choice;
  it.label = label;
  it.value = value;
  it.options = options;
  it.optionCount = count;
  return it;
}

SettingItem SettingItem::toggle(const char* label, int* value) {
  SettingItem it;
  it.kind = Kind::Toggle;
  it.label = label;
  it.value = value;
  return it;
}

SettingItem SettingItem::slider(const char* label, int* value, int min, int max, int step, const char* suffix) {
  SettingItem it;
  it.kind = Kind::Slider;
  it.label = label;
  it.value = value;
  it.min = min;
  it.max = max;
  it.step = step;
  it.suffix = suffix;
  return it;
}

SettingItem SettingItem::colorPicker(const char* label, Rgb* color) {
  SettingItem it;
  it.kind = Kind::Color;
  it.label = label;
  it.color = color;
  return it;
}

SettingItem SettingItem::button(const char* label, int action) {
  SettingItem it;
  it.kind = Kind::Action;
  it.label = label;
  it.action = action;
  return it;
}

// ---------------------------------------------------------------------------

static constexpr int kListX = 10, kListW = 300, kPadding = 4;
static constexpr float kPanelHeight = 100.0f;

bool SettingsList::selectable(int index) const {
  return index >= 0 && index < m_count && m_items[index].kind != SettingItem::Kind::Header;
}

void SettingsList::setItems(const SettingItem* items, int count, bool keepCursor) {
  m_items = items;
  m_count = count;
  m_colorOpen = false;
  m_panel.snap(0);
  if (!keepCursor) m_knobIndex = -1;
  if (!keepCursor || !selectable(m_cursor)) {
    m_cursor = 0;
    while (m_cursor < m_count && !selectable(m_cursor)) m_cursor++;
  }
  m_highlight.snap((float)m_cursor);
  scrollToCursor(true);
}

void SettingsList::scrollToCursor(bool instant) {
  float view = (float)(m_bottom - m_top - 2 * kPadding);
  float y = (float)(m_cursor * kRowHeight);
  float t = m_scroll.target;
  // Garde une ligne de marge au-dessus (pour voir l'en-tête) et en dessous.
  if (y - t < kRowHeight) t = y - kRowHeight;
  if (y + 2 * kRowHeight - t > view) t = y + 2 * kRowHeight - view;
  t = clamp(t, 0.0f, max(0.0f, (float)(m_count * kRowHeight) - view));
  if (instant) {
    m_scroll.snap(t);
  } else {
    m_scroll.target = t;
  }
}

void SettingsList::moveCursor(int direction) {
  int i = m_cursor + direction;
  while (i >= 0 && i < m_count && !selectable(i)) i += direction;
  if (selectable(i)) {
    m_cursor = i;
  } else {
    m_highlight.velocity += 3.0f * (float)direction;  // rebond en bout de liste
  }
}

bool SettingsList::adjust(int direction) {
  const SettingItem& it = m_items[m_cursor];
  switch (it.kind) {
    case SettingItem::Kind::Choice:
      *it.value = (*it.value + direction + it.optionCount) % it.optionCount;
      return true;
    case SettingItem::Kind::Toggle:
      *it.value = !*it.value;
      // Animation : le bouton part de l'ancienne position.
      m_knobIndex = m_cursor;
      m_knob.stiffness = 420.0f;
      m_knob.damping = 26.0f;
      m_knob.snap(*it.value ? 0.0f : 1.0f);
      m_knob.target = *it.value ? 1.0f : 0.0f;
      return true;
    case SettingItem::Kind::Slider: {
      int v = clamp(*it.value + direction * it.step, it.min, it.max);
      if (v == *it.value) return false;
      *it.value = v;
      return true;
    }
    default:
      return false;
  }
}

SettingsList::Result SettingsList::update(const Input& in, uint32_t dtMs) {
  Result r;
  if (m_count == 0) return r;
  const SettingItem& item = m_items[m_cursor];

  if (m_colorOpen) {
    if (in.pressed(Key::Back) || in.confirm()) {
      m_colorOpen = false;
      r.consumedBack = in.pressed(Key::Back);
      r.redraw = true;
    } else {
      if (in.pressed(Key::Up)) m_channel = (m_channel + 2) % 3;
      if (in.pressed(Key::Down)) m_channel = (m_channel + 1) % 3;
      int dir = (in.pressed(Key::Right) ? 1 : 0) - (in.pressed(Key::Left) ? 1 : 0);
      if (dir != 0) {
        if (m_channel == 0) {
          m_hsv.h += 5.0f * (float)dir;
          if (m_hsv.h < 0) m_hsv.h += 360.0f;
          if (m_hsv.h >= 360.0f) m_hsv.h -= 360.0f;
        } else if (m_channel == 1) {
          m_hsv.s = saturate(m_hsv.s + 0.04f * (float)dir);
        } else {
          m_hsv.v = saturate(m_hsv.v + 0.04f * (float)dir);
        }
        *item.color = hsvToRgb(m_hsv);
        r.changed = true;
      }
      if (in.any()) r.redraw = true;
    }
  } else {
    if (in.pressed(Key::Up)) moveCursor(-1);
    if (in.pressed(Key::Down)) moveCursor(1);
    if (in.pressed(Key::Left) && adjust(-1)) r.changed = true;
    if (in.pressed(Key::Right) && adjust(1)) r.changed = true;
    if (in.confirm()) {
      const SettingItem& current = m_items[m_cursor];
      switch (current.kind) {
        case SettingItem::Kind::Toggle:
        case SettingItem::Kind::Choice:
          r.changed = adjust(1) || r.changed;
          break;
        case SettingItem::Kind::Color:
          m_colorOpen = true;
          m_channel = 0;
          m_hsv = rgbToHsv(*current.color);
          break;
        case SettingItem::Kind::Action:
          r.action = current.action;
          break;
        default:
          break;
      }
    }
    if (in.any()) r.redraw = true;
  }

  scrollToCursor(false);
  m_highlight.target = (float)m_cursor;
  m_panel.target = m_colorOpen ? 1.0f : 0.0f;
  float dt = (float)dtMs * 0.001f;
  if (m_scroll.step(dt)) r.redraw = true;
  if (m_highlight.step(dt)) r.redraw = true;
  if (m_panel.step(dt)) r.redraw = true;
  if (m_knob.step(dt)) r.redraw = true;
  return r;
}

// ---------------------------------------------------------------------------

static void formatInt(char* out, int value, const char* suffix) {
  char digits[12];
  int n = 0, d = 0;
  bool negative = value < 0;
  unsigned v = (unsigned)(negative ? -value : value);
  do {
    digits[d++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0);
  if (negative) out[n++] = '-';
  while (d > 0) out[n++] = digits[--d];
  if (suffix) {
    for (int i = 0; suffix[i] && n < 22; i++) out[n++] = suffix[i];
  }
  out[n] = 0;
}

void SettingsList::drawRow(Canvas& c, const Palette& p, int index, float y, uint8_t a) const {
  const SettingItem& it = m_items[index];
  int iy = (int)(y + 0.5f);
  if (!c.intersects(kListX, iy, kListW, kRowHeight)) return;
  bool selected = index == m_cursor;
  const int right = kListX + kListW - 14;

  if (it.kind == SettingItem::Kind::Header) {
    c.drawText(it.label, 24, iy + 11, 1, p.accent, a);
    int w = Canvas::textWidth(it.label, 1);
    c.fillRect(24 + w + 8, iy + 14, right - (24 + w + 8), 1, p.textDim, (uint8_t)(a * 0.35f));
    return;
  }

  c.drawText(it.label, 24, iy + 8, 1, it.kind == SettingItem::Kind::Action ? p.accent : p.text, a);
  switch (it.kind) {
    case SettingItem::Kind::Choice: {
      const char* text = it.options[clamp(*it.value, 0, it.optionCount - 1)];
      if (selected) {
        c.drawTextRight(">", right, iy + 8, 1, p.accent, a);
        int w = Canvas::textWidth(text, 1);
        c.drawText(text, right - 10 - w, iy + 8, 1, p.text, a);
        c.drawText("<", right - 20 - w, iy + 8, 1, p.accent, a);
      } else {
        c.drawTextRight(text, right, iy + 8, 1, p.textDim, a);
      }
      break;
    }
    case SettingItem::Kind::Toggle: {
      bool on = *it.value != 0;
      // t : 0 éteint, 1 allumé ; animé pour l'interrupteur qu'on vient de basculer.
      float t = index == m_knobIndex && !m_knob.settled() ? m_knob.value : (on ? 1.0f : 0.0f);
      float k = saturate(t);
      float x = (float)right - 26, ty = y + 5;
      c.fillRoundRect(x, ty, 26, 14, 7, p.textDim, (uint8_t)(a * 0.35f * (1.0f - k)));
      c.fillRoundRect(x, ty, 26, 14, 7, p.accent, (uint8_t)(a * k));
      // Le bouton s'étire un peu pendant qu'il glisse.
      float stretch = min(absf(m_knob.velocity) * 0.6f, 4.0f) * (index == m_knobIndex ? 1.0f : 0.0f);
      float kx = x + 7 + 12 * t;
      c.fillCapsule(kx - stretch * 0.5f, ty + 7, kx + stretch * 0.5f, ty + 7, 5, 0xFFFF, a);
      break;
    }
    case SettingItem::Kind::Slider: {
      char text[24];
      formatInt(text, *it.value, it.suffix);
      c.drawTextRight(text, right, iy + 8, 1, selected ? p.text : p.textDim, a);
      float bx = 160, bw = 80, by = y + 11;
      float t = it.max > it.min ? (float)(*it.value - it.min) / (float)(it.max - it.min) : 0.0f;
      c.fillRoundRect(bx, by, bw, 3, 1.5f, p.textDim, (uint8_t)(a * 0.35f));
      c.fillRoundRect(bx, by, bw * t, 3, 1.5f, p.accent, a);
      c.fillCircle(bx + bw * t, by + 1.5f, selected ? 5.0f : 4.0f, selected ? p.accent : p.text, a);
      break;
    }
    case SettingItem::Kind::Color:
      c.fillRoundRect((float)right - 34, y + 5, 34, 14, 5, toColor(*it.color), a);
      c.strokeRoundRect((float)right - 34, y + 5, 34, 14, 5, 1, p.text, (uint8_t)(a * 0.5f));
      break;
    case SettingItem::Kind::Action:
      c.drawTextRight(">", right, iy + 8, 1, p.accent, a);
      break;
    default:
      break;
  }
}

struct ChannelBar {
  Hsv base;
  int channel;
  float x, w;
};

static void channelRow(const void* ctx, int, int x0, int x1, Color* out) {
  const ChannelBar* b = (const ChannelBar*)ctx;
  for (int x = x0; x < x1; x++) {
    float t = saturate(((float)x + 0.5f - b->x) / b->w);
    Hsv c = b->base;
    if (b->channel == 0) c = Hsv{t * 360.0f, 1.0f, 1.0f};
    else if (b->channel == 1) c.s = t;
    else c.v = t;
    out[x - x0] = toColor(hsvToRgb(c));
  }
}

void SettingsList::drawColorPanel(Canvas& c, const Palette& p, float opacity) const {
  float e = m_panel.value;
  if (e <= 0.01f || m_count == 0) return;
  const SettingItem& item = m_items[m_cursor];
  if (item.kind != SettingItem::Kind::Color) return;
  float py = (float)m_bottom - kPanelHeight + (1.0f - e) * 40.0f;
  float o = saturate(e) * opacity;
  uint8_t a = alpha(o);
  drawGlass(c, p, 14, py, 292, kPanelHeight - 6, -1, o);
  c.fillRoundRect(14, py, 292, kPanelHeight - 6, p.radius, p.surface, alpha(o * 0.55f));
  c.drawText(item.label, 26, (int)py + 10, 1, p.text, a);
  c.drawTextRight("OK : valider", 294, (int)py + 10, 1, p.textDim, a);
  c.fillRoundRect(26, py + 28, 44, 52, 8, toColor(*item.color), a);
  c.strokeRoundRect(26, py + 28, 44, 52, 8, 1, p.text, alpha(o * 0.5f));

  static const char* const kNames[3] = {"Teinte", "Satur.", "Lumin."};
  const float values[3] = {m_hsv.h / 360.0f, m_hsv.s, m_hsv.v};
  for (int ch = 0; ch < 3; ch++) {
    float by = py + 32 + ch * 20;
    bool selected = ch == m_channel;
    c.drawText(kNames[ch], 84, (int)by - 2, 1, selected ? p.accent : p.textDim, a);
    ChannelBar bar{m_hsv, ch, 136, 156};
    c.fillRoundRectSource(bar.x, by, bar.w, 8, 4, channelRow, &bar, a);
    float kx = bar.x + bar.w * values[ch];
    c.fillCircle(kx, by + 4, selected ? 6.0f : 5.0f, 0xFFFF, a);
    c.strokeCircle(kx, by + 4, selected ? 6.0f : 5.0f, 1.5f, selected ? p.accent : 0x0000, a);
  }
}

void SettingsList::draw(Canvas& c, const Palette& p, float opacity) const {
  if (opacity <= 0) return;
  uint8_t a = alpha(opacity);
  int height = m_bottom - m_top;
  drawGlass(c, p, kListX, (float)m_top, kListW, (float)height, -1, opacity);

  Rect saved = c.clip();
  c.setClip(Rect{kListX, m_top + 2, kListW, height - 4}.intersected(saved));
  float base = (float)(m_top + kPadding) - m_scroll.value;
  float hy = base + m_highlight.value * kRowHeight;
  c.fillRoundRect(16, hy + 1, kListW - 12, kRowHeight - 2, 8, p.accent, alpha(opacity * 0.22f));
  c.strokeRoundRect(16, hy + 1, kListW - 12, kRowHeight - 2, 8, 1, p.accent, alpha(opacity * 0.7f));
  int first = max(0, (int)(m_scroll.value / kRowHeight) - 1);
  int last = min(m_count, first + height / kRowHeight + 3);
  for (int i = first; i < last; i++) drawRow(c, p, i, base + (float)(i * kRowHeight), a);
  c.setClip(saved);

  // Ascenseur.
  float content = (float)(m_count * kRowHeight), view = (float)(height - 2 * kPadding);
  if (content > view) {
    float barH = max(view * view / content, 16.0f);
    float barY = (float)m_top + kPadding + (view - barH) * saturate(m_scroll.value / (content - view));
    c.fillRoundRect(kListX + kListW - 6, barY, 3, barH, 1.5f, p.textDim, alpha(opacity * 0.6f));
  }

  drawColorPanel(c, p, opacity);
}

}  // namespace lw
