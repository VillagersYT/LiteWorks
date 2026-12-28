#include "script/compiler.h"

#include <new>

// Portage de web/js/litescript/compiler.js : mêmes étapes (analyse lexicale,
// arbre syntaxique, génération du code), mêmes messages et même bytecode.
// Les erreurs interrompent la compilation par __builtin_longjmp (l'équivalent du
// « throw » du JS) : aucun objet à détruire, l'image est remise en état par
// l'appelant.
namespace lw::script {

namespace {

// --- Outils ---------------------------------------------------------------------

uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
void wr16(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
}
void wr32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}
uint32_t align4(uint32_t n) { return (n + 3) & ~3u; }
int slen(const char* s) {
  int n = 0;
  while (s[n]) n++;
  return n;
}
bool same(const char* a, int an, const char* b, int bn) {
  if (an != bn) return false;
  for (int i = 0; i < an; i++) {
    if (a[i] != b[i]) return false;
  }
  return true;
}
bool sameZ(const char* a, int an, const char* b) { return same(a, an, b, slen(b)); }

constexpr int kMaxGlobals = 128;
constexpr int kMaxLocals = 64;
constexpr int kMaxFunctions = 255;
constexpr uint32_t kMaxCode = 65535;
constexpr int kMaxStrings = 4096;
constexpr int kMaxListLiteral = 255;
constexpr int kMaxArgs = 16;
constexpr int kMaxDepth = 48;        // imbrication (expressions, blocs)
constexpr int kMaxIndents = 32;
constexpr int kMaxBrackets = 48;
constexpr int kMaxPatches = 48;      // break / continue en attente
constexpr int kMaxDeclared = 32;     // global x dans une fonction
constexpr int kMaxEntryDefs = 16;    // def dans une entrée de la console

// --- Lexique ---------------------------------------------------------------------

enum TokType : uint8_t { TNewline, TIndent, TDedent, TEof, TInt, TFloat, TStr, TName, TKw, TOp };

// Mêmes opérateurs et même ordre que le JS (le plus long d'abord).
const char* const kOps[] = {"**=", "//=", ">>=", "<<=", "**", "//", "==", "!=", "<=", ">=", "+=", "-=", "*=",
                            "/=",  "%=",  "&=",  "|=",  "^=", "<<", ">>", "+",  "-",  "*",  "/",  "%",  "<",
                            ">",   "=",   "(",   ")",   "[",  "]",  ",",  ":",  ".",  "&",  "|",  "^",  "~"};
enum OpId : uint8_t {
  OPowEq, OFloorDivEq, OShrEq, OShlEq, OPow, OFloorDiv, OEqEq, ONotEq, OLe, OGe, OPlusEq, OMinusEq, OMulEq,
  ODivEq, OModEq, OAndEq, OOrEq, OXorEq, OShl, OShr, OPlus, OMinus, OMul, ODiv, OMod, OLt,
  OGt, OAssign, OLParen, ORParen, OLBracket, ORBracket, OComma, OColon, ODot, OAnd, OOr, OXor, OTilde,
  OCount
};

const char* const kKeywords[] = {"def",   "return", "if",     "elif",   "else",   "while",  "for",   "in",
                                 "break", "continue", "pass", "global", "and",    "or",     "not",   "True",
                                 "False", "None",   "class",  "import", "from",   "lambda", "try",   "except",
                                 "finally", "with", "yield",  "del",    "is",     "as",     "assert", "raise",
                                 "nonlocal"};
enum KwId : uint8_t {
  KDef, KReturn, KIf, KElif, KElse, KWhile, KFor, KIn, KBreak, KContinue, KPass, KGlobal, KAnd, KOr, KNot,
  KTrue, KFalse, KNone, KClass, KImport, KFrom, KLambda, KTry, KExcept, KFinally, KWith, KYield, KDel, KIs,
  KAs, KAssert, KRaise, KNonlocal, KCount
};

const char* unsupported(int kw) {
  switch (kw) {
    case KClass: return "les classes ne sont pas prises en charge";
    case KImport:
    case KFrom: return "import n'est pas nécessaire : toutes les fonctions sont déjà disponibles";
    case KLambda: return "lambda n'est pas pris en charge : utilisez def";
    case KTry:
    case KExcept:
    case KFinally: return "try / except n'est pas pris en charge";
    case KWith: return "with n'est pas pris en charge";
    case KYield: return "yield n'est pas pris en charge";
    case KDel: return "del n'est pas pris en charge (utilisez .pop())";
    case KIs: return "« is » n'est pas pris en charge : utilisez ==";
    case KAs: return "« as » n'est pas pris en charge";
    case KAssert: return "assert n'est pas pris en charge";
    case KRaise: return "raise n'est pas pris en charge";
    case KNonlocal: return "nonlocal n'est pas pris en charge (pas de fonctions imbriquées)";
    default: return nullptr;
  }
}

struct Token {
  uint8_t type;
  uint8_t id;  // opérateur ou mot-clé
  uint16_t line;
  uint16_t col;
  uint32_t start;   // position dans la source
  uint32_t length;  // longueur dans la source
  int32_t value;    // entier, ou bits du décimal
};

// Fonctions intégrées. where : 1 plugin, 2 console, 3 les deux.
struct BuiltinInfo {
  const char* name;
  uint8_t id;
  uint8_t min, max;
  uint8_t where;
};
constexpr uint8_t kPlugin = 1, kConsole = 2, kBoth = 3;

// Les entrées « console » qui redéfinissent une fonction des plugins sont
// placées avant celle-ci (int et round acceptent un 2e argument).
const BuiltinInfo kBuiltins[] = {
    {"len", BLen, 1, 1, kBoth},          {"str", BStr, 1, 1, kBoth},
    {"int", BInt, 1, 2, kConsole},       {"int", BInt, 1, 1, kPlugin},
    {"float", BFloat, 1, 1, kBoth},      {"abs", BAbs, 1, 1, kBoth},
    {"min", BMin, 1, 8, kBoth},          {"max", BMax, 1, 8, kBoth},
    {"round", BRound, 1, 2, kConsole},   {"round", BRound, 1, 1, kPlugin},
    {"floor", BFloor, 1, 1, kBoth},      {"sqrt", BSqrt, 1, 1, kBoth},
    {"sin", BSin, 1, 1, kBoth},          {"cos", BCos, 1, 1, kBoth},
    {"atan2", BAtan2, 2, 2, kBoth},      {"random", BRandom, 0, 2, kBoth},
    {"millis", BMillis, 0, 0, kBoth},    {"rgb", BRgb, 3, 3, kPlugin},
    {"key_down", BKeyDown, 1, 1, kPlugin}, {"key_pressed", BKeyPressed, 1, 1, kPlugin},
    {"clear", BClear, 1, 1, kPlugin},    {"rect", BRect, 5, 5, kPlugin},
    {"round_rect", BRoundRect, 6, 6, kPlugin}, {"circle", BCircle, 4, 4, kPlugin},
    {"ring", BRing, 5, 5, kPlugin},      {"line", BLine, 6, 6, kPlugin},
    {"text", BText, 3, 5, kPlugin},      {"text_center", BTextCenter, 3, 5, kPlugin},
    {"text_width", BTextWidth, 1, 2, kPlugin}, {"background", BBackground, 0, 0, kPlugin},
    {"glass", BGlass, 4, 5, kPlugin},    {"store_get", BStoreGet, 1, 1, kPlugin},
    {"store_set", BStoreSet, 2, 2, kPlugin}, {"exit", BExit, 0, 0, kPlugin},
    {"$append", BAppend, 2, 2, kBoth},   {"$pop", BPop, 1, 2, kBoth},
    {"$accent", BAccent, 0, 0, kPlugin}, {"$text", BTextColor, 0, 0, kPlugin},
    {"$text_dim", BTextDim, 0, 0, kPlugin}, {"$surface", BSurface, 0, 0, kPlugin},
    // Console.
    {"print", CPrint, 0, 8, kConsole},   {"tan", CTan, 1, 1, kConsole},
    {"asin", CAsin, 1, 1, kConsole},     {"acos", CAcos, 1, 1, kConsole},
    {"atan", CAtan, 1, 1, kConsole},     {"exp", CExp, 1, 1, kConsole},
    {"log", CLog, 1, 2, kConsole},       {"log10", CLog10, 1, 1, kConsole},
    {"ceil", CCeil, 1, 1, kConsole},     {"degrees", CDegrees, 1, 1, kConsole},
    {"radians", CRadians, 1, 1, kConsole}, {"hypot", CHypot, 2, 2, kConsole},
    {"gcd", CGcd, 2, 8, kConsole},       {"lcm", CLcm, 2, 8, kConsole},
    {"isprime", CIsPrime, 1, 1, kConsole}, {"factor", CFactor, 1, 1, kConsole},
    {"divisors", CDivisors, 1, 1, kConsole}, {"fact", CFact, 1, 1, kConsole},
    {"factorial", CFact, 1, 1, kConsole}, {"comb", CComb, 2, 2, kConsole},
    {"perm", CPerm, 2, 2, kConsole},     {"bin", CBin, 1, 1, kConsole},
    {"hex", CHex, 1, 1, kConsole},       {"oct", COct, 1, 1, kConsole},
    {"randint", CRandint, 2, 2, kConsole}, {"choice", CChoice, 1, 1, kConsole},
    {"uniform", CUniform, 2, 2, kConsole}, {"shuffle", CShuffle, 1, 1, kConsole},
    {"sum", CSum, 1, 1, kConsole},       {"sorted", CSorted, 1, 1, kConsole},
    {"mean", CMean, 1, 1, kConsole},     {"median", CMedian, 1, 1, kConsole},
    {"variance", CVariance, 1, 1, kConsole}, {"stdev", CStdev, 1, 1, kConsole},
    {"reversed", CReversed, 1, 1, kConsole}, {"list", CList, 1, 1, kConsole},
    {"upper", CUpper, 1, 1, kConsole},   {"lower", CLower, 1, 1, kConsole},
    {"ord", COrd, 1, 1, kConsole},       {"chr", CChr, 1, 1, kConsole},
    {"convert", CConvert, 3, 3, kConsole}, {"c2f", CC2F, 1, 1, kConsole},
    {"f2c", CF2C, 1, 1, kConsole},       {"time", CTime, 0, 0, kConsole},
    {"help", CHelp, 0, 1, kConsole},     {"type", CType, 1, 1, kConsole},
    {"bool", CBool, 1, 1, kConsole},     {"pow", CPow, 2, 2, kConsole},
};

struct MethodInfo {
  const char* name;
  uint8_t id;
  uint8_t min, max;  // objet compris
  uint8_t where;
};
const MethodInfo kMethods[] = {
    {"append", BAppend, 2, 2, kBoth},       {"pop", BPop, 1, 2, kBoth},
    {"upper", CUpper, 1, 1, kConsole},      {"lower", CLower, 1, 1, kConsole},
    {"strip", CStrip, 1, 1, kConsole},      {"split", CSplit, 1, 2, kConsole},
    {"join", CJoin, 2, 2, kConsole},        {"replace", CReplace, 3, 3, kConsole},
    {"find", CFind, 2, 2, kConsole},        {"count", CCount, 2, 2, kConsole},
    {"index", CIndex, 2, 2, kConsole},      {"startswith", CStartsWith, 2, 2, kConsole},
    {"endswith", CEndsWith, 2, 2, kConsole}, {"insert", CInsert, 3, 3, kConsole},
    {"remove", CRemove, 2, 2, kConsole},    {"sort", CSort, 1, 1, kConsole},
    {"reverse", CReverse, 1, 1, kConsole},
};

// Constantes (touches : mêmes indices que src/core/keys.h).
struct ConstInfo {
  const char* name;
  int32_t value;
};
const ConstInfo kConstants[] = {
    {"LEFT", 0},      {"UP", 1},          {"DOWN", 2},       {"RIGHT", 3},       {"OK", 4},
    {"BACK", 5},      {"EXE", 52},        {"K_SHIFT", 12},   {"K_ALPHA", 13},    {"K_XNT", 14},
    {"K_VAR", 15},    {"K_TOOLBOX", 16},  {"K_BACKSPACE", 17}, {"K_EXP", 18},    {"K_LN", 19},
    {"K_LOG", 20},    {"K_I", 21},        {"K_COMMA", 22},   {"K_POWER", 23},    {"K_SIN", 24},
    {"K_COS", 25},    {"K_TAN", 26},      {"K_PI", 27},      {"K_SQRT", 28},     {"K_SQUARE", 29},
    {"K7", 30},       {"K8", 31},         {"K9", 32},        {"K_LPAREN", 33},   {"K_RPAREN", 34},
    {"K4", 36},       {"K5", 37},         {"K6", 38},        {"K_TIMES", 39},    {"K_DIVIDE", 40},
    {"K1", 42},       {"K2", 43},         {"K3", 44},        {"K_PLUS", 45},     {"K_MINUS", 46},
    {"K0", 48},       {"K_DOT", 49},      {"K_EE", 50},      {"K_ANS", 51},      {"WIDTH", 320},
    {"HEIGHT", 240},  {"WHITE", 0xffffff}, {"BLACK", 0x000000}, {"GRAY", 0x6b7280}, {"RED", 0xef4444},
    {"ORANGE", 0xf97316}, {"YELLOW", 0xfacc15}, {"GREEN", 0x22c55e}, {"CYAN", 0x06b6d4}, {"BLUE", 0x3b82f6},
    {"PURPLE", 0xa855f7}, {"PINK", 0xec4899},
};
// Décimaux : π arrondi en 32 bits comme Float32Array([Math.PI]).
struct FloatConst {
  const char* name;
  float value;
  uint8_t where;
};
const FloatConst kFloatConstants[] = {
    {"PI", 3.14159265358979323846f, kBoth},
    {"pi", 3.14159265358979323846f, kConsole},
    {"e", 2.71828182845904523536f, kConsole},
    {"tau", 6.28318530717958647692f, kConsole},
};
const char* const kThemeConstants[][2] = {
    {"ACCENT", "$accent"}, {"TEXT", "$text"}, {"TEXT_DIM", "$text_dim"}, {"SURFACE", "$surface"}};

// --- Arbre syntaxique -----------------------------------------------------------

enum NodeKind : uint8_t {
  NExpr = 1, NAssign, NAugAssign, NIf, NWhile, NFor, NReturn, NBreak, NContinue, NPass, NGlobal, NDef,
  NInt, NFloat, NStr, NBool, NNone, NName, NList, NIndex, NUnary, NBinary, NCompare, NBoolOp, NIfExp,
  NMethod, NCall, NSlice
};
enum UnaryOp : uint8_t { UNeg, UPlus, UBitNot, UNot };
constexpr uint8_t kOpIn = 200, kOpNotIn = 201;  // comparaisons « in » (console)

// Chaîne de caractères : décimal correctement arrondi (chemin rapide exact
// quand c'est possible, comme parseFloat puis Float32Array en JS).
float parseDecimal(const char* s, int n) {
  uint64_t m = 0;
  int digits = 0, exp10 = 0, i = 0;
  bool frac = false;
  for (; i < n; i++) {
    char c = s[i];
    if (c == '_') continue;
    if (c == '.') {
      frac = true;
      continue;
    }
    if (c == 'e' || c == 'E') break;
    int d = c - '0';
    if (digits < 19) {
      m = m * 10 + (uint64_t)d;
      if (m) digits++;
      if (frac) exp10--;
    } else if (!frac) {
      exp10++;
    }
  }
  if (i < n) {
    i++;
    bool neg = false;
    if (i < n && (s[i] == '+' || s[i] == '-')) neg = s[i++] == '-';
    int e = 0;
    for (; i < n; i++) {
      if (e < 100000) e = e * 10 + (s[i] - '0');
    }
    exp10 += neg ? -e : e;
  }
  if (m == 0) return 0.0f;
  static const double kPow10[] = {1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
                                  1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
  double d = (double)m;
  if (m < (1ull << 53) && exp10 >= -22 && exp10 <= 22) {
    d = exp10 < 0 ? d / kPow10[-exp10] : d * kPow10[exp10];
  } else {
    int e = exp10;
    while (e > 0 && d < 1e300) {
      int k = e > 22 ? 22 : e;
      d *= kPow10[k];
      e -= k;
    }
    while (e < 0 && d > 1e-300) {
      int k = -e > 22 ? 22 : -e;
      d /= kPow10[k];
      e += k;
    }
    if (e > 0) d = 1e300 * 1e300;
    if (e < 0) d = 0;
  }
  if (d >= 3.4028235677973366e38) return __builtin_inff();
  return (float)d;
}

uint32_t floatBits(float f) {
  uint32_t u;
  __builtin_memcpy(&u, &f, 4);
  return u;
}

bool isDigitC(char c) { return c >= '0' && c <= '9'; }

}  // namespace

// --- Image ------------------------------------------------------------------------

uint32_t Image::sizeFor(const ImageLimits& l) {
  uint32_t offStrings = align4(kHeaderSize + l.functions * 8u);
  uint32_t offNames = align4(offStrings + l.strings * 4u);
  uint32_t offData = align4(offNames + l.globals * 2u);
  uint32_t offCode = align4(offData + l.stringBytes);
  uint32_t offLines = align4(offCode + l.code);
  return offLines + l.lines * 4u;
}

bool Image::init(uint8_t* buffer, uint32_t size, const ImageLimits& l) {
  if (!buffer || size < sizeFor(l)) return false;
  m_buf = buffer;
  m_size = sizeFor(l);
  m_limits = l;
  m_offFunctions = kHeaderSize;
  m_offStrings = align4(kHeaderSize + l.functions * 8u);
  m_offNames = align4(m_offStrings + l.strings * 4u);
  m_offStringData = align4(m_offNames + l.globals * 2u);
  m_offCode = align4(m_offStringData + l.stringBytes);
  m_offLines = align4(m_offCode + l.code);
  clear();
  return true;
}

void Image::clear() {
  functionCount = stringCount = globalCount = 0;
  stringBytes = codeSize = lineCount = 0;
  for (uint32_t i = 0; i < kHeaderSize; i++) m_buf[i] = 0;
}

void Image::writeHeader(uint16_t update, uint16_t onBack) {
  uint8_t* h = m_buf;
  h[0] = 'L';
  h[1] = 'S';
  h[2] = 'B';
  h[3] = '1';
  wr16(h + 4, kFormatVersion);
  wr16(h + 6, 0);
  wr16(h + 8, globalCount);
  wr16(h + 10, functionCount);
  wr16(h + 12, stringCount);
  wr16(h + 14, update);
  wr16(h + 16, onBack);
  wr16(h + 18, 0);
  wr32(h + 20, m_offFunctions);
  wr32(h + 24, m_offStrings);
  wr32(h + 28, m_offNames);
  wr32(h + 32, m_offCode);
  wr32(h + 36, codeSize);
  wr32(h + 40, m_offLines);
  wr32(h + 44, lineCount);
}

void Image::stringAt(int index, const char*& s, int& n) const {
  uint32_t at = rd32(m_buf + m_offStrings + index * 4);
  n = rd16(m_buf + at);
  s = (const char*)(m_buf + at + 2);
}

int Image::findString(const char* s, int n) const {
  for (int i = 0; i < stringCount; i++) {
    const char* t;
    int tn;
    stringAt(i, t, tn);
    if (same(s, n, t, tn)) return i;
  }
  return -1;
}

int Image::addString(const char* s, int n) {
  if (stringCount >= m_limits.strings || stringBytes + 2 + (uint32_t)n > m_limits.stringBytes) return -1;
  uint32_t at = m_offStringData + stringBytes;
  wr16(m_buf + at, (uint32_t)n);
  if (s != (const char*)(m_buf + at + 2)) __builtin_memmove(m_buf + at + 2, s, n);
  wr32(m_buf + m_offStrings + stringCount * 4, at);
  stringBytes += 2 + n;
  return stringCount++;
}

void Image::setFunction(int i, uint32_t start, uint8_t params, uint8_t locals, uint16_t name) {
  uint8_t* f = m_buf + m_offFunctions + i * 8;
  wr32(f, start);
  f[4] = params;
  f[5] = locals;
  wr16(f + 6, name);
}
uint32_t Image::functionStart(int i) const { return rd32(m_buf + m_offFunctions + i * 8); }
uint8_t Image::functionParams(int i) const { return m_buf[m_offFunctions + i * 8 + 4]; }
uint16_t Image::functionName(int i) const { return rd16(m_buf + m_offFunctions + i * 8 + 6); }
void Image::setGlobalName(int i, uint16_t str) { wr16(m_buf + m_offNames + i * 2, str); }
uint16_t Image::globalName(int i) const { return rd16(m_buf + m_offNames + i * 2); }

uint32_t Image::functionEnd(int i) const {
  uint32_t start = functionStart(i), end = codeSize;
  for (int k = 1; k < functionCount; k++) {
    uint32_t s = functionStart(k);
    if (k != i && s > start && s < end) end = s;
  }
  return end;
}

void Image::removeCode(uint32_t start, uint32_t end) {
  if (end <= start || end > codeSize) return;
  uint32_t length = end - start;
  uint8_t* c = code();
  // Sauts du code déplacé (aucun saut ne sort de sa fonction).
  for (uint32_t pc = end; pc < codeSize;) {
    uint8_t op = c[pc];
    if (op >= OpJump && op <= OpJumpIfTrueOrPop && pc + 2 < codeSize) {
      uint32_t t = rd16(c + pc + 1);
      if (t >= end) wr16(c + pc + 1, t - length);
    }
    pc += 1 + operandSize(op);
  }
  __builtin_memmove(c + start, c + end, codeSize - end);
  codeSize -= length;
  for (int i = 0; i < functionCount; i++) {
    uint32_t s = functionStart(i);
    if (s >= end) wr32(m_buf + m_offFunctions + i * 8, s - length);
  }
  uint32_t kept = 0;
  for (uint32_t i = 0; i < lineCount; i++) {
    uint8_t* e = lineAt((int)i);
    uint32_t pc = rd16(e);
    if (pc >= start && pc < end) continue;
    uint8_t* dst = lineAt((int)kept++);
    wr16(dst, pc >= end ? pc - length : pc);
    wr16(dst + 2, rd16(e + 2));
  }
  lineCount = kept;
}

// --- Compilateur ------------------------------------------------------------------

namespace {

class Unit {
 public:
  Unit(Compiler::Mode mode, const char* src, int length, Image& image, Compiler::Workspace& ws, CompileError& err)
      : m_mode(mode), m_src(src), m_len((uint32_t)length), m_image(image), m_ws(ws), m_err(err) {}

  bool console() const { return m_mode == Compiler::Mode::Console; }

  // Étapes (renvoient seulement en cas de succès ; sinon longjmp vers m_jump).
  void lexAll();          // erreurs lexicales d'abord, comme le JS
  uint16_t parseProgram();
  void compileProgram(uint16_t program, uint16_t& update, uint16_t& onBack);
  void compileConsole(uint16_t program);

  // Reprise après une erreur (__builtin_setjmp : aucune bibliothèque).
  void* m_jump[5];

  // Pour la console : début du code et des lignes de l'entrée.
  uint32_t m_entryCode = 0, m_entryLines = 0;
  struct PendingDef {
    uint16_t node;
    uint16_t index;
    bool redefine;
    uint32_t oldStart, oldEnd;
    uint32_t start;
    uint8_t locals;
  };
  PendingDef m_defs[kMaxEntryDefs];
  int m_defCount = 0;

 private:
  // ---- Erreurs.
  struct Msg {
    char* out;
    int cap;
    int n;
    void put(const char* s) {
      while (*s && n < cap - 1) out[n++] = *s++;
      out[n] = 0;
    }
    void put(const char* s, int len) {
      for (int i = 0; i < len && n < cap - 1; i++) out[n++] = s[i];
      out[n] = 0;
    }
    void putInt(int v) {
      char d[12];
      int k = 0;
      uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
      do {
        d[k++] = (char)('0' + u % 10);
        u /= 10;
      } while (u);
      if (v < 0) put("-");
      while (k) {
        char c[2] = {d[--k], 0};
        put(c);
      }
    }
  };
  Msg msg() {
    m_err.message[0] = 0;
    return Msg{m_err.message, (int)sizeof(m_err.message), 0};
  }
  [[noreturn]] __attribute__((noinline)) void raise(int line, int col) {
    m_err.line = line;
    m_err.column = col;
    __builtin_longjmp(m_jump, 1);
  }
  [[noreturn]] void failAt(int line, int col, const char* text) {
    Msg m = msg();
    m.put(text);
    raise(line, col);
  }
  [[noreturn]] void fail(uint16_t node, const char* text) {
    if (!node) failAt(1, 1, text);
    failAt(N(node).line, N(node).col, text);
  }
  [[noreturn]] void failTok(const Token& t, const char* text) { failAt(t.line, t.col, text); }

  // ---- Lexique.
  char at(uint32_t i) const {
    if (i < m_len) return m_src[i];
    if (i == m_len && m_addNewline) return '\n';
    return 0;
  }
  uint32_t srcLength() const { return m_len + (m_addNewline ? 1 : 0); }
  int columnOf(uint32_t i) const {
    int col = 1;
    for (uint32_t k = m_lineStart; k < i && k < m_len; k++) {
      if (((uint8_t)m_src[k] & 0xC0) != 0x80) col++;
    }
    return col;
  }
  bool letterAt(uint32_t i, uint32_t& size) const;
  void lexReset();
  void lexNext(Token& t);
  void lexToken(Token& t);
  void push(Token& t, uint8_t type, int col, uint32_t start, uint32_t length, int32_t value = 0, uint8_t id = 0) {
    t.type = type;
    t.id = id;
    t.line = (uint16_t)(m_line > 65535 ? 65535 : m_line);
    t.col = (uint16_t)(col > 65535 ? 65535 : col);
    t.start = start;
    t.length = length;
    t.value = value;
    m_any = true;
    m_lastType = type;
  }
  [[noreturn]] void lexFail(int col, const char* text) {
    Msg m = msg();
    m.put(text);
    raise(m_line, col);
  }

  bool m_addNewline = false;
  uint32_t m_i = 0, m_lineStart = 0;
  int m_line = 1, m_depth = 0;
  bool m_atLineStart = true;
  uint16_t m_indents[kMaxIndents];
  int m_indentCount = 0;
  struct Bracket {
    uint8_t op;
    uint16_t line, col;
  };
  Bracket m_brackets[kMaxBrackets];
  int m_bracketCount = 0;
  int m_pendingDedents = 0;
  bool m_pendingIndent = false;
  int m_pendingCol = 0;
  int m_endPhase = 0;
  bool m_any = false;
  uint8_t m_lastType = TEof;

  // ---- Analyse syntaxique.
  Token m_tok[3];
  int m_tokCount = 0;
  const Token& peek(int k = 0) {
    while (m_tokCount <= k) lexNext(m_tok[m_tokCount++]);
    return m_tok[k];
  }
  Token next() {
    const Token t = peek();
    if (t.type != TEof) {
      m_tok[0] = m_tok[1];
      m_tok[1] = m_tok[2];
      m_tokCount--;
    }
    return t;
  }
  bool is(uint8_t type) { return peek().type == type; }
  bool isOp(uint8_t op) { return peek().type == TOp && peek().id == op; }
  bool isKw(uint8_t kw) { return peek().type == TKw && peek().id == kw; }
  void describe(Msg& m, const Token& t);
  Token expectOp(uint8_t op, const char* context, const char* name = nullptr, int nameLength = 0);
  Token expectName(const char* context);
  void expectNewline();

  Node& N(uint16_t i) { return m_ws.nodes[i]; }
  uint16_t node(uint8_t kind, const Token& t) { return node(kind, t.line, t.col); }
  uint16_t node(uint8_t kind, int line, int col);
  void enter() {
    if (++m_nesting > kMaxDepth) failAt(peek().line, peek().col, "programme trop imbriqué");
  }
  void leave() { m_nesting--; }

  uint16_t parseBlock(const char* what, const char* name = nullptr, int nameLength = 0);
  uint16_t parseStatement();
  uint16_t parseDef();
  uint16_t parseIf();
  uint16_t parseFor();
  uint16_t parseSimple();
  void checkTarget(uint16_t e);
  uint16_t parseExpr();
  uint16_t parseOr();
  uint16_t parseAnd();
  uint16_t parseNot();
  uint16_t parseCompare();
  uint16_t parseBinary(int level);
  uint16_t parseUnary();
  uint16_t parsePower();
  uint16_t parseArgs();
  uint16_t parsePostfix();
  uint16_t parseAtom();

  int m_nodeCount = 1;
  int m_nesting = 0;

  // ---- Noms.
  const char* nameOf(uint16_t n, int& length) {
    length = N(n).aux;
    return m_src + N(n).value;
  }
  const BuiltinInfo* builtin(const char* s, int n, bool anyMode = false) const;
  const MethodInfo* method(const char* s, int n) const;
  bool isConstant(const char* s, int n) const;
  const FloatConst* floatConstant(const char* s, int n) const;
  const char* themeConstant(const char* s, int n) const;
  void checkUserName(const char* s, int n, uint16_t at, const char* what = nullptr);

  // Globales et fonctions (noms : source en mode Programme, textes de l'image
  // en mode Console).
  void globalNameBytes(int i, const char*& s, int& n);
  int findGlobal(const char* s, int n);
  int addGlobal(const char* s, int n, uint16_t at);
  int hiddenGlobal(uint16_t at);
  int findFunction(const char* s, int n, int* params);  // -1 si absente

  // ---- Génération.
  struct Var {
    bool global;
    int index;
  };
  void emit(uint8_t b) {
    if (m_image.codeSize >= m_image.m_limits.code) codeFull();
    m_image.code()[m_image.codeSize++] = b;
  }
  void emit16(uint32_t v) {
    emit((uint8_t)v);
    emit((uint8_t)(v >> 8));
  }
  void emit32(uint32_t v) {
    for (int i = 0; i < 4; i++) emit((uint8_t)(v >> (8 * i)));
  }
  [[noreturn]] void codeFull() {
    fail(0, console() ? "mémoire de la console pleine (code) : tapez reset" : "programme trop long (64 Ko de bytecode au maximum)");
  }
  uint32_t here() const { return m_image.codeSize; }
  uint32_t jump(uint8_t op) {
    emit(op);
    emit16(0);
    return here() - 2;
  }
  void patch(uint32_t at, uint32_t target) { wr16(m_image.code() + at, target); }
  void setLine(int line);
  int m_lastLine = -1;

  int stringConst(const char* s, int n, uint16_t at);
  int stringLiteral(uint16_t node);

  void collectAssigned(uint16_t body, uint16_t* out, int& count, int cap, uint16_t* globalsOut, int* globalsCount);
  struct Scope {
    bool isModule;
    int nLocals, maxLocals;
    uint32_t localOff[kMaxLocals];
    uint8_t localLen[kMaxLocals];
    uint32_t declOff[kMaxDeclared];
    uint8_t declLen[kMaxDeclared];
    int declCount;
    int loopDepth;
    int patchBase;
  };
  Scope m_scope;
  struct Patch {
    uint32_t at;
    uint8_t loop;
    uint8_t isBreak;
  };
  Patch m_patches[kMaxPatches];
  int m_patchCount = 0;
  int m_hiddenCount = 0;

  int localIndex(const char* s, int n) const;
  bool declaredGlobal(const char* s, int n) const;
  void compileFunction(int index, uint16_t params, uint16_t body, bool isModule, uint16_t def, uint8_t& locals);
  Var hidden(uint16_t at);
  void releaseHidden(const Var& v) {
    if (!v.global) m_scope.nLocals--;
  }
  void loadVar(const Var& v) {
    emit(v.global ? OpLoadGlobal : OpLoadLocal);
    emit((uint8_t)v.index);
  }
  void storeVar(const Var& v) {
    emit(v.global ? OpStoreGlobal : OpStoreLocal);
    emit((uint8_t)v.index);
  }
  Var resolve(const char* s, int n, uint16_t at, bool forStore);
  void block(uint16_t body);
  void statement(uint16_t s);
  void forStatement(uint16_t s);
  void addPatch(uint32_t at, bool isBreak);
  void closeLoop(uint32_t continueTarget, uint32_t breakTarget);
  void pushInt(int32_t v);
  void callBuiltin(const char* name, int nameLength, const BuiltinInfo* b, int argc, uint16_t at, bool method = false);
  void expr(uint16_t e);
  void exprCall(uint16_t e);
  int countList(uint16_t first) {
    int n = 0;
    for (uint16_t k = first; k; k = N(k).next) n++;
    return n;
  }

  Compiler::Mode m_mode;
  const char* m_src;
  uint32_t m_len;
  Image& m_image;
  Compiler::Workspace& m_ws;
  CompileError& m_err;
  int m_depthExpr = 0;  // récursion de la génération
  uint16_t m_program = 0;
};

// --- Lexique ---------------------------------------------------------------------

bool Unit::letterAt(uint32_t i, uint32_t& size) const {
  char c = at(i);
  size = 1;
  if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_') return true;
  uint8_t b = (uint8_t)c;
  if (b < 0xC0 || i >= m_len) return false;
  // Caractère UTF-8 : décode le code.
  uint32_t cp;
  int extra;
  if (b < 0xE0) {
    cp = b & 0x1F;
    extra = 1;
  } else if (b < 0xF0) {
    cp = b & 0x0F;
    extra = 2;
  } else {
    cp = b & 0x07;
    extra = 3;
  }
  for (int k = 1; k <= extra; k++) {
    if (i + k >= m_len || ((uint8_t)m_src[i + k] & 0xC0) != 0x80) return false;
    cp = (cp << 6) | ((uint8_t)m_src[i + k] & 0x3F);
  }
  size = 1 + extra;
  if (cp == 0xAA || cp == 0xB5 || cp == 0xBA) return true;
  return cp >= 0xC0 && cp < 0x2000 && cp != 0xD7 && cp != 0xF7;
}

void Unit::lexReset() {
  m_addNewline = m_len == 0 || m_src[m_len - 1] != '\n';
  if (m_len == 0) m_addNewline = false;
  m_i = 0;
  m_lineStart = 0;
  m_line = 1;
  m_depth = 0;
  m_atLineStart = true;
  m_indents[0] = 0;
  m_indentCount = 1;
  m_bracketCount = 0;
  m_pendingDedents = 0;
  m_pendingIndent = false;
  m_endPhase = 0;
  m_any = false;
  m_lastType = TEof;
  m_tokCount = 0;
}

void Unit::lexAll() {
  lexReset();
  Token t;
  do {
    lexNext(t);
  } while (t.type != TEof);
  lexReset();
}

void Unit::lexNext(Token& t) {
  if (m_pendingIndent) {
    m_pendingIndent = false;
    push(t, TIndent, m_pendingCol, m_i, 0);
    return;
  }
  if (m_pendingDedents > 0) {
    m_pendingDedents--;
    push(t, TDedent, m_pendingCol, m_i, 0);
    return;
  }
  lexToken(t);
}

void Unit::lexToken(Token& t) {
  uint32_t length = srcLength();
  while (m_i < length) {
    if (m_atLineStart && m_depth == 0) {
      int width = 0;
      uint32_t j = m_i;
      while (at(j) == ' ' || at(j) == '\t') {
        width += at(j) == '\t' ? 4 - (width % 4) : 1;
        j++;
      }
      if (at(j) == '\n' || at(j) == '#' || j >= length) {
        // Ligne vide ou commentaire : n'influe pas sur l'indentation.
        while (j < length && at(j) != '\n') j++;
        m_i = j + 1;
        m_line++;
        m_lineStart = m_i;
        continue;
      }
      int col0 = columnOf(j);
      int top = m_indents[m_indentCount - 1];
      m_i = j;
      m_atLineStart = false;
      if (width > top) {
        if (m_indentCount >= kMaxIndents) lexFail(col0, "programme trop imbriqué");
        m_indents[m_indentCount++] = (uint16_t)(width > 65535 ? 65535 : width);
        push(t, TIndent, col0, j, 0);
        return;
      }
      if (width < top) {
        int dedents = 0;
        while (width < m_indents[m_indentCount - 1]) {
          m_indentCount--;
          dedents++;
        }
        if (width != m_indents[m_indentCount - 1]) {
          lexFail(col0, "indentation incohérente : ce retrait ne correspond à aucun bloc précédent");
        }
        m_pendingDedents = dedents - 1;
        m_pendingCol = col0;
        push(t, TDedent, col0, j, 0);
        return;
      }
    }
    char c = at(m_i);
    int col = columnOf(m_i);
    if (c == '\n') {
      bool emitted = false;
      if (m_depth == 0) {
        push(t, TNewline, col, m_i, 1);
        emitted = true;
      }
      m_i++;
      m_line++;
      m_lineStart = m_i;
      m_atLineStart = m_depth == 0;
      if (emitted) {
        // Le jeton garde la ligne où il a été lu.
        t.line = (uint16_t)(m_line - 1 > 65535 ? 65535 : m_line - 1);
        return;
      }
      continue;
    }
    if (c == ' ' || c == '\t' || c == '\r') {
      m_i++;
      continue;
    }
    if (c == '#') {
      while (m_i < length && at(m_i) != '\n') m_i++;
      continue;
    }
    if (c == '\\' && at(m_i + 1) == '\n') {
      m_i += 2;
      m_line++;
      m_lineStart = m_i;
      continue;
    }
    uint32_t size;
    if (isDigitC(c) || (c == '.' && isDigitC(at(m_i + 1)))) {
      uint32_t start = m_i;
      bool isFloat = false;
      int32_t value = 0;
      if (c == '0' && (at(m_i + 1) == 'x' || at(m_i + 1) == 'X' || at(m_i + 1) == 'b' || at(m_i + 1) == 'B')) {
        bool hex = at(m_i + 1) == 'x' || at(m_i + 1) == 'X';
        m_i += 2;
        uint64_t v = 0;
        int digits = 0;
        for (;;) {
          char d = at(m_i);
          int k;
          if (d >= '0' && d <= '9') k = d - '0';
          else if (hex && d >= 'a' && d <= 'f') k = d - 'a' + 10;
          else if (hex && d >= 'A' && d <= 'F') k = d - 'A' + 10;
          else if (d == '_') k = -1;
          else break;
          if (!hex && k > 1) break;
          m_i++;
          if (k < 0) continue;
          digits++;
          if (v <= 0xFFFFFFFFull) v = v * (hex ? 16 : 2) + (uint64_t)k;
        }
        if (!digits) lexFail(col, hex ? "nombre hexadécimal incomplet" : "nombre binaire incomplet");
        if (v > 0xFFFFFFFFull) lexFail(col, "nombre trop grand (32 bits au maximum)");
        value = (int32_t)(uint32_t)v;
      } else {
        while (isDigitC(at(m_i)) || at(m_i) == '_') m_i++;
        if (at(m_i) == '.' && at(m_i + 1) != '.') {
          isFloat = true;
          m_i++;
          while (isDigitC(at(m_i)) || at(m_i) == '_') m_i++;
        }
        if (at(m_i) == 'e' || at(m_i) == 'E') {
          uint32_t k = m_i + 1;
          if (at(k) == '+' || at(k) == '-') k++;
          if (isDigitC(at(k))) {
            isFloat = true;
            m_i = k;
            while (isDigitC(at(m_i))) m_i++;
          }
        }
        if (isFloat) {
          value = (int32_t)floatBits(parseDecimal(m_src + start, (int)(m_i - start)));
        } else {
          // Texte sans les « _ ».
          char text[24];
          int n = 0;
          bool longText = false, nonZero = false;
          for (uint32_t k = start; k < m_i; k++) {
            if (at(k) == '_') continue;
            if (n < (int)sizeof(text) - 1) text[n++] = at(k);
            else longText = true;
          }
          text[n] = 0;
          for (int k = 1; k < n; k++) nonZero = nonZero || (text[k] >= '1' && text[k] <= '9');
          if (n > 1 && text[0] == '0' && (nonZero || longText)) {
            Msg m = msg();
            m.put("un nombre entier ne commence pas par 0 (écrivez ");
            int z = 0;
            while (z < n && text[z] == '0') z++;
            m.put(text + z);
            m.put(")");
            raise(m_line, col);
          }
          uint64_t v = 0;
          for (int k = 0; k < n && v <= 0xFFFFFFFFull; k++) v = v * 10 + (uint64_t)(text[k] - '0');
          if (longText || v > 2147483647ull) {
            Msg m = msg();
            m.put("nombre entier trop grand (2147483647 au maximum ; écrivez ");
            m.put(text);
            m.put(".0 pour un décimal)");
            raise(m_line, col);
          }
          value = (int32_t)v;
        }
      }
      if (letterAt(m_i, size)) lexFail(columnOf(m_i), "nombre mal écrit");
      push(t, isFloat ? TFloat : TInt, col, start, m_i - start, value);
      return;
    }
    if (letterAt(m_i, size)) {
      uint32_t start = m_i;
      while (m_i < length && (letterAt(m_i, size) || isDigitC(at(m_i)))) m_i += size;
      int n = (int)(m_i - start);
      if (n > 255) lexFail(col, "nom trop long (255 octets au maximum)");
      for (int k = 0; k < KCount; k++) {
        if (sameZ(m_src + start, n, kKeywords[k])) {
          push(t, TKw, col, start, n, 0, (uint8_t)k);
          return;
        }
      }
      push(t, TName, col, start, n);
      return;
    }
    if (c == '"' || c == '\'') {
      char quote = c;
      uint32_t start = m_i;
      if (at(m_i + 1) == quote && at(m_i + 2) == quote) {
        lexFail(col, quote == '"' ? "les textes sur plusieurs lignes (\"\"\") ne sont pas pris en charge"
                                  : "les textes sur plusieurs lignes (''') ne sont pas pris en charge");
      }
      m_i++;
      for (;;) {
        if (m_i >= length || at(m_i) == '\n') {
          lexFail(col, quote == '"' ? "texte non terminé : il manque le guillemet \""
                                    : "texte non terminé : il manque le guillemet '");
        }
        char ch = at(m_i);
        if (ch == quote) {
          m_i++;
          break;
        }
        if (ch == '\\') {
          char e = at(m_i + 1);
          uint32_t slash = m_i;
          m_i += 2;
          auto hex = [](char h) { return isDigitC(h) || (h >= 'a' && h <= 'f') || (h >= 'A' && h <= 'F'); };
          if (e == 'n' || e == 't' || e == '\\' || e == '\'' || e == '"' || e == '0') continue;
          if (e == 'x' && hex(at(m_i)) && hex(at(m_i + 1))) {
            m_i += 2;
            continue;
          }
          if (e == '\n') {
            m_line++;
            m_lineStart = m_i;
            continue;
          }
          Msg m = msg();
          m.put("séquence d'échappement inconnue : \\");
          if (e && slash + 1 < m_len) {
            uint32_t k = slash + 1, end = k + 1;
            while (end < m_len && ((uint8_t)m_src[end] & 0xC0) == 0x80) end++;
            m.put(m_src + k, (int)(end - k));
          }
          raise(m_line, columnOf(slash));
        }
        m_i++;
      }
      push(t, TStr, col, start, m_i - start);
      return;
    }
    int op = -1;
    for (int o = 0; o < OCount; o++) {
      int n = slen(kOps[o]);
      bool match = true;
      for (int k = 0; k < n && match; k++) match = at(m_i + k) == kOps[o][k];
      if (match) {
        op = o;
        break;
      }
    }
    if (op < 0) {
      if (c == '!') lexFail(col, "« ! » n'existe pas : utilisez not");
      if (c == '{' || c == '}') lexFail(col, "les dictionnaires { } ne sont pas pris en charge");
      Msg m = msg();
      m.put("caractère inattendu « ");
      uint32_t end = m_i + 1;
      while (end < m_len && ((uint8_t)m_src[end] & 0xC0) == 0x80) end++;
      m.put(m_src + m_i, (int)(end - m_i));
      m.put(" »");
      raise(m_line, col);
    }
    if (op == OLParen || op == OLBracket) {
      if (m_bracketCount >= kMaxBrackets) lexFail(col, "programme trop imbriqué");
      m_brackets[m_bracketCount++] = Bracket{(uint8_t)op, (uint16_t)(m_line > 65535 ? 65535 : m_line), (uint16_t)col};
      m_depth++;
    } else if (op == ORParen || op == ORBracket) {
      if (m_bracketCount == 0) {
        lexFail(col, op == ORParen ? "« ) » sans « ( » correspondant" : "« ] » sans « [ » correspondant");
      }
      Bracket open = m_brackets[--m_bracketCount];
      if ((open.op == OLParen) != (op == ORParen)) {
        Msg m = msg();
        m.put(op == ORParen ? "« ) » ne correspond pas à « [ » (ligne " : "« ] » ne correspond pas à « ( » (ligne ");
        m.putInt(open.line);
        m.put(")");
        raise(m_line, col);
      }
      m_depth--;
    }
    uint32_t start = m_i;
    m_i += (uint32_t)slen(kOps[op]);
    push(t, TOp, col, start, m_i - start, 0, (uint8_t)op);
    return;
  }
  // Fin de la source.
  if (m_endPhase == 0) {
    m_endPhase = 1;
    if (m_bracketCount) {
      const Bracket& b = m_brackets[m_bracketCount - 1];
      Msg m = msg();
      m.put(b.op == OLParen ? "« ( » jamais refermé" : "« [ » jamais refermé");
      raise(b.line, b.col);
    }
    if (m_any && m_lastType != TNewline) {
      push(t, TNewline, 1, m_i, 0);
      return;
    }
  }
  if (m_indentCount > 1) {
    m_indentCount--;
    push(t, TDedent, 1, m_i, 0);
    return;
  }
  push(t, TEof, 1, m_i, 0);
}

// --- Analyse syntaxique -----------------------------------------------------------

uint16_t Unit::node(uint8_t kind, int line, int col) {
  if (m_nodeCount >= m_ws.nodeCapacity || m_nodeCount >= 65535) {
    failAt(line, col, console() ? "entrée trop longue pour la console" : "programme trop long");
  }
  uint16_t i = (uint16_t)m_nodeCount++;
  Node& n = N(i);
  n.kind = kind;
  n.op = 0;
  n.line = (uint16_t)line;
  n.col = (uint16_t)col;
  n.a = n.b = n.c = n.next = 0;
  n.aux = 0;
  n.value = 0;
  return i;
}

void Unit::describe(Msg& m, const Token& t) {
  switch (t.type) {
    case TNewline: m.put("la fin de la ligne"); return;
    case TIndent: m.put("un retrait (indentation) inattendu"); return;
    case TDedent: m.put("la fin du bloc"); return;
    case TEof: m.put("la fin du programme"); return;
    case TStr: m.put("un texte"); return;
    case TInt:
    case TFloat:
      m.put("le nombre ");
      m.put(m_src + t.start, (int)t.length);
      return;
    default:
      m.put("« ");
      m.put(m_src + t.start, (int)t.length);
      m.put(" »");
  }
}

Token Unit::expectOp(uint8_t op, const char* context, const char* name, int nameLength) {
  if (!isOp(op)) {
    Token t = peek();
    Msg m = msg();
    m.put("« ");
    m.put(kOps[op]);
    m.put(" » attendu");
    if (context) {
      m.put(" ");
      m.put(context);
      if (name) {
        m.put(name, nameLength);
        m.put("(...)");
      }
    }
    m.put(", trouvé ");
    describe(m, t);
    raise(t.line, t.col);
  }
  return next();
}

Token Unit::expectName(const char* context) {
  Token t = peek();
  if (t.type != TName) {
    Msg m = msg();
    if (t.type == TKw) {
      m.put("« ");
      m.put(kKeywords[t.id]);
      m.put(" » est un mot réservé, il ne peut pas servir de nom");
      if (context) {
        m.put(" (");
        m.put(context);
        m.put(")");
      }
      raise(t.line, t.col);
    }
    m.put("nom attendu");
    if (context) {
      m.put(" ");
      m.put(context);
    }
    m.put(", trouvé ");
    describe(m, t);
    raise(t.line, t.col);
  }
  return next();
}

void Unit::expectNewline() {
  Token t = peek();
  if (t.type == TNewline) {
    next();
    return;
  }
  if (t.type == TEof || t.type == TDedent) return;
  if (t.type == TOp && t.id == OAssign) failTok(t, "affectation inattendue ici");
  if (t.type == TOp && t.id == OComma) {
    failTok(t, "virgule inattendue (les tuples et l'affectation multiple a, b = ... ne sont pas pris en charge)");
  }
  if (t.type == TOp && t.id == OColon) failTok(t, "« : » inattendu");
  Msg m = msg();
  m.put("fin de ligne attendue, trouvé ");
  describe(m, t);
  m.put(" (opérateur ou parenthèse manquant ?)");
  raise(t.line, t.col);
}

uint16_t Unit::parseProgram() {
  uint16_t head = 0, tail = 0;
  while (!is(TEof)) {
    if (is(TNewline)) {
      next();
      continue;
    }
    if (is(TIndent)) failTok(peek(), "retrait (indentation) inattendu");
    uint16_t s = parseStatement();
    if (tail) N(tail).next = s;
    else head = s;
    tail = s;
  }
  return head;
}

uint16_t Unit::parseBlock(const char* what, const char* name, int nameLength) {
  expectOp(OColon, name ? "après def " : (what[0] == 'w'   ? "après while"
                                          : what[0] == 'i' ? "après if"
                                          : what[0] == 'e' ? "après else"
                                                           : "après for"),
           name, nameLength);
  if (!is(TNewline)) {
    // Bloc d'une ligne : « if x: return 1 ».
    return parseSimple();
  }
  next();
  if (!is(TIndent)) {
    Msg m = msg();
    m.put("bloc vide ou non indenté après ");
    if (name) {
      m.put("def ");
      m.put(name, nameLength);
      m.put("(...)");
    } else {
      m.put(what);
    }
    m.put(" (ajoutez des espaces en début de ligne, ou pass)");
    raise(peek().line, peek().col);
  }
  next();
  enter();
  uint16_t head = 0, tail = 0;
  while (!is(TDedent) && !is(TEof)) {
    if (is(TNewline)) {
      next();
      continue;
    }
    if (is(TIndent)) failTok(peek(), "retrait (indentation) inattendu");
    uint16_t s = parseStatement();
    if (tail) N(tail).next = s;
    else head = s;
    tail = s;
  }
  if (is(TDedent)) next();
  leave();
  return head;
}

uint16_t Unit::parseStatement() {
  const Token t = peek();
  if (t.type == TKw) {
    switch (t.id) {
      case KDef: return parseDef();
      case KIf: return parseIf();
      case KWhile: {
        next();
        uint16_t n = node(NWhile, t);
        uint16_t cond = parseExpr();
        N(n).a = cond;
        uint16_t body = parseBlock("while");
        N(n).b = body;
        return n;
      }
      case KFor: return parseFor();
      case KElif:
      case KElse: {
        Msg m = msg();
        m.put("« ");
        m.put(kKeywords[t.id]);
        m.put(" » sans « if » correspondant (vérifiez l'indentation)");
        raise(t.line, t.col);
      }
      default: break;
    }
  }
  return parseSimple();
}

uint16_t Unit::parseDef() {
  Token t = next();
  Token name = expectName("après def");
  expectOp(OLParen, "après le nom de la fonction");
  uint16_t n = node(NDef, t);
  uint16_t nameNode = node(NName, name);
  N(nameNode).value = (int32_t)name.start;
  N(nameNode).aux = (uint16_t)name.length;
  N(n).a = nameNode;
  uint16_t head = 0, tail = 0;
  while (!isOp(ORParen)) {
    Token p = expectName("pour un paramètre");
    for (uint16_t k = head; k; k = N(k).next) {
      int len;
      const char* s = nameOf(k, len);
      if (same(s, len, m_src + p.start, (int)p.length)) {
        Msg m = msg();
        m.put("paramètre « ");
        m.put(s, len);
        m.put(" » en double");
        raise(p.line, p.col);
      }
    }
    if (isOp(OAssign)) failTok(peek(), "les valeurs par défaut des paramètres ne sont pas prises en charge");
    uint16_t pn = node(NName, p);
    N(pn).value = (int32_t)p.start;
    N(pn).aux = (uint16_t)p.length;
    if (tail) N(tail).next = pn;
    else head = pn;
    tail = pn;
    if (!isOp(ORParen)) expectOp(OComma, "entre les paramètres");
  }
  next();
  if (isOp(OMinus)) failTok(peek(), "les annotations de type ne sont pas prises en charge");
  N(n).c = head;
  uint16_t body = parseBlock("def", m_src + name.start, (int)name.length);
  N(n).b = body;
  return n;
}

uint16_t Unit::parseIf() {
  Token t = next();
  uint16_t n = node(NIf, t);
  enter();
  uint16_t cond = parseExpr();
  N(n).a = cond;
  uint16_t body = parseBlock("if");
  N(n).b = body;
  if (isKw(KElif)) {
    uint16_t e = parseIf();
    N(n).c = e;
  } else if (isKw(KElse)) {
    next();
    uint16_t e = parseBlock("else");
    N(n).c = e;
  }
  leave();
  return n;
}

uint16_t Unit::parseFor() {
  Token t = next();
  Token v = expectName("après for");
  if (isOp(OComma)) failTok(peek(), "for avec plusieurs variables n'est pas pris en charge");
  if (!isKw(KIn)) {
    Msg m = msg();
    m.put("« in » attendu après « for ");
    m.put(m_src + v.start, (int)v.length);
    m.put(" »");
    raise(peek().line, peek().col);
  }
  next();
  uint16_t n = node(NFor, t);
  uint16_t target = node(NName, v);
  N(target).value = (int32_t)v.start;
  N(target).aux = (uint16_t)v.length;
  N(n).a = target;
  uint16_t iter = parseExpr();
  N(n).b = iter;
  uint16_t body = parseBlock("for");
  N(n).c = body;
  if (isKw(KElse)) failTok(peek(), "for ... else n'est pas pris en charge");
  return n;
}

uint16_t Unit::parseSimple() {
  const Token t = peek();
  uint16_t n = 0;
  if (t.type == TKw) {
    switch (t.id) {
      case KReturn: {
        next();
        n = node(NReturn, t);
        if (!is(TNewline) && !is(TEof) && !is(TDedent)) {
          uint16_t v = parseExpr();
          N(n).a = v;
        }
        break;
      }
      case KBreak:
        next();
        n = node(NBreak, t);
        break;
      case KContinue:
        next();
        n = node(NContinue, t);
        break;
      case KPass:
        next();
        n = node(NPass, t);
        break;
      case KGlobal: {
        next();
        n = node(NGlobal, t);
        uint16_t tail = 0;
        do {
          if (tail) next();
          Token name = expectName("après global");
          uint16_t nn = node(NName, name);
          N(nn).value = (int32_t)name.start;
          N(nn).aux = (uint16_t)name.length;
          if (tail) N(tail).next = nn;
          else N(n).a = nn;
          tail = nn;
        } while (isOp(OComma));
        break;
      }
      case KDef:
      case KIf:
      case KWhile:
      case KFor: {
        Msg m = msg();
        m.put("« ");
        m.put(kKeywords[t.id]);
        m.put(" » doit commencer une nouvelle ligne");
        raise(t.line, t.col);
      }
      default:
        if (unsupported(t.id)) failTok(t, unsupported(t.id));
    }
  }
  if (!n) {
    uint16_t e = parseExpr();
    if (isOp(OAssign)) {
      // Cibles (liste chaînée par next), puis la valeur.
      uint16_t head = e, tail = e;
      uint16_t value = 0;
      while (isOp(OAssign)) {
        next();
        uint16_t x = parseExpr();
        if (isOp(OAssign)) {
          N(tail).next = x;
          tail = x;
        } else {
          value = x;
        }
      }
      int count = 0;
      for (uint16_t k = head; k; k = N(k).next) {
        checkTarget(k);
        count++;
      }
      if (count > 1) {
        for (uint16_t k = head; k; k = N(k).next) {
          if (N(k).kind != NName) fail(k, "affectation en chaîne : seules des variables simples sont acceptées");
        }
      }
      n = node(NAssign, t);
      N(n).a = head;
      N(n).b = value;
    } else if (is(TOp) && peek().id >= OPowEq && peek().id <= OXorEq) {
      static const uint8_t kAug[] = {OpPow, OpFloorDiv, OpShr, OpShl, 0, 0, 0, 0, 0, 0, OpAdd, OpSub, OpMul,
                                     OpDiv, OpMod, OpBitAnd, OpBitOr, OpBitXor};
      Token op = next();
      checkTarget(e);
      n = node(NAugAssign, t);
      N(n).op = kAug[op.id];
      N(n).a = e;
      uint16_t v = parseExpr();
      N(n).b = v;
    } else {
      n = node(NExpr, t);
      N(n).a = e;
    }
  }
  expectNewline();
  return n;
}

void Unit::checkTarget(uint16_t e) {
  if (N(e).kind == NName || N(e).kind == NIndex) return;
  fail(e, "on ne peut affecter une valeur qu'à une variable ou à un élément de liste (vouliez-vous écrire == ?)");
}

uint16_t Unit::parseExpr() {
  enter();
  const Token t = peek();
  uint16_t e = parseOr();
  if (isKw(KIf)) {
    next();
    uint16_t cond = parseOr();
    if (!isKw(KElse)) failTok(peek(), "« else » attendu dans l'expression « ... if ... else ... »");
    next();
    uint16_t other = parseExpr();
    uint16_t n = node(NIfExp, t);
    N(n).c = cond;
    N(n).a = e;
    N(n).b = other;
    e = n;
  }
  leave();
  return e;
}

uint16_t Unit::parseOr() {
  uint16_t e = parseAnd();
  while (isKw(KOr)) {
    Token t = next();
    uint16_t b = parseAnd();
    uint16_t n = node(NBoolOp, t);
    N(n).op = 1;
    N(n).a = e;
    N(n).b = b;
    e = n;
  }
  return e;
}

uint16_t Unit::parseAnd() {
  uint16_t e = parseNot();
  while (isKw(KAnd)) {
    Token t = next();
    uint16_t b = parseNot();
    uint16_t n = node(NBoolOp, t);
    N(n).op = 0;
    N(n).a = e;
    N(n).b = b;
    e = n;
  }
  return e;
}

uint16_t Unit::parseNot() {
  if (isKw(KNot)) {
    Token t = next();
    enter();
    uint16_t a = parseNot();
    leave();
    uint16_t n = node(NUnary, t);
    N(n).op = UNot;
    N(n).a = a;
    return n;
  }
  return parseCompare();
}

uint16_t Unit::parseCompare() {
  static const uint8_t kCmp[] = {OpEq, OpNe, OpLe, OpGe};  // OEqEq, ONotEq, OLe, OGe
  auto compareOp = [&](uint8_t& op) {
    if (!is(TOp)) return false;
    uint8_t id = peek().id;
    if (id >= OEqEq && id <= OGe) op = kCmp[id - OEqEq];
    else if (id == OLt) op = OpLt;
    else if (id == OGt) op = OpGt;
    else return false;
    return true;
  };
  uint16_t e = parseBinary(0);
  uint8_t op;
  // Console : « x in liste », « x not in liste ».
  bool in = console() && (isKw(KIn) || (isKw(KNot) && peek(1).type == TKw && peek(1).id == KIn));
  if (in || compareOp(op)) {
    Token t = next();
    if (in) {
      op = kOpIn;
      if (t.id == KNot) {
        op = kOpNotIn;
        next();
      }
    }
    uint16_t b = parseBinary(0);
    uint16_t n = node(NCompare, t);
    N(n).op = op;
    N(n).a = e;
    N(n).b = b;
    e = n;
    uint8_t again;
    if (compareOp(again) || (console() && isKw(KIn))) {
      failTok(peek(), "comparaisons enchaînées non prises en charge : écrivez a < b and b < c");
    }
  } else if (isKw(KIn) || isKw(KIs)) {
    failTok(peek(), peek().id == KIn ? "l'opérateur « in » n'est pas pris en charge (hors for)" : unsupported(KIs));
  }
  return e;
}

uint16_t Unit::parseBinary(int level) {
  // Niveaux : | ^ & (<< >>) (+ -) (* / // %).
  if (level >= 6) return parseUnary();
  uint16_t e = parseBinary(level + 1);
  for (;;) {
    if (!is(TOp)) break;
    uint8_t id = peek().id, op = 0;
    switch (level) {
      case 0: op = id == OOr ? OpBitOr : 0; break;
      case 1: op = id == OXor ? OpBitXor : 0; break;
      case 2: op = id == OAnd ? OpBitAnd : 0; break;
      case 3: op = id == OShl ? OpShl : id == OShr ? OpShr : 0; break;
      case 4: op = id == OPlus ? OpAdd : id == OMinus ? OpSub : 0; break;
      default:
        op = id == OMul ? OpMul : id == ODiv ? OpDiv : id == OFloorDiv ? OpFloorDiv : id == OMod ? OpMod : 0;
    }
    if (!op) break;
    Token t = next();
    uint16_t b = parseBinary(level + 1);
    uint16_t n = node(NBinary, t);
    N(n).op = op;
    N(n).a = e;
    N(n).b = b;
    e = n;
  }
  return e;
}

uint16_t Unit::parseUnary() {
  if (isOp(OMinus) || isOp(OPlus) || isOp(OTilde)) {
    Token t = next();
    enter();
    uint16_t a = parseUnary();
    leave();
    uint16_t n = node(NUnary, t);
    N(n).op = t.id == OMinus ? UNeg : t.id == OPlus ? UPlus : UBitNot;
    N(n).a = a;
    return n;
  }
  return parsePower();
}

uint16_t Unit::parsePower() {
  uint16_t e = parsePostfix();
  if (isOp(OPow)) {
    Token t = next();
    // Associatif à droite, et plus prioritaire que le moins unaire à gauche.
    enter();
    uint16_t b = parseUnary();
    leave();
    uint16_t n = node(NBinary, t);
    N(n).op = OpPow;
    N(n).a = e;
    N(n).b = b;
    e = n;
  }
  return e;
}

uint16_t Unit::parseArgs() {
  uint16_t head = 0, tail = 0;
  while (!isOp(ORParen)) {
    if (is(TName) && peek(1).type == TOp && peek(1).id == OAssign) {
      failTok(peek(), "les arguments nommés (nom=valeur) ne sont pas pris en charge");
    }
    uint16_t a = parseExpr();
    if (tail) N(tail).next = a;
    else head = a;
    tail = a;
    if (!isOp(ORParen)) expectOp(OComma, "entre les arguments");
  }
  next();
  return head;
}

uint16_t Unit::parsePostfix() {
  uint16_t e = parseAtom();
  for (;;) {
    if (isOp(OLParen)) {
      Token t = next();
      enter();
      uint16_t args = parseArgs();
      leave();
      uint16_t n = node(NCall, t);
      N(n).a = e;
      N(n).b = args;
      e = n;
    } else if (isOp(OLBracket)) {
      Token b = next();
      enter();
      uint16_t idx = 0;
      bool slice = false;
      if (isOp(OColon)) {
        if (!console()) failTok(peek(), "les tranches [a:b] ne sont pas prises en charge");
        slice = true;
      } else {
        idx = parseExpr();
        if (isOp(OColon)) {
          if (!console()) failTok(peek(), "les tranches [a:b] ne sont pas prises en charge");
          slice = true;
        }
      }
      if (slice) {
        next();
        uint16_t end = 0;
        if (isOp(OColon)) failTok(peek(), "le pas des tranches [a:b:pas] n'est pas pris en charge");
        if (!isOp(ORBracket)) end = parseExpr();
        if (isOp(OColon)) failTok(peek(), "le pas des tranches [a:b:pas] n'est pas pris en charge");
        expectOp(ORBracket, "pour fermer la tranche");
        uint16_t n = node(NSlice, b);
        N(n).a = e;
        N(n).b = idx;
        N(n).c = end;
        e = n;
      } else {
        expectOp(ORBracket, "pour fermer l'indice");
        uint16_t n = node(NIndex, b);
        N(n).a = e;
        N(n).b = idx;
        e = n;
      }
      leave();
    } else if (isOp(ODot)) {
      next();
      Token m = expectName("après le point");
      if (!isOp(OLParen)) {
        Msg ms = msg();
        ms.put("attribut « .");
        ms.put(m_src + m.start, (int)m.length);
        ms.put(console() ? " » inconnu (seules des méthodes existent, ex. .append())"
                         : " » inconnu (seules les méthodes .append() et .pop() existent)");
        raise(m.line, m.col);
      }
      next();
      enter();
      uint16_t args = parseArgs();
      leave();
      uint16_t n = node(NMethod, m);
      N(n).a = e;
      N(n).b = args;
      N(n).value = (int32_t)m.start;
      N(n).aux = (uint16_t)m.length;
      e = n;
    } else {
      return e;
    }
  }
}

uint16_t Unit::parseAtom() {
  Token t = next();
  switch (t.type) {
    case TInt: {
      uint16_t n = node(NInt, t);
      N(n).value = t.value;
      return n;
    }
    case TFloat: {
      uint16_t n = node(NFloat, t);
      N(n).value = t.value;
      return n;
    }
    case TStr: {
      // Textes accolés « "a" "b" » : la plage de la source, décodée plus tard.
      uint16_t n = node(NStr, t);
      uint32_t end = t.start + t.length;
      while (is(TStr)) {
        Token s = next();
        end = s.start + s.length;
      }
      N(n).value = (int32_t)t.start;
      if (end - t.start > 65535) fail(n, "texte trop long (4000 octets au maximum)");
      N(n).aux = (uint16_t)(end - t.start);
      return n;
    }
    case TName: {
      uint16_t n = node(NName, t);
      N(n).value = (int32_t)t.start;
      N(n).aux = (uint16_t)t.length;
      return n;
    }
    case TKw:
      if (t.id == KTrue || t.id == KFalse) {
        uint16_t n = node(NBool, t);
        N(n).value = t.id == KTrue;
        return n;
      }
      if (t.id == KNone) return node(NNone, t);
      if (unsupported(t.id)) failTok(t, unsupported(t.id));
      {
        Msg m = msg();
        m.put("« ");
        m.put(kKeywords[t.id]);
        m.put(" » inattendu ici");
        raise(t.line, t.col);
      }
    case TOp:
      if (t.id == OLParen) {
        if (isOp(ORParen)) failTok(t, "les tuples ne sont pas pris en charge");
        uint16_t e = parseExpr();
        if (isOp(OComma)) failTok(peek(), "les tuples ne sont pas pris en charge (utilisez une liste [a, b])");
        expectOp(ORParen, "pour fermer la parenthèse");
        return e;
      }
      if (t.id == OLBracket) {
        uint16_t n = node(NList, t);
        uint16_t head = 0, tail = 0;
        int count = 0;
        while (!isOp(ORBracket)) {
          uint16_t item = parseExpr();
          if (tail) N(tail).next = item;
          else head = item;
          tail = item;
          count++;
          if (isKw(KFor)) failTok(peek(), "les listes en compréhension [... for ...] ne sont pas prises en charge");
          if (!isOp(ORBracket)) expectOp(OComma, "entre les éléments de la liste");
        }
        next();
        N(n).a = head;
        N(n).aux = (uint16_t)(count > 65535 ? 65535 : count);
        return n;
      }
      break;
    case TNewline:
    case TEof:
    case TDedent: failTok(t, "expression incomplète : il manque une valeur avant la fin de la ligne");
    case TIndent: failTok(t, "retrait (indentation) inattendu");
  }
  Msg m = msg();
  m.put("valeur attendue, trouvé ");
  describe(m, t);
  raise(t.line, t.col);
}

// --- Noms -------------------------------------------------------------------------

const BuiltinInfo* Unit::builtin(const char* s, int n, bool anyMode) const {
  uint8_t mode = console() ? kConsole : kPlugin;
  for (const BuiltinInfo& b : kBuiltins) {
    if ((anyMode || (b.where & mode)) && sameZ(s, n, b.name)) return &b;
  }
  return nullptr;
}

const MethodInfo* Unit::method(const char* s, int n) const {
  uint8_t mode = console() ? kConsole : kPlugin;
  for (const MethodInfo& m : kMethods) {
    if ((m.where & mode) && sameZ(s, n, m.name)) return &m;
  }
  return nullptr;
}

bool Unit::isConstant(const char* s, int n) const {
  if (console()) return false;
  for (const ConstInfo& c : kConstants) {
    if (sameZ(s, n, c.name)) return true;
  }
  return false;
}

const FloatConst* Unit::floatConstant(const char* s, int n) const {
  uint8_t mode = console() ? kConsole : kPlugin;
  for (const FloatConst& c : kFloatConstants) {
    if ((c.where & mode) && sameZ(s, n, c.name)) return &c;
  }
  return nullptr;
}

const char* Unit::themeConstant(const char* s, int n) const {
  if (console()) return nullptr;
  for (const auto& c : kThemeConstants) {
    if (sameZ(s, n, c[0])) return c[1];
  }
  return nullptr;
}

// Noms réservés. Console : seules les fonctions communes aux plugins (et
// range) ; les outils propres à la console et pi, e, tau peuvent être
// redéfinis.
void Unit::checkUserName(const char* s, int n, uint16_t at, const char* what) {
  const BuiltinInfo* b = builtin(s, n);
  if (b && b->name[0] != '$' && (!console() || b->where == kBoth || b->id == BInt || b->id == BRound)) {
    Msg m = msg();
    m.put("« ");
    m.put(s, n);
    m.put(" » est une fonction intégrée : choisissez un autre nom");
    if (what) {
      m.put(" de ");
      m.put(what);
    }
    raise(N(at).line, N(at).col);
  }
  if (isConstant(s, n) || (!console() && (floatConstant(s, n) || themeConstant(s, n)))) {
    Msg m = msg();
    m.put("« ");
    m.put(s, n);
    m.put(" » est une constante intégrée : choisissez un autre nom");
    raise(N(at).line, N(at).col);
  }
  if (sameZ(s, n, "range")) fail(at, "« range » est réservé à for : choisissez un autre nom");
}

void Unit::globalNameBytes(int i, const char*& s, int& n) {
  if (m_ws.globalNames) {
    s = m_src + m_ws.globalNames[i].offset;
    n = m_ws.globalNames[i].length;
  } else {
    m_image.stringAt(m_image.globalName(i), s, n);
  }
}

int Unit::findGlobal(const char* s, int n) {
  for (int i = 0; i < m_image.globalCount; i++) {
    const char* g;
    int gn;
    globalNameBytes(i, g, gn);
    if (gn > 0 && same(s, n, g, gn)) return i;
  }
  return -1;
}

int Unit::addGlobal(const char* s, int n, uint16_t at) {
  int i = findGlobal(s, n);
  if (i >= 0) return i;
  if (m_image.globalCount >= kMaxGlobals || m_image.globalCount >= m_image.m_limits.globals) {
    fail(at, "trop de variables globales (128 au maximum)");
  }
  i = m_image.globalCount;
  if (m_ws.globalNames) {
    m_ws.globalNames[i].offset = (uint32_t)(s - m_src);
    m_ws.globalNames[i].length = (uint16_t)n;
  } else {
    int str = stringConst(s, n, at);
    m_image.setGlobalName(i, (uint16_t)str);
  }
  m_image.globalCount++;
  return i;
}

// Variable cachée n° k (compteurs de for au niveau principal) : nom vide.
int Unit::hiddenGlobal(uint16_t at) {
  int k = m_hiddenCount++;
  for (int i = 0; i < m_image.globalCount; i++) {
    const char* g;
    int gn;
    globalNameBytes(i, g, gn);
    if (gn == 0 && k-- == 0) return i;
  }
  if (m_image.globalCount >= kMaxGlobals || m_image.globalCount >= m_image.m_limits.globals) {
    fail(at, "trop de variables globales (128 au maximum)");
  }
  int i = m_image.globalCount;
  if (m_ws.globalNames) {
    m_ws.globalNames[i].offset = 0;
    m_ws.globalNames[i].length = 0;
  } else {
    m_image.setGlobalName(i, (uint16_t)stringConst("", 0, at));
  }
  m_image.globalCount++;
  return i;
}

int Unit::findFunction(const char* s, int n, int* params) {
  // Console : les def de l'entrée d'abord.
  for (int k = 0; k < m_defCount; k++) {
    int len;
    const char* name = nameOf(N(m_defs[k].node).a, len);
    if (same(s, n, name, len)) {
      if (params) *params = countList(N(m_defs[k].node).c);
      return m_defs[k].index;
    }
  }
  for (int i = 1; i < m_image.functionCount; i++) {
    const char* f;
    int fn;
    if (m_ws.functionNames) {
      f = m_src + m_ws.functionNames[i].offset;
      fn = m_ws.functionNames[i].length;
    } else {
      m_image.stringAt(m_image.functionName(i), f, fn);
    }
    if (same(s, n, f, fn)) {
      if (params) *params = m_image.functionParams(i);
      return i;
    }
  }
  return -1;
}

// --- Génération -------------------------------------------------------------------

void Unit::setLine(int line) {
  if (line == m_lastLine) return;
  uint32_t pc = here();
  uint32_t& count = m_image.lineCount;
  if (count && rd16(m_image.lineAt((int)count - 1)) == (pc & 0xFFFF) && count > m_entryLines) {
    wr16(m_image.lineAt((int)count - 1) + 2, line > 0xFFFF ? 0xFFFF : line);
  } else {
    if (count >= m_image.m_limits.lines) codeFull();
    wr16(m_image.lineAt((int)count), pc);
    wr16(m_image.lineAt((int)count) + 2, line > 0xFFFF ? 0xFFFF : line);
    count++;
  }
  m_lastLine = line;
}

int Unit::stringConst(const char* s, int n, uint16_t at) {
  int i = m_image.findString(s, n);
  if (i >= 0) return i;
  if (m_image.stringCount >= kMaxStrings) fail(at, "trop de textes différents dans le programme");
  if (n > 4000) fail(at, "texte trop long (4000 octets au maximum)");
  i = m_image.addString(s, n);
  if (i < 0) fail(at, console() ? "mémoire de la console pleine (textes) : tapez reset" : "programme trop long (textes)");
  return i;
}

// Décode les textes accolés de la plage du noeud, directement à la fin des
// données de textes de l'image (puis le garde ou le retire s'il existe déjà).
int Unit::stringLiteral(uint16_t nd) {
  uint32_t start = (uint32_t)N(nd).value, end = start + N(nd).aux;
  ImageLimits& l = m_image.m_limits;
  uint32_t base = m_image.m_offStringData + m_image.stringBytes + 2;
  uint32_t room = l.stringBytes > m_image.stringBytes + 2 ? l.stringBytes - m_image.stringBytes - 2 : 0;
  char* out = (char*)(m_image.m_buf + base);
  uint32_t n = 0;
  bool overflow = false;
  auto put = [&](char c) {
    if (n < room) out[n] = c;
    else overflow = true;
    n++;
  };
  auto putCode = [&](uint32_t cp) {  // \xHH : caractère U+00HH en UTF-8
    if (cp < 0x80) {
      put((char)cp);
    } else {
      put((char)(0xC0 | (cp >> 6)));
      put((char)(0x80 | (cp & 0x3F)));
    }
  };
  uint32_t i = start;
  while (i < end) {
    char c = m_src[i];
    if (c == '#') {
      while (i < end && m_src[i] != '\n') i++;
      continue;
    }
    if (c != '"' && c != '\'') {
      i++;
      continue;
    }
    char quote = c;
    i++;
    while (i < end && m_src[i] != quote) {
      char ch = m_src[i];
      if (ch != '\\') {
        put(ch);
        i++;
        continue;
      }
      char e = i + 1 < end ? m_src[i + 1] : 0;
      i += 2;
      switch (e) {
        case 'n': put('\n'); break;
        case 't': put('\t'); break;
        case '0': put(0); break;
        case 'x': {
          auto hv = [](char h) { return isDigitC(h) ? h - '0' : (h | 0x20) - 'a' + 10; };
          putCode((uint32_t)(hv(m_src[i]) * 16 + hv(m_src[i + 1])));
          i += 2;
          break;
        }
        case '\n': break;
        default: put(e);  // \\ \' \"
      }
    }
    i++;  // guillemet fermant
  }
  if (n > 4000 || overflow) {
    if (m_image.stringCount >= kMaxStrings) fail(nd, "trop de textes différents dans le programme");
    if (n > 4000) fail(nd, "texte trop long (4000 octets au maximum)");
    fail(nd, console() ? "mémoire de la console pleine (textes) : tapez reset" : "programme trop long (textes)");
  }
  int found = m_image.findString(out, (int)n);
  if (found >= 0) return found;
  if (m_image.stringCount >= kMaxStrings) fail(nd, "trop de textes différents dans le programme");
  int k = m_image.addString(out, (int)n);
  if (k < 0) fail(nd, console() ? "mémoire de la console pleine (textes) : tapez reset" : "programme trop long (textes)");
  return k;
}

// Noms affectés (cibles d'affectation et de for), sans entrer dans les def.
// out reçoit des noeuds Name ; globalsOut les noms des « global ».
void Unit::collectAssigned(uint16_t body, uint16_t* out, int& count, int cap, uint16_t* globalsOut,
                           int* globalsCount) {
  // Parcours itératif (pile explicite des blocs à visiter).
  uint16_t stack[kMaxDepth * 2 + 8];
  int sp = 0;
  stack[sp++] = body;
  // Ordre : instructions dans l'ordre, en entrant dans les blocs au passage.
  // Une pile de « suite à reprendre » donne exactement l'ordre du parcours
  // récursif du JS.
  while (sp > 0) {
    uint16_t s = stack[--sp];
    while (s) {
      Node& n = N(s);
      uint16_t after = n.next;
      auto add = [&](uint16_t name) {
        if (count >= cap) failAt(N(name).line, N(name).col, console() ? "entrée trop longue pour la console" : "programme trop long");
        out[count++] = name;
      };
      switch (n.kind) {
        case NAssign:
          for (uint16_t t = n.a; t; t = N(t).next) {
            if (N(t).kind == NName) add(t);
          }
          break;
        case NAugAssign:
          if (N(n.a).kind == NName) add(n.a);
          break;
        case NFor:
          add(n.a);
          if (sp + 1 >= (int)(sizeof(stack) / sizeof(stack[0]))) fail(s, "programme trop imbriqué");
          stack[sp++] = after;
          after = n.c;
          break;
        case NIf:
          if (sp + 2 >= (int)(sizeof(stack) / sizeof(stack[0]))) fail(s, "programme trop imbriqué");
          stack[sp++] = after;
          if (n.c) stack[sp++] = n.c;
          after = n.b;
          break;
        case NWhile:
          if (sp + 1 >= (int)(sizeof(stack) / sizeof(stack[0]))) fail(s, "programme trop imbriqué");
          stack[sp++] = after;
          after = n.b;
          break;
        case NGlobal:
          if (globalsOut) {
            for (uint16_t g = n.a; g; g = N(g).next) {
              if (*globalsCount >= cap) fail(g, "programme trop long");
              globalsOut[(*globalsCount)++] = g;
            }
          }
          break;
        default: break;
      }
      s = after;
    }
  }
}

int Unit::localIndex(const char* s, int n) const {
  for (int i = 0; i < m_scope.nLocals && i < kMaxLocals; i++) {
    if (same(s, n, m_src + m_scope.localOff[i], m_scope.localLen[i])) return i;
  }
  return -1;
}

bool Unit::declaredGlobal(const char* s, int n) const {
  for (int i = 0; i < m_scope.declCount; i++) {
    if (same(s, n, m_src + m_scope.declOff[i], m_scope.declLen[i])) return true;
  }
  return false;
}

void Unit::compileFunction(int index, uint16_t params, uint16_t body, bool isModule, uint16_t def,
                           uint8_t& locals) {
  (void)index;
  Scope& sc = m_scope;
  sc.isModule = isModule;
  sc.nLocals = sc.maxLocals = 0;
  sc.declCount = 0;
  sc.loopDepth = 0;
  sc.patchBase = m_patchCount;
  if (!isModule) {
    uint16_t assigned[kMaxLocals * 4];
    uint16_t declared[kMaxDeclared];
    int nAssigned = 0, nDeclared = 0;
    collectAssigned(body, assigned, nAssigned, (int)(sizeof(assigned) / sizeof(assigned[0])), declared, &nDeclared);
    for (int k = 0; k < nDeclared; k++) {
      int len;
      const char* name = nameOf(declared[k], len);
      for (uint16_t p = params; p; p = N(p).next) {
        int pl;
        const char* pn = nameOf(p, pl);
        if (same(name, len, pn, pl)) {
          Msg m = msg();
          m.put("« ");
          m.put(name, len);
          m.put(" » est un paramètre, il ne peut pas être déclaré global");
          raise(N(declared[k]).line, N(declared[k]).col);
        }
      }
      if (!declaredGlobal(name, len)) {
        if (sc.declCount >= kMaxDeclared) fail(declared[k], "trop de déclarations global");
        sc.declOff[sc.declCount] = (uint32_t)N(declared[k]).value;
        sc.declLen[sc.declCount] = (uint8_t)len;
        sc.declCount++;
      }
    }
    for (uint16_t p = params; p; p = N(p).next) {
      int pl;
      const char* pn = nameOf(p, pl);
      checkUserName(pn, pl, def, "paramètre");
      if (findFunction(pn, pl, nullptr) >= 0) {
        Msg m = msg();
        m.put("le paramètre « ");
        m.put(pn, pl);
        m.put(" » porte le nom d'une fonction");
        raise(N(def).line, N(def).col);
      }
      // Les paramètres sont distincts (vérifié à l'analyse) ; plus de 16 : refusé avant.
      sc.localOff[sc.nLocals] = (uint32_t)N(p).value;
      sc.localLen[sc.nLocals] = (uint8_t)pl;
      sc.nLocals++;
    }
    for (int k = 0; k < nAssigned; k++) {
      int len;
      const char* name = nameOf(assigned[k], len);
      if (declaredGlobal(name, len) || localIndex(name, len) >= 0) continue;
      checkUserName(name, len, assigned[k]);
      if (findFunction(name, len, nullptr) >= 0) {
        Msg m = msg();
        m.put("« ");
        m.put(name, len);
        m.put(" » est déjà le nom d'une fonction");
        raise(N(assigned[k]).line, N(assigned[k]).col);
      }
      if (sc.nLocals >= kMaxLocals) fail(assigned[k], "trop de variables locales (64 au maximum)");
      sc.localOff[sc.nLocals] = (uint32_t)N(assigned[k]).value;
      sc.localLen[sc.nLocals] = (uint8_t)len;
      sc.nLocals++;
    }
    sc.maxLocals = sc.nLocals;
  }
  m_lastLine = -1;
  setLine(def ? N(def).line : (body ? N(body).line : 1));
  block(body);
  emit(OpReturnNone);
  locals = (uint8_t)sc.maxLocals;
}

Unit::Var Unit::hidden(uint16_t at) {
  if (m_scope.isModule) return Var{true, hiddenGlobal(at)};
  if (m_scope.nLocals >= kMaxLocals) fail(at, "trop de variables locales (64 au maximum)");
  int i = m_scope.nLocals++;
  // Nom vide : jamais trouvé par localIndex.
  m_scope.localOff[i] = 0;
  m_scope.localLen[i] = 0;
  if (m_scope.nLocals > m_scope.maxLocals) m_scope.maxLocals = m_scope.nLocals;
  return Var{false, i};
}

Unit::Var Unit::resolve(const char* s, int n, uint16_t at, bool forStore) {
  if (!m_scope.isModule) {
    int i = localIndex(s, n);
    if (i >= 0 && !declaredGlobal(s, n)) return Var{false, i};
  }
  int g = findGlobal(s, n);
  if (g >= 0) return Var{true, g};
  Msg m = msg();
  if (forStore) {
    m.put("impossible d'affecter « ");
    m.put(s, n);
    m.put(" »");
    raise(N(at).line, N(at).col);
  }
  m.put("« ");
  m.put(s, n);
  if (findFunction(s, n, nullptr) >= 0) {
    m.put(" » est une fonction : appelez-la avec ");
    m.put(s, n);
    m.put("(...)");
    raise(N(at).line, N(at).col);
  }
  const BuiltinInfo* b = builtin(s, n);
  if (b && b->name[0] != '$') {
    m.put(" » est une fonction intégrée : appelez-la avec ");
    m.put(s, n);
    m.put("(...)");
    raise(N(at).line, N(at).col);
  }
  if (sameZ(s, n, "range")) fail(at, "range() ne s'utilise que dans for i in range(...)");
  if (sameZ(s, n, "true") || sameZ(s, n, "false") || sameZ(s, n, "none") || sameZ(s, n, "TRUE") ||
      sameZ(s, n, "FALSE") || sameZ(s, n, "NONE") || sameZ(s, n, "True") || n == 4 || n == 5) {
    // Comparaison sans tenir compte de la casse.
    char lower[6];
    if (n <= 5) {
      for (int k = 0; k < n; k++) lower[k] = (s[k] >= 'A' && s[k] <= 'Z') ? (char)(s[k] + 32) : s[k];
      if (same(lower, n, "true", 4) || same(lower, n, "false", 5) || same(lower, n, "none", 4)) {
        Msg w = msg();
        w.put("nom inconnu « ");
        w.put(s, n);
        w.put(" » (écrivez ");
        char cap[6];
        for (int k = 0; k < n; k++) cap[k] = lower[k];
        cap[0] = (char)(cap[0] - 32);
        w.put(cap, n);
        w.put(")");
        raise(N(at).line, N(at).col);
      }
    }
  }
  m.put(" ");
  m.n = 0;
  m.put("nom inconnu « ");
  m.put(s, n);
  m.put(" » (variable jamais affectée ?)");
  raise(N(at).line, N(at).col);
}

void Unit::block(uint16_t body) {
  for (uint16_t s = body; s; s = N(s).next) statement(s);
}

void Unit::addPatch(uint32_t at, bool isBreak) {
  if (m_patchCount >= kMaxPatches) fail(0, "programme trop long (break / continue)");
  m_patches[m_patchCount++] = Patch{at, (uint8_t)m_scope.loopDepth, (uint8_t)isBreak};
}

// Fin de la boucle la plus intérieure : corrige ses break et continue.
void Unit::closeLoop(uint32_t continueTarget, uint32_t breakTarget) {
  int keep = m_scope.patchBase;
  for (int i = m_scope.patchBase; i < m_patchCount; i++) {
    Patch p = m_patches[i];
    if (p.loop == m_scope.loopDepth) {
      patch(p.at, p.isBreak ? breakTarget : continueTarget);
    } else {
      m_patches[keep++] = p;
    }
  }
  m_patchCount = keep;
}

void Unit::statement(uint16_t si) {
  Node s = N(si);
  setLine(s.line);
  switch (s.kind) {
    case NExpr:
      expr(s.a);
      if (console() && m_scope.isModule) {
        // Console : la valeur d'une expression est affichée (et gardée dans _).
        emit(OpCallBuiltin);
        emit(CEcho);
        emit(1);
      }
      emit(OpPop);
      break;
    case NAssign: {
      uint16_t target = s.a;
      if (!N(target).next && N(target).kind == NIndex) {
        expr(N(target).a);
        expr(N(target).b);
        expr(s.b);
        setLine(s.line);
        emit(OpIndexSet);
        break;
      }
      expr(s.b);
      for (uint16_t t = target; t; t = N(t).next) {
        if (N(t).next) emit(OpDup);
        int len;
        const char* name = nameOf(t, len);
        storeVar(resolve(name, len, t, true));
      }
      break;
    }
    case NAugAssign: {
      uint16_t t = s.a;
      if (N(t).kind == NName) {
        int len;
        const char* name = nameOf(t, len);
        Var v = resolve(name, len, t, true);
        loadVar(v);
        expr(s.b);
        setLine(s.line);
        emit(s.op);
        storeVar(v);
      } else {
        expr(N(t).a);
        expr(N(t).b);
        emit(OpDup2);
        emit(OpIndexGet);
        expr(s.b);
        setLine(s.line);
        emit(s.op);
        emit(OpIndexSet);
      }
      break;
    }
    case NIf: {
      expr(s.a);
      uint32_t jElse = jump(OpJumpIfFalse);
      block(s.b);
      if (s.c) {
        uint32_t jEnd = jump(OpJump);
        patch(jElse, here());
        block(s.c);
        patch(jEnd, here());
      } else {
        patch(jElse, here());
      }
      break;
    }
    case NWhile: {
      uint32_t top = here();
      expr(s.a);
      uint32_t jOut = jump(OpJumpIfFalse);
      m_scope.loopDepth++;
      block(s.b);
      setLine(s.line);
      uint32_t j = jump(OpJump);
      patch(j, top);
      patch(jOut, here());
      closeLoop(top, here());
      m_scope.loopDepth--;
      break;
    }
    case NFor: forStatement(si); break;
    case NReturn:
      if (m_scope.isModule) fail(si, "return en dehors d'une fonction");
      if (s.a) {
        expr(s.a);
        emit(OpReturn);
      } else {
        emit(OpReturnNone);
      }
      break;
    case NBreak:
    case NContinue: {
      if (m_scope.loopDepth == 0) fail(si, s.kind == NBreak ? "break en dehors d'une boucle" : "continue en dehors d'une boucle");
      uint32_t at = jump(OpJump);
      addPatch(at, s.kind == NBreak);
      break;
    }
    case NPass:
    case NGlobal: break;
    case NDef:
      if (!m_scope.isModule) {
        int len;
        const char* name = nameOf(s.a, len);
        Msg m = msg();
        m.put("les fonctions imbriquées ne sont pas prises en charge : définissez « ");
        m.put(name, len);
        m.put(" » au niveau principal");
        raise(s.line, s.col);
      }
      break;  // compilée à part
    default: fail(si, "instruction inattendue");
  }
}

// for v in range(a, b, pas) : compteur caché, borne et pas cachés.
// for v in liste_ou_texte : indice caché.
void Unit::forStatement(uint16_t si) {
  Node s = N(si);
  int tl;
  const char* tname = nameOf(s.a, tl);
  if (!m_scope.isModule && findFunction(tname, tl, nullptr) >= 0) {
    Msg m = msg();
    m.put("« ");
    m.put(tname, tl);
    m.put(" » est déjà le nom d'une fonction");
    raise(N(s.a).line, N(s.a).col);
  }
  Var target = resolve(tname, tl, s.a, true);
  m_scope.loopDepth++;
  uint32_t top, jOut, cont;
  Var hiddenVars[3];
  int hiddenCount;
  uint16_t it = s.b;
  int cl = 0;
  const char* callee = N(it).kind == NCall && N(N(it).a).kind == NName ? nameOf(N(it).a, cl) : nullptr;
  if (callee && sameZ(callee, cl, "range")) {
    uint16_t args = N(it).b;
    int argc = countList(args);
    if (argc < 1 || argc > 3) {
      fail(it, "range attend 1 à 3 arguments : range(fin), range(début, fin) ou range(début, fin, pas)");
    }
    Var counter = hidden(si), end = hidden(si), step = hidden(si);
    hiddenVars[0] = step;
    hiddenVars[1] = end;
    hiddenVars[2] = counter;
    hiddenCount = 3;
    uint16_t a0 = args, a1 = N(args).next, a2 = a1 ? N(a1).next : 0;
    if (argc == 1) {
      emit(OpPushInt8);
      emit(0);
    } else {
      expr(a0);
    }
    storeVar(counter);
    expr(argc == 1 ? a0 : a1);
    storeVar(end);
    if (argc == 3) {
      expr(a2);
    } else {
      emit(OpPushInt8);
      emit(1);
    }
    storeVar(step);
    setLine(s.line);
    top = here();
    loadVar(counter);
    loadVar(end);
    loadVar(step);
    emit(OpRangeTest);
    jOut = jump(OpJumpIfFalse);
    loadVar(counter);
    storeVar(target);
    block(s.c);
    setLine(s.line);
    cont = here();
    loadVar(counter);
    loadVar(step);
    emit(OpAdd);
    storeVar(counter);
  } else {
    Var seq = hidden(si), index = hidden(si);
    hiddenVars[0] = index;
    hiddenVars[1] = seq;
    hiddenCount = 2;
    expr(it);
    storeVar(seq);
    emit(OpPushInt8);
    emit(0);
    storeVar(index);
    setLine(s.line);
    top = here();
    loadVar(index);
    loadVar(seq);
    emit(OpCallBuiltin);
    emit(BLen);
    emit(1);
    emit(OpLt);
    jOut = jump(OpJumpIfFalse);
    loadVar(seq);
    loadVar(index);
    emit(OpIndexGet);
    storeVar(target);
    block(s.c);
    setLine(s.line);
    cont = here();
    loadVar(index);
    emit(OpPushInt8);
    emit(1);
    emit(OpAdd);
    storeVar(index);
  }
  uint32_t j = jump(OpJump);
  patch(j, top);
  patch(jOut, here());
  closeLoop(cont, here());
  m_scope.loopDepth--;
  for (int h = 0; h < hiddenCount; h++) releaseHidden(hiddenVars[h]);
}

void Unit::pushInt(int32_t v) {
  if (v >= -128 && v <= 127) {
    emit(OpPushInt8);
    emit((uint8_t)v);
  } else {
    emit(OpPushInt32);
    emit32((uint32_t)v);
  }
}

void Unit::callBuiltin(const char* name, int nameLength, const BuiltinInfo* b, int argc, uint16_t at, bool isMethod) {
  int lo = b->min, hi = b->max;
  if (argc < lo || argc > hi) {
    Msg m = msg();
    if (isMethod) {
      m.put(".");
      m.put(name, nameLength);
    } else if (name[0] == '$') {
      m.put(".");
      m.put(name + 1, nameLength - 1);
    } else {
      m.put(name, nameLength);
    }
    m.put("() attend ");
    if (lo == hi) {
      m.putInt(lo);
      m.put(lo > 1 ? " arguments" : " argument");
    } else {
      m.put("de ");
      m.putInt(lo);
      m.put(" à ");
      m.putInt(hi);
      m.put(" arguments");
    }
    m.put(", ");
    m.putInt(argc);
    m.put(argc > 1 ? " donnés" : " donné");
    raise(N(at).line, N(at).col);
  }
  if (b->id == BRandom && argc == 1) {
    fail(at, "random() attend 0 argument (décimal entre 0 et 1) ou 2 : random(a, b)");
  }
  uint8_t id = b->id;
  if (console() && id == BInt && argc == 2) id = CIntBase;
  if (console() && id == BRound && argc == 2) id = CRound2;
  emit(OpCallBuiltin);
  emit(id);
  emit((uint8_t)argc);
}

void Unit::expr(uint16_t ei) {
  if (++m_depthExpr > kMaxDepth * 2) fail(ei, "programme trop imbriqué");
  Node e = N(ei);
  switch (e.kind) {
    case NInt: pushInt(e.value); break;
    case NFloat:
      emit(OpPushFloat);
      emit32((uint32_t)e.value);
      break;
    case NStr:
      emit(OpPushStr);
      emit16((uint32_t)stringLiteral(ei));
      break;
    case NBool: emit(e.value ? OpPushTrue : OpPushFalse); break;
    case NNone: emit(OpPushNone); break;
    case NName: {
      int n;
      const char* s = nameOf(ei, n);
      int local = m_scope.isModule ? -1 : localIndex(s, n);
      int g;
      const FloatConst* fc;
      const char* theme;
      if (local >= 0 && !declaredGlobal(s, n)) {
        loadVar(Var{false, local});
      } else if ((g = findGlobal(s, n)) >= 0) {
        loadVar(Var{true, g});
      } else if (isConstant(s, n)) {
        for (const ConstInfo& c : kConstants) {
          if (sameZ(s, n, c.name)) pushInt(c.value);
        }
      } else if ((fc = floatConstant(s, n)) != nullptr) {
        emit(OpPushFloat);
        emit32(floatBits(fc->value));
      } else if ((theme = themeConstant(s, n)) != nullptr) {
        setLine(e.line);
        callBuiltin(theme, slen(theme), builtin(theme, slen(theme)), 0, ei);
      } else if (console() && !m_scope.isModule && findFunction(s, n, nullptr) < 0 && !builtin(s, n) &&
                 !sameZ(s, n, "range")) {
        // Console : une fonction peut lire une globale définie plus tard.
        char lower[6];
        bool hint = false;
        if (n == 4 || n == 5) {
          for (int k = 0; k < n; k++) lower[k] = (s[k] >= 'A' && s[k] <= 'Z') ? (char)(s[k] + 32) : s[k];
          hint = same(lower, n, "true", 4) || same(lower, n, "false", 5) || same(lower, n, "none", 4);
        }
        if (hint) resolve(s, n, ei, false);
        checkUserName(s, n, ei);
        loadVar(Var{true, addGlobal(s, n, ei)});
      } else {
        resolve(s, n, ei, false);
      }
      break;
    }
    case NList: {
      if (e.aux > kMaxListLiteral) fail(ei, "liste écrite trop longue (255 éléments au maximum ; utilisez append)");
      for (uint16_t it = e.a; it; it = N(it).next) expr(it);
      setLine(e.line);
      emit(OpBuildList);
      emit((uint8_t)e.aux);
      break;
    }
    case NIndex:
      expr(e.a);
      expr(e.b);
      setLine(e.line);
      emit(OpIndexGet);
      break;
    case NSlice:
      expr(e.a);
      if (e.b) expr(e.b);
      else emit(OpPushNone);
      if (e.c) expr(e.c);
      else emit(OpPushNone);
      setLine(e.line);
      emit(OpCallBuiltin);
      emit(CSlice);
      emit(3);
      break;
    case NUnary:
      if (e.op == UNeg && (N(e.a).kind == NInt || N(e.a).kind == NFloat)) {
        if (N(e.a).kind == NInt) {
          pushInt((int32_t)(0u - (uint32_t)N(e.a).value));
        } else {
          emit(OpPushFloat);
          emit32((uint32_t)N(e.a).value ^ 0x80000000u);
        }
        break;
      }
      expr(e.a);
      setLine(e.line);
      if (e.op == UNeg) emit(OpNeg);
      else if (e.op == UNot) emit(OpNot);
      else if (e.op == UBitNot) emit(OpBitNot);
      else {
        // + unaire : vérifie seulement que c'est un nombre (0 + x).
        pushInt(0);
        emit(OpAdd);
      }
      break;
    case NBinary:
    case NCompare:
      expr(e.a);
      expr(e.b);
      setLine(e.line);
      if (e.op == kOpIn || e.op == kOpNotIn) {
        emit(OpCallBuiltin);
        emit(CContains);
        emit(2);
        if (e.op == kOpNotIn) emit(OpNot);
      } else {
        emit(e.op);
      }
      break;
    case NBoolOp: {
      expr(e.a);
      uint32_t j = jump(e.op == 0 ? OpJumpIfFalseOrPop : OpJumpIfTrueOrPop);
      expr(e.b);
      patch(j, here());
      break;
    }
    case NIfExp: {
      expr(e.c);
      uint32_t jElse = jump(OpJumpIfFalse);
      expr(e.a);
      uint32_t jEnd = jump(OpJump);
      patch(jElse, here());
      expr(e.b);
      patch(jEnd, here());
      break;
    }
    case NMethod: {
      int n;
      const char* s = m_src + e.value;
      n = e.aux;
      const MethodInfo* m = method(s, n);
      if (!m) {
        Msg ms = msg();
        ms.put("méthode « .");
        ms.put(s, n);
        ms.put(console() ? "() » inconnue (voir help())" : "() » inconnue (seules .append() et .pop() existent)");
        raise(e.line, e.col);
      }
      int argc = countList(e.b);
      if (argc + 1 > kMaxArgs) fail(ei, "trop d'arguments");
      expr(e.a);
      for (uint16_t a = e.b; a; a = N(a).next) expr(a);
      setLine(e.line);
      BuiltinInfo info{m->name, m->id, m->min, m->max, m->where};
      callBuiltin(s, n, &info, argc + 1, ei, true);
      break;
    }
    case NCall: exprCall(ei); break;
    default: fail(ei, "expression inattendue");
  }
  m_depthExpr--;
}

void Unit::exprCall(uint16_t ei) {
  Node e = N(ei);
  if (N(e.a).kind != NName) fail(ei, "seul un nom de fonction peut être appelé");
  int n;
  const char* name = nameOf(e.a, n);
  int argc = countList(e.b);
  if (argc > kMaxArgs) fail(ei, "trop d'arguments (16 au maximum)");
  int params = 0;
  int fn = findFunction(name, n, &params);
  bool isLocal = !m_scope.isModule && localIndex(name, n) >= 0;
  const BuiltinInfo* b = builtin(name, n);
  if (fn >= 0 && !isLocal) {
    if (argc != params) {
      Msg m = msg();
      m.put(name, n);
      m.put("() attend ");
      m.putInt(params);
      m.put(params > 1 ? " arguments, " : " argument, ");
      m.putInt(argc);
      m.put(argc > 1 ? " donnés" : " donné");
      raise(e.line, e.col);
    }
    for (uint16_t a = e.b; a; a = N(a).next) expr(a);
    setLine(e.line);
    emit(OpCall);
    emit16((uint32_t)fn);
    emit((uint8_t)argc);
  } else if (console() && b && b->id == CHelp && argc == 1 && N(e.b).kind == NName) {
    // help(sqrt) : le nom, pas la valeur.
    int hn;
    const char* hs = nameOf(e.b, hn);
    bool variable = (!m_scope.isModule && localIndex(hs, hn) >= 0) || findGlobal(hs, hn) >= 0;
    if (variable) {
      expr(e.b);
    } else {
      emit(OpPushStr);
      emit16((uint32_t)stringConst(hs, hn, e.b));
    }
    setLine(e.line);
    callBuiltin(name, n, b, 1, ei);
  } else if (b && b->name[0] != '$') {
    for (uint16_t a = e.b; a; a = N(a).next) expr(a);
    setLine(e.line);
    callBuiltin(name, n, b, argc, ei);
  } else if (sameZ(name, n, "range")) {
    if (!console()) fail(ei, "range() ne s'utilise que dans for i in range(...)");
    if (argc < 1 || argc > 3) {
      fail(ei, "range attend 1 à 3 arguments : range(fin), range(début, fin) ou range(début, fin, pas)");
    }
    for (uint16_t a = e.b; a; a = N(a).next) expr(a);
    setLine(e.line);
    emit(OpCallBuiltin);
    emit(CRange);
    emit((uint8_t)argc);
  } else if (sameZ(name, n, "print")) {
    fail(ei, "print() n'existe pas sur l'écran de LiteWorks : utilisez text(...) dans update");
  } else if (findGlobal(name, n) >= 0 || isLocal) {
    Msg m = msg();
    m.put("« ");
    m.put(name, n);
    m.put(" » est une variable, pas une fonction");
    raise(e.line, e.col);
  } else if (console() && builtin(name, n, true)) {
    Msg m = msg();
    m.put("« ");
    m.put(name, n);
    m.put(" » n'existe que dans les plugins (pas dans la console)");
    raise(e.line, e.col);
  } else {
    Msg m = msg();
    m.put("fonction inconnue « ");
    m.put(name, n);
    m.put(console() ? " » (voir help())" : " »");
    raise(e.line, e.col);
  }
}

// --- Programme entier (mode Programme) -----------------------------------------

void Unit::compileProgram(uint16_t program, uint16_t& update, uint16_t& onBack) {
  m_program = program;
  // 1. Fonctions (au niveau principal uniquement).
  m_image.functionCount = 1;
  m_ws.functionNames[0] = SourceName{0, 0, 0};
  for (uint16_t s = program; s; s = N(s).next) {
    if (N(s).kind != NDef) continue;
    int len;
    const char* name = nameOf(N(s).a, len);
    checkUserName(name, len, N(s).a, "fonction");
    if (findFunction(name, len, nullptr) >= 0) {
      Msg m = msg();
      m.put("la fonction « ");
      m.put(name, len);
      m.put(" » est définie deux fois");
      raise(N(N(s).a).line, N(N(s).a).col);
    }
    int params = countList(N(s).c);
    if (params > kMaxArgs) fail(s, "trop de paramètres (16 au maximum)");
    if (m_image.functionCount >= kMaxFunctions || m_image.functionCount >= m_image.m_limits.functions) {
      fail(s, "trop de fonctions");
    }
    int i = m_image.functionCount++;
    m_ws.functionNames[i] = SourceName{(uint32_t)N(N(s).a).value, (uint16_t)len, s};
    m_image.setFunction(i, 0, (uint8_t)params, 0, 0);
  }
  int up = findFunction("update", 6, nullptr), back = findFunction("on_back", 7, nullptr);
  if (up >= 0 && m_image.functionParams(up) > 1) {
    fail(m_ws.functionNames[up].extra, "update doit avoir au plus un paramètre : def update(dt):");
  }
  if (back >= 0 && m_image.functionParams(back) > 0) {
    fail(m_ws.functionNames[back].extra, "on_back ne prend pas de paramètre : def on_back():");
  }

  // 2. Variables globales : affectées au niveau principal ou déclarées global.
  static constexpr int kCap = 4096;
  static uint16_t assigned[kCap];  // mode Programme : banc d'essai seulement
  int nAssigned = 0, nDeclared = 0;
  collectAssigned(program, assigned, nAssigned, kCap, nullptr, nullptr);
  static uint16_t declared[kCap];
  for (uint16_t s = program; s; s = N(s).next) {
    if (N(s).kind == NDef) {
      uint16_t dummy[kMaxLocals * 4];
      int nd = 0;
      collectAssigned(N(s).b, dummy, nd, (int)(sizeof(dummy) / sizeof(dummy[0])), declared, &nDeclared);
    }
    if (N(s).kind == NGlobal) fail(s, "global ne s'utilise qu'à l'intérieur d'une fonction");
  }
  for (int k = 0; k < nAssigned + nDeclared; k++) {
    uint16_t nd = k < nAssigned ? assigned[k] : declared[k - nAssigned];
    int len;
    const char* name = nameOf(nd, len);
    if (findFunction(name, len, nullptr) >= 0) {
      Msg m = msg();
      m.put("« ");
      m.put(name, len);
      m.put(" » est déjà le nom d'une fonction");
      raise(N(nd).line, N(nd).col);
    }
    checkUserName(name, len, nd);
    addGlobal(name, len, nd);
  }

  // 3. Code : le programme principal (fonction 0), puis chaque fonction.
  uint8_t locals;
  compileFunction(0, 0, program, true, 0, locals);
  m_image.setFunction(0, 0, 0, locals, 0);
  for (uint16_t s = program; s; s = N(s).next) {
    if (N(s).kind != NDef) continue;
    int len;
    const char* name = nameOf(N(s).a, len);
    int i = findFunction(name, len, nullptr);
    uint32_t start = here();
    compileFunction(i, N(s).c, N(s).b, false, s, locals);
    m_image.setFunction(i, start, m_image.functionParams(i), locals, 0);
  }
  if (here() > kMaxCode) fail(0, "programme trop long (64 Ko de bytecode au maximum)");
  update = up >= 0 ? (uint16_t)up : kNoFunction;
  onBack = back >= 0 ? (uint16_t)back : kNoFunction;
}

// --- Entrée de la console ----------------------------------------------------------

void Unit::compileConsole(uint16_t program) {
  m_program = program;
  m_entryCode = m_image.codeSize;
  m_entryLines = m_image.lineCount;
  // 1. def de l'entrée : nouvelles fonctions ou redéfinitions.
  m_defCount = 0;
  for (uint16_t s = program; s; s = N(s).next) {
    if (N(s).kind != NDef) continue;
    int len;
    const char* name = nameOf(N(s).a, len);
    checkUserName(name, len, N(s).a, "fonction");
    for (int k = 0; k < m_defCount; k++) {
      int ol;
      const char* other = nameOf(N(m_defs[k].node).a, ol);
      if (same(name, len, other, ol)) {
        Msg m = msg();
        m.put("la fonction « ");
        m.put(name, len);
        m.put(" » est définie deux fois");
        raise(N(N(s).a).line, N(N(s).a).col);
      }
    }
    if (findGlobal(name, len) >= 0) {
      Msg m = msg();
      m.put("« ");
      m.put(name, len);
      m.put(" » est déjà une variable : choisissez un autre nom");
      raise(N(N(s).a).line, N(N(s).a).col);
    }
    if (countList(N(s).c) > kMaxArgs) fail(s, "trop de paramètres (16 au maximum)");
    if (m_defCount >= kMaxEntryDefs) fail(s, "trop de fonctions dans une seule entrée");
    int existing = findFunction(name, len, nullptr);
    PendingDef& d = m_defs[m_defCount];
    d.node = s;
    d.redefine = existing >= 0;
    if (existing >= 0) {
      d.index = (uint16_t)existing;
    } else {
      if (m_image.functionCount >= kMaxFunctions || m_image.functionCount >= m_image.m_limits.functions) {
        fail(s, "trop de fonctions (mémoire de la console) : tapez reset");
      }
      d.index = m_image.functionCount++;
      // Nom enregistré tout de suite (retiré avec le reste en cas d'erreur).
      int str = stringConst(name, len, N(s).a);
      m_image.setFunction(d.index, 0, 0, 0, (uint16_t)str);
    }
    m_defCount++;
  }

  // 2. Globales : affectées au niveau principal ou déclarées global.
  uint16_t assigned[96], declared[kMaxDeclared];
  int nAssigned = 0, nDeclared = 0;
  collectAssigned(program, assigned, nAssigned, 96, nullptr, nullptr);
  for (uint16_t s = program; s; s = N(s).next) {
    if (N(s).kind == NDef) {
      uint16_t dummy[kMaxLocals * 4];
      int nd = 0;
      collectAssigned(N(s).b, dummy, nd, (int)(sizeof(dummy) / sizeof(dummy[0])), declared, &nDeclared);
    }
    if (N(s).kind == NGlobal) fail(s, "global ne s'utilise qu'à l'intérieur d'une fonction");
  }
  for (int k = 0; k < nAssigned + nDeclared; k++) {
    uint16_t nd = k < nAssigned ? assigned[k] : declared[k - nAssigned];
    int len;
    const char* name = nameOf(nd, len);
    if (findFunction(name, len, nullptr) >= 0) {
      Msg m = msg();
      m.put("« ");
      m.put(name, len);
      m.put(" » est déjà le nom d'une fonction");
      raise(N(nd).line, N(nd).col);
    }
    checkUserName(name, len, nd);
    addGlobal(name, len, nd);
  }

  // 3. Code : les fonctions d'abord, puis le code de l'entrée (fonction 0, à la
  // fin : retiré après l'exécution).
  for (int k = 0; k < m_defCount; k++) {
    PendingDef& d = m_defs[k];
    d.start = here();
    compileFunction(d.index, N(d.node).c, N(d.node).b, false, d.node, d.locals);
  }
  uint32_t moduleStart = here();
  uint32_t moduleLines = m_image.lineCount;
  m_hiddenCount = 0;
  uint8_t locals;
  compileFunction(0, 0, program, true, 0, locals);

  // 4. Validation : anciennes versions des fonctions redéfinies retirées.
  for (int k = 0; k < m_defCount; k++) {
    PendingDef& d = m_defs[k];
    if (d.redefine) {
      d.oldStart = m_image.functionStart(d.index);
      d.oldEnd = m_image.functionEnd(d.index);
      if (d.oldEnd > m_entryCode) d.oldEnd = m_entryCode;
    }
  }
  m_image.setFunction(0, moduleStart, 0, locals, m_image.functionName(0));
  for (int k = 0; k < m_defCount; k++) {
    PendingDef& d = m_defs[k];
    int params = countList(N(d.node).c);
    if (d.redefine) {
      // L'ancien code ne sert plus : marqué pour être retiré (du plus loin au
      // plus proche, pour que les positions restent justes).
      m_image.setFunction(d.index, d.start, (uint8_t)params, d.locals, m_image.functionName(d.index));
    } else {
      m_image.setFunction(d.index, d.start, (uint8_t)params, d.locals, m_image.functionName(d.index));
    }
  }
  // Retraits, du plus haut au plus bas.
  for (;;) {
    int best = -1;
    for (int k = 0; k < m_defCount; k++) {
      if (m_defs[k].redefine && m_defs[k].oldEnd > m_defs[k].oldStart &&
          (best < 0 || m_defs[k].oldStart > m_defs[best].oldStart)) {
        best = k;
      }
    }
    if (best < 0) break;
    uint32_t a = m_defs[best].oldStart, b = m_defs[best].oldEnd;
    m_defs[best].redefine = false;
    m_image.removeCode(a, b);
    moduleStart -= b - a;
    m_entryCode -= b - a;
  }
  (void)moduleLines;
  m_entryLines = 0;
  // Lignes de l'entrée : à partir de la première entrée >= moduleStart.
  for (uint32_t i = 0; i < m_image.lineCount; i++) {
    if (rd16(m_image.lineAt((int)i)) >= moduleStart) {
      m_entryLines = i;
      break;
    }
    m_entryLines = i + 1;
  }
  m_entryCode = moduleStart;
}

}  // namespace

// --- Interface ------------------------------------------------------------------------

uint32_t Compiler::scratchSize() { return (uint32_t)((sizeof(Unit) + 7) & ~(uint32_t)7); }

bool Compiler::compileProgram(const char* src, int length, Image& image, Workspace& ws, uint8_t* out,
                              uint32_t outCapacity, uint32_t& outSize, CompileError& error) {
  error.line = error.column = 0;
  error.message[0] = 0;
  outSize = 0;
  if (!ws.globalNames || !ws.functionNames) return false;
  image.clear();
  Unit u(Mode::Program, src, length, image, ws, error);
  uint16_t update, onBack;
  if (__builtin_setjmp(u.m_jump)) return false;
  u.lexAll();
  uint16_t program = u.parseProgram();
  u.compileProgram(program, update, onBack);

  // Noms des globales puis des fonctions, ajoutés aux textes (comme le JS).
  // Assemblage compact : voir docs/litescript.md.
  uint16_t nG = image.globalCount, nF = image.functionCount;
  uint16_t globalStr[kMaxGlobals];
  for (int i = 0; i < nG; i++) {
    const SourceName& n = ws.globalNames[i];
    int k = image.findString(src + n.offset, n.length);
    if (k < 0) k = image.addString(src + n.offset, n.length);
    if (k < 0 || image.stringCount > kMaxStrings) {
      error.line = error.column = 1;
      __builtin_memcpy(error.message, "trop de textes différents dans le programme", 45);
      return false;
    }
    globalStr[i] = (uint16_t)k;
  }
  for (int i = 0; i < nF; i++) {
    const SourceName& n = ws.functionNames[i];
    int k = image.findString(src + n.offset, n.length);
    if (k < 0) k = image.addString(src + n.offset, n.length);
    if (k < 0 || image.stringCount > kMaxStrings) {
      error.line = error.column = 1;
      __builtin_memcpy(error.message, "trop de textes différents dans le programme", 45);
      return false;
    }
    image.setFunction(i, image.functionStart(i), image.functionParams(i), image.data()[image.m_offFunctions + i * 8 + 5],
                      (uint16_t)k);
  }
  uint16_t nS = image.stringCount;
  uint32_t offFunctions = kHeaderSize;
  uint32_t offStrings = align4(offFunctions + nF * 8u);
  uint32_t offNames = align4(offStrings + nS * 4u);
  uint32_t offData = align4(offNames + nG * 2u);
  uint32_t cursor = offData;
  for (int i = 0; i < nS; i++) {
    const char* s;
    int n;
    image.stringAt(i, s, n);
    cursor += 2 + n;
  }
  uint32_t offCode = align4(cursor);
  uint32_t offLines = align4(offCode + image.codeSize);
  uint32_t total = align4(offLines + image.lineCount * 4);
  if (total > outCapacity) {
    error.line = error.column = 1;
    __builtin_memcpy(error.message, "programme trop long", 20);
    return false;
  }
  for (uint32_t i = 0; i < total; i++) out[i] = 0;
  out[0] = 'L';
  out[1] = 'S';
  out[2] = 'B';
  out[3] = '1';
  wr16(out + 4, kFormatVersion);
  wr16(out + 8, nG);
  wr16(out + 10, nF);
  wr16(out + 12, nS);
  wr16(out + 14, update);
  wr16(out + 16, onBack);
  wr32(out + 20, offFunctions);
  wr32(out + 24, offStrings);
  wr32(out + 28, offNames);
  wr32(out + 32, offCode);
  wr32(out + 36, image.codeSize);
  wr32(out + 40, offLines);
  wr32(out + 44, image.lineCount);
  for (int i = 0; i < nF; i++) __builtin_memcpy(out + offFunctions + i * 8, image.data() + kHeaderSize + i * 8, 8);
  cursor = offData;
  for (int i = 0; i < nS; i++) {
    const char* s;
    int n;
    image.stringAt(i, s, n);
    wr32(out + offStrings + i * 4, cursor);
    wr16(out + cursor, (uint32_t)n);
    __builtin_memcpy(out + cursor + 2, s, n);
    cursor += 2 + n;
  }
  for (int i = 0; i < nG; i++) wr16(out + offNames + i * 2, globalStr[i]);
  __builtin_memcpy(out + offCode, image.code(), image.codeSize);
  for (uint32_t i = 0; i < image.lineCount; i++) {
    __builtin_memcpy(out + offLines + i * 4, image.data() + image.m_offLines + i * 4, 4);
  }
  outSize = total;
  return true;
}

bool Compiler::initSession(Image& image) {
  image.clear();
  // Fonction 0 : le code de l'entrée en cours ; globale 0 : « _ ».
  int empty = image.addString("", 0);
  int underscore = image.addString("_", 1);
  if (empty < 0 || underscore < 0) return false;
  image.functionCount = 1;
  image.setFunction(0, 0, 0, 0, (uint16_t)empty);
  image.globalCount = 1;
  image.setGlobalName(0, (uint16_t)underscore);
  image.entryCode = 0;
  image.entryLines = 0;
  image.writeHeader(kNoFunction, kNoFunction);
  return true;
}

bool Compiler::compileEntry(const char* src, int length, Image& image, Workspace& ws, CompileError& error) {
  error.line = error.column = 0;
  error.message[0] = 0;
  // État d'avant, rétabli en cas d'erreur.
  uint16_t functions = image.functionCount, strings = image.stringCount, globals = image.globalCount;
  uint32_t stringBytes = image.stringBytes, code = image.codeSize, lines = image.lineCount;
  Workspace w = ws;
  w.globalNames = nullptr;
  w.functionNames = nullptr;
  if (!ws.scratch) return false;
  Unit& u = *new (ws.scratch) Unit(Mode::Console, src, length, image, w, error);
  if (__builtin_setjmp(u.m_jump)) {
    image.functionCount = functions;
    image.stringCount = strings;
    image.globalCount = globals;
    image.stringBytes = stringBytes;
    image.codeSize = code;
    image.lineCount = lines;
    image.writeHeader(kNoFunction, kNoFunction);
    return false;
  }
  u.lexAll();
  uint16_t program = u.parseProgram();
  u.compileConsole(program);
  image.entryCode = u.m_entryCode;
  image.entryLines = u.m_entryLines;
  image.writeHeader(kNoFunction, kNoFunction);
  return true;
}

void Compiler::dropEntry(Image& image) {
  if (image.entryCode <= image.codeSize) image.codeSize = image.entryCode;
  if (image.entryLines <= image.lineCount) image.lineCount = image.entryLines;
  image.writeHeader(kNoFunction, kNoFunction);
}

}  // namespace lw::script
