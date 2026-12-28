#include "core/package.h"

namespace lw {

static uint16_t u16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t u32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

static bool tagIs(const uint8_t* p, const char* tag) {
  return p[0] == tag[0] && p[1] == tag[1] && p[2] == tag[2] && p[3] == tag[3];
}

static void copyText(char* out, int capacity, const uint8_t* src, int length) {
  int n = 0;
  while (n < length && n < capacity - 1 && src[n]) {
    out[n] = (char)src[n];
    n++;
  }
  // Ne coupe pas un caractère UTF-8 en deux.
  while (n > 0 && ((uint8_t)out[n - 1] & 0xC0) == 0x80 && n == length) n--;
  out[n] = 0;
}

void Package::load(const uint8_t* data, size_t size) {
  *this = Package();
  if (!data || size < 12) return;
  if (tagIs(data, "LWT1")) {  // ancien themes.bin
    m_themes = data;
    m_themesSize = size;
    return;
  }
  if (!tagIs(data, "LWPK") || u16(data + 4) != 1) return;
  int sections = u16(data + 6);
  size_t total = u32(data + 8);
  if (total > size) total = size;
  if (12 + (size_t)sections * 12 > total) return;
  for (int i = 0; i < sections; i++) {
    const uint8_t* entry = data + 12 + i * 12;
    uint32_t offset = u32(entry + 4), length = u32(entry + 8);
    if (offset > total || length > total - offset || (offset & 3)) continue;  // section abîmée : ignorée
    const uint8_t* p = data + offset;
    if (tagIs(entry, "THEM")) {
      m_themes = p;
      m_themesSize = length;
    } else if (tagIs(entry, "CONF")) {
      readConf(p, length);
    } else if (tagIs(entry, "FICH")) {
      m_decks = p;
      m_decksSize = length;
    } else if (tagIs(entry, "PLUG")) {
      readPlugins(p, length);
    }
  }
}

void Package::readConf(const uint8_t* p, size_t size) {
  size_t i = 0;
  bool sawCount = false;
  while (i + 2 <= size) {
    int key = p[i], length = p[i + 1];
    const uint8_t* value = p + i + 2;
    if (i + 2 + length > size) break;
    if (key == 1 && length == 4) m_installed = u32(value) & kAllBuiltins;
    if (key == 2 && length == 4) {
      m_defaults = u32(value);
      m_hasDefaults = true;
    }
    if (key == 3) copyText(m_label, sizeof(m_label), value, length);
    if (key == 4 && length == 4) m_confBuiltins = (int)u32(value);
    if ((key == 1 || key == 2) && length == 4 && !sawCount) m_confBuiltins = 6;
    if (key == 4) sawCount = true;
    i += 2 + length;
  }
  // Extensions plus récentes que le fichier : installées et activées.
  if (m_confBuiltins < kBuiltinCount) {
    uint32_t added = kAllBuiltins & ~((1u << m_confBuiltins) - 1);
    m_installed |= added;
    m_defaults |= added;
  }
}

void Package::readPlugins(const uint8_t* p, size_t size) {
  static constexpr size_t kEntrySize = 224;
  if (size < 4) return;
  int count = u16(p);
  if (count > kMaxPlugins) count = kMaxPlugins;
  if (4 + (size_t)count * kEntrySize > size) return;
  for (int i = 0; i < count; i++) {
    const uint8_t* e = p + 4 + i * kEntrySize;
    uint32_t offset = u32(e + 84), length = u32(e + 88);
    if (offset > size || length > size - offset || length < 4) continue;
    Plugin& out = m_plugins[m_pluginCount];
    copyText(out.id, sizeof(out.id), e, 16);
    copyText(out.name, sizeof(out.name), e + 16, 24);
    copyText(out.description, sizeof(out.description), e + 40, 40);
    if (!out.id[0] || !out.name[0]) continue;
    out.tint = u32(e + 80) & 0xFFFFFF;
    out.code = p + offset;
    out.codeSize = length;
    out.icon = e + 96;
    m_pluginCount++;
  }
}

}  // namespace lw
