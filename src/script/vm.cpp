#include "script/vm.h"

#include "script/vm_internal.h"

#include "core/app_arena.h"
#include "core/input.h"
#include "core/theme.h"
#include "platform/platform.h"

namespace lw::script {

// --- Outils -----------------------------------------------------------------

static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static float rdf32(const uint8_t* p) {
  uint32_t u = rd32(p);
  float f;
  __builtin_memcpy(&f, &u, 4);
  return f;
}
static uint32_t align4(uint32_t n) { return (n + 3) & ~3u; }

static bool isNaN(float f) { return f != f; }

// Écriture d'un décimal : 7 chiffres significatifs, zéros finaux retirés,
// notation scientifique pour les très grands et très petits nombres.
void Writer::putFloat(float v) {
  if (isNaN(v)) return put("nan");
  if (v < 0 || (v == 0 && 1.0f / v < 0)) {
    put('-');
    v = -v;
  }
  if (v > 3.4e38f) return put("inf");
  int exponent = 0;
  bool scientific = v != 0 && (v >= 1e9f || v < 1e-4f);
  if (scientific) {
    while (v >= 10.0f) v /= 10.0f, exponent++;
    while (v < 1.0f) v *= 10.0f, exponent--;
  }
  uint32_t ip = (uint32_t)v;
  int digits = 1;
  for (uint32_t t = ip; t >= 10; t /= 10) digits++;
  int decimals = scientific ? 6 : (digits >= 7 ? 1 : 7 - digits);
  uint32_t scale = 1;
  for (int i = 0; i < decimals; i++) scale *= 10;
  uint32_t frac = (uint32_t)((v - (float)ip) * (float)scale + 0.5f);
  if (frac >= scale) {
    ip++;
    frac -= scale;
    if (scientific && ip >= 10) ip = 1, exponent++;
  }
  // Retire les zéros finaux (en gardant au moins un chiffre après la virgule).
  while (decimals > 1 && frac % 10 == 0) frac /= 10, decimals--;
  putUnsigned(ip, 1);
  put('.');
  putUnsigned(frac, decimals);
  if (scientific) {
    put('e');
    put(exponent < 0 ? '-' : '+');
    putUnsigned((uint32_t)(exponent < 0 ? -exponent : exponent), 2);
  }
}

// Logarithme et exponentielle (sans libm), pour x ** y avec y non entier.
static float flog(float x) {
  uint32_t u;
  __builtin_memcpy(&u, &x, 4);
  int e = (int)((u >> 23) & 0xFF) - 127;
  if (e == -127) {  // dénormalisé
    x *= 16777216.0f;
    __builtin_memcpy(&u, &x, 4);
    e = (int)((u >> 23) & 0xFF) - 127 - 24;
  }
  u = (u & 0x7FFFFF) | 0x3F800000;
  float m;
  __builtin_memcpy(&m, &u, 4);
  if (m > 1.41421356f) m *= 0.5f, e++;
  float t = (m - 1.0f) / (m + 1.0f), t2 = t * t;
  float s = 2.0f * t * (1.0f + t2 * (1.0f / 3 + t2 * (1.0f / 5 + t2 * (1.0f / 7 + t2 * (1.0f / 9)))));
  return s + (float)e * 0.69314718f;
}

static float fexp(float x) {
  if (x > 88.7f) return __builtin_inff();
  if (x < -103.0f) return 0.0f;
  float kf = x * 1.44269504f;
  int k = kf < 0 ? (int)(kf - 0.5f) : (int)(kf + 0.5f);
  float r = x - (float)k * 0.69314718f;
  float p = 1.0f + r * (1.0f + r * (0.5f + r * (1.0f / 6 + r * (1.0f / 24 + r * (1.0f / 120 + r * (1.0f / 720))))));
  while (k > 127) p *= 1.7014118e38f, k -= 127;
  while (k < -126) p *= 1.1754944e-38f, k += 126;
  uint32_t u = (uint32_t)(k + 127) << 23;
  float scale;
  __builtin_memcpy(&scale, &u, 4);
  return p * scale;
}

static float fatan2(float y, float x) {
  float ax = absf(x), ay = absf(y);
  if (ax == 0 && ay == 0) return 0;
  float a = ax > ay ? ay / ax : ax / ay, s = a * a;
  float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.57079637f - r;
  if (x < 0) r = 3.14159274f - r;
  return y < 0 ? -r : r;
}

// Couleur RGB565 -> 0xRRGGBB.
static int32_t toRgb888(Color c) {
  uint32_t r = c >> 11, g = (c >> 5) & 63, b = c & 31;
  return (int32_t)((((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2)));
}

static const char* opSymbol(uint8_t op) {
  switch (op) {
    case OpAdd: return "+";
    case OpSub: return "-";
    case OpMul: return "*";
    case OpDiv: return "/";
    case OpFloorDiv: return "//";
    case OpMod: return "%";
    case OpPow: return "**";
    case OpBitAnd: return "&";
    case OpBitOr: return "|";
    case OpBitXor: return "^";
    case OpShl: return "<<";
    case OpShr: return ">>";
    case OpLt: return "<";
    case OpLe: return "<=";
    case OpGt: return ">";
    case OpGe: return ">=";
    default: return "?";
  }
}

const char* Vm::typeName(Type t) {
  switch (t) {
    case Type::None: return "None";
    case Type::Bool: return "booléen";
    case Type::Int: return "entier";
    case Type::Float: return "décimal";
    case Type::StrConst:
    case Type::Str: return "texte";
    case Type::List: return "liste";
    default: return "valeur indéfinie";
  }
}

// --- Chargement -------------------------------------------------------------

bool Vm::load(const uint8_t* code, uint32_t size) {
  m_console = nullptr;
  m_heapTop = 0;
  m_display.reset();
  for (int i = 0; i < kMaxGlobals; i++) {
    m_globals[i].type = Type::Undefined;
    m_globals[i].i = 0;
  }
  return reload(code, size);
}

// Machine virtuelle unique, partagée par les plugins et la console Python
// (un seul ouvert à la fois), au début de la réserve commune des grosses apps
// (AppArena) : son utilisateur prend la réserve avant de s'en servir. Type
// sans constructeur : load() / begin() la remettent à neuf.
static const void* s_sharedOwner = nullptr;
Vm& sharedVm() { return *static_cast<Vm*>(AppArena::base()); }
const void*& sharedVmOwner() { return s_sharedOwner; }

bool Vm::reload(const uint8_t* code, uint32_t size) {
  m_code = code;
  m_size = size;
  m_program = nullptr;
  m_programSize = 0;
  m_functions = m_strings = m_names = m_lines = nullptr;
  m_lineCount = 0;
  m_functionCount = m_stringCount = m_globalCount = 0;
  m_update = m_onBack = kNoFunction;
  m_host = nullptr;
  m_pc = 0;
  m_instructionPc = 0xFFFFFFFF;
  m_budget = 0;
  m_sp = 0;
  m_depth = 0;
  m_failed = false;
  m_exit = false;
  m_stop = false;
  m_error[0] = 0;
  m_errorLine = 0;
  m_errorPc = 0xFFFFFFFF;
  m_slice = 0xFFFFFFFF;

  if (!code || size < kHeaderSize || code[0] != 'L' || code[1] != 'S' || code[2] != 'B' || code[3] != '1') {
    return fail("Ce n'est pas un plugin LiteScript valide.");
  }
  if (rd16(code + 4) != kFormatVersion) return fail("Plugin compilé pour une autre version de LiteScript.");
  m_globalCount = rd16(code + 8);
  m_functionCount = rd16(code + 10);
  m_stringCount = rd16(code + 12);
  m_update = rd16(code + 14);
  m_onBack = rd16(code + 16);
  uint32_t offFunctions = rd32(code + 20), offStrings = rd32(code + 24), offNames = rd32(code + 28);
  uint32_t offCode = rd32(code + 32), codeSize = rd32(code + 36);
  uint32_t offLines = rd32(code + 40), lineCount = rd32(code + 44);

  auto inside = [size](uint32_t offset, uint32_t count, uint32_t entry) {
    return offset <= size && count <= (size - offset) / entry;
  };
  if (m_globalCount > kMaxGlobals) return fail("Plugin trop gros : trop de variables globales.");
  if (m_functionCount == 0 || !inside(offFunctions, m_functionCount, 8) || !inside(offStrings, m_stringCount, 4) ||
      !inside(offNames, m_globalCount, 2) || !inside(offCode, codeSize, 1) || !inside(offLines, lineCount, 4)) {
    return fail("Plugin abîmé (tables hors du fichier).");
  }
  m_functions = code + offFunctions;
  m_strings = code + offStrings;
  m_names = code + offNames;
  m_program = code + offCode;
  m_programSize = codeSize;
  m_lines = code + offLines;
  m_lineCount = lineCount;

  for (uint32_t i = 0; i < m_stringCount; i++) {
    uint32_t at = rd32(m_strings + i * 4);
    if (at > size || size - at < 2 || rd16(code + at) > size - at - 2) return fail("Plugin abîmé (texte hors du fichier).");
  }
  for (uint32_t i = 0; i < m_globalCount; i++) {
    if (rd16(m_names + i * 2) >= m_stringCount) return fail("Plugin abîmé (nom de variable).");
  }
  for (uint32_t i = 0; i < m_functionCount; i++) {
    const uint8_t* f = m_functions + i * 8;
    if (rd32(f) >= m_programSize || f[5] < f[4] || f[5] > kMaxLocals) return fail("Plugin abîmé (fonction invalide).");
  }
  if (m_update != kNoFunction && (m_update >= m_functionCount || m_functions[m_update * 8 + 4] > 1)) {
    return fail("Plugin abîmé (fonction update).");
  }
  if (m_onBack != kNoFunction && (m_onBack >= m_functionCount || m_functions[m_onBack * 8 + 4] != 0)) {
    return fail("Plugin abîmé (fonction on_back).");
  }
  return true;
}

bool Vm::function(uint16_t index, Function& out) {
  if (index >= m_functionCount) return fail("Plugin abîmé (fonction inconnue).");
  const uint8_t* f = m_functions + index * 8;
  out.start = rd32(f);
  out.params = f[4];
  out.locals = f[5];
  return true;
}

int Vm::lineAt(uint32_t pc) const {
  int line = 0;
  for (uint32_t i = 0; i < m_lineCount; i++) {
    const uint8_t* e = m_lines + i * 4;
    if (rd16(e) > pc) break;
    line = rd16(e + 2);
  }
  return line;
}

bool Vm::fail(const char* message) {
  m_stop = true;
  if (m_failed) return false;
  m_failed = true;
  Writer w{m_error, kErrorSize, 0};
  w.put(message);
  m_errorLine = m_instructionPc != 0xFFFFFFFF ? lineAt(m_instructionPc) : 0;
  m_errorPc = m_instructionPc;
  return false;
}

bool Vm::failName(const char* before, const char* name, int nameLength, const char* after) {
  char text[kErrorSize];
  Writer w{text, kErrorSize, 0};
  w.put(before);
  w.put(name, nameLength);
  w.put(after);
  return fail(text);
}

// --- Appels depuis LiteWorks --------------------------------------------------

bool Vm::invoke(uint16_t index, const Value* args, int argc, uint32_t budget, Value* result) {
  if (m_failed || m_exit) return false;
  m_stop = false;
  Function f;
  if (!function(index, f)) return false;
  if (argc > f.params) argc = f.params;
  m_sp = 0;
  m_depth = 0;
  for (int i = 0; i < argc; i++) m_stack[m_sp++] = args[i];
  for (int i = argc; i < f.locals; i++) m_stack[m_sp++].type = Type::Undefined;
  m_frames[0] = Frame{0, index, 0, f.locals};
  m_depth = 1;
  m_pc = f.start;
  if (!run(budget)) return false;
  if (result) *result = m_sp > 0 ? m_stack[m_sp - 1] : makeNone();
  m_sp = 0;
  return true;
}

bool Vm::startCall(uint16_t index, uint32_t budget) {
  if (m_failed) return false;
  m_stop = false;
  m_exit = false;
  Function f;
  if (!function(index, f)) return false;
  m_sp = 0;
  for (int i = 0; i < f.locals; i++) m_stack[m_sp++].type = Type::Undefined;
  m_frames[0] = Frame{0, index, 0, f.locals};
  m_depth = 1;
  m_pc = f.start;
  m_budget = budget;
  return true;
}

int Vm::resume(uint32_t slice) {
  if (m_failed) return -1;
  while (m_depth > 0) {
    if (m_budget == 0) {
      fail("Interrompu : trop long (boucle sans fin ?)");
      return -1;
    }
    if (slice == 0) return 1;
    slice--;
    m_budget--;
    if (!step()) return m_failed ? -1 : 0;
  }
  m_sp = 0;
  return 0;
}

bool Vm::runInit(const Host& host) {
  m_host = &host;
  return invoke(0, nullptr, 0, kInitBudget, nullptr);
}

bool Vm::callUpdate(const Host& host, uint32_t dtMs) {
  if (!hasUpdate()) return !m_failed;
  m_host = &host;
  Value dt = makeInt((int32_t)min<uint32_t>(dtMs, 1000));
  return invoke(m_update, &dt, 1, kUpdateBudget, nullptr);
}

bool Vm::callOnBack(const Host& host, bool& stay) {
  stay = false;
  if (!hasOnBack()) return !m_failed;
  m_host = &host;
  Value r;
  if (!invoke(m_onBack, nullptr, 0, kUpdateBudget, &r)) return false;
  stay = truthy(r);
  return true;
}

// --- Pile ---------------------------------------------------------------------

bool Vm::push(const Value& v) {
  if (m_sp >= kStackSize) return fail("Pile du plugin pleine (récursion trop profonde ?)");
  m_stack[m_sp++] = v;
  return true;
}
bool Vm::pushInt(int32_t v) { return push(makeInt(v)); }
bool Vm::pushFloat(float v) { return push(makeFloat(v)); }
bool Vm::pushBool(bool v) { return push(makeBool(v)); }

// --- Boucle d'exécution -------------------------------------------------------

bool Vm::run(uint32_t budget) {
  m_budget = budget;
  while (m_depth > 0) {
    if (m_budget == 0) return fail("Le plugin met trop de temps (boucle sans fin ?)");
    m_budget--;
    if (!step()) return false;
  }
  return true;
}

#define NEED(n) \
  if (m_sp - (n) < bottom) return fail("Plugin abîmé (pile vide).")

bool Vm::step() {
  if (m_stop) return false;
  m_instructionPc = m_pc;
  if (m_pc >= m_programSize) return fail("Plugin abîmé (fin du code).");
  uint8_t op = m_program[m_pc];
  uint32_t operands = operandSize(op);
  if (m_programSize - m_pc - 1 < operands) return fail("Plugin abîmé (fin du code).");
  const uint8_t* arg = m_program + m_pc + 1;
  m_pc += 1 + operands;
  const Frame& frame = m_frames[m_depth - 1];
  int bottom = frame.base + frame.locals;  // fond de la pile de calcul de cette fonction

  switch (op) {
    case OpPushNone: return push(makeNone());
    case OpPushTrue: return pushBool(true);
    case OpPushFalse: return pushBool(false);
    case OpPushInt8: return pushInt((int8_t)arg[0]);
    case OpPushInt32: return pushInt((int32_t)rd32(arg));
    case OpPushFloat: return pushFloat(rdf32(arg));
    case OpPushStr: {
      uint16_t index = rd16(arg);
      if (index >= m_stringCount) return fail("Plugin abîmé (texte inconnu).");
      Value v;
      v.type = Type::StrConst;
      v.ref = index;
      return push(v);
    }
    case OpLoadLocal: {
      if (arg[0] >= frame.locals) return fail("Plugin abîmé (variable locale).");
      const Value& v = m_stack[frame.base + arg[0]];
      if (v.type == Type::Undefined) return fail("Variable locale utilisée avant d'avoir une valeur (oubli de global ?).");
      return push(v);
    }
    case OpStoreLocal:
      if (arg[0] >= frame.locals) return fail("Plugin abîmé (variable locale).");
      NEED(1);
      m_stack[frame.base + arg[0]] = m_stack[--m_sp];
      return true;
    case OpLoadGlobal: {
      if (arg[0] >= m_globalCount) return fail("Plugin abîmé (variable globale).");
      const Value& v = m_globals[arg[0]];
      if (v.type == Type::Undefined) {
        const char* name;
        int length;
        constString(rd16(m_names + arg[0] * 2), name, length);
        return failName("« ", name, length, " » est utilisé avant d'avoir une valeur.");
      }
      return push(v);
    }
    case OpStoreGlobal:
      if (arg[0] >= m_globalCount) return fail("Plugin abîmé (variable globale).");
      NEED(1);
      m_globals[arg[0]] = m_stack[--m_sp];
      return true;
    case OpPop:
      NEED(1);
      m_sp--;
      return true;
    case OpDup:
      NEED(1);
      return push(m_stack[m_sp - 1]);
    case OpDup2:
      NEED(2);
      if (!push(m_stack[m_sp - 2])) return false;
      return push(m_stack[m_sp - 2]);
    case OpAdd:
    case OpSub:
    case OpMul:
    case OpDiv:
    case OpFloorDiv:
    case OpMod:
    case OpPow:
    case OpEq:
    case OpNe:
    case OpLt:
    case OpLe:
    case OpGt:
    case OpGe:
    case OpBitAnd:
    case OpBitOr:
    case OpBitXor:
    case OpShl:
    case OpShr:
      NEED(2);
      return binary(op);
    case OpNeg: {
      NEED(1);
      Value& v = m_stack[m_sp - 1];
      if (isIntLike(v)) v = makeInt((int32_t)(0u - (uint32_t)v.i));
      else if (v.type == Type::Float) v.f = -v.f;
      else return failName("Impossible de prendre l'opposé d'un ", typeName(v.type), -1, ".");
      return true;
    }
    case OpNot: {
      NEED(1);
      Value& v = m_stack[m_sp - 1];
      v = makeBool(!truthy(v));
      return true;
    }
    case OpBitNot: {
      NEED(1);
      Value& v = m_stack[m_sp - 1];
      if (!isIntLike(v)) return failName("~ attend un entier, pas un ", typeName(v.type), -1, ".");
      v = makeInt(~v.i);
      return true;
    }
    case OpJump:
      m_pc = rd16(arg);
      return true;
    case OpJumpIfFalse:
      NEED(1);
      if (!truthy(m_stack[--m_sp])) m_pc = rd16(arg);
      return true;
    case OpJumpIfFalseOrPop:
      NEED(1);
      if (!truthy(m_stack[m_sp - 1])) m_pc = rd16(arg);
      else m_sp--;
      return true;
    case OpJumpIfTrueOrPop:
      NEED(1);
      if (truthy(m_stack[m_sp - 1])) m_pc = rd16(arg);
      else m_sp--;
      return true;
    case OpCall: {
      Function f;
      if (!function(rd16(arg), f)) return false;
      int argc = arg[2];
      if (argc != f.params) return fail("Plugin abîmé (nombre d'arguments).");
      NEED(argc);
      if (m_depth >= kMaxFrames) return fail("Trop d'appels imbriqués (récursion sans fin ?)");
      if (m_sp + (f.locals - f.params) > kStackSize) return fail("Pile du plugin pleine (récursion trop profonde ?)");
      int base = m_sp - argc;
      for (int i = f.params; i < f.locals; i++) m_stack[m_sp++].type = Type::Undefined;
      m_frames[m_depth++] = Frame{m_pc, rd16(arg), (uint16_t)base, f.locals};
      m_pc = f.start;
      return true;
    }
    case OpCallBuiltin: {
      int argc = arg[1];
      NEED(argc);
      if (argc == 0 && m_sp >= kStackSize) return fail("Pile du plugin pleine (récursion trop profonde ?)");
      return builtin(arg[0], argc);
    }
    case OpReturn:
    case OpReturnNone: {
      Value result = makeNone();
      if (op == OpReturn) {
        NEED(1);
        result = m_stack[m_sp - 1];
      }
      Frame done = m_frames[--m_depth];
      m_sp = done.base;
      m_stack[m_sp++] = result;  // place garantie : base < kStackSize
      m_pc = done.returnPc;
      return true;
    }
    case OpBuildList: {
      int n = arg[0];
      NEED(n);
      Value list;
      if (!newList(n, n < 4 ? 4 : n, list)) return false;
      Value* dst = items(list.ref);
      for (int i = 0; i < n; i++) dst[i] = m_stack[m_sp - n + i];
      m_sp -= n;
      return push(list);
    }
    case OpIndexGet:
      NEED(2);
      return indexGet();
    case OpIndexSet:
      NEED(3);
      return indexSet();
    case OpRangeTest: {
      NEED(3);
      const Value& c = m_stack[m_sp - 3];
      const Value& end = m_stack[m_sp - 2];
      const Value& s = m_stack[m_sp - 1];
      if (!isIntLike(c) || !isIntLike(end) || !isIntLike(s)) return fail("range() attend des entiers.");
      if (s.i == 0) return fail("range() : le pas ne peut pas être 0.");
      bool go = s.i > 0 ? c.i < end.i : c.i > end.i;
      m_sp -= 3;
      return pushBool(go);
    }
    default:
      return fail("Plugin abîmé (instruction inconnue).");
  }
}

#undef NEED

// --- Valeurs ------------------------------------------------------------------

bool Vm::truthy(const Value& v) const {
  switch (v.type) {
    case Type::Bool:
    case Type::Int: return v.i != 0;
    case Type::Float: return v.f != 0;
    case Type::StrConst:
    case Type::Str: {
      const char* d;
      int n;
      return stringOf(v, d, n) && n > 0;
    }
    case Type::List: return object(v.ref)->length > 0;
    default: return false;
  }
}

bool Vm::constString(uint32_t index, const char*& data, int& length) const {
  if (index >= m_stringCount) {
    data = "";
    length = 0;
    return false;
  }
  uint32_t at = rd32(m_strings + index * 4);  // vérifié au chargement
  length = rd16(m_code + at);
  data = (const char*)(m_code + at + 2);
  return true;
}

bool Vm::stringOf(const Value& v, const char*& data, int& length) const {
  if (v.type == Type::StrConst) return constString(v.ref, data, length);
  if (v.type == Type::Str) {
    data = (const char*)(m_heap + v.ref + sizeof(Object));
    length = object(v.ref)->length;
    return true;
  }
  data = "";
  length = 0;
  return false;
}

bool Vm::equal(const Value& a, const Value& b) const {
  if (isNumber(a) && isNumber(b)) {
    if (isIntLike(a) && isIntLike(b)) return a.i == b.i;
    return numberOf(a) == numberOf(b);
  }
  if (isString(a) && isString(b)) {
    const char *da, *db;
    int na, nb;
    stringOf(a, da, na);
    stringOf(b, db, nb);
    if (na != nb) return false;
    for (int i = 0; i < na; i++) {
      if (da[i] != db[i]) return false;
    }
    return true;
  }
  if (a.type == Type::None || b.type == Type::None) return a.type == b.type;
  if (a.type == Type::List && b.type == Type::List) return a.ref == b.ref;
  return false;
}

bool Vm::compare(uint8_t op, const Value& a, const Value& b, bool& out) {
  if (op == OpEq || op == OpNe) {
    out = equal(a, b) == (op == OpEq);
    return true;
  }
  int c;
  if (isNumber(a) && isNumber(b)) {
    if (isIntLike(a) && isIntLike(b)) {
      c = a.i < b.i ? -1 : (a.i > b.i ? 1 : 0);
    } else {
      float fa = numberOf(a), fb = numberOf(b);
      if (isNaN(fa) || isNaN(fb)) {
        out = false;
        return true;
      }
      c = fa < fb ? -1 : (fa > fb ? 1 : 0);
    }
  } else if (isString(a) && isString(b)) {
    const char *da, *db;
    int na, nb;
    stringOf(a, da, na);
    stringOf(b, db, nb);
    c = 0;
    for (int i = 0; c == 0 && i < na && i < nb; i++) c = (uint8_t)da[i] - (uint8_t)db[i];
    if (c == 0) c = na - nb;
  } else {
    char text[kErrorSize];
    Writer w{text, kErrorSize, 0};
    w.put("Comparaison « ");
    w.put(opSymbol(op));
    w.put(" » impossible entre ");
    w.put(typeName(a.type));
    w.put(" et ");
    w.put(typeName(b.type));
    w.put(".");
    return fail(text);
  }
  switch (op) {
    case OpLt: out = c < 0; break;
    case OpLe: out = c <= 0; break;
    case OpGt: out = c > 0; break;
    default: out = c >= 0; break;
  }
  return true;
}

static int32_t floorDiv(int32_t a, int32_t b) {
  if (a == (int32_t)0x80000000 && b == -1) return a;  // débordement : reste sur 32 bits
  int32_t q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
  return q;
}

static int32_t floorMod(int32_t a, int32_t b) {
  if (b == -1) return 0;
  int32_t r = a % b;
  if (r != 0 && ((r < 0) != (b < 0))) r += b;
  return r;
}

// Partie entière inférieure, sûre pour les grands nombres (déjà entiers).
static float ffloor(float x) { return absf(x) >= 8388608.0f || isNaN(x) ? x : (float)ifloor(x); }

bool Vm::arithmetic(uint8_t op, const Value& a, const Value& b, Value& out) {
  if (!isNumber(a) || !isNumber(b)) {
    char text[kErrorSize];
    Writer w{text, kErrorSize, 0};
    w.put("Opération « ");
    w.put(opSymbol(op));
    w.put(" » impossible entre ");
    w.put(typeName(a.type));
    w.put(" et ");
    w.put(typeName(b.type));
    if (op == OpAdd && (isString(a) || isString(b))) w.put(" (utilisez str())");
    w.put(".");
    return fail(text);
  }
  if (m_console && op != OpBitAnd && op != OpBitOr && op != OpBitXor && op != OpShl && op != OpShr) {
    return consoleArithmetic(op, a, b, out);
  }
  bool ints = isIntLike(a) && isIntLike(b);
  // Opérations sur les bits : entiers uniquement.
  if (op == OpBitAnd || op == OpBitOr || op == OpBitXor || op == OpShl || op == OpShr) {
    if (!ints) return fail("Les opérations sur les bits attendent des entiers.");
    uint32_t x = (uint32_t)a.i;
    switch (op) {
      case OpBitAnd: out = makeInt(a.i & b.i); return true;
      case OpBitOr: out = makeInt(a.i | b.i); return true;
      case OpBitXor: out = makeInt(a.i ^ b.i); return true;
      case OpShl:
        if (b.i < 0) return fail("Décalage négatif.");
        out = makeInt(b.i >= 32 ? 0 : (int32_t)(x << b.i));
        return true;
      default:
        if (b.i < 0) return fail("Décalage négatif.");
        out = makeInt(b.i >= 32 ? (a.i < 0 ? -1 : 0) : (a.i >> b.i));
        return true;
    }
  }
  if (ints && op != OpDiv && !(op == OpPow && b.i < 0)) {
    uint32_t x = (uint32_t)a.i, y = (uint32_t)b.i;
    switch (op) {
      case OpAdd: out = makeInt((int32_t)(x + y)); return true;
      case OpSub: out = makeInt((int32_t)(x - y)); return true;
      case OpMul: out = makeInt((int32_t)(x * y)); return true;
      case OpFloorDiv:
        if (b.i == 0) return fail("Division par zéro.");
        out = makeInt(floorDiv(a.i, b.i));
        return true;
      case OpMod:
        if (b.i == 0) return fail("Division par zéro (modulo 0).");
        out = makeInt(floorMod(a.i, b.i));
        return true;
      default: {  // puissance entière
        uint32_t result = 1, base = x;
        for (uint32_t e = y; e; e >>= 1) {
          if (e & 1) result *= base;
          base *= base;
        }
        out = makeInt((int32_t)result);
        return true;
      }
    }
  }
  float fa = numberOf(a), fb = numberOf(b);
  switch (op) {
    case OpAdd: out = makeFloat(fa + fb); return true;
    case OpSub: out = makeFloat(fa - fb); return true;
    case OpMul: out = makeFloat(fa * fb); return true;
    case OpDiv:
      if (fb == 0) return fail("Division par zéro.");
      out = makeFloat(fa / fb);
      return true;
    case OpFloorDiv:
      if (fb == 0) return fail("Division par zéro.");
      out = makeFloat(ffloor(fa / fb));
      return true;
    case OpMod:
      if (fb == 0) return fail("Division par zéro (modulo 0).");
      out = makeFloat(fa - fb * ffloor(fa / fb));
      return true;
    default: {
      // Exposant entier : multiplications ; sinon exp(y ln x).
      if (fb == (float)(int32_t)fb && absf(fb) < 2147483648.0f) {
        int32_t e = (int32_t)fb;
        if (fa == 0 && e < 0) return fail("Division par zéro (0 à une puissance négative).");
        uint32_t n = e < 0 ? 0u - (uint32_t)e : (uint32_t)e;
        float result = 1, base = fa;
        for (; n; n >>= 1) {
          if (n & 1) result *= base;
          base *= base;
        }
        out = makeFloat(e < 0 ? 1.0f / result : result);
        return true;
      }
      if (fa < 0) return fail("Puissance non entière d'un nombre négatif.");
      out = makeFloat(fa == 0 ? 0.0f : fexp(fb * flog(fa)));
      return true;
    }
  }
}

bool Vm::binary(uint8_t op) {
  Value& a = m_stack[m_sp - 2];
  Value& b = m_stack[m_sp - 1];
  Value out;
  if (op >= OpEq && op <= OpGe) {
    bool r;
    if (!compare(op, a, b, r)) return false;
    out = makeBool(r);
  } else if (op == OpAdd && isString(a) && isString(b)) {
    const char *da, *db;
    int na, nb;
    stringOf(a, da, na);
    stringOf(b, db, nb);
    char* dst;
    if (!newString(na + nb, out, dst)) return false;
    stringOf(a, da, na);  // le tas a pu être compacté
    stringOf(b, db, nb);
    __builtin_memcpy(dst, da, na);
    __builtin_memcpy(dst + na, db, nb);
  } else if (op == OpAdd && a.type == Type::List && b.type == Type::List) {
    int na = object(a.ref)->length, nb = object(b.ref)->length;
    if (na + nb > kMaxListLength) return fail("Liste trop longue (1024 éléments au maximum).");
    if (!newList(na + nb, max(na + nb, 4), out)) return false;
    Value* dst = items(out.ref);
    const Value* sa = items(a.ref);
    for (int i = 0; i < na; i++) dst[i] = sa[i];
    const Value* sb = items(b.ref);
    for (int i = 0; i < nb; i++) dst[na + i] = sb[i];
  } else if (op == OpMul && ((isString(a) && isIntLike(b)) || (isIntLike(a) && isString(b)))) {
    const Value& s = isString(a) ? a : b;
    int32_t count = isString(a) ? b.i : a.i;
    const char* d;
    int n;
    stringOf(s, d, n);
    if (count < 0) count = 0;
    if (n > 0 && count > 4000 / n) return fail("Texte trop long (4000 octets au maximum).");
    char* dst;
    if (!newString(n * count, out, dst)) return false;
    stringOf(isString(a) ? a : b, d, n);
    for (int k = 0; k < count; k++) __builtin_memcpy(dst + k * n, d, n);
  } else if (op == OpMul && ((a.type == Type::List && isIntLike(b)) || (isIntLike(a) && b.type == Type::List))) {
    bool listFirst = a.type == Type::List;
    int32_t count = listFirst ? b.i : a.i;
    int n = object((listFirst ? a : b).ref)->length;
    if (count < 0) count = 0;
    if (n > 0 && count > kMaxListLength / n) return fail("Liste trop longue (1024 éléments au maximum).");
    int total = n * count;
    if (total > (int)m_budget) return fail("Le plugin met trop de temps (boucle sans fin ?)");
    m_budget -= total;
    if (!newList(total, max(total, 4), out)) return false;
    Value* dst = items(out.ref);
    const Value* src = items((listFirst ? a : b).ref);
    for (int i = 0; i < total; i++) dst[i] = src[i % n];
  } else {
    if (!arithmetic(op, a, b, out)) return false;
  }
  m_sp--;
  m_stack[m_sp - 1] = out;
  return true;
}

static bool normalizeIndex(int32_t& i, int length) {
  if (i < 0) i += length;
  return i >= 0 && i < length;
}

bool Vm::indexGet() {
  Value& c = m_stack[m_sp - 2];
  const Value& idx = m_stack[m_sp - 1];
  if (c.type != Type::List && !isString(c)) {
    return failName("Impossible de lire un élément d'un ", typeName(c.type), -1, " (liste ou texte attendu).");
  }
  if (!isIntLike(idx)) return failName("Un indice doit être un entier, pas un ", typeName(idx.type), -1, ".");
  int32_t i = idx.i;
  if (c.type == Type::List) {
    int length = object(c.ref)->length;
    if (!normalizeIndex(i, length)) {
      char text[kErrorSize];
      Writer w{text, kErrorSize, 0};
      w.put("Indice ");
      w.putInt(idx.i);
      w.put(" hors de la liste (taille ");
      w.putInt(length);
      w.put(").");
      return fail(text);
    }
    m_stack[m_sp - 2] = items(c.ref)[i];
    m_sp--;
    return true;
  }
  const char* d;
  int n;
  stringOf(c, d, n);
  if (!normalizeIndex(i, n)) {
    char text[kErrorSize];
    Writer w{text, kErrorSize, 0};
    w.put("Indice ");
    w.putInt(idx.i);
    w.put(" hors du texte (longueur ");
    w.putInt(n);
    w.put(").");
    return fail(text);
  }
  char byte = d[i];
  Value out;
  char* dst;
  if (!newString(1, out, dst)) return false;
  dst[0] = byte;
  m_sp--;
  m_stack[m_sp - 1] = out;
  return true;
}

bool Vm::indexSet() {
  const Value& c = m_stack[m_sp - 3];
  const Value& idx = m_stack[m_sp - 2];
  if (isString(c)) return fail("Un texte ne peut pas être modifié (créez-en un nouveau).");
  if (c.type != Type::List) return failName("Impossible de modifier un élément d'un ", typeName(c.type), -1, ".");
  if (!isIntLike(idx)) return failName("Un indice doit être un entier, pas un ", typeName(idx.type), -1, ".");
  int32_t i = idx.i;
  int length = object(c.ref)->length;
  if (!normalizeIndex(i, length)) {
    char text[kErrorSize];
    Writer w{text, kErrorSize, 0};
    w.put("Indice ");
    w.putInt(idx.i);
    w.put(" hors de la liste (taille ");
    w.putInt(length);
    w.put(").");
    return fail(text);
  }
  items(c.ref)[i] = m_stack[m_sp - 1];
  m_sp -= 3;
  return true;
}

// --- Conversions ----------------------------------------------------------------

bool Vm::toFloat(const Value& v, float& out, const char* what) {
  if (isNumber(v)) {
    out = numberOf(v);
    if (isNaN(out)) out = 0;
    return true;
  }
  char text[kErrorSize];
  Writer w{text, kErrorSize, 0};
  w.put(what);
  w.put("() attend un nombre, pas un ");
  w.put(typeName(v.type));
  w.put(".");
  return fail(text);
}

bool Vm::toInt(const Value& v, int32_t& out, const char* what) {
  if (isIntLike(v)) {
    out = v.i;
    return true;
  }
  if (v.type == Type::Float) {
    if (!(v.f > -2147483648.0f && v.f < 2147483648.0f)) return fail("Nombre trop grand pour un entier.");
    out = (int32_t)v.f;
    return true;
  }
  char text[kErrorSize];
  Writer w{text, kErrorSize, 0};
  w.put(what);
  w.put("() attend un nombre entier, pas un ");
  w.put(typeName(v.type));
  w.put(".");
  return fail(text);
}

bool Vm::toColor(const Value& v, uint16_t& out) {
  if (!isIntLike(v)) {
    return failName("Couleur attendue (entier comme rgb(255, 0, 0) ou 0xFF0000), pas un ", typeName(v.type), -1, ".");
  }
  out = lw::toColor((Rgb)v.i & 0xFFFFFF);
  return true;
}

bool Vm::toText(const Value& v, char* out, int capacity, int& length) {
  Writer w{out, capacity, 0};
  out[0] = 0;
  switch (v.type) {
    case Type::None: w.put("None"); break;
    case Type::Bool: w.put(v.i ? "True" : "False"); break;
    case Type::Int: w.putInt(v.i); break;
    case Type::Float: w.putFloat(v.f); break;
    case Type::StrConst:
    case Type::Str: {
      const char* d;
      int n;
      stringOf(v, d, n);
      w.put(d, n);
      break;
    }
    case Type::List: {
      int n = object(v.ref)->length;
      w.put('[');
      for (int i = 0; i < n && w.length < capacity - 1; i++) {
        if (i) w.put(", ");
        const Value& e = items(v.ref)[i];
        if (e.type == Type::List) {
          w.put("[...]");
        } else if (isString(e)) {
          const char* d;
          int len;
          stringOf(e, d, len);
          w.put('\'');
          w.put(d, len);
          w.put('\'');
        } else {
          char sub[24];
          int len;
          toText(e, sub, sizeof(sub), len);
          w.put(sub);
        }
      }
      w.put(']');
      break;
    }
    default: w.put("?"); break;
  }
  // Ne coupe pas un caractère UTF-8 en deux.
  if (w.length == capacity - 1) {
    while (w.length > 0 && ((uint8_t)out[w.length - 1] & 0xC0) == 0x80) w.length--;
    if (w.length > 0 && ((uint8_t)out[w.length - 1] & 0xC0) == 0xC0) w.length--;
    out[w.length] = 0;
  }
  length = w.length;
  return true;
}

// --- Tas et ramasse-miettes -------------------------------------------------------

Value* Vm::items(uint32_t listRef) { return (Value*)(m_heap + itemsRef(listRef) + sizeof(Object)); }

bool Vm::reserve(uint32_t bytes) {
  if (bytes <= kHeapSize - m_heapTop) return true;
  collect();
  if (bytes <= kHeapSize - m_heapTop) return true;
  return fail("Mémoire du plugin épuisée (listes ou textes trop grands).");
}

uint32_t Vm::bump(uint32_t bytes, uint8_t kind, uint16_t length) {
  uint32_t ref = m_heapTop;
  Object* o = object(ref);
  o->size = (uint16_t)bytes;
  o->kind = kind;
  o->mark = 0;
  o->forward = 0;
  o->length = length;
  m_heapTop += bytes;
  return ref;
}

bool Vm::newString(int length, Value& out, char*& data) {
  if (length > 4000) return fail("Texte trop long (4000 octets au maximum).");
  uint32_t bytes = align4(sizeof(Object) + length + 1);
  if (!reserve(bytes)) return false;
  uint32_t ref = bump(bytes, KindString, (uint16_t)length);
  data = (char*)(m_heap + ref + sizeof(Object));
  data[length] = 0;
  out.type = Type::Str;
  out.ref = ref;
  return true;
}

bool Vm::newList(int length, int capacity, Value& out) {
  if (capacity > kMaxListLength) return fail("Liste trop longue (1024 éléments au maximum).");
  uint32_t itemBytes = sizeof(Object) + capacity * sizeof(Value);
  uint32_t listBytes = sizeof(Object) + 4;
  if (!reserve(itemBytes + listBytes)) return false;
  uint32_t buffer = bump(itemBytes, KindItems, (uint16_t)capacity);
  Value* v = (Value*)(m_heap + buffer + sizeof(Object));
  for (int i = 0; i < capacity; i++) v[i] = makeNone();
  uint32_t list = bump(listBytes, KindList, (uint16_t)length);
  itemsRef(list) = buffer;
  out.type = Type::List;
  out.ref = list;
  return true;
}

bool Vm::growList(int slot) {
  uint32_t list = m_stack[slot].ref;
  int length = object(list)->length;
  int capacity = object(itemsRef(list))->length;
  if (length < capacity) return true;
  if (length >= kMaxListLength) return fail("Liste trop longue (1024 éléments au maximum).");
  int grown = clamp(capacity * 2, 4, kMaxListLength);
  uint32_t bytes = sizeof(Object) + grown * sizeof(Value);
  if (!reserve(bytes)) return false;
  list = m_stack[slot].ref;  // le tas a pu être compacté
  uint32_t buffer = bump(bytes, KindItems, (uint16_t)grown);
  Value* dst = (Value*)(m_heap + buffer + sizeof(Object));
  const Value* src = items(list);
  for (int i = 0; i < grown; i++) dst[i] = i < length ? src[i] : makeNone();
  itemsRef(list) = buffer;
  return true;
}

void Vm::markRef(uint32_t ref) {
  Object* o = object(ref);
  if (o->mark == 0) o->mark = 1;
}

void Vm::markValue(const Value& v) {
  if (v.type == Type::Str || v.type == Type::List) markRef(v.ref);
}

void Vm::forwardValue(Value& v) {
  if (v.type == Type::Str || v.type == Type::List) v.ref = (uint32_t)object(v.ref)->forward * 4;
}

// Ramasse-miettes compactant (marquage, puis glissement des objets vivants
// vers le début du tas). Les racines sont la pile et les globales. Le
// marquage est itératif (pas de récursion : la pile C est petite).
void Vm::collect() {
  for (int i = 0; i < m_sp; i++) markValue(m_stack[i]);
  for (int i = 0; i < m_globalCount; i++) markValue(m_globals[i]);
  // mark : 0 libre, 1 vivant à parcourir, 2 vivant parcouru.
  bool again = true;
  while (again) {
    again = false;
    for (uint32_t r = 0; r < m_heapTop; r += object(r)->size) {
      Object* o = object(r);
      if (o->mark != 1) continue;
      o->mark = 2;
      if (o->kind == KindList) {
        uint32_t child = itemsRef(r);
        if (object(child)->mark == 0) {
          markRef(child);
          if (child < r) again = true;
        }
      } else if (o->kind == KindItems) {
        const Value* v = (const Value*)(m_heap + r + sizeof(Object));
        for (int i = 0; i < o->length; i++) {
          if ((v[i].type == Type::Str || v[i].type == Type::List) && object(v[i].ref)->mark == 0) {
            markRef(v[i].ref);
            if (v[i].ref < r) again = true;
          }
        }
      }
    }
  }
  // Nouvelles positions.
  uint32_t top = 0;
  for (uint32_t r = 0; r < m_heapTop; r += object(r)->size) {
    Object* o = object(r);
    if (o->mark) {
      o->forward = (uint16_t)(top / 4);
      top += o->size;
    }
  }
  // Mise à jour des références.
  for (int i = 0; i < m_sp; i++) forwardValue(m_stack[i]);
  for (int i = 0; i < m_globalCount; i++) forwardValue(m_globals[i]);
  for (uint32_t r = 0; r < m_heapTop; r += object(r)->size) {
    Object* o = object(r);
    if (!o->mark) continue;
    if (o->kind == KindList) {
      itemsRef(r) = (uint32_t)object(itemsRef(r))->forward * 4;
    } else if (o->kind == KindItems) {
      Value* v = (Value*)(m_heap + r + sizeof(Object));
      for (int i = 0; i < o->length; i++) forwardValue(v[i]);
    }
  }
  // Déplacement.
  uint32_t r = 0;
  while (r < m_heapTop) {
    Object* o = object(r);
    uint32_t size = o->size;
    if (o->mark) {
      uint32_t dst = (uint32_t)o->forward * 4;
      if (dst != r) __builtin_memmove(m_heap + dst, m_heap + r, size);
      object(dst)->mark = 0;
    }
    r += size;
  }
  m_heapTop = top;
}

// --- Fonctions intégrées ---------------------------------------------------------

static const char* builtinName(uint8_t id) {
  static const char* const kNames[BuiltinCount] = {
      "len",  "str",        "int",      "float",       "abs",   "min",         "max",        "round",
      "floor", "sqrt",      "sin",      "cos",         "atan2", "random",      "millis",     "rgb",
      "key_down", "key_pressed", "clear", "rect",      "round_rect", "circle",  "ring",       "line",
      "text", "text_center", "text_width", "background", "glass", "store_get", "store_set", "exit",
      "append", "pop",      "ACCENT",   "TEXT",        "TEXT_DIM", "SURFACE"};
  return id < BuiltinCount ? kNames[id] : "?";
}

bool Vm::builtin(uint8_t id, int argc) {
  // Nombre d'arguments accepté (le compilateur le vérifie déjà).
  static const uint8_t kArity[BuiltinCount][2] = {
      {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 8}, {1, 8}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {2, 2},
      {0, 2}, {0, 0}, {3, 3}, {1, 1}, {1, 1}, {1, 1}, {5, 5}, {6, 6}, {4, 4}, {5, 5}, {6, 6}, {3, 5}, {3, 5},
      {1, 2}, {0, 0}, {4, 5}, {1, 1}, {2, 2}, {0, 0}, {2, 2}, {1, 2}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
  if (id >= kConsoleFirst || (m_console && (id == BSin || id == BCos || id == BAtan2 || id == BStr || id == BFloat))) {
    if (!m_console) return fail("Plugin abîmé (fonction intégrée inconnue).");
    return consoleBuiltin(id, argc);
  }
  if (id >= BuiltinCount) return fail("Plugin abîmé (fonction intégrée inconnue).");
  if (argc < kArity[id][0] || argc > kArity[id][1]) return fail("Plugin abîmé (nombre d'arguments).");
  Value* args = m_stack + m_sp - argc;
  Value out = makeNone();
  const char* name = builtinName(id);
  switch (id) {
    case BLen: {
      if (argc != 1) break;
      if (args[0].type == Type::List) {
        out = makeInt(object(args[0].ref)->length);
      } else if (isString(args[0])) {
        const char* d;
        int n;
        stringOf(args[0], d, n);
        out = makeInt(n);
      } else {
        return failName("len() attend un texte ou une liste, pas un ", typeName(args[0].type), -1, ".");
      }
      break;
    }
    case BStr: {
      if (argc != 1) break;
      if (isString(args[0])) {
        out = args[0];
        break;
      }
      char text[128];
      int n;
      toText(args[0], text, sizeof(text), n);
      char* dst;
      if (!newString(n, out, dst)) return false;
      __builtin_memcpy(dst, text, n);
      break;
    }
    case BInt: {
      if (argc != 1) break;
      if (isString(args[0])) {
        const char* d;
        int n;
        stringOf(args[0], d, n);
        int i = 0;
        while (i < n && d[i] == ' ') i++;
        bool negative = i < n && d[i] == '-';
        if (i < n && (d[i] == '-' || d[i] == '+')) i++;
        uint32_t value = 0;
        int digits = 0;
        for (; i < n && d[i] >= '0' && d[i] <= '9'; i++, digits++) value = value * 10 + (uint32_t)(d[i] - '0');
        while (i < n && d[i] == ' ') i++;
        if (digits == 0 || i != n || digits > 10) return fail("int() : ce texte n'est pas un nombre entier.");
        out = makeInt((int32_t)(negative ? 0u - value : value));
        break;
      }
      int32_t v;
      if (!toInt(args[0], v, name)) return false;
      out = makeInt(v);
      break;
    }
    case BFloat: {
      if (argc != 1) break;
      float f;
      if (!toFloat(args[0], f, name)) return false;
      out = makeFloat(f);
      break;
    }
    case BAbs:
      if (argc != 1) break;
      if (isIntLike(args[0])) out = makeInt(args[0].i < 0 ? (int32_t)(0u - (uint32_t)args[0].i) : args[0].i);
      else if (args[0].type == Type::Float) out = makeFloat(absf(args[0].f));
      else return failName("abs() attend un nombre, pas un ", typeName(args[0].type), -1, ".");
      break;
    case BMin:
    case BMax: {
      if (argc < 1) break;
      const Value* list = args;
      int n = argc;
      if (argc == 1) {
        if (args[0].type != Type::List) return failName(name, "() attend plusieurs valeurs ou une liste", -1, ".");
        n = object(args[0].ref)->length;
        list = items(args[0].ref);
        if (n == 0) return failName(name, "() d'une liste vide", -1, ".");
      }
      out = list[0];
      for (int i = 1; i < n; i++) {
        bool less;
        if (!compare(id == BMin ? OpLt : OpGt, list[i], out, less)) return false;
        if (less) out = list[i];
      }
      break;
    }
    case BRound:
    case BFloor: {
      if (argc != 1) break;
      float f;
      if (!toFloat(args[0], f, name)) return false;
      if (isIntLike(args[0])) {
        out = makeInt(args[0].i);
        break;
      }
      f = id == BFloor ? ffloor(f) : (f < 0 ? -ffloor(-f + 0.5f) : ffloor(f + 0.5f));
      if (!(f > -2147483648.0f && f < 2147483648.0f)) return fail("Nombre trop grand pour un entier.");
      out = makeInt((int32_t)f);
      break;
    }
    case BSqrt:
    case BSin:
    case BCos: {
      if (argc != 1) break;
      float f;
      if (!toFloat(args[0], f, name)) return false;
      if (id == BSqrt) {
        if (f < 0) return fail("sqrt() d'un nombre négatif.");
        out = makeFloat(fsqrt(f));
      } else {
        if (absf(f) > 1e6f) return failName(name, "() : angle trop grand", -1, ".");
        out = makeFloat(id == BSin ? fsin(f) : fcos(f));
      }
      break;
    }
    case BAtan2: {
      if (argc != 2) break;
      float y, x;
      if (!toFloat(args[0], y, name) || !toFloat(args[1], x, name)) return false;
      out = makeFloat(fatan2(y, x));
      break;
    }
    case BRandom: {
      if (argc == 0) {
        out = makeFloat((float)(platform::random() >> 8) * (1.0f / 16777216.0f));
      } else if (argc == 2) {
        int32_t a, b;
        if (!toInt(args[0], a, name) || !toInt(args[1], b, name)) return false;
        if (a > b) return fail("random(a, b) : a doit être inférieur ou égal à b.");
        uint32_t span = (uint32_t)b - (uint32_t)a + 1;
        uint32_t r = platform::random();
        out = makeInt((int32_t)((uint32_t)a + (span ? r % span : r)));
      } else {
        return fail("random() attend 0 ou 2 arguments.");
      }
      break;
    }
    case BMillis:
      out = makeInt((int32_t)platform::millis());
      break;
    case BRgb: {
      if (argc != 3) break;
      int32_t c[3];
      for (int i = 0; i < 3; i++) {
        float f;
        if (!toFloat(args[i], f, name)) return false;
        c[i] = (int32_t)(f < 0 ? 0 : f > 255 ? 255 : f);
      }
      out = makeInt((c[0] << 16) | (c[1] << 8) | c[2]);
      break;
    }
    case BKeyDown:
    case BKeyPressed: {
      if (argc != 1) break;
      int32_t k;
      if (!toInt(args[0], k, name)) return false;
      bool on = false;
      if (k >= 0 && k < 64 && m_host && m_host->input) {
        on = id == BKeyDown ? m_host->input->down((Key)k) : m_host->input->pressed((Key)k);
      }
      out = makeBool(on);
      break;
    }
    case BTextWidth: {
      if (argc < 1) break;
      int32_t size = 1;
      if (argc > 1 && !toInt(args[1], size, name)) return false;
      char text[128];
      int n;
      toText(args[0], text, sizeof(text), n);
      out = makeInt(Canvas::textWidth(text, clamp<int>(size, 1, 8)));
      break;
    }
    case BStoreGet:
    case BStoreSet: {
      int32_t slot;
      if (argc < 1 || !toInt(args[0], slot, name)) return false;
      if (slot < 0 || slot >= kStoreSlots) return failName(name, "() : numéro de case de 0 à 7", -1, ".");
      if (!m_host || !m_host->store) break;
      if (id == BStoreGet) {
        out = makeInt(m_host->store[slot]);
      } else {
        if (argc != 2) break;
        if (!isIntLike(args[1])) return fail("store_set() : seul un entier peut être sauvegardé.");
        m_host->store[slot] = args[1].i;
      }
      break;
    }
    case BExit:
      m_exit = true;
      m_stop = true;
      break;
    case BAppend: {
      if (argc != 2) break;
      if (args[0].type != Type::List) return failName(".append() s'utilise sur une liste, pas sur un ", typeName(args[0].type), -1, ".");
      if (!growList((int)(args - m_stack))) return false;
      Object* list = object(args[0].ref);
      items(args[0].ref)[list->length] = args[1];
      list->length++;
      break;
    }
    case BPop: {
      if (argc < 1) break;
      if (args[0].type != Type::List) return failName(".pop() s'utilise sur une liste, pas sur un ", typeName(args[0].type), -1, ".");
      Object* list = object(args[0].ref);
      int length = list->length;
      if (length == 0) return fail(".pop() sur une liste vide.");
      int32_t i = length - 1;
      if (argc == 2) {
        if (!isIntLike(args[1])) return fail(".pop() : l'indice doit être un entier.");
        i = args[1].i;
        if (!normalizeIndex(i, length)) return fail(".pop() : indice hors de la liste.");
      }
      Value* v = items(args[0].ref);
      out = v[i];
      if (length - 1 - i > (int32_t)m_budget) return fail("Le plugin met trop de temps (boucle sans fin ?)");
      m_budget -= length - 1 - i;
      for (int k = i; k < length - 1; k++) v[k] = v[k + 1];
      v[length - 1] = makeNone();
      list->length--;
      break;
    }
    case BAccent:
    case BTextColor:
    case BTextDim:
    case BSurface: {
      Color c = 0xFFFF;
      if (m_host && m_host->palette) {
        const Palette& p = *m_host->palette;
        c = id == BAccent ? p.accent : id == BTextColor ? p.text : id == BTextDim ? p.textDim : p.surface;
      }
      out = makeInt(toRgb888(c));
      break;
    }
    default:
      if (id >= BClear && id <= BGlass) {
        if (!drawBuiltin(id, args, argc)) return false;
        break;
      }
      return fail("Plugin abîmé (fonction intégrée inconnue).");
  }
  if (m_failed) return false;
  m_sp -= argc;
  m_stack[m_sp++] = out;
  return true;
}

bool Vm::drawBuiltin(uint8_t id, Value* args, int argc) {
  const char* name = builtinName(id);
  bool ok = true;
  switch (id) {
    case BClear: {
      uint16_t c;
      if (!toColor(args[0], c)) return false;
      ok = m_display.add(DisplayList::Clear, c, nullptr, 0);
      break;
    }
    case BRect:
    case BRoundRect:
    case BCircle:
    case BRing:
    case BLine: {
      float v[5];
      int n = argc - 1;
      for (int i = 0; i < n; i++) {
        if (!toFloat(args[i], v[i], name)) return false;
      }
      uint16_t c;
      if (!toColor(args[n], c)) return false;
      DisplayList::Kind kind = id == BRect ? DisplayList::Rect
                               : id == BRoundRect ? DisplayList::RoundRect
                               : id == BCircle ? DisplayList::Circle
                               : id == BRing ? DisplayList::Ring
                                             : DisplayList::Line;
      ok = m_display.add(kind, c, v, n);
      break;
    }
    case BText:
    case BTextCenter: {
      float x, y;
      int32_t size = 1;
      if (!toFloat(args[1], x, name) || !toFloat(args[2], y, name)) return false;
      if (argc > 3 && !toInt(args[3], size, name)) return false;
      uint16_t c = m_host && m_host->palette ? m_host->palette->text : 0xFFFF;
      if (argc > 4 && !toColor(args[4], c)) return false;
      char text[128];
      int n;
      toText(args[0], text, sizeof(text), n);
      if (!m_display.addText(id == BText ? DisplayList::Text : DisplayList::TextCenter, text, n, x, y,
                             clamp<int>(size, 1, 8), c)) {
        return fail("Trop de texte affiché dans une image.");
      }
      break;
    }
    case BBackground:
      ok = m_display.add(DisplayList::Background, 0, nullptr, 0);
      break;
    case BGlass: {
      float v[5] = {0, 0, 0, 0, -1};
      for (int i = 0; i < argc; i++) {
        if (!toFloat(args[i], v[i], name)) return false;
      }
      if (argc == 5 && v[4] < 0) v[4] = 0;
      ok = m_display.add(DisplayList::Glass, 0, v, 5);
      break;
    }
  }
  if (!ok) return fail("Trop de dessins dans une image (192 au maximum).");
  return true;
}

}  // namespace lw::script
