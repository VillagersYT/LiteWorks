#pragma once

#include "apps/minigames/mg_common.h"
#include "core/app_arena.h"

namespace lw {

// Un mini-jeu vu de l'accueil : une app légère (nom, icône, dossier par
// défaut) qui construit le vrai jeu à son ouverture dans la réserve commune
// des grosses apps (core/app_arena.h). Un seul mini-jeu en mémoire à la fois.
class MiniGameApp final : public App {
 public:
  static constexpr int kCount = 16;
  // Les 16 mini-jeux, dans l'ordre de main.cpp.
  static const GameInfo& info(int index);

  explicit MiniGameApp(int index) : m_index(index) {}

  const char* name() const override { return info(m_index).name; }
  const char* description() const override { return info(m_index).description; }
  Color tint() const override { return toColor(info(m_index).tint); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override {
    info(m_index).icon(c, cx, cy, size, alpha);
  }
  const char* defaultFolder() const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  bool blocksHome() const override { return game() && !m_done && m_game->blocksHome(); }
  bool playing() const override { return game() && !m_done && m_game->playing(); }
  void pause() override {
    if (game() && !m_done) m_game->pause();
  }
  bool usesXnt() const override { return game() && !m_done && m_game->usesXnt(); }

 private:
  // Le jeu, s'il est encore dans la réserve commune (sinon une autre app l'a prise).
  App* game() const { return AppArena::owns(this) ? m_game : nullptr; }

  int m_index;
  App* m_game = nullptr;
  bool m_done = false;
};

}  // namespace lw
