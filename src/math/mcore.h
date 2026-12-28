#pragma once

// Socle du moteur de calcul : erreurs, rationnels exacts (int64), texte,
// sortie dans le Report. Sans STL, sans exceptions, sans allocation.

#include <stdint.h>

#include "math/report.h"

namespace lw::math {

// ---------------------------------------------------------------- erreurs
// Une seule erreur à la fois : la première gagne, les calculs suivants
// deviennent des opérations neutres et l'outil s'arrête au prochain test.
extern const char* g_error;
inline bool failed() { return g_error != nullptr; }
void fail(const char* message);
extern const char kErrBig[];
extern const char kErrDivZero[];

// Essai sans conséquence : les erreurs survenues pendant l'essai sont oubliées.
struct Attempt {
  const char* saved;
  void begin() { saved = g_error; }
  // true si l'essai a échoué (l'erreur est alors effacée).
  bool end() {
    if (g_error && !saved) {
      g_error = nullptr;
      return true;
    }
    return false;
  }
};

// ---------------------------------------------------------------- rationnels
struct Rat {
  int64_t n, d;  // d > 0, fraction irréductible
};

inline Rat R(int64_t n) { return {n, 1}; }
Rat makeRat(int64_t n, int64_t d);
Rat radd(Rat a, Rat b);
Rat rsub(Rat a, Rat b);
Rat rmul(Rat a, Rat b);
Rat rdiv(Rat a, Rat b);
Rat rpow(Rat a, int k);
inline Rat rneg(Rat a) { return {-a.n, a.d}; }
inline Rat rabs(Rat a) { return {a.n < 0 ? -a.n : a.n, a.d}; }
inline bool rzero(Rat a) { return a.n == 0; }
inline bool rone(Rat a) { return a.n == 1 && a.d == 1; }
inline bool rint(Rat a) { return a.d == 1; }
inline bool req(Rat a, Rat b) { return a.n == b.n && a.d == b.d; }
inline int rsign(Rat a) { return a.n > 0 ? 1 : (a.n < 0 ? -1 : 0); }
int rcmp(Rat a, Rat b);
double rdouble(Rat a);
bool rsquare(Rat a, Rat* root);  // a = root², root >= 0

int64_t gcd64(int64_t a, int64_t b);
int64_t lcm64(int64_t a, int64_t b);  // erreur si dépassement
int64_t mul64(int64_t a, int64_t b);  // erreur si dépassement
int64_t add64(int64_t a, int64_t b);
int64_t isqrt64(int64_t v);
double dsqrt(double x);

// ---------------------------------------------------------------- texte
struct Str {
  char* b;
  int cap, n;
  bool over;
  void init(char* buffer, int capacity) {
    b = buffer;
    cap = capacity;
    n = 0;
    over = false;
    b[0] = 0;
  }
  Str& c(char ch);
  Str& s(const char* t);
  Str& i(int64_t v);
  bool eq(const char* t) const;
  bool endsWith(const char* t) const;
};

// Ligne en construction (pile) avant envoi dans le Report.
struct Line : Str {
  char mem[160];  // > Report::kTextSize : une ligne trop longue est repérée (over)
  Line() { init(mem, sizeof mem); }
};

void putRat(Str& s, Rat r);       // 3, -3, 3/2, -3/2
void putRatP(Str& s, Rat r);      // parenthèses si négatif ou fraction
void putRatNeg(Str& s, Rat r);    // parenthèses si négatif
void putSup(Str& s, int e);       // ², ³ ou ^e
// Écriture décimale avec virgule. Exacte (renvoie true) si le développement
// est fini avec au plus maxDec chiffres ; sinon arrondie à `approxDec`.
bool putDecimal(Str& s, Rat r, int maxDec, int approxDec);
void putDouble(Str& s, double v, int decimals);
bool isDecimalExact(Rat r, int maxDec);
// Valeur pour l'utilisateur : décimal exact court, sinon fraction.
void putVal(Str& s, Rat r);
void putValP(Str& s, Rat r);  // parenthèses si négatif ou fraction

// ---------------------------------------------------------------- sortie
using Kind = Report::Kind;
void beginReport(Report* r);
Report* report();
// Ajoute une ligne (repliée à kTextSize). Les étapes ordinaires laissent de la
// place pour le résultat ; une ligne identique à la précédente est ignorée.
bool emit(Kind kind, const Str& s);
bool emit(Kind kind, const char* text);
const char* lastText();

}  // namespace lw::math
