#pragma once

#include <stddef.h>
#include <stdint.h>

#include "script/bytecode.h"
#include "script/display_list.h"

namespace lw {
class Input;
struct Palette;
}

namespace lw::script {

// Ce que LiteWorks prête au script pendant une exécution.
struct Host {
  const Input* input;
  const Palette* palette;
  int32_t* store;  // kStoreSlots entiers sauvegardés
};

enum class Type : uint8_t { Undefined = 0, None, Bool, Int, Float, StrConst, Str, List };

// Sortie de la console Python (print, valeur des expressions, help).
class Console {
 public:
  virtual void write(const char* text, int length) {
    (void)text;
    (void)length;
  }

 protected:
  ~Console() = default;
};

struct Value {
  Type type;
  union {
    int32_t i;
    float f;
    uint32_t ref;  // StrConst : numéro de texte ; Str / List : position dans le tas
  };
};

// Machine virtuelle LiteScript. Tout est en mémoire statique (une seule
// instance, un plugin à la fois) et chaque accès est vérifié : un plugin
// défectueux ou un bytecode abîmé produit une erreur, jamais un plantage.
// Budget d'instructions par appel : une boucle infinie devient une erreur.
//
// Aucun constructeur (objet global sans init_array) : load() initialise tout.
class Vm {
 public:
  static constexpr int kStackSize = 160;
  static constexpr int kMaxGlobals = 128;
  static constexpr int kMaxFrames = 40;
  static constexpr int kMaxLocals = 64;
  static constexpr int kHeapSize = 5120;
  static constexpr int kStoreSlots = 8;
  static constexpr uint32_t kInitBudget = 200000;
  static constexpr uint32_t kUpdateBudget = 20000;
  static constexpr int kMaxListLength = 1024;
  static constexpr int kErrorSize = 96;

  // Vérifie l'en-tête et les tables ; false (avec message) si invalide.
  bool load(const uint8_t* code, uint32_t size);

  // --- Console Python (src/apps/python_app) -------------------------------
  // Recharge une image (complétée depuis) en gardant les globales et le tas.
  bool reload(const uint8_t* code, uint32_t size);
  // Mode console : fonctions intégrées de la console (numéros >= 64), calculs
  // en double précision pour sin, cos, ** ..., entiers trop grands -> décimaux.
  // load() le désactive (plugins).
  void setConsole(Console* console) { m_console = console; }
  bool consoleMode() const { return m_console != nullptr; }
  // Exécution par tranches : startCall puis resume(nb d'instructions) jusqu'à
  // ce qu'il renvoie autre chose que 1 (0 : fini, -1 : erreur).
  bool startCall(uint16_t function, uint32_t budget);
  int resume(uint32_t slice);
  // Arrête l'exécution en cours avec ce message.
  void interrupt(const char* message) { fail(message); }
  void setGlobal(int i, const Value& v) {
    if (i >= 0 && i < kMaxGlobals) m_globals[i] = v;
  }
  const Value& global(int i) const { return m_globals[i]; }
  // Position (dans le code) de l'instruction fautive ; 0xFFFFFFFF : inconnue.
  uint32_t errorPc() const { return m_errorPc; }
  // Texte d'une valeur (repr : textes entre guillemets).
  int format(const Value& v, char* out, int capacity, bool repr);

  // Programme principal (une fois).
  bool runInit(const Host& host);
  bool hasUpdate() const { return m_update != kNoFunction; }
  bool hasOnBack() const { return m_onBack != kNoFunction; }
  bool callUpdate(const Host& host, uint32_t dtMs);
  // stay : on_back a renvoyé une valeur vraie (le plugin gère Retour).
  bool callOnBack(const Host& host, bool& stay);

  bool failed() const { return m_failed; }
  const char* error() const { return m_error; }
  int errorLine() const { return m_errorLine; }  // 0 : inconnue
  bool exitRequested() const { return m_exit; }

  DisplayList& display() { return m_display; }
  const DisplayList& display() const { return m_display; }

  // Mesures pour les tests.
  int heapUsed() const { return (int)m_heapTop; }

 private:
  struct Frame {
    uint32_t returnPc;
    uint16_t function;
    uint16_t base;   // premier emplacement des locales dans la pile
    uint8_t locals;  // nombre de locales (paramètres compris)
  };
  struct Function {
    uint32_t start;
    uint8_t params;
    uint8_t locals;
  };
  // En-tête d'un objet du tas (8 octets, alignement 4).
  struct Object {
    uint16_t size;  // octets, en-tête compris, multiple de 4
    uint8_t kind;
    uint8_t mark;
    uint16_t forward;  // nouvelle position / 4 (ramasse-miettes)
    uint16_t length;   // texte : octets ; liste : éléments ; tampon : capacité
  };
  enum Kind : uint8_t { KindString = 1, KindList = 2, KindItems = 3 };

  // Exécution.
  bool invoke(uint16_t function, const Value* args, int argc, uint32_t budget, Value* result);
  bool run(uint32_t budget);
  bool step();
  bool fail(const char* message);
  bool failName(const char* before, const char* name, int nameLength, const char* after);
  bool function(uint16_t index, Function& out);
  int lineAt(uint32_t pc) const;

  bool push(const Value& v);
  bool pushInt(int32_t v);
  bool pushFloat(float v);
  bool pushBool(bool v);

  // Opérations.
  bool binary(uint8_t op);
  bool arithmetic(uint8_t op, const Value& a, const Value& b, Value& out);
  bool compare(uint8_t op, const Value& a, const Value& b, bool& out);
  bool equal(const Value& a, const Value& b) const;
  bool truthy(const Value& v) const;
  bool indexGet();
  bool indexSet();
  bool builtin(uint8_t id, int argc);
  bool consoleBuiltin(uint8_t id, int argc);  // console_builtins.cpp
  bool consoleArithmetic(uint8_t op, const Value& a, const Value& b, Value& out);
  bool consoleList(int length, Value& out);
  bool sortItems(uint32_t listRef);
  bool drawBuiltin(uint8_t id, Value* args, int argc);

  // Conversions (false + erreur si le type ne convient pas).
  bool toFloat(const Value& v, float& out, const char* what);
  bool toInt(const Value& v, int32_t& out, const char* what);
  bool toColor(const Value& v, uint16_t& out);
  static const char* typeName(Type t);

  // Textes.
  bool stringOf(const Value& v, const char*& data, int& length) const;
  bool constString(uint32_t index, const char*& data, int& length) const;
  bool newString(int length, Value& out, char*& data);
  bool toText(const Value& v, char* out, int capacity, int& length);  // str()

  // Tas et ramasse-miettes (compactant).
  Object* object(uint32_t ref) { return (Object*)(m_heap + ref); }
  const Object* object(uint32_t ref) const { return (const Object*)(m_heap + ref); }
  Value* items(uint32_t listRef);
  uint32_t& itemsRef(uint32_t listRef) { return *(uint32_t*)(m_heap + listRef + sizeof(Object)); }
  bool reserve(uint32_t bytes);  // place libre, quitte à ramasser les miettes
  uint32_t bump(uint32_t bytes, uint8_t kind, uint16_t length);
  bool newList(int length, int capacity, Value& out);
  bool growList(int slot);  // la liste est à m_stack[slot]
  void collect();
  void markValue(const Value& v);
  void markRef(uint32_t ref);
  void forwardValue(Value& v);

  // Bytecode (en flash, lu en place).
  const uint8_t* m_code;  // début du fichier
  uint32_t m_size;
  const uint8_t* m_program;  // début du code
  uint32_t m_programSize;
  const uint8_t* m_functions;
  const uint8_t* m_strings;
  const uint8_t* m_names;
  const uint8_t* m_lines;
  uint32_t m_lineCount;
  uint16_t m_functionCount;
  uint16_t m_stringCount;
  uint16_t m_globalCount;
  uint16_t m_update;
  uint16_t m_onBack;

  // État d'exécution.
  const Host* m_host;
  uint32_t m_pc;
  uint32_t m_instructionPc;  // début de l'instruction en cours (pour la ligne)
  uint32_t m_budget;
  int m_sp;
  int m_depth;
  Frame m_frames[kMaxFrames];
  Value m_stack[kStackSize];
  Value m_globals[kMaxGlobals];
  Console* m_console;
  uint32_t m_slice;
  uint32_t m_errorPc;
  bool m_failed;
  bool m_exit;
  bool m_stop;
  char m_error[kErrorSize];
  int m_errorLine;

  alignas(4) uint8_t m_heap[kHeapSize];
  uint32_t m_heapTop;

  DisplayList m_display;
};

// Machine partagée (PluginApp, PythonApp), au début de la réserve commune
// (core/app_arena.h : la prendre avant de s'en servir), et son utilisateur
// actuel : celui qui la reprend sans en être le dernier utilisateur doit tout
// recharger.
Vm& sharedVm();
const void*& sharedVmOwner();

}  // namespace lw::script
