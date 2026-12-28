// Calcul de fractions pas à pas : une opération par ligne, dans l'ordre des
// priorités, avec réduction au même dénominateur et simplifications.

#include "math/algebra.h"
#include "math/tools.h"

namespace lw::math {

enum : uint32_t {
  kOnceSameDen = 1u << 12,
  kOnceCommonDen = 1u << 13,
  kOnceProduct = 1u << 14,
  kOnceInverse = 1u << 15,
  kOnceSimplify = 1u << 16,
  kOncePower = 1u << 17,
};

static int s_root;

static bool isVal(int n) { return g_nodes[n].op == Op::Num; }
static bool isInt(int n) { return isVal(n) && g_nodes[n].q == 1 && !g_nodes[n].dec; }

static void setVal(int n, int64_t p, int64_t q) {
  if (q < 0) {
    p = -p;
    q = -q;
  }
  Node& nd = g_nodes[n];
  nd.op = Op::Num;
  nd.dec = 0;
  nd.p = p;
  nd.q = q;
}

// Fractions écrites (« 2/3 ») et opposés deviennent des valeurs.
static void fold(int n) {
  if (failed()) return;
  Node& nd = g_nodes[n];
  switch (nd.op) {
    case Op::Num:
    case Op::Var: return;
    case Op::Neg:
      fold(nd.a);
      if (isVal(nd.a) && !g_nodes[nd.a].dec) setVal(n, -g_nodes[nd.a].p, g_nodes[nd.a].q);
      return;
    case Op::Pow: fold(nd.a); return;
    default: break;
  }
  // « a×6/5 » se lit a × (6/5) : la fraction écrite reste une fraction.
  if (nd.op == Op::Div && isInt(nd.b) && g_nodes[nd.a].op == Op::Mul && isInt(g_nodes[nd.a].b)) {
    int m = nd.a, ma = g_nodes[m].a, mb = g_nodes[m].b, d = nd.b;
    g_nodes[m].op = Op::Div;
    g_nodes[m].a = (int16_t)mb;
    g_nodes[m].b = (int16_t)d;
    nd.op = Op::Mul;
    nd.a = (int16_t)ma;
    nd.b = (int16_t)m;
  }
  fold(nd.a);
  fold(nd.b);
  if (nd.op == Op::Div && isInt(nd.a) && isInt(nd.b)) {
    if (g_nodes[nd.b].p == 0) {
      fail(kErrDivZero);
      return;
    }
    setVal(n, g_nodes[nd.a].p, g_nodes[nd.b].p);
  }
}

static int findDecimal(int n) {
  const Node& nd = g_nodes[n];
  if (nd.op == Op::Num) return nd.dec ? n : -1;
  if (nd.op == Op::Var) return -1;
  int r = findDecimal(nd.a);
  if (r >= 0 || nd.op == Op::Neg || nd.op == Op::Pow) return r;
  return findDecimal(nd.b);
}

static int findReducible(int n) {
  const Node& nd = g_nodes[n];
  if (nd.op == Op::Num) return nd.q > 1 && gcd64(nd.p, nd.q) > 1 ? n : -1;
  if (nd.op == Op::Var) return -1;
  int r = findReducible(nd.a);
  if (r >= 0 || nd.op == Op::Neg || nd.op == Op::Pow) return r;
  return findReducible(nd.b);
}

static int priority(int n) {
  const Node& nd = g_nodes[n];
  switch (nd.op) {
    case Op::Pow: return isVal(nd.a) ? 3 : 0;
    case Op::Mul:
    case Op::Div: return isVal(nd.a) && isVal(nd.b) ? 2 : 0;
    case Op::Add:
    case Op::Sub: return isVal(nd.a) && isVal(nd.b) ? 1 : 0;
    default: return 0;
  }
}

// Opération la plus prioritaire, la plus à gauche.
static void findOp(int n, int& best, int& bestPrio) {
  const Node& nd = g_nodes[n];
  if (nd.op == Op::Num || nd.op == Op::Var) return;
  findOp(nd.a, best, bestPrio);
  int p = priority(n);
  if (p > bestPrio) {
    best = n;
    bestPrio = p;
  }
  if (nd.op != Op::Neg && nd.op != Op::Pow) findOp(nd.b, best, bestPrio);
}

static void putFrac(Str& s, int64_t p, int64_t q, bool parenNeg) {
  bool par = parenNeg && p < 0;
  if (par) s.c('(');
  s.i(p);
  if (q != 1) s.c('/').i(q);
  if (par) s.c(')');
}

static void putNum(Str& s, int64_t v, bool parenNeg) {
  if (parenNeg && v < 0)
    s.c('(').i(v).c(')');
  else
    s.i(v);
}

// a × b (valeurs) : écrit « (2×9)/(3×4) = 18/12 », renvoie le résultat.
static void multiply(Str& s, int64_t pa, int64_t qa, int64_t pb, int64_t qb, int64_t& p, int64_t& q) {
  p = mul64(pa, pb);
  q = mul64(qa, qb);
  if (qa == 1 && qb == 1) {
    s.s(" = ").i(p);
    return;
  }
  emitOnce(Kind::Note, "Produit : on multiplie les numérateurs entre eux et les dénominateurs entre eux",
           kOnceProduct);
  s.s(" = (");
  putNum(s, pa, false);
  s.s("×");
  putNum(s, pb, true);
  s.s(")/");
  if (qa == 1 || qb == 1) {
    s.i(qa == 1 ? qb : qa);
  } else {
    s.c('(').i(qa).s("×").i(qb).c(')');
  }
  s.s(" = ");
  putFrac(s, p, q, false);
}

// Effectue l'opération `n` ; `s` reçoit le détail après l'écriture de départ.
static void perform(int n, Str& s) {
  Node& nd = g_nodes[n];
  const Node& A = g_nodes[nd.a];
  int64_t pa = A.p, qa = A.q, p = 0, q = 1;
  if (nd.op == Op::Pow) {
    int k = (int)g_nodes[nd.b].p;
    int64_t np = 1, nq = 1;
    for (int i = 0; i < k && !failed(); i++) {
      np = mul64(np, pa);
      nq = mul64(nq, qa);
    }
    if (qa != 1 && k > 0) {
      emitOnce(Kind::Note, "Puissance d'une fraction : (a/b)^n = a^n/b^n", kOncePower);
      s.s(" = ");
      putNum(s, pa, true);
      putSup(s, k);
      s.c('/').i(qa);
      putSup(s, k);
    }
    s.s(" = ");
    putFrac(s, np, nq, false);
    setVal(n, np, nq);
    return;
  }
  const Node& B = g_nodes[nd.b];
  int64_t pb = B.p, qb = B.q;
  switch (nd.op) {
    case Op::Add:
    case Op::Sub: {
      int sg = nd.op == Op::Add ? 1 : -1;
      const char* sym = sg > 0 ? " + " : " - ";
      if (qa == 1 && qb == 1) {
        p = add64(pa, mul64(sg, pb));
        s.s(" = ").i(p);
      } else if (qa == qb) {
        emitOnce(Kind::Note, "Même dénominateur : on garde le dénominateur et on ajoute (ou soustrait) les numérateurs",
                 kOnceSameDen);
        q = qa;
        p = add64(pa, mul64(sg, pb));
        s.s(" = (");
        putNum(s, pa, false);
        s.s(sym);
        putNum(s, pb, true);
        s.s(")/").i(q).s(" = ");
        putFrac(s, p, q, false);
      } else {
        q = lcm64(qa, qb);
        if (failed()) return;
        int64_t na = mul64(pa, q / qa), nb = mul64(pb, q / qb);
        emitOnce(Kind::Note, "Dénominateurs différents : on réduit au même dénominateur (le plus petit multiple commun)",
                 kOnceCommonDen);
        p = add64(na, mul64(sg, nb));
        s.s(" = ");
        putFrac(s, na, q, false);
        s.s(sym);
        putFrac(s, nb, q, true);
        s.s(" = ");
        putFrac(s, p, q, false);
      }
      break;
    }
    case Op::Mul:
      multiply(s, pa, qa, pb, qb, p, q);
      break;
    case Op::Div: {
      if (pb == 0) {
        fail(kErrDivZero);
        return;
      }
      emitOnce(Kind::Note, "Diviser par un nombre, c'est multiplier par son inverse", kOnceInverse);
      int64_t ip = qb, iq = pb;
      if (iq < 0) {
        ip = -ip;
        iq = -iq;
      }
      s.s(" = ");
      putFrac(s, pa, qa, false);
      s.s(qa != 1 || iq != 1 ? " × " : "×");
      putFrac(s, ip, iq, true);
      multiply(s, pa, qa, ip, iq, p, q);
      break;
    }
    default: break;
  }
  if (!failed()) setVal(n, p, q);
}

static void emitWhole(const char* prefix) {
  Line l;
  l.s(prefix);
  putNode(l, s_root);
  emit(Kind::Step, l);
}

void toolFractions(int root) {
  if (g_varCount > 0) {
    fail("Pas de lettre dans un calcul de fractions");
    return;
  }
  s_root = root;
  emitWhole("A = ");
  // Nombres décimaux -> fractions.
  bool anyDec = false;
  for (int guard = 0; guard < kMaxNodes; guard++) {
    int n = findDecimal(s_root);
    if (n < 0) break;
    Node& nd = g_nodes[n];
    Line l;
    putDecimal(l, makeRat(nd.p, nd.q), 17, 6);
    l.s(" = ").i(nd.p).c('/').i(nd.q);
    Rat r = makeRat(nd.p, nd.q);
    if (r.d != nd.q) {
      l.s(" = ");
      putRat(l, r);
    }
    emit(Kind::Step, l);
    setVal(n, r.n, r.d);
    anyDec = true;
  }
  if (anyDec) emitWhole("A = ");
  for (int guard = 0; guard < 80 && !failed(); guard++) {
    fold(s_root);
    if (failed()) return;
    int red = findReducible(s_root);
    if (red >= 0) {
      Node& nd = g_nodes[red];
      int64_t g = gcd64(nd.p, nd.q);
      emitOnce(Kind::Note, "On simplifie : on divise le numérateur et le dénominateur par un même nombre",
               kOnceSimplify);
      Line l;
      putFrac(l, nd.p, nd.q, false);
      l.s(" = ");
      putFrac(l, nd.p / g, nd.q / g, false);
      l.s(" (on divise par ").i(g).c(')');
      emit(Kind::Step, l);
      setVal(red, nd.p / g, nd.q / g);
      if (red != s_root) emitWhole("A = ");
      continue;
    }
    if (isVal(s_root)) break;
    int op = -1, prio = 0;
    findOp(s_root, op, prio);
    if (op < 0) {
      fail("Calcul impossible");
      return;
    }
    Line l;
    if (op == s_root) {
      l.s("A");
    } else {
      putNode(l, op);
    }
    perform(op, l);
    if (failed()) return;
    if (op == s_root) {
      emit(Kind::Step, l);
    } else {
      emit(Kind::Step, l);
      if (!isVal(s_root)) emitWhole("A = ");
    }
  }
  if (failed()) return;
  if (!isVal(s_root)) {
    fail("Calcul trop long");
    return;
  }
  Rat r = makeRat(g_nodes[s_root].p, g_nodes[s_root].q);
  Line res;
  res.s("A = ");
  putRat(res, r);
  emit(Kind::Result, res);
  if (r.d != 1) {
    Line d;
    d.s("A ");
    char tmp[48];
    Str t;
    t.init(tmp, sizeof tmp);
    bool exact = putDecimal(t, r, 10, 4);
    d.s(exact ? "= " : "≈ ").s(tmp);
    emit(Kind::Result, d);
    if (r.n > r.d || -r.n > r.d) {
      int64_t an = r.n < 0 ? -r.n : r.n;
      Line m;
      putRat(m, r);
      m.s(r.n < 0 ? " = -" : " = ").i(an / r.d).s(r.n < 0 ? " - " : " + ").i(an % r.d).c('/').i(r.d);
      m.s(" (forme mixte)");
      emit(Kind::Step, m);
    }
  }
}

}  // namespace lw::math
