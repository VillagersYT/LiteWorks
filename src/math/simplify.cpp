// Simplification (forme canonique, voir sym.h) et dérivée brute.
//
// Produit : liste de facteurs (base, exposant entier) ; nombres multipliés,
// e^… regroupés en un seul, bases polynomiales rendues primitives (contenu
// sorti), monômes et bases d'exposant 1 développés dans une partie
// polynomiale P, simplification de P par les bases du dénominateur.
// Somme : termes regroupés selon leurs facteurs non polynomiaux (« clé »),
// les parties polynomiales s'additionnent ((x + 1)e^x) ; s'il y a des
// dénominateurs, tout est réduit au même dénominateur (g_simpMerge).
//
// Mémoire : listes de facteurs dans une pile statique (s_ar), groupes dans
// une autre (s_groups), polynômes dans la réserve de phase 1. Profondeur de
// récursion bornée (kMaxSimpDepth).

#include "math/sym.h"

namespace lw::math {

bool g_simpMerge = true;
int g_simpDepthPeak = 0;

namespace {

struct Fac {
  int16_t n;
  int16_t e;
  uint8_t poly;  // base polynomiale (x ou somme polynomiale primitive)
};

constexpr int kArena = 192;
Fac s_ar[kArena];
int s_arTop = 0;

constexpr int kKeyMax = 6;
struct Group {
  Poly* P;
  int nk;
  Fac key[kKeyMax];
};
constexpr int kGroupPool = 20;
Group s_groups[kGroupPool];
int s_groupTop = 0;

int s_depth = 0;
constexpr int kMaxSimpDepth = 16;  // ~500 octets de pile par niveau (ARM -Os)
constexpr int kMaxTermList = 24;

Fac* arAlloc(int n) {
  if (s_arTop + n > kArena) {
    fail(kErrComplex);
    return nullptr;
  }
  Fac* f = s_ar + s_arTop;
  s_arTop += n;
  return f;
}

Rat rpowz(Rat r, int e) {
  if (e >= 0) return rpow(r, e);
  if (r.n == 0) {
    fail(kErrDivZero);
    return R(0);
  }
  return rdiv(R(1), rpow(r, -e));
}

int rank(int n) {
  switch (sop(n)) {
    case S::Add: return 0;
    case S::Sqrt: return 1;
    case S::Ln: return 2;
    case S::Sin: return 3;
    case S::Cos: return 4;
    case S::Y: return 5;
    case S::Yp: return 6;
    case S::Exp: return 7;
    default: return 8;
  }
}

int facCmp(const Fac& a, const Fac& b) {
  if (a.poly != b.poly) return a.poly ? -1 : 1;
  if (!a.poly) {
    int ra = rank(a.n), rb = rank(b.n);
    if (ra != rb) return ra < rb ? -1 : 1;
  }
  int c = sCmp(a.n, b.n);
  if (c) return c;
  return a.e < b.e ? -1 : (a.e > b.e ? 1 : 0);
}

void facSort(Fac* f, int n) {
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && facCmp(f[j - 1], f[j]) > 0; j--) {
      Fac t = f[j];
      f[j] = f[j - 1];
      f[j - 1] = t;
    }
}

struct Prod {
  Rat c;
  Fac* f;
  int n, cap;
  int expArg;
  bool zero;
  bool keepExp;    // e^… gardés comme facteurs (termes déjà canoniques)
  bool expandAll;  // toutes les bases positives dans P
  Poly* P;         // partie polynomiale imposée (sommes), sinon nullptr
};

bool prodBegin(Prod& st, int cap, bool keepExp, bool expandAll) {
  st.c = R(1);
  st.n = 0;
  st.cap = cap;
  st.expArg = -1;
  st.zero = false;
  st.keepExp = keepExp;
  st.expandAll = expandAll;
  st.P = nullptr;
  st.f = arAlloc(cap);
  return st.f != nullptr;
}

void push(Prod& st, int n, int e, bool poly) {
  if (e == 0 || failed()) return;
  for (int i = 0; i < st.n; i++)
    if (st.f[i].poly == (uint8_t)poly && sSame(st.f[i].n, n)) {
      int t = st.f[i].e + e;
      if (t > 120 || t < -120) {
        fail("Exposant trop grand");
        return;
      }
      st.f[i].e = (int16_t)t;
      return;
    }
  if (st.n >= st.cap) {
    fail(kErrComplex);
    return;
  }
  st.f[st.n++] = {(int16_t)n, (int16_t)e, (uint8_t)poly};
}

void addFac(Prod& st, int n, int e);

void addPolyBase(Prod& st, int n, int e) {
  int m = pmark();
  Poly* p = palloc();
  if (!sToPoly(n, *p)) {
    prelease(m);
    return;
  }
  if (pisZero(*p)) {
    if (e < 0)
      fail(kErrDivZero);
    else
      st.zero = true;
    prelease(m);
    return;
  }
  Rat c;
  uint32_t mono;
  contentOf(*p, c, mono);
  st.c = rmul(st.c, rpowz(c, e));
  int mx = expGet(mono, 0);
  pscale(*p, rdiv(R(1), c));
  if (mx > 0) {
    for (int i = 0; i < p->n; i++) p->t[i].e -= expOf(0, mx);
    push(st, sLeaf(S::X), mx * e, true);
  }
  if (pdeg(*p) > 0) push(st, sFromPoly(*p), e, true);
  prelease(m);
}

void addFac(Prod& st, int n, int e) {
  if (failed() || e == 0 || st.zero) return;
  const SNode s = g_sn[n];
  switch (s.op) {
    case S::Num: {
      Rat r = sRat(n);
      if (r.n == 0) {
        if (e < 0)
          fail(kErrDivZero);
        else
          st.zero = true;
        return;
      }
      st.c = rmul(st.c, rpowz(r, e));
      return;
    }
    case S::Mul:
      addFac(st, s.a, e);
      addFac(st, s.b, e);
      return;
    case S::Div:
      addFac(st, s.a, e);
      addFac(st, s.b, -e);
      return;
    case S::Neg:
      if (e % 2) st.c = rneg(st.c);
      addFac(st, s.a, e);
      return;
    case S::Pow: {
      int k = e * s.k;
      if (k > 120 || k < -120) {
        fail("Exposant trop grand");
        return;
      }
      addFac(st, s.a, k);
      return;
    }
    case S::Exp:
      if (st.keepExp) {
        push(st, n, e, false);
        return;
      }
      {
        int t = e == 1 ? s.a : sBin(S::Mul, sInt(e), s.a);
        st.expArg = st.expArg < 0 ? t : sBin(S::Add, st.expArg, t);
      }
      return;
    case S::X: push(st, n, e, true); return;
    case S::Add:
    case S::Sub:
      if (sIsPoly(n))
        addPolyBase(st, n, e);
      else
        push(st, n, e, false);
      return;
    default: push(st, n, e, false); return;
  }
}

// e^u ajouté au produit (u canonique).
void expInto(Prod& st, int u) {
  if (sIsZero(u)) return;
  if (sop(u) == S::Ln) {
    addFac(st, sa(u), 1);
    return;
  }
  Rat k;
  if (sop(u) == S::Mul && sIsNum(sa(u), &k) && k.d == 1 && k.n >= -20 && k.n <= 20 && sop(sb(u)) == S::Ln) {
    addFac(st, sa(sb(u)), (int)k.n);
    return;
  }
  push(st, sUn(S::Exp, u), 1, false);
}

// Multiplie P par base^k (base polynomiale).
void pmulBase(Poly& P, int base, int k) {
  int m = pmark();
  Poly* b = palloc();
  Poly* t = palloc();
  Poly* r = palloc();
  if (sToPoly(base, *b)) {
    ppow(*t, *b, k);
    pmul(*r, P, *t);
    pcopy(P, *r);
  }
  prelease(m);
}

int mulInto(int acc, int t) { return acc < 0 ? t : sBin(S::Mul, acc, t); }

int finalize(Prod& st) {
  if (failed()) return 0;
  if (st.zero || st.c.n == 0) return sInt(0);
  int pm = pmark();
  // √u × √u = u
  for (int i = 0; i < st.n && !failed(); i++) {
    if (st.f[i].poly || sop(st.f[i].n) != S::Sqrt) continue;
    int q = st.f[i].e / 2;
    if (q == 0) continue;
    st.f[i].e = (int16_t)(st.f[i].e - 2 * q);
    addFac(st, sa(st.f[i].n), q);
  }
  // u / √u = √u (u base polynomiale)
  for (int i = 0; i < st.n && !failed(); i++) {
    if (st.f[i].poly || sop(st.f[i].n) != S::Sqrt || st.f[i].e != -1) continue;
    for (int j = 0; j < st.n; j++)
      if (st.f[j].poly && st.f[j].e > 0 && sSame(st.f[j].n, sa(st.f[i].n))) {
        st.f[j].e--;
        st.f[i].e = 1;
        break;
      }
  }
  if (st.expArg >= 0) {
    int u = simp(st.expArg);
    st.expArg = -1;
    expInto(st, u);
  }
  if (failed() || st.zero) {
    prelease(pm);
    return failed() ? 0 : sInt(0);
  }
  // Partie polynomiale.
  Poly* P = st.P;
  if (!P) {
    P = palloc();
    pconst(*P, R(1));
  }
  for (int i = 0; i < st.n && !failed(); i++) {
    Fac& f = st.f[i];
    if (!f.poly || f.e <= 0) continue;
    if (sop(f.n) == S::X || f.e == 1 || st.expandAll) {
      pmulBase(*P, f.n, f.e);
      f.e = 0;
    }
  }
  // Simplification par les bases du dénominateur.
  for (int i = 0; i < st.n && !failed(); i++) {
    Fac& f = st.f[i];
    if (!f.poly || f.e >= 0) continue;
    int m = pmark();
    Poly* b = palloc();
    Poly* q = palloc();
    if (sToPoly(f.n, *b))
      while (f.e < 0 && !failed() && pdeg(*P) >= pdeg(*b) && pdivExact(*P, *b, *q)) {
        pcopy(*P, *q);
        f.e++;
      }
    prelease(m);
  }
  if (failed()) {
    prelease(pm);
    return 0;
  }
  if (pisZero(*P)) {
    prelease(pm);
    return sInt(0);
  }
  Rat pc;
  bool hasP = true;
  if (pconstant(*P, &pc)) {
    st.c = rmul(st.c, pc);
    hasP = false;
  }
  facSort(st.f, st.n);
  bool hasDen = false;
  int nNum = 0;
  for (int i = 0; i < st.n; i++) {
    if (st.f[i].e < 0) hasDen = true;
    if (st.f[i].e > 0) nNum++;
  }
  Rat c = st.c;
  Rat cn = c;
  int64_t cd = 1;
  if (hasDen || (c.d != 1 && !(nNum == 0))) {
    cn = R(c.n);
    cd = c.d;
  }
  int num = -1;
  if (hasP) {
    pscale(*P, cn);
    bool other = nNum > 0 || cd != 1 || hasDen;
    if (P->n >= 2 && other && P->t[0].c.n < 0) {
      pscale(*P, R(-1));
      num = sBin(S::Mul, sInt(-1), sFromPoly(*P));
    } else {
      num = sFromPoly(*P);
    }
  } else if (nNum == 0 || !rone(cn)) {
    num = sNum(cn);
  }
  for (int i = 0; i < st.n; i++)
    if (st.f[i].e > 0) num = mulInto(num, st.f[i].e == 1 ? st.f[i].n : sPow(st.f[i].n, st.f[i].e));
  if (num < 0) num = sInt(1);
  int den = cd != 1 ? sInt(cd) : -1;
  for (int i = 0; i < st.n; i++)
    if (st.f[i].e < 0) den = mulInto(den, st.f[i].e == -1 ? st.f[i].n : sPow(st.f[i].n, -st.f[i].e));
  int r = den < 0 ? num : sBin(S::Div, num, den);
  prelease(pm);
  return failed() ? 0 : r;
}

void collectRaw(Prod& st, int n, int e) {
  if (failed()) return;
  const SNode s = g_sn[n];
  switch (s.op) {
    case S::Mul:
      collectRaw(st, s.a, e);
      collectRaw(st, s.b, e);
      return;
    case S::Div:
      collectRaw(st, s.a, e);
      collectRaw(st, s.b, -e);
      return;
    case S::Pow: {
      int k = e * s.k;
      if (k > 120 || k < -120) {
        fail("Exposant trop grand");
        return;
      }
      collectRaw(st, s.a, k);
      return;
    }
    default: addFac(st, simp(n), e); return;
  }
}

int simpProduct(int n) {
  int am = s_arTop;
  Prod st;
  int r = 0;
  if (prodBegin(st, 12, false, false)) {
    collectRaw(st, n, 1);
    r = finalize(st);
  }
  s_arTop = am;
  return r;
}

int expSimp(int u) {
  int am = s_arTop;
  Prod st;
  int r = 0;
  if (prodBegin(st, 6, false, false)) {
    expInto(st, u);
    r = finalize(st);
  }
  s_arTop = am;
  return r;
}

int lnSimp(int u) {
  Rat r;
  if (sIsNum(u, &r)) {
    if (r.n <= 0) {
      fail("ln : nombre strictement positif attendu");
      return 0;
    }
    if (rone(r)) return sInt(0);
    if (r.n == 1) return sBin(S::Mul, sInt(-1), sUn(S::Ln, sInt(r.d)));
    return sUn(S::Ln, u);
  }
  if (sop(u) == S::Exp) return sa(u);
  return sUn(S::Ln, u);
}

int sqrtSimp(int u) {
  Rat r;
  if (sIsNum(u, &r)) {
    if (r.n < 0) {
      fail("√ : nombre positif attendu");
      return 0;
    }
    Rat root;
    if (rsquare(r, &root)) return sNum(root);
    Rat coef;
    int64_t rest;
    sqrtSimplify(r, &coef, &rest);
    if (failed()) return 0;
    int am = s_arTop;
    Prod st;
    int res = 0;
    if (prodBegin(st, 4, false, false)) {
      st.c = coef;
      push(st, sUn(S::Sqrt, sInt(rest)), 1, false);
      res = finalize(st);
    }
    s_arTop = am;
    return res;
  }
  if (sop(u) == S::Exp) return simp(sUn(S::Exp, sBin(S::Mul, sNum({1, 2}), sa(u))));
  return sUn(S::Sqrt, u);
}

// Termes d'une somme brute (signes), feuilles simplifiées.
void pushCanon(Fac* terms, int& nt, int t, int sign) {
  while (!failed() && sop(t) == S::Add) {
    pushCanon(terms, nt, sb(t), sign);
    t = sa(t);
  }
  if (nt >= kMaxTermList) {
    fail(kErrComplex);
    return;
  }
  terms[nt++] = {(int16_t)t, (int16_t)sign, 0};
}

void walkSum(int n, int sign, Fac* terms, int& nt) {
  while (!failed()) {
    S op = sop(n);
    if (op == S::Add) {
      walkSum(sb(n), sign, terms, nt);
      n = sa(n);
    } else if (op == S::Sub) {
      walkSum(sb(n), -sign, terms, nt);
      n = sa(n);
    } else if (op == S::Neg) {
      sign = -sign;
      n = sa(n);
    } else {
      pushCanon(terms, nt, simp(n), sign);
      return;
    }
  }
}

bool keyEq(const Group& g, const Fac* key, int nk) {
  if (g.nk != nk) return false;
  for (int i = 0; i < nk; i++)
    if (g.key[i].poly != key[i].poly || g.key[i].e != key[i].e || !sSame(g.key[i].n, key[i].n)) return false;
  return true;
}

bool hasAtoms(const Group& g) {
  for (int i = 0; i < g.nk; i++)
    if (!g.key[i].poly) return true;
  return false;
}

// Ordre des termes d'une somme : e^(2x) avant e^x (ordre décroissant).
int keyCmp(const Group& a, const Group& b) {
  int n = a.nk < b.nk ? a.nk : b.nk;
  for (int i = 0; i < n; i++) {
    int c = facCmp(a.key[i], b.key[i]);
    if (c) return -c;
  }
  return a.nk - b.nk;
}

int buildGroup(Group& g) {
  int am = s_arTop;
  Prod st;
  int r = 0;
  if (prodBegin(st, kKeyMax + 4, true, false)) {
    st.P = g.P;
    for (int i = 0; i < g.nk; i++) st.f[st.n++] = g.key[i];
    r = finalize(st);
  }
  s_arTop = am;
  return r;
}

int simpSum(int n) {
  int am = s_arTop, gm = s_groupTop, pm = pmark();
  Fac* terms = arAlloc(kMaxTermList);
  if (!terms) return 0;
  int nt = 0;
  walkSum(n, 1, terms, nt);
  Group* g = s_groups + s_groupTop;
  int ng = 0;
  for (int i = 0; i < nt && !failed(); i++) {
    int t = terms[i].n, sign = terms[i].e;
    int am2 = s_arTop;
    Prod st;
    if (!prodBegin(st, 10, true, true)) break;
    addFac(st, t, 1);
    if (st.zero || failed()) {
      s_arTop = am2;
      continue;
    }
    int pm2 = pmark();
    Poly* P = palloc();
    pconst(*P, rmul(st.c, R(sign)));
    Fac key[kKeyMax];
    int nk = 0;
    for (int j = 0; j < st.n && !failed(); j++) {
      Fac& f = st.f[j];
      if (f.e == 0) continue;
      if (f.poly && f.e > 0) {
        pmulBase(*P, f.n, f.e);
        continue;
      }
      if (nk >= kKeyMax) {
        fail(kErrComplex);
        break;
      }
      key[nk++] = f;
    }
    s_arTop = am2;
    if (failed()) break;
    facSort(key, nk);
    // Somme non polynomiale en facteur (seule) : on distribue.
    if (nk == 1 && !key[0].poly && key[0].e == 1 && sop(key[0].n) == S::Add) {
      int coef = sFromPoly(*P);
      prelease(pm2);
      int u = key[0].n;
      while (!failed()) {
        int last = sop(u) == S::Add ? sb(u) : u;
        pushCanon(terms, nt, simp(sBin(S::Mul, coef, last)), 1);
        if (sop(u) != S::Add) break;
        u = sa(u);
      }
      continue;
    }
    int found = -1;
    for (int k = 0; k < ng; k++)
      if (keyEq(g[k], key, nk)) found = k;
    if (found >= 0) {
      paddScaled(*g[found].P, *P, R(1));
      prelease(pm2);
      continue;
    }
    if (s_groupTop >= kGroupPool) {
      fail(kErrComplex);
      break;
    }
    Group& ng0 = g[ng++];
    s_groupTop++;
    ng0.P = P;
    ng0.nk = nk;
    for (int k = 0; k < nk; k++) ng0.key[k] = key[k];
  }
  int result = 0;
  if (!failed()) {
    // Groupes nuls.
    int k = 0;
    for (int i = 0; i < ng; i++)
      if (!pisZero(*g[i].P)) g[k++] = g[i];
    ng = k;
    // Dénominateurs communs.
    Fac L[8];
    int nl = 0;
    for (int i = 0; i < ng && !failed(); i++)
      for (int j = 0; j < g[i].nk; j++) {
        const Fac& f = g[i].key[j];
        if (f.e >= 0) continue;
        int at = -1;
        for (int q = 0; q < nl; q++)
          if (L[q].poly == f.poly && sSame(L[q].n, f.n)) at = q;
        if (at >= 0) {
          if (f.e < L[at].e) L[at].e = f.e;
        } else if (nl < 8) {
          L[nl++] = f;
        } else {
          fail(kErrComplex);
        }
      }
    if (failed()) {
    } else if (ng == 0) {
      result = sInt(0);
    } else if (g_simpMerge && nl > 0 && ng >= 2) {
      int numSum = -1;
      for (int i = 0; i < ng && !failed(); i++) {
        int t = sFromPoly(*g[i].P);
        for (int j = 0; j < g[i].nk; j++)
          if (g[i].key[j].e > 0) t = sBin(S::Mul, t, sPow(g[i].key[j].n, g[i].key[j].e));
        for (int q = 0; q < nl; q++) {
          int ge = 0;
          for (int j = 0; j < g[i].nk; j++)
            if (g[i].key[j].e < 0 && g[i].key[j].poly == L[q].poly && sSame(g[i].key[j].n, L[q].n)) ge = g[i].key[j].e;
          if (ge - L[q].e > 0) t = sBin(S::Mul, t, sPow(L[q].n, ge - L[q].e));
        }
        numSum = numSum < 0 ? t : sBin(S::Add, numSum, t);
      }
      int den = -1;
      for (int q = 0; q < nl; q++) den = mulInto(den, sPow(L[q].n, -L[q].e));
      result = simp(sBin(S::Div, numSum, den));
    } else {
      // Ordre : termes avec facteurs (e^…, ln…), puis partie polynomiale.
      for (int i = 1; i < ng; i++)
        for (int j = i; j > 0; j--) {
          bool aa = hasAtoms(g[j - 1]), ba = hasAtoms(g[j]);
          bool swap = (!aa && ba) || (aa == ba && keyCmp(g[j - 1], g[j]) > 0);
          if (!swap) break;
          Group t = g[j];
          g[j] = g[j - 1];
          g[j - 1] = t;
        }
      int16_t built[kGroupPool];
      for (int i = 0; i < ng && !failed(); i++) built[i] = (int16_t)buildGroup(g[i]);
      // Pas de signe - en tête si un terme positif peut passer devant.
      if (!failed() && ng >= 2 && sLeadNeg(built[0]) && !sLeadNeg(built[ng - 1])) {
        int16_t t = built[ng - 1];
        for (int i = ng - 1; i > 0; i--) built[i] = built[i - 1];
        built[0] = t;
      }
      int sum = -1;
      for (int i = 0; i < ng && !failed(); i++) sum = sum < 0 ? built[i] : sBin(S::Add, sum, built[i]);
      result = sum < 0 ? sInt(0) : sum;
    }
  }
  s_groupTop = gm;
  s_arTop = am;
  prelease(pm);
  return failed() ? 0 : result;
}

}  // namespace

int simp(int n) {
  if (failed()) return 0;
  if (s_depth == 0) {
    s_arTop = 0;
    s_groupTop = 0;
  }
  if (++s_depth > kMaxSimpDepth) {
    fail(kErrComplex);
    s_depth--;
    return 0;
  }
  if (s_depth > g_simpDepthPeak) g_simpDepthPeak = s_depth;
  const SNode s = g_sn[n];
  int r = n;
  switch (s.op) {
    case S::Num:
    case S::X:
    case S::Y:
    case S::Yp: break;
    case S::Add:
    case S::Sub:
    case S::Neg: r = simpSum(n); break;
    case S::Mul:
    case S::Div:
    case S::Pow: r = simpProduct(n); break;
    case S::Exp: r = expSimp(simp(s.a)); break;
    case S::Ln: r = lnSimp(simp(s.a)); break;
    case S::Sqrt: r = sqrtSimp(simp(s.a)); break;
    case S::Sin:
    case S::Cos: {
      int u = simp(s.a);
      if (sIsZero(u))
        r = sInt(s.op == S::Sin ? 0 : 1);
      else
        r = sUn(s.op, u);
      break;
    }
  }
  s_depth--;
  return failed() ? 0 : r;
}

bool sSplit(int term, Parts& out, bool expandAll) {
  out.c = R(0);
  out.n = 0;
  out.P = palloc();
  pconst(*out.P, R(1));
  int am = s_arTop;
  Prod st;
  if (!prodBegin(st, Parts::kMax, true, expandAll)) return false;
  addFac(st, term, 1);
  bool ok = !failed();
  if (ok && !st.zero) {
    out.c = st.c;
    for (int i = 0; i < st.n && !failed(); i++) {
      Fac& f = st.f[i];
      if (f.e == 0) continue;
      if (f.poly && f.e > 0 && (sop(f.n) == S::X || f.e == 1 || expandAll)) {
        pmulBase(*out.P, f.n, f.e);
        continue;
      }
      out.node[out.n] = f.n;
      out.e[out.n] = (int8_t)f.e;
      out.poly[out.n] = f.poly != 0;
      out.n++;
    }
    Rat pc;
    if (pconstant(*out.P, &pc)) {
      out.c = rmul(out.c, pc);
      pconst(*out.P, R(1));
    }
  }
  s_arTop = am;
  return ok && !failed();
}

int sTerms(int n, int16_t* out, int cap) {
  int k = 0;
  // Chaîne d'Add à gauche : on remonte puis on remet dans l'ordre.
  while (sop(n) == S::Add && k < cap - 1) {
    out[k++] = (int16_t)sb(n);
    n = sa(n);
  }
  if (k < cap) out[k++] = (int16_t)n;
  for (int i = 0; i < k / 2; i++) {
    int16_t t = out[i];
    out[i] = out[k - 1 - i];
    out[k - 1 - i] = t;
  }
  return k;
}

int sPositive(int n) {
  const SNode& s = g_sn[n];
  switch (s.op) {
    case S::Num: {
      Rat r = sRat(n);
      return r.n > 0 ? 1 : (r.n == 0 ? 2 : 0);
    }
    case S::Exp: return 1;
    case S::Sqrt: return 2;
    case S::Pow: {
      int b = sPositive(s.a);
      if (s.k % 2 == 0) return b == 1 ? 1 : 2;
      return b;
    }
    case S::Mul:
    case S::Div: {
      int a = sPositive(s.a), b = sPositive(s.b);
      if (!a || !b) return 0;
      return a == 1 && b == 1 ? 1 : 2;
    }
    case S::Add: {
      if (sIsPoly(n)) {
        int m = pmark();
        Poly* p = palloc();
        int res = 0;
        if (sToPoly(n, *p) && p->n > 0) {
          bool even = true, pos = true;
          for (int i = 0; i < p->n; i++) {
            if (expGet(p->t[i].e, 0) % 2) even = false;
            if (p->t[i].c.n < 0) pos = false;
          }
          if (even && pos) res = pcoef(*p, 0).n > 0 ? 1 : 2;
          if (!res && pdeg(*p) == 2) {
            Rat a, b, c;
            quadCoefs(*p, 0, a, b, c);
            Rat d = rsub(rmul(b, b), rmul(R(4), rmul(a, c)));
            if (a.n > 0 && d.n < 0) res = 1;
            if (a.n > 0 && d.n == 0) res = 2;
          }
        }
        prelease(m);
        return res;
      }
      int a = sPositive(s.a), b = sPositive(s.b);
      if (!a || !b) return 0;
      return a == 1 || b == 1 ? 1 : 2;
    }
    default: return 0;
  }
}

// ---------------------------------------------------------------- dérivée

static int s_dDepth = 0;

static int deriv(int n) {
  if (failed()) return 0;
  if (++s_dDepth > 60) {
    fail(kErrComplex);
    s_dDepth--;
    return 0;
  }
  const SNode s = g_sn[n];
  int r = 0;
  if (!sHasX(n)) {
    r = sInt(0);
  } else {
    switch (s.op) {
      case S::X: r = sInt(1); break;
      case S::Add:
      case S::Sub: {
        int a = deriv(s.a);
        r = sBin(s.op, a, deriv(s.b));
        break;
      }
      case S::Neg: r = sUn(S::Neg, deriv(s.a)); break;
      case S::Mul:
        if (!sHasX(s.a)) {
          r = sBin(S::Mul, s.a, deriv(s.b));
        } else if (!sHasX(s.b)) {
          r = sBin(S::Mul, deriv(s.a), s.b);
        } else {
          int da = deriv(s.a);
          int db = deriv(s.b);
          r = sBin(S::Add, sBin(S::Mul, da, s.b), sBin(S::Mul, s.a, db));
        }
        break;
      case S::Div:
        if (!sHasX(s.b)) {
          r = sBin(S::Div, deriv(s.a), s.b);
        } else if (!sHasX(s.a)) {
          r = sUn(S::Neg, sBin(S::Div, sBin(S::Mul, s.a, deriv(s.b)), sPow(s.b, 2)));
        } else {
          int da = deriv(s.a);
          int db = deriv(s.b);
          r = sBin(S::Div, sBin(S::Sub, sBin(S::Mul, da, s.b), sBin(S::Mul, s.a, db)), sPow(s.b, 2));
        }
        break;
      case S::Pow:
        r = sBin(S::Mul, sBin(S::Mul, sInt(s.k), deriv(s.a)), sPow(s.a, s.k - 1));
        break;
      case S::Exp: r = sBin(S::Mul, deriv(s.a), n); break;
      case S::Ln: r = sBin(S::Div, deriv(s.a), s.a); break;
      case S::Sqrt: r = sBin(S::Div, deriv(s.a), sBin(S::Mul, sInt(2), n)); break;
      case S::Sin: r = sBin(S::Mul, deriv(s.a), sUn(S::Cos, s.a)); break;
      case S::Cos: r = sUn(S::Neg, sBin(S::Mul, deriv(s.a), sUn(S::Sin, s.a))); break;
      default: r = sInt(0); break;
    }
  }
  s_dDepth--;
  return r;
}

int sDeriv(int n) {
  s_dDepth = 0;
  return deriv(n);
}

int sDerivSimp(int n) {
  if (sIsPoly(n)) {
    int m = pmark();
    Poly* p = palloc();
    Poly* d = palloc();
    int r = 0;
    if (sToPoly(n, *p)) {
      pderiv(*d, *p);
      r = sFromPoly(*d);
    }
    prelease(m);
    return failed() ? 0 : r;
  }
  return simp(sDeriv(n));
}

}  // namespace lw::math
