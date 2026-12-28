#pragma once

#include "core/canvas.h"

namespace lw {

struct Palette;

// Ce qui compose le fond : un dégradé et, éventuellement, une image 320x240
// (core/wallpaper.h) sur laquelle le dégradé est posé en voile (`dim` %).
struct BackdropSpec {
  Rgb top, bottom;
  const uint8_t* wallpaper;  // pixels de l'image dans le format `format`
  int dim;
  const Color* baked;  // image brute déjà voilée (simple copie), si disponible
  uint8_t format;      // ImageFormat de `wallpaper`
};

void backdropRow(const BackdropSpec& spec, int y, int x0, int x1, Color* out);
// Rectangle [x0, x1) x [y0, y1) (`stride` pixels par ligne de `out`) : les
// images BC1 sont décodées par lignes de blocs, palette calculée une fois.
void backdropArea(const BackdropSpec& spec, int x0, int y0, int x1, int y1, Color* out, int stride);

// Version réduite (64x48) et floutée du fond, agrandie avec lissage bilinéaire
// à l'affichage : un vrai verre dépoli pour 9 Ko de RAM.
class BlurCache {
 public:
  static constexpr int kFactor = 5;
  static constexpr int kW = kScreenWidth / kFactor, kH = kScreenHeight / kFactor;

  // tint / tintAlpha : teinte du verre, appliquée une fois ici (sur l'image
  // réduite) plutôt qu'à chaque pixel de chaque panneau.
  void build(const BackdropSpec& spec, int radius, Rgb tint, uint8_t tintAlpha);
  void row(int y, int x0, int x1, Color* out) const;
  bool tinted() const { return m_radius > 0; }  // sinon : teinte à appliquer à l'affichage

 private:
  uint8_t m_pixels[kW * kH * 3];
  // Par colonne d'écran : colonne réduite de gauche et fraction (sur 256).
  uint8_t m_column[kScreenWidth];
  uint8_t m_fraction[kScreenWidth];
  int m_radius = 0;
  BackdropSpec m_spec{};
};

// Fond commun : image ou dégradé du thème, halos décoratifs.
void drawBackdrop(Canvas& c, const Palette& p);

// Panneau en verre dépoli : fond flouté, teinté, liseré clair.
// radius < 0 : arrondi du thème. opacity module tout le panneau.
void drawGlass(Canvas& c, const Palette& p, float x, float y, float w, float h, float radius = -1,
               float opacity = 1.0f);

}  // namespace lw
