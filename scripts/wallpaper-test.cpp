// Décodeur BC1 de LiteWorks (src/core/wallpaper.cpp) sur PC, pour comparer au
// décodeur JS (web/js/lib/image565.js) : voir scripts/wallpaper-test.sh.
// Usage : wallpaper-test <image.bc1> <haut 0xRRGGBB> <bas 0xRRGGBB> <voile %> <sortie.565>
// Décode l'image entière d'un coup, puis ligne par ligne, puis par
// rectangles quelconques, puis pixel par pixel (sans voile) : les résultats
// doivent être identiques. Écrit l'image décodée (RGB565 petit-boutiste).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/geometry.h"
#include "core/wallpaper.h"

using namespace lw;

static constexpr int W = kScreenWidth, H = kScreenHeight;

int main(int argc, char** argv) {
  if (argc != 6) {
    fprintf(stderr, "usage : %s image.bc1 haut bas voile sortie.565\n", argv[0]);
    return 2;
  }
  static uint8_t data[W * H / 2];
  FILE* f = fopen(argv[1], "rb");
  if (!f || fread(data, 1, sizeof(data), f) != sizeof(data)) {
    fprintf(stderr, "lecture impossible : %s\n", argv[1]);
    return 2;
  }
  fclose(f);
  Rgb top = (Rgb)strtoul(argv[2], nullptr, 0), bottom = (Rgb)strtoul(argv[3], nullptr, 0);
  int dim = atoi(argv[4]);
  uint32_t a = (uint32_t)(clamp(dim, 0, 100) * 32 / 100);

  static Color whole[W * H], rows[W * H], rects[W * H];
  decodeBc1(data, top, bottom, a, 0, 0, W, H, whole, W);
  for (int y = 0; y < H; y++) decodeBc1(data, top, bottom, a, 0, y, W, y + 1, rows + y * W, 0);
  // Rectangles de tailles et positions quelconques (non alignées sur 4).
  unsigned seed = 12345;
  auto rnd = [&](int n) {
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 16) % (unsigned)n);
  };
  for (int y = 0; y < H;) {
    int h = 1 + rnd(11);
    if (y + h > H) h = H - y;
    for (int x = 0; x < W;) {
      int w = 1 + rnd(37);
      if (x + w > W) w = W - x;
      decodeBc1(data, top, bottom, a, x, y, x + w, y + h, rects + y * W + x, W);
      x += w;
    }
    y += h;
  }
  int errors = 0;
  if (memcmp(whole, rows, sizeof(whole))) errors++, fprintf(stderr, "ligne par ligne : différent\n");
  if (memcmp(whole, rects, sizeof(whole))) errors++, fprintf(stderr, "par rectangles : différent\n");
  if (a == 0) {
    Image image;
    image.data = data;
    image.format = kImageBc1;
    for (int i = 0; i < W * H; i++) {
      if (image.pixel(i % W, i / W) != whole[i]) {
        errors++;
        fprintf(stderr, "Image::pixel(%d, %d) différent\n", i % W, i / W);
        break;
      }
    }
  }
  f = fopen(argv[5], "wb");
  if (!f || fwrite(whole, 1, sizeof(whole), f) != sizeof(whole)) return 2;
  fclose(f);
  return errors ? 1 : 0;
}
