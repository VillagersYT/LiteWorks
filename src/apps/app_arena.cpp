#include "core/app_arena.h"

#include "apps/chess_app.h"
#include "apps/maths_app.h"
#include "apps/flashcards_app.h"
#include "apps/notes_app.h"
#include "apps/minigames/mg_common.h"
#include "apps/python_app.h"
#include "script/vm.h"

namespace lw {

// Taille de la réserve : celle du plus gros de ses utilisateurs (jamais deux
// en même temps). Ajouter ici tout nouvel utilisateur.
static constexpr uint32_t maxOf(uint32_t a, uint32_t b) { return a > b ? a : b; }
static constexpr uint32_t kArenaBytes =
    maxOf(maxOf(maxOf(sizeof(MathsApp), sizeof(ChessApp)), maxOf(sizeof(NotesApp), sizeof(FlashcardsApp))),
          maxOf(maxOf((uint32_t)kMiniGameArena, sizeof(script::Vm)), kPythonArenaFootprint));
static constexpr uint32_t kArenaSize = (kArenaBytes + 7) & ~7u;

alignas(8) static unsigned char s_storage[kArenaSize];
const void* AppArena::s_owner = nullptr;

uint32_t AppArena::size() { return kArenaSize; }

void* AppArena::base() { return s_storage; }

void* AppArena::acquire(const void* owner) {
  s_owner = owner;
  return s_storage;
}

}  // namespace lw
