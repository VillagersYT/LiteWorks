// Backend simulateur PC (SDL2) : fenêtre 320x240 agrandie, clavier PC mappé
// sur les touches NumWorks. F12 enregistre une capture (capture.bmp).

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "core/keys.h"
#include "platform/platform.h"

namespace lw::platform {

static constexpr int kScale = 3;

static SDL_Window* s_window = nullptr;
static SDL_Renderer* s_renderer = nullptr;
static SDL_Texture* s_texture = nullptr;
static Color s_framebuffer[kScreenWidth * kScreenHeight];
static bool s_quit = false;
static uint32_t s_seed = 0x2545F491;
static uint64_t s_frameBegin = 0;
static uint64_t s_pushedPixels = 0;  // pixels envoyés à l'écran (statistiques)

struct KeyMapping {
  SDL_Scancode scancode;
  Key key;
};

static const KeyMapping kMappings[] = {
    {SDL_SCANCODE_LEFT, Key::Left},
    {SDL_SCANCODE_RIGHT, Key::Right},
    {SDL_SCANCODE_UP, Key::Up},
    {SDL_SCANCODE_DOWN, Key::Down},
    {SDL_SCANCODE_RETURN, Key::OK},
    {SDL_SCANCODE_KP_ENTER, Key::Exe},
    {SDL_SCANCODE_SPACE, Key::Exe},
    {SDL_SCANCODE_ESCAPE, Key::Back},
    {SDL_SCANCODE_BACKSPACE, Key::Backspace},
    {SDL_SCANCODE_HOME, Key::Home},
    {SDL_SCANCODE_F1, Key::Home},
    {SDL_SCANCODE_END, Key::OnOff},
    {SDL_SCANCODE_F2, Key::OnOff},
    {SDL_SCANCODE_F3, Key::XNT},
    {SDL_SCANCODE_LSHIFT, Key::Shift},
    {SDL_SCANCODE_RSHIFT, Key::Shift},
    {SDL_SCANCODE_LALT, Key::Alpha},
    {SDL_SCANCODE_0, Key::Zero},
    {SDL_SCANCODE_1, Key::One},
    {SDL_SCANCODE_2, Key::Two},
    {SDL_SCANCODE_3, Key::Three},
    {SDL_SCANCODE_4, Key::Four},
    {SDL_SCANCODE_5, Key::Five},
    {SDL_SCANCODE_6, Key::Six},
    {SDL_SCANCODE_7, Key::Seven},
    {SDL_SCANCODE_8, Key::Eight},
    {SDL_SCANCODE_9, Key::Nine},
    {SDL_SCANCODE_PERIOD, Key::Dot},
    {SDL_SCANCODE_MINUS, Key::Minus},
    {SDL_SCANCODE_EQUALS, Key::Plus},
    // App Maths : pavé numérique, parenthèses, puissance, boîte à outils.
    {SDL_SCANCODE_KP_PLUS, Key::Plus},
    {SDL_SCANCODE_KP_MINUS, Key::Minus},
    {SDL_SCANCODE_KP_MULTIPLY, Key::Multiplication},
    {SDL_SCANCODE_KP_DIVIDE, Key::Division},
    {SDL_SCANCODE_SLASH, Key::Division},
    {SDL_SCANCODE_KP_PERIOD, Key::Dot},
    {SDL_SCANCODE_LEFTBRACKET, Key::LeftParenthesis},
    {SDL_SCANCODE_RIGHTBRACKET, Key::RightParenthesis},
    {SDL_SCANCODE_F4, Key::Power},
    {SDL_SCANCODE_F5, Key::Square},
    {SDL_SCANCODE_TAB, Key::Toolbox},
    {SDL_SCANCODE_DELETE, Key::Backspace},
};

static void saveScreenshot(const char* path = "capture.bmp") {
  SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormatFrom(
      s_framebuffer, kScreenWidth, kScreenHeight, 16, kScreenWidth * 2, SDL_PIXELFORMAT_RGB565);
  if (!surface) return;
  if (SDL_SaveBMP(surface, path) == 0) printf("Capture enregistrée : %s\n", path);
  SDL_FreeSurface(surface);
}

// Mode script, pour tester sans intervention :
//   LW_SCRIPT="600:right 1200:shot:a.bmp 1500:ok 2600:shot:b.bmp 3000:quit"
// Chaque étape « ms:action » ; action = nom de touche (appui de 60 ms),
// shot:<fichier>, ou quit.
struct ScriptStep {
  uint32_t at;
  char action[64];
};

static constexpr int kMaxScriptSteps = 256;
static ScriptStep s_script[kMaxScriptSteps];
static int s_scriptCount = 0, s_scriptNext = 0;
static uint64_t s_scriptKeys = 0;
static uint32_t s_scriptRelease = 0;

static const struct {
  const char* name;
  Key key;
} kScriptKeys[] = {
    {"left", Key::Left}, {"right", Key::Right}, {"up", Key::Up},     {"down", Key::Down},
    {"ok", Key::OK},     {"exe", Key::Exe},     {"back", Key::Back}, {"home", Key::Home},
    {"onoff", Key::OnOff}, {"xnt", Key::XNT}, {"suppr", Key::Backspace},
    {"0", Key::Zero}, {"1", Key::One}, {"2", Key::Two}, {"3", Key::Three}, {"4", Key::Four},
    {"5", Key::Five}, {"6", Key::Six}, {"7", Key::Seven}, {"8", Key::Eight}, {"9", Key::Nine},
    {"plus", Key::Plus}, {"minus", Key::Minus}, {"mul", Key::Multiplication}, {"div", Key::Division},
    {"lparen", Key::LeftParenthesis}, {"rparen", Key::RightParenthesis}, {"pow", Key::Power},
    {"square", Key::Square}, {"dot", Key::Dot}, {"alpha", Key::Alpha}, {"shift", Key::Shift},
    {"toolbox", Key::Toolbox}, {"var", Key::Var}, {"exp", Key::Exp}, {"ln", Key::Ln}, {"log", Key::Log},
    {"imag", Key::Imaginary}, {"comma", Key::Comma}, {"sin", Key::Sine}, {"cos", Key::Cosine},
    {"tan", Key::Tangent}, {"pi", Key::Pi}, {"sqrt", Key::Sqrt}, {"ee", Key::EE}, {"ans", Key::Ans},
};

static void loadScript() {
  const char* script = getenv("LW_SCRIPT");
  while (script && *script && s_scriptCount < kMaxScriptSteps) {
    while (*script == ' ') script++;
    ScriptStep& step = s_script[s_scriptCount];
    char* end;
    step.at = (uint32_t)strtoul(script, &end, 10);
    if (end == script || *end != ':') break;
    script = end + 1;
    int n = 0;
    while (*script && *script != ' ' && n < 63) step.action[n++] = *script++;
    step.action[n] = 0;
    s_scriptCount++;
  }
}

// En mode script, le temps est virtuel : 16 ms par tour de boucle, quelle que
// soit la durée réelle. Les captures sont ainsi reproductibles.
static uint32_t s_virtualMs = 0;
static constexpr uint32_t kVirtualFrameMs = 16;

static bool scripted() { return s_scriptCount > 0; }

static void runScript() {
  if (!scripted()) return;
  s_virtualMs += kVirtualFrameMs;
  uint32_t now = s_virtualMs;
  if (s_scriptKeys && now >= s_scriptRelease) s_scriptKeys = 0;
  while (s_scriptNext < s_scriptCount && now >= s_script[s_scriptNext].at) {
    const char* action = s_script[s_scriptNext++].action;
    if (strncmp(action, "shot:", 5) == 0) {
      saveScreenshot(action + 5);
    } else if (strcmp(action, "quit") == 0) {
      s_quit = true;
    } else {
      for (const auto& k : kScriptKeys) {
        if (strcmp(action, k.name) == 0) {
          s_scriptKeys |= keyBit(k.key);
          s_scriptRelease = now + 60;
        }
      }
    }
  }
}

void init() {
  SDL_SetMainReady();
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    fprintf(stderr, "SDL_Init : %s\n", SDL_GetError());
    exit(1);
  }
  s_window = SDL_CreateWindow("LiteWorks — simulateur", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              kScreenWidth * kScale, kScreenHeight * kScale, SDL_WINDOW_RESIZABLE);
  s_renderer = SDL_CreateRenderer(s_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!s_renderer) s_renderer = SDL_CreateRenderer(s_window, -1, 0);
  SDL_RenderSetLogicalSize(s_renderer, kScreenWidth, kScreenHeight);
  s_texture = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, kScreenWidth,
                                kScreenHeight);
  loadScript();
  if (!scripted()) s_seed ^= SDL_GetTicks() * 2654435761u;
}

void prepareExit() {}

void shutdown() {
  SDL_DestroyTexture(s_texture);
  SDL_DestroyRenderer(s_renderer);
  SDL_DestroyWindow(s_window);
  SDL_Quit();
}

void pushRect(const Rect& rect, const Color* pixels) {
  s_pushedPixels += (uint64_t)rect.w * rect.h;
  for (int y = 0; y < rect.h; y++) {
    const Color* src = pixels + y * rect.w;
    Color* dst = s_framebuffer + (rect.y + y) * kScreenWidth + rect.x;
    for (int x = 0; x < rect.w; x++) dst[x] = src[x];
  }
}

void waitForVBlank() { s_frameBegin = SDL_GetPerformanceCounter(); }

// LW_STATS=1 : affiche chaque seconde le nombre d'images et le temps de rendu
// (de waitForVBlank à present, hors affichage de la fenêtre).
static void reportStats() {
  static bool enabled = getenv("LW_STATS") != nullptr;
  static uint32_t windowStart = 0, frames = 0;
  static double busyMs = 0;
  if (!enabled) return;
  busyMs += (double)(SDL_GetPerformanceCounter() - s_frameBegin) * 1000.0 / (double)SDL_GetPerformanceFrequency();
  frames++;
  uint32_t now = SDL_GetTicks();
  if (now - windowStart >= 1000) {
    printf("%u img/s, %.2f ms de rendu par image, %.0f %% de l'écran envoyé\n", frames, busyMs / frames,
           100.0 * (double)s_pushedPixels / ((double)frames * kScreenWidth * kScreenHeight));
    s_pushedPixels = 0;
    windowStart = now;
    frames = 0;
    busyMs = 0;
  }
}

void present() {
  reportStats();
  SDL_UpdateTexture(s_texture, nullptr, s_framebuffer, kScreenWidth * (int)sizeof(Color));
  SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
  SDL_RenderClear(s_renderer);
  if (backlight() > 0) {
    SDL_SetTextureColorMod(s_texture, backlight(), backlight(), backlight());
    SDL_RenderCopy(s_renderer, s_texture, nullptr, nullptr);
  }
  SDL_RenderPresent(s_renderer);
}

uint64_t keyboardState() {
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    if (event.type == SDL_QUIT) s_quit = true;
    if (event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.scancode == SDL_SCANCODE_F12) {
      saveScreenshot();
    }
  }
  runScript();
  const Uint8* keys = SDL_GetKeyboardState(nullptr);
  uint64_t state = s_scriptKeys;
  for (const KeyMapping& m : kMappings) {
    if (keys[m.scancode]) state |= keyBit(m.key);
  }
  return state;
}

bool quitRequested() { return s_quit; }

uint32_t millis() { return scripted() ? s_virtualMs : SDL_GetTicks(); }

void sleepMs(uint32_t ms) {
  if (!scripted()) SDL_Delay(ms);
}

uint32_t random() {
  s_seed ^= s_seed << 13;
  s_seed ^= s_seed >> 17;
  s_seed ^= s_seed << 5;
  return s_seed;
}

// Extinction simulée : l'appel « dure » 500 ms (temps virtuel en mode script),
// comme une vraie extinction. LW_SUSPEND_FAILS=1 simule un système qui
// n'éteint pas (retour immédiat), pour tester le repli.
static int s_suspendCount = 0;
bool displayResponds() { return true; }

void fillScreen(Color color) {
  for (int i = 0; i < kScreenWidth * kScreenHeight; i++) s_framebuffer[i] = color;
}

void systemSuspend() {
  s_suspendCount++;
  // LW_SUSPEND_KILLS=1 : le système « tue » l'app pendant l'extinction (comme
  // un retour au menu NumWorks) ; le lancement suivant doit le détecter.
  if (getenv("LW_SUSPEND_KILLS")) exit(0);
  bool fails = getenv("LW_SUSPEND_FAILS") != nullptr;
  if (getenv("LW_STATS")) printf("Extinction %s (%d)\n", fails ? "sans effet" : "réelle simulée", s_suspendCount);
  if (fails) return;
  if (scripted()) {
    s_virtualMs += 500;
  } else {
    SDL_Delay(500);
  }
}

// Rétroéclairage simulé : à 0, la fenêtre devient noire.
static uint8_t s_backlight = 255;
void setBacklight(uint8_t level) { s_backlight = level; }
uint8_t backlight() { return s_backlight; }

// Batterie simulée. Par défaut : 3,85 V stable. LW_BATTERY_SIM=1 : mesure
// bruitée comme sur la calculatrice (± 20 mV, creux de 120 mV toutes les 7 s),
// décharge lente pendant 30 s, puis branchée en charge (tension du chargeur)
// jusqu'à 90 s, puis charge terminée.
static bool batterySim() { return getenv("LW_BATTERY_SIM") != nullptr; }

float batteryVoltage() {
  if (!batterySim()) return 3.85f;
  float t = (float)millis() / 1000.0f;
  float noise = (float)((int)(random() % 41) - 20) / 1000.0f;
  float sag = ((int)t % 7 == 3) ? -0.12f : 0.0f;
  if (t < 30.0f) return 3.80f - t * 0.0005f + noise + sag;
  if (t < 90.0f) return 4.15f + noise;
  return 4.18f + noise * 0.5f;
}

bool batteryCharging() {
  float t = (float)millis() / 1000.0f;
  return batterySim() && t >= 30.0f && t < 90.0f;
}

bool usbPlugged() { return batterySim() && (float)millis() / 1000.0f >= 30.0f; }
bool lockHomeKey() { return true; }
bool enableBattery() { return true; }

int forcedExtensions() {
  const char* mask = getenv("LW_EXTENSIONS");
  return mask ? atoi(mask) : -1;
}

uint64_t extraExtensions() {
  const char* mask = getenv("LW_ENABLE_EXT");
  return mask ? strtoull(mask, nullptr, 10) : 0;
}

bool flatHome() { return getenv("LW_FLAT_HOME") != nullptr; }

// Premier lancement : affiché en usage normal ; dans les scénarios (LW_SCRIPT),
// seulement si LW_FIRSTRUN est défini (les anciens scénarios n'en tiennent
// pas compte).
bool firstRunAllowed() { return !scripted() || getenv("LW_FIRSTRUN") != nullptr; }

bool wallClockMs(int64_t& localEpochMs) {
  // LW_NO_WALLCLOCK=1 : se comporter comme la calculatrice (pas d'horloge).
  if (getenv("LW_NO_WALLCLOCK")) return false;
  // En mode script, heure fixe (mercredi 4 novembre 2026, 10:09:30) :
  // captures reproductibles.
  if (scripted()) {
    localEpochMs = (int64_t)20761 * 86400000 + (10 * 3600 + 9 * 60 + 30) * 1000 + s_virtualMs;
    return true;
  }
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  time_t seconds = tv.tv_sec;
  struct tm local;
  localtime_r(&seconds, &local);
  localEpochMs = ((int64_t)tv.tv_sec + local.tm_gmtoff) * 1000 + tv.tv_usec / 1000;
  return true;
}

// Espace de fichiers simulé : 32 Ko au format de la calculatrice, dans le
// fichier LW_STORAGE (sinon output/storage.bin), créé vide au besoin.
static uint8_t s_storage[32 * 1024];
static bool s_storageLoaded = false;

static const char* storagePath() {
  const char* path = getenv("LW_STORAGE");
  return path ? path : "output/storage.bin";
}

bool fileSpace(FileSpace& out) {
  if (!s_storageLoaded) {
    s_storageLoaded = true;
    FILE* f = fopen(storagePath(), "rb");
    size_t read = f ? fread(s_storage, 1, sizeof(s_storage), f) : 0;
    if (f) fclose(f);
    if (read != sizeof(s_storage)) {
      memset(s_storage, 0, sizeof(s_storage));
      const uint8_t magic[4] = {0xBA, 0xDD, 0x0B, 0xEE};
      memcpy(s_storage, magic, 4);
    }
  }
  out = FileSpace{s_storage, (uint32_t)sizeof(s_storage), 3};
  return true;
}

void fileSpaceChanged() {
  FILE* f = fopen(storagePath(), "wb");
  if (!f) return;
  fwrite(s_storage, 1, sizeof(s_storage), f);
  fclose(f);
}

// Fichier de thèmes : variable LW_THEMES, sinon output/themes.bin.
const uint8_t* externalData(size_t& size) {
  static uint8_t* data = nullptr;
  static size_t dataSize = 0;
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    const char* path = getenv("LW_THEMES");
    FILE* f = fopen(path ? path : "output/themes.bin", "rb");
    if (f) {
      fseek(f, 0, SEEK_END);
      long length = ftell(f);
      fseek(f, 0, SEEK_SET);
      data = (uint8_t*)malloc(length > 0 ? (size_t)length : 1);
      if (data && length > 0 && fread(data, 1, (size_t)length, f) == (size_t)length) dataSize = (size_t)length;
      fclose(f);
    }
    if (!dataSize) printf("Aucun fichier de thèmes (make themes) : thèmes intégrés seulement.\n");
  }
  size = dataSize;
  return dataSize ? data : nullptr;
}

}  // namespace lw::platform
