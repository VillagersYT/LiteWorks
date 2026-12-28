#include "script/repl.h"

namespace lw::script {

namespace {

// Image de la session : assez pour une vingtaine de petites fonctions.
constexpr ImageLimits kLimits{24, 96, 128, 768, 2048, 128};

void copy(char* out, int cap, int& n, const char* s, int len = -1) {
  for (int i = 0; (len < 0 ? s[i] != 0 : i < len) && n < cap - 1; i++) out[n++] = s[i];
  out[n] = 0;
}
void copyInt(char* out, int cap, int& n, int v) {
  char d[12];
  int k = 0;
  do {
    d[k++] = (char)('0' + v % 10);
    v /= 10;
  } while (v && k < 11);
  while (k) {
    char c[2] = {d[--k], 0};
    copy(out, cap, n, c);
  }
}
bool startsWith(const char* s, const char* p) {
  while (*p) {
    if (*s++ != *p++) return false;
  }
  return true;
}

}  // namespace

bool ReplSession::begin(void* arena, uint32_t size, Vm& vm, Console& console) {
  uint8_t* base = (uint8_t*)arena;
  uint32_t imageSize = (Image::sizeFor(kLimits) + 7) & ~7u;
  uint32_t scratch = Compiler::scratchSize();
  if (!arena || ((uintptr_t)arena & 7) || size < imageSize + scratch + 64 * sizeof(Node)) return false;
  if (!m_image.init(base, imageSize, kLimits)) return false;
  m_ws.scratch = base + imageSize;
  m_ws.nodes = (Node*)(base + imageSize + scratch);
  m_ws.nodeCapacity = (int)((size - imageSize - scratch) / sizeof(Node));
  m_ws.globalNames = nullptr;
  m_ws.functionNames = nullptr;
  m_vm = &vm;
  m_console = &console;
  reset();
  return true;
}

void ReplSession::reset() {
  if (!m_vm) return;
  Compiler::initSession(m_image);
  m_vm->load(m_image.data(), m_image.size());
  m_vm->setConsole(m_console);
  Value none;
  none.type = Type::None;
  none.i = 0;
  m_vm->setGlobal(0, none);  // _
  m_status = Status::Idle;
  m_error[0] = 0;
}

void ReplSession::setError(const char* prefix, const char* message, int line, int column, const char* function) {
  int n = 0;
  const int cap = (int)sizeof(m_error);
  m_error[0] = 0;
  copy(m_error, cap, n, prefix);
  // Messages de la machine virtuelle écrits pour les plugins.
  struct Rename {
    const char* from;
    const char* to;
  };
  static const Rename kRenames[] = {
      {"Mémoire du plugin épuisée", "Mémoire épuisée (listes ou textes trop grands) : tapez reset si besoin."},
      {"Pile du plugin pleine", "Pile pleine (récursion trop profonde ?)"},
      {"Plugin abîmé (nombre d'arguments)", "Nombre d'arguments incorrect (fonction redéfinie depuis ?)"},
      {"Le plugin met trop de temps", "Interrompu : trop long (boucle sans fin ?)"},
  };
  const char* text = message;
  for (const Rename& r : kRenames) {
    if (startsWith(message, r.from)) text = r.to;
  }
  copy(m_error, cap, n, text);
  if (function) {
    copy(m_error, cap, n, " (dans ");
    copy(m_error, cap, n, function);
    copy(m_error, cap, n, "()");
    if (line > 0) {
      copy(m_error, cap, n, ", ligne ");
      copyInt(m_error, cap, n, line);
    }
    copy(m_error, cap, n, ")");
  } else if (line > 0 && m_entryLines > 1) {
    copy(m_error, cap, n, " (ligne ");
    copyInt(m_error, cap, n, line);
    if (column > 0) {
      copy(m_error, cap, n, ", colonne ");
      copyInt(m_error, cap, n, column);
    }
    copy(m_error, cap, n, ")");
  } else if (column > 0) {
    copy(m_error, cap, n, " (colonne ");
    copyInt(m_error, cap, n, column);
    copy(m_error, cap, n, ")");
  }
}

ReplSession::Status ReplSession::submit(const char* source, int length) {
  if (!m_vm) return m_status = Status::Error;
  m_entryLines = 1;
  for (int i = 0; i < length; i++) {
    if (source[i] == '\n' && i + 1 < length) m_entryLines++;
  }
  CompileError err;
  if (!Compiler::compileEntry(source, length, m_image, m_ws, err)) {
    setError("Erreur : ", err.message, err.line, err.column, nullptr);
    return m_status = Status::Error;
  }
  if (!m_vm->reload(m_image.data(), m_image.size()) || !m_vm->startCall(0, kEntryBudget)) {
    setError("Erreur : ", m_vm->error(), 0, 0, nullptr);
    finishRun();
    return m_status = Status::Error;
  }
  m_vm->setConsole(m_console);
  m_status = Status::Running;
  return m_status;
}

ReplSession::Status ReplSession::run(uint32_t slice) {
  if (m_status != Status::Running) return m_status;
  int r = m_vm->resume(slice);
  if (r == 1) return m_status;
  if (r < 0) {
    // Fonction fautive : celle qui contient l'instruction.
    const char* function = nullptr;
    char name[40];
    uint32_t pc = m_vm->errorPc();
    if (pc != 0xFFFFFFFF) {
      for (int i = 1; i < m_image.functionCount; i++) {
        uint32_t start = m_image.functionStart(i);
        if (pc >= start && pc < m_image.functionEnd(i) && pc < m_image.entryCode) {
          const char* s;
          int n;
          m_image.stringAt(m_image.functionName(i), s, n);
          int k = 0;
          copy(name, (int)sizeof(name), k, s, n);
          function = name;
        }
      }
    }
    setError("Erreur : ", m_vm->error(), m_vm->errorLine(), 0, function);
    finishRun();
    return m_status = Status::Error;
  }
  finishRun();
  return m_status = Status::Done;
}

void ReplSession::interrupt() {
  if (m_status != Status::Running) return;
  m_vm->interrupt("Interrompu (Retour).");
  setError("", m_vm->error(), 0, 0, nullptr);
  finishRun();
  m_status = Status::Error;
}

// Retire le code de l'entrée et libère les compteurs cachés des for.
void ReplSession::finishRun() {
  Compiler::dropEntry(m_image);
  Value none;
  none.type = Type::None;
  none.i = 0;
  for (int i = 1; i < m_image.globalCount; i++) {
    uint16_t str = m_image.globalName(i);
    const char* s;
    int n;
    m_image.stringAt(str, s, n);
    if (n == 0) m_vm->setGlobal(i, none);
  }
}

}  // namespace lw::script
