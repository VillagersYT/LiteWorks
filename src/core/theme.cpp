#include "core/theme.h"

#include "core/library.h"

namespace lw {

// Thèmes intégrés : nom, haut, bas, accent, surface, texte, texte secondaire,
// teinte du verre, image, voile, flou, opacité verre, arrondi, police, ombre,
// halos, origine (custom, source, edited).
static const Theme kBuiltIn[] = {
    {"Aurore", 0x1B1446, 0x5A2A7A, 0xFF7AB8, 0x2C2260, 0xFFFFFF, 0xC9B8F0, 0x2C2260, -1, 0, 3, 55, 12, 1, 0, 1, 0, 0, 0},
    {"Océan", 0x0B2A4A, 0x0E6E8C, 0x4FE3D0, 0x123E63, 0xFFFFFF, 0xA8D8E8, 0x123E63, -1, 0, 3, 55, 12, 1, 0, 1, 0, 1, 0},
    {"Braise", 0x2A0E0E, 0x8C2E12, 0xFFB347, 0x4A1A14, 0xFFFFFF, 0xF0C8B0, 0x4A1A14, -1, 0, 3, 55, 12, 1, 0, 1, 0, 2, 0},
    {"Nuit", 0x0A0A12, 0x1C1C2E, 0x7C8CFF, 0x22223A, 0xF0F0F8, 0x9090B0, 0x22223A, -1, 0, 3, 60, 12, 1, 0, 1, 0, 3, 0},
    {"Menthe", 0xE8FFF4, 0xB8EBD8, 0x0FA37F, 0xFFFFFF, 0x103A2E, 0x4C7A6A, 0xFFFFFF, -1, 0, 3, 60, 12, 1, 0, 1, 0, 4, 0},
};
static constexpr int kBuiltInCount = (int)(sizeof(kBuiltIn) / sizeof(kBuiltIn[0]));
// Thème appliqué au lancement quand aucun thème des données externes n'a
// par_defaut = oui : « Nuit » (index 3 dans kBuiltIn).
static constexpr int kDefaultBuiltIn = 3;

void ThemeManager::init(const Library* library) {
  m_library = library;
  m_count = 0;
  for (const Theme& t : kBuiltIn) m_themes[m_count++] = t;
  int start = kDefaultBuiltIn;
  for (int i = 0; i < library->themeCount() && m_count < kMaxThemes; i++) {
    library->readTheme(i, m_themes[m_count]);
    m_themes[m_count].source = i;
    if (library->isDefault(i)) start = m_count;
    m_count++;
  }
  m_from = m_to = start;
  m_animating = false;
  rebuildBlur();
  resolve(1.0f);
}

void ThemeManager::rebuildBlur() {
  const Theme& t = m_themes[m_to];
  m_blur.build(spec(t), t.blur, t.glassTint, alpha((float)t.glassOpacity / 100.0f));
}

BackdropSpec ThemeManager::spec(const Theme& t) const {
  const Color* baked = t.custom == 1 ? m_library->bakedWallpaper(t.source, t) : nullptr;
  Image image = m_library->wallpaper(t.wallpaper);
  return BackdropSpec{t.bgTop, t.bgBottom, image.data, t.wallpaperDim, baked, image.format};
}

void ThemeManager::select(int index) {
  index = clamp(index, 0, m_count - 1);
  if (index == m_to) return;
  m_from = m_to;
  m_to = index;
  m_elapsed = 0;
  m_animating = true;
  rebuildBlur();
  resolve(0.0f);
}

void ThemeManager::refresh() {
  m_from = m_to;
  m_animating = false;
  rebuildBlur();
  resolve(1.0f);
}

int ThemeManager::duplicate(int index) {
  if (m_count >= kMaxThemes) return -1;
  Theme& t = m_themes[m_count];
  t = theme(index);
  t.custom = 2;
  t.source = -1;
  t.edited = 1;
  // Nom « Perso N ».
  int n = 1;
  for (int i = 0; i < m_count; i++) n += m_themes[i].custom == 2;
  const char prefix[] = "Perso ";
  int len = 0;
  for (; prefix[len]; len++) t.name[len] = prefix[len];
  if (n >= 10) t.name[len++] = (char)('0' + n / 10);
  t.name[len++] = (char)('0' + n % 10);
  t.name[len] = 0;
  return m_count++;
}

void ThemeManager::restore(int index) {
  Theme& t = edit(index);
  if (t.custom == 0 && t.source >= 0 && t.source < kBuiltInCount) {
    t = kBuiltIn[t.source];
  } else if (t.custom == 1 && t.source >= 0 && t.source < m_library->themeCount()) {
    int source = t.source;
    m_library->readTheme(source, t);
    t.source = source;
  }
  if (index == m_to) refresh();
}

int ThemeManager::add(const Theme& t) {
  if (m_count >= kMaxThemes) return -1;
  m_themes[m_count] = t;
  return m_count++;
}

int ThemeManager::find(const char* name, int custom) const {
  for (int i = 0; i < m_count; i++) {
    if (m_themes[i].custom != custom) continue;
    int k = 0;
    while (k < 19 && name[k] && name[k] == m_themes[i].name[k]) k++;
    if (name[k] == m_themes[i].name[k]) return i;
  }
  return -1;
}

static uint32_t hiddenBit(const Theme& t) {
  if (t.custom == 0 && t.source >= 0 && t.source < 8) return 1u << t.source;
  if (t.custom == 1 && t.source >= 0 && t.source < 24) return 1u << (8 + t.source);
  return 0;
}

bool ThemeManager::remove(int index) {
  if (m_count <= 1 || index < 0 || index >= m_count) return false;
  m_hidden |= hiddenBit(m_themes[index]);
  for (int i = index; i < m_count - 1; i++) m_themes[i] = m_themes[i + 1];
  m_count--;
  // Indices du thème affiché (et du fondu en cours) après le décalage.
  bool wasCurrent = index == m_to;
  if (m_to > index) m_to--;
  if (m_from > index) m_from--;
  m_to = clamp(m_to, 0, m_count - 1);
  m_from = clamp(m_from, 0, m_count - 1);
  if (wasCurrent) m_from = m_to;
  m_animating = false;
  refresh();
  return true;
}

void ThemeManager::applyHidden(uint32_t mask) {
  for (int i = m_count - 1; i >= 0; i--) {
    uint32_t bit = hiddenBit(m_themes[i]);
    if (bit && (mask & bit)) remove(i);
  }
  m_hidden |= mask;
}

void ThemeManager::restoreHidden() {
  for (int i = 0; i < kBuiltInCount && m_count < kMaxThemes; i++) {
    if ((m_hidden & (1u << i)) && find(kBuiltIn[i].name, 0) < 0) m_themes[m_count++] = kBuiltIn[i];
  }
  for (int i = 0; i < m_library->themeCount() && i < 24 && m_count < kMaxThemes; i++) {
    if (!(m_hidden & (1u << (8 + i)))) continue;
    Theme t;
    m_library->readTheme(i, t);
    if (find(t.name, 1) < 0) m_themes[m_count++] = t;
  }
  m_hidden = 0;
}

bool ThemeManager::update(uint32_t dtMs) {
  if (!m_animating) return false;
  m_elapsed += (float)dtMs;
  if (m_elapsed >= kFadeMs) {
    m_animating = false;
    m_from = m_to;
    resolve(1.0f);
  } else {
    resolve(easeInOutCubic(m_elapsed / kFadeMs));
  }
  return true;
}

void ThemeManager::resolve(float t) {
  const Theme& a = m_themes[m_from];
  const Theme& b = m_themes[m_to];
  Palette& p = m_palette;
  p.bgTop = mixRgb(a.bgTop, b.bgTop, t);
  p.bgBottom = mixRgb(a.bgBottom, b.bgBottom, t);
  p.accent = toColor(mixRgb(a.accent, b.accent, t));
  p.surface = toColor(mixRgb(a.surface, b.surface, t));
  p.text = toColor(mixRgb(a.text, b.text, t));
  p.textDim = toColor(mixRgb(a.textDim, b.textDim, t));
  p.glassTint = toColor(mixRgb(a.glassTint, b.glassTint, t));
  p.glassAlpha = alpha(lerp(a.glassOpacity, b.glassOpacity, t) / 100.0f);
  p.halos = alpha(lerp((float)a.halos, (float)b.halos, t));
  p.radius = lerp((float)a.radius, (float)b.radius, t);
  const Theme& near = t < 0.5f ? a : b;
  p.font = (FontStyle)near.font;
  p.textShadow = near.textShadow != 0;
  p.from = spec(a);
  p.to = spec(b);
  p.fade = t;
  p.blur = &m_blur;
}

}  // namespace lw
