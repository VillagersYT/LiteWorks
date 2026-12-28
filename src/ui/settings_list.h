#pragma once

#include "core/canvas.h"
#include "core/input.h"
#include "core/mathx.h"
#include "core/theme.h"

namespace lw {

// Une ligne de réglage, liée directement à la variable qu'elle modifie.
struct SettingItem {
  enum class Kind : uint8_t { Header, Choice, Toggle, Slider, Color, Action };

  Kind kind = Kind::Header;
  const char* label = "";
  int* value = nullptr;  // Choice, Toggle, Slider
  Rgb* color = nullptr;  // Color
  const char* const* options = nullptr;
  int optionCount = 0;
  int min = 0, max = 0, step = 1;
  const char* suffix = nullptr;
  int action = 0;

  static SettingItem header(const char* label);
  static SettingItem choice(const char* label, int* value, const char* const* options, int count);
  static SettingItem toggle(const char* label, int* value);
  static SettingItem slider(const char* label, int* value, int min, int max, int step, const char* suffix = nullptr);
  static SettingItem colorPicker(const char* label, Rgb* color);
  static SettingItem button(const char* label, int action);
};

// Liste de réglages défilante : ↑↓ choisir, ←→ ajuster, OK basculer / ouvrir.
// Les couleurs s'éditent dans un panneau Teinte / Saturation / Luminosité.
class SettingsList {
 public:
  struct Result {
    bool redraw = false;
    bool changed = false;       // une valeur a été modifiée
    bool consumedBack = false;  // Retour a fermé le panneau couleur
    int action = 0;             // bouton activé
  };

  void setItems(const SettingItem* items, int count, bool keepCursor = false);
  void setViewport(int top, int bottom) {
    m_top = top;
    m_bottom = bottom;
  }
  Result update(const Input& in, uint32_t dtMs);
  void draw(Canvas& c, const Palette& p, float opacity = 1.0f) const;

 private:
  static constexpr int kRowHeight = 24;

  bool selectable(int index) const;
  void moveCursor(int direction);
  bool adjust(int direction);
  void scrollToCursor(bool instant);
  void drawRow(Canvas& c, const Palette& p, int index, float y, uint8_t a) const;
  void drawColorPanel(Canvas& c, const Palette& p, float opacity) const;

  const SettingItem* m_items = nullptr;
  int m_count = 0;
  int m_cursor = 0;
  int m_top = 40, m_bottom = 236;
  Spring m_scroll, m_highlight, m_panel;
  // Interrupteur basculé en dernier : le bouton glisse (ressort léger).
  Spring m_knob;
  int m_knobIndex = -1;
  bool m_colorOpen = false;
  int m_channel = 0;
  Hsv m_hsv{0, 0, 0};
};

}  // namespace lw
