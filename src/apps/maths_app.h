#pragma once

#include "apps/app.h"
#include "apps/arena_app.h"
#include "apps/maths_console.h"
#include "math/report.h"
#include "ui/math_editor.h"
#include "ui/settings_list.h"

namespace lw {

// Maths : outils de calcul pas à pas (moteur dans src/math/). Menu des
// outils → saisie (éditeur d'expression) → compte rendu défilant, avec
// tableaux de signes et de variations dessinés.
//
// Vit dans la réserve commune des grosses apps (tuile ArenaApp, kTile) : si
// une autre la prend, l'app est reconstruite à la prochaine ouverture (menu,
// saisies des outils et dernier compte rendu oubliés). L'historique de la
// console et « ans » sont gardés hors de la réserve (MathsConsole::History).
class MathsApp final : public App {
 public:
  static const ArenaApp::Info kTile;
  static void icon(Canvas& c, float cx, float cy, float size, uint8_t alpha);

  const char* name() const override { return kTile.name; }
  const char* description() const override { return kTile.description; }
  Color tint() const override { return toColor(kTile.tint); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override {
    icon(c, cx, cy, size, alpha);
  }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool usesXnt() const override { return m_screen == Screen::Input || m_screen == Screen::Console; }

 private:
  enum class Screen : uint8_t { Menu, Input, Result, Console };
  static constexpr int kConsoleAction = 100;  // entrée « Console » du menu
  static constexpr int kToolCount = (int)math::Tool::kCount;
  static constexpr int kPercentModes = (int)math::PercentMode::kCount;
  static constexpr int kMenuItems = 27;
  // Champs 2 et 3 des outils à plusieurs champs (phases 2 à 4).
  static constexpr int kExtraFields = 2 * (kToolCount - (int)math::Tool::Derivative);

  // Compte rendu mis en page : une ligne de texte repliée, ou un tableau.
  struct Line {
    uint8_t item;    // élément du Report (kTruncatedItem : note « tronqué »)
    uint8_t scale;   // 1 ou 2
    uint8_t indent;  // px
    uint8_t length;  // octets
    uint16_t start;  // octet de début dans le texte de l'élément
    int16_t y;       // haut de la ligne, dans le contenu
  };
  struct Block {
    int16_t y, h;  // cadre de l'élément (résultat, erreur, tableau)
  };
  static constexpr int kMaxLines = 200;
  static constexpr uint8_t kTruncatedItem = 255;

  void openMenu(bool keepCursor);
  void openInput(math::Tool tool);
  void openConsole();
  void compute();
  void layout();
  int wrap(uint8_t item, const char* text, int y, int width, int scale, int indent, int lineHeight);
  float maxScroll() const;
  bool updateInput(Shell& shell, const Input& in, uint32_t dtMs);
  bool updateResult(const Input& in, uint32_t dtMs);
  void drawInput(Canvas& c, const Palette& p, float o) const;
  void drawPercentInput(Canvas& c, const Palette& p, float o) const;
  void drawFieldsInput(Canvas& c, const Palette& p, float o) const;
  // Outils d'analyse à plusieurs champs : champ 0 = m_editors[outil].
  bool isMulti() const;
  int fieldCount() const;
  MathEditor& field(int i);
  const MathEditor& field(int i) const;
  void configureEditors();
  void drawResult(Canvas& c, const Palette& p, float o) const;
  void drawSignTable(Canvas& c, const Palette& p, const math::SignTable& t, int y, uint8_t a) const;
  void drawVarTable(Canvas& c, const Palette& p, const math::VariationTable& t, int y, uint8_t a) const;
  void drawTitle(Canvas& c, const Palette& p, const char* title, uint8_t a) const;

  Screen m_screen = Screen::Menu;
  float m_screenTime = 0;
  math::Tool m_tool = math::Tool::Expand;

  SettingItem m_menuItems[kMenuItems];
  int m_menuCount = 0;
  SettingsList m_menu;
  bool m_menuReady = false;

  // Saisies gardées en mémoire (une par outil, deux champs pour les %).
  MathEditor m_editors[kToolCount];
  MathEditor m_fields[2];
  MathEditor m_extra[kExtraFields];
  int m_percentMode = 0;
  int m_focus = 1;       // pourcentages : 0 type de calcul, 1-2 champs
  int m_fieldFocus = 0;  // outils à plusieurs champs

  math::Report m_report;
  Line m_lines[kMaxLines];
  int m_lineCount = 0;
  Block m_blocks[math::Report::kMaxItems + 1];
  int m_contentHeight = 0;
  Spring m_scroll;

  // Console (style KhiCAS) ; ses étapes s'affichent dans l'écran Result.
  MathsConsole m_console;
  bool m_fromConsole = false;
  char m_stepsTitle[160] = {};
};

}  // namespace lw
