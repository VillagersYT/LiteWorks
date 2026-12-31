#pragma once

// Phase 3 des maths : outils communs (lecture de la saisie, nombres de
// Q(√s), complexes, matrices, mémoire de travail partagée).

#include "math/algebra.h"
#include "math/mcore.h"

namespace lw::math::p3 {

// Glyphes absents de la police (src/core/font.cpp) : remplacements.
// « ≡ » (U+2261) et « ℤ » (U+2124) : voir le compte rendu de la phase 3.
extern const char kCong[];   // « 3x ≡ 4 [7] » → « 3x congru à 4 [7] »
extern const char kIntK[];   // « k ∈ ℤ » → « k entier relatif »
extern const char kNbsp[];   // espace insécable (alignement, pas de coupure)

// ---------------------------------------------------------------- lecture
struct Cur {
  const char* s;
  int i;
  void skip() {
    while (s[i] == ' ') i++;
  }
  char peek() {
    skip();
    return s[i];
  }
  char at(int k) {
    skip();
    return s[i + k];
  }
  bool eat(char c) {
    if (peek() != c) return false;
    i++;
    return true;
  }
  bool atWord(const char* w);
  bool word(const char* w);  // consomme le mot s'il est là
  bool end() { return peek() == 0; }
};

bool isDigit(char c);
bool isLetter(char c);
bool readInt(Cur& c, int64_t& v);  // chiffres ; dépassement → erreur
bool readNumber(Cur& c, Rat& v);   // 12, 0.25, .5
// Exposant après '^' : 3, -1, (−2). false si absent.
bool readExponent(Cur& c, int64_t& e);
// Expression rationnelle (+ - * / ^ parenthèses, produit implicite). S'arrête
// au premier caractère inconnu (la suite est à vérifier par l'appelant).
bool parseRat(Cur& c, Rat& out);

// Largeur affichée (caractères UTF-8).
int textWidth(const char* s);

// Regroupe de courts morceaux sur une ligne (« a ; b ; c »).
struct Packer {
  Line line;
  Kind kind;
  int limit;
  int count;
  void begin(Kind k, int maxBytes = 100) {
    line.init(line.mem, sizeof line.mem);
    kind = k;
    limit = maxBytes;
    count = 0;
  }
  void add(const char* piece, const char* sep = " ; ");
  void flush();
};

// ---------------------------------------------------------------- Q(√s)
// p + q√s ; s commun à tout le calcul (0 : pas encore de racine).
extern int64_t g_s;
struct K {
  Rat p, q;
};
inline K KR(Rat r) { return {r, R(0)}; }
K kadd(K a, K b);
K ksub(K a, K b);
K kmul(K a, K b);
K kinv(K a);
K kdiv(K a, K b);
inline K kneg(K a) { return {rneg(a.p), rneg(a.q)}; }
inline bool kzero(K a) { return a.p.n == 0 && a.q.n == 0; }
inline bool krat(K a) { return a.q.n == 0; }
inline bool keq(K a, K b) { return req(a.p, b.p) && req(a.q, b.q); }
int ksign(K a);
double kdouble(K a);
// √r (r ≥ 0 rationnel) dans Q(√s) : fixe s si besoin ; erreur si une autre
// racine est déjà utilisée.
K ksqrt(Rat r);
void putK(Str& s, K a);   // 3, √3, 2√3/3, (1 + √3)/2
void putKP(Str& s, K a);  // entre parenthèses si négatif ou fraction / somme
bool kneedsParen(K a);

// ---------------------------------------------------------------- complexes
struct C {
  K re, im;
};
inline C CR(Rat r) { return {KR(r), KR(R(0))}; }
C cadd(C a, C b);
C csub(C a, C b);
C cmul(C a, C b);
C cdiv(C a, C b);
inline C cneg(C a) { return {kneg(a.re), kneg(a.im)}; }
inline C cconj(C a) { return {a.re, kneg(a.im)}; }
inline bool czero(C a) { return kzero(a.re) && kzero(a.im); }
inline bool creal(C a) { return kzero(a.im); }
inline bool ceq(C a, C b) { return keq(a.re, b.re) && keq(a.im, b.im); }
C cpow(C a, int n);  // n ≥ 0
void putC(Str& s, C z);   // 5 + i, (1 + 3i)/5, -i√3, 2i
void putCP(Str& s, C z);  // entre parenthèses si somme ou négatif

// Polynôme de degré ≤ 2 en une lettre, à coefficients complexes.
struct ZP {
  C c[3];
  int deg;  // -1 : nul
};

// ---------------------------------------------------------------- matrices
constexpr int kMatMax = 4;
struct Mat {
  int r, c;
  Rat a[kMatMax][kMatMax];
};

// ---------------------------------------------------------------- mémoire
// Une seule mémoire de travail pour les trois outils (un seul calcul à la fois).
struct ArithWork {
  static constexpr int kSteps = 96, kDivisors = 64;
  int64_t r[kSteps + 2], q[kSteps + 2];
  int64_t div[kDivisors];
};
struct ComplexWork {
  static constexpr int kPool = 14;
  ZP pool[kPool];
};
struct MatrixWork {
  static constexpr int kPool = 9;
  Mat pool[kPool];
  char names[kPool][16];
};
union Arena {
  ArithWork a;
  ComplexWork c;
  MatrixWork m;
};
extern Arena g_work;

// Outils (p3_arith.cpp, p3_complex.cpp, p3_matrix.cpp).
void toolArithmetic(const char* input);
void toolComplex(const char* input);
void toolMatrix(const char* a, const char* b, const char* op);
// État stable unique ; écrit jusqu'à 4 coefficients et renvoie false si absent.
bool markovValues(const Mat& a, Rat* out);

}  // namespace lw::math::p3
