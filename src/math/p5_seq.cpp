// Phase 5 : suites numériques.
// - u(n+1) = a·u(n) + b : arithmétique, géométrique, arithmético-géométrique
//   (suite auxiliaire v(n) = u(n) - ℓ), forme explicite, termes, sens de
//   variation, limite ; seuil ; sommes de termes consécutifs.
// - u(n) = f(n) : termes, sens de variation (signe de u(n+1) - u(n)), limite.
// - seq(f(n), n, a, b) : liste de termes.
#include <string.h>

#include "math/p3_common.h"
#include "math/p5_common.h"

namespace lw::math::p5 {

namespace {

// Remplace la lettre `var` isolée par x (hors noms de fonctions).
bool letterToX(const char* src, int len, char var, char* out, int cap) {
  static const char* const kWords[] = {"sqrt", "exp", "ln", "sin", "cos", "tan", "pi"};
  int n = 0;
  for (int i = 0; i < len;) {
    if (n >= cap - 2) {
      fail("Saisie trop longue");
      return false;
    }
    char c = src[i];
    bool word = false;
    for (const char* w : kWords) {
      int l = (int)strlen(w);
      if (i + l <= len && strncmp(src + i, w, (size_t)l) == 0) {
        if (n + l >= cap - 2) {
          fail("Saisie trop longue");
          return false;
        }
        memcpy(out + n, w, (size_t)l);
        n += l;
        i += l;
        word = true;
        break;
      }
    }
    if (word) continue;
    if (c == 'x' && var != 'x') {
      fail("La variable de la suite est n (pas de x)");
      return false;
    }
    out[n++] = c == var ? 'x' : c;
    i++;
  }
  out[n] = 0;
  return true;
}

// x → n dans un texte affiché.
void xToN(char* s) {
  for (; *s; s++)
    if (*s == 'x') *s = 'n';
}

struct Rec {
  char name;
  bool explicitForm;
  Rat a, b;     // u(n+1) = a u(n) + b
  int64_t n0;   // premier indice
  Rat u0;       // u(n0)
  int f;        // forme explicite : arbre en x (= n)
};

// « u(k)=c » ; renvoie false (erreur) si mal formé.
bool parseInit(const Args& a, int i, Rec& r) {
  const char* s = argStr(a, i);
  if (s[0] != r.name || s[1] != '(') {
    static char msg[64];
    Str m;
    m.init(msg, sizeof msg);
    m.s("Premier terme attendu : ").c(r.name).s("(0)=valeur");
    fail(msg);
    return false;
  }
  p3::Cur c = {s, 2};
  int64_t k;
  if (!p3::readInt(c, k) || !c.eat(')') || !c.eat('=') || k > 1000) {
    if (!failed()) fail("Premier terme : u(0)=valeur ou u(1)=valeur");
    g_error = g_error ? g_error : nullptr;
    return false;
  }
  if (!p3::parseRat(c, r.u0) || !c.end()) {
    g_error = nullptr;
    fail("Premier terme : valeur rationnelle attendue");
    return false;
  }
  r.n0 = k;
  return true;
}

bool parseDef(const Args& a, Rec& r) {
  const char* s = argStr(a, 0);
  char name = s[0];
  if (!(name >= 'a' && name <= 'z') || name == 'n' || name == 'x' || s[1] != '(') {
    fail("Définition attendue : u(n+1)=… ou u(n)=…");
    return false;
  }
  r.name = name;
  const char* eq = strchr(s, '=');
  if (!eq) {
    fail("Définition attendue : u(n+1)=… ou u(n)=…");
    return false;
  }
  char lhs[16];
  int ll = 0;
  for (const char* p = s; p < eq && ll < 15; p++)
    if (*p != ' ') lhs[ll++] = *p;
  lhs[ll] = 0;
  const char* rhs = eq + 1;
  static char buf[2 * kInputCapacity];
  if (strcmp(lhs + 1, "(n)") == 0) {
    r.explicitForm = true;
    // u(n) = f(n)
    for (const char* p = rhs; *p; p++)
      if (*p == name && p[1] == '(') {
        fail("Forme explicite : f(n) ne doit pas contenir u");
        return false;
      }
    if (!letterToX(rhs, (int)strlen(rhs), 'n', buf, sizeof buf)) return false;
    SExpr e;
    if (!sParseField("f(n)", buf, e, 0)) return false;
    r.f = e.root;
    return true;
  }
  if (strcmp(lhs + 1, "(n+1)") != 0) {
    fail("Définition attendue : u(n+1)=… ou u(n)=…");
    return false;
  }
  r.explicitForm = false;
  // u(n) → lettre seule
  int n = 0;
  char pat[5] = {name, '(', 'n', ')', 0};
  for (const char* p = rhs; *p && n < (int)sizeof buf - 2;) {
    if (strncmp(p, pat, 4) == 0) {
      buf[n++] = name;
      p += 4;
    } else {
      if (*p == 'n') {
        fail("u(n+1) = a·u(n) + b seulement (a, b constantes)");
        return false;
      }
      buf[n++] = *p++;
    }
  }
  buf[n] = 0;
  LinVars v;
  v.n = 0;
  v.index(name, true);
  LinX L;
  if (!parseLin(buf, n, L, v)) {
    if (g_error && strstr(g_error, "linéaire")) {
      g_error = nullptr;
      fail("u(n+1) = a·u(n) + b seulement (a, b constantes)");
    }
    return false;
  }
  if (v.n > 1) {
    fail("Une seule lettre : u(n) (a, b constantes)");
    return false;
  }
  r.a = L.k[0];
  r.b = L.c;
  return true;
}

// « u(n) » écrit avec le nom de la suite.
void putU(Str& s, char name, const char* idx) { s.c(name).c('(').s(idx).c(')'); }

// Nombre en saisie : 0.5, (1/3), 3, (-2).
void putValIn(Str& s, Rat r, bool paren) {
  bool dec = r.d != 1 && isDecimalExact(r, 6);
  bool p = paren && (r.n < 0 || (r.d != 1 && !dec));
  if (p) s.c('(');
  if (dec) {
    Line t;
    putDecimal(t, r, 6, 6);
    for (int i = 0; t.b[i]; i++) s.c(t.b[i] == ',' ? '.' : t.b[i]);
  } else {
    putRatIn(s, r);
  }
  if (p) s.c(')');
}

// Exposant « n », « n - 1 », « n + 2 ».
void putExpN(Str& s, int64_t n0, bool input) {
  if (n0 == 0) {
    s.c('n');
    return;
  }
  s.c('(');
  s.c('n').s(input ? (n0 > 0 ? "-" : "+") : (n0 > 0 ? " - " : " + ")).i(n0 > 0 ? n0 : -n0);
  s.c(')');
}

// u(k) exact si possible (sinon *ok = false et valeur décimale).
Rat termRec(const Rec& r, int64_t k, double* dv, bool* exact) {
  Rat u = r.u0;
  double d = rdouble(u);
  bool ex = true;
  for (int64_t i = r.n0; i < k; i++) {
    if (ex) {
      Attempt at;
      at.begin();
      Rat nu = radd(rmul(r.a, u), r.b);
      if (at.end()) ex = false;
      else u = nu;
    }
    d = rdouble(r.a) * d + rdouble(r.b);
  }
  if (dv) *dv = ex ? rdouble(u) : d;
  if (exact) *exact = ex;
  return u;
}

void putTerm(Str& s, Rat v, bool exact, double d) {
  if (exact)
    putVal(s, v);
  else {
    s.s("≈ ");
    putApprox(s, d);
  }
}

// Valeur exacte (texte) de f(k) pour une forme explicite.
void explicitTerm(int f, int64_t k, char* dst, int size, double* dv) {
  int m = smark();
  int v = simp(sSubst(f, sInt(k)));
  Attempt at;
  at.begin();
  if (!failed()) {
    sPutShort(dst, size, v);
    if (dv && !sValue(v, dv)) *dv = 0;
  }
  if (at.end()) {
    Str s;
    s.init(dst, size);
    s.s("?");
  }
  srelease(m);
}

// ------------------------------------------------ récurrence affine

void studyRec(Rec& r) {
  char nm[2] = {r.name, 0};
  emit(Kind::Title, "Suite définie par récurrence");
  {
    Line l;
    putU(l, r.name, "n+1");
    l.s(" = ");
    LinX x;
    x.c = r.b;
    x.k[0] = r.a;
    for (int i = 1; i < kLinVars; i++) x.k[i] = R(0);
    LinVars v;
    v.n = 0;
    v.index(r.name, true);
    Line body;
    putLinX(body, x, v, true);
    // « 0,5u + 3 » → « 0,5u(n) + 3 »
    for (int i = 0; body.b[i]; i++) {
      l.c(body.b[i]);
      if (body.b[i] == r.name) l.s("(n)");
    }
    l.s(" ; ");
    char idx[8];
    Str is;
    is.init(idx, sizeof idx);
    is.i(r.n0);
    putU(l, r.name, idx);
    l.s(" = ");
    putVal(l, r.u0);
    emit(Kind::Step, l);
  }
  Rat a = r.a, b = r.b;
  bool arith = rone(a);
  bool geo = !arith && b.n == 0;
  Rat ell = R(0), v0 = r.u0;  // u(n) = ℓ + v0·a^(n-n0)
  Line expl;                   // forme explicite (affichage)
  Str& an = answerStr();
  an.init(an.b, an.cap);
  if (arith) {
    Line l;
    putU(l, r.name, "n+1");
    l.s(" - ");
    putU(l, r.name, "n");
    l.s(" = ");
    putVal(l, b);
    l.s(" : suite arithmétique de raison r = ");
    putVal(l, b);
    emit(Kind::Result, l);
    emit(Kind::Note, "Suite arithmétique : u(n) = u(p) + (n - p)r");
    putU(expl, r.name, "n");
    expl.s(" = ");
    // u0 + (n - n0) b = (u0 - n0 b) + b n
    Rat c = rsub(r.u0, rmul(R(r.n0), b));
    Rat cf[2] = {c, b};
    RPoly p;
    p.deg = 1;
    p.c[0] = cf[0];
    p.c[1] = cf[1];
    rpNorm(p);
    Line t;
    rpPut(t, p, 'n');
    expl.s(t.b);
    rpPutIn(an, p, 'n');
  } else {
    if (geo) {
      Line l;
      putU(l, r.name, "n+1");
      l.s(" = ");
      putVal(l, a);
      l.s(" × ");
      putU(l, r.name, "n");
      l.s(" : suite géométrique de raison q = ");
      putVal(l, a);
      emit(Kind::Result, l);
      emit(Kind::Note, "Suite géométrique : u(n) = u(p) × q^(n - p)");
    } else {
      emit(Kind::Note, "Suite arithmético-géométrique : on cherche le point fixe ℓ = aℓ + b");
      ell = rdiv(b, rsub(R(1), a));
      v0 = rsub(r.u0, ell);
      if (failed()) return;
      Line l;
      l.s("ℓ = ");
      putVal(l, a);
      l.s("ℓ + ");
      putValP(l, b);
      l.s(" ⇔ ℓ = ");
      putValP(l, b);
      l.s("/(1 - ");
      putValP(l, a);
      l.s(") = ");
      putVal(l, ell);
      emit(Kind::Step, l);
      Line v;
      v.s("Suite auxiliaire : v(n) = ");
      putU(v, r.name, "n");
      v.s(ell.n < 0 ? " + " : " - ");
      putVal(v, rabs(ell));
      emit(Kind::Step, v);
      Line w;
      w.s("v(n+1) = ");
      putVal(w, a);
      w.s(nm).s("(n) + ");
      putValP(w, b);
      w.s(ell.n < 0 ? " + " : " - ");
      putVal(w, rabs(ell));
      w.s(" = ");
      putVal(w, a);
      w.s("(").s(nm).s("(n)").s(ell.n < 0 ? " + " : " - ");
      putVal(w, rabs(ell));
      w.s(") = ");
      putVal(w, a);
      w.s(" v(n)");
      emit(Kind::Step, w);
      Line g;
      g.s("v est géométrique de raison ");
      putVal(g, a);
      g.s(" et de premier terme v(").i(r.n0).s(") = ");
      putVal(g, v0);
      emit(Kind::Result, g);
      Line h;
      h.s("v(n) = ");
      putValP(h, v0);
      h.s(" × ");
      putValP(h, a);
      h.c('^');
      putExpN(h, r.n0, false);
      h.s(" donc ");
      putU(h, r.name, "n");
      h.s(" = v(n) ");
      h.s(ell.n < 0 ? "- " : "+ ");
      putVal(h, rabs(ell));
      emit(Kind::Step, h);
    }
    // Forme explicite : ℓ + v0 a^(n - n0)
    putU(expl, r.name, "n");
    expl.s(" = ");
    bool first = true;
    if (ell.n) {
      putVal(expl, ell);
      first = false;
    }
    if (v0.n) {
      if (!first) expl.s(v0.n < 0 ? " - " : " + ");
      else if (v0.n < 0) expl.c('-');
      Rat av = rabs(v0);
      if (!rone(av)) {
        putValP(expl, av);
        expl.s(" × ");
      }
      putValP(expl, a);
      expl.c('^');
      putExpN(expl, r.n0, false);
    } else if (first) {
      expl.c('0');
    }
    // Saisie
    first = true;
    if (ell.n) {
      putValIn(an, ell, false);
      first = false;
    }
    if (v0.n) {
      if (!first || v0.n < 0) an.c(v0.n < 0 ? '-' : '+');
      Rat av = rabs(v0);
      if (!rone(av)) {
        putValIn(an, av, true);
        an.c('*');
      }
      putValIn(an, a, true);
      an.c('^');
      putExpN(an, r.n0, true);
    } else if (first) {
      an.c('0');
    }
  }
  emit(Kind::Result, expl);
  // Premiers termes.
  {
    p3::Packer pk;
    pk.begin(Kind::Step);
    for (int64_t k = r.n0; k < r.n0 + 6; k++) {
      char t[48];
      Str s;
      s.init(t, sizeof t);
      double d;
      bool ex;
      Rat v = termRec(r, k, &d, &ex);
      char idx[8];
      Str is;
      is.init(idx, sizeof idx);
      is.i(k);
      putU(s, r.name, idx);
      s.s(" = ");
      putTerm(s, v, ex, d);
      pk.add(t);
    }
    pk.flush();
  }
  // Sens de variation.
  {
    Line l;
    int dir = 0;  // 1 croissante, -1 décroissante, 0 constante, 2 non monotone
    if (arith) {
      dir = rsign(b);
      l.s("r = ");
      putVal(l, b);
      l.s(dir > 0 ? " > 0" : (dir < 0 ? " < 0" : " = 0"));
    } else if (v0.n == 0 || rone(a) || a.n == 0) {
      dir = 0;
      if (a.n == 0 && v0.n) dir = 3;
      l.s(v0.n == 0 ? "u(n) = ℓ pour tout n" : "q = 0 : suite constante à partir du rang suivant");
    } else if (a.n < 0) {
      dir = 2;
      l.s("q < 0 : les termes changent de signe autour de ℓ");
    } else {
      // u(n+1) - u(n) = v0 a^(n-n0) (a - 1)
      int s = rsign(v0) * rsign(rsub(a, R(1)));
      dir = s;
      putU(l, r.name, "n+1");
      l.s(" - ");
      putU(l, r.name, "n");
      l.s(" = ");
      putValP(l, v0);
      l.s(" × ");
      putValP(l, a);
      l.c('^');
      putExpN(l, r.n0, false);
      l.s(" × (");
      putVal(l, a);
      l.s(" - 1)");
      l.s(s > 0 ? " > 0" : " < 0");
    }
    emit(Kind::Step, l);
    Line res;
    res.s(nm);
    res.s(dir == 1 ? " est strictement croissante"
                   : (dir == -1 ? " est strictement décroissante"
                                : (dir == 2 ? " n'est pas monotone"
                                            : (dir == 3 ? " est constante à partir du rang n₀ + 1" : " est constante"))));
    emit(Kind::Result, res);
  }
  // Limite.
  {
    Line l;
    l.s("lim ");
    putU(l, r.name, "n");
    l.s(" = ");
    bool ok = true;
    if (arith) {
      if (b.n == 0)
        putVal(l, r.u0);
      else
        l.s(b.n > 0 ? "+∞" : "-∞");
    } else if (v0.n == 0 || a.n == 0) {
      putVal(l, a.n == 0 ? b : ell);
    } else {
      Rat aa = rabs(a);
      int c = rcmp(aa, R(1));
      if (c < 0) {
        Line n;
        n.s("-1 < ");
        putVal(n, a);
        n.s(" < 1 donc ");
        putValP(n, a);
        n.s("^n → 0");
        emit(Kind::Step, n);
        putVal(l, ell);
      } else if (a.n > 0 && c > 0) {
        Line n;
        putVal(n, a);
        n.s(" > 1 donc ");
        putValP(n, a);
        n.s("^n → +∞");
        emit(Kind::Step, n);
        l.s(v0.n > 0 ? "+∞" : "-∞");
      } else if (c == 0 && a.n > 0) {
        putVal(l, r.u0);
      } else {
        ok = false;
      }
    }
    if (ok) {
      emit(Kind::Result, l);
    } else {
      emit(Kind::Result, "q ≤ -1 : la suite n'a pas de limite");
    }
  }
}

// ------------------------------------------------ forme explicite

void studyExplicit(Rec& r) {
  emit(Kind::Title, "Suite définie explicitement");
  {
    Line l, f;
    putU(l, r.name, "n");
    l.s(" = ");
    sPut(f, r.f);
    xToN(f.b);
    l.s(f.b);
    emit(Kind::Step, l);
  }
  {
    p3::Packer pk;
    pk.begin(Kind::Step);
    for (int64_t k = r.n0; k < r.n0 + 6 && !failed(); k++) {
      char t[48], v[24];
      explicitTerm(r.f, k, v, sizeof v, nullptr);
      Str s;
      s.init(t, sizeof t);
      char idx[8];
      Str is;
      is.init(idx, sizeof idx);
      is.i(k);
      putU(s, r.name, idx);
      s.s(" = ").s(v);
      pk.add(t);
    }
    pk.flush();
  }
  if (failed()) return;
  // Sens de variation : signe de u(n+1) - u(n).
  int d = simp(sBin(S::Sub, sSubst(r.f, sBin(S::Add, sLeaf(S::X), sInt(1))), r.f));
  if (failed()) return;
  {
    Line l, t;
    putU(l, r.name, "n+1");
    l.s(" - ");
    putU(l, r.name, "n");
    l.s(" = ");
    sPut(t, d);
    xToN(t.b);
    l.s(t.b);
    emit(Kind::Step, l);
  }
  int sign = 0;
  bool proven = false;
  Rat cst;
  if (sConst(d, &cst)) {
    sign = rsign(cst);
    proven = true;
  } else {
    RFrac fr;
    Attempt at;
    at.begin();
    bool ok = symToFrac(d, fr);
    if (at.end()) ok = false;
    if (ok) {
      // Valeurs critiques réelles < n0 ? (racines rationnelles et du 2nd degré)
      double maxRoot = -1e300;
      bool all = true;
      for (int part = 0; part < 2 && all; part++) {
        const RPoly& P = part ? fr.d : fr.n;
        Rat rt[6];
        int m[6];
        RPoly rest;
        int k = rpRationalRoots(P, rt, m, 6, rest);
        for (int i = 0; i < k; i++)
          if (rdouble(rt[i]) > maxRoot) maxRoot = rdouble(rt[i]);
        if (rest.deg == 2) {
          Quad q;
          quadCompute(rest.c[2], rest.c[1], rest.c[0], q);
          for (int i = 0; i < q.count; i++)
            if (q.r[i].v > maxRoot) maxRoot = q.r[i].v;
        } else if (rest.deg > 2) {
          all = false;
        }
      }
      if (all && maxRoot < (double)r.n0) {
        double v = rpEvalD(fr.n, (double)r.n0) / rpEvalD(fr.d, (double)r.n0);
        sign = v > 0 ? 1 : (v < 0 ? -1 : 0);
        proven = true;
      }
    }
    if (!proven && sPositive(d) == 1) {
      sign = 1;
      proven = true;
    }
    if (!proven) {
      // Contrôle numérique sur les premiers termes.
      int s0 = 0;
      bool mono = true;
      for (int64_t k = r.n0; k < r.n0 + 500; k++) {
        double v;
        if (!sEval(d, (double)k, &v)) {
          mono = false;
          break;
        }
        int s = v > 1e-12 ? 1 : (v < -1e-12 ? -1 : 0);
        if (s0 == 0) s0 = s;
        if (s != s0 && s != 0) mono = false;
      }
      sign = mono ? s0 : 2;
    }
  }
  {
    Line l;
    if (sign == 2) {
      l.s("Le signe de u(n+1) - u(n) change : suite non monotone");
    } else {
      l.s(sign > 0 ? "u(n+1) - u(n) > 0" : (sign < 0 ? "u(n+1) - u(n) < 0" : "u(n+1) - u(n) = 0"));
      l.s(" pour n ≥ ").i(r.n0);
      if (!proven) l.s(" (vérifié sur 500 termes)");
    }
    emit(Kind::Step, l);
    Line res;
    res.c(r.name);
    res.s(sign == 1 ? " est strictement croissante"
                    : (sign == -1 ? " est strictement décroissante" : (sign == 0 ? " est constante" : " n'est pas monotone")));
    emit(Kind::Result, res);
  }
  // Limite (outil Limites, x → +∞).
  LVal lim = limitOf(r.f, LDir::PInf, -1, 0, true);
  if (failed()) {
    g_error = nullptr;
    emit(Kind::Note, "Limite non déterminée par ces méthodes");
    return;
  }
  Line l;
  l.s("lim ");
  putU(l, r.name, "n");
  l.s(" = ");
  if (lim.kind == LKind::Undef) {
    emit(Kind::Note, "Limite non déterminée par ces méthodes");
    return;
  }
  Line v;
  putLimit(v, lim);
  xToN(v.b);
  l.s(v.b);
  emit(Kind::Result, l);
}

}  // namespace

void toolSuite(const Args& a, int mode) {
  Rec r;
  memset(&r, 0, sizeof r);
  if (!parseDef(a, r)) return;
  int next = 1;
  if (!r.explicitForm) {
    if (a.n < 2) {
      fail("Premier terme manquant : suite(u(n+1)=…, u(0)=valeur)");
      return;
    }
    if (!parseInit(a, 1, r)) return;
    next = 2;
  } else {
    r.n0 = 0;
    // u(n)=f(n) : indice de départ facultatif « n0 » (étude) — non utilisé en seuil.
  }
  if (mode == 0) {
    if (a.n > next) {
      fail("suite : trop d'arguments");
      return;
    }
    if (r.explicitForm)
      studyExplicit(r);
    else
      studyRec(r);
    return;
  }
  if (a.n != next + 1) {
    fail(mode == 1 ? "seuil : donner le seuil A en dernier argument" : "somme : donner le dernier indice N");
    return;
  }
  const char* last = argStr(a, next);
  if (mode == 1) {
    // Seuil : plus petit n tel que u(n) > A (ou < A).
    bool less = false;
    if (last[0] == '<' || last[0] == '>') {
      less = last[0] == '<';
      last++;
    }
    Rat A;
    Args t;
    t.n = 1;
    t.p[0] = last;
    t.len[0] = (int)strlen(last);
    if (!argRat(t, 0, A, "Seuil A")) return;
    emit(Kind::Title, "Seuil");
    {
      Line l;
      l.s("On cherche le plus petit n tel que ").c(r.name).s("(n) ").s(less ? "< " : "> ");
      putVal(l, A);
      emit(Kind::Step, l);
      emit(Kind::Note, less ? "Algorithme : tant que u ≥ A, n ← n + 1 et on calcule le terme suivant"
                            : "Algorithme : tant que u ≤ A, n ← n + 1 et on calcule le terme suivant");
    }
    double Ad = rdouble(A);
    double u = r.explicitForm ? 0 : rdouble(r.u0), prev = 0;
    int64_t k = r.n0;
    bool found = false;
    for (int it = 0; it <= 100000; it++, k++) {
      if (r.explicitForm) {
        if (!sEval(r.f, (double)k, &u)) {
          continue;
        }
      } else if (it > 0) {
        u = rdouble(r.a) * u + rdouble(r.b);
      }
      if (u > 1e300 || u < -1e300) break;
      if (less ? u < Ad : u > Ad) {
        found = true;
        break;
      }
      prev = u;
    }
    if (!found) {
      emit(Kind::Result, "Seuil non atteint (100000 termes calculés)");
      if (!r.explicitForm && !rone(r.a)) {
        Rat ell = rdiv(r.b, rsub(R(1), r.a));
        if (!failed() && rcmp(rabs(r.a), R(1)) < 0) {
          Line l;
          l.s("La suite converge vers ℓ = ");
          putVal(l, ell);
          emit(Kind::Note, l);
        }
      }
      return;
    }
    if (k > r.n0) {
      Line l;
      l.c(r.name).c('(').i(k - 1).s(") ≈ ");
      putApprox(l, prev);
      l.s(less ? " ≥ " : " ≤ ");
      putVal(l, A);
      emit(Kind::Step, l);
    }
    Line l;
    l.c(r.name).c('(').i(k).s(") ≈ ");
    putApprox(l, u);
    l.s(less ? " < " : " > ");
    putVal(l, A);
    emit(Kind::Step, l);
    Line res;
    res.s("n = ").i(k);
    emit(Kind::Result, res);
    Str& an = answerStr();
    an.init(an.b, an.cap);
    an.i(k);
    return;
  }
  // Somme u(n0) + … + u(N).
  int64_t N;
  if (!argInt(a, next, N, "N")) return;
  if (N < r.n0 || N - r.n0 > 1000000) {
    fail("N doit être ≥ au premier indice (et pas trop grand)");
    return;
  }
  int64_t m = N - r.n0 + 1;
  emit(Kind::Title, "Somme de termes consécutifs");
  Line head;
  head.s("S = ").c(r.name).c('(').i(r.n0).s(") + … + ").c(r.name).c('(').i(N).s(") : ").i(m).s(" termes");
  emit(Kind::Step, head);
  Str& an = answerStr();
  an.init(an.b, an.cap);
  if (r.explicitForm) {
    if (m > 1000) {
      fail("Forme explicite : 1000 termes au plus");
      return;
    }
    RFrac fr;
    Attempt at;
    at.begin();
    bool rat = symToFrac(r.f, fr);
    if (at.end()) rat = false;
    Rat s = R(0);
    double sd = 0;
    bool exact = rat;
    for (int64_t k = r.n0; k <= N; k++) {
      double v;
      if (!sEval(r.f, (double)k, &v)) {
        fail("Terme non défini");
        return;
      }
      sd += v;
      if (exact) {
        Attempt a2;
        a2.begin();
        Rat d = rpEval(fr.d, R(k));
        if (d.n == 0) {
          a2.end();
          fail("Terme non défini");
          return;
        }
        Rat t = radd(s, rdiv(rpEval(fr.n, R(k)), d));
        if (a2.end())
          exact = false;
        else
          s = t;
      }
    }
    emit(Kind::Note, "Somme calculée terme à terme");
    Line l;
    l.s("S = ");
    if (exact) {
      putRatApprox(l, s);
      putRatIn(an, s);
    } else {
      l.s("≈ ");
      putApprox(l, sd);
    }
    emit(Kind::Result, l);
    return;
  }
  Rat a0 = r.a, b0 = r.b;
  Rat uLast;
  double dLast;
  bool exLast;
  uLast = termRec(r, N, &dLast, &exLast);
  if (rone(a0)) {
    emit(Kind::Note, "Suite arithmétique : S = nombre de termes × (premier + dernier)/2");
    Line l;
    l.s("S = ").i(m).s(" × (");
    putVal(l, r.u0);
    l.s(" + ");
    putValP(l, uLast);
    l.s(")/2");
    emit(Kind::Step, l);
    Rat s = rdiv(rmul(R(m), radd(r.u0, uLast)), R(2));
    if (failed()) return;
    Line res;
    res.s("S = ");
    putRatApprox(res, s);
    emit(Kind::Result, res);
    putRatIn(an, s);
    return;
  }
  Rat ell = b0.n ? rdiv(b0, rsub(R(1), a0)) : R(0);
  Rat v0 = rsub(r.u0, ell);
  // Σ v = v0 (1 - q^m)/(1 - q)
  if (b0.n) {
    emit(Kind::Note, "u(n) = ℓ + v(n) : S = mℓ + (somme des v(n)), v géométrique");
  }
  emit(Kind::Note, "Suite géométrique : S = premier terme × (1 - q^(nombre de termes))/(1 - q)");
  {
    Line l;
    l.s(b0.n ? "Somme des v(n) = " : "S = ");
    putValP(l, v0);
    l.s(" × (1 - ");
    putValP(l, a0);
    l.c('^').i(m).s(")/(1 - ");
    putValP(l, a0);
    l.c(')');
    emit(Kind::Step, l);
  }
  Attempt at;
  at.begin();
  Rat qm = rpow(a0, (int)(m > 1000 ? 1000 : m));
  Rat s = radd(rmul(R(m), ell), rdiv(rmul(v0, rsub(R(1), qm)), rsub(R(1), a0)));
  bool exact = !at.end() && m <= 1000;
  Line res;
  res.s("S = ");
  if (exact) {
    putRatApprox(res, s);
    putRatIn(an, s);
  } else {
    double q = rdouble(a0), p = 1;
    for (int64_t i = 0; i < m; i++) {
      p *= q;
      if (p > 1e300 || p < -1e300) break;
    }
    double sd = (double)m * rdouble(ell) + rdouble(v0) * (1 - p) / (1 - q);
    res.s("≈ ");
    putApprox(res, sd);
  }
  emit(Kind::Result, res);
}

void toolSeq(const Args& a) {
  if (a.len[1] != 1 || a.p[1][0] < 'a' || a.p[1][0] > 'z') {
    fail("seq(f(n), n, a, b) : 2e argument = la variable");
    return;
  }
  char var = a.p[1][0];
  int64_t lo, hi;
  if (!argInt(a, 2, lo, "a") || !argInt(a, 3, hi, "b")) return;
  if (hi < lo || hi - lo > 19) {
    fail("seq : de a à b, 20 termes au plus");
    return;
  }
  static char buf[2 * kInputCapacity];
  if (!letterToX(a.p[0], a.len[0], var, buf, sizeof buf)) return;
  SExpr e;
  if (!sParseField("f(n)", buf, e, 0)) return;
  emit(Kind::Title, "Termes");
  p3::Packer pk;
  pk.begin(Kind::Step);
  Line res;
  res.c('[');
  Str& an = answerStr();
  an.init(an.b, an.cap);
  an.c('[');
  for (int64_t k = lo; k <= hi && !failed(); k++) {
    char v[24], t[40];
    explicitTerm(e.root, k, v, sizeof v, nullptr);
    Str s;
    s.init(t, sizeof t);
    s.c(var == 'x' ? 'u' : 'u').c('(').i(k).s(") = ").s(v);
    pk.add(t);
    if (k > lo) {
      res.s(", ");
      an.c(',');
    }
    res.s(v);
    // saisie : texte converti simple (chiffres, /, -, √)
    for (int i = 0; v[i]; i++) {
      unsigned char c = (unsigned char)v[i];
      if (c == ' ') continue;
      if (c == 0xE2 && (unsigned char)v[i + 1] == 0x88 && (unsigned char)v[i + 2] == 0x9A) {
        an.c(kSqrt);
        i += 2;
      } else if (c == ',') {
        an.c('.');
      } else {
        an.c((char)c);
      }
    }
  }
  pk.flush();
  res.c(']');
  an.c(']');
  emit(Kind::Result, res);
}

}  // namespace lw::math::p5
