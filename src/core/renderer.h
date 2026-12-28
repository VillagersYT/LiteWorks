#pragma once

#include "core/canvas.h"

namespace lw {

// Tout ce qui sait se dessiner. draw() est appelé une fois par bande d'écran :
// il ne doit pas modifier d'état.
class Drawable {
 public:
  virtual void draw(Canvas& c) = 0;

 protected:
  ~Drawable() = default;
};

// Rendu par bandes horizontales : un tampon de quelques Ko au lieu d'un
// framebuffer complet de 150 Ko, trop gros pour la RAM d'une app externe.
//
// Seuls les morceaux d'écran qui ont changé sont envoyés à l'écran : chaque
// ligne est découpée en 4 segments dont on garde une empreinte d'une image à
// l'autre. L'envoi vers l'écran de la calculatrice étant lent, une horloge ou
// une liste dont seule une petite zone bouge s'affiche bien plus vite.
class Renderer {
 public:
  // 24 lignes : des bandes plus hautes (40) ne font gagner que < 1 % (mesuré)
  // pour 10 Ko de RAM en plus.
  static constexpr int kStripHeight = 24;
  static constexpr int kSegments = 4;
  static constexpr int kSegmentWidth = kScreenWidth / kSegments;

  void render(Drawable& scene, const Rect& dirty = kScreenRect);
  void invalidate() { m_valid = false; }  // prochaine image envoyée en entier

 private:
  void pushChanged(const Rect& strip, const Color* pixels);

  uint32_t m_hashes[kScreenHeight][kSegments];
  bool m_valid = false;
};

}  // namespace lw
