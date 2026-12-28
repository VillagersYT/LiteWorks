#pragma once

#include "apps/app.h"
#include "core/library.h"
#include "core/mathx.h"
#include "ui/settings_list.h"

namespace lw {

// Choix, création et édition des thèmes. L'éditeur règle tout en direct
// (image, voile, dégradé, verre, couleurs, police, ombre) ; « Exporter »
// affiche le .ini à recopier pour garder le thème (l'API ne permet pas
// d'écrire de fichier).
class ThemesApp final : public App {
 public:
  const char* name() const override { return "Thèmes"; }
  const char* description() const override { return "Créer et régler ses thèmes"; }
  Color tint() const override { return toColor(0x8E5BFF); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  enum class Screen : uint8_t { List, Editor, Export };
  enum Action { kDuplicate = 1, kExport = 2, kRestore = 3 };
  static constexpr int kMaxItems = 28;
  static constexpr int kMaxExportLines = 24;

  bool updateList(Shell& shell, const Input& in, uint32_t dtMs);
  bool updateEditor(Shell& shell, const Input& in, uint32_t dtMs);
  void openEditor(Shell& shell, int index);
  void buildExport(const Theme& t);
  void drawList(Canvas& c, const Palette& p) const;
  void drawEditor(Canvas& c, const Palette& p) const;
  void drawExport(Canvas& c, const Palette& p) const;
  void drawSwatch(Canvas& c, const Theme& t, float x, float y, uint8_t a) const;
  void drawDeleteConfirm(Canvas& c, const Palette& p) const;

  const ThemeManager* m_themes = nullptr;
  Screen m_screen = Screen::List;
  float m_screenTime = 0;

  // Liste
  int m_cursor = 0;
  Spring m_highlight, m_scroll;
  float m_elapsed = 0;
  bool m_deleteOpen = false;  // fenêtre « Supprimer ce thème ? »
  int m_deleteChoice = 0;     // 0 Annuler, 1 Supprimer
  Spring m_deleteAnim;

  // Éditeur
  int m_editing = 0;
  int m_wallChoice = 0;
  const char* m_wallOptions[Library::kMaxWallpapers + 1];
  SettingItem m_items[kMaxItems];
  SettingsList m_list;

  // Export
  char m_exportText[1024];
  const char* m_exportLines[kMaxExportLines];
  int m_exportCount = 0;
};

}  // namespace lw
