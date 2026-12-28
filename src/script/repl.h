#pragma once

#include <stdint.h>

#include "script/compiler.h"
#include "script/vm.h"

namespace lw::script {

// Session de la console Python : compile chaque entrée dans le contexte des
// précédentes (variables et fonctions gardées) et l'exécute par tranches sur
// la machine virtuelle (partagée avec les plugins : un seul utilisateur à la
// fois, voir sharedVm()).
//
// Toute la mémoire de travail (image du bytecode, arbre syntaxique, état du
// compilateur) est dans une réserve fournie par l'appelant (kArenaSize octets),
// qui peut être partagée avec d'autres apps jamais ouvertes en même temps.
class ReplSession {
 public:
  static constexpr uint32_t kArenaSize = 9 * 1024;
  // Instructions au plus par entrée (au-delà : « Interrompu : trop long »).
  static constexpr uint32_t kEntryBudget = 3000000;

  enum class Status : uint8_t { Idle, Running, Done, Error };

  // Prépare une session vide (oublie tout). false : réserve trop petite.
  bool begin(void* arena, uint32_t size, Vm& vm, Console& console);
  void reset();
  bool ready() const { return m_vm != nullptr; }

  // Compile et lance l'entrée. Error : message dans error() ; Running : appeler
  // run() jusqu'à Done ou Error.
  Status submit(const char* source, int length);
  Status run(uint32_t slice);
  void interrupt();  // Retour pendant un calcul
  Status status() const { return m_status; }
  const char* error() const { return m_error; }

  // Mesures (tests, À propos).
  const Image& image() const { return m_image; }
  int nodeCapacity() const { return m_ws.nodeCapacity; }

 private:
  void finishRun();
  void setError(const char* prefix, const char* message, int line, int column, const char* function);

  Vm* m_vm = nullptr;
  Console* m_console = nullptr;
  Image m_image;
  Compiler::Workspace m_ws = {};
  Status m_status = Status::Idle;
  int m_entryLines = 1;  // lignes de l'entrée en cours
  char m_error[192] = {};
};

}  // namespace lw::script
