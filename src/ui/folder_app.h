#pragma once

#include "apps/app.h"
#include "core/mathx.h"

namespace lw {

// Dossier de l'accueil : sa tuile montre ses 4 premières apps en miniature ;
// ouvert, il présente son contenu en grille (apps et sous-dossiers) et
// accueille l'app choisie (Retour dans l'app = retour au dossier).
class FolderApp final : public App {
 public:
  static constexpr int kMaxItems = 32;

  void configure(const char* name, uint32_t color);
  void clear() { m_count = 0; }
  bool add(App* app);
  int count() const { return m_count; }
  App* item(int i) const { return m_items[i]; }

  const char* name() const override { return m_name; }
  const char* description() const override { return m_desc; }
  Color tint() const override { return toColor(m_color); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool blocksHome() const override { return inChild() && m_child->blocksHome(); }
  bool playing() const override { return inChild() && m_child->playing(); }
  void pause() override {
    if (inChild()) m_child->pause();
  }
  bool usesXnt() const override { return inChild() && m_child->usesXnt(); }

 private:
  static constexpr int kCols = 4;
  static constexpr int kTile = 56, kCellW = 76, kCellH = 82, kTop = 40;

  // Transitions entre la grille et l'app ouverte : zoom de la tuile, comme
  // sur l'accueil (mêmes durées, réglées par la vitesse des animations).
  enum class Phase : uint8_t { Grid, Opening, InChild, Closing };
  static constexpr float kOpenMs = 460.0f, kCloseMs = 420.0f;
  static constexpr float kOpenSplit = 0.55f, kCloseSplit = 0.35f;

  bool inChild() const { return m_child && !m_childDone && m_phase == Phase::InChild; }
  void openItem(Shell& shell, int index);
  void drawItem(Canvas& c, const Palette& p, int index, float x, float y) const;
  void drawGrid(Canvas& c, const Palette& p) const;
  void drawZoom(Canvas& c, float zoom) const;
  RectF tileRect(int index) const;

  const char* m_name = "";
  uint32_t m_color = 0x64748B;
  char m_desc[24] = {};
  App* m_items[kMaxItems];
  int m_count = 0;
  int m_selected = 0;
  float m_stateMs = 0, m_time = 0;
  int m_labelSel = -1;    // tuile dont le nom défile
  float m_labelMs = 0;    // depuis sa sélection
  Spring m_scroll, m_selX, m_selY;
  App* m_child = nullptr;
  bool m_childDone = false;
  Phase m_phase = Phase::Grid;
  float m_phaseMs = 0;
  float m_animScale = 1.0f;
  int m_openIndex = 0;
};

}  // namespace lw
