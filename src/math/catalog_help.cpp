// Formules affichées dans l'aide complète du catalogue de la console.
// Table séparée de kInfo pour garder les entrées du catalogue lisibles.
#include "math/command.h"

#include <string.h>

namespace lw::math {
namespace {

struct FormulaInfo {
  const char* name;
  const char* formula;
};

constexpr FormulaInfo kFormulas[] = {
    {"expand", "(a+b)^n = somme de C(n,k)a^(n-k)b^k"},
    {"factor", "P(x) = a(x - r₁)(x - r₂)... lorsque P est factorisable"},
    {"simplify", "expression = forme réduite après simplification des facteurs communs"},
    {"solve", "P(x) relation 0 (=, <, >, ≤, ≥)"},
    {"partfrac", "P(x)/Q(x) = somme d'éléments simples"},
    {"quadratic", "Δ = b² - 4ac ; x = (-b ± √Δ)/(2a)"},
    {"csolve", "P(z) = 0, avec z ∈ ℂ"},

    {"diff", "f'(x) = lim(h→0) [(f(x+h) - f(x))/h]"},
    {"tabvar", "signe de f'(x) → variations de f(x)"},
    {"tangent", "y = f'(a)(x - a) + f(a)"},
    {"limit", "lim(x→a) [f(x)]"},
    {"integrate", "∫f(x)dx = F(x) + C ; ∫[a,b]f(x)dx = F(b) - F(a)"},
    {"desolve", "y' = ay + b"},
    {"taylor", "f(x) ≈ somme de n=0 à N de [f^(n)(a)/n!](x-a)^n"},

    {"suite", "u(n+1) = f(u(n)), ou u(n) = f(n)"},
    {"seuil", "plus petit n tel que u(n) > A"},
    {"somme", "S = u(0) + u(1) + ... + u(N)"},
    {"seq", "u(a), u(a+1), ..., u(b)"},

    {"gcd", "pgcd(a,b) = pgcd(b, a mod b)"},
    {"lcm", "ppcm(a,b) = |ab| / pgcd(a,b)"},
    {"iegcd", "au + bv = pgcd(a,b)"},
    {"ifactor", "n = produit de p_i^a_i, avec p_i premier"},
    {"divisors", "d est diviseur de n si n mod d = 0"},
    {"isprime", "n ≥ 2 sans diviseur autre que 1 et n"},
    {"powmod", "a^n mod m"},
    {"inv", "(a·inv(a,m)) mod m = 1 ; A·inv(A) = I"},
    {"irem", "a = bq + r, avec 0 ≤ r < |b|"},
    {"iquo", "q = quotient entier de a / b"},
    {"arith", "ax + by = c ; congruences modulo m"},

    {"re", "z = a + bi → Re(z) = a"},
    {"im", "z = a + bi → Im(z) = b"},
    {"abs", "|z| = √(a² + b²)"},
    {"arg", "z = |z|(cos θ + i·sin(θ))"},
    {"conj", "conj(a + bi) = a - bi"},
    {"polar", "z = r·e^(iθ), avec r = |z|"},

    {"det", "det([[a,b],[c,d]]) = ad - bc (2×2)"},
    {"transpose", "B[i,j] = A[j,i]"},
    {"rank", "rang = nombre de pivots après réduction"},
    {"linsolve", "AX = B"},
    {"eigenvals", "det(A - λI) = 0"},
    {"trace", "tr(A) = a(1,1) + a(2,2) + ... + a(n,n)"},
    {"markov", "πA = π ; π₁ + π₂ + ... = 1"},

    {"trigo", "sin²(x) + cos²(x) = 1"},
    {"triangle", "a² = b² + c² - 2bc·cos(A) (Al-Kashi)"},
    {"distance", "AB = √((xB-xA)² + (yB-yA)²)"},
    {"milieu", "M = ((xA+xB)/2, (yA+yB)/2)"},
    {"droite", "y = ax + b"},
    {"vecteur", "u·v = |u|·|v|·cos(θ)"},
    {"cercle", "(x-a)² + (y-b)² = r²"},

    {"binomial", "P(X=k) = C(n,k)p^k(1-p)^(n-k)"},
    {"binompdf", "P(X=k) = C(n,k)p^k(1-p)^(n-k)"},
    {"binomcdf", "P(a ≤ X ≤ b) = somme de P(X=k), de k=a à b"},
    {"comb", "C(n,k) = n! / (k!(n-k)!)"},
    {"perm", "A(n,k) = n! / (n-k)!"},
    {"factorial", "n! = n×(n-1)×...×1"},
    {"loi", "E(X) = somme de xi·p(i) ; V(X) = E(X²) - E(X)²"},
    {"arbre", "P(B) = P(A)·P(B|A) + P(nonA)·P(B|nonA)"},
    {"mean", "moyenne = (x1 + ... + xn) / n"},
    {"median", "valeur centrale après tri ; moyenne des deux centrales si n pair"},
    {"variance", "V = somme((xi - moyenne)²) / n"},
    {"stddev", "σ = √V"},

    {"degree", "deg(P) = plus grand n tel que a_n ≠ 0"},
    {"coeff", "P(x) = a₀ + a₁x + ... + a_nx^n"},
    {"roots", "P(x) = 0, avec x ∈ ℝ"},
    {"croots", "P(z) = 0, avec z ∈ ℂ"},
};

}  // namespace

const char* commandFormula(int i) {
  const char* name = commandInfo(i).name;
  for (const FormulaInfo& f : kFormulas) {
    if (strcmp(name, f.name) == 0) return f.formula;
  }
  return nullptr;
}

}  // namespace lw::math
