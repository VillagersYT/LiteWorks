#include "core/wallpaper.h"

#include "core/canvas.h"

namespace lw {

// Format BC1 (docs/format-donnees.md) : blocs de 4x4 pixels de 8 octets, ligne
// par ligne : u16 c0, u16 c1 (RGB565), 4 octets d'indices (un par ligne du
// bloc, 2 bits par pixel, pixel de gauche en poids faible).
//   c0 > c1 : palette c0, c1, c0 + (c1 - c0) * 11/32, c0 + (c1 - c0) * 21/32
//   sinon   : palette c0, c1, c0 + (c1 - c0) / 2, noir
// Le voile est appliqué aux extrémités (et au noir) avant les mélanges, avec
// la couleur du dégradé au milieu de la ligne de blocs (arrondie, sans trame :
// une trame de bloc en bloc dessine une grille dans les zones sombres) : le
// coût du voile est payé par bloc, pas par pixel.

static constexpr int kBlocksPerRow = kScreenWidth / 4;
static constexpr uint32_t kMask = 0x07E0F81Fu;
static constexpr uint32_t kRound = 0x02008010u;  // + 1/2 dans chaque canal avant >> 5

uint32_t imageBytes(uint8_t format) {
  if (format == kImageRaw) return kScreenWidth * kScreenHeight * 2;
  if (format == kImageBc1) return kScreenWidth * kScreenHeight / 2;
  return 0;
}

static inline uint32_t split(uint32_t c) { return (c | (c << 16)) & kMask; }
static inline Color fold(uint32_t s) { return (Color)(s | (s >> 16)); }
// d + (s - d) * a / 32 sur chaque canal, arrondi (couleurs séparées par split()).
static inline uint32_t mixSplit(uint32_t d, uint32_t s, uint32_t a) {
  return ((((s - d) * a + kRound) >> 5) + d) & kMask;
}

static inline uint32_t readU32(const uint8_t* p) {
  uint32_t v;
  __builtin_memcpy(&v, p, 4);
  return v;
}

// Palette d'un bloc. veil / veilBlack : couleur du voile (séparée) et noir
// voilé, a = 0 : pas de voile.
static inline void blockPalette(uint32_t ends, uint32_t veil, uint32_t veilBlack, uint32_t a, Color pal[4]) {
  uint32_t c0 = ends & 0xFFFF, c1 = ends >> 16;
  bool four = c0 > c1;
  uint32_t s0 = split(c0), s1 = split(c1);
  if (a) {
    s0 = mixSplit(s0, veil, a);
    s1 = mixSplit(s1, veil, a);
  }
  pal[0] = fold(s0);
  pal[1] = fold(s1);
  if (four) {
    pal[2] = fold(mixSplit(s0, s1, 11));
    pal[3] = fold(mixSplit(s0, s1, 21));
  } else {
    pal[2] = fold(mixSplit(s0, s1, 16));
    pal[3] = a ? fold(veilBlack) : 0;
  }
}

Color Image::pixel(int x, int y) const {
  if (!data) return 0;
  x = clamp(x, 0, kScreenWidth - 1);
  y = clamp(y, 0, kScreenHeight - 1);
  if (format == kImageRaw) {
    Color c;
    __builtin_memcpy(&c, data + (y * kScreenWidth + x) * 2, 2);
    return c;
  }
  const uint8_t* block = data + ((y >> 2) * kBlocksPerRow + (x >> 2)) * 8;
  Color pal[4];
  blockPalette(readU32(block), 0, 0, 0, pal);
  return pal[(block[4 + (y & 3)] >> (2 * (x & 3))) & 3];
}

void decodeBc1(const uint8_t* data, Rgb top, Rgb bottom, uint32_t a, int x0, int y0, int x1, int y1, Color* out,
               int stride) {
  if (x0 >= x1 || y0 >= y1) return;
  uint32_t veil = 0, veilBlack = 0;
  for (int by = y0 >> 2; by <= (y1 - 1) >> 2; by++) {
    int r0 = max(y0, by * 4), r1 = min(y1, by * 4 + 4);
    if (a) {
      // Colonne 1 de la ligne 0 de la trame de Bayer : seuil 8/16 = arrondi.
      Color pattern[4];
      gradientPattern(top, bottom, by * 4 + 2, kScreenHeight - 1, 0, pattern);
      veil = split(pattern[1]);
      veilBlack = mixSplit(0, veil, a);
    }
    const uint8_t* blocks = data + by * kBlocksPerRow * 8;
    Color* line = out + (r0 - y0) * stride - x0;  // line[x] : pixel x de la ligne r0
    int rows = r1 - r0, skip = 8 * (r0 & 3);
    for (int bx = x0 >> 2; bx <= (x1 - 1) >> 2; bx++) {
      const uint8_t* block = blocks + bx * 8;
      Color pal[4];
      blockPalette(readU32(block), veil, veilBlack, a, pal);
      uint32_t bits = readU32(block + 4) >> skip;  // indices des lignes r0..r1, 8 bits par ligne
      int px = bx * 4;
      Color* p = line + px;
      if (rows == 4 && px >= x0 && px + 4 <= x1) {
        // Cas courant (bloc entier) : déroulé.
        Color* q = p;
        for (int k = 0; k < 32; k += 8, q += stride) {
          q[0] = pal[(bits >> k) & 3];
          q[1] = pal[(bits >> (k + 2)) & 3];
          q[2] = pal[(bits >> (k + 4)) & 3];
          q[3] = pal[(bits >> (k + 6)) & 3];
        }
      } else if (px >= x0 && px + 4 <= x1) {
        for (int r = 0; r < rows; r++, p += stride, bits >>= 8) {
          p[0] = pal[bits & 3];
          p[1] = pal[(bits >> 2) & 3];
          p[2] = pal[(bits >> 4) & 3];
          p[3] = pal[(bits >> 6) & 3];
        }
      } else {
        int i0 = max(x0 - px, 0), i1 = min(x1 - px, 4);
        for (int r = 0; r < rows; r++, p += stride, bits >>= 8) {
          for (int i = i0; i < i1; i++) p[i] = pal[(bits >> (2 * i)) & 3];
        }
      }
    }
  }
}

}  // namespace lw
