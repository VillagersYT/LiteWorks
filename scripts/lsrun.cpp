// Banc d'essai de la machine virtuelle LiteScript, sans le Shell ni SDL.
// Exécute un bytecode .lsb comme PluginApp, image par image (16 ms), avec des
// appuis de touches scriptés, puis affiche les textes dessinés, l'erreur
// éventuelle et peut enregistrer l'image finale en BMP.
//
//   lsrun plugin.lsb [images] ["image:touche ..."] [sortie.bmp]
//
// Touches : left right up down ok exe back, 0-9. Construit et lancé par
// scripts/litescript-vm-test.sh (simulateur uniquement, hors Makefile).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/input.h"
#include "core/theme.h"
#include "script/vm.h"
#include "ui/backdrop.h"

namespace lw::platform {
static uint32_t s_now = 0;
uint32_t millis() { return s_now; }
uint32_t random() {
  static uint32_t state = 12345;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}
}  // namespace lw::platform

using namespace lw;

static int keyIndex(const char* name) {
  static const struct {
    const char* name;
    Key key;
  } kKeys[] = {{"left", Key::Left}, {"right", Key::Right}, {"up", Key::Up},     {"down", Key::Down},
               {"ok", Key::OK},     {"exe", Key::Exe},     {"back", Key::Back}, {"0", Key::Zero},
               {"1", Key::One},     {"2", Key::Two},       {"3", Key::Three},   {"4", Key::Four},
               {"5", Key::Five},    {"6", Key::Six},       {"7", Key::Seven},   {"8", Key::Eight},
               {"9", Key::Nine}};
  for (auto& k : kKeys) {
    if (!strcmp(k.name, name)) return (int)k.key;
  }
  return -1;
}

static void writeBmp(const char* path, const Color* pixels) {
  FILE* f = fopen(path, "wb");
  if (!f) return;
  const int w = kScreenWidth, h = kScreenHeight, row = w * 3, size = 54 + row * h;
  uint8_t header[54] = {'B', 'M'};
  auto put32 = [&](int at, uint32_t v) {
    for (int i = 0; i < 4; i++) header[at + i] = (uint8_t)(v >> (8 * i));
  };
  put32(2, size);
  put32(10, 54);
  put32(14, 40);
  put32(18, w);
  put32(22, (uint32_t)-h);
  header[26] = 1;
  header[28] = 24;
  put32(34, row * h);
  fwrite(header, 1, 54, f);
  for (int i = 0; i < w * h; i++) {
    Color c = pixels[i];
    uint8_t px[3] = {(uint8_t)((c & 31) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c >> 11) << 3)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

static script::Vm vm;
static BlurCache blur;
static Color screen[kScreenWidth * kScreenHeight];

int main(int argc, char** argv) {
  if (argc < 2) {
    fprintf(stderr, "usage : lsrun plugin.lsb [images] [\"image:touche ...\"] [sortie.bmp]\n");
    return 2;
  }
  FILE* f = fopen(argv[1], "rb");
  if (!f) return 2;
  static uint8_t code[256 * 1024];
  uint32_t size = (uint32_t)fread(code, 1, sizeof(code), f);
  fclose(f);
  int frames = argc > 2 ? atoi(argv[2]) : 1;
  const char* keys = argc > 3 ? argv[3] : "";
  const char* bmp = argc > 4 ? argv[4] : nullptr;

  // Thème de test : dégradé sombre, accent bleu.
  Palette p{};
  p.bgTop = 0x1E293B;
  p.bgBottom = 0x0F172A;
  p.accent = toColor(0x3B82F6);
  p.surface = toColor(0x334155);
  p.text = toColor(0xF8FAFC);
  p.textDim = toColor(0x94A3B8);
  p.glassTint = toColor(0x1E293B);
  p.glassAlpha = 160;
  p.radius = 12;
  p.font = FontStyle::Pixel;
  p.to = BackdropSpec{p.bgTop, p.bgBottom, nullptr, 0, nullptr};
  p.from = p.to;
  p.fade = 1.0f;
  blur.build(p.to, 4, 0x1E293B, 160);
  p.blur = &blur;

  int32_t store[script::Vm::kStoreSlots] = {};
  Input input;
  script::Host host{&input, &p, store};
  int redraws = 0;
  bool left = false;
  if (vm.load(code, size)) {
    vm.display().beginFrame();
    vm.runInit(host);
    if (vm.display().endFrame()) redraws++;
  }
  for (int frame = 1; frame <= frames && !vm.failed() && !vm.exitRequested() && !left; frame++) {
    platform::s_now += 16;
    // Touches de cette image : « n:nom » (appui maintenu 3 images).
    uint64_t state = 0;
    for (const char* k = keys; *k;) {
      int at = atoi(k);
      const char* colon = strchr(k, ':');
      if (!colon) break;
      char name[16] = {};
      int n = 0;
      const char* q = colon + 1;
      while (*q && *q != ' ' && n < 15) name[n++] = *q++;
      int key = keyIndex(name);
      if (key >= 0 && frame >= at && frame < at + 3) state |= (uint64_t)1 << key;
      while (*q == ' ') q++;
      k = q;
    }
    input.update(state, platform::s_now);
    vm.display().beginFrame();
    if (input.pressed(Key::Back)) {
      bool stay = false;
      vm.callOnBack(host, stay);
      if (!vm.failed() && (!stay || vm.exitRequested())) {
        left = true;
        break;
      }
    }
    vm.callUpdate(host, 16);
    if (vm.display().endFrame()) redraws++;
  }

  if (vm.failed()) {
    printf("ERREUR ligne %d : %s\n", vm.errorLine(), vm.error());
  } else {
    const script::DisplayList& d = vm.display();
    for (int i = 0; i < d.count(); i++) {
      const auto& cmd = d.command(i);
      if (cmd.kind == script::DisplayList::Text || cmd.kind == script::DisplayList::TextCenter) {
        printf("%s\n", d.text(cmd));
      }
    }
    if (vm.exitRequested()) printf("EXIT\n");
    if (left) printf("RETOUR\n");
  }
  printf("STATS commandes=%d images=%d tas=%d\n", vm.display().count(), redraws, vm.heapUsed());
  for (int i = 0; i < script::Vm::kStoreSlots; i++) {
    if (store[i]) printf("STORE %d=%d\n", i, store[i]);
  }

  if (bmp) {
    static Color band[kScreenWidth * 24];
    for (int y = 0; y < kScreenHeight; y += 24) {
      Canvas c(band, Rect{0, y, kScreenWidth, 24});
      c.setFont(p.font);
      if (vm.failed()) {
        drawBackdrop(c, p);
      } else {
        if (!vm.display().coversScreen()) drawBackdrop(c, p);
        vm.display().replay(c, p);
      }
      memcpy(screen + y * kScreenWidth, band, sizeof(band));
    }
    writeBmp(bmp, screen);
  }
  return 0;
}
