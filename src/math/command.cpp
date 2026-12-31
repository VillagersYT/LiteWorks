// Console de commandes « à la KhiCAS » (contrat : math/command.h).
// Chaque commande est traduite vers les outils pas à pas existants (phases
// 1 à 4) ou vers ceux de la phase 5 (math/p5_*), dans un seul Report.
#include "math/command.h"

#include <string.h>

#include "math/p3_common.h"
#include "math/p4_tools.h"
#include "math/p5_common.h"
#include "math/tools.h"

namespace lw::math {

// ---------------------------------------------------------------- réponse

static char s_answer[192];
static Str s_ans;
static bool s_ansSet = false;

void setAnswer(const char* text) {
  s_ans.init(s_answer, sizeof s_answer);
  s_ans.s(text ? text : "");
  s_ansSet = true;
}

Str& answerStr() {
  if (!s_ansSet) {
    s_ans.init(s_answer, sizeof s_answer);
    s_ansSet = true;
  }
  return s_ans;
}

const char* commandAnswer() {
  if (s_ans.b != s_answer || s_ans.over || s_ans.n >= kInputCapacity) return "";
  return s_answer;
}

namespace {

using p5::Args;

// ---------------------------------------------------------------- affichage → tampon
// Convertit un texte affiché (« -√3/2 », « 2x² - 1 », « 0,25 ») en saisie.
// false si un symbole n'a pas d'équivalent (ℝ, ∈, →…).
bool toInput(const char* src, Str& out) {
  const unsigned char* p = (const unsigned char*)src;
  char sup[16];
  int ns = 0;
  auto flushSup = [&]() {
    if (!ns) return;
    sup[ns] = 0;
    out.c('^');
    bool simple = ns == 1 && sup[0] != '-';
    if (!simple) out.c('(');
    out.s(sup);
    if (!simple) out.c(')');
    ns = 0;
  };
  while (*p) {
    char sd = 0;
    int len = 1;
    if (p[0] == 0xC2 && (p[1] == 0xB2 || p[1] == 0xB3 || p[1] == 0xB9)) {
      sd = p[1] == 0xB2 ? '2' : (p[1] == 0xB3 ? '3' : '1');
      len = 2;
    } else if (p[0] == 0xE2 && p[1] == 0x81 && (p[2] == 0xB0 || (p[2] >= 0xB4 && p[2] <= 0xB9) || p[2] == 0xBB)) {
      sd = p[2] == 0xBB ? '-' : (char)('0' + (p[2] - 0xB0));
      len = 3;
    }
    if (sd) {
      if (ns < 14) sup[ns++] = sd;
      p += len;
      continue;
    }
    flushSup();
    unsigned char c = *p;
    if (c < 0x80) {
      if (c == ' ') {
        p++;
        continue;
      }
      if (c == ',' && out.n > 0 && out.b[out.n - 1] >= '0' && out.b[out.n - 1] <= '9' && p[1] >= '0' &&
          p[1] <= '9') {
        out.c('.');
      } else {
        out.c((char)c);
      }
      p++;
      continue;
    }
    struct G {
      const char* g;
      const char* r;
    };
    static const G kMap[] = {{"×", "*"}, {"÷", "/"}, {"·", "*"},    {"√", "\x03"}, {"π", "pi"},
                             {"∞", "\x04"}, {"≤", "\x01"}, {"≥", "\x02"}, {"−", "-"},   {"\xC2\xA0", ""}};
    bool found = false;
    for (const G& g : kMap) {
      int n = (int)strlen(g.g);
      if (strncmp((const char*)p, g.g, (size_t)n) == 0) {
        out.s(g.r);
        p += n;
        found = true;
        break;
      }
    }
    if (!found) return false;
  }
  flushSup();
  return !out.over;
}

void answerFrom(const char* display) {
  Str& a = answerStr();
  a.init(s_answer, sizeof s_answer);
  if (!toInput(display, a)) a.init(s_answer, sizeof s_answer);
}

// Texte après le dernier « = » d'un résultat, coupé avant « ≈ », « , » ou « [ ».
void answerAfterEq(const char* text) {
  char buf[Report::kTextSize];
  const char* p = text;
  for (const char* q = strstr(text, " = "); q; q = strstr(q + 1, " = ")) p = q + 3;
  int n = 0;
  for (; p[n] && n < (int)sizeof buf - 1; n++) {
    if (strncmp(p + n, " ≈", 4) == 0 || strncmp(p + n, ", ", 2) == 0 || strncmp(p + n, " [", 2) == 0)
      break;
    buf[n] = p[n];
  }
  buf[n] = 0;
  if (p == text && strstr(text, "≈ ") == text) {
    // « ≈ 1,5 » seul : pas de valeur exacte
    answerFrom(text + strlen("≈ "));
    return;
  }
  answerFrom(buf);
}

// Résultat (Result) n° k contenant `sub` (nullptr : le premier).
const char* findResult(const char* sub, int skip = 0) {
  Report* r = report();
  for (int i = 0; i < r->count; i++) {
    const Report::Item& it = r->items[i];
    if (it.kind != Kind::Result) continue;
    if (sub && !strstr(it.text, sub)) continue;
    if (skip-- > 0) continue;
    return it.text;
  }
  return nullptr;
}

int resultCount() {
  Report* r = report();
  int n = 0;
  for (int i = 0; i < r->count; i++)
    if (r->items[i].kind == Kind::Result) n++;
  return n;
}

// Seuls les résultats contenant `sub` restent des résultats (les autres
// deviennent des étapes), s'il y en a au moins un.
void focus(const char* sub) {
  if (!findResult(sub)) return;
  Report* r = report();
  for (int i = 0; i < r->count; i++) {
    Report::Item& it = r->items[i];
    if (it.kind == Kind::Result && !strstr(it.text, sub)) it.kind = Kind::Step;
  }
}

// « S = { 2 ; 3 } » → « [2,3] » ; un seul élément → « 2 ».
void answerFromSet(const char* text) {
  const char* p = strstr(text, "{");
  if (!p) {
    if (strstr(text, "∅")) setAnswer("");
    return;
  }
  const char* e = strstr(p, "}");
  if (!e) return;
  char buf[Report::kTextSize];
  int n = 0, items = 1;
  for (const char* q = p + 1; q < e && n < (int)sizeof buf - 2; q++) {
    if (*q == ';') {
      buf[n++] = ',';
      items++;
    } else {
      buf[n++] = *q;
    }
  }
  buf[n] = 0;
  Str& a = answerStr();
  a.init(s_answer, sizeof s_answer);
  if (items > 1) a.c('[');
  if (!toInput(buf, a)) {
    a.init(s_answer, sizeof s_answer);
    return;
  }
  if (items > 1) a.c(']');
}

// ---------------------------------------------------------------- état

void resetState() {
  g_error = nullptr;
  g_once = 0;
  poolReset();
  sreset();
  p4::setFractions(false);
}

// Recommence le compte rendu (essai d'un autre outil).
void restart() {
  Report* r = report();
  beginReport(r);
  resetState();
}

// Lettres de la saisie (hors noms de fonctions) : bits a-z ; drapeaux.
struct Scan {
  uint32_t letters;  // variables (une lettre)
  bool trig, expln, sqrt, pi, conj, i, e;
};

void scan(const char* s, Scan& sc) {
  memset(&sc, 0, sizeof sc);
  static const char* const kWords[] = {"sqrt", "exp", "ln", "sin", "cos", "tan", "pi", "conj", "arctan"};
  for (const char* p = s; *p;) {
    char c = *p;
    if (c == kSqrt) sc.sqrt = true;
    if (!(c >= 'a' && c <= 'z')) {
      p++;
      continue;
    }
    int w = -1;
    for (int k = 0; k < (int)(sizeof kWords / sizeof kWords[0]); k++)
      if (strncmp(p, kWords[k], strlen(kWords[k])) == 0) {
        w = k;
        break;
      }
    if (w >= 0) {
      if (w == 0) sc.sqrt = true;
      if (w == 1 || w == 2) sc.expln = true;
      if (w >= 3 && w <= 5) sc.trig = true;
      if (w == 6) sc.pi = true;
      if (w == 7) sc.conj = true;
      p += strlen(kWords[w]);
      continue;
    }
    if (c == 'e') {
      sc.e = sc.expln = true;
    } else if (c == 'i') {
      sc.i = true;
    } else {
      sc.letters |= 1u << (c - 'a');
    }
    p++;
  }
}

// ---------------------------------------------------------------- outils existants

void runExpand(const char* in) {
  Expr e;
  if (parse(in, e, false)) toolExpand(e.root);
}
void runFactor(const char* in) {
  Expr e;
  if (parse(in, e, false)) toolFactor(e.root);
}
void runSolve1(const char* in) {
  Expr e;
  if (parse(in, e, true)) toolSolve(e);
}
void runQuadratic(const char* in) {
  Expr e;
  if (parse(in, e, false)) toolQuadratic(e.root);
}
void runFractions(const char* in) {
  Expr e;
  if (parse(in, e, false)) toolFractions(e.root);
}
void runFields3(Tool t, const char* a, const char* b, const char* c) {
  const char* f[kMaxFields] = {a ? a : "", b ? b : "", c ? c : ""};
  switch (t) {
    case Tool::Tangent: toolTangent(f); break;
    case Tool::Primitive: toolPrimitive(f); break;
    case Tool::Differential: toolDifferential(f); break;
    case Tool::Limits: toolLimits(f); break;
    case Tool::Triangle: p4::toolTriangle(f); break;
    case Tool::Vectors: p4::toolVectors(f); break;
    case Tool::Matrix: p3::toolMatrix(f[0], f[1], f[2]); break;
    default: break;
  }
}
void runTrigo(const char* in) {
  p4::setFractions(true);
  p4::toolTrigo(in);
}

// Forme simplifiée d'une expression en x (couche symbolique).
void symSimplify(const char* in, bool withValue) {
  SExpr e;
  if (!sParse(in, e, 0)) return;
  bool hasX = sHasX(e.root);
  if (hasX) emitExpr(Kind::Step, "f(x) = ", e.root);
  int c = simp(e.root);
  if (failed()) return;
  Line l;
  if (hasX) l.s("f(x) = ");
  sPut(l, c);
  double v;
  bool approx = false;
  if (!hasX && sValue(c, &v)) {
    Rat r;
    approx = !(sConst(c, &r) && isDecimalExact(r, 6));
    if (approx) {
      l.s(" ≈ ");
      putApprox(l, v);
    } else if (r.d != 1) {
      l.s(" = ");
      putDecimal(l, r, 6, 4);
    }
  }
  if (!hasX && !withValue) approx = false;
  emit(Kind::Result, l);
  Line a;
  sPut(a, c);
  answerFrom(a.b);
}

// ---------------------------------------------------------------- plain

// Matrices : « [..] op [..] », « [..]^n », « k[..] ».
bool matrixExpr(const char* s) {
  if (s[0] != '[') return false;
  int depth = 0, i = 0;
  for (; s[i]; i++) {
    if (s[i] == '[') depth++;
    if (s[i] == ']' && --depth == 0) break;
  }
  if (!s[i]) {
    fail("Crochet fermant ] manquant");
    return true;
  }
  static char A[kInputCapacity + 8], B[kInputCapacity + 8];
  int la = i + 1;
  if (la > kInputCapacity) la = kInputCapacity;
  memcpy(A, s, (size_t)la);
  A[la] = 0;
  const char* rest = s + i + 1;
  while (*rest == ' ') rest++;
  p5::RMat ma, mb, mr;
  if (!p5::parseMat(A, ma, "A")) return true;
  if (!*rest) {
    runFields3(Tool::Matrix, A, "", "");
    p5::RMat m = ma;
    Str& an = answerStr();
    an.init(s_answer, sizeof s_answer);
    p5::putMatIn(an, m);
    return true;
  }
  char op = *rest++;
  while (*rest == ' ') rest++;
  if (op == '^') {
    static char opText[24];
    Str o;
    o.init(opText, sizeof opText);
    o.s("A^").s(rest);
    p3::Cur c = {rest, 0};
    int64_t n;
    bool num = p3::readExponent(c, n) && c.end();
    if (!num) {
      if (!failed()) fail("Puissance : exposant entier attendu");
      return true;
    }
    runFields3(Tool::Matrix, A, "", opText);
    if (failed() || ma.r != ma.c || n < 0 || n > 64) return true;
    mr = ma;
    for (int k = 1; k < n && !failed(); k++) {
      p5::RMat t;
      t.r = t.c = ma.r;
      for (int r = 0; r < ma.r; r++)
        for (int q = 0; q < ma.r; q++) {
          Rat acc = R(0);
          for (int j = 0; j < ma.r; j++) acc = radd(acc, rmul(mr.a[r][j], ma.a[j][q]));
          t.a[r][q] = acc;
        }
      mr = t;
    }
    if (n == 0) {
      for (int r = 0; r < ma.r; r++)
        for (int q = 0; q < ma.r; q++) mr.a[r][q] = R(r == q);
    }
    if (failed()) {
      g_error = nullptr;
      return true;
    }
    Str& an = answerStr();
    an.init(s_answer, sizeof s_answer);
    p5::putMatIn(an, mr);
    return true;
  }
  if (op != '*' && op != '+' && op != '-') {
    fail("Matrices : A*B, A+B, A-B ou A^n");
    return true;
  }
  int lb = (int)strlen(rest);
  if (lb > kInputCapacity) lb = kInputCapacity;
  memcpy(B, rest, (size_t)lb);
  B[lb] = 0;
  if (!p5::parseMat(B, mb, "B")) return true;
  runFields3(Tool::Matrix, A, B, op == '*' ? "AB" : (op == '+' ? "A+B" : "A-B"));
  if (failed()) return true;
  if (op == '*') {
    if (ma.c != mb.r) return true;
    mr.r = ma.r;
    mr.c = mb.c;
    for (int r = 0; r < mr.r; r++)
      for (int q = 0; q < mr.c; q++) {
        Rat acc = R(0);
        for (int j = 0; j < ma.c; j++) acc = radd(acc, rmul(ma.a[r][j], mb.a[j][q]));
        mr.a[r][q] = acc;
      }
  } else {
    if (ma.r != mb.r || ma.c != mb.c) return true;
    mr = ma;
    for (int r = 0; r < mr.r; r++)
      for (int q = 0; q < mr.c; q++)
        mr.a[r][q] = op == '+' ? radd(ma.a[r][q], mb.a[r][q]) : rsub(ma.a[r][q], mb.a[r][q]);
  }
  if (failed()) {
    g_error = nullptr;
    return true;
  }
  Str& an = answerStr();
  an.init(s_answer, sizeof s_answer);
  p5::putMatIn(an, mr);
  return true;
}

// Notation scientifique ou exposant hors de la plage du moteur exact
// (Puissance 10 explicite, ou exposant négatif / supérieur à 20).
bool wideNumeric(const char* s) {
  for (const char* p = s; *p; p++) {
    if (*p == '*') {
      const char* q = p + 1;
      while (*q == ' ') q++;
      if (q[0] == '1' && q[1] == '0') {
        q += 2;
        while (*q == ' ') q++;
        if (*q == '^') return true;
      }
    }
    if (*p != '^') continue;
    const char* q = p + 1;
    while (*q == ' ') q++;
    if (*q == '(') {
      q++;
      while (*q == ' ') q++;
    }
    if (*q == '-') return true;
    if (*q == '+') q++;
    int value = 0, digits = 0;
    while (*q >= '0' && *q <= '9') {
      if (value < 1000) value = value * 10 + (*q - '0');
      digits++;
      q++;
    }
    if (digits && value > 20) return true;
  }
  return false;
}

// Valeur trop petite ou trop grande pour un affichage décimal ordinaire :
// la console l'écrit alors en notation scientifique.
bool extremeValue(double v) {
  double a = v < 0 ? -v : v;
  return a >= 1e9 || (a != 0 && a < 1e-4);
}

void plainExpr(const char* s) {
  if (matrixExpr(s)) return;
  int len = (int)strlen(s);
  // n! (factorielle)
  if (len > 1 && s[len - 1] == '!') {
    Args a;
    a.n = 1;
    a.p[0] = s;
    a.len[0] = len - 1;
    p5::toolComb(a, 2);
    return;
  }
  Scan sc;
  scan(s, sc);
  bool rel = false;
  for (const char* p = s; *p; p++)
    if (*p == '=' || *p == '<' || *p == '>' || *p == kLessEqual || *p == kGreaterEqual) rel = true;
  if (rel) {
    fail("Équation : utiliser solve(…) (ex. solve(x^2=4))");
    return;
  }
  if (sc.i || sc.conj) {
    p3::toolComplex(s);
    const char* r = findResult("z = ");
    if (r) {
      focus("z = ");
      answerAfterEq(r);
    }
    return;
  }
  if (sc.letters == 0) {
    if (sc.trig) {
      runTrigo(s);
      const char* r = findResult(" = ");
      if (r) answerAfterEq(r);
      return;
    }
    if (!sc.expln && !sc.pi && !sc.sqrt && !wideNumeric(s)) {
      runFractions(s);
      if (failed()) return;
      const char* r = findResult("A = ");
      if (!r) return;
      answerAfterEq(r);
      return;
    }
    if (!sc.expln) {
      p4::Val v;
      p4::Slice sl = {s, len};
      if (!p4::parseVal(sl, v, 0, nullptr)) return;
      Line l;
      if (v.pi == 0 && v.m.ok && !extremeValue(v.m.v)) {
        l.s("A");
        p4::putEq(l, v.m, 4);
        emit(Kind::Result, l);
        Line a;
        p4::putEx(a, v.m);
        answerFrom(a.b);
        return;
      }
      double x = v.m.v;
      if (v.pi == 1 && p4::exIsRat(v.m)) {
        x = rdouble(v.m.a) * p4::kPiD;
        Line a;
        p4::putPi(a, v.m.a);
        l.s("A = ").s(a.b).s(" ≈ ");
        p4::putD(l, x, 4);
        emit(Kind::Result, l);
        answerFrom(a.b);
        return;
      }
      l.s("A ≈ ");
      p4::putD(l, x, 6);
      emit(Kind::Result, l);
      Line a;
      p4::putD(a, x, 6);
      answerFrom(a.b);
      return;
    }
    symSimplify(s, true);
    return;
  }
  if (sc.letters == (1u << ('x' - 'a')) && (sc.expln || sc.trig || sc.sqrt || strchr(s, '/'))) {
    symSimplify(s, false);
    return;
  }
  if (sc.expln || sc.trig || sc.sqrt) {
    fail("Fonctions (e, ln, √, sin, cos) : la seule variable est x");
    return;
  }
  runExpand(s);
  const char* r = findResult("A = ");
  if (r) answerAfterEq(r);
}

// ---------------------------------------------------------------- commandes

#define H(name) void name(const Args& a)

const char* A0(const Args& a) { return p5::argStr(a, 0); }

H(cExpand) {
  const char* s = A0(a);
  Scan sc;
  scan(s, sc);
  if ((sc.expln || sc.trig || sc.sqrt) && (sc.letters & ~(1u << ('x' - 'a'))) == 0) {
    symSimplify(s, false);
    return;
  }
  runExpand(s);
  if (failed() && sc.letters == (1u << ('x' - 'a')) && strchr(s, '/')) {
    restart();
    symSimplify(s, false);
    return;
  }
  const char* r = findResult("A = ");
  if (r) answerAfterEq(r);
}

H(cFactor) {
  const char* s = A0(a);
  Scan sc;
  scan(s, sc);
  if (sc.letters == 0 && !sc.expln && !sc.sqrt && !sc.pi && !sc.i) {
    Rat v;
    p3::Cur c = {s, 0};
    Attempt at;
    at.begin();
    bool num = p3::parseRat(c, v) && c.end();
    at.end();
    if (num && v.d == 1) {
      p3::toolArithmetic(s);
      const char* r = findResult(" = ");
      if (r) answerAfterEq(r);
      return;
    }
  }
  runFactor(s);
  const char* r = findResult("A = ");
  if (r) answerAfterEq(r);
}

H(cSimplify) {
  const char* s = A0(a);
  Scan sc;
  scan(s, sc);
  if (sc.letters & ~(1u << ('x' - 'a'))) {
    runExpand(s);
    const char* r = findResult("A = ");
    if (r) answerAfterEq(r);
    return;
  }
  if (sc.letters == 0 && !sc.expln && !sc.trig) {
    plainExpr(s);
    return;
  }
  symSimplify(s, true);
}

bool isList(const char* s) { return s[0] == '['; }

void solveOne(const char* s) {
  Scan sc;
  scan(s, sc);
  if (sc.trig) {
    runTrigo(s);
    const char* r = findResult("Dans ]-π ; π] : S = ");
    if (r) answerFromSet(r);
    return;
  }
  if (sc.i) {
    p3::toolComplex(s);
    return;
  }
  if (sc.expln) {
    toolExpLn(s);
    const char* r = findResult("S = ");
    if (r) answerFromSet(r);
    return;
  }
  if (!p5::rationalSolve(s)) runSolve1(s);
  const char* r = findResult("S = ");
  if (r && strstr(r, "{")) answerFromSet(r);
}

H(cSolve) {
  const char* s = A0(a);
  if (isList(s)) {
    // solve([eq1,eq2],[x,y])
    Args eqs, vars;
    if (!p5::splitArgs(a.p[0] + 1, a.len[0] - 2, eqs)) return;
    if (a.p[0][a.len[0] - 1] != ']') {
      fail("Liste d'équations : [eq1, eq2]");
      return;
    }
    if (a.n > 1) {
      if (a.p[1][0] != '[' || a.p[1][a.len[1] - 1] != ']') {
        fail("Inconnues : liste entre crochets, ex. [x,y]");
        return;
      }
      if (!p5::splitArgs(a.p[1] + 1, a.len[1] - 2, vars)) return;
    }
    p5::toolSystem(eqs, a.n > 1 ? &vars : nullptr);
    return;
  }
  if (a.n > 1 && !(a.len[1] == 1 && a.p[1][0] >= 'a' && a.p[1][0] <= 'z')) {
    fail("solve : 2e argument = l'inconnue (ex. solve(x^2=4,x))");
    return;
  }
  solveOne(s);
}

H(cCsolve) {
  p3::toolComplex(A0(a));
  if (failed()) return;
  const char* z1 = findResult("z₁ = ");
  const char* z2 = findResult("z₂ = ");
  if (z1 && z2) {
    auto value = [](const char* text) {
      const char* last = text;
      for (const char* q = strstr(text, " = "); q; q = strstr(q + 3, " = ")) last = q + 3;
      return last;
    };
    char buf[2 * Report::kTextSize];
    Str b;
    b.init(buf, sizeof buf);
    b.s("{ ").s(value(z1)).s(" ; ").s(value(z2)).s(" }");
    answerFromSet(buf);
  } else if ((z1 = findResult("z = ")) != nullptr) {
    answerAfterEq(z1);
  }
}

H(cPartfrac) { p5::toolPartfrac(A0(a), false, "", ""); }

H(cQuadratic) {
  runQuadratic(A0(a));
  const char* r = findResult("f(x) = a(x - α)² + β = ");
  if (r) answerAfterEq(r);
}

// Lettre de variable facultative (x) en 2e position.
bool varArg(const Args& a, int i) { return argIs(a, i, "x"); }

H(cDiff) {
  if (a.n > 1 && !varArg(a, 1)) {
    fail("diff : la variable est x (diff(f) ou diff(f,x))");
    return;
  }
  toolDerivative(A0(a));
  const char* r = findResult("f'(x) = ");
  if (r) {
    focus("f'(x) = ");
    answerAfterEq(r);
  }
}

H(cTabvar) {
  toolDerivative(A0(a));
  const char* r = findResult("f'(x) = ");
  if (r) answerAfterEq(r);
}

H(cTangent) {
  runFields3(Tool::Tangent, A0(a), p5::argStr(a, 1), "");
  const char* r = findResult("y = ");
  if (r) answerAfterEq(r);
}

// « inf », « +inf », « ∞ » → texte accepté par l'outil Limites.
const char* pointArg(const char* s) {
  static char buf[kInputCapacity + 8];
  Str o;
  o.init(buf, sizeof buf);
  for (const char* p = s; *p; p++) {
    if (strncmp(p, "inf", 3) == 0) {
      o.c(kInfinity);
      p += 2;
    } else {
      o.c(*p);
    }
  }
  return buf;
}

H(cLimit) {
  const char* pt;
  if (a.n == 3) {
    if (!varArg(a, 1)) {
      fail("limit : la variable est x (limit(f,x,a))");
      return;
    }
    pt = p5::argStr(a, 2);
  } else {
    pt = p5::argStr(a, 1);
  }
  // « x=a » accepté
  if (pt[0] == 'x' && pt[1] == '=') pt += 2;
  runFields3(Tool::Limits, A0(a), pointArg(pt), "");
  if (failed()) return;
  if (resultCount() == 1) {
    const char* r = findResult("lim");
    if (r) answerAfterEq(r);
  }
}

H(cIntegrate) {
  const char* f = A0(a);
  const char *lo = "", *hi = "";
  int k = 1;
  if (a.n == 2 || a.n == 4) {
    if (!varArg(a, 1)) {
      fail("int : la variable est x (int(f,x,a,b))");
      return;
    }
    k = 2;
  }
  if (a.n - k == 2) {
    lo = p5::argStr(a, k);
    hi = p5::argStr(a, k + 1);
  } else if (a.n - k != 0) {
    fail("int(f), int(f,x) ou int(f,x,a,b)");
    return;
  }
  runFields3(Tool::Primitive, f, lo, hi);
  if (failed() && g_error && strncmp(g_error, "Primitive non reconnue", 22) == 0) {
    // Fraction rationnelle : décomposition en éléments simples.
    SExpr e;
    restart();
    p5::RFrac fr;
    bool rat = false;
    if (sParse(f, e, 0)) {
      Attempt at;
      at.begin();
      rat = p5::symToFrac(e.root, fr) && fr.d.deg > 0;
      at.end();
    }
    restart();
    if (rat) {
      p5::toolPartfrac(f, true, lo, hi);
      return;
    }
    runFields3(Tool::Primitive, f, lo, hi);
    return;
  }
  if (failed()) return;
  const char* r = lo[0] ? findResult("∫ de ") : findResult("F(x) = ");
  if (r) answerAfterEq(r);
}

H(cDesolve) {
  const char* eq = A0(a);
  const char *x0 = "", *y0 = "";
  if (a.n == 2) {
    // y(x0)=y0
    static char bx[kInputCapacity + 8], by[kInputCapacity + 8];
    const char* c = p5::argStr(a, 1);
    if (c[0] != 'y' || c[1] != '(') {
      fail("Condition initiale : y(x0)=y0, ex. y(0)=1");
      return;
    }
    const char* close = strchr(c, ')');
    const char* eqs = close ? strchr(close, '=') : nullptr;
    if (!close || !eqs) {
      fail("Condition initiale : y(x0)=y0, ex. y(0)=1");
      return;
    }
    int n = (int)(close - c - 2);
    memcpy(bx, c + 2, (size_t)n);
    bx[n] = 0;
    Str s;
    s.init(by, sizeof by);
    s.s(eqs + 1);
    x0 = bx;
    y0 = by;
    if (!x0[0] || !y0[0]) {
      fail("Condition initiale : y(x0)=y0, ex. y(0)=1");
      return;
    }
  } else if (a.n == 3) {
    x0 = p5::argStr(a, 1);
    y0 = p5::argStr(a, 2);
  }
  runFields3(Tool::Differential, eq, x0, y0);
  const char* r = findResult("y = ", x0[0] ? 1 : 0);
  if (!r) r = findResult("y = ");
  if (r) answerAfterEq(r);
}

H(cTaylor) {
  // taylor(f) ; taylor(f,n) ; taylor(f,x,n) ; taylor(f,x,a,n) ; taylor(f,x=a,n)
  const char *var = "x", *at = "0", *ord = "5";
  if (a.n == 2) {
    ord = p5::argStr(a, 1);
  } else if (a.n == 3) {
    const char* v = p5::argStr(a, 1);
    if (v[0] && v[1] == '=') {
      static char b[kInputCapacity + 8];
      Str s;
      s.init(b, sizeof b);
      s.s(v + 2);
      at = b;
      var = "x";
      if (v[0] != 'x') var = "?";
    } else {
      var = v;
    }
    ord = p5::argStr(a, 2);
  } else if (a.n == 4) {
    var = p5::argStr(a, 1);
    at = p5::argStr(a, 2);
    ord = p5::argStr(a, 3);
  }
  p5::toolTaylor(A0(a), var, at, ord);
}

H(cSuite) { p5::toolSuite(a, 0); }
H(cSeuil) { p5::toolSuite(a, 1); }
H(cSomme) { p5::toolSuite(a, 2); }
H(cSeq) { p5::toolSeq(a); }

// Arithmétique : texte pour l'outil.
void arith(const char* text) { p3::toolArithmetic(text); }

bool intArgs(const Args& a, int64_t* v, int n, const char* const* names) {
  for (int i = 0; i < n; i++)
    if (!p5::argInt(a, i, v[i], names[i])) return false;
  return true;
}

void putInts(Str& s, const int64_t* v, int n, const char* sep, const char* mid = nullptr) {
  for (int i = 0; i < n; i++) {
    if (i) s.s(i == n - 1 && mid ? mid : sep);
    s.i(v[i]);
  }
}

H(cGcd) {
  static const char* const nm[] = {"a", "b"};
  int64_t v[2];
  if (!intArgs(a, v, 2, nm)) return;
  char t[64];
  Str s;
  s.init(t, sizeof t);
  putInts(s, v, 2, ",");
  arith(t);
  if (failed()) return;
  focus("PGCD(");
  answerStr().init(s_answer, sizeof s_answer);
  answerStr().i(gcd64(v[0], v[1]));
}

H(cLcm) {
  static const char* const nm[] = {"a", "b"};
  int64_t v[2];
  if (!intArgs(a, v, 2, nm)) return;
  char t[64];
  Str s;
  s.init(t, sizeof t);
  putInts(s, v, 2, ",");
  arith(t);
  if (failed()) return;
  focus("PPCM(");
  const char* r = findResult("PPCM(");
  if (r) answerAfterEq(r);
}

H(cBezout) {
  static const char* const nm[] = {"a", "b"};
  int64_t v[2];
  if (!intArgs(a, v, 2, nm)) return;
  char t[64];
  Str s;
  s.init(t, sizeof t);
  putInts(s, v, 2, ",");
  arith(t);
  if (failed()) return;
  focus("u = ");
  const char* r = findResult("u = ");
  if (!r) return;
  // « 252u + 198v = 18 avec u = 4, v = -5 »
  const char* pu = strstr(r, "u = ");
  const char* pv = pu ? strstr(pu, "v = ") : nullptr;
  if (!pu || !pv) return;
  Str& an = answerStr();
  an.init(s_answer, sizeof s_answer);
  an.c('[');
  for (const char* q = pu + 4; *q && *q != ','; q++) an.c(*q);
  an.c(',');
  an.s(pv + 4);
  an.c(',').i(gcd64(v[0], v[1])).c(']');
}

H(cIfactor) {
  static const char* const nm[] = {"n"};
  int64_t v;
  if (!intArgs(a, &v, 1, nm)) return;
  char t[32];
  Str s;
  s.init(t, sizeof t);
  s.i(v);
  arith(t);
  if (failed()) return;
  const char* r = findResult(" = ");
  if (r) {
    focus(" = ");
    answerAfterEq(r);
  } else {
    answerStr().init(s_answer, sizeof s_answer);
    answerStr().i(v);
  }
}

H(cDivisors) {
  static const char* const nm[] = {"n"};
  int64_t v;
  if (!intArgs(a, &v, 1, nm)) return;
  char t[32];
  Str s;
  s.init(t, sizeof t);
  s.i(v);
  arith(t);
  if (failed()) return;
  focus("diviseur");
  // Réponse : liste des diviseurs (si elle tient).
  Report* r = report();
  for (int i = 0; i < r->count; i++) {
    const char* x = r->items[i].text;
    if (r->items[i].kind == Kind::Step && x[0] == '1' && (x[1] == ',' || x[1] == 0)) {
      Str& an = answerStr();
      an.init(s_answer, sizeof s_answer);
      an.c('[');
      for (const char* q = x; *q; q++)
        if (*q != ' ') an.c(*q);
      an.c(']');
      break;
    }
  }
}

H(cIsprime) {
  static const char* const nm[] = {"n"};
  int64_t v;
  if (!intArgs(a, &v, 1, nm)) return;
  char t[32];
  Str s;
  s.init(t, sizeof t);
  s.i(v);
  arith(t);
  if (failed()) return;
  bool prime = findResult("est un nombre premier") != nullptr;
  if (prime) focus("premier");
  if (!prime) {
    Line l;
    l.i(v).s(" n'est pas premier");
    emit(Kind::Result, l);
    focus("n'est pas premier");
  }
  setAnswer(prime ? "1" : "0");
}

H(cPowmod) {
  static const char* const nm[] = {"a", "n", "m"};
  int64_t v[3];
  if (!intArgs(a, v, 3, nm)) return;
  char t[80];
  Str s;
  s.init(t, sizeof t);
  s.i(v[0]).c('^').c('(').i(v[1]).s(") mod ").i(v[2]);
  arith(t);
  if (failed()) return;
  const char* r = findResult("[");
  if (!r) return;
  const char* p = strstr(r, "≡ ");
  if (!p) return;
  Str& an = answerStr();
  an.init(s_answer, sizeof s_answer);
  for (p += strlen("≡ "); *p && *p != ' '; p++) an.c(*p);
}

H(cIrem) {
  static const char* const nm[] = {"a", "b"};
  int64_t v[2];
  if (!intArgs(a, v, 2, nm)) return;
  char t[64];
  Str s;
  s.init(t, sizeof t);
  s.i(v[0]).s(" mod ").i(v[1]);
  arith(t);
  if (failed()) return;
  int64_t r = v[0] % v[1];
  if (r < 0) r += v[1] < 0 ? -v[1] : v[1];
  answerStr().init(s_answer, sizeof s_answer);
  answerStr().i(r);
}

H(cIquo) {
  static const char* const nm[] = {"a", "b"};
  int64_t v[2];
  if (!intArgs(a, v, 2, nm)) return;
  if (v[1] < 2) {
    fail("Diviseur : entier ≥ 2 attendu");
    return;
  }
  char t[64];
  Str s;
  s.init(t, sizeof t);
  s.i(v[0]).s(" mod ").i(v[1]);
  arith(t);
  if (failed()) return;
  int64_t r = v[0] % v[1];
  if (r < 0) r += v[1];
  int64_t q = (v[0] - r) / v[1];
  Line l;
  l.s("Quotient : q = ").i(q).s(" ; reste : r = ").i(r);
  emit(Kind::Result, l);
  focus("Quotient");
  answerStr().init(s_answer, sizeof s_answer);
  answerStr().i(q);
}

H(cArith) {
  arith(A0(a));
  const char* r = findResult(nullptr);
  if (r && resultCount() == 1) answerAfterEq(r);
}

H(cInv) {
  const char* s = A0(a);
  if (a.n == 2) {
    static const char* const nm[] = {"a", "m"};
    int64_t v[2];
    if (!intArgs(a, v, 2, nm)) return;
    char t[64];
    Str q;
    q.init(t, sizeof t);
    q.i(v[0]).s("^-1 mod ").i(v[1]);
    arith(t);
    const char* r = findResult("est ");
    if (r && strstr(r, "L'inverse")) {
      const char* p = strstr(r, "est ");
      answerFrom(p + 4);
    }
    return;
  }
  if (isList(s)) {
    p5::RMat m;
    if (!p5::parseMat(s, m, "A")) return;
    runFields3(Tool::Matrix, s, "", "A^-1");
    if (failed() || m.r != m.c) return;
    // Inverse (Gauss-Jordan) pour la réponse.
    int n = m.r;
    Rat w[p5::kM][2 * p5::kM];
    for (int i = 0; i < n; i++)
      for (int j = 0; j < 2 * n; j++) w[i][j] = j < n ? m.a[i][j] : R(j - n == i);
    for (int c = 0; c < n && !failed(); c++) {
      int p = c;
      while (p < n && w[p][c].n == 0) p++;
      if (p == n) return;
      for (int j = 0; j < 2 * n; j++) {
        Rat t = w[c][j];
        w[c][j] = w[p][j];
        w[p][j] = t;
      }
      Rat piv = w[c][c];
      for (int j = 0; j < 2 * n; j++) w[c][j] = rdiv(w[c][j], piv);
      for (int i = 0; i < n; i++) {
        if (i == c || w[i][c].n == 0) continue;
        Rat f = w[i][c];
        for (int j = 0; j < 2 * n; j++) w[i][j] = rsub(w[i][j], rmul(f, w[c][j]));
      }
    }
    if (failed()) {
      g_error = nullptr;
      return;
    }
    p5::RMat r;
    r.r = r.c = n;
    for (int i = 0; i < n; i++)
      for (int j = 0; j < n; j++) r.a[i][j] = w[i][j + n];
    Str& an = answerStr();
    an.init(s_answer, sizeof s_answer);
    p5::putMatIn(an, r);
    return;
  }
  // Inverse d'un nombre / d'un complexe.
  Scan sc;
  scan(s, sc);
  char t[kInputCapacity + 16];
  Str q;
  q.init(t, sizeof t);
  q.s("1/(").s(s).c(')');
  plainExpr(t);
}

H(cDet) {
  const char* s = A0(a);
  p5::RMat m;
  if (!p5::parseMat(s, m, "A")) return;
  if (m.r != m.c) {
    fail("Déterminant : matrice carrée attendue");
    return;
  }
  runFields3(Tool::Matrix, s, "", "det");
  const char* r = findResult("det(A) = ");
  if (r) {
    focus("det(A) = ");
    answerAfterEq(r);
  }
}

H(cTranspose) { p5::toolTranspose(A0(a)); }
H(cRank) { p5::toolRank(A0(a)); }
H(cEigen) { p5::toolEigen(A0(a)); }

H(cLinsolve) {
  const char* A = A0(a);
  const char* B = p5::argStr(a, 1);
  if (isList(A) && strchr(A, '=')) {
    // linsolve([équations],[inconnues]) comme solve.
    cSolve(a);
    return;
  }
  p5::RMat ma, mb;
  if (!p5::parseMat(A, ma, "A") || !p5::parseMat(B, mb, "B")) return;
  runFields3(Tool::Matrix, A, B, "X");
  const char* r = findResult("x = ");
  if (!r) return;
  // « x = 2, y = 3, z = -1 » → [2,3,-1]
  char buf[Report::kTextSize];
  int n = 0;
  buf[n++] = '[';
  for (const char* p = r; *p && n < (int)sizeof buf - 2;) {
    const char* e = strstr(p, " = ");
    if (!e) break;
    p = e + 3;
    while (*p && *p != ',' && n < (int)sizeof buf - 2) buf[n++] = *p++;
    if (*p == ',') {
      buf[n++] = ',';
      buf[n++] = ' ';
      p++;
    }
  }
  buf[n++] = ']';
  buf[n] = 0;
  answerFrom(buf);
}

// Complexes.
void complexPart(const Args& a, const char* label, int which) {
  const char* s = A0(a);
  if (which == 4) {
    char t[kInputCapacity + 16];
    Str q;
    q.init(t, sizeof t);
    q.s("conj(").s(s).c(')');
    p3::toolComplex(t);
    if (failed()) return;
    const char* r = findResult("z = ");
    if (r) {
      focus("z = ");
      answerAfterEq(r);
    }
    return;
  }
  p3::toolComplex(s);
  if (failed()) return;
  if (which == 2 || which == 3 || which == 5) {
    const char* key = which == 2 ? "|z| = " : (which == 3 ? "arg(z)" : "e^(");
    const char* r = findResult(key);
    if (!r) return;
    focus(key);
    if (which != 5) answerAfterEq(r);
    return;
  }
  // Re / Im depuis la forme algébrique « z = (1 + 3i)/5 ».
  const char* r = findResult("z = ");
  if (!r) return;
  char in[Report::kTextSize];
  Str is;
  is.init(in, sizeof in);
  if (!toInput(r + 4, is)) return;
  const char* body = in;
  char inner[Report::kTextSize];
  const char* den = nullptr;
  if (in[0] == '(') {
    const char* close = strrchr(in, ')');
    if (close && close[1] == '/') {
      int n = (int)(close - in - 1);
      memcpy(inner, in + 1, (size_t)n);
      inner[n] = 0;
      body = inner;
      den = close + 2;
    }
  }
  // Termes de premier niveau : ceux qui contiennent i forment Im.
  char part[Report::kTextSize];
  int np = 0, depth = 0;
  const char* start = body;
  for (const char* q = body;; q++) {
    if (*q == '(') depth++;
    if (*q == ')') depth--;
    if (*q == 0 || ((*q == '+' || *q == '-') && q != start && depth == 0)) {
      bool hasI = false;
      for (const char* k = start; k < q; k++)
        if (*k == 'i' && !(k > start && k[-1] == 'p')) hasI = true;
      if (hasI == (which == 1)) {
        for (const char* k = start; k < q && np < (int)sizeof part - 4; k++)
          if (!(*k == 'i' && !(k > start && k[-1] == 'p'))) part[np++] = *k;
        if (np > 0 && (part[np - 1] == '+' || part[np - 1] == '-')) part[np++] = '1';
      }
      if (*q == 0) break;
      start = q;
    }
  }
  if (np == 0) part[np++] = '0';
  part[np] = 0;
  char expr[2 * Report::kTextSize];
  Str e;
  e.init(expr, sizeof expr);
  if (den) e.c('(');
  e.s(part[0] == '+' ? part + 1 : part);
  if (den) e.s(")/").s(den);
  // Valeur exacte simplifiée (√, fractions).
  Line l;
  l.s(label).s(" = ");
  SExpr se;
  int sn = -1;
  Attempt at;
  at.begin();
  if (sParse(expr, se, kNoX)) sn = simp(se.root);
  if (at.end()) sn = -1;
  if (sn >= 0) {
    sPut(l, sn);
    Line d;
    sPut(d, sn);
    answerFrom(d.b);
  } else {
    l.s(expr);
    setAnswer(expr);
  }
  Report* rep = report();
  for (int i = 0; i < rep->count; i++)
    if (rep->items[i].kind == Kind::Result) rep->items[i].kind = Kind::Step;
  emit(Kind::Result, l);
}

H(cRe) { complexPart(a, "Re(z)", 0); }
H(cIm) { complexPart(a, "Im(z)", 1); }
H(cAbs) {
  const char* s = A0(a);
  Scan sc;
  scan(s, sc);
  if (!sc.i) {
    // valeur absolue d'un réel
    char t[kInputCapacity + 16];
    Str q;
    q.init(t, sizeof t);
    q.s(s);
    p3::toolComplex(t);
    const char* r = findResult("|z| = ");
    if (r) {
      focus("|z| = ");
      answerAfterEq(r);
    }
    return;
  }
  complexPart(a, "|z|", 2);
}
H(cArg) { complexPart(a, "arg(z)", 3); }
H(cConj) { complexPart(a, "conj(z)", 4); }
H(cPolar) { complexPart(a, "z", 5); }

// Géométrie.
// Point « [1,2] », « (1;2) », « 1;2 » → « 1;2 ».
const char* pointText(const Args& a, int i) {
  const char* s = p5::argStr(a, i);
  static char buf[3][kInputCapacity + 8];
  static int k = 0;
  char* b = buf[k];
  k = (k + 1) % 3;
  int n = 0;
  bool bracket = s[0] == '[';
  for (const char* p = s; *p && n < kInputCapacity; p++) {
    char c = *p;
    if (bracket && (c == '[' || c == ']')) continue;
    if (bracket && c == ',') c = ';';
    b[n++] = c;
  }
  b[n] = 0;
  return b;
}

H(cTrigo) {
  runTrigo(A0(a));
  const char* r = findResult("Dans ]-π ; π] : S = ");
  if (r) {
    answerFromSet(r);
    return;
  }
  r = findResult("Valeur");
  if (r) answerAfterEq(r);
}

H(cTriangle) {
  runFields3(Tool::Triangle, A0(a), p5::argStr(a, 1), p5::argStr(a, 2));
}

H(cDistance) {
  runFields3(Tool::Vectors, pointText(a, 0), pointText(a, 1), "");
  const char* r = findResult("AB = ");
  if (!r) r = findResult("AB ≈ ");
  if (r) {
    focus(r[3] == '=' ? "AB = " : "AB ≈");
    answerAfterEq(r);
  }
}

H(cMilieu) {
  runFields3(Tool::Vectors, pointText(a, 0), pointText(a, 1), "");
  const char* r = findResult("I((xA");
  if (!r) return;
  focus("I((xA");
  const char* p = strrchr(r, 'I');
  if (!p) return;
  char buf[Report::kTextSize];
  int n = 0;
  for (p++; *p && n < (int)sizeof buf - 2; p++) {
    if (*p == '(')
      buf[n++] = '[';
    else if (*p == ')')
      buf[n++] = ']';
    else if (*p == ';')
      buf[n++] = ',';
    else
      buf[n++] = *p;
  }
  buf[n] = 0;
  answerFrom(buf);
}

H(cDroite) {
  runFields3(Tool::Vectors, pointText(a, 0), pointText(a, 1), "");
  const char* r = findResult("Équation réduite : y = ");
  if (r) {
    answerAfterEq(r);
    return;
  }
  r = findResult("x = ");
  if (r) answerAfterEq(r);
}

H(cVecteur) { runFields3(Tool::Vectors, pointText(a, 0), pointText(a, 1), pointText(a, 2)); }

H(cCercle) {
  runFields3(Tool::Vectors, pointText(a, 0), "", p5::argStr(a, 1));
}

// Probabilités.
H(cBinomial) { p5::toolBinomial(a, false); }
H(cBinompdf) { p5::toolBinomial(a, true); }
H(cBinomcdf) { p5::toolBinomCdf(a); }
H(cComb) { p5::toolComb(a, 0); }
H(cPerm) { p5::toolComb(a, 1); }
H(cFact) { p5::toolComb(a, 2); }
H(cLoi) { p5::toolLaw(a); }
H(cArbre) { p5::toolTree(a); }

// -------------------------------------------------- commandes complémentaires

void emitRatAnswer(const char* label, Rat value) {
  Line line;
  line.s(label).s(" = ");
  putRat(line, value);
  if (value.d != 1 && !isDecimalExact(value, 6)) {
    line.s(" ≈ ");
    putDecimal(line, value, 6, 4);
  }
  emit(Kind::Result, line);
  Str& answer = answerStr();
  answer.init(answer.b, answer.cap);
  p5::putRatIn(answer, value);
}

void emitIntAnswer(const char* label, int64_t value) {
  Line line;
  line.s(label).s(" = ").i(value);
  emit(Kind::Result, line);
  Str& answer = answerStr();
  answer.init(answer.b, answer.cap);
  answer.i(value);
}

H(cMarkov) {
  p5::RMat input;
  if (!p5::parseMat(A0(a), input, "A")) return;
  p3::Mat matrix;
  matrix.r = input.r;
  matrix.c = input.c;
  for (int i = 0; i < p3::kMatMax; i++) {
    for (int j = 0; j < p3::kMatMax; j++) matrix.a[i][j] = input.a[i][j];
  }
  Rat pi[p3::kMatMax];
  if (!p3::markovValues(matrix, pi)) return;
  Str& answer = answerStr();
  answer.init(answer.b, answer.cap);
  answer.c('[');
  for (int i = 0; i < matrix.r; i++) {
    if (i) answer.c(',');
    p5::putRatIn(answer, pi[i]);
  }
  answer.c(']');
}

H(cTrace) {
  p5::RMat matrix;
  if (!p5::parseMat(A0(a), matrix, "A")) return;
  if (matrix.r != matrix.c) {
    fail("trace : matrice carrée attendue");
    return;
  }
  Rat trace = R(0);
  for (int i = 0; i < matrix.r; i++) trace = radd(trace, matrix.a[i][i]);
  if (failed()) return;
  emit(Kind::Note, "Somme des coefficients de la diagonale");
  emitRatAnswer("tr(A)", trace);
}

bool readVariable(const Args& a, int index, char& variable) {
  const char* text = p5::argStr(a, index);
  char c = text[0];
  bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
  if (!letter || text[1]) {
    fail("variable : une seule lettre attendue");
    return false;
  }
  variable = c;
  return true;
}

// Polynôme univarié dont la lettre est le deuxième argument. La marque de
// pool est rendue à l'appelant, qui doit la libérer avec prelease().
Poly* parseUniPoly(const Args& a, int& mark) {
  mark = pmark();
  char variable;
  if (!readVariable(a, 1, variable)) {
    prelease(mark);
    return nullptr;
  }
  Expr expression;
  if (!parse(A0(a), expression, false)) {
    prelease(mark);
    return nullptr;
  }
  if (g_varCount > 1 || (g_varCount == 1 && g_vars[0] != variable)) {
    fail("polynôme à une seule variable attendu, correspondant au 2e argument");
    prelease(mark);
    return nullptr;
  }
  Poly* poly = palloc();
  if (!toPoly(expression.root, *poly)) {
    prelease(mark);
    return nullptr;
  }
  return poly;
}

H(cDegree) {
  int mark;
  Poly* poly = parseUniPoly(a, mark);
  if (!poly) return;
  int degree = pdegIn(*poly, 0);
  bool zero = poly->n == 0;
  prelease(mark);
  if (zero) {
    emit(Kind::Result, "deg(0) = -∞");
    setAnswer("");
  } else {
    emitIntAnswer("deg(P)", degree);
  }
}

H(cCoeff) {
  int64_t n;
  if (!p5::argInt(a, 2, n, "n")) return;
  if (n < 0 || n > kMaxDegree) {
    fail("n : entier entre 0 et 60");
    return;
  }
  int mark;
  Poly* poly = parseUniPoly(a, mark);
  if (!poly) return;
  Rat coefficient = pcoef(*poly, expOf(0, (int)n));
  prelease(mark);
  char label[48];
  Str text;
  text.init(label, sizeof label);
  text.s("coeff(P, x^").i(n).c(')');
  emitRatAnswer(text.b, coefficient);
}

void makeRootEquation(const Args& a, char variable, bool complex, char* out) {
  const char* text = A0(a);
  int n = 0;
  while (text[n] && n < kInputCapacity) {
    char c = text[n];
    out[n] = complex && c == variable ? 'z' : c;
    n++;
  }
  out[n++] = '=';
  out[n++] = '0';
  out[n] = 0;
}

void runRoots(const Args& a, bool complex) {
  int mark;
  Poly* poly = parseUniPoly(a, mark);
  if (!poly) return;
  char variable = g_varCount > 0 ? g_vars[0] : 0;
  int degree = pdegIn(*poly, 0);
  bool zero = poly->n == 0;
  prelease(mark);
  emit(Kind::Title, complex ? "Racines complexes" : "Racines réelles");
  if (zero) {
    emit(Kind::Result, complex ? "Tout complexe est solution" : "Tout réel est solution");
    setAnswer("");
    return;
  }
  if (degree <= 0) {
    emit(Kind::Result, "Aucune solution");
    setAnswer("");
    return;
  }
  if (complex && degree > 2) {
    fail("croots : second degré au plus avec le solveur complexe actuel");
    return;
  }
  char equation[kInputCapacity + 3];
  makeRootEquation(a, variable, complex, equation);
  Args one = {};
  one.n = 1;
  one.p[0] = equation;
  one.len[0] = (int)strlen(equation);
  if (complex)
    cCsolve(one);
  else
    cSolve(one);
}

H(cRoots) { runRoots(a, false); }
H(cCroots) { runRoots(a, true); }

int readStatsList(const Args& a, Rat* values) {
  const char* text = A0(a);
  int len = (int)strlen(text);
  if (len < 2 || text[0] != '[' || text[len - 1] != ']') {
    fail("liste attendue : [x1,x2]");
    return 0;
  }
  Args list;
  if (!p5::splitArgs(text + 1, len - 2, list)) return 0;
  if (list.n < 1) {
    fail("liste vide");
    return 0;
  }
  for (int i = 0; i < list.n; i++) {
    if (!p5::argRat(list, i, values[i], "valeur")) return 0;
  }
  return list.n;
}

Rat statsMean(const Rat* values, int n) {
  Rat sum = R(0);
  for (int i = 0; i < n; i++) sum = radd(sum, values[i]);
  return rdiv(sum, R(n));
}

Rat statsVariance(const Rat* values, int n, Rat mean) {
  Rat sum = R(0);
  for (int i = 0; i < n; i++) {
    Rat d = rsub(values[i], mean);
    sum = radd(sum, rmul(d, d));
  }
  return rdiv(sum, R(n));
}

void emitMeanStep(Rat mean) {
  Line line;
  line.s("moyenne = ");
  putRat(line, mean);
  emit(Kind::Step, line);
}

void runStats(const Args& a, int mode) {
  Rat values[Args::kMax];
  int n = readStatsList(a, values);
  if (n == 0) return;
  emit(Kind::Title, "Statistiques");
  if (mode == 1) {
    for (int i = 1; i < n; i++) {
      Rat value = values[i];
      int j = i;
      while (j > 0 && rcmp(values[j - 1], value) > 0) {
        values[j] = values[j - 1];
        j--;
      }
      values[j] = value;
    }
    Line sorted;
    sorted.s("Valeurs triées : ");
    for (int i = 0; i < n; i++) {
      if (i) sorted.s(" ; ");
      putRat(sorted, values[i]);
    }
    emit(Kind::Step, sorted);
    Rat median = values[n / 2];
    if (n % 2 == 0) median = rdiv(radd(values[n / 2 - 1], values[n / 2]), R(2));
    if (failed()) return;
    emitRatAnswer("médiane", median);
    return;
  }
  Rat mean = statsMean(values, n);
  if (failed()) return;
  if (mode == 0) {
    emitRatAnswer("moyenne", mean);
    return;
  }
  Rat variance = statsVariance(values, n, mean);
  if (failed()) return;
  emitMeanStep(mean);
  emit(Kind::Note, "V = somme((xi - moyenne)²) / n");
  if (mode == 2) {
    emitRatAnswer("V", variance);
    return;
  }
  p4::Ex deviation = p4::exSqrt(p4::exRat(variance));
  Line result;
  result.s("σ = √V");
  p4::putEq(result, deviation, 6);
  emit(Kind::Result, result);
  Line answer;
  p4::putEx(answer, deviation);
  answerFrom(answer.b);
}

H(cMean) { runStats(a, 0); }
H(cMedian) { runStats(a, 1); }
H(cVariance) { runStats(a, 2); }
H(cStddev) { runStats(a, 3); }

// ---------------------------------------------------------------- tables

using Handler = void (*)(const Args&);

struct Cmd {
  const char* name;
  Handler h;
  uint8_t minArgs, maxArgs;
  int8_t info;  // index du catalogue (aide pour les erreurs)
};

enum : uint8_t { kAlg, kAna, kSuit, kArith, kCplx, kMat, kGeo, kProba, kConst };

const char* const kCategories[] = {"Algèbre",   "Analyse",  "Suites",     "Arithmétique",
                                   "Complexes", "Matrices", "Géométrie",  "Probabilités",
                                   "Constantes"};

const CommandInfo kInfo[] = {
    // Algèbre
    {"expand", "expand(", "expand(expr)", "Développe et réduit (alias : developper)", "expand((x+1)^3)", kAlg},
    {"factor", "factor(", "factor(expr)", "Factorise une expression ; sur un entier, décomposition en facteurs premiers (alias : factoriser)",
     "factor(x^2-4)", kAlg},
    {"simplify", "simplify(", "simplify(expr)", "Forme réduite d'une expression", "simplify((x^2-1)/(x-1))",
     kAlg},
    {"solve", "solve(", "solve(équation) ou solve([éq1,éq2],[x,y])",
     "Résout équations, inéquations (quotients compris) et systèmes linéaires", "solve(x^2-5x+6=0)", kAlg},
    {"partfrac", "partfrac(", "partfrac(fraction)", "Décomposition en éléments simples", "partfrac(1/(x^2-1))",
     kAlg},
    {"quadratic", "quadratic(", "quadratic(ax^2+bx+c)",
     "Étude complète du trinôme : Δ, racines, formes, signe et variations (alias : etude2). Saisir ax²+bx+c ou f(x), avec a non nul. Racines exactes quand possible", "quadratic(2x^2-4x-6)", kAlg},
    {"csolve", "csolve(", "csolve(équation)", "Résout dans ℂ (z^2+2z+5=0, z^3=1)", "csolve(z^2+2z+5=0)", kAlg},
    {"degree", "degree(", "degree(P,x)", "Degré d'un polynôme univarié ; deg(0) = -∞ (alias : degre)", "degree(x^3-2x+1,x)", kAlg},
    {"coeff", "coeff(", "coeff(P,x,n)", "Coefficient de x^n dans un polynôme univarié (alias : coefficient)", "coeff(x^3-2x^2+x-5,x,2)", kAlg},
    {"roots", "roots(", "roots(P,x)", "Racines réelles d'un polynôme univarié (alias : racines). Degré 1 ou 2, ou factorisation en facteurs de degré ≤ 2", "roots(x^2-5x+6,x)", kAlg},
    {"croots", "croots(", "croots(P,z)", "Racines complexes d'un polynôme univarié (alias : cracines). Coefficients rationnels réels, degré 1 ou 2", "croots(z^2+1,z)", kCplx},
    // Analyse
    {"diff", "diff(", "diff(f)", "Calcule f'(x) avec les étapes ; alias : derivee, deriver. Les étapes incluent signe et variations", "diff(x*e^x)", kAna},
    {"tabvar", "tabvar(", "tabvar(f)", "Même calcul que diff, présenté pour étudier le signe de f' et les variations", "tabvar(x^3-3x)", kAna},
    {"tangent", "tangent(", "tangent(f,a)", "Équation de la tangente au point d'abscisse a (alias : tangente)", "tangent(x^2,1)", kAna},
    {"limit", "limit(", "limit(f,x,a) ou limit(f,a)", "Limite en a, +inf ou -inf (alias : limite)",
     "limit((x^2-1)/(x-1),x,1)", kAna},
    {"integrate", "integrate(", "integrate(f) ou int(f,x,a,b)",
     "Primitive ou intégrale bornée, avec étapes ; alias : int, integrale, primitive", "int(x*e^x,x,0,1)", kAna},
    {"desolve", "desolve(", "desolve(y'=ay+b, y(x0)=y0)", "Équation différentielle y' = ay + b (alias : equadiff)",
     "desolve(y'=2y+1,y(0)=1)", kAna},
    {"taylor", "taylor(", "taylor(f,x,a,n)", "Développement limité à l'ordre n (alias : series, dl)",
     "taylor(e^x,x,0,3)", kAna},
    // Suites
    {"suite", "suite(", "suite(u(n+1)=…,u(0)=c) ou suite(u(n)=f(n))",
     "Nature, forme explicite, termes, sens de variation, limite", "suite(u(n+1)=0.5u(n)+3,u(0)=1)", kSuit},
    {"seuil", "seuil(", "seuil(u(n+1)=…, u(0)=c, A)",
     "Plus petit n tel que u(n) > A (ou < A : seuil(…,<A)) ; u(n)=f(n) accepté",
     "seuil(u(n+1)=1.1u(n),u(0)=100,200)", kSuit},
    {"somme", "somme(", "somme(u(n+1)=…, u(0)=c, N)",
     "Somme des termes jusqu'à u(N) (formules) ; u(n)=f(n) accepté", "somme(u(n+1)=u(n)+3,u(0)=1,10)", kSuit},
    {"seq", "seq(", "seq(f(n),n,a,b)", "Liste des termes de a à b", "seq(n^2,n,0,5)", kSuit},
    // Arithmétique
    {"gcd", "gcd(", "gcd(a,b)", "PGCD par l'algorithme d'Euclide (alias : pgcd)", "gcd(252,198)", kArith},
    {"lcm", "lcm(", "lcm(a,b)", "PPCM (alias : ppcm)", "lcm(12,18)", kArith},
    {"iegcd", "iegcd(", "iegcd(a,b)", "Coefficients de Bézout [u,v,d] (alias : bezout)", "iegcd(17,5)", kArith},
    {"ifactor", "ifactor(", "ifactor(n)", "Décomposition d'un entier en facteurs premiers (alias : decomp)", "ifactor(360)", kArith},
    {"divisors", "divisors(", "divisors(n)", "Diviseurs positifs (alias : diviseurs)", "divisors(60)", kArith},
    {"isprime", "isprime(", "isprime(n)", "Nombre premier ? 1 = oui (alias : premier)", "isprime(97)", kArith},
    {"powmod", "powmod(", "powmod(a,n,m)", "a^n modulo m", "powmod(2,100,7)", kArith},
    {"inv", "inv(", "inv(a,m) ou inv(A)", "Inverse modulaire si 2 arguments ; inverse d'une matrice si 1 argument", "inv(3,7)", kArith},
    {"irem", "irem(", "irem(a,b)", "Reste de la division euclidienne (alias : mod)", "irem(100,7)", kArith},
    {"iquo", "iquo(", "iquo(a,b)", "Quotient de la division euclidienne", "iquo(100,7)", kArith},
    {"arith", "arith(", "arith(texte)", "Congruences, Bézout, ax+by=c", "arith(3x=4[7])", kArith},
    // Complexes
    {"re", "re(", "re(z)", "Partie réelle", "re((1+i)/(2-i))", kCplx},
    {"im", "im(", "im(z)", "Partie imaginaire", "im((1+i)/(2-i))", kCplx},
    {"abs", "abs(", "abs(x)", "Valeur absolue d'un réel ou module d'un complexe (alias : module)", "abs(-3)",
     kCplx},
    {"arg", "arg(", "arg(z)", "Argument d'un complexe (modulo 2π)", "arg(1+i)", kCplx},
    {"conj", "conj(", "conj(z)", "Conjugué d'un complexe", "conj(2+3i)", kCplx},
    {"polar", "polar(", "polar(z)", "Forme exponentielle r·e^(iθ) (alias : expo)", "polar(1+i)", kCplx},
    // Matrices
    {"det", "det(", "det(A)", "Déterminant", "det([1,2;3,4])", kMat},
    {"transpose", "transpose(", "transpose(A)", "Transposée", "transpose([1,2;3,4])", kMat},
    {"rank", "rank(", "rank(A)", "Rang par la méthode du pivot (alias : rang)", "rank([1,2;2,4])", kMat},
    {"linsolve", "linsolve(", "linsolve(A,B)", "Résout AX = B (pivot de Gauss)", "linsolve([1,1;1,-1],[3;1])",
     kMat},
    {"eigenvals", "eigenvals(", "eigenvals(A)", "Valeurs propres d'une matrice 2×2 (alias : valp)",
     "eigenvals([2,1;1,2])", kMat},
    {"trace", "trace(", "trace(A)", "Trace : somme des coefficients diagonaux d'une matrice carrée", "trace([1,2;3,4])", kMat},
    {"markov", "markov(", "markov(A)", "État stable unique d'une chaîne de Markov, matrice stochastique 2 à 4. Lignes de somme 1, coefficients ≥ 0 ; réponse [π1,...] si unique", "markov([0.8,0.2;0.3,0.7])", kMat},
    // Géométrie
    {"trigo", "trigo(", "trigo(angle) ou trigo(cos(x)=1/2)",
     "Valeurs exactes, degrés/radians, équations trigonométriques", "trigo(5pi/6)", kGeo},
    {"triangle", "triangle(", "triangle(côtés,angles,thalès)",
     "BC;AC;AB ; A;B;C (? = inconnu) ; Pythagore, Al-Kashi, sinus, aire, périmètre, Thalès. Champs séparés par ;, Thalès facultatif. Angles en degrés, ? pour une valeur inconnue",
     "triangle(3;4;?,;;90)", kGeo},
    {"distance", "distance(", "distance(A,B)", "Distance AB (points [x,y] ou x;y)", "distance([1,2],[4,6])",
     kGeo},
    {"milieu", "milieu(", "milieu(A,B)", "Milieu de [AB] (points [x,y] ou x;y)", "milieu([1,2],[4,6])", kGeo},
    {"droite", "droite(", "droite(A,B)",
     "Équation de (AB) (points [x,y] ou x;y) ; 2 droites = intersection", "droite([0,1],[2,5])", kGeo},
    {"vecteur", "vecteur(", "vecteur(A,B,C)",
     "Vecteur AB, angle, colinéarité, produit scalaire (points [x,y] ou x;y)",
     "vecteur([0,0],[4,0],[0,3])", kGeo},
    {"cercle", "cercle(", "cercle(centre,rayon)", "Équation d'un cercle (centre [x,y] ou x;y, rayon)",
     "cercle([1,-2],3)", kGeo},
    // Probabilités
    {"binomial", "binomial(", "binomial(n,k,p) ou binomial(n,p)", "P(X = k) avec (n,k,p) ou (n,p,k) ; E, V, σ avec (n,p) ; alias : binompdf. n de 0 à 1000, k de 0 à n, p entre 0 et 1",
     "binomial(10,3,1/2)", kProba},
    {"binompdf", "binompdf(", "binompdf(n,k,p)", "Alias de binomial : P(X = k) pour une loi binomiale", "binompdf(10,3,1/2)", kProba},
    {"binomcdf", "binomcdf(", "binomcdf(n,p,a,b) ou binomcdf(n,p,b)",
     "P(a ≤ X ≤ b) (ou P(X ≤ b) avec 3 arguments)", "binomcdf(10,1/2,0,3)", kProba},
    {"comb", "comb(", "comb(n,k)", "Nombre de combinaisons (alias : nCr)", "comb(5,2)", kProba},
    {"perm", "perm(", "perm(n,k)", "Arrangements n!/(n-k)! (alias : nPr)", "perm(5,2)", kProba},
    {"factorial", "factorial(", "factorial(n)", "Factorielle n!, aussi écrite n! (alias : fact)", "factorial(6)", kProba},
    {"loi", "loi(", "loi([x1,x2,…],[p1,p2,…])", "Loi discrète : espérance, variance, écart type",
     "loi([0,1,2],[1/4,1/2,1/4])", kProba},
    {"arbre", "arbre(", "arbre(p(A),pA(B),pnonA(B))", "Probabilités totales et formule de Bayes",
     "arbre(0.3,0.9,0.2)", kProba},
    {"mean", "mean(", "mean([x1,...,x6])", "Moyenne arithmétique de 1 à 6 valeurs (alias : moyenne)", "mean([1,2,3,4])", kProba},
    {"median", "median(", "median([x1,...,x6])", "Médiane après tri ; moyenne des deux centrales si n pair (alias : mediane)", "median([1,2,3,4])", kProba},
    {"variance", "variance(", "variance([x1,...,x6])", "Variance de population : division par n", "variance([1,2,3,4])", kProba},
    {"stddev", "stddev(", "stddev([x1,...,x6])", "Écart-type : racine de la variance de population (alias : ecarttype). Liste de 1 à 6 valeurs rationnelles, division par n et non par n-1. Réponse exacte si possible, sinon approchée", "stddev([1,2,3,4])", kProba},
    // Constantes (OK insère la valeur ; catalogue de référence)
    {"c (lumière)", "299792458", "2,99792458×10⁸ m/s", "Vitesse de la lumière dans le vide", "299792458",
     kConst},
    {"G (gravitation)", "6.67430*10^-11", "6,67430×10⁻¹¹ N·m²/kg²", "Constante de gravitation universelle",
     "6.67430*10^-11", kConst},
    {"g (pesanteur)", "9.80665", "9,80665 m/s²", "Accélération de la pesanteur (Terre)", "9.80665", kConst},
    {"h (Planck)", "6.62607015*10^-34", "6,62607015×10⁻³⁴ J·s", "Constante de Planck", "6.62607015*10^-34",
     kConst},
    {"kB (Boltzmann)", "1.380649*10^-23", "1,380649×10⁻²³ J/K", "Constante de Boltzmann", "1.380649*10^-23",
     kConst},
    {"e (charge)", "1.602176634*10^-19", "1,602176634×10⁻¹⁹ C", "Charge élémentaire (électron, proton)",
     "1.602176634*10^-19", kConst},
    {"me (électron)", "9.1093837015*10^-31", "9,1093837015×10⁻³¹ kg", "Masse de l'électron au repos",
     "9.1093837015*10^-31", kConst},
    {"mp (proton)", "1.67262192369*10^-27", "1,67262192369×10⁻²⁷ kg", "Masse du proton",
     "1.67262192369*10^-27", kConst},
    {"mn (neutron)", "1.67492749804*10^-27", "1,67492749804×10⁻²⁷ kg", "Masse du neutron",
     "1.67492749804*10^-27", kConst},
    {"u (masse atomique)", "1.6605390666*10^-27", "1,6605390666×10⁻²⁷ kg",
     "Unité de masse atomique unifiée (1/12 du carbone 12)", "1.6605390666*10^-27", kConst},
    {"ε₀ (permittivité)", "8.8541878128*10^-12", "8,8541878128×10⁻¹² F/m",
     "Permittivité du vide (constante diélectrique)", "8.8541878128*10^-12", kConst},
    {"µ₀ (perméabilité)", "1.25663706212*10^-6", "1,25663706212×10⁻⁶ H/m",
     "Perméabilité magnétique du vide", "1.25663706212*10^-6", kConst},
    {"k (Coulomb)", "8.9875517923*10^9", "8,9875517923×10⁹ N·m²/C²", "Constante de Coulomb : 1/(4πε₀)",
     "8.9875517923*10^9", kConst},
    {"σ (Stefan-Boltzmann)", "5.670374419*10^-8", "5,670374419×10⁻⁸ W/(m²·K⁴)",
     "Constante de Stefan-Boltzmann (rayonnement)", "5.670374419*10^-8", kConst},
    {"NA (Avogadro)", "6.02214076*10^23", "6,02214076×10²³ mol⁻¹", "Nombre d'Avogadro (entités par mole)",
     "6.02214076*10^23", kConst},
    {"R (gaz parfaits)", "8.314462618", "8,314462618 J/(mol·K)", "Constante des gaz parfaits (R = NA × kB)",
     "8.314462618", kConst},
    {"F (Faraday)", "96485.33212", "9,648533212×10⁴ C/mol", "Constante de Faraday (charge d'une mole d'électrons)",
     "96485.33212", kConst},
    {"Vm (volume molaire)", "22.414", "22,414 L/mol (0 °C, 1013 hPa)", "Volume molaire d'un gaz parfait aux CNTP",
     "22.414", kConst},
    {"atm (pression)", "101325", "101 325 Pa", "Pression atmosphérique normale (1 atm)", "101325", kConst},
};
constexpr int kInfoCount = (int)(sizeof kInfo / sizeof kInfo[0]);

int infoIndex(const char* name) {
  for (int i = 0; i < kInfoCount; i++)
    if (strcmp(kInfo[i].name, name) == 0) return i;
  return -1;
}

const Cmd kCmds[] = {
    {"expand", cExpand, 1, 1, 0},       {"developper", cExpand, 1, 1, 0},  {"factor", cFactor, 1, 1, 0},
    {"factoriser", cFactor, 1, 1, 0},   {"simplify", cSimplify, 1, 1, 0},  {"simplifier", cSimplify, 1, 1, 0},
    {"solve", cSolve, 1, 2, 0},         {"resoudre", cSolve, 1, 2, 0},     {"partfrac", cPartfrac, 1, 1, 0},
    {"quadratic", cQuadratic, 1, 1, 0}, {"etude2", cQuadratic, 1, 1, 0},   {"csolve", cCsolve, 1, 1, 0},
    {"degree", cDegree, 2, 2, 0},       {"degre", cDegree, 2, 2, 0},       {"coeff", cCoeff, 3, 3, 0},
    {"coefficient", cCoeff, 3, 3, 0},   {"roots", cRoots, 2, 2, 0},        {"racines", cRoots, 2, 2, 0},
    {"croots", cCroots, 2, 2, 0},       {"cracines", cCroots, 2, 2, 0},
    {"diff", cDiff, 1, 2, 0},           {"derivee", cDiff, 1, 2, 0},       {"deriver", cDiff, 1, 2, 0},
    {"tabvar", cTabvar, 1, 1, 0},       {"tangent", cTangent, 2, 2, 0},    {"tangente", cTangent, 2, 2, 0},
    {"limit", cLimit, 2, 3, 0},         {"limite", cLimit, 2, 3, 0},       {"integrate", cIntegrate, 1, 4, 0},
    {"int", cIntegrate, 1, 4, 0},       {"integrale", cIntegrate, 1, 4, 0}, {"primitive", cIntegrate, 1, 4, 0},
    {"desolve", cDesolve, 1, 3, 0},     {"equadiff", cDesolve, 1, 3, 0},   {"taylor", cTaylor, 1, 4, 0},
    {"series", cTaylor, 1, 4, 0},       {"dl", cTaylor, 1, 4, 0},          {"suite", cSuite, 1, 3, 0},
    {"seuil", cSeuil, 2, 3, 0},         {"somme", cSomme, 2, 3, 0},        {"seq", cSeq, 4, 4, 0},
    {"gcd", cGcd, 2, 2, 0},             {"pgcd", cGcd, 2, 2, 0},           {"lcm", cLcm, 2, 2, 0},
    {"ppcm", cLcm, 2, 2, 0},            {"iegcd", cBezout, 2, 2, 0},       {"bezout", cBezout, 2, 2, 0},
    {"ifactor", cIfactor, 1, 1, 0},     {"decomp", cIfactor, 1, 1, 0},     {"divisors", cDivisors, 1, 1, 0},
    {"diviseurs", cDivisors, 1, 1, 0},  {"isprime", cIsprime, 1, 1, 0},    {"premier", cIsprime, 1, 1, 0},
    {"powmod", cPowmod, 3, 3, 0},       {"inv", cInv, 1, 2, 0},            {"irem", cIrem, 2, 2, 0},
    {"mod", cIrem, 2, 2, 0},            {"iquo", cIquo, 2, 2, 0},          {"arith", cArith, 1, 1, 0},
    {"re", cRe, 1, 1, 0},               {"im", cIm, 1, 1, 0},              {"abs", cAbs, 1, 1, 0},
    {"module", cAbs, 1, 1, 0},          {"arg", cArg, 1, 1, 0},            {"conj", cConj, 1, 1, 0},
    {"polar", cPolar, 1, 1, 0},         {"expo", cPolar, 1, 1, 0},         {"det", cDet, 1, 1, 0},
    {"transpose", cTranspose, 1, 1, 0}, {"rank", cRank, 1, 1, 0},          {"rang", cRank, 1, 1, 0},
    {"linsolve", cLinsolve, 2, 2, 0},   {"eigenvals", cEigen, 1, 1, 0},    {"valp", cEigen, 1, 1, 0},
    {"trace", cTrace, 1, 1, 0},         {"markov", cMarkov, 1, 1, 0},
    {"trigo", cTrigo, 1, 1, 0},         {"triangle", cTriangle, 1, 3, 0},  {"distance", cDistance, 2, 2, 0},
    {"milieu", cMilieu, 2, 2, 0},       {"droite", cDroite, 2, 2, 0},      {"vecteur", cVecteur, 2, 3, 0},
    {"cercle", cCercle, 2, 2, 0},       {"binomial", cBinomial, 2, 3, 0},  {"binompdf", cBinompdf, 3, 3, 0},
    {"binomcdf", cBinomcdf, 3, 4, 0},   {"comb", cComb, 2, 2, 0},          {"ncr", cComb, 2, 2, 0},
    {"perm", cPerm, 2, 2, 0},           {"npr", cPerm, 2, 2, 0},           {"factorial", cFact, 1, 1, 0},
    {"fact", cFact, 1, 1, 0},           {"loi", cLoi, 2, 2, 0},            {"arbre", cArbre, 3, 3, 0},
    {"mean", cMean, 1, 1, 0},           {"moyenne", cMean, 1, 1, 0},       {"median", cMedian, 1, 1, 0},
    {"mediane", cMedian, 1, 1, 0},      {"variance", cVariance, 1, 1, 0},  {"stddev", cStddev, 1, 1, 0},
    {"ecarttype", cStddev, 1, 1, 0},
};
constexpr int kCmdCount = (int)(sizeof kCmds / sizeof kCmds[0]);

// Mots qui sont des fonctions d'expression (pas des commandes).
bool isExprFunction(const char* w, int n) {
  static const char* const kF[] = {"sin", "cos", "tan", "ln", "exp", "sqrt", "pi"};
  for (const char* f : kF)
    if ((int)strlen(f) == n && strncmp(w, f, (size_t)n) == 0) return true;
  return false;
}

// Distance d'édition bornée (suggestions).
int editDistance(const char* a, int na, const char* b) {
  int nb = (int)strlen(b);
  if (na > 15 || nb > 15) return 99;
  int d[16][16];
  for (int i = 0; i <= na; i++) d[i][0] = i;
  for (int j = 0; j <= nb; j++) d[0][j] = j;
  for (int i = 1; i <= na; i++)
    for (int j = 1; j <= nb; j++) {
      int c = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
      if (d[i - 1][j] + 1 < c) c = d[i - 1][j] + 1;
      if (d[i][j - 1] + 1 < c) c = d[i][j - 1] + 1;
      d[i][j] = c;
    }
  return d[na][nb];
}

void unknownCommand(const char* w, int n) {
  static char msg[Report::kTextSize];
  Str s;
  s.init(msg, sizeof msg);
  s.s("Commande inconnue : ");
  for (int i = 0; i < n && i < 16; i++) s.c(w[i]);
  int found = 0;
  for (int pass = 0; pass < 2 && found < 3; pass++)
    for (int i = 0; i < kCmdCount && found < 3; i++) {
      const char* c = kCmds[i].name;
      bool close = pass == 0 ? (n >= 2 && strncmp(c, w, 2) == 0 && editDistance(w, n, c) <= 3)
                             : editDistance(w, n, c) <= 2;
      if (!close) continue;
      bool dup = false;
      for (int j = 0; j < i; j++)
        if (kCmds[j].h == kCmds[i].h && strstr(msg, kCmds[j].name)) dup = true;
      if (dup || strstr(msg, c)) continue;
      s.s(found ? ", " : ". Proches : ").s(c);
      found++;
    }
  if (!found) s.s(" (voir le catalogue)");
  fail(msg);
}

// ans → (dernier résultat)
bool substituteAns(const char* line, const char* ans, char* out, int cap) {
  Str o;
  o.init(out, cap);
  for (const char* p = line; *p;) {
    bool word = strncmp(p, "ans", 3) == 0 && (p == line || !(p[-1] >= 'a' && p[-1] <= 'z')) &&
                !(p[3] >= 'a' && p[3] <= 'z');
    if (word) {
      if (!ans || !ans[0]) {
        fail("ans : aucun résultat précédent");
        return false;
      }
      bool bare = ans[0] == '[';
      if (!bare) o.c('(');
      o.s(ans);
      if (!bare) o.c(')');
      p += 3;
    } else {
      o.c(*p++);
    }
  }
  if (o.over || o.n > 2 * kInputCapacity) {
    fail("Saisie trop longue");
    return false;
  }
  return true;
}

void dispatch(const char* line) {
  const char* s = line;
  while (*s == ' ') s++;
  int len = (int)strlen(s);
  while (len > 0 && s[len - 1] == ' ') len--;
  if (len == 0) {
    fail("Saisie vide : taper une commande (catalogue) ou un calcul");
    return;
  }
  // nom(…)
  int n = 0;
  while (n < len && ((s[n] >= 'a' && s[n] <= 'z') || (s[n] >= 'A' && s[n] <= 'Z') || (n > 0 && s[n] >= '0' && s[n] <= '9')))
    n++;
  char name[20];
  bool hasCall = n > 0 && n < len && s[n] == '(';
  if (hasCall) {
    // la parenthèse ouvrante doit se fermer à la fin de la ligne
    int depth = 0, close = -1;
    for (int i = n; i < len; i++) {
      if (s[i] == '(') depth++;
      if (s[i] == ')' && --depth == 0) {
        close = i;
        break;
      }
    }
    if (close != len - 1) hasCall = false;
  }
  if (n > 0 && n < (int)sizeof name) {
    for (int i = 0; i < n; i++) name[i] = (char)(s[i] >= 'A' && s[i] <= 'Z' ? s[i] - 'A' + 'a' : s[i]);
    name[n] = 0;
  } else {
    name[0] = 0;
  }
  if (hasCall && name[0] && !isExprFunction(name, n)) {
    for (int i = 0; i < kCmdCount; i++) {
      const Cmd& c = kCmds[i];
      if (strcmp(c.name, name) != 0) continue;
      Args a;
      if (!p5::splitArgs(s + n + 1, len - n - 2, a)) return;
      if (a.n < c.minArgs || a.n > c.maxArgs) {
        static char msg[Report::kTextSize];
        Str m;
        m.init(msg, sizeof msg);
        int k = -1;
        for (int j = 0; j <= i && k < 0; j++)
          if (kCmds[j].h == c.h) k = infoIndex(kCmds[j].name);
        m.s(name).s(" : ");
        if (a.n < c.minArgs)
          m.s("argument manquant");
        else
          m.s("trop d'arguments");
        if (k >= 0) m.s(" — syntaxe : ").s(kInfo[k].syntax);
        fail(msg);
        return;
      }
      for (int j = 0; j < a.n; j++)
        if (a.len[j] == 0) {
          fail("Argument vide");
          return;
        }
      c.h(a);
      return;
    }
    if (n >= 3 || (n == 2 && !(name[0] == 'x' || name[1] == 'x'))) {
      unknownCommand(name, n);
      return;
    }
  }
  // Mot seul (commande sans parenthèses) : aide.
  if (n == len && n >= 3 && !isExprFunction(name, n)) {
    for (int i = 0; i < kCmdCount; i++)
      if (strcmp(kCmds[i].name, name) == 0) {
        static char msg[Report::kTextSize];
        Str m;
        m.init(msg, sizeof msg);
        int k = -1;
        for (int j = 0; j <= i && k < 0; j++)
          if (kCmds[j].h == kCmds[i].h) k = infoIndex(kCmds[j].name);
        m.s(name).s(" : arguments entre parenthèses");
        if (k >= 0) m.s(", ex. ").s(kInfo[k].example);
        fail(msg);
        return;
      }
    if (n >= 4) {
      unknownCommand(name, n);
      return;
    }
  }
  static char buf[2 * kInputCapacity + 16];
  if (len >= (int)sizeof buf) {
    fail("Saisie trop longue");
    return;
  }
  memcpy(buf, s, (size_t)len);
  buf[len] = 0;
  plainExpr(buf);
}

}  // namespace

void runCommand(const char* line, const char* ans, Report& out) {
  beginReport(&out);
  resetState();
  s_ans.init(s_answer, sizeof s_answer);
  s_ansSet = true;
  static char buf[2 * kInputCapacity + 16];
  if (substituteAns(line ? line : "", ans, buf, (int)sizeof buf)) dispatch(buf);
  if (failed()) {
    emit(Kind::Error, g_error);
    s_ans.init(s_answer, sizeof s_answer);
  } else if (out.count == 0) {
    emit(Kind::Error, "Aucun résultat");
  }
  g_error = nullptr;
  poolReset();
  p4::setFractions(false);
  // Réponse : texte tampon court et sans caractère d'affichage.
  bool ok = !s_ans.over && s_ans.n < kInputCapacity;
  for (int i = 0; ok && i < s_ans.n; i++)
    if ((unsigned char)s_answer[i] >= 0x80) ok = false;
  if (!ok) s_ans.init(s_answer, sizeof s_answer);
}

int commandCount() { return kInfoCount; }
const CommandInfo& commandInfo(int i) { return kInfo[i < 0 ? 0 : (i >= kInfoCount ? kInfoCount - 1 : i)]; }
int commandCategoryCount() { return (int)(sizeof kCategories / sizeof kCategories[0]); }
const char* commandCategory(int i) {
  int n = commandCategoryCount();
  return kCategories[i < 0 ? 0 : (i >= n ? n - 1 : i)];
}

namespace {

char asciiLower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }

bool textContains(const char* text, const char* query) {
  if (!query || !*query) return true;
  for (const char* p = text; *p; p++) {
    const char* a = p;
    const char* b = query;
    while (*a && *b && asciiLower(*a) == asciiLower(*b)) {
      a++;
      b++;
    }
    if (!*b) return true;
  }
  return false;
}

}  // namespace

namespace {

constexpr uint8_t kNoCommand = 255;
uint8_t s_canonical[kInfoCount];
uint8_t s_aliasOffsets[kInfoCount + 1];
uint8_t s_aliases[kCmdCount];
bool s_searchReady = false;

}  // namespace

void commandInitSearch() {
  if (s_searchReady) return;
  int total = 0;
  for (int i = 0; i < kInfoCount; i++) {
    int canonical = -1;
    for (int j = 0; j < kCmdCount; j++) {
      if (strcmp(kCmds[j].name, kInfo[i].name) == 0) {
        canonical = j;
        break;
      }
    }
    s_canonical[i] = canonical < 0 ? kNoCommand : (uint8_t)canonical;
    s_aliasOffsets[i] = (uint8_t)total;
    if (canonical >= 0) {
      for (int j = 0; j < kCmdCount; j++) {
        if (kCmds[j].h == kCmds[canonical].h) s_aliases[total++] = (uint8_t)j;
      }
    }
  }
  s_aliasOffsets[kInfoCount] = (uint8_t)total;
  s_searchReady = true;
}

namespace {

bool textEquals(const char* text, const char* query) {
  while (*text && *query && asciiLower(*text) == asciiLower(*query)) {
    text++;
    query++;
  }
  return *text == *query;
}

// 0 : nom ou alias exact, 1 : nom ou alias partiel, 2 : aide/formule.
int commandMatchScore(int i, const char* query) {
  if (!query) query = "";
  if (!s_searchReady) commandInitSearch();
  const CommandInfo& info = commandInfo(i);
  uint8_t canonical = s_canonical[i];
  if (textEquals(info.name, query)) return 0;
  if (canonical != kNoCommand) {
    for (int k = s_aliasOffsets[i]; k < s_aliasOffsets[i + 1]; k++) {
      if (textEquals(kCmds[s_aliases[k]].name, query)) return 0;
    }
  }
  if (textContains(info.name, query)) return 1;
  if (canonical != kNoCommand) {
    for (int k = s_aliasOffsets[i]; k < s_aliasOffsets[i + 1]; k++) {
      if (textContains(kCmds[s_aliases[k]].name, query)) return 1;
    }
  }
  if (textContains(info.syntax, query) || textContains(info.help, query)) return 2;
  const char* formula = commandFormula(i);
  if (formula && textContains(formula, query)) return 2;
  return -1;
}

}  // namespace

bool commandMatches(int i, const char* query) { return commandMatchScore(i, query) >= 0; }

int commandCollectMatches(const char* query, uint8_t* out, int capacity) {
  if (!out || capacity <= 0) return 0;
  int n = 0;
  for (int score = 0; score <= 2 && n < capacity; score++) {
    for (int i = 0; i < commandCount() && n < capacity; i++) {
      if (commandMatchScore(i, query) == score) out[n++] = (uint8_t)i;
    }
  }
  return n;
}

int commandMatchCount(const char* query) {
  int n = 0;
  for (int i = 0; i < commandCount(); i++) n += commandMatches(i, query) ? 1 : 0;
  return n;
}

int commandMatchAt(const char* query, int row) {
  if (row < 0) return -1;
  for (int score = 0; score <= 2; score++) {
    for (int i = 0; i < commandCount(); i++) {
      if (commandMatchScore(i, query) != score) continue;
      if (row-- == 0) return i;
    }
  }
  return -1;
}

}  // namespace lw::math
