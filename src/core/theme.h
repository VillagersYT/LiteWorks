#pragma once

#include "core/color.h"
#include "core/font.h"
#include "ui/backdrop.h"

namespace lw {

class Library;

// Un thème complet. Les champs numériques sont des int pour être liés
// directement aux réglages de l'éditeur.
struct Theme {
  char name[20];
  Rgb bgTop, bgBottom;  // dégradé (ou voile appliqué sur l'image)
  Rgb accent, surface, text, textDim;
  Rgb glassTint;
  int wallpaper;     // -1 : aucune image, sinon index dans la bibliothèque
  int wallpaperDim;  // % de voile du dégradé sur l'image
  int blur;          // flou du verre, 0..8
  int glassOpacity;  // % d'opacité de la teinte du verre
  int radius;        // arrondi des panneaux, px
  int font;          // FontStyle (Pixel, Lisse, Points)
  int textShadow;    // 0 / 1
  int halos;         // 0 / 1
  int custom;        // 0 : intégré, 1 : fichier .ini, 2 : créé dans l'app
  int source;        // index d'origine (thèmes intégrés ou bibliothèque)
  int edited;        // modifié dans l'app : à sauvegarder
};

// Couleurs et réglages prêts à dessiner, issus du thème courant (ou d'un
// fondu entre deux thèmes).
struct Palette {
  Rgb bgTop, bgBottom;
  Color accent, surface, text, textDim, glassTint;
  uint8_t glassAlpha;  // opacité de la teinte du verre
  uint8_t halos;       // opacité des halos décoratifs
  float radius;
  FontStyle font;
  bool textShadow;
  BackdropSpec from, to;  // fond affiché : fondu de `from` vers `to`
  float fade;             // 1 = uniquement `to`
  const BlurCache* blur;  // fond flouté de `to`, pour le verre
};

class ThemeManager {
 public:
  static constexpr int kMaxThemes = 16;

  void init(const Library* library);

  int count() const { return m_count; }
  const Theme& theme(int index) const { return m_themes[clamp(index, 0, m_count - 1)]; }
  Theme& edit(int index) { return m_themes[clamp(index, 0, m_count - 1)]; }
  int index() const { return m_to; }

  void select(int index);  // fondu enchaîné vers ce thème
  void refresh();          // le thème courant vient d'être modifié
  int duplicate(int index);  // copie modifiable, -1 si plus de place
  void restore(int index);   // annule les modifications (thème intégré ou fichier)
  int add(const Theme& t);   // ajoute un thème perso, -1 si plus de place
  int find(const char* name, int custom) const;  // -1 si absent

  // Suppression : un thème perso disparaît ; un thème intégré ou fichier est
  // masqué (bit dans hiddenMask) et peut être restauré. Il en reste toujours un.
  bool remove(int index);
  void applyHidden(uint32_t mask);  // au chargement de la sauvegarde
  void restoreHidden();
  uint32_t hiddenMask() const { return m_hidden; }
  bool update(uint32_t dtMs);

  const Palette& palette() const { return m_palette; }
  const Library& library() const { return *m_library; }

 private:
  static constexpr float kFadeMs = 450.0f;

  BackdropSpec spec(const Theme& t) const;
  void rebuildBlur();  // flou (et teinte du verre) du thème affiché
  void resolve(float t);

  Theme m_themes[kMaxThemes];
  int m_count = 0;
  int m_from = 0, m_to = 0;
  float m_elapsed = 0;
  bool m_animating = false;
  Palette m_palette{};
  BlurCache m_blur;
  const Library* m_library = nullptr;
  uint32_t m_hidden = 0;
};

}  // namespace lw
