// Factoriser : facteur commun visible (parenthèses), facteur numérique ou
// monôme, identités remarquables, discriminant, racine évidente.

#include <string.h>

#include "math/algebra.h"
#include "math/tools.h"

namespace lw::math {

static constexpr int kMaxCommonTerms = 6;
static TermInfo s_terms[kMaxCommonTerms];

// Reste d'un terme une fois le facteur commun retiré : « 2x(x - 1)² ».
static void putRest(Str& s, Rat c, uint32_t mono, const TermInfo& ti, int skip) {
  int left = 0;
  for (int k = 0; k < ti.nb; k++)
    if (k != skip || ti.br[k].exp > 1) left++;
  if (left == 0) {
    putTermAbs(s, c, mono);
    return;
  }
  if (rone(c) && mono == 0) {
  } else if (c.d != 1) {
    s.c('(');
    putTermAbs(s, c, mono);
    s.c(')');
  } else {
    putTermAbs(s, c, mono);
  }
  for (int k = 0; k < ti.nb; k++) {
    int e = ti.br[k].exp - (k == skip ? 1 : 0);
    if (e <= 0) continue;
    s.c('(');
    putPoly(s, *ti.br[k].base);
    s.c(')');
    if (e > 1) putSup(s, e);
  }
}

static bool commonBracket(int root) {
  STerm terms[kMaxSumTerms];
  int nt = flattenSum(root, terms);
  if (failed() || nt < 2 || nt > kMaxCommonTerms) return false;
  int m = pmark();
  Attempt at;
  at.begin();
  for (int t = 0; t < nt && !failed(); t++) analyzeTerm(terms[t].node, s_terms[t]);
  if (at.end()) {
    prelease(m);
    return false;
  }
  int idx[kMaxCommonTerms], sg[kMaxCommonTerms];
  for (int cand = 0; cand < s_terms[0].nb; cand++) {
    const Poly& F = *s_terms[0].br[cand].base;
    idx[0] = cand;
    sg[0] = 1;
    bool ok = true;
    for (int t = 1; t < nt && ok; t++) {
      ok = false;
      for (int k = 0; k < s_terms[t].nb; k++) {
        const Poly& G = *s_terms[t].br[k].base;
        if (pequal(F, G) || popposite(F, G)) {
          idx[t] = k;
          sg[t] = pequal(F, G) ? 1 : -1;
          ok = true;
          break;
        }
      }
    }
    if (!ok) continue;
    for (int t = 1; t < nt; t++)
      if (sg[t] < 0) {
        Line l;
        putPoly(l, *s_terms[t].br[idx[t]].base);
        l.s(" = -(");
        putPoly(l, F);
        l.c(')');
        emit(Kind::Note, l);
        break;
      }
    {
      Line l;
      l.s("Facteur commun : (");
      putPoly(l, F);
      l.c(')');
      emit(Kind::Note, l);
    }
    Line l;
    l.s("A = (");
    putPoly(l, F);
    l.s(")[");
    Poly* Q = palloc();
    for (int t = 0; t < nt && !failed(); t++) {
      const TermInfo& ti = s_terms[t];
      Rat c = rmul(ti.coef, R(terms[t].sign * sg[t]));
      if (t == 0) {
        if (c.n < 0) l.c('-');
      } else {
        l.s(c.n < 0 ? " - " : " + ");
      }
      putRest(l, rabs(c), ti.mono, ti, idx[t]);
      // Valeur du reste.
      int m2 = pmark();
      Poly* r = palloc();
      Poly* tmp = palloc();
      Poly* pw = palloc();
      pmono(*r, c, ti.mono);
      for (int k = 0; k < ti.nb && !failed(); k++) {
        int e = ti.br[k].exp - (k == idx[t] ? 1 : 0);
        if (e <= 0) continue;
        ppow(*pw, *ti.br[k].base, e);
        pmul(*tmp, *r, *pw);
        pcopy(*r, *tmp);
      }
      paddScaled(*Q, *r, R(1));
      prelease(m2);
    }
    l.c(']');
    emit(Kind::Step, l);
    if (failed()) return true;
    Poly* Fc = palloc();
    pcopy(*Fc, F);
    FState& fs = g_fs;
    fsInit(fs, Fc);
    Rat qc;
    if (pconstant(*Q, &qc)) {
      fs.k = qc;
    } else if (Q->n == 1) {
      fs.k = Q->t[0].c;
      fs.mono = Q->t[0].e;
    } else {
      fs.n = 2;
      fs.f[1].p = Q;
      fs.f[1].mult = 1;
      fs.f[1].done = false;
      fs.f[1].txt[0] = 0;
    }
    Line l2;
    l2.s("A = ");
    putFState(l2, fs);
    emit(Kind::Step, l2);
    factorProcess(fs, "A = ", false);
    Line r;
    r.s("A = ");
    putFState(r, fs);
    emit(Kind::Result, r);
    return true;
  }
  prelease(m);
  return false;
}

void toolFactor(int root) {
  Line first;
  first.s("A = ");
  putNode(first, root);
  emit(Kind::Step, first);
  Poly* P = palloc();
  if (!toPoly(root, *P)) return;
  Rat cv;
  if (pconstant(*P, &cv)) {
    emit(Kind::Note, "Pas de lettre : rien à factoriser");
    Line l;
    l.s("A = ");
    putRat(l, cv);
    emit(Kind::Result, l);
    return;
  }
  if (commonBracket(root) || failed()) return;
  Line dev;
  dev.s("A = ");
  putPoly(dev, *P);
  if (!dev.eq(first.b)) {
    emit(Kind::Note, "On développe et on réduit d'abord");
    emit(Kind::Step, dev);
  }
  Poly* work = palloc();
  pcopy(*work, *P);
  fsInit(g_fs, work);
  factorProcess(g_fs, "A = ", false);
  if (failed()) return;
  Line r;
  r.s("A = ");
  putFState(r, g_fs);
  if (r.eq(dev.b) && !strstr(lastText(), "ne se factorise pas"))
    emit(Kind::Note, "Pas de factorisation simple trouvée");
  emit(Kind::Result, r);
}

}  // namespace lw::math
