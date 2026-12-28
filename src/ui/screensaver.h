#pragma once

#include <stdint.h>

#include "core/canvas.h"
#include "core/clock.h"
#include "core/mathx.h"
#include "core/theme.h"

namespace lw {

// Réglages de l'écran de veille (Paramètres > Système > Écran de veille),
// sauvegardés dans liteworks.sav. Champs `int` (SettingItem).
struct ScreenSaverSettings {
  int delay = 3;        // index de kSaverDelays : 0 désactivé, 30 s, 1, 2, 5, 10 min
  int style = 0;        // 0 logo, 1 bulles, 2 horloge (seulement si l'Horloge est activée)
  int brightness = 30;  // lumière pendant la veille, en % de la lumière normale
  int offAfter = 2;     // index de kSaverOff : jamais, 5, 15, 30 min, puis écran noir
};

constexpr int kSaverDelayCount = 6;
constexpr int kSaverOffCount = 4;
extern const char* const kSaverDelayNames[kSaverDelayCount];
extern const char* const kSaverOffNames[kSaverOffCount];
extern const char* const kSaverStyleNames[3];
uint32_t saverDelayMs(int index);  // 0 : désactivé
uint32_t saverOffMs(int index);    // 0 : jamais

// Écran de veille : animation légère sur fond noir, lumière baissée en
// douceur ; au bout du délai « Éteindre après », écran noir, lumière coupée.
// N'importe quelle touche le quitte (la touche n'est pas transmise à l'app).
class ScreenSaver {
 public:
  void start(uint8_t backlight, uint32_t seed);
  void stop();  // rend la lumière d'avant
  bool active() const { return m_active; }
  uint8_t savedBacklight() const { return m_saved; }
  // Renvoie true s'il faut redessiner.
  bool update(uint32_t dtMs, const ScreenSaverSettings& s, bool showTime, const DateTime& now,
              const ClockSettings& clock);
  void draw(Canvas& c, const Palette& p, const ScreenSaverSettings& s, const DateTime& now,
            const ClockSettings& clock, bool showTime) const;

 private:
  static constexpr int kBubbles = 9;
  void setLight(uint8_t level);
  // Taille exacte de ce qui rebondit (logo + nom, ou heure + date) : le
  // rebond se fait sur les bords mêmes de l'écran.
  static void blockSize(const ScreenSaverSettings& s, bool showTime, const DateTime& now,
                        const ClockSettings& clock, float& w, float& h);

  bool m_active = false;
  bool m_dark = false;
  uint8_t m_saved = 255, m_level = 255;
  float m_ms = 0;
  float m_frameMs = 0;
  // Position flottante (horloge, logo) et sa vitesse, en px.
  float m_x = 0, m_y = 0, m_vx = 0, m_vy = 0;  // coin haut gauche du bloc
  float m_w = 0, m_h = 0;                       // taille du bloc
  float m_hue = 0;
  struct Bubble {
    float x, y, r, speed, phase;
  };
  Bubble m_bubbles[kBubbles];
  uint32_t m_seed = 1;
  float rand01();
};

}  // namespace lw
