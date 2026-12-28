#include "math/expr.h"

namespace lw::math {

Node g_nodes[kMaxNodes];
int g_nodeCount = 0;
char g_vars[kMaxVars];
int g_varCount = 0;

static const char* s_cur;
static int s_depth;
static constexpr int kMaxDepth = 24;

int varIndex(char letter) {
  for (int i = 0; i < g_varCount; i++)
    if (g_vars[i] == letter) return i;
  return -1;
}

void setSingleVar(char letter) {
  g_vars[0] = letter;
  g_varCount = 1;
}

static int newNode(Op op, int a, int b) {
  if (g_nodeCount >= kMaxNodes) {
    fail("Expression trop longue");
    return 0;
  }
  Node& n = g_nodes[g_nodeCount];
  n.op = op;
  n.dec = 0;
  n.var = 0;
  n.a = (int16_t)a;
  n.b = (int16_t)b;
  n.p = 0;
  n.q = 1;
  return g_nodeCount++;
}

int newNum(int64_t p, int64_t q) {
  int n = newNode(Op::Num, 0, 0);
  g_nodes[n].p = p;
  g_nodes[n].q = q;
  return n;
}

static bool isDigit(char c) { return c >= '0' && c <= '9'; }
static bool isLetter(char c) { return c >= 'a' && c <= 'z'; }

static void skip() {
  while (*s_cur == ' ') s_cur++;
}

static bool enter() {
  if (++s_depth > kMaxDepth) {
    fail("Expression trop imbriquée");
    return false;
  }
  return true;
}

static int parseSum();
static int parseUnary();

static int parseNumber() {
  int64_t p = 0, q = 1;
  int digits = 0;
  bool dec = false;
  while (isDigit(*s_cur)) {
    if (++digits > 17) {
      fail("Nombre trop long");
      return 0;
    }
    p = p * 10 + (*s_cur++ - '0');
  }
  if (*s_cur == '.') {
    dec = true;
    s_cur++;
    while (isDigit(*s_cur)) {
      if (++digits > 17) {
        fail("Nombre trop long");
        return 0;
      }
      p = p * 10 + (*s_cur++ - '0');
      q *= 10;
    }
  }
  if (digits == 0) {
    fail("Erreur de syntaxe");
    return 0;
  }
  int n = newNum(p, q);
  g_nodes[n].dec = dec && q > 1;
  return n;
}

static int parsePrimary() {
  skip();
  char c = *s_cur;
  if (isDigit(c) || c == '.') return parseNumber();
  if (isLetter(c)) {
    s_cur++;
    if (varIndex(c) < 0) {
      if (g_varCount >= kMaxVars) {
        fail("4 lettres au plus");
        return 0;
      }
      g_vars[g_varCount++] = c;
    }
    int n = newNode(Op::Var, 0, 0);
    g_nodes[n].var = c;
    return n;
  }
  if (c == '(') {
    s_cur++;
    int inner = parseSum();
    if (failed()) return 0;
    skip();
    if (*s_cur != ')') {
      fail("Parenthèse manquante");
      return 0;
    }
    s_cur++;
    return inner;
  }
  if (c == 0) {
    fail("Expression incomplète");
  } else if (c == ')') {
    fail("Parenthèse en trop");
  } else if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^' || c == '=' || c == '<' ||
             c == '>' || c == kLessEqual || c == kGreaterEqual) {
    fail("Erreur de syntaxe");
  } else {
    fail("Caractère non reconnu");
  }
  return 0;
}

static int parsePower() {
  int base = parsePrimary();
  if (failed()) return 0;
  skip();
  if (*s_cur != '^') return base;
  s_cur++;
  if (!enter()) return 0;
  int e = parseUnary();
  s_depth--;
  if (failed()) return 0;
  Rat k;
  if (!evalConst(e, k)) {
    if (!failed()) fail("Exposant : nombre entier attendu (pas de lettre)");
    return 0;
  }
  if (k.d != 1) {
    fail("Exposant : nombre entier attendu");
    return 0;
  }
  if (k.n < 0) {
    fail("Exposant négatif : non géré");
    return 0;
  }
  if (k.n > 20) {
    fail("Exposant trop grand (20 au plus)");
    return 0;
  }
  return newNode(Op::Pow, base, newNum(k.n, 1));
}

static int parseUnary() {
  skip();
  if (*s_cur == '-' || *s_cur == '+') {
    bool neg = *s_cur == '-';
    s_cur++;
    if (!enter()) return 0;
    int a = parseUnary();
    s_depth--;
    if (failed()) return 0;
    return neg ? newNode(Op::Neg, a, 0) : a;
  }
  return parsePower();
}

static int parseTerm() {
  int left = parseUnary();
  while (!failed()) {
    skip();
    char c = *s_cur;
    if (c == '*' || c == '/') {
      s_cur++;
      int right = parseUnary();
      left = newNode(c == '*' ? Op::Mul : Op::Div, left, right);
    } else if (isDigit(c) || c == '.' || isLetter(c) || c == '(') {
      int right = parsePower();
      left = newNode(Op::Mul, left, right);
    } else {
      break;
    }
  }
  return left;
}

static int parseSum() {
  if (!enter()) return 0;
  skip();
  int left;
  if (*s_cur == '-') {
    s_cur++;
    int t = parseTerm();
    left = newNode(Op::Neg, t, 0);
  } else {
    if (*s_cur == '+') s_cur++;
    left = parseTerm();
  }
  while (!failed()) {
    skip();
    char c = *s_cur;
    if (c != '+' && c != '-') break;
    s_cur++;
    int right = parseTerm();
    left = newNode(c == '+' ? Op::Add : Op::Sub, left, right);
  }
  s_depth--;
  return left;
}

static Rel parseRel() {
  skip();
  char c = *s_cur;
  if (c == '=') {
    s_cur++;
    return Rel::Eq;
  }
  if (c == kLessEqual) {
    s_cur++;
    return Rel::Le;
  }
  if (c == kGreaterEqual) {
    s_cur++;
    return Rel::Ge;
  }
  if (c == '<' || c == '>') {
    s_cur++;
    if (*s_cur == '=') {
      s_cur++;
      return c == '<' ? Rel::Le : Rel::Ge;
    }
    return c == '<' ? Rel::Lt : Rel::Gt;
  }
  return Rel::None;
}

bool parse(const char* input, Expr& out, bool allowRelation) {
  g_nodeCount = 0;
  g_varCount = 0;
  s_depth = 0;
  s_cur = input;
  out.root = out.lhs = out.rhs = -1;
  out.rel = Rel::None;
  skip();
  if (*s_cur == 0) {
    fail("Saisie vide");
    return false;
  }
  int left = parseSum();
  if (failed()) return false;
  Rel rel = parseRel();
  if (rel != Rel::None) {
    if (!allowRelation) {
      fail("Pas de signe =, <, >, ≤ ou ≥ pour cet outil");
      return false;
    }
    int right = parseSum();
    if (failed()) return false;
    if (parseRel() != Rel::None) {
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
  if (*s_cur != 0) {
    char c = *s_cur;
    bool known = c == ')' || c == '(' || c == '+' || c == '-' || c == '*' || c == '/' || c == '^' ||
                 c == '=' || c == '<' || c == '>' || c == kLessEqual || c == kGreaterEqual;
    fail(c == ')' ? "Parenthèse en trop" : (known ? "Erreur de syntaxe" : "Caractère non reconnu"));
    return false;
  }
  // Lettres par ordre alphabétique.
  for (int i = 1; i < g_varCount; i++)
    for (int j = i; j > 0 && g_vars[j - 1] > g_vars[j]; j--) {
      char t = g_vars[j];
      g_vars[j] = g_vars[j - 1];
      g_vars[j - 1] = t;
    }
  return true;
}

bool evalConst(int node, Rat& out) {
  const Node& n = g_nodes[node];
  Rat a, b;
  switch (n.op) {
    case Op::Num:
      out = makeRat(n.p, n.q);
      return true;
    case Op::Var:
      return false;
    case Op::Neg:
      if (!evalConst(n.a, a)) return false;
      out = rneg(a);
      return true;
    case Op::Pow:
      if (!evalConst(n.a, a)) return false;
      out = rpow(a, (int)g_nodes[n.b].p);
      return true;
    default:
      break;
  }
  if (!evalConst(n.a, a) || !evalConst(n.b, b)) return false;
  switch (n.op) {
    case Op::Add: out = radd(a, b); break;
    case Op::Sub: out = rsub(a, b); break;
    case Op::Mul: out = rmul(a, b); break;
    default: out = rdiv(a, b); break;
  }
  return true;
}

// ---------------------------------------------------------------- écriture

static bool isFraction(const Node& n) { return n.op == Op::Num && n.q != 1 && !n.dec; }

static int prec(int node) {
  const Node& n = g_nodes[node];
  switch (n.op) {
    case Op::Num:
      if (n.p < 0) return 2;
      return isFraction(n) ? 3 : 5;
    case Op::Var: return 5;
    case Op::Add:
    case Op::Sub: return 1;
    case Op::Neg: return 2;
    case Op::Mul:
    case Op::Div: return 3;
    case Op::Pow: return 4;
  }
  return 5;
}

static bool fracLike(int node) {
  const Node& n = g_nodes[node];
  return n.op == Op::Div || isFraction(n);
}

// Le texte écrit commence-t-il par un chiffre ou un signe ?
static bool beginsWithNumber(int node) {
  const Node& n = g_nodes[node];
  switch (n.op) {
    case Op::Num:
    case Op::Neg: return true;
    case Op::Var: return false;
    case Op::Pow: return prec(n.a) < 5 ? false : beginsWithNumber(n.a);
    case Op::Mul:
    case Op::Div: return prec(n.a) <= 2 ? false : beginsWithNumber(n.a);
    case Op::Add:
    case Op::Sub: return beginsWithNumber(n.a);
  }
  return false;
}

bool nodeIsSum(int node) { return prec(node) <= 2; }

static void putChild(Str& s, int node, bool paren) {
  if (paren) s.c('(');
  putNode(s, node);
  if (paren) s.c(')');
}

void putNodeP(Str& s, int node) { putChild(s, node, prec(node) <= 2); }

void putNode(Str& s, int node) {
  const Node& n = g_nodes[node];
  switch (n.op) {
    case Op::Num:
      if (n.dec)
        putDecimal(s, makeRat(n.p, n.q), 17, 6);
      else {
        s.i(n.p);
        if (n.q != 1) s.c('/').i(n.q);
      }
      break;
    case Op::Var: s.c(n.var); break;
    case Op::Add:
    case Op::Sub:
      putNode(s, n.a);
      s.s(n.op == Op::Add ? " + " : " - ");
      putChild(s, n.b, prec(n.b) <= 2);
      break;
    case Op::Neg:
      s.c('-');
      putChild(s, n.a, prec(n.a) <= 2);
      break;
    case Op::Mul: {
      bool lp = prec(n.a) <= 2, rp = prec(n.b) <= 2;
      putChild(s, n.a, lp);
      if (fracLike(n.a) || fracLike(n.b))
        s.s(" × ");
      else if (!rp && beginsWithNumber(n.b))
        s.s("×");
      putChild(s, n.b, rp);
      break;
    }
    case Op::Div: {
      bool lp = prec(n.a) <= 2 || fracLike(n.a);
      const Node& d = g_nodes[n.b];
      bool simple = d.op == Op::Var || (d.op == Op::Num && d.q == 1 && d.p >= 0) ||
                    (d.op == Op::Pow && prec(d.a) == 5);
      putChild(s, n.a, lp);
      s.c('/');
      putChild(s, n.b, !simple);
      break;
    }
    case Op::Pow:
      putChild(s, n.a, prec(n.a) < 5);
      putSup(s, (int)g_nodes[n.b].p);
      break;
  }
}

void putRel(Str& s, Rel rel) {
  switch (rel) {
    case Rel::Eq: s.s(" = "); break;
    case Rel::Lt: s.s(" < "); break;
    case Rel::Gt: s.s(" > "); break;
    case Rel::Le: s.s(" ≤ "); break;
    case Rel::Ge: s.s(" ≥ "); break;
    case Rel::None: break;
  }
}

Rel flipRel(Rel rel) {
  switch (rel) {
    case Rel::Lt: return Rel::Gt;
    case Rel::Gt: return Rel::Lt;
    case Rel::Le: return Rel::Ge;
    case Rel::Ge: return Rel::Le;
    default: return rel;
  }
}

}  // namespace lw::math
