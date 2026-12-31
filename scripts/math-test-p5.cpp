// Banc d'essai de la console de commandes et de la phase 5 des maths
// (intégration par parties, fractions rationnelles, systèmes, suites, DL,
// probabilités), compilé pour le PC avec ASan + UBSan :
//   bash scripts/math-test-p5.sh
// Chaque ligne passe par runCommand ; on vérifie commandAnswer() et des
// lignes du compte rendu.

#include <stdio.h>
#include <string.h>

#include "math/command.h"

using namespace lw::math;

static Report g_report;
static int g_fail = 0, g_count = 0;
static char g_ans[128] = "";
static const char* g_label = "";

static const char* kindName(Report::Kind k) {
  switch (k) {
    case Report::Kind::Title: return "TITRE ";
    case Report::Kind::Step: return "      ";
    case Report::Kind::Note: return "  (i) ";
    case Report::Kind::Result: return "  ==> ";
    case Report::Kind::Error: return "ERREUR";
    default: return "TABLE ";
  }
}

static void printReport() {
  for (int i = 0; i < g_report.count; i++) {
    const Report::Item& it = g_report.items[i];
    if ((int)strlen(it.text) >= Report::kTextSize - 1 || strstr(it.text, "...")) {
      printf("!! texte trop long\n");
      g_fail++;
    }
    printf("%s %s\n", kindName(it.kind), it.text);
  }
  if (g_report.truncated) printf("  (tronqué)\n");
}

// Exécute une ligne (ans = réponse précédente).
static void run(const char* line) {
  g_label = line;
  printf("\n### %s   [ans = %s]\n", line, g_ans);
  runCommand(line, g_ans, g_report);
  printReport();
  const char* a = commandAnswer();
  printf("  ans -> %s\n", a);
  if ((int)strlen(a) >= kInputCapacity) {
    printf("!!!! ÉCHEC [%s] : réponse trop longue\n", line);
    g_fail++;
  }
  snprintf(g_ans, sizeof g_ans, "%s", a);
}

static bool has(Report::Kind kind, const char* expected, bool exact) {
  for (int i = 0; i < g_report.count; i++) {
    const Report::Item& it = g_report.items[i];
    if (it.kind != kind) continue;
    if (exact ? strcmp(it.text, expected) == 0 : strstr(it.text, expected) != nullptr) return true;
  }
  return false;
}

static void C(Report::Kind kind, const char* expected, bool exact = true) {
  g_count++;
  if (!has(kind, expected, exact)) {
    printf("!!!! ÉCHEC [%s] : attendu %s « %s »\n", g_label, kindName(kind), expected);
    g_fail++;
  }
}

static void ANS(const char* expected) {
  g_count++;
  if (strcmp(commandAnswer(), expected) != 0) {
    printf("!!!! ÉCHEC [%s] : réponse attendue « %s », obtenue « %s »\n", g_label, expected, commandAnswer());
    g_fail++;
  }
}

static void OK() {
  g_count++;
  for (int i = 0; i < g_report.count; i++)
    if (g_report.items[i].kind == Report::Kind::Error) {
      printf("!!!! ÉCHEC [%s] : erreur inattendue « %s »\n", g_label, g_report.items[i].text);
      g_fail++;
      return;
    }
}

static void ERR(const char* expected) { C(Report::Kind::Error, expected, false); }

static const Report::Kind Res = Report::Kind::Result, Step = Report::Kind::Step, Note = Report::Kind::Note;

// Dernière ligne du dernier tableau de signes : « [-3] [1/2] : +D-0+ ».
static void SG(const char* expected) {
  char buf[256] = {0};
  if (g_report.signTableCount > 0) {
    const SignTable& t = g_report.signTables[g_report.signTableCount - 1];
    int n = 0;
    for (int j = 0; j < t.rootCount; j++) n += snprintf(buf + n, sizeof buf - n, "[%s] ", t.roots[j]);
    snprintf(buf + n, sizeof buf - n, ": %s", t.cells[t.rowCount - 1]);
  }
  g_count++;
  if (strcmp(buf, expected) != 0) {
    printf("!!!! ÉCHEC [%s] signes : attendu « %s », obtenu « %s »\n", g_label, expected, buf);
    g_fail++;
  }
}

static void algebra() {
  run("factor(x^2-4)");
  OK();
  C(Res, "A = (x - 2)(x + 2)");
  ANS("(x-2)(x+2)");
  run("factoriser(x^3-6x^2+11x-6)");
  C(Res, "A = (x - 1)(x - 2)(x - 3)");
  run("expand((x+1)^3)");
  C(Res, "A = x³ + 3x² + 3x + 1");
  ANS("x^3+3x^2+3x+1");
  run("developper((2x+1)(x-3))");
  ANS("2x^2-5x-3");
  run("simplify((x^2-1)/(x-1))");
  C(Res, "f(x) = x + 1");
  ANS("x+1");
  run("solve(x^2-5x+6=0)");
  C(Res, "S = { 2 ; 3 }");
  ANS("[2,3]");
  run("resoudre(3x+5=2x-1)");
  ANS("-6");
  run("solve(x^2=2)");
  ANS("[-\x03" "2,\x03" "2]");
  run("solve((2x-1)/(x+3)>=0)");
  OK();
  C(Res, "S = ]-∞ ; -3[ ∪ [1/2 ; +∞[");
  C(Step, "Valeur(s) interdite(s) : x = -3");
  SG("[-3] [1/2] : +D-0+");
  run("solve(x/(x-1)>=1)");
  C(Step, "On se ramène à 0 : x/(x - 1) - 1 ≥ 0");
  C(Res, "S = ]1 ; +∞[");
  run("solve(1/x<2)");
  C(Res, "S = ]-∞ ; 0[ ∪ ]1/2 ; +∞[");
  run("solve((x^2-1)/(x-1)=0)");
  C(Res, "S = { -1 }");
  ANS("-1");
  run("solve((x+1)/(x^2-4)<=0)");
  C(Res, "S = ]-∞ ; -2[ ∪ [-1 ; 2[");
  run("solve(1/(x^2+1)>0)");
  C(Res, "S = ℝ");
  run("solve([2x+y=5,x-y=1],[x,y])");
  OK();
  C(Res, "x = 2, y = 1");
  C(Step, "L2 ← L2 - (1/2)L1");
  ANS("[2,1]");
  run("solve([x+y+z=6,x-y+z=2,2x+y-z=1])");
  C(Res, "x = 1, y = 2, z = 3");
  ANS("[1,2,3]");
  run("solve([x+y=1,2x+2y=2],[x,y])");
  C(Res, "Infinité de solutions");
  C(Res, "x = -y + 1");
  run("solve([x+y=1,x+y=2])");
  C(Res, "Aucune solution (système incompatible)");
  run("linsolve([a+b=3,a-b=1],[a,b])");
  C(Res, "a = 2, b = 1");
  run("partfrac(1/(x^2-1))");
  OK();
  C(Res, "f(x) = -1/(2(x + 1)) + 1/(2(x - 1))");
  C(Step, "Dénominateur : x² - 1 = (x + 1)(x - 1)");
  ANS("-1/(2*(x+1))+1/(2*(x-1))");
  run("partfrac((x^3+1)/(x^2-1))");
  C(Res, "f(x) = x + 1/(x - 1)");
  run("partfrac(1/(x(x+1)^2))");
  C(Res, "f(x) = -1/(x + 1) - 1/(x + 1)² + 1/x");
  C(Step, "Identification des coefficients : A = -1, B = -1");
  run("partfrac(1/(x^3+x))");
  C(Res, "f(x) = 1/x - x/(x² + 1)");
  run("partfrac((3x+1)/(2x^2-x-1))");
  OK();
  run("quadratic(2x^2-4x-6)");
  C(Res, "f(x) = a(x - α)² + β = 2(x - 1)² - 8");
  ANS("2(x-1)^2-8");
  run("csolve(z^2+2z+5=0)");
  C(Res, "z₁ = -1 - 2i");
  ANS("[-1-2i,-1+2i]");
}

static void analysis() {
  run("diff(x*e^x)");
  C(Res, "f'(x) = (x + 1)e^x");
  ANS("(x+1)e^x");
  run("derivee(x^3-3x,x)");
  ANS("3x^2-3");
  run("tabvar(x^3-3x)");
  OK();
  g_count++;
  if (!g_report.hasVarTable) {
    printf("!!!! ÉCHEC [tabvar] : pas de tableau de variations\n");
    g_fail++;
  }
  run("tangent(x^2,1)");
  ANS("2x-1");
  run("limit((x^2-1)/(x-1),x,1)");
  C(Res, "lim (x→1) f(x) = 2");
  ANS("2");
  run("limit(e^x/x^3,+inf)");
  C(Res, "lim (x→+∞) f(x) = +∞");
  run("limite(1/x,x,0)");
  OK();
  ANS("");
  run("integrate(x*e^x)");
  C(Res, "F(x) = (x - 1)e^x");
  C(Step, "u(x) = x ; v'(x) = e^x");
  C(Step, "∫ xe^x dx = xe^x - ∫ e^x dx");
  ANS("(x-1)e^x");
  run("int(x*e^x,x,0,1)");
  C(Res, "∫ de 0 à 1 f(x) dx = 1");
  ANS("1");
  run("integrate(x^2*cos(x))");
  C(Res, "F(x) = 2x cos(x) + (x² - 2) sin(x)");
  C(Step, "∫ x² cos(x) dx = x² sin(x) - ∫ 2x sin(x) dx");
  run("integrate(ln(x))");
  C(Res, "F(x) = x ln(x) - x");
  run("integrate(x*ln(x))");
  C(Step, "u(x) = ln(x) ; v'(x) = x");
  run("integrate(x^3*e^(-x))");
  C(Res, "F(x) = -(x³ + 3x² + 6x + 6)e^(-x)");
  run("integrate(x*sin(3x),x)");
  OK();
  run("integrate(1/(x^2-1))");
  C(Res, "F(x) = -(1/2) ln|x + 1| + (1/2) ln|x - 1|");
  run("int(1/(x^2+1),x,0,1)");
  C(Res, "∫ de 0 à 1 f(x) dx = arctan(1) ≈ 0,785");
  run("integrate((2x+3)/(x^2+1))");
  C(Res, "F(x) = ln(x² + 1) + 3 arctan(x)");
  run("int(1/(x^2-1),x,0,2)");
  ERR("f doit être définie et continue sur [a ; b]");
  run("desolve(y'=2y+1,y(0)=1)");
  C(Res, "y = 3e^(2x)/2 - 1/2");
  ANS("3e^(2x)/2-1/2");
  run("desolve(y'=-y+3)");
  OK();
  run("taylor(e^x,x,0,3)");
  C(Res, "e^x = 1 + x + x²/2 + x³/6 + o(x³)");
  ANS("1+x+x^2/2+x^3/6");
  run("taylor(ln(1+x),x,0,4)");
  C(Res, "ln(1 + x) = x - x²/2 + x³/3 - x^4/4 + o(x^4)");
  run("taylor(e^x*sin(x),x,0,4)");
  C(Res, "e^x×sin(x) = x + x² + x³/3 + o(x^4)");
  C(Note, "Produit : on multiplie les DL et on garde les termes de degré ≤ n");
  run("taylor(1/(1-x),x,0,5)");
  ANS("1+x+x^2+x^3+x^4+x^5");
  run("taylor(sqrt(1+x),x,0,3)");
  C(Res, "√(1 + x) = 1 + x/2 - x²/8 + x³/16 + o(x³)");
  run("taylor(cos(x)/(1+x),x,0,4)");
  C(Res, "cos(x)/(1 + x) = 1 - x + x²/2 - x³/2 + 13x^4/24 + o(x^4)");
  run("taylor(e^(sin(x)),x,0,3)");
  C(Res, "= 1 + x + x²/2 + o(x³)", false);
  run("taylor(ln(x),x,1,3)");
  C(Res, "ln(x) = (x - 1) - (x - 1)²/2 + (x - 1)³/3 + o((x - 1)³)");
  run("series(sin(x)/x,x,0,4)");
  C(Res, "sin(x)/x = 1 - x²/6 + x^4/120 + o(x^4)");
  run("taylor((1+x)^3*cos(2x),x,0,2)");
  C(Res, "= 1 + 3x + x² + o(x²)", false);
  run("taylor(e^x,x,1,2)");
  ERR("non rationnels");
  run("taylor(e^x,x,0,9)");
  ERR("Ordre n : entier de 1 à 6");
}

static void sequences() {
  run("suite(u(n+1)=0.5u(n)+3,u(0)=1)");
  OK();
  C(Step, "ℓ = 0,5ℓ + 3 ⇔ ℓ = 3/(1 - 0,5) = 6");
  C(Step, "Suite auxiliaire : v(n) = u(n) - 6");
  C(Res, "u(n) = 6 - 5 × 0,5^n");
  C(Res, "u est strictement croissante");
  C(Res, "lim u(n) = 6");
  ANS("6-5*0.5^n");
  run("suite(u(n+1)=u(n)+3,u(0)=2)");
  C(Res, "u(n+1) - u(n) = 3 : suite arithmétique de raison r = 3");
  C(Res, "u(n) = 3n + 2");
  run("suite(u(n+1)=2u(n),u(1)=3)");
  C(Res, "u(n) = 3 × 2^(n - 1)");
  C(Res, "lim u(n) = +∞");
  run("suite(v(n+1)=-0.5v(n)+1,v(0)=0)");
  C(Res, "v n'est pas monotone");
  run("suite(u(n)=1/(n+1))");
  C(Res, "u est strictement décroissante");
  C(Res, "lim u(n) = 0");
  run("suite(u(n)=n^2-5n)");
  C(Res, "u n'est pas monotone");
  run("seuil(u(n+1)=1.1u(n),u(0)=100,200)");
  C(Res, "n = 8");
  ANS("8");
  run("seuil(u(n+1)=0.5u(n)+3,u(0)=1,7)");
  C(Res, "Seuil non atteint (100000 termes calculés)");
  run("seuil(u(n+1)=0.9u(n),u(0)=1,<0.5)");
  C(Res, "n = 7");
  run("somme(u(n+1)=u(n)+3,u(0)=1,10)");
  C(Res, "S = 176");
  run("somme(u(n+1)=2u(n),u(0)=1,10)");
  C(Res, "S = 2047");
  run("seq(n^2,n,0,5)");
  C(Res, "[0, 1, 4, 9, 16, 25]");
  ANS("[0,1,4,9,16,25]");
}

static void arithmetic() {
  run("gcd(252,198)");
  C(Res, "PGCD(252 ; 198) = 18");
  ANS("18");
  run("lcm(12,18)");
  ANS("36");
  run("iegcd(17,5)");
  ANS("[-2,7,1]");
  run("ifactor(360)");
  C(Res, "360 = 2³ × 3² × 5");
  ANS("2^3*3^2*5");
  run("divisors(60)");
  ANS("[1,2,3,4,5,6,10,12,15,20,30,60]");
  run("isprime(97)");
  ANS("1");
  run("isprime(91)");
  ANS("0");
  run("powmod(2,100,7)");
  C(Res, "2^100 ≡ 2 [7]");
  ANS("2");
  run("inv(3,7)");
  ANS("5");
  run("irem(100,7)");
  ANS("2");
  run("iquo(100,7)");
  ANS("14");
  run("arith(3x=4[7])");
  C(Res, "x ≡ 6 [7]");
}

static void complexes() {
  run("(2+3i)*(1-i)");
  C(Res, "z = 5 + i");
  ANS("5+i");
  run("re((1+i)/(2-i))");
  C(Res, "Re(z) = 1/5");
  ANS("1/5");
  run("im((1+i)/(2-i))");
  ANS("3/5");
  run("abs(3+4i)");
  ANS("5");
  run("arg(1+i)");
  C(Res, "arg(z) = π/4 [2π]");
  ANS("pi/4");
  run("conj(2+3i)");
  ANS("2-3i");
  run("im(1+i\x03" "3)");
  ANS("\x03" "3");
}

static void matrices() {
  run("det([1,2;3,4])");
  C(Res, "det(A) = -2");
  ANS("-2");
  run("inv([1,2;3,4])");
  ANS("[-2,1;3/2,-1/2]");
  run("transpose([1,2;3,4])");
  ANS("[1,3;2,4]");
  run("rank([1,2;2,4])");
  C(Res, "rang(A) = 1");
  ANS("1");
  run("[1,2;3,4]*[5;6]");
  ANS("[17;39]");
  run("[1,1;0,1]^5");
  ANS("[1,5;0,1]");
  run("linsolve([1,1;1,-1],[3;1])");
  ANS("[2,1]");
  run("eigenvals([2,1;1,2])");
  C(Res, "Valeurs propres : λ₁ = 1 ; λ₂ = 3");
  C(Step, "= λ² - 4λ + 3");
  ANS("[1,3]");
  run("eigenvals([0,-1;1,0])");
  C(Res, "Δ < 0 : aucune valeur propre réelle");
  run("eigenvals([1,2,3;4,5,6;7,8,9])");
  ERR("Valeurs propres : matrices 2×2 seulement");
}

static void geometry() {
  run("cos(5pi/6)");
  C(Res, "cos(5π/6) = -cos(π/6) = -√3/2 ≈ -0,866");
  ANS("-\x03" "3/2");
  run("trigo(cos(x)=1/2)");
  ANS("[-pi/3,pi/3]");
  run("solve(cos(x)=1/2)");
  C(Res, "x = π/3 + 2kπ ou x = -π/3 + 2kπ (k ∈ ℤ)");
  run("triangle(3;4;?,;;90)");
  C(Res, "AB = 5");
  run("distance([1,2],[4,6])");
  C(Res, "AB = 5");
  ANS("5");
  run("milieu([1,2],[4,6])");
  ANS("[5/2,4]");
  run("droite([0,1],[2,5])");
  ANS("2x+1");
}

static void probability() {
  run("binomial(10,3,1/2)");
  C(Res, "P(X = 3) = 15/128 ≈ 0,1172");
  C(Step, "C(10 ; 3) = 10!/(3! × 7!) = 120");
  ANS("15/128");
  run("binompdf(10,1/2,3)");
  ANS("15/128");
  run("binomcdf(10,1/2,0,3)");
  C(Res, "P(0 ≤ X ≤ 3) = 11/64 = 0,171875");
  ANS("11/64");
  run("binomial(10,0.3)");
  C(Res, "E(X) = np = 10 × 0,3 = 3");
  C(Res, "V(X) = np(1 - p) = 10 × 0,3 × 0,7 = 2,1");
  run("binomial(20,0.3,5)");
  C(Res, "P(X = 5) ≈ 0,178863");
  run("comb(5,2)");
  C(Res, "C(5 ; 2) = 10");
  ANS("10");
  run("perm(5,2)");
  ANS("20");
  run("factorial(6)");
  ANS("720");
  run("6!");
  ANS("720");
  run("loi([0,1,2],[1/4,1/2,1/4])");
  C(Res, "E(X) = 1");
  C(Res, "V(X) = 1/2 = 0,5");
  C(Res, "σ(X) = √V(X) = √2/2 ≈ 0,7071");
  ANS("1");
  run("loi([1,2],[0.5,0.6])");
  ERR("La somme des probabilités vaut 1,1 (et non 1)");
  run("arbre(0.3,0.9,0.2)");
  C(Res, "P(B) = 0,27 + 0,14 = 0,41");
  C(Res, "P(A sachant B) = 0,27/0,41 = 27/41 ≈ 0,6585");
  ANS("0.41");
}

static void NAME(const char* query, const char* expected) {
  int index = commandMatchAt(query, 0);
  g_count++;
  if (index < 0 || strcmp(commandInfo(index).name, expected) != 0) {
    printf("!!!! ÉCHEC recherche [%s] : notice attendue « %s », index %d\n", query, expected, index);
    g_fail++;
  }
}

static void complements() {
  run("trace([1,2;3,4])");
  OK();
  ANS("5");
  run("trace([1,2,3])");
  ERR("matrice carrée");
  run("markov([0.8,0.2;0.3,0.7])");
  OK();
  ANS("[3/5,2/5]");
  run("markov([1,0;0,1])");
  OK();
  ANS("");
  run("markov([1,2;3,4])");
  ERR("matrice stochastique");

  run("degree(x^3-2x+1,x)");
  ANS("3");
  run("degre(0,x)");
  C(Res, "deg(0) = -∞");
  ANS("");
  run("degree(x+y,x)");
  ERR("une seule variable");
  run("coeff(x^3-2x^2+x-5,x,2)");
  ANS("-2");
  run("coefficient(x^3-2x^2+x-5,x,4)");
  ANS("0");
  run("coeff(x^2,x,-1)");
  ERR("n : entier");

  run("roots(x^2-5x+6,x)");
  ANS("[2,3]");
  run("racines(x^3-6x^2+11x-6,x)");
  ANS("[1,2,3]");
  run("roots(x^2+1,x)");
  ANS("");
  run("roots(0,x)");
  C(Res, "Tout réel est solution");
  run("roots(2,x)");
  C(Res, "Aucune solution");
  run("croots(z^2+1,z)");
  ANS("[-i,i]");
  run("croots(x^2-5x+6,x)");
  ANS("[2,3]");
  run("croots(z^3-1,z)");
  ERR("second degré au plus");

  run("mean([1,2,3,4])");
  ANS("5/2");
  run("moyenne([1,2,3])");
  ANS("2");
  run("median([4,1,3,2])");
  ANS("5/2");
  run("mediane([3,1,2])");
  ANS("2");
  run("variance([1,2,3,4])");
  ANS("5/4");
  run("stddev([1,2,3,4])");
  ANS("\x03" "5/2");
  run("ans^2");
  ANS("1.25");
  run("mean([])");
  ERR("liste vide");
  run("mean([1,2,3,4,5,6,7])");
  ERR("Trop d'arguments");
  run("mean(1)");
  ERR("liste attendue");
  run("binompdf(10,3,1/2)");
  ANS("15/128");

  NAME("pgcd", "gcd");
  NAME("moyenne", "mean");
  NAME("mediane", "median");
  NAME("ecarttype", "stddev");
  NAME("binompdf", "binompdf");
  NAME("cracines", "croots");
  g_count++;
  if (commandMatchCount("aucune-commande-xyz") != 0) {
    printf("!!!! ÉCHEC recherche sans résultat\n");
    g_fail++;
  }
}

static void plainAndAns() {
  run("2/3+5/4");
  C(Res, "A = 23/12");
  ANS("23/12");
  run("ans*2");
  C(Res, "A = 23/6");
  run("sqrt(8)");
  C(Res, "A = 2√2 ≈ 2,8284");
  run("e^2-1");
  C(Res, "e² - 1 ≈ 6,389");
  run("pi/5");
  C(Res, "A = π/5 ≈ 0,6283");
  run("6.67430*10^-11");
  C(Res, "A ≈ 6,6743×10⁻¹¹");
  ANS("6.6743*10^(-11)");
  run("299792458");
  C(Res, "A = 299792458");
  ANS("299792458");
  run("6.02214076*10^23");
  C(Res, "A ≈ 6,022141×10²³");
  ANS("6.022141*10^(23)");
  run("1/(6.62607015*10^-34)");
  OK();
  run("x^2+2x+x");
  ANS("x^2+3x");
  run("factor(x^2-9)");
  run("expand(ans)");
  C(Res, "A = x² - 9");
  run("diff(x^3)");
  run("diff(ans)");
  C(Res, "f'(x) = 6x");
  g_ans[0] = 0;
  run("ans+1");
  ERR("ans : aucun résultat précédent");
  run("factr(x^2)");
  ERR("Commande inconnue : factr. Proches : factor");
  run("solv(x=1)");
  ERR("Proches : solve");
  run("gcd(1)");
  ERR("gcd : argument manquant");
  run("gcd(1,2,3)");
  ERR("trop d'arguments");
  run("factor");
  ERR("factor : arguments entre parenthèses");
  run("gcd(1.5,2)");
  ERR("a : nombre entier attendu");
  run("binomial(10,3,2)");
  ERR("p : probabilité entre 0 et 1");
  run("");
  ERR("Saisie vide");
}

static void hostile() {
  const char* nasty[] = {
      "(((((((((((((((((((((((x)))))))))))))))))))))))", "solve(", "solve()", "solve(,)", "factor(,,,,,,,,)",
      "solve([x+y=1,x-y=1,x+2y=3,x-2y=0,x=1],[x,y])", "solve([x^2+y=1,x=2])", "solve([x+y+z+t+u=1])",
      "solve([x=1],[x,x])", "solve([1=1])", "solve([x+y=1],x)", "partfrac(1/(x^7-1))", "partfrac(e^x)",
      "partfrac(1/0)", "partfrac(1/(x-1)^5)", "partfrac(x^12/(x-1))", "partfrac((x^2+1)/(x^2+x+1))",
      "integrate(1/(x^2+2))", "integrate(1/(x^2+x+1))", "integrate(x^4*e^x)", "integrate(x^3*ln(x))",
      "int(x*e^x,x,0)", "int(x*e^x,y,0,1)", "taylor(1/x,x,0,3)", "taylor(ln(x),x,0,3)",
      "taylor(e^(1/x),x,0,2)", "taylor(sqrt(x),x,0,2)", "taylor(sqrt(4+x),x,0,3)", "taylor(x^20,x,0,6)",
      "taylor((1+x)^-20,x,0,6)", "taylor(e^(e^(e^(x))),x,0,6)", "taylor(1/(e^x-1),x,0,3)",
      "taylor(sin(x)/x^3,x,0,3)", "taylor(e^x,y,0,3)", "taylor(e^x,x,a,3)", "taylor(e^x,x,0,n)",
      "suite(u(n+1)=u(n)^2,u(0)=1)", "suite(u(n+1)=n*u(n),u(0)=1)", "suite(u(n+1)=2u(n))", "suite(u(n)=x)",
      "suite(u(n)=ln(n))", "suite(u(n)=e^n/n)", "suite(u(n)=(-1)^n)", "suite(u(n+1)=-u(n),u(0)=1)",
      "suite(u(n+1)=99999999u(n)+1,u(0)=99999999)", "seuil(u(n+1)=u(n),u(0)=1,2)",
      "seuil(u(n+1)=2u(n),u(0)=1,1000000000)", "somme(u(n+1)=1.5u(n),u(0)=1,1000000)",
      "somme(u(n)=1/n,u(0)=1,10)", "somme(u(n)=1/(n+1),5)", "seq(1/n,n,0,3)", "seq(n,n,0,1000)",
      "binomial(1000,500,1/2)", "binomial(1000,0.5)", "binomcdf(1000,1/3,0,1000)", "binomial(10,11,0.5)",
      "binomial(-1,0,0.5)", "comb(100,50)", "comb(60,30)", "perm(30,20)", "factorial(21)", "21!", "x!",
      "loi([1],[1])", "loi([1,2,3],[1/3,1/3])", "loi(1,2)", "loi([a],[1])", "arbre(1,1,1)", "arbre(0,0.5,0)",
      "arbre(2,0,0)", "det([1,2;3])", "det([1,2,3])", "det([[1,2],[3,4]])", "inv([0,0;0,0])", "inv(0)",
      "inv(3,6)", "rank([0,0;0,0])", "eigenvals([1,1;0,1])", "eigenvals([1/3,2/7;5/11,13/17])",
      "transpose([1,2,3,4,5])", "[1,2]*[3,4]", "[1,2;3,4]^-1", "[1,2;3,4]^99", "[1,2;3,4]+", "[[[1]]]",
      "re(z)", "im(1/0)", "abs(x)", "arg(0)", "conj()", "gcd(0,0)", "powmod(2,-1,7)", "powmod(2,3,1)",
      "irem(5,0)", "iquo(5,0)", "ifactor(99999999999999999)", "divisors(0)", "isprime(-7)",
      "distance([1,2],[1,2])", "milieu(1,2)", "droite([1],[2])", "trigo()", "cos(x)", "sin(pi)+i",
      "limit(x,x)", "limit(x,y,0)", "limit(1/x,x,inf)", "diff(y)", "diff(x,y)", "tangent(x,x)",
      "desolve(y'=y,y(0))", "desolve(y'=y,y0=1)", "desolve(y'=y,0,1)", "desolve(y''=y)",
      "ans", "ANS", "Factor(x^2-1)", "FACTOR(X^2-1)", "1/0", "0^0", "2^^3", "x=1", "[", "]", "(", ")",
      "solve(x^2>4,x)", "solve(x^2>4,y,z)", "solve((x-1)/(x-1)>0)", "solve(1/(x-1)^2>=0)",
      "solve((x^3-2)/(x-1)<0)", "solve((x^2-2)/(x-3)<0)", "solve(1/x+1/(x-1)+1/(x-2)+1/(x-3)+1/(x-4)>0)",
      "solve(x/0>1)", "solve(e^x/(x-1)>0)", "simplify(a/b)", "expand(1/x+1/x)", "expand(e^x*e^x)",
      "factor(1.5)", "factor(9999999999999999)", "partfrac(1/((x-1)(x-2)(x-3)(x-4)(x-5)(x-6)(x-7)))",
      "suite(u(n+1)=0.5u(n)+3,u(0)=1,7)", "seq(n,n,5,1)",
  };
  for (const char* in : nasty) run(in);
  // Longues saisies et ans très long.
  static char big[400];
  memset(big, '1', sizeof big - 1);
  big[sizeof big - 1] = 0;
  run(big);
  snprintf(g_ans, sizeof g_ans, "%s",
           "x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x+x");
  run("ans*ans*ans*ans");
  run("factor(ans)");
}

int main() {
  algebra();
  analysis();
  sequences();
  arithmetic();
  complexes();
  matrices();
  geometry();
  probability();
  complements();
  plainAndAns();
  // Catalogue : chaque commande s'exécute sans erreur sur son exemple.
  for (int i = 0; i < commandCount(); i++) {
    const CommandInfo& c = commandInfo(i);
    g_count++;
    bool constants = c.category == commandCategoryCount() - 1;
    if (c.category >= commandCategoryCount() ||
        (!constants && strncmp(c.insert, c.name, strlen(c.name)) != 0)) {
      printf("!!!! ÉCHEC catalogue : %s\n", c.name);
      g_fail++;
    }
    run(c.example);
    OK();
  }
  hostile();
  printf("\n== %d vérifications, %d échec(s)\n", g_count, g_fail);
  return g_fail ? 1 : 0;
}
