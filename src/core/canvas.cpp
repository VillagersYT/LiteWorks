#include "core/canvas.h"

namespace lw {

static const uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

void gradientRow(Rgb top, Rgb bottom, int num, int den, int y, int x0, int x1, Color* out) {
  Color pattern[4];
  gradientPattern(top, bottom, num, den, y, pattern);
  for (int px = x0; px < x1; px++) out[px - x0] = pattern[px & 3];
}

void gradientPattern(Rgb top, Rgb bottom, int num, int den, int y, Color pattern[4]) {
  if (den < 1) den = 1;
  int tr = (top >> 16) & 0xFF, tg = (top >> 8) & 0xFF, tb = top & 0xFF;
  int br = (bottom >> 16) & 0xFF, bg = (bottom >> 8) & 0xFF, bb = bottom & 0xFF;
  // Canaux 8 bits avec 4 bits de fraction, ramenés en 5/6 bits puis tramés.
  int r = (tr * 16 + (br - tr) * 16 * num / den) * 31 / 255;
  int g = (tg * 16 + (bg - tg) * 16 * num / den) * 63 / 255;
  int b = (tb * 16 + (bb - tb) * 16 * num / den) * 31 / 255;
  for (int k = 0; k < 4; k++) {
    int d = kBayer[y & 3][k];
    int R = min((r + d) >> 4, 31), G = min((g + d) >> 4, 63), B = min((b + d) >> 4, 31);
    pattern[k] = (Color)((R << 11) | (G << 5) | B);
  }
}

bool Canvas::intersects(int x, int y, int w, int h) const {
  return x < m_clip.x + m_clip.w && x + w > m_clip.x && y < m_clip.y + m_clip.h && y + h > m_clip.y;
}

void Canvas::fillRect(int x, int y, int w, int h, Color c, uint8_t alpha) {
  if (alpha == 0) return;
  int x0 = max(x, m_clip.x), x1 = min(x + w, m_clip.x + m_clip.w);
  int y0 = max(y, m_clip.y), y1 = min(y + h, m_clip.y + m_clip.h);
  if (x0 >= x1 || y0 >= y1) return;
  uint32_t a = (alpha * 32u + 127) / 255;
  for (int py = y0; py < y1; py++) {
    Color* p = row(py);
    if (a >= 32) {
      for (int px = x0; px < x1; px++) p[px] = c;
    } else {
      for (int px = x0; px < x1; px++) p[px] = blend(p[px], c, a);
    }
  }
}

void Canvas::fillRows(RowSource source, const void* context) {
  if (m_clip.empty()) return;
  for (int py = m_clip.y; py < m_clip.y + m_clip.h; py++) {
    source(context, py, m_clip.x, m_clip.x + m_clip.w, row(py) + m_clip.x);
  }
}

void Canvas::fillArea(AreaSource source, const void* context) {
  if (m_clip.empty()) return;
  source(context, m_clip.x, m_clip.y, m_clip.x + m_clip.w, m_clip.y + m_clip.h, row(m_clip.y) + m_clip.x, m_area.w);
}

void Canvas::verticalGradient(int x, int y, int w, int h, Rgb top, Rgb bottom) {
  int x0 = max(x, m_clip.x), x1 = min(x + w, m_clip.x + m_clip.w);
  int y0 = max(y, m_clip.y), y1 = min(y + h, m_clip.y + m_clip.h);
  if (x0 >= x1 || y0 >= y1) return;
  for (int py = y0; py < y1; py++) gradientRow(top, bottom, py - y, h - 1, py, x0, x1, row(py) + x0);
}

// Distance signée à un rectangle arrondi centré à l'origine.
static inline float roundRectDistance(float px, float py, float hx, float hy, float r) {
  float qx = absf(px) - (hx - r);
  float qy = absf(py) - (hy - r);
  if (qx > 0 && qy > 0) return fsqrt(qx * qx + qy * qy) - r;
  return max(qx, qy) - r;
}

void Canvas::roundRect(float x, float y, float w, float h, float radius, float thickness, Color c, uint8_t alpha,
                       RowSource source, const void* context) {
  if (w <= 0 || h <= 0 || alpha == 0) return;
  float hx = w * 0.5f, hy = h * 0.5f;
  float r = clamp(radius, 0.0f, min(hx, hy));
  int x0 = max(ifloor(x), m_clip.x), x1 = min(iceil(x + w), m_clip.x + m_clip.w);
  int y0 = max(ifloor(y), m_clip.y), y1 = min(iceil(y + h), m_clip.y + m_clip.h);
  if (x0 >= x1 || y0 >= y1) return;

  float cx = x + hx, cy = y + hy;
  bool ring = thickness > 0;
  float ihx = hx - thickness, ihy = hy - thickness, ir = max(r - thickness, 0.0f);
  bool hasHole = ring && ihx > 0 && ihy > 0;
  float scale = alpha * (32.0f / 255.0f);
  uint32_t fullAlpha = (uint32_t)(scale + 0.5f);
  Color sourceRow[kScreenWidth];

  for (int py = y0; py < y1; py++) {
    Color* p = row(py);
    float dy = (float)py + 0.5f - cy;

    // Étendue horizontale de la forme sur cette ligne (une racine par ligne) :
    // au-delà, la couverture est nulle, inutile d'y calculer la distance.
    float qyOuter = absf(dy) - (hy - r);
    float extent = hx + 0.5f;
    if (qyOuter > 0) {
      float k = (r + 0.5f) * (r + 0.5f) - qyOuter * qyOuter;
      if (k <= 0) continue;
      extent = hx - r + fsqrt(k);
    }
    int ex0 = max(x0, ifloor(cx - extent - 0.5f)), ex1 = min(x1, iceil(cx + extent - 0.5f) + 1);
    if (ex0 >= ex1) continue;

    if (source) source(context, py, ex0, ex1, sourceRow);
    const Color* src = sourceRow - ex0;

    // Chemin rapide : portion de la ligne entièrement couverte, remplie sans
    // calcul de distance. Seuls les bords passent par le champ de distance.
    // Pour un anneau, la même portion calculée sur la forme intérieure est le
    // trou : rien à dessiner, on la saute.
    int spanL = x1, spanR = x1;
    if (!ring || hasHole) {
      float shx = ring ? ihx : hx, shy = ring ? ihy : hy, sr = ring ? ir : r;
      float qy = absf(dy) - (shy - sr);
      float s = qy <= 0 ? shx - 0.5f : (qy <= sr - 0.5f ? shx - sr : -1.0f);
      if (s >= 0) {
        spanL = max(ex0, iceil(cx - s - 0.5f));
        spanR = min(ex1, ifloor(cx + s - 0.5f) + 1);
        if (spanL >= spanR) spanL = spanR = x1;
      }
    }
    if (!ring && fullAlpha >= 32) {
      for (int px = spanL; px < spanR; px++) p[px] = source ? src[px] : c;
    } else if (!ring && fullAlpha > 0) {
      for (int px = spanL; px < spanR; px++) p[px] = blend(p[px], source ? src[px] : c, fullAlpha);
    }

    for (int px = ex0; px < ex1; px++) {
      if (px == spanL) {
        px = spanR - 1;
        continue;
      }
      float dx = (float)px + 0.5f - cx;
      float cov = 0.5f - roundRectDistance(dx, dy, hx, hy, r);
      if (cov <= 0) continue;
      if (cov > 1) cov = 1;
      if (hasHole) {
        float inner = 0.5f - roundRectDistance(dx, dy, ihx, ihy, ir);
        if (inner > 0) {
          cov -= inner > 1 ? 1 : inner;
          if (cov <= 0) continue;
        }
      }
      uint32_t a = (uint32_t)(cov * scale + 0.5f);
      Color color = source ? src[px] : c;
      if (a >= 32) {
        p[px] = color;
      } else if (a > 0) {
        p[px] = blend(p[px], color, a);
      }
    }
  }
}

void Canvas::fillRoundRect(float x, float y, float w, float h, float radius, Color c, uint8_t alpha) {
  roundRect(x, y, w, h, radius, 0, c, alpha, nullptr, nullptr);
}

void Canvas::fillRoundRectSource(float x, float y, float w, float h, float radius, RowSource source,
                                 const void* context, uint8_t alpha) {
  roundRect(x, y, w, h, radius, 0, 0, alpha, source, context);
}

void Canvas::strokeRoundRect(float x, float y, float w, float h, float radius, float thickness, Color c,
                             uint8_t alpha) {
  roundRect(x, y, w, h, radius, thickness > 0 ? thickness : 1, c, alpha, nullptr, nullptr);
}

void Canvas::fillCapsule(float ax, float ay, float bx, float by, float radius, Color c, uint8_t alpha) {
  if (alpha == 0 || radius <= 0) return;
  int x0 = max(ifloor(min(ax, bx) - radius), m_clip.x), x1 = min(iceil(max(ax, bx) + radius), m_clip.x + m_clip.w);
  int y0 = max(ifloor(min(ay, by) - radius), m_clip.y), y1 = min(iceil(max(ay, by) + radius), m_clip.y + m_clip.h);
  if (x0 >= x1 || y0 >= y1) return;
  float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
  float inv = len2 > 0 ? 1.0f / len2 : 0.0f;
  float scale = alpha * (32.0f / 255.0f);
  for (int py = y0; py < y1; py++) {
    Color* p = row(py);
    float fy = (float)py + 0.5f;
    for (int px = x0; px < x1; px++) {
      float fx = (float)px + 0.5f;
      float t = saturate(((fx - ax) * dx + (fy - ay) * dy) * inv);
      float qx = ax + dx * t - fx, qy = ay + dy * t - fy;
      float cov = 0.5f - (fsqrt(qx * qx + qy * qy) - radius);
      if (cov <= 0) continue;
      if (cov > 1) cov = 1;
      uint32_t a = (uint32_t)(cov * scale + 0.5f);
      if (a >= 32) {
        p[px] = c;
      } else if (a > 0) {
        p[px] = blend(p[px], c, a);
      }
    }
  }
}

// --- Texte --------------------------------------------------------------

// Segments a..g d'un afficheur, par chiffre.
static const uint8_t kSegmentDigits[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

bool Canvas::drawSegmentChar(uint32_t cp, int x, int y, int scale, Color c, uint8_t alpha) {
  uint8_t mask;
  if (cp >= '0' && cp <= '9') {
    mask = kSegmentDigits[cp - '0'];
  } else if (cp == '-') {
    mask = 0x40;
  } else if (cp == ':' || cp == '.') {
    float s = (float)scale, r = max(s * 0.55f, 0.8f);
    float cx = x + 2.5f * s;
    if (cp == ':') fillCircle(cx, y + 2.2f * s, r, c, alpha);
    fillCircle(cx, y + 5.6f * s, r, c, alpha);
    return true;
  } else if (cp == ' ') {
    return true;
  } else {
    return false;
  }
  float s = (float)scale, t = max(s * 0.9f, 1.2f), r = t * 0.5f, gap = t * 0.55f;
  float L = x + r, R = x + 5 * s - r, T = y + r, M = y + 3.5f * s, B = y + 7 * s - r;
  const float seg[7][4] = {
      {L + gap, T, R - gap, T},  // a
      {R, T + gap, R, M - gap},  // b
      {R, M + gap, R, B - gap},  // c
      {L + gap, B, R - gap, B},  // d
      {L, M + gap, L, B - gap},  // e
      {L, T + gap, L, M - gap},  // f
      {L + gap, M, R - gap, M},  // g
  };
  uint8_t ghost = (uint8_t)(m_segmentGhost * alpha / 255);
  for (int i = 0; i < 7; i++) {
    bool on = mask & (1 << i);
    if (!on && ghost == 0) continue;
    fillCapsule(seg[i][0], seg[i][1], seg[i][2], seg[i][3], r, c, on ? alpha : ghost);
  }
  return true;
}

void Canvas::drawChar(uint32_t cp, int x, int y, int scale, Color c, uint8_t alpha) {
  if (!intersects(x - scale, y - scale, (font::kGlyphWidth + 2) * scale, (font::kGlyphHeight + 2) * scale)) return;
  FontStyle style = m_font;
  if (style == FontStyle::Segments) {
    if (drawSegmentChar(cp, x, y, scale, c, alpha)) return;
    style = FontStyle::Smooth;
  }
  if (scale < 2) style = FontStyle::Pixel;  // trop petit pour arrondir

  const uint8_t* columns = font::glyph(cp);
  auto lit = [columns](int col, int line) {
    return col >= 0 && col < font::kGlyphWidth && line >= 0 && line < font::kGlyphHeight &&
           ((columns[col] >> line) & 1);
  };
  float s = (float)scale;
  for (int col = 0; col < font::kGlyphWidth; col++) {
    for (int line = 0; line < font::kGlyphHeight; line++) {
      if (!lit(col, line)) continue;
      if (style == FontStyle::Pixel) {
        fillRect(x + col * scale, y + line * scale, scale, scale, c, alpha);
        continue;
      }
      float cx = x + (col + 0.5f) * s, cy = y + (line + 0.5f) * s;
      if (style == FontStyle::Dots) {
        fillCircle(cx, cy, s * 0.42f, c, alpha);
        continue;
      }
      // Lisse : chaque pixel est relié à ses voisins par un trait arrondi.
      // Les traits droits sont des rectangles arrondis (intérieur rempli d'un
      // bloc, sans calcul de distance) ; seules les diagonales sont des capsules.
      float r = s * 0.47f;
      bool right = lit(col + 1, line), down = lit(col, line + 1), left = lit(col - 1, line);
      bool linked = false;
      if (right) linked = true, fillRoundRect(cx - r, cy - r, s + 2 * r, 2 * r, r, c, alpha);
      if (down) linked = true, fillRoundRect(cx - r, cy - r, 2 * r, s + 2 * r, r, c, alpha);
      if (lit(col + 1, line + 1) && !right && !down) linked = true, fillCapsule(cx, cy, cx + s, cy + s, r, c, alpha);
      if (lit(col - 1, line + 1) && !left && !down) linked = true, fillCapsule(cx, cy, cx - s, cy + s, r, c, alpha);
      if (!linked) fillCircle(cx, cy, r, c, alpha);
    }
  }
}

void Canvas::drawTextPass(const char* text, int x, int y, int scale, Color c, uint8_t alpha) {
  int penX = x;
  while (*text) {
    uint32_t cp = font::decodeUtf8(text);
    drawChar(cp, penX, y, scale, c, alpha);
    penX += font::kAdvance * scale;
  }
}

void Canvas::drawText(const char* text, int x, int y, int scale, Color c, uint8_t alpha) {
  if (!text || alpha == 0 || scale <= 0) return;
  if (!intersects(0, y - scale, kScreenWidth, (font::kGlyphHeight + 3) * scale)) return;
  if (m_textShadow) {
    int o = max(1, scale / 2);
    drawTextPass(text, x + o, y + o, scale, 0x0000, (uint8_t)(alpha * 0.6f));
  }
  drawTextPass(text, x, y, scale, c, alpha);
}

int Canvas::textWidth(const char* text, int scale) {
  int count = 0;
  while (text && *text) {
    font::decodeUtf8(text);
    count++;
  }
  return count == 0 ? 0 : (count * font::kAdvance - 1) * scale;
}

}  // namespace lw
