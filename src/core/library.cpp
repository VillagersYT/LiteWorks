#include "core/library.h"

#include "core/theme.h"

namespace lw {

static uint32_t readU32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static Rgb readRgb(const uint8_t* p) { return ((Rgb)p[0] << 16) | (p[1] << 8) | p[2]; }

void Library::load(const uint8_t* data, size_t size) {
  m_data = nullptr;
  m_themeCount = m_wallpaperCount = m_entryCount = 0;
  if (!data || size < kHeaderSize || data[0] != 'L' || data[1] != 'W' || data[2] != 'T') return;
  int version = data[3] - '0';
  if (version != 1 && version != 2) return;
  int entrySize = version == 2 ? 32 : 24;
  int themes = data[4] | (data[5] << 8);
  int entries = data[6] | (data[7] << 8);
  themes = min(themes, 64);
  size_t tables = kHeaderSize + themes * kThemeSize + entries * entrySize;
  if (tables > size) return;
  m_data = data;
  m_themeCount = themes;
  m_entrySize = entrySize;
  // N'accepte que les images entièrement présentes, dans un format connu.
  // Les images utilisateur viennent d'abord ; les précalculées (nom
  // commençant par \x01) ensuite.
  for (int i = 0; i < min(entries, kMaxEntries); i++) {
    const uint8_t* e = data + kHeaderSize + themes * kThemeSize + i * entrySize;
    uint32_t offset = readU32(e + 20);
    uint8_t format = version == 2 ? e[28] : (uint8_t)kImageRaw;
    uint32_t bytes = imageBytes(format);
    if (!bytes || (version == 2 && readU32(e + 24) != bytes)) break;
    if (offset < tables || offset > size || bytes > size - offset || (offset & 3)) break;
    m_entryCount = i + 1;
    if (e[0] != 0x01 && i < kMaxWallpapers) m_wallpaperCount = i + 1;
  }
}

Image Library::entryImage(int index) const {
  Image image;
  if (index < 0 || index >= m_entryCount) return image;
  const uint8_t* e = wallpaperEntry(index);
  image.data = m_data + readU32(e + 20);
  image.format = m_entrySize == 32 ? e[28] : (uint8_t)kImageRaw;
  return image;
}

const Color* Library::bakedWallpaper(int index, const Theme& t) const {
  if (index < 0 || index >= m_themeCount) return nullptr;
  const uint8_t* r = themeRecord(index);
  int baked = r[50];
  if (baked < m_wallpaperCount || baked >= m_entryCount || wallpaperEntry(baked)[0] != 0x01) return nullptr;
  // Seulement si l'image, le voile et le dégradé sont ceux d'origine.
  if (t.wallpaper != (int8_t)r[41] || t.wallpaperDim != r[42] || t.bgTop != readRgb(r + 20) ||
      t.bgBottom != readRgb(r + 23)) {
    return nullptr;
  }
  Image image = entryImage(baked);
  return image.format == kImageRaw ? (const Color*)image.data : nullptr;
}

void Library::readTheme(int index, Theme& t) const {
  const uint8_t* r = themeRecord(index);
  for (int i = 0; i < 19; i++) t.name[i] = (char)r[i];
  t.name[19] = 0;
  const uint8_t* c = r + 20;
  t.bgTop = readRgb(c);
  t.bgBottom = readRgb(c + 3);
  t.accent = readRgb(c + 6);
  t.surface = readRgb(c + 9);
  t.text = readRgb(c + 12);
  t.textDim = readRgb(c + 15);
  t.glassTint = readRgb(c + 18);
  int wallpaper = (int8_t)r[41];
  t.wallpaper = wallpaper >= 0 && wallpaper < m_wallpaperCount ? wallpaper : -1;
  t.wallpaperDim = clamp((int)r[42], 0, 100);
  t.blur = clamp((int)r[43], 0, 8);
  t.glassOpacity = clamp((int)r[44], 0, 100);
  t.radius = clamp((int)r[45], 0, 24);
  t.font = clamp((int)r[46], 0, 2);
  t.textShadow = r[47] ? 1 : 0;
  t.halos = r[48] ? 1 : 0;
  t.custom = 1;
  t.source = index;
  t.edited = 0;
}

bool Library::isDefault(int index) const { return themeRecord(index)[49] != 0; }

Image Library::wallpaper(int index) const {
  if (index < 0 || index >= m_wallpaperCount) return Image();
  return entryImage(index);
}

const char* Library::wallpaperName(int index) const {
  if (index < 0 || index >= m_wallpaperCount) return "";
  return (const char*)wallpaperEntry(index);
}

}  // namespace lw
