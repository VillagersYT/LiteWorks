// Planche des icônes des jeux (tuiles à deux tailles), pour les retoucher :
// pages 320x240 dans output/icon-sheet-dir/ (voir icon-sheet.sh).
#include <stdio.h>
#include <string.h>

#include <new>

#include "apps/arena_app.h"
#include "apps/chess_app.h"
#include "apps/connect4_app.h"
#include "apps/g2048_app.h"
#include "apps/mines_app.h"
#include "apps/minigames/hub_app.h"
#include "apps/snake_app.h"
#include "core/canvas.h"

using namespace lw;

// Largeur = celle de l'écran, rendu par bandes de 24 lignes (comme le Renderer).
static constexpr int W = 320, H = 960;
static Color s_pixels[W * H];

template <class T, class... A>
static T* make(A... a) {
  alignas(T) static unsigned char storage[sizeof(T)];
  return new (storage) T(a...);
}

static void writeBmp(const char* path, int top, int h) {
  FILE* f = fopen(path, "wb");
  if (!f) return;
  int row = (W * 3 + 3) & ~3, size = 54 + row * h;
  unsigned char hd[54] = {'B', 'M'};
  auto put32 = [&](int o, int v) { memcpy(hd + o, &v, 4); };
  put32(2, size);
  put32(10, 54);
  put32(14, 40);
  put32(18, W);
  put32(22, h);
  hd[26] = 1;
  hd[28] = 24;
  fwrite(hd, 1, 54, f);
  static unsigned char line[W * 3 + 4];
  for (int y = h - 1; y >= 0; y--) {
    for (int x = 0; x < W; x++) {
      Color c = s_pixels[(top + y) * W + x];
      line[x * 3 + 2] = (unsigned char)(((c >> 11) & 31) * 255 / 31);
      line[x * 3 + 1] = (unsigned char)(((c >> 5) & 63) * 255 / 63);
      line[x * 3 + 0] = (unsigned char)((c & 31) * 255 / 31);
    }
    fwrite(line, 1, row, f);
  }
  fclose(f);
}

int main() {
  static App* apps[24];
  int n = 0;
  apps[n++] = make<SnakeApp>();
  // ArenaApp garde une référence sur Info : pas de copie par make<>().
  alignas(ArenaApp) static unsigned char chess[sizeof(ArenaApp)];
  apps[n++] = new (chess) ArenaApp(ChessApp::kTile);
  apps[n++] = make<Connect4App>();
  apps[n++] = make<G2048App>();
  apps[n++] = make<MinesApp>();
  alignas(MiniGameApp) static unsigned char mini[MiniGameApp::kCount][sizeof(MiniGameApp)];
  for (int i = 0; i < MiniGameApp::kCount && n < 24; i++) apps[n++] = new (mini[i]) MiniGameApp(i);

  const int cols = 3, cellW = 106, cellH = 120;
  for (int y0 = 0; y0 < H; y0 += 24) {
    Canvas c(s_pixels + y0 * W, Rect{0, y0, W, 24});
    c.fillRect(0, y0, W, 24, toColor(0x1E1B2E));
    for (int i = 0; i < n; i++) {
      float x = (float)((i % cols) * cellW), y = (float)((i / cols) * cellH);
      if (y > y0 + 24 || y + cellH < y0) continue;
      float big = 76, cx = x + cellW / 2.0f, cy = y + 44;
      c.fillRoundRect(cx - big / 2, cy - big / 2, big, big, big * 0.24f, apps[i]->tint());
      c.fillRoundRect(cx - big / 2, cy - big / 2, big, big * 0.45f, big * 0.24f, 0xFFFF, 30);
      apps[i]->drawIcon(c, cx, cy, big * 0.62f, 255);
      float small = 30, sx = x + 22, sy = y + 100;
      c.fillRoundRect(sx - small / 2, sy - small / 2, small, small, small * 0.24f, apps[i]->tint());
      apps[i]->drawIcon(c, sx, sy, small * 0.62f, 255);
      c.drawText(apps[i]->name(), (int)x + 40, (int)y + 96, 1, 0xFFFF);
    }
  }
  for (int p = 0; p < 4; p++) {
    char path[64];
    snprintf(path, sizeof(path), "output/icon-sheet-dir/page%d.bmp", p + 1);
    writeBmp(path, p * 240, 240);
  }
  printf("%d icônes -> output/icon-sheet-dir/\n", n);
  return 0;
}
