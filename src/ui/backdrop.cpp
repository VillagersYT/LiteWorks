#include "ui/backdrop.h"

#include <stddef.h>

#include "core/theme.h"
#include "core/wallpaper.h"

namespace lw {

static const uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

void backdropRow(const BackdropSpec& spec, int y, int x0, int x1, Color* out) {
  if (spec.baked) {
    // Voile précalculé : identique au calcul ci-dessous, sans le calcul.
    __builtin_memcpy(out, spec.baked + y * kScreenWidth + x0, (size_t)(x1 - x0) * sizeof(Color));
    return;
  }
  if (!spec.wallpaper) {
    gradientRow(spec.top, spec.bottom, y, kScreenHeight - 1, y, x0, x1, out);
    return;
  }
  uint32_t a = (uint32_t)(clamp(spec.dim, 0, 100) * 32 / 100);
  if (spec.format == kImageBc1) {
    decodeBc1(spec.wallpaper, spec.top, spec.bottom, a, x0, y, x1, y + 1, out, 0);
    return;
  }
  const Color* src = (const Color*)spec.wallpaper + y * kScreenWidth;
  if (a == 0) {
    for (int x = x0; x < x1; x++) out[x - x0] = src[x];
    return;
  }
  // Voile : le dégradé de la ligne n'a que 4 couleurs (trame), mélangées
  // directement sans passer par une ligne intermédiaire.
  // Même calcul que blend(), avec le voile pré-découpé une fois par ligne.
  Color veil[4];
  gradientPattern(spec.top, spec.bottom, y, kScreenHeight - 1, y, veil);
  const uint32_t mask = 0x07E0F81Fu;
  uint32_t veilSplit[4];
  for (int k = 0; k < 4; k++) veilSplit[k] = (veil[k] | ((uint32_t)veil[k] << 16)) & mask;
  for (int x = x0; x < x1; x++) {
    uint32_t bg = (src[x] | ((uint32_t)src[x] << 16)) & mask;
    uint32_t r = ((((veilSplit[x & 3] - bg) * a) >> 5) + bg) & mask;
    out[x - x0] = (Color)(r | (r >> 16));
  }
}

void backdropArea(const BackdropSpec& spec, int x0, int y0, int x1, int y1, Color* out, int stride) {
  if (!spec.baked && spec.wallpaper && spec.format == kImageBc1) {
    decodeBc1(spec.wallpaper, spec.top, spec.bottom, (uint32_t)(clamp(spec.dim, 0, 100) * 32 / 100), x0, y0, x1, y1,
              out, stride);
    return;
  }
  for (int y = y0; y < y1; y++, out += stride) backdropRow(spec, y, x0, x1, out);
}

// --- Flou ----------------------------------------------------------------

// Flou boîte sur une ligne (ou colonne) de `count` pixels RGB espacés de `stride`.
static void boxBlurLine(uint8_t* data, int count, int stride, int radius) {
  uint8_t line[BlurCache::kW * 3];
  for (int i = 0; i < count; i++) {
    for (int k = 0; k < 3; k++) line[i * 3 + k] = data[i * stride + k];
  }
  int window = 2 * radius + 1;
  for (int k = 0; k < 3; k++) {
    int sum = 0;
    for (int i = -radius; i <= radius; i++) sum += line[clamp(i, 0, count - 1) * 3 + k];
    for (int i = 0; i < count; i++) {
      data[i * stride + k] = (uint8_t)(sum / window);
      sum += line[clamp(i + radius + 1, 0, count - 1) * 3 + k] - line[clamp(i - radius, 0, count - 1) * 3 + k];
    }
  }
}

void BlurCache::build(const BackdropSpec& spec, int radius, Rgb tint, uint8_t tintAlpha) {
  m_spec = spec;
  m_radius = clamp(radius, 0, 8);
  if (m_radius == 0) return;

  for (int x = 0; x < kScreenWidth; x++) {
    int sx = (x * 2 + 1) * 128 / kFactor - 128;  // position réduite, 8 bits de fraction
    m_column[x] = (uint8_t)clamp(sx >> 8, 0, kW - 1);
    m_fraction[x] = (uint8_t)(sx < 0 ? 0 : (sx & 255));
  }

  // Réduction : moyenne de blocs 5x5.
  Color rowPixels[kScreenWidth];
  uint32_t acc[kW * 3];
  for (int ly = 0; ly < kH; ly++) {
    for (int i = 0; i < kW * 3; i++) acc[i] = 0;
    for (int k = 0; k < kFactor; k++) {
      backdropRow(spec, ly * kFactor + k, 0, kScreenWidth, rowPixels);
      for (int x = 0; x < kScreenWidth; x++) {
        Color c = rowPixels[x];
        uint32_t* a = acc + (x / kFactor) * 3;
        a[0] += ((c >> 11) & 0x1F) * 255 / 31;
        a[1] += ((c >> 5) & 0x3F) * 255 / 63;
        a[2] += (c & 0x1F) * 255 / 31;
      }
    }
    for (int i = 0; i < kW * 3; i++) m_pixels[ly * kW * 3 + i] = (uint8_t)(acc[i] / (kFactor * kFactor));
  }

  // Deux passes de flou boîte dans chaque sens ≈ flou gaussien.
  for (int pass = 0; pass < 2; pass++) {
    for (int ly = 0; ly < kH; ly++) boxBlurLine(m_pixels + ly * kW * 3, kW, 3, m_radius);
    for (int lx = 0; lx < kW; lx++) boxBlurLine(m_pixels + lx * 3, kH, kW * 3, m_radius);
  }

  // Teinte du verre, en couleurs pleines (8 bits par canal).
  if (tintAlpha > 0) {
    const int t[3] = {(int)((tint >> 16) & 0xFF), (int)((tint >> 8) & 0xFF), (int)(tint & 0xFF)};
    for (int i = 0; i < kW * kH * 3; i++) {
      int v = m_pixels[i];
      m_pixels[i] = (uint8_t)(v + ((t[i % 3] - v) * tintAlpha + (t[i % 3] > v ? 127 : -127)) / 255);
    }
  }
}

void BlurCache::row(int y, int x0, int x1, Color* out) const {
  if (m_radius == 0) {
    backdropRow(m_spec, y, x0, x1, out);
    return;
  }
  // Interpolation verticale de la ligne réduite (8 bits de fraction).
  int sy = (y * 2 + 1) * 128 / kFactor - 128;
  int ly0 = clamp(sy >> 8, 0, kH - 1), ly1 = clamp((sy >> 8) + 1, 0, kH - 1);
  int fy = sy < 0 ? 0 : (sy & 255);
  // Ligne réduite déjà convertie en niveaux 5/6 bits (x 31/255 ≈ x 7967 / 65536,
  // x 63/255 ≈ x 16191 / 65536), avec 12 bits de fraction : par colonne réduite,
  // seulement les colonnes utiles [c0, c1], la dernière répétée à droite.
  if (x0 >= x1) return;
  int c0 = m_column[x0], c1 = m_column[x1 - 1] + 1;
  int line[(kW + 1) * 3];
  const uint8_t* a = m_pixels + ly0 * kW * 3;
  const uint8_t* b = m_pixels + ly1 * kW * 3;
  for (int c = c0; c <= min(c1, kW - 1); c++) {
    // 8 bits de fraction verticale ; ≤ 65280 x 16191 : tient sur 31 bits.
    int i = c * 3;
    line[i] = ((a[i] * (256 - fy) + b[i] * fy) * 7967) >> 12;
    line[i + 1] = ((a[i + 1] * (256 - fy) + b[i + 1] * fy) * 16191) >> 12;
    line[i + 2] = ((a[i + 2] * (256 - fy) + b[i + 2] * fy) * 7967) >> 12;
  }
  if (c1 >= kW) {
    for (int k = 0; k < 3; k++) line[kW * 3 + k] = line[(kW - 1) * 3 + k];
  }

  // Par plage de pixels d'une même colonne réduite : interpolation linéaire
  // (fraction sur 8 bits) puis trame de Bayer, en niveaux x 2^20.
  int dither[4];
  for (int k = 0; k < 4; k++) dither[k] = kBayer[y & 3][k] << 16;
  Color* o = out - x0;
  for (int x = x0, c = c0; x < x1; c++) {
    const int* l = line + c * 3;
    int r = l[0] << 8, g = l[1] << 8, bl = l[2] << 8;
    int dr = l[3] - l[0], dg = l[4] - l[1], db = l[5] - l[2];
    // Premier pixel de la colonne suivante (même calcul que m_column, inversé).
    int end = c == kW - 1 ? x1 : min(x1, ((5 * ((c + 1) * 256 + 128) + 127) / 128) >> 1);
    for (; x < end; x++) {
      int fx = m_fraction[x], d = dither[x & 3];
      int R = (r + dr * fx + d) >> 20;
      int G = (g + dg * fx + d) >> 20;
      int B = (bl + db * fx + d) >> 20;
      o[x] = (Color)((R << 11) | (G << 5) | B);
    }
  }
}

// --- Dessin ----------------------------------------------------------------

struct FadeContext {
  const BackdropSpec* from;
  const BackdropSpec* to;
  uint32_t a32;
};

static void specArea(const void* ctx, int x0, int y0, int x1, int y1, Color* out, int stride) {
  backdropArea(*(const BackdropSpec*)ctx, x0, y0, x1, y1, out, stride);
}

static void fadeRow(const void* ctx, int y, int x0, int x1, Color* out) {
  const FadeContext* f = (const FadeContext*)ctx;
  Color other[kScreenWidth];
  backdropRow(*f->from, y, x0, x1, out);
  backdropRow(*f->to, y, x0, x1, other);
  for (int i = 0; i < x1 - x0; i++) out[i] = blend(out[i], other[i], f->a32);
}

void drawBackdrop(Canvas& c, const Palette& p) {
  if (p.fade >= 1.0f) {
    c.fillArea(specArea, &p.to);
  } else {
    FadeContext f{&p.from, &p.to, (uint32_t)(p.fade * 32.0f + 0.5f)};
    c.fillRows(fadeRow, &f);
  }
  if (p.halos) {
    c.fillCircle(280, 18, 105, p.accent, (uint8_t)(20 * p.halos / 255));
    c.fillCircle(36, 250, 88, p.accent, (uint8_t)(14 * p.halos / 255));
  }
}

struct GlassContext {
  const BlurCache* blur;
  Color tint;
  uint32_t tintA32;
};

static void glassRow(const void* ctx, int y, int x0, int x1, Color* out) {
  const GlassContext* g = (const GlassContext*)ctx;
  g->blur->row(y, x0, x1, out);
  if (g->tintA32 == 0 || g->blur->tinted()) return;  // teinte déjà dans le flou
  for (int i = 0; i < x1 - x0; i++) out[i] = blend(out[i], g->tint, g->tintA32);
}

void drawGlass(Canvas& c, const Palette& p, float x, float y, float w, float h, float radius, float opacity) {
  if (opacity <= 0 || !c.intersects(ifloor(x) - 1, ifloor(y) - 1, iceil(w) + 2, iceil(h) + 2)) return;
  float r = radius < 0 ? p.radius : radius;
  GlassContext g{p.blur, p.glassTint, (uint32_t)(p.glassAlpha * 32u + 127) / 255};
  c.fillRoundRectSource(x, y, w, h, r, glassRow, &g, alpha(opacity));
  c.strokeRoundRect(x, y, w, h, r, 1.0f, p.text, alpha(opacity * 0.16f));
}

}  // namespace lw
