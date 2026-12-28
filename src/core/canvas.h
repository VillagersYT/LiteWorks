#pragma once

#include "core/color.h"
#include "core/font.h"
#include "core/geometry.h"

namespace lw {

// Fournit une ligne de pixels [x0, x1) de l'écran : fond d'écran, verre flou...
using RowSource = void (*)(const void* context, int y, int x0, int x1, Color* out);
// Fournit un rectangle [x0, x1) x [y0, y1) de l'écran (`stride` pixels par ligne).
using AreaSource = void (*)(const void* context, int x0, int y0, int x1, int y1, Color* out, int stride);

// Ligne d'un dégradé vertical tramé (Bayer 4x4) : pas de bandes en RGB565.
void gradientRow(Rgb top, Rgb bottom, int num, int den, int y, int x0, int x1, Color* out);
// Les 4 couleurs (une par colonne x & 3) de cette ligne de dégradé.
void gradientPattern(Rgb top, Rgb bottom, int num, int den, int y, Color pattern[4]);

// Surface de dessin couvrant une bande de l'écran. Toutes les coordonnées sont
// celles de l'écran : les primitives se découpent d'elles-mêmes sur la bande
// (et sur la zone de découpe éventuelle). Les formes sont anticrénelées et
// acceptent des positions flottantes, pour des animations au sous-pixel.
class Canvas {
 public:
  Canvas(Color* buffer, const Rect& area) : m_buffer(buffer), m_area(area), m_clip(area) {}

  const Rect& area() const { return m_area; }
  const Rect& clip() const { return m_clip; }
  void setClip(const Rect& r) { m_clip = r.intersected(m_area); }
  void resetClip() { m_clip = m_area; }
  bool intersects(int x, int y, int w, int h) const;

  // Style de texte courant (fixé par le thème, modifiable localement).
  void setFont(FontStyle f) { m_font = f; }
  FontStyle font() const { return m_font; }
  void setTextShadow(bool on) { m_textShadow = on; }
  bool textShadow() const { return m_textShadow; }
  // Opacité des segments éteints du style Segments (0 = invisibles).
  void setSegmentGhost(uint8_t a) { m_segmentGhost = a; }

  void fillRect(int x, int y, int w, int h, Color c, uint8_t alpha = 255);
  void fillRows(RowSource source, const void* context);  // remplit toute la zone
  void fillArea(AreaSource source, const void* context);  // idem, en un seul appel
  void verticalGradient(int x, int y, int w, int h, Rgb top, Rgb bottom);
  void fillRoundRect(float x, float y, float w, float h, float radius, Color c, uint8_t alpha = 255);
  void fillRoundRectSource(float x, float y, float w, float h, float radius, RowSource source,
                           const void* context, uint8_t alpha = 255);
  void strokeRoundRect(float x, float y, float w, float h, float radius, float thickness, Color c,
                       uint8_t alpha = 255);
  void fillCircle(float cx, float cy, float r, Color c, uint8_t alpha = 255) {
    fillRoundRect(cx - r, cy - r, 2 * r, 2 * r, r, c, alpha);
  }
  void strokeCircle(float cx, float cy, float r, float thickness, Color c, uint8_t alpha = 255) {
    strokeRoundRect(cx - r, cy - r, 2 * r, 2 * r, r, thickness, c, alpha);
  }
  // Trait épais à bouts ronds de (ax, ay) à (bx, by).
  void fillCapsule(float ax, float ay, float bx, float by, float radius, Color c, uint8_t alpha = 255);

  void drawText(const char* text, int x, int y, int scale, Color c, uint8_t alpha = 255);
  void drawTextCentered(const char* text, int cx, int y, int scale, Color c, uint8_t alpha = 255) {
    drawText(text, cx - textWidth(text, scale) / 2, y, scale, c, alpha);
  }
  void drawTextRight(const char* text, int right, int y, int scale, Color c, uint8_t alpha = 255) {
    drawText(text, right - textWidth(text, scale), y, scale, c, alpha);
  }
  // Un seul caractère, sans ombre (pour les animations chiffre par chiffre).
  void drawChar(uint32_t codepoint, int x, int y, int scale, Color c, uint8_t alpha = 255);
  static int textWidth(const char* text, int scale);

 private:
  Color* row(int y) { return m_buffer + (y - m_area.y) * m_area.w - m_area.x; }
  void roundRect(float x, float y, float w, float h, float radius, float thickness, Color c, uint8_t alpha,
                 RowSource source, const void* context);
  void drawTextPass(const char* text, int x, int y, int scale, Color c, uint8_t alpha);
  bool drawSegmentChar(uint32_t codepoint, int x, int y, int scale, Color c, uint8_t alpha);

  Color* m_buffer;
  Rect m_area;
  Rect m_clip;
  FontStyle m_font = FontStyle::Pixel;
  bool m_textShadow = false;
  uint8_t m_segmentGhost = 0;
};

}  // namespace lw
