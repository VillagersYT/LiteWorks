#pragma once

#include "apps/app.h"
#include "core/app_arena.h"

namespace lw {

// Tuile d'une grosse app dont l'état vit dans la réserve commune (AppArena) :
// la tuile (nom, icône, dossier) existe toujours, l'app elle-même n'est
// construite dans la réserve qu'à l'ouverture. Elle y reste, intacte, tant
// qu'aucune autre app ne prend la réserve : rouvrir l'app retrouve alors son
// état ; sinon elle est reconstruite (état neuf, ses données sauvegardées
// sont relues par son enter()).
class ArenaApp final : public App {
 public:
  using IconFn = void (*)(Canvas& c, float cx, float cy, float size, uint8_t alpha);
  struct Info {
    const char* name;
    const char* description;
    uint32_t tint;  // RGB 24 bits
    IconFn icon;
    const char* folder;  // dossier par défaut (nullptr : accueil)
    // Construit l'app au début de la réserve (AppArena::size() octets).
    App* (*create)(void* arena);
  };

  explicit ArenaApp(const Info& info) : m_info(info) {}

  const char* name() const override { return m_info.name; }
  const char* description() const override { return m_info.description; }
  Color tint() const override { return toColor(m_info.tint); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override {
    m_info.icon(c, cx, cy, size, alpha);
  }
  const char* defaultFolder() const override { return m_info.folder; }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool playing() const override { return live() && m_app->playing(); }
  void pause() override {
    if (live()) m_app->pause();
  }
  bool blocksHome() const override { return live() && m_app->blocksHome(); }
  bool usesXnt() const override { return live() && m_app->usesXnt(); }

 private:
  // L'app, si elle est encore dans la réserve.
  bool live() const { return m_app && AppArena::owns(this); }

  const Info& m_info;
  App* m_app = nullptr;
  bool m_done = false;
};

}  // namespace lw
