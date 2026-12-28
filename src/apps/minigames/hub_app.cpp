#include "apps/minigames/hub_app.h"

#include "core/app_arena.h"
#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

uint32_t mgRandom() { return platform::random(); }

static const GameInfo kGames[] = {
    {"Sudoku", "Grilles générées, 3 niveaux, notes", 0x7C3AED, iconSudoku, 0, createSudoku},
    {"Morpion", "Contre l'ordi ou à deux", 0x6366F1, iconTicTacToe, 0, createTicTacToe},
    {"Blocs", "Rangez les pièces en lignes", 0x0EA5E9, iconBlocks, 1, createBlocks},
    {"Casse-briques", "Niveaux, bonus, record", 0xF97316, iconBreakout, 1, createBreakout},
    {"Pong", "Contre l'ordi ou à deux", 0x22C55E, iconPong, 1, createPong},
    {"Envol", "Un bouton, des tuyaux, du réflexe", 0x38BDF8, iconFly, 2, createFly},
    {"Esquive", "Trois voies, ça accélère", 0xEF4444, iconDodge, 2, createDodge},
    {"Solitaire", "Le Klondike, tirage 1 ou 3", 0x16A34A, iconSolitaire, 3, createSolitaire},
    {"Dames", "Règles internationales, 10x10 ou 8x8", 0xB45309, iconCheckers, 3, createCheckers},
    {"Bataille navale", "Coulez la flotte de l'ordi", 0x1D4ED8, iconNaval, 3, createNaval},
    {"Reversi", "Retournez les pions, 3 niveaux", 0x059669, iconReversi, 3, createReversi},
    {"Code secret", "Trouvez la combinaison en 10 essais", 0xDB2777, iconCode, 0, createCode},
    {"Taquin", "Remettez les tuiles dans l'ordre", 0xCA8A04, iconTaquin, 0, createTaquin},
    {"Pendu", "Devinez le mot lettre par lettre", 0x0891B2, iconPendu, 0, createPendu},
    {"Mémoire", "Retrouvez les paires", 0x9333EA, iconMemo, 2, createMemo},
    {"Astéro", "Pilotez, tirez, survivez", 0xE11D48, iconAstero, 1, createAstero},
};
static constexpr int kGameCount = (int)(sizeof(kGames) / sizeof(kGames[0]));
static_assert(kGameCount == MiniGameApp::kCount, "nombre de mini-jeux");


// --- Outils communs ---------------------------------------------------------

void MiniGame::drawMenuTitle(Canvas& c, const Palette&, float intro) const {
  const char* title = m_info->name;
  int scale = Canvas::textWidth(title, 4) <= 300 ? 4 : 3;
  c.drawTextCentered(title, 160, (int)(12 - (1.0f - intro) * 10), scale, toColor(m_info->tint), alpha(intro));
  c.drawTextCentered(title, 160, (int)(12 - (1.0f - intro) * 10) - 1, scale, mix(toColor(m_info->tint), 0xFFFF, 0.35f),
                     alpha(intro * 0.35f));
  m_info->icon(c, 160, 70, 40, alpha(intro));
}

void MiniGame::drawCard(Canvas& c, const Palette& p, float opacity, const char* title, const char* line1,
                        const char* line2, float cx, float cy) {
  if (opacity <= 0) return;
  float lift = (1.0f - easeOutCubic(opacity)) * 12.0f;
  float w = 216, h = 84, x = cx - w / 2, y = cy - h / 2 + lift;
  drawGlass(c, p, x, y, w, h, 16, opacity);
  c.fillRoundRect(x, y, w, h, 16, p.surface, alpha(opacity * 0.5f));
  c.strokeRoundRect(x, y, w, h, 16, 1.5f, p.accent, alpha(opacity * 0.85f));
  c.drawTextCentered(title, (int)cx, (int)(y + 12), 2, p.text, alpha(opacity));
  c.drawTextCentered(line1, (int)cx, (int)(y + 40), 1, p.accent, alpha(opacity));
  c.drawTextCentered(line2, (int)cx, (int)(y + 60), 1, p.textDim, alpha(opacity));
}

// --- Mini-jeu sur l'accueil ---------------------------------------------------

const GameInfo& MiniGameApp::info(int index) { return kGames[clamp(index, 0, kGameCount - 1)]; }

const char* MiniGameApp::defaultFolder() const {
  static const char* const kFolders[4] = {"Mini-jeux/Réflexion", "Mini-jeux/Arcade", "Mini-jeux/Adresse",
                                          "Mini-jeux/Cartes et plateau"};
  return kFolders[clamp(info(m_index).category, 0, 3)];
}

// Le jeu ouvert est construit dans la réserve commune des grosses apps
// (core/app_arena.h) : un seul à la fois, comme Maths, Échecs ou Python.
void MiniGameApp::enter(Shell& shell) {
  const GameInfo& g = info(m_index);
  m_game = g.create(AppArena::acquire(this));
  static_cast<MiniGame*>(m_game)->setup(&g, &shell.games().mini, &shell.games().mini2);
  m_done = false;
  m_game->embedIn(&m_done);
  m_game->enter(shell);
}

bool MiniGameApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  if (!game()) return false;
  bool r = m_game->update(shell, in, dtMs);
  if (m_done) {
    m_game = nullptr;
    finish(shell);
    return true;
  }
  return r;
}

void MiniGameApp::draw(Canvas& c, const Palette& p) const {
  if (game()) {
    m_game->draw(c, p);
  } else {
    drawBackdrop(c, p);
  }
}

}  // namespace lw
