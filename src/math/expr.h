#pragma once

// Analyse de la saisie : arbre syntaxique dans une réserve statique de nœuds,
// et réécriture lisible (« (2x + 1)(x - 3) », « 2×(-3) », « x² »).

#include "math/mcore.h"

namespace lw::math {

enum class Op : uint8_t { Num, Var, Add, Sub, Mul, Div, Pow, Neg };
enum class Rel : uint8_t { None, Eq, Lt, Gt, Le, Ge };

struct Node {
  Op op;
  uint8_t dec;   // Num : écrit en décimal dans la saisie (« 0.25 »)
  char var;      // Var : la lettre
  int16_t a, b;  // enfants ; Pow : b est un Num entier (l'exposant)
  int64_t p, q;  // Num : valeur p/q (q > 0, pas forcément irréductible)
};

constexpr int kMaxNodes = 112;
constexpr int kMaxVars = 4;
extern Node g_nodes[kMaxNodes];
extern int g_nodeCount;

// Lettres de la saisie, par ordre alphabétique (index = ordre des exposants).
extern char g_vars[kMaxVars];
extern int g_varCount;
int varIndex(char letter);  // -1 si absente
void setSingleVar(char letter);

struct Expr {
  int root;      // sans relation : l'expression ; sinon -1
  int lhs, rhs;  // avec relation
  Rel rel;
};

// Analyse `input`. Renvoie false (et g_error) en cas d'erreur.
bool parse(const char* input, Expr& out, bool allowRelation);

int newNum(int64_t p, int64_t q);
bool evalConst(int node, Rat& out);  // false si une lettre apparaît
inline Rat nodeRat(const Node& n) { return makeRat(n.p, n.q); }
inline bool isValue(int n) { return g_nodes[n].op == Op::Num; }

void putNode(Str& s, int node);
void putNodeP(Str& s, int node);  // entre parenthèses si somme / négatif
void putRel(Str& s, Rel rel);
Rel flipRel(Rel rel);
bool nodeIsSum(int node);

}  // namespace lw::math
