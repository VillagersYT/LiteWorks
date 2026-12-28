#include "script/display_list.h"

#include "core/theme.h"
#include "ui/backdrop.h"

namespace lw::script {

static uint32_t fnv(uint32_t h, const void* data, int size) {
  const uint8_t* p = (const uint8_t*)data;
  for (int i = 0; i < size; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

void DisplayList::reset() {
  m_count = 0;
  m_textUsed = 0;
  m_hash = 2166136261u;
  m_lastHash = 0;
  m_frameStarted = false;
  m_shown = false;
}

void DisplayList::start() {
  if (m_frameStarted) return;
  m_frameStarted = true;
  m_count = 0;
  m_textUsed = 0;
  m_hash = 2166136261u;
}

bool DisplayList::endFrame() {
  if (!m_frameStarted) return false;  // rien dessiné : l'image ne change pas
  m_frameStarted = false;
  uint32_t h = fnv(m_hash, &m_count, sizeof(m_count));
  if (m_shown && h == m_lastHash) return false;
  m_lastHash = h;
  m_shown = true;
  return true;
}

int16_t DisplayList::quarter(float v) {
  // NaN : le test échoue, on renvoie 0.
  if (!(v > -8000.0f)) return v < 0 ? -32000 : 0;
  if (v > 8000.0f) return 32000;
  float q = v * 4.0f;
  return (int16_t)(q < 0 ? q - 0.5f : q + 0.5f);
}

bool DisplayList::add(Kind kind, uint16_t color, const float* values, int count, uint8_t size) {
  start();
  if (m_count >= kMaxCommands) return false;
  Command& cmd = m_commands[m_count++];
  cmd.kind = kind;
  cmd.size = size;
  cmd.color = color;
  for (int i = 0; i < 5; i++) cmd.v[i] = i < count ? quarter(values[i]) : 0;
  m_hash = fnv(m_hash, &cmd, sizeof(cmd));
  return true;
}

bool DisplayList::addText(Kind kind, const char* text, int length, float x, float y, int size, uint16_t color) {
  start();
  if (m_count >= kMaxCommands || m_textUsed + length + 1 > kTextBytes) return false;
  float values[3] = {x, y, (float)m_textUsed / 4.0f};  // v[2] : position du texte
  for (int i = 0; i < length; i++) m_text[m_textUsed + i] = text[i] ? text[i] : ' ';
  m_text[m_textUsed + length] = 0;
  m_hash = fnv(m_hash, text, length);
  m_textUsed += length + 1;
  return add(kind, color, values, 3, (uint8_t)size);
}

void DisplayList::replay(Canvas& c, const Palette& p) const {
  for (int i = 0; i < m_count; i++) {
    const Command& cmd = m_commands[i];
    const int16_t* v = cmd.v;
    float f[5];
    for (int k = 0; k < 5; k++) f[k] = (float)v[k] * 0.25f;
    switch (cmd.kind) {
      case Clear:
        c.fillRect(0, 0, kScreenWidth, kScreenHeight, cmd.color);
        break;
      case Rect:
        if (((v[0] | v[1] | v[2] | v[3]) & 3) == 0) {
          c.fillRect(v[0] / 4, v[1] / 4, v[2] / 4, v[3] / 4, cmd.color);
        } else {
          c.fillRoundRect(f[0], f[1], f[2], f[3], 0, cmd.color);
        }
        break;
      case RoundRect:
        c.fillRoundRect(f[0], f[1], f[2], f[3], f[4], cmd.color);
        break;
      case Circle:
        c.fillCircle(f[0], f[1], f[2], cmd.color);
        break;
      case Ring:
        c.strokeCircle(f[0], f[1], f[2], f[3], cmd.color);
        break;
      case Line:
        c.fillCapsule(f[0], f[1], f[2], f[3], f[4] * 0.5f, cmd.color);
        break;
      case Text:
      case TextCenter: {
        const char* s = text(cmd);
        int x = (int)(v[0] / 4), y = (int)(v[1] / 4);
        if (cmd.kind == TextCenter) c.drawTextCentered(s, x, y, cmd.size, cmd.color);
        else c.drawText(s, x, y, cmd.size, cmd.color);
        break;
      }
      case Background:
        drawBackdrop(c, p);
        break;
      case Glass:
        drawGlass(c, p, f[0], f[1], f[2], f[3], v[4] < 0 ? -1.0f : f[4]);
        break;
    }
  }
}

}  // namespace lw::script
