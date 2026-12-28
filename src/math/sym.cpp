// Couche symbolique (phase 2) : réserve de nœuds, analyse de la saisie,
// écriture, évaluation décimale, conversions vers les polynômes de phase 1.

#include "math/sym.h"

#include <string.h>

namespace lw::math {

SNode g_sn[kMaxSNodes];
int g_snCount = 0;
int g_snPeak = 0;
const char kErrComplex[] = "Expression trop complexe";

// Nombres qui ne tiennent pas dans un nœud (int16) : table sans doublons.
static constexpr int kMaxBig = 48;
static Rat s_big[kMaxBig];
static int s_bigCount = 0;

void srelease(int mark) {
  if (mark >= 1 && mark <= g_snCount) g_snCount = mark;
}

void sreset() {
  g_snCount = 0;
  s_bigCount = 0;
  g_simpMerge = true;
  // Nœud 0 : le nombre 0 (rendu aussi après une erreur).
  g_sn[0] = {S::Num, 0, 0, 1};
  g_snCount = 1;
  setSingleVar('x');
}

static int node(S op, int8_t k, int a, int b) {
  if (g_snCount >= kMaxSNodes) {
    fail(kErrComplex);
    return 0;
  }
  if (failed()) return 0;
  g_sn[g_snCount] = {op, k, (int16_t)a, (int16_t)b};
  if (g_snCount + 1 > g_snPeak) g_snPeak = g_snCount + 1;
  return g_snCount++;
}

int sNum(Rat r) {
  if (failed()) return 0;
  if (r.n >= -32767 && r.n <= 32767 && r.d >= 1 && r.d <= 32767) return node(S::Num, 0, (int)r.n, (int)r.d);
  for (int i = 0; i < s_bigCount; i++)
    if (req(s_big[i], r)) return node(S::Num, 1, i, 0);
  if (s_bigCount >= kMaxBig) {
    fail(kErrComplex);
    return 0;
  }
  s_big[s_bigCount] = r;
  return node(S::Num, 1, s_bigCount++, 0);
}

int sLeaf(S op) { return node(op, 0, 0, 0); }
int sUn(S op, int a) { return node(op, 0, a, 0); }
int sBin(S op, int a, int b) { return node(op, 0, a, b); }

int sPow(int base, int k) {
  if (k == 0) return sInt(1);
  if (k == 1) return base;
  if (k < -120 || k > 120) {
    fail("Exposant trop grand");
    return 0;
  }
  if (k < 0) return sBin(S::Div, sInt(1), node(S::Pow, (int8_t)(-k), base, 0));
  return node(S::Pow, (int8_t)k, base, 0);
}

Rat sRat(int n) {
  const SNode& s = g_sn[n];
  if (s.op != S::Num) return R(0);
  if (s.k) return s_big[s.a];
  return {s.a, s.b};
}

bool sIsNum(int n, Rat* r) {
  if (g_sn[n].op != S::Num) return false;
  if (r) *r = sRat(n);
  return true;
}

bool sIsZero(int n) {
  Rat r;
  return sIsNum(n, &r) && r.n == 0;
}

bool sIsOne(int n) {
  Rat r;
  return sIsNum(n, &r) && rone(r);
}

static bool unary(S op) { return op == S::Neg || op == S::Exp || op == S::Ln || op == S::Sqrt || op == S::Sin || op == S::Cos || op == S::Pow; }
static bool binary(S op) { return op == S::Add || op == S::Sub || op == S::Mul || op == S::Div; }

bool sHasX(int n) {
  S op = g_sn[n].op;
  if (op == S::X) return true;
  if (unary(op)) return sHasX(g_sn[n].a);
  if (binary(op)) return sHasX(g_sn[n].a) || sHasX(g_sn[n].b);
  return false;
}

bool sHasOp(int n, S what) {
  S op = g_sn[n].op;
  if (op == what) return true;
  if (unary(op)) return sHasOp(g_sn[n].a, what);
  if (binary(op)) return sHasOp(g_sn[n].a, what) || sHasOp(g_sn[n].b, what);
  return false;
}

int sSize(int n) {
  S op = g_sn[n].op;
  if (unary(op)) return 1 + sSize(g_sn[n].a);
  if (binary(op)) return 1 + sSize(g_sn[n].a) + sSize(g_sn[n].b);
  return 1;
}

bool sConst(int n, Rat* out) {
  const SNode& s = g_sn[n];
  Rat a, b;
  switch (s.op) {
    case S::Num: *out = sRat(n); return true;
    case S::Neg:
      if (!sConst(s.a, &a)) return false;
      *out = rneg(a);
      return true;
    case S::Pow:
      if (!sConst(s.a, &a)) return false;
      *out = rpow(a, s.k);
      return true;
    case S::Add:
    case S::Sub:
    case S::Mul:
    case S::Div:
      if (!sConst(s.a, &a) || !sConst(s.b, &b)) return false;
      *out = s.op == S::Add ? radd(a, b) : s.op == S::Sub ? rsub(a, b) : s.op == S::Mul ? rmul(a, b) : rdiv(a, b);
      return !failed();
    default: return false;
  }
}

int sCmp(int x, int y) {
  if (x == y) return 0;
  const SNode& a = g_sn[x];
  const SNode& b = g_sn[y];
  if (a.op != b.op) return (int)a.op < (int)b.op ? -1 : 1;
  switch (a.op) {
    case S::Num: return rcmp(sRat(x), sRat(y));
    case S::X:
    case S::Y:
    case S::Yp: return 0;
    case S::Pow:
      if (a.k != b.k) return a.k < b.k ? -1 : 1;
      return sCmp(a.a, b.a);
    default: break;
  }
  int c = sCmp(a.a, b.a);
  if (c || !binary(a.op)) return c;
  return sCmp(a.b, b.b);
}

int sSubst(int n, int value) {
  if (!sHasX(n)) return n;
  const SNode s = g_sn[n];
  if (s.op == S::X) return value;
  if (s.op == S::Pow) return node(S::Pow, s.k, sSubst(s.a, value), 0);
  if (unary(s.op)) return sUn(s.op, sSubst(s.a, value));
  int a = sSubst(s.a, value);
  return sBin(s.op, a, sSubst(s.b, value));
}

// ---------------------------------------------------------------- saisie

static const char* s_in;
static int s_depth;
static int s_flags;
static int s_eNode;
static constexpr int kMaxDepth = 24;

static bool isDigit(char c) { return c >= '0' && c <= '9'; }
static bool isLetter(char c) { return c >= 'a' && c <= 'z'; }
static void skip() {
  while (*s_in == ' ') s_in++;
}
static bool enter() {
  if (++s_depth > kMaxDepth) {
    fail("Expression trop imbriquée");
    return false;
  }
  return true;
}
static bool word(const char* w) {
  int n = (int)strlen(w);
  if (strncmp(s_in, w, (size_t)n) != 0) return false;
  s_in += n;
  return true;
}

static int pSum();
static int pUnary();
static int pPower();

static int pNumber() {
  int64_t p = 0, q = 1;
  int digits = 0;
  while (isDigit(*s_in)) {
    if (++digits > 17) {
      fail("Nombre trop long");
      return 0;
    }
    p = p * 10 + (*s_in++ - '0');
  }
  if (*s_in == '.') {
    s_in++;
    while (isDigit(*s_in)) {
      if (++digits > 17) {
        fail("Nombre trop long");
        return 0;
      }
      p = p * 10 + (*s_in++ - '0');
      q *= 10;
    }
  }
  if (digits == 0) {
    fail("Erreur de syntaxe");
    return 0;
  }
  return sNum(makeRat(p, q));
}

static int pGroup() {
  // '(' déjà lu.
  int inner = pSum();
  if (failed()) return 0;
  skip();
  if (*s_in != ')') {
    fail("Parenthèse manquante");
    return 0;
  }
  s_in++;
  return inner;
}

static int pFuncArg() {
  skip();
  if (*s_in == '(') {
    s_in++;
    return pGroup();
  }
  if (*s_in == 0) {
    fail("Expression incomplète");
    return 0;
  }
  if (!enter()) return 0;
  int a = pPower();
  s_depth--;
  return a;
}

static int pPrimary() {
  skip();
  char c = *s_in;
  if (isDigit(c) || c == '.') return pNumber();
  if (c == '(') {
    s_in++;
    return pGroup();
  }
  S fn = S::Num;
  if (c == kSqrt) {
    s_in++;
    fn = S::Sqrt;
  } else if (word("sqrt")) {
    fn = S::Sqrt;
  } else if (word("exp")) {
    fn = S::Exp;
  } else if (word("ln")) {
    fn = S::Ln;
  } else if (word("sin")) {
    fn = S::Sin;
  } else if (word("cos")) {
    fn = S::Cos;
  }
  if (fn != S::Num) {
    int a = pFuncArg();
    if (failed()) return 0;
    return sUn(fn, a);
  }
  if (isLetter(c)) {
    s_in++;
    if (c == 'x') {
      if (s_flags & kNoX) {
        fail("Valeur attendue (pas de x)");
        return 0;
      }
      return sLeaf(S::X);
    }
    if (c == 'e') {
      s_eNode = sUn(S::Exp, sInt(1));
      return s_eNode;
    }
    if (c == 'y' && (s_flags & kAllowY)) {
      if (*s_in == '\'') {
        s_in++;
        return sLeaf(S::Yp);
      }
      return sLeaf(S::Y);
    }
    fail((s_flags & kAllowY) ? "Lettre inconnue : x, y, y' et e (constante) seulement"
                             : "Lettre inconnue : la variable est x (e : constante)");
    return 0;
  }
  if (c == 0) {
    fail("Expression incomplète");
  } else if (c == ')') {
    fail("Parenthèse en trop");
  } else if (c == kInfinity) {
    fail("∞ : seulement comme point d'une limite");
  } else if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^' || c == '=' || c == '<' || c == '>' ||
             c == kLessEqual || c == kGreaterEqual || c == '\'') {
    fail("Erreur de syntaxe");
  } else {
    fail("Caractère non reconnu");
  }
  return 0;
}

static int pPower() {
  int base = pPrimary();
  if (failed()) return 0;
  bool isE = base == s_eNode;
  skip();
  if (*s_in != '^') return base;
  s_in++;
  if (!enter()) return 0;
  int e = pUnary();
  s_depth--;
  if (failed()) return 0;
  if (isE) return sUn(S::Exp, e);
  Rat k;
  if (!sConst(e, &k)) {
    if (!failed()) fail("Exposant : nombre entier attendu (sauf e^…)");
    return 0;
  }
  if (k.n == 1 && k.d == 2) return sUn(S::Sqrt, base);
  if (k.d != 1) {
    fail("Exposant : nombre entier attendu");
    return 0;
  }
  if (k.n > 20 || k.n < -20) {
    fail("Exposant trop grand (20 au plus)");
    return 0;
  }
  return sPow(base, (int)k.n);
}

static int pUnary() {
  skip();
  if (*s_in == '-' || *s_in == '+') {
    bool neg = *s_in == '-';
    s_in++;
    if (!enter()) return 0;
    int a = pUnary();
    s_depth--;
    if (failed()) return 0;
    return neg ? sUn(S::Neg, a) : a;
  }
  return pPower();
}

static int pTerm() {
  int left = pUnary();
  while (!failed()) {
    skip();
    char c = *s_in;
    if (c == '*' || c == '/') {
      s_in++;
      int right = pUnary();
      left = sBin(c == '*' ? S::Mul : S::Div, left, right);
    } else if (isDigit(c) || c == '.' || isLetter(c) || c == '(' || c == kSqrt) {
      int right = pPower();
      left = sBin(S::Mul, left, right);
    } else {
      break;
    }
  }
  return left;
}

static int pSum() {
  if (!enter()) return 0;
  skip();
  int left;
  if (*s_in == '-') {
    s_in++;
    left = sUn(S::Neg, pTerm());
  } else {
    if (*s_in == '+') s_in++;
    left = pTerm();
  }
  while (!failed()) {
    skip();
    char c = *s_in;
    if (c != '+' && c != '-') break;
    s_in++;
    int right = pTerm();
    left = sBin(c == '+' ? S::Add : S::Sub, left, right);
  }
  s_depth--;
  return left;
}

static Rel pRel() {
  skip();
  char c = *s_in;
  if (c == '=') {
    s_in++;
    return Rel::Eq;
  }
  if (c == kLessEqual) {
    s_in++;
    return Rel::Le;
  }
  if (c == kGreaterEqual) {
    s_in++;
    return Rel::Ge;
  }
  if (c == '<' || c == '>') {
    s_in++;
    if (*s_in == '=') {
      s_in++;
      return c == '<' ? Rel::Le : Rel::Ge;
    }
    return c == '<' ? Rel::Lt : Rel::Gt;
  }
  return Rel::None;
}

bool sParse(const char* input, SExpr& out, int flags) {
  s_in = input ? input : "";
  s_depth = 0;
  s_flags = flags;
  s_eNode = -1;
  out.root = out.lhs = out.rhs = -1;
  out.rel = Rel::None;
  skip();
  if (*s_in == 0) {
    fail("Saisie vide");
    return false;
  }
  int left = pSum();
  if (failed()) return false;
  Rel rel = pRel();
  if (rel != Rel::None) {
    if (!(flags & kAllowRel)) {
      fail("Pas de signe =, <, >, ≤ ou ≥ pour cet outil");
      return false;
    }
    int right = pSum();
    if (failed()) return false;
    if (pRel() != Rel::None) {
      fail("Une seule relation (=, <, >, ≤, ≥) attendue");
      return false;
    }
    out.lhs = left;
    out.rhs = right;
    out.rel = rel;
  } else {
    out.root = left;
  }
  skip();
  if (*s_in != 0) {
    char c = *s_in;
    bool known = c == ')' || c == '(' || c == '+' || c == '-' || c == '*' || c == '/' || c == '^' || c == '=' ||
                 c == '<' || c == '>' || c == kLessEqual || c == kGreaterEqual || c == '\'';
    fail(c == ')' ? "Parenthèse en trop" : (known ? "Erreur de syntaxe" : "Caractère non reconnu"));
    return false;
  }
  return true;
}

static char s_fieldErr[Report::kTextSize];

bool sParseField(const char* name, const char* input, SExpr& out, int flags) {
  if (sParse(input, out, flags)) return true;
  if (!name) return false;
  Str s;
  s.init(s_fieldErr, sizeof s_fieldErr);
  s.s(name).s(" : ").s(g_error ? g_error : "erreur");
  g_error = nullptr;
  fail(s_fieldErr);
  return false;
}

// ---------------------------------------------------------------- écriture

static void put(Str& s, int n, bool tight);

static int firstFactor(int n) {
  while (g_sn[n].op == S::Mul) n = g_sn[n].a;
  return n;
}

// Facteurs d'un produit. Un produit à droite qui commence par un nombre
// négatif reste un seul facteur (écrit entre parenthèses : « u×(-2v) »).
static void collectMul(int n, int16_t* f, int& m, int cap) {
  if (g_sn[n].op == S::Mul) {
    collectMul(g_sn[n].a, f, m, cap);
    int b = g_sn[n].b;
    Rat r;
    bool negLead = g_sn[b].op == S::Mul && g_sn[firstFactor(b)].op == S::Num && sIsNum(firstFactor(b), &r) && r.n < 0;
    if (negLead && m < cap)
      f[m++] = (int16_t)b;
    else
      collectMul(b, f, m, cap);
    return;
  }
  if (m < cap) f[m++] = (int16_t)n;
}

bool sLeadNeg(int n) {
  const SNode& s = g_sn[n];
  switch (s.op) {
    case S::Num: return sRat(n).n < 0;
    case S::Neg: return true;
    case S::Mul: return sLeadNeg(firstFactor(n));
    case S::Div: return sLeadNeg(s.a);
    case S::Add:
    case S::Sub: return sLeadNeg(s.a);
    default: return false;
  }
}

static int prec(int n) {
  const SNode& s = g_sn[n];
  switch (s.op) {
    case S::Num: {
      Rat r = sRat(n);
      if (r.n < 0) return 2;
      return r.d != 1 ? 3 : 5;
    }
    case S::Add:
    case S::Sub: return 1;
    case S::Neg: return 2;
    case S::Mul:
    case S::Div: return sLeadNeg(n) ? 2 : 3;
    case S::Pow: return 4;
    default: return 5;
  }
}

static bool isFracNum(int n) {
  Rat r;
  return sIsNum(n, &r) && r.d != 1;
}

static bool beginsWithDigit(int n) {
  const SNode& s = g_sn[n];
  if (s.op == S::Num) return sRat(n).n >= 0;
  if (s.op == S::Pow) return g_sn[s.a].op == S::Num && sRat(s.a).n >= 0 && sRat(s.a).d == 1;
  return false;
}

static bool isXMono(int n) {
  const SNode& s = g_sn[n];
  return s.op == S::X || (s.op == S::Pow && g_sn[s.a].op == S::X);
}

static void putParen(Str& s, int n, bool paren, bool tight) {
  if (paren) s.c('(');
  put(s, n, paren ? false : tight);
  if (paren) s.c(')');
}

static bool simpleDen(int n) {
  const SNode& d = g_sn[n];
  return d.op == S::X || d.op == S::Y || d.op == S::Pow || d.op == S::Exp || d.op == S::Ln || d.op == S::Sqrt ||
         d.op == S::Sin || d.op == S::Cos || (d.op == S::Num && sRat(n).n > 0 && sRat(n).d == 1);
}

static void putAbs(Str& s, int n, bool tight);

// Produit (absFirst : sans le signe - du premier facteur).
static void putMul(Str& s, int n, bool absFirst) {
  int16_t f[24];
  int m = 0;
  collectMul(n, f, m, 24);
  int start = 0;
  Rat r = R(1);
  bool prevDiv = false, printed = false;
  if (sIsNum(f[0], &r)) {
    if (absFirst) r = rabs(r);
    start = 1;
    if (rone(r)) {
    } else if (r.n == -1 && r.d == 1) {
      s.c('-');
    } else if (r.d != 1 && m == 2 && isXMono(f[1])) {
      // « x³/3 », « -5x/2 »
      if (r.n < 0) s.c('-');
      int64_t an = r.n < 0 ? -r.n : r.n;
      if (an != 1) s.i(an);
      put(s, f[1], true);
      s.c('/').i(r.d);
      return;
    } else if (r.d != 1) {
      s.c('(');
      putRat(s, r);
      s.c(')');
      prevDiv = printed = true;
    } else {
      putRat(s, r);
      printed = true;
    }
  } else if (absFirst && g_sn[f[0]].op == S::Neg) {
    int g = g_sn[f[0]].a;
    bool paren = prec(g) <= 2 || g_sn[g].op == S::Div || isFracNum(g);
    putParen(s, g, paren, true);
    start = 1;
    printed = true;
    prevDiv = g_sn[g].op == S::Div || isFracNum(g);
  }
  for (int i = start; i < m; i++) {
    int g = f[i];
    S op = g_sn[g].op;
    bool paren = prec(g) <= 2 || op == S::Div || isFracNum(g);
    if (printed) {
      if (prevDiv || op == S::Div || (i > 0 && g_sn[f[i - 1]].op == S::Exp && !paren)) {
        s.s("×");
      } else if (!paren && beginsWithDigit(g)) {
        s.s("×");
      } else if (op == S::Ln || op == S::Sin || op == S::Cos) {
        s.c(' ');
      }
    }
    putParen(s, g, paren, true);
    prevDiv = op == S::Div || isFracNum(g);
    printed = true;
  }
}

static void putDiv(Str& s, int n, bool absNum) {
  const SNode& sn = g_sn[n];
  int a = sn.a;
  if (absNum) {
    bool p = isFracNum(a) || g_sn[a].op == S::Div || (g_sn[a].op == S::Neg && prec(g_sn[a].a) <= 2);
    if (p) s.c('(');
    putAbs(s, a, true);
    if (p) s.c(')');
  } else {
    bool lp = prec(a) <= 2 || g_sn[a].op == S::Div || isFracNum(a);
    putParen(s, a, lp, true);
  }
  s.c('/');
  putParen(s, sn.b, !simpleDen(sn.b), true);
}

// n sans son signe - de tête (n vérifie sLeadNeg, n n'est pas une somme).
static void putAbs(Str& s, int n, bool tight) {
  const SNode& sn = g_sn[n];
  switch (sn.op) {
    case S::Num: putRat(s, rabs(sRat(n))); return;
    case S::Neg: putParen(s, sn.a, prec(sn.a) <= 2, tight); return;
    case S::Mul: putMul(s, n, true); return;
    case S::Div:
      if (sLeadNeg(sn.a) && g_sn[sn.a].op != S::Add && g_sn[sn.a].op != S::Sub)
        putDiv(s, n, true);
      else
        put(s, n, tight);
      return;
    default: put(s, n, tight); return;
  }
}
static void put(Str& s, int n, bool tight) {
  if (s.over) return;
  const SNode& sn = g_sn[n];
  switch (sn.op) {
    case S::Num: putRat(s, sRat(n)); return;
    case S::X: s.c('x'); return;
    case S::Y: s.c('y'); return;
    case S::Yp: s.s("y'"); return;
    case S::Add: {
      put(s, sn.a, false);
      int b = sn.b;
      if (sLeadNeg(b) && g_sn[b].op != S::Add && g_sn[b].op != S::Sub) {
        s.s(" - ");
        bool p = g_sn[b].op == S::Neg && prec(g_sn[b].a) <= 1;
        if (p) s.c('(');
        putAbs(s, b, false);
        if (p) s.c(')');
      } else {
        s.s(" + ");
        putParen(s, b, prec(b) <= 1, false);
      }
      return;
    }
    case S::Sub:
      put(s, sn.a, false);
      s.s(" - ");
      putParen(s, sn.b, prec(sn.b) <= 2, false);
      return;
    case S::Neg:
      s.c('-');
      putParen(s, sn.a, prec(sn.a) <= 2, tight);
      return;
    case S::Mul: putMul(s, n, false); return;
    case S::Div:
      if (sLeadNeg(sn.a) && g_sn[sn.a].op != S::Add && g_sn[sn.a].op != S::Sub) {
        s.c('-');
        putDiv(s, n, true);
      } else {
        putDiv(s, n, false);
      }
      return;
    case S::Pow: {
      int b = sn.a;
      S bo = g_sn[b].op;
      bool paren = prec(b) < 5 || bo == S::Exp || (bo == S::Num && sRat(b).d != 1);
      putParen(s, b, paren, true);
      putSup(s, sn.k);
      return;
    }
    case S::Exp: {
      int u = sn.a;
      Rat r;
      if (sIsNum(u, &r) && r.d == 1 && r.n >= 1) {
        s.c('e');
        if (r.n > 1) putSup(s, (int)r.n);
        return;
      }
      if (g_sn[u].op == S::X) {
        s.s("e^x");
        return;
      }
      s.s("e^(");
      put(s, u, false);
      s.c(')');
      return;
    }
    case S::Ln: {
      Rat r;
      if (!tight && sIsNum(sn.a, &r) && r.n > 0 && r.d == 1) {
        s.s("ln ").i(r.n);
        return;
      }
      s.s("ln(");
      put(s, sn.a, false);
      s.c(')');
      return;
    }
    case S::Sqrt: {
      Rat r;
      if (g_sn[sn.a].op == S::X || (sIsNum(sn.a, &r) && r.n >= 0 && r.d == 1)) {
        s.s("√");
        put(s, sn.a, true);
        return;
      }
      s.s("√(");
      put(s, sn.a, false);
      s.c(')');
      return;
    }
    case S::Sin:
    case S::Cos:
      s.s(sn.op == S::Sin ? "sin(" : "cos(");
      put(s, sn.a, false);
      s.c(')');
      return;
  }
}

void sPut(Str& s, int n) { put(s, n, false); }

void sPutP(Str& s, int n) {
  bool p = prec(n) <= 2;
  if (p) s.c('(');
  sPut(s, n);
  if (p) s.c(')');
}

void putApprox(Str& s, double v) {
  double a = v < 0 ? -v : v;
  if (a != 0 && a < 0.01)
    putDouble(s, v, 6);
  else
    putDouble(s, v, 3);
}

void sPutShort(char* dst, int size, int n) {
  Line l;
  sPut(l, n);
  Str d;
  d.init(dst, size);
  if (!l.over && l.n < size && l.n <= 18) {
    d.s(l.b);
    return;
  }
  double v;
  if (sValue(n, &v)) {
    d.s("≈ ");
    putApprox(d, v);
  } else {
    d.c('?');
  }
}

// ---------------------------------------------------------------- calcul décimal

static const double kLn2 = 0.69314718055994530942;
static const double kPi = 3.14159265358979323846;

double dexp(double x) {
  if (x > 709) return 1e308;
  if (x < -745) return 0;
  double k = x / kLn2;
  int ki = (int)(k < 0 ? k - 0.5 : k + 0.5);
  double r = x - ki * kLn2;
  double term = 1, sum = 1;
  for (int i = 1; i < 18; i++) {
    term *= r / i;
    sum += term;
  }
  while (ki > 0) {
    sum *= 2;
    ki--;
  }
  while (ki < 0) {
    sum *= 0.5;
    ki++;
  }
  return sum;
}

double dln(double x) {
  if (x <= 0) return -1e308;
  int e = 0;
  while (x >= 2) {
    x *= 0.5;
    e++;
  }
  while (x < 1) {
    x *= 2;
    e--;
  }
  double t = (x - 1) / (x + 1), t2 = t * t, term = t, sum = 0;
  for (int i = 1; i < 40; i += 2) {
    sum += term / i;
    term *= t2;
  }
  return 2 * sum + e * kLn2;
}

static double reduceAngle(double x) {
  double twoPi = 2 * kPi;
  if (x > 1e9 || x < -1e9) return 0;
  double k = x / twoPi;
  long long ki = (long long)(k < 0 ? k - 0.5 : k + 0.5);
  return x - (double)ki * twoPi;
}

double dsin(double x) {
  x = reduceAngle(x);
  double term = x, sum = x, x2 = x * x;
  for (int i = 1; i < 14; i++) {
    term *= -x2 / ((2 * i) * (2 * i + 1));
    sum += term;
  }
  return sum;
}

double dcos(double x) {
  x = reduceAngle(x);
  double term = 1, sum = 1, x2 = x * x;
  for (int i = 1; i < 14; i++) {
    term *= -x2 / ((2 * i - 1) * (2 * i));
    sum += term;
  }
  return sum;
}

static bool finite(double v) { return v == v && v < 1e300 && v > -1e300; }

bool sEval(int n, double x, double* out) {
  const SNode& s = g_sn[n];
  double a = 0, b = 0;
  switch (s.op) {
    case S::Num: *out = rdouble(sRat(n)); return true;
    case S::X: *out = x; return true;
    case S::Y:
    case S::Yp: return false;
    default: break;
  }
  if (!sEval(s.a, x, &a)) return false;
  if (binary(s.op) && !sEval(s.b, x, &b)) return false;
  double r = 0;
  switch (s.op) {
    case S::Add: r = a + b; break;
    case S::Sub: r = a - b; break;
    case S::Mul: r = a * b; break;
    case S::Div:
      if (b == 0) return false;
      r = a / b;
      break;
    case S::Neg: r = -a; break;
    case S::Pow: {
      r = 1;
      int k = s.k < 0 ? -s.k : s.k;
      for (int i = 0; i < k; i++) r *= a;
      if (s.k < 0) {
        if (r == 0) return false;
        r = 1 / r;
      }
      break;
    }
    case S::Exp:
      if (a > 700) return false;
      r = dexp(a);
      break;
    case S::Ln:
      if (a <= 0) return false;
      r = dln(a);
      break;
    case S::Sqrt:
      if (a < 0) return false;
      r = dsqrt(a);
      break;
    case S::Sin: r = dsin(a); break;
    case S::Cos: r = dcos(a); break;
    default: return false;
  }
  if (!finite(r)) return false;
  *out = r;
  return true;
}

bool sValue(int n, double* out) { return sEval(n, 0, out); }

// ---------------------------------------------------------------- polynômes

bool sIsPoly(int n) {
  const SNode& s = g_sn[n];
  switch (s.op) {
    case S::Num:
    case S::X: return true;
    case S::Add:
    case S::Sub:
    case S::Mul: return sIsPoly(s.a) && sIsPoly(s.b);
    case S::Neg: return sIsPoly(s.a);
    case S::Div: {
      Rat c;
      return sIsPoly(s.a) && sConst(s.b, &c) && c.n != 0;
    }
    case S::Pow: return s.k > 0 && sIsPoly(s.a);
    default: return false;
  }
}

bool sToPoly(int n, Poly& out) {
  if (failed()) return false;
  if (!sIsPoly(n)) return false;
  const SNode& s = g_sn[n];
  int m = pmark();
  switch (s.op) {
    case S::Num: pconst(out, sRat(n)); break;
    case S::X: pmono(out, R(1), expOf(0, 1)); break;
    case S::Neg:
      sToPoly(s.a, out);
      pscale(out, R(-1));
      break;
    case S::Add:
    case S::Sub: {
      sToPoly(s.a, out);
      Poly* t = palloc();
      sToPoly(s.b, *t);
      paddScaled(out, *t, R(s.op == S::Add ? 1 : -1));
      break;
    }
    case S::Mul: {
      sToPoly(s.a, out);
      Poly* y = palloc();
      sToPoly(s.b, *y);
      Poly* x = palloc();
      pmul(*x, out, *y);
      pcopy(out, *x);
      break;
    }
    case S::Div: {
      Rat c;
      sToPoly(s.a, out);
      sConst(s.b, &c);
      pscale(out, rdiv(R(1), c));
      break;
    }
    case S::Pow: {
      Poly* b = palloc();
      sToPoly(s.a, *b);
      ppow(out, *b, s.k);
      break;
    }
    default: break;
  }
  prelease(m);
  return !failed();
}

int sFromPoly(const Poly& p) {
  if (p.n == 0) return sInt(0);
  int sum = -1;
  for (int i = 0; i < p.n; i++) {
    Rat c = p.t[i].c;
    int k = expGet(p.t[i].e, 0);
    int t;
    if (k == 0) {
      t = sNum(c);
    } else {
      int base = k == 1 ? sLeaf(S::X) : sPow(sLeaf(S::X), k);
      t = rone(c) ? base : sBin(S::Mul, sNum(c), base);
    }
    sum = sum < 0 ? t : sBin(S::Add, sum, t);
  }
  return sum;
}

bool pdivExact(const Poly& a, const Poly& b, Poly& q) {
  pzero(q);
  int db = pdeg(b);
  if (db < 0 || failed()) return false;
  int m = pmark();
  Poly* r = palloc();
  Poly* t = palloc();
  pcopy(*r, a);
  Rat lead = pcoef(b, expOf(0, db));
  int guard = 0;
  while (!pisZero(*r) && !failed() && guard++ < 70) {
    int dr = pdeg(*r);
    if (dr < db) break;
    Rat c = rdiv(pcoef(*r, expOf(0, dr)), lead);
    paddTerm(q, c, expOf(0, dr - db));
    pcopy(*t, b);
    pmulMono(*t, c, expOf(0, dr - db));
    paddScaled(*r, *t, R(-1));
  }
  bool ok = pisZero(*r) && !failed();
  prelease(m);
  return ok;
}

void pderiv(Poly& d, const Poly& p) {
  pzero(d);
  for (int i = 0; i < p.n; i++) {
    int k = expGet(p.t[i].e, 0);
    if (k > 0) paddTerm(d, rmul(p.t[i].c, R(k)), expOf(0, k - 1));
  }
}

}  // namespace lw::math
