#pragma once

#include "core/canvas.h"
#include "core/input.h"
#include "core/mathx.h"
#include "core/theme.h"
#include "math/report.h"

namespace lw {

// Éditeur d'expression sur une ligne (app Maths) : texte en échelle 2,
// défilement horizontal qui garde le curseur visible, curseur clignotant.
// Le tampon suit la syntaxe de math/report.h ; à l'affichage, '*' devient
// « × », kLessEqual « ≤ », kGreaterEqual « ≥ ».
//
// Clavier : chiffres, '.', + - × ÷ ( ), x^y ('^'), x² ("^2"), x,n,t ('x'),
// Suppr efface, Shift+Suppr vide la ligne, ←→ déplacent le curseur. OK/EXE
// équilibre les parenthèses à la fin : ajoute les fermantes manquantes et retire
// les fermantes en trop. alpha : la touche suivante donne une lettre (disposition
// NumWorks) ; alpha deux fois : verrouillé.
// Boîte à outils : palette (par défaut = < > ≤ ≥ ; ←→ choisir, OK insérer,
// Retour fermer). Fonctions (setFunctions) : e^x → « e^( », ln → « ln( »,
// √ → « √( », sin → « sin( », cos → « cos( » ; Suppr efface la fonction entière.
class MathEditor {
 public:
  static constexpr int kScale = 2;
  static constexpr int kAdvance = 6 * kScale;  // font::kAdvance * kScale
  static constexpr int kMaxPalette = 8;

  struct PaletteEntry {
    const char* insert;  // texte inséré (tampon)
    const char* label;   // affiché
  };

  struct Result {
    bool redraw = false;
    bool submit = false;        // OK / EXE (palette fermée)
    bool consumedBack = false;  // Retour a fermé la palette
  };

  enum class AlphaMode : uint8_t { Off, Once, Locked };

  void setText(const char* text);  // curseur à la fin
  const char* text() const { return m_text; }
  int length() const { return m_length; }
  // Largeur de la case (px), pour le défilement.
  void setViewWidth(int width) { m_viewWidth = width; }
  // Ramène l'affichage au repos (curseur visible, défilement immédiat).
  void reset();

  Result update(const Input& in, uint32_t dtMs);

  AlphaMode alphaMode() const { return m_alpha; }
  // Lettre NumWorks associée à la touche enfoncée, ou 0 si aucune.
  // Partagé avec la recherche du catalogue pour garder un seul mapping.
  static char alphaLetter(const Input& in);
  bool paletteOpen() const { return m_paletteOpen; }
  // Palette de la boîte à outils (nullptr : = < > ≤ ≥). Les entrées restent
  // à la charge de l'appelant (tableaux constants).
  void setPalette(const PaletteEntry* entries, int count);
  void setPaletteEnabled(bool on);
  bool paletteEnabled() const { return m_paletteEnabled; }
  // Touches de fonctions (outils d'analyse).
  void setFunctions(bool on) { m_functions = on; }
  // Touche virgule : caractère inséré (0 : « . », séparateur décimal).
  void setComma(char c) { m_comma = c; }
  // Insère  au curseur (console : catalogue, historique) ; false si plein.
  bool insertText(const char* s);
  // Ouvre la boîte à outils (palette) comme la touche Boîte à outils.
  void openPalette();

  // Case de saisie. `placeholder` (échelle 1, texte secondaire) si vide.
  void draw(Canvas& c, const Palette& p, float x, float y, float w, float h, bool focused, float opacity,
            const char* placeholder = nullptr) const;
  // Palette de la boîte à outils, centrée en cx, sous `y`.
  void drawPalette(Canvas& c, const Palette& p, float cx, float y, float opacity) const;

 private:
  static constexpr uint32_t kBlinkMs = 530;

  bool insert(const char* s);
  void erase();
  void normalizeParentheses();
  bool handleChar(const Input& in);
  void follow(bool instant);  // défilement vers le curseur

  char m_text[math::kInputCapacity + 1] = {};
  int m_length = 0;
  int m_cursor = 0;
  int m_viewWidth = 260;
  Spring m_scroll, m_caret, m_shake;
  uint32_t m_blink = 0;
  AlphaMode m_alpha = AlphaMode::Off;
  bool m_paletteOpen = false;
  bool m_paletteEnabled = true;
  bool m_functions = false;
  char m_comma = 0;
  int m_paletteChoice = 0;
  const PaletteEntry* m_entries = nullptr;
  int m_paletteCount = 0;
  Spring m_palette, m_paletteCursor;
};

// Texte du tampon tel qu'affiché (UTF-8) : '*' → « × », ≤, ≥, √, ∞.
void mathDisplayText(const char* in, char* out, int outSize);

}  // namespace lw
