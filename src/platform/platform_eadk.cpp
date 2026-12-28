// Backend calculatrice : API EADK des applications externes NumWorks.
// eadk.h est fourni par nwlink (voir `nwlink eadk-cflags` dans le Makefile).

extern "C" {
#include <eadk.h>
}

#include "platform/platform.h"

extern const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "LiteWorks";
extern const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;

// Requis par les classes à méthodes virtuelles pures, sans libstdc++.
extern "C" void __cxa_pure_virtual() {
  for (;;) {
  }
}

namespace lw::platform {

void init() {}
void shutdown() {}

void pushRect(const Rect& rect, const Color* pixels) {
  eadk_rect_t r = {(uint16_t)rect.x, (uint16_t)rect.y, (uint16_t)rect.w, (uint16_t)rect.h};
  eadk_display_push_rect(r, pixels);
}

void waitForVBlank() { eadk_display_wait_for_vblank(); }
void present() {}

uint64_t keyboardState() { return eadk_keyboard_scan(); }
bool quitRequested() { return false; }

uint32_t millis() { return (uint32_t)eadk_timing_millis(); }
void sleepMs(uint32_t ms) { eadk_timing_msleep(ms); }
uint32_t random() { return eadk_random(); }

// Demander un événement au système lui fait traiter l'appui sur ON/OFF en
// attente : il éteint vraiment la calculatrice, puis, au rallumage, rend la
// main à l'app (sans revenir au menu, puisque l'app ne « bloque » pas).
void prepareExit() {
  // 1. Relâchement de toutes les touches (au plus 3 s).
  uint32_t start = eadk_timing_millis();
  while (eadk_keyboard_scan() != 0 && eadk_timing_millis() - start < 3000) eadk_timing_msleep(10);
  // 2. File d'événements du système : les appuis faits pendant LiteWorks y
  //    sont encore (dont le OK qui a validé « Quitter »). Le menu NumWorks
  //    les lirait au retour et rouvrirait l'app sélectionnée : LiteWorks.
  //    On vide tout, touches simples ET combinées (Shift, Alpha : codes
  //    54..157), jusqu'à « aucun événement » (événements spéciaux, >= 216 :
  //    None, Timer...), en deux passes séparées par une courte pause pour
  //    attraper ce que l'interruption clavier ajouterait encore.
  for (int pass = 0; pass < 3; pass++) {
    for (int i = 0; i < 512; i++) {
      int32_t timeout = 0;
      eadk_event_t e = eadk_event_get(&timeout);
      if (e >= 216) break;
    }
    eadk_timing_msleep(40);
  }
}

// Motif de 16 pixels envoyé puis relu (bas à droite de l'écran). Juste après
// le rallumage, l'écran peut ne pas encore suivre : la relecture diffère.
bool displayResponds() {
  static const eadk_color_t kPattern[16] = {0xF800, 0x07E0, 0x001F, 0xFFE0, 0x07FF, 0xF81F, 0x8410, 0x4208,
                                            0xC618, 0x2104, 0xA000, 0x0500, 0x0014, 0xE71C, 0x39E7, 0x7BEF};
  eadk_rect_t r = {304, 239, 16, 1};
  eadk_display_push_rect(r, kPattern);
  eadk_color_t back[16] = {};
  eadk_display_pull_rect(r, back);
  for (int i = 0; i < 16; i++) {
    // Tolérance sur le bit faible de chaque composante (relecture en 18 bits).
    if ((back[i] & 0xF7DE) != (kPattern[i] & 0xF7DE)) return false;
  }
  return true;
}

void fillScreen(Color color) {
  eadk_rect_t r = {0, 0, (uint16_t)kScreenWidth, (uint16_t)kScreenHeight};
  eadk_display_push_rect_uniform(r, color);
}

void systemSuspend() {
  int32_t timeout = 0;
  eadk_event_get(&timeout);
}

void setBacklight(uint8_t level) { eadk_backlight_set_brightness(level); }
uint8_t backlight() { return eadk_backlight_brightness(); }

// --- Appels directs au noyau ---------------------------------------------
// Numéros des appels système (svcall.h d'Epsilon, identiques de la v23 à la
// v26) : 3 batterie en charge, 5 tension, 8 / 14 point de retour présent /
// retiré. Les fonctions batterie d'eadk.h ne sont pas exportées par le
// firmware ; l'app de test matériel de NumWorks retire elle-même le point de
// retour HOME (CheckpointType::Home = 0).

static bool svcHasHomeCheckpoint() {
  uint32_t result;
  asm volatile("mov r0, #0\n svc 8\n mov %0, r0" : "=r"(result) : : "r0", "r1", "r2", "r3", "memory");
  return (result & 0xFF) != 0;
}

static void svcUnsetHomeCheckpoint() {
  asm volatile("mov r0, #0\n svc 14" : : : "r0", "r1", "r2", "r3", "memory");
}

static float svcBatteryVoltage() {
  uint32_t bits;
  asm volatile("svc 5\n vmov %0, s0" : "=r"(bits) : : "r0", "r1", "r2", "r3", "s0", "memory");
  float v;
  __builtin_memcpy(&v, &bits, sizeof(v));
  return v;
}

static bool svcBatteryCharging() {
  uint32_t result;
  asm volatile("svc 3\n mov %0, r0" : "=r"(result) : : "r0", "r1", "r2", "r3", "memory");
  return (result & 0xFF) != 0;
}

bool lockHomeKey() {
  if (svcHasHomeCheckpoint()) svcUnsetHomeCheckpoint();
  return !svcHasHomeCheckpoint();
}

static bool s_battery = false;

bool enableBattery() {
  float v = svcBatteryVoltage();
  s_battery = v > 2.5f && v < 5.0f;
  if (s_battery) {
    usbPlugged();  // essayé ici aussi, sous la même surveillance
    batteryCharging();
  }
  return s_battery;
}

float batteryVoltage() { return s_battery ? svcBatteryVoltage() : -1.0f; }

// Appel 52 : USB branché (svcall.h, identique de la v23 à la v26).
bool usbPlugged() {
  if (!s_battery) return false;
  uint32_t result;
  asm volatile("svc 52\n mov %0, r0" : "=r"(result) : : "r0", "r1", "r2", "r3", "memory");
  return (result & 0xFF) != 0;
}

bool batteryCharging() { return s_battery && svcBatteryCharging(); }

bool wallClockMs(int64_t&) { return false; }  // pas d'horloge temps réel dans EADK

int forcedExtensions() { return -1; }
uint64_t extraExtensions() { return 0; }
bool flatHome() { return false; }
bool firstRunAllowed() { return true; }

const uint8_t* externalData(size_t& size) {
  size = eadk_external_data_size;
  return (const uint8_t*)eadk_external_data;
}

// --- Espace de fichiers ---------------------------------------------------
// Méthode de NumWorks Extapp Storage (Yaya-Cout, BSD / MIT) : l'en-tête
// « userland » du système indique l'adresse et la taille du stockage. Ici,
// chaque adresse est vérifiée (zone plausible, signature) avant d'être lue.

static constexpr uint32_t kUserlandMagic = 0xDEC0EDFE;  // octets FE ED C0 DE
static constexpr uint32_t kStorageMagic = 0xEE0BDDBA;   // octets BA DD 0B EE

static uint32_t read32(uint32_t address) { return *(volatile const uint32_t*)address; }

static bool inFlash(uint32_t a) {
  return (a >= 0x08000000 && a < 0x08200000) || (a >= 0x90000000 && a < 0x91000000);
}

static bool inRam(int model, uint32_t a, uint32_t size) {
  uint32_t lo = model == 1 ? 0x20000000 : 0x24000000;
  uint32_t hi = model == 1 ? 0x20040000 : 0x24080000;
  return a >= lo && size <= hi - lo && a <= hi - size;
}

static int detectModel() {
  uint32_t probe;
  uint32_t sp = (uint32_t)(uintptr_t)&probe;
  if (sp >= 0x20000000 && sp < 0x20040000) return 1;
  if (sp >= 0x24000000 && sp < 0x24050000) return 2;
  return 0;
}

static uint32_t findUserland(int model) {
  uint32_t vector = read32(model == 1 ? 0x20000004 : 0x24000004);
  static const uint32_t kOffsets[2] = {0x20000, 0x10000};
  for (int i = 0; i < (model == 1 ? 2 : 1); i++) {
    uint32_t candidate = vector + kOffsets[i] - 0x8;
    if (inFlash(candidate) && read32(candidate) == kUserlandMagic) return candidate;
  }
  return 0;
}

bool fileSpace(FileSpace& out) {
  out = FileSpace{nullptr, 0, detectModel()};
  if (out.model == 0) return false;
  uint32_t userland = findUserland(out.model);
  if (!userland) return false;
  uint32_t address = read32(userland + 0xC), size = read32(userland + 0x10);
  if (size < 1024 || !inRam(out.model, address, size) || read32(address) != kStorageMagic) return false;
  out.base = (uint8_t*)address;
  out.size = size;
  return true;
}

void fileSpaceChanged() {}

}  // namespace lw::platform
