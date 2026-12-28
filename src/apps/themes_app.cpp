#include "apps/themes_app.h"

#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static constexpr int kRowTop = 48;
static constexpr int kRowHeight = 34;
static constexpr int kViewTop = 42, kViewBottom = 236;
static const char* const kFonts[3] = {"Pixel", "Lisse", "Points"};

void ThemesApp::drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const {
  // Logo : palette de peintre (trou pour le pouce, encoche), quatre touches
  // de couleur et un pinceau.
  float px = cx - size * 0.04f, py = cy + size * 0.02f;
  c.fillRoundRect(px - size * 0.4f, py - size * 0.34f, size * 0.8f, size * 0.68f, size * 0.32f, 0xFFFF, alpha);
  c.fillCircle(px + size * 0.4f, py + size * 0.28f, size * 0.14f, tint(), alpha);   // encoche
  c.fillCircle(px + size * 0.17f, py + size * 0.12f, size * 0.075f, tint(), alpha);  // trou du pouce

  static constexpr Color kPaints[4] = {toColor(0xFF4D5E), toColor(0xFFC83D), toColor(0x3D8BFF), toColor(0x2BC48A)};
  const float spots[4][2] = {{-0.22f, 0.06f}, {-0.12f, -0.17f}, {0.1f, -0.2f}, {0.25f, -0.04f}};
  for (int i = 0; i < 4; i++) {
    float x = px + spots[i][0] * size, y = py + spots[i][1] * size;
    c.fillCircle(x, y, size * 0.075f, kPaints[i], alpha);
    c.fillCircle(x - size * 0.022f, y - size * 0.022f, size * 0.02f, 0xFFFF, (uint8_t)(alpha * 0.55f));
  }

  // Pinceau en diagonale : manche, virole, pointe colorée.
  float bx0 = cx + size * 0.44f, by0 = cy + size * 0.44f, bx1 = cx + size * 0.05f, by1 = cy + size * 0.06f;
  c.fillCapsule(bx0, by0, lerp(bx0, bx1, 0.62f), lerp(by0, by1, 0.62f), size * 0.045f, toColor(0x8B5A2B), alpha);
  c.fillCapsule(lerp(bx0, bx1, 0.62f), lerp(by0, by1, 0.62f), lerp(bx0, bx1, 0.8f), lerp(by0, by1, 0.8f),
                size * 0.05f, toColor(0xC9CED6), alpha);
  c.fillCapsule(lerp(bx0, bx1, 0.8f), lerp(by0, by1, 0.8f), bx1, by1, size * 0.04f, kPaints[2], alpha);
}

void ThemesApp::enter(Shell& shell) {
  m_themes = &shell.themes();
  m_screen = Screen::List;
  m_cursor = shell.themes().index();
  m_highlight.snap((float)m_cursor);
  m_scroll.snap(clamp((float)(m_cursor * kRowHeight) - 60.0f, 0.0f, 1e6f));
  m_elapsed = 0;
  m_screenTime = 0;
  m_deleteOpen = false;
  m_deleteAnim.snap(0);
}

// --- Liste ----------------------------------------------------------------

bool ThemesApp::updateList(Shell& shell, const Input& in, uint32_t dtMs) {
  ThemeManager& themes = shell.themes();
  m_deleteAnim.target = m_deleteOpen ? 1.0f : 0.0f;
  bool animating = m_deleteAnim.step((float)dtMs * 0.001f);

  // Fenêtre « Supprimer ce thème ? » : capte les touches.
  if (m_deleteOpen) {
    if (in.pressed(Key::Left)) m_deleteChoice = 0;
    if (in.pressed(Key::Right)) m_deleteChoice = 1;
    if (in.confirm()) {
      if (m_deleteChoice == 1 && themes.remove(m_cursor)) {
        m_cursor = min(m_cursor, themes.count() - 1);
        m_highlight.snap((float)m_cursor);
      }
      m_deleteOpen = false;
    } else if (in.pressed(Key::Back)) {
      m_deleteOpen = false;
    }
    return animating || in.any();
  }

  int rows = themes.count() + 1;  // + « Nouveau thème »
  if (in.pressed(Key::Backspace) && m_cursor < themes.count() && themes.count() > 1) {
    m_deleteOpen = true;
    m_deleteChoice = 0;
    return true;
  }
  if (in.pressed(Key::Back)) {
    finish(shell);
    return true;
  }
  if (in.pressed(Key::Up)) {
    if (m_cursor > 0) m_cursor--; else m_highlight.velocity -= 3.0f;
  }
  if (in.pressed(Key::Down)) {
    if (m_cursor < rows - 1) m_cursor++; else m_highlight.velocity += 3.0f;
  }
  bool isNew = m_cursor == themes.count();
  if (in.confirm()) {
    if (isNew) {
      int created = themes.duplicate(themes.index());
      if (created >= 0) openEditor(shell, created);
    } else {
      themes.select(m_cursor);
    }
  } else if (in.pressed(Key::Right) && !isNew) {
    openEditor(shell, m_cursor);
  }

  // Garde la ligne courante visible.
  float view = (float)(kViewBottom - kRowTop);
  float y = (float)(m_cursor * kRowHeight);
  float t = m_scroll.target;
  if (y - t < 0) t = y;
  if (y + kRowHeight - t > view) t = y + kRowHeight - view;
  m_scroll.target = clamp(t, 0.0f, max(0.0f, (float)(rows * kRowHeight) - view));
  m_highlight.target = (float)m_cursor;

  bool redraw = in.any() || animating;
  float dt = (float)dtMs * 0.001f;
  if (m_highlight.step(dt)) redraw = true;
  if (m_scroll.step(dt)) redraw = true;
  if (m_elapsed < 700.0f) {
    m_elapsed += (float)dtMs;
    redraw = true;
  }
  return redraw;
}

struct ThumbContext {
  Image wallpaper;
  float x, y, scale;
};

static void thumbRow(const void* ctx, int y, int x0, int x1, Color* out) {
  const ThumbContext* t = (const ThumbContext*)ctx;
  int sy = (int)(((float)y - t->y) * t->scale);
  for (int x = x0; x < x1; x++) out[x - x0] = t->wallpaper.pixel((int)(((float)x - t->x) * t->scale), sy);
}

void ThemesApp::drawSwatch(Canvas& c, const Theme& t, float x, float y, uint8_t a) const {
  const float w = 48, h = 26;
  Image wallpaper = m_themes->library().wallpaper(t.wallpaper);
  if (wallpaper) {
    ThumbContext ctx{wallpaper, x, y, (float)kScreenWidth / w};
    c.fillRoundRectSource(x, y, w, h, 6, thumbRow, &ctx, a);
  } else {
    c.fillRoundRect(x, y, w, h, 6, toColor(t.bgBottom), a);
    c.fillRoundRect(x, y, w, h * 0.5f, 6, toColor(t.bgTop), a);
  }
  c.fillCircle(x + w - 10, y + h * 0.5f, 6, toColor(t.accent), a);
  c.strokeRoundRect(x, y, w, h, 6, 1, toColor(t.text), (uint8_t)(a * 0.35f));
}

void ThemesApp::drawList(Canvas& c, const Palette& p) const {
  // Pastille du logo, puis le titre.
  c.fillRoundRect(12, 8, 28, 28, 8, tint());
  drawIcon(c, 26, 22, 22, 255);
  c.drawText("Thèmes", 48, 14, 2, p.text);
  c.drawTextRight("OK appliquer · → modifier", 302, 12, 1, p.textDim);
  c.drawTextRight("Suppr : supprimer", 302, 23, 1, p.textDim);
  drawGlass(c, p, 10, kViewTop, 300, kViewBottom - kViewTop + 2);

  Rect saved = c.clip();
  c.setClip(Rect{10, kViewTop + 2, 300, kViewBottom - kViewTop - 2}.intersected(saved));
  float base = (float)kRowTop - m_scroll.value;
  float hy = base + m_highlight.value * kRowHeight;
  c.fillRoundRect(16, hy - 2, 288, kRowHeight - 2, 10, p.accent, 50);
  c.strokeRoundRect(16, hy - 2, 288, kRowHeight - 2, 10, 1.5f, p.accent, 190);

  int count = m_themes->count();
  for (int i = 0; i <= count; i++) {
    float y = base + (float)(i * kRowHeight);
    if (!c.intersects(0, (int)y - 4, kScreenWidth, kRowHeight + 4)) continue;
    float intro = easeOutCubic((m_elapsed - (float)i * 40.0f) / 320.0f);
    float shift = (1.0f - intro) * 40.0f;
    uint8_t a = alpha(intro);
    if (i == count) {
      c.drawText("+ Nouveau thème", (int)(28 + shift), (int)y + 7, 2, p.accent, a);
      continue;
    }
    const Theme& t = m_themes->theme(i);
    drawSwatch(c, t, 24 + shift, y + 1, a);
    c.drawText(t.name, (int)(84 + shift), (int)y + 7, 2, p.text, a);
    if (t.custom) {
      const char* tag = t.custom == 1 ? "fichier" : "perso";
      c.drawTextRight(tag, (int)(276 + shift), (int)y + 11, 1, p.textDim, a);
    }
    if (i == m_themes->index()) c.fillCircle(290 + shift, y + 15, 5, p.accent, a);
  }
  c.setClip(saved);
  drawDeleteConfirm(c, p);
}

void ThemesApp::drawDeleteConfirm(Canvas& c, const Palette& p) const {
  float e = m_deleteAnim.value;
  if (e <= 0.01f) return;
  float o = saturate(e);
  c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(o * 0.45f));
  float scale = lerp(0.9f, 1.0f, e);
  float w = 270 * scale, h = 120 * scale, x = 160 - w * 0.5f, y = 120 - h * 0.5f;
  drawGlass(c, p, x, y, w, h, 16, o);
  c.fillRoundRect(x, y, w, h, 16, p.surface, alpha(o * 0.5f));
  const Theme& t = m_themes->theme(m_cursor);
  int ty = (int)(y + 14 * scale);
  c.drawTextCentered("Supprimer ce thème ?", 160, ty, 2, p.text, alpha(o));
  c.drawTextCentered(t.name, 160, ty + 22, 1, p.accent, alpha(o));
  c.drawTextCentered(t.custom == 2 ? "Il sera définitivement effacé." : "Restaurable depuis Paramètres.", 160,
                     ty + 36, 1, p.textDim, alpha(o));
  static const char* const kLabels[2] = {"Annuler", "Supprimer"};
  static constexpr Color kDanger = toColor(0xE5484D);
  for (int i = 0; i < 2; i++) {
    float bx = 160 + (i == 0 ? -116.0f : 8.0f) * scale, by = y + h - 40 * scale;
    float bw = 108 * scale, bh = 26 * scale;
    bool selected = i == m_deleteChoice;
    Color fill = i == 1 ? kDanger : p.accent;
    if (selected) {
      c.fillRoundRect(bx, by, bw, bh, bh * 0.5f, fill, alpha(o));
    } else {
      c.strokeRoundRect(bx, by, bw, bh, bh * 0.5f, 1.5f, p.textDim, alpha(o * 0.8f));
    }
    c.drawTextCentered(kLabels[i], (int)(bx + bw * 0.5f), (int)(by + bh * 0.5f - 4), 1,
                       selected ? (i == 1 ? (Color)0xFFFF : toColor(0x101010)) : p.text, alpha(o));
  }
}

// --- Éditeur --------------------------------------------------------------

void ThemesApp::openEditor(Shell& shell, int index) {
  ThemeManager& themes = shell.themes();
  themes.select(index);
  m_editing = index;
  Theme& t = themes.edit(index);
  const Library& lib = themes.library();

  m_wallOptions[0] = "Aucune";
  for (int i = 0; i < lib.wallpaperCount(); i++) m_wallOptions[i + 1] = lib.wallpaperName(i);
  m_wallChoice = t.wallpaper + 1;

  int n = 0;
  m_items[n++] = SettingItem::header("Fond");
  m_items[n++] = SettingItem::choice("Image", &m_wallChoice, m_wallOptions, lib.wallpaperCount() + 1);
  m_items[n++] = SettingItem::slider("Voile sur l'image", &t.wallpaperDim, 0, 100, 5, " %");
  m_items[n++] = SettingItem::colorPicker("Dégradé haut", &t.bgTop);
  m_items[n++] = SettingItem::colorPicker("Dégradé bas", &t.bgBottom);
  m_items[n++] = SettingItem::toggle("Halos", &t.halos);
  m_items[n++] = SettingItem::header("Verre");
  m_items[n++] = SettingItem::slider("Flou", &t.blur, 0, 8, 1);
  m_items[n++] = SettingItem::slider("Opacité", &t.glassOpacity, 0, 100, 5, " %");
  m_items[n++] = SettingItem::colorPicker("Teinte du verre", &t.glassTint);
  m_items[n++] = SettingItem::slider("Arrondi", &t.radius, 0, 20, 1, " px");
  m_items[n++] = SettingItem::header("Couleurs");
  m_items[n++] = SettingItem::colorPicker("Accent", &t.accent);
  m_items[n++] = SettingItem::colorPicker("Surface", &t.surface);
  m_items[n++] = SettingItem::colorPicker("Texte", &t.text);
  m_items[n++] = SettingItem::colorPicker("Texte secondaire", &t.textDim);
  m_items[n++] = SettingItem::header("Texte");
  m_items[n++] = SettingItem::choice("Police", &t.font, kFonts, 3);
  m_items[n++] = SettingItem::toggle("Ombre portée", &t.textShadow);
  m_items[n++] = SettingItem::header("Thème");
  m_items[n++] = SettingItem::button("Dupliquer", kDuplicate);
  m_items[n++] = SettingItem::button("Exporter en .ini", kExport);
  if (t.custom != 2) m_items[n++] = SettingItem::button("Rétablir l'original", kRestore);
  m_list.setViewport(40, kViewBottom);
  m_list.setItems(m_items, n);

  m_screen = Screen::Editor;
  m_screenTime = 0;
}

bool ThemesApp::updateEditor(Shell& shell, const Input& in, uint32_t dtMs) {
  SettingsList::Result r = m_list.update(in, dtMs);
  ThemeManager& themes = shell.themes();
  if (r.changed) {
    Theme& t = themes.edit(m_editing);
    t.wallpaper = m_wallChoice - 1;
    t.edited = 1;  // à sauvegarder
    themes.refresh();
  }
  if (r.action == kRestore) {
    themes.restore(m_editing);
    m_wallChoice = themes.theme(m_editing).wallpaper + 1;
    return true;
  }
  if (r.action == kDuplicate) {
    int created = themes.duplicate(m_editing);
    if (created >= 0) openEditor(shell, created);
    return true;
  }
  if (r.action == kExport) {
    buildExport(themes.theme(m_editing));
    m_screen = Screen::Export;
    m_screenTime = 0;
    m_scroll.snap(0);
    return true;
  }
  if (in.pressed(Key::Back) && !r.consumedBack) {
    m_screen = Screen::List;
    m_cursor = m_editing;
    m_highlight.snap((float)m_cursor);
    m_elapsed = 700.0f;
    return true;
  }
  return r.redraw || r.changed;
}

void ThemesApp::drawEditor(Canvas& c, const Palette& p) const {
  const Theme& t = m_themes->theme(m_editing);
  c.drawText(t.name, 18, 14, 2, p.text);
  c.drawTextRight("Retour : terminer", 302, 18, 1, p.textDim);
  m_list.draw(c, p, saturate(m_screenTime / 200.0f));
}

// --- Export ---------------------------------------------------------------

static void hex(char*& p, Rgb c) {
  static const char kHex[] = "0123456789ABCDEF";
  *p++ = '#';
  for (int shift = 20; shift >= 0; shift -= 4) *p++ = kHex[(c >> shift) & 0xF];
}

static void text(char*& p, const char* s) {
  while (*s) *p++ = *s++;
}

static void number(char*& p, int v) {
  char d[8];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0);
  while (n > 0) *p++ = d[--n];
}

void ThemesApp::buildExport(const Theme& t) {
  char* p = m_exportText;
  struct ColorLine {
    const char* key;
    Rgb value;
  };
  text(p, "nom = ");
  text(p, t.name);
  *p++ = '\n';
  if (t.wallpaper >= 0) {
    text(p, "image = ");
    text(p, m_themes->library().wallpaperName(t.wallpaper));
    *p++ = '\n';
  }
  const ColorLine colors[] = {{"fond_haut", t.bgTop},     {"fond_bas", t.bgBottom},
                              {"accent", t.accent},       {"surface", t.surface},
                              {"texte", t.text},          {"texte_secondaire", t.textDim},
                              {"verre_teinte", t.glassTint}};
  for (const ColorLine& line : colors) {
    text(p, line.key);
    text(p, " = ");
    hex(p, line.value);
    *p++ = '\n';
  }
  const struct {
    const char* key;
    int value;
  } numbers[] = {{"voile", t.wallpaperDim}, {"flou", t.blur}, {"verre_opacite", t.glassOpacity}, {"arrondi", t.radius}};
  for (const auto& line : numbers) {
    text(p, line.key);
    text(p, " = ");
    number(p, line.value);
    *p++ = '\n';
  }
  static const char* const kFontKeys[3] = {"pixel", "lisse", "points"};
  text(p, "police = ");
  text(p, kFontKeys[clamp(t.font, 0, 2)]);
  text(p, "\nombre = ");
  text(p, t.textShadow ? "oui" : "non");
  text(p, "\nhalos = ");
  text(p, t.halos ? "oui" : "non");
  *p = 0;

  // Découpe en lignes (les \n deviennent des fins de chaîne).
  m_exportCount = 0;
  char* line = m_exportText;
  for (char* q = m_exportText;; q++) {
    if (*q == '\n' || *q == 0) {
      bool end = *q == 0;
      *q = 0;
      if (m_exportCount < kMaxExportLines) m_exportLines[m_exportCount++] = line;
      if (end) break;
      line = q + 1;
    }
  }
}

void ThemesApp::drawExport(Canvas& c, const Palette& p) const {
  float o = saturate(m_screenTime / 200.0f);
  c.drawText("Exporter", 18, 14, 2, p.text);
  c.drawTextRight("Retour", 302, 18, 1, p.textDim);
  drawGlass(c, p, 10, 40, 300, 196, -1, o);
  c.drawText("Recopier dans themes/<dossier>/theme.ini", 22, 50, 1, p.accent, alpha(o));
  c.drawText("puis : make themes && make run", 22, 62, 1, p.textDim, alpha(o));
  Rect saved = c.clip();
  c.setClip(Rect{10, 76, 300, 158}.intersected(saved));
  for (int i = 0; i < m_exportCount; i++) {
    c.drawText(m_exportLines[i], 22, 80 + i * 11 - (int)m_scroll.value, 1, p.text, alpha(o));
  }
  c.setClip(saved);
}

// --------------------------------------------------------------------------

bool ThemesApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  bool fading = m_screenTime < 250.0f;
  m_screenTime += (float)dtMs;
  bool redraw = fading;
  switch (m_screen) {
    case Screen::List:
      redraw = updateList(shell, in, dtMs) || redraw;
      break;
    case Screen::Editor:
      redraw = updateEditor(shell, in, dtMs) || redraw;
      break;
    case Screen::Export: {
      if (in.pressed(Key::Back) || in.confirm()) {
        m_screen = Screen::Editor;
        m_screenTime = 0;
        return true;
      }
      float maxScroll = max(0.0f, (float)(m_exportCount * 11) - 150.0f);
      if (in.pressed(Key::Down)) m_scroll.target = min(m_scroll.target + 33.0f, maxScroll);
      if (in.pressed(Key::Up)) m_scroll.target = max(m_scroll.target - 33.0f, 0.0f);
      if (m_scroll.step((float)dtMs * 0.001f)) redraw = true;
      break;
    }
  }
  return redraw;
}

void ThemesApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  switch (m_screen) {
    case Screen::List:
      drawList(c, p);
      break;
    case Screen::Editor:
      drawEditor(c, p);
      break;
    case Screen::Export:
      drawExport(c, p);
      break;
  }
}

}  // namespace lw
