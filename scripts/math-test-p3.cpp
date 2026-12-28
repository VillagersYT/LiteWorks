// Banc d'essai de la phase 3 des maths (arithmétique, complexes, matrices),
// compilé pour le PC avec ASan + UBSan :
//   bash scripts/math-test-p3.sh
// Affiche chaque compte rendu et vérifie des lignes attendues.

#include <stdio.h>
#include <string.h>

#include "math/report.h"

using namespace lw::math;

static Report g_report;
static int g_fail = 0, g_count = 0;
static char g_glyphs[256][8];
static int g_glyphCount = 0;

static void collectGlyphs(const char* t) {
  for (const unsigned char* p = (const unsigned char*)t; *p;) {
    if (*p < 0x80) {
      p++;
      continue;
    }
    int len = (*p >= 0xF0) ? 4 : (*p >= 0xE0) ? 3 : 2;
    char g[8] = {0};
    memcpy(g, p, len);
    bool known = false;
    for (int i = 0; i < g_glyphCount; i++)
      if (strcmp(g_glyphs[i], g) == 0) known = true;
    if (!known && g_glyphCount < 256) strcpy(g_glyphs[g_glyphCount++], g);
    p += len;
  }
}

static const char* kindName(Report::Kind k) {
  switch (k) {
    case Report::Kind::Title: return "TITRE ";
    case Report::Kind::Step: return "      ";
    case Report::Kind::Note: return "  (i) ";
    case Report::Kind::Result: return "  ==> ";
    case Report::Kind::Error: return "ERREUR";
    default: return "?";
  }
}

static void printReport(const Report& r) {
  for (int i = 0; i < r.count; i++) {
    const Report::Item& it = r.items[i];
    collectGlyphs(it.text);
    if ((int)strlen(it.text) >= Report::kTextSize - 1) printf("!! texte trop long\n"), g_fail++;
    printf("%s %s\n", kindName(it.kind), it.text);
  }
  if (r.truncated) printf("  (tronqué)\n");
}

// Une ligne du dernier compte rendu, de ce type, contient `expected`.
// Espaces insécables (alignement des matrices) écrits « ~ » dans les attendus.
static void plain(const char* in, char* out, int size) {
  int n = 0;
  for (; *in && n < size - 1; in++) {
    if ((unsigned char)in[0] == 0xC2 && (unsigned char)in[1] == 0xA0) {
      out[n++] = '~';
      in++;
    } else {
      out[n++] = *in;
    }
  }
  out[n] = 0;
}

static bool has(Report::Kind kind, const char* expected, bool exact) {
  for (int i = 0; i < g_report.count; i++) {
    const Report::Item& it = g_report.items[i];
    if (it.kind != kind) continue;
    char t[Report::kTextSize];
    plain(it.text, t, (int)sizeof t);
    if (exact ? strcmp(t, expected) == 0 : strstr(t, expected) != nullptr) return true;
  }
  return false;
}

static const char* s_label = "";

static void check(Report::Kind kind, const char* expected, bool exact = true) {
  g_count++;
  if (!has(kind, expected, exact)) {
    printf("!!!! ÉCHEC [%s] : attendu %s « %s »\n", s_label, kindName(kind), expected);
    g_fail++;
  }
}

constexpr Report::Kind Res = Report::Kind::Result, Step = Report::Kind::Step, Note = Report::Kind::Note,
                       Err = Report::Kind::Error;

static void noError() {
  g_count++;
  for (int i = 0; i < g_report.count; i++)
    if (g_report.items[i].kind == Err) {
      printf("!!!! ÉCHEC [%s] : erreur inattendue « %s »\n", s_label, g_report.items[i].text);
      g_fail++;
      return;
    }
}

static void run3(Tool tool, const char* f0, const char* f1 = "", const char* f2 = "") {
  const char* fields[3] = {f0, f1, f2};
  s_label = f0;
  printf("\n### %s : %s | %s | %s\n", toolName(tool), f0, f1, f2);
  runFields(tool, fields, g_report);
  printReport(g_report);
}

static void arith(const char* in) { run3(Tool::Arithmetic, in); }
static void cplx(const char* in) { run3(Tool::Complex, in); }
static void mat(const char* a, const char* b = "", const char* op = "") { run3(Tool::Matrix, a, b, op); }

int main() {
  // ------------------------------------------------------------ arithmétique
  arith("252,198");
  noError();
  check(Step, "252 = 1 × 198 + 54");
  check(Step, "198 = 3 × 54 + 36");
  check(Step, "54 = 1 × 36 + 18");
  check(Step, "36 = 2 × 18 + 0");
  check(Res, "PGCD(252 ; 198) = 18");
  check(Res, "PPCM(252 ; 198) = 2772");
  check(Step, "18 = 54 - 36");
  check(Step, "18 = 54 - (198 - 3 × 54) = 4 × 54 - 198");
  check(Step, "18 = 4 × (252 - 198) - 198 = 4 × 252 - 5 × 198");
  check(Step, "252 × 4 + 198 × (-5) = 18");
  check(Res, "252u + 198v = 18 avec u = 4, v = -5");

  arith("198,252");
  check(Res, "198u + 252v = 18 avec u = -5, v = 4");
  arith("17,5");
  check(Res, "PGCD(17 ; 5) = 1");
  check(Res, "17u + 5v = 1 avec u = -2, v = 7");
  arith("-12,18");
  check(Res, "PGCD(-12 ; 18) = 6");
  check(Res, "-12u + 18v = 6 avec u = 1, v = 1");
  arith("12,4");
  check(Res, "PGCD(12 ; 4) = 4");
  check(Res, "12u + 4v = 4 avec u = 0, v = 1");
  arith("0,7");
  check(Res, "PGCD(0 ; 7) = 7");
  arith("0,0");
  check(Err, "PGCD(0 ; 0) n'est pas défini");
  arith("832040,514229");  // Fibonacci : beaucoup d'étapes
  check(Res, "PGCD(832040 ; 514229) = 1");
  noError();

  arith("360");
  noError();
  check(Res, "360 = 2³ × 3² × 5");
  check(Step, "360 ÷ 2 = 180 ; 180 ÷ 2 = 90 ; 90 ÷ 2 = 45");
  check(Step, "(3 + 1)(2 + 1)(1 + 1) = 24 diviseurs positifs");
  check(Step, "1, 2, 3, 4, 5, 6, 8, 9, 10, 12, 15, 18, 20, 24, 30, 36, 40, 45, 60, 72, 90, 120, 180, 360");
  check(Res, "360 a 24 diviseurs positifs");
  arith("97");
  check(Res, "97 est un nombre premier");
  check(Step, "Aucun ne divise 97 : 2, 3, 5, 7");
  arith("1");
  check(Res, "1 n'est pas un nombre premier");
  arith("-84");
  check(Res, "-84 = -(2² × 3 × 7)");
  arith("1024");
  check(Res, "1024 = 2^10");
  arith("999999999989");  // premier
  check(Res, "999999999989 est un nombre premier");
  arith("600851475143");
  check(Res, "600851475143 = 71 × 839 × 1471 × 6857");
  arith("2^36");
  check(Res, "68719476736 = 2^36");
  arith("10000000000000");
  check(Err, "Nombre trop grand (10^12 au plus)");

  arith("2^100 mod 7");
  noError();
  check(Res, "2^100 ≡ 2 [7]");
  check(Step, "100 = 3 × 33 + 1 donc 2^100 = (2³)^33 × 2");
  arith("2^100[7]");
  check(Res, "2^100 ≡ 2 [7]");
  arith("3^2024 mod 11");
  check(Res, "3^2024 ≡ 4 [11]");  // 3^5 ≡ 1, 2024 = 5 × 404 + 4
  arith("2^1000 mod 101");
  check(Res, "2^1000 ≡ 1 [101]");  // Fermat : 2^100 ≡ 1
  check(Note, "(petit théorème de Fermat)");
  arith("7^123456789 mod 1000");
  check(Res, "7^123456789 ≡ 607 [1000]");  // période 20
  check(Step, "7^20 ≡ 1 [1000] (de proche en proche)");
  arith("123456789^987654321 mod 1000000007");
  noError();
  arith("23^5 mod 7");
  check(Res, "23^5 ≡ 4 [7]");
  check(Step, "5 = 3 × 1 + 2 donc 2^5 = (2³)^1 × 2²");
  arith("100 mod 7");
  check(Step, "100 = 14 × 7 + 2 avec 0 ≤ 2 < 7");
  check(Res, "100 ≡ 2 [7]");
  arith("-17 mod 5");
  check(Res, "-17 ≡ 3 [5]");

  arith("3^-1 mod 7");
  noError();
  check(Res, "L'inverse de 3 modulo 7 est 5");
  check(Step, "Bézout : 7 × 1 + 3 × (-2) = 1");
  arith("3^(-1)[7]");
  check(Res, "L'inverse de 3 modulo 7 est 5");
  arith("4^-1 mod 6");
  check(Res, "4 n'a pas d'inverse modulo 6 : PGCD(4 ; 6) = 2");

  arith("3x=4[7]");
  noError();
  check(Res, "x ≡ 6 [7]");
  check(Res, "x = 6 + 7k, k ∈ ℤ");
  check(Step, "3 × 5 = 15 ≡ 1 [7] : 5 est un inverse de 3 modulo 7");
  arith("3x+1=5 mod 7");
  check(Res, "x ≡ 6 [7]");
  arith("4x=6[10]");
  check(Res, "x ≡ 4 [5]");
  arith("4x=5[10]");
  check(Res, "Aucune solution : PGCD(4 ; 10) = 2 ne divise pas 5");
  arith("17=2[5]");
  check(Res, "Vrai : 5 divise 15");

  arith("6x+4y=10");
  noError();
  check(Step, "PGCD(6 ; 4) = 2");
  check(Step, "2 divise 10 : on divise par 2 : 3x + 2y = 5");
  check(Step, "Par différence : 3(x - 1) = -2(y - 1)");
  check(Res, "x = 1 + 2k, y = 1 - 3k, k ∈ ℤ");
  arith("6x+4y=7");
  check(Res, "2 ne divise pas 7 : aucune solution entière");
  arith("5x-3y=1");
  check(Res, "x = 2 - 3k, y = 3 - 5k, k ∈ ℤ");
  check(Step, "Bézout : 5 × (-1) + (-3) × (-2) = 1");
  arith("2x=6");
  check(Res, "x = 3");
  arith("x+y=0");
  noError();

  // robustesse (aucune erreur de mémoire, toujours un compte rendu)
  const char* nastyA[] = {"", ",", "mod", "[7]", "2^", "2^^3", "(((((((((((1)))))))))))", "x*y=1", "1.5,2",
                          "99999999999999999999", "9223372036854775807,2", "2^62 mod 9223372036854775807",
                          "0^0 mod 5", "x=1[1]", "x=1[0]", "0x=1[7]", "2^-3 mod 5", "a,b", "3x+2y+z=1",
                          "1/0", "6/4", "(2", "2)", "x^2=1[7]", "-9223372036854775807,1", "1,2,3", "7 mod -3",
                          "999999999999999989 mod 1000000000000000000", "2^99999999999999 mod 999999999989"};
  for (const char* in : nastyA) arith(in);

  // ------------------------------------------------------------ complexes
  cplx("(2+3i)(1-i)");
  noError();
  check(Res, "z = 5 + i");
  check(Step, "(2 + 3i)(1 - i) = 2 - 2i + 3i - 3i² = 5 + i");
  cplx("(1+i)/(2-i)");
  noError();
  check(Res, "z = (1 + 3i)/5");
  check(Step, "(1 + i)/(2 - i) = (1 + i)(2 + i)/((2 - i)(2 + i))");
  check(Step, "= (2 + i + 2i + i²)/(2² + (-1)²) = (1 + 3i)/5");
  cplx("3+4i");
  check(Res, "|z| = 5");
  check(Step, "|z| = √(3² + 4²) = √25 = 5");
  check(Res, "arg(z) ≈ 0,927 rad [2π]");
  cplx("1+i");
  check(Res, "arg(z) = π/4 [2π]");
  check(Res, "|z| = √2 ≈ 1,414");
  check(Res, "z = √2e^(iπ/4)");
  check(Step, "cos(arg z) = √2/2 et sin(arg z) = √2/2");
  cplx("1+i\x03" "3");
  check(Res, "arg(z) = π/3 [2π]");
  check(Res, "z = 2e^(iπ/3)");
  cplx("-\x03(3)+i");
  check(Res, "z = 2e^(5iπ/6)");
  cplx("-2i");
  check(Res, "z = 2e^(-iπ/2)");
  cplx("-5");
  check(Res, "arg(z) = π [2π]");
  cplx("(1+i)^8");
  check(Res, "z = 16");
  check(Step, "donc (1 + i)^8 = 16e^(2iπ) = 16e^(0) = 16");
  cplx("(1+i)^2");
  check(Step, "(1 + i)² = 1 + 2i + i² = 2i");
  cplx("i^2023");
  check(Res, "z = -i");
  cplx("(1+i)^-1");
  check(Res, "z = (1 - i)/2");
  cplx("conj(2+3i)*i");
  check(Res, "z = 3 + 2i");
  cplx("0");
  check(Note, "0 n'a pas d'argument (pas de forme exponentielle).");
  cplx("1/2+i/2");
  check(Res, "z = (1 + i)/2");
  cplx("(1+i\x03(3))^6");
  check(Res, "z = 64");
  check(Step, "2^6 = 64 et 6 × π/3 = 2π");
  cplx("1+i\x03(3)");
  check(Step, "|z| = √(1² + (√3)²) = √4 = 2");
  cplx("(1+i)^100");
  check(Res, "z = -1125899906842624");
  check(Note, "Module trop grand pour un calcul exact.");
  noError();
  cplx("1/(1+i)");
  check(Step, "1/(1 + i) = (1 - i)/((1 + i)(1 - i))");

  cplx("z^2+2z+5=0");
  noError();
  check(Step, "Δ = b² - 4ac = 2² - 4 × 1 × 5 = -16");
  check(Res, "z₁ = -1 - 2i");
  check(Res, "z₂ = -1 + 2i");
  cplx("z^2-2z+4=0");
  check(Res, "z₁ = 1 - i√3");
  cplx("z^2+1=0");
  check(Res, "z₁ = -i");
  cplx("x^2-5x+6=0");
  check(Res, "x₁ = (-b - √Δ)/(2a) = 2");
  cplx("z^2=-4");
  check(Res, "z₂ = 2i");
  cplx("(1+i)z=3-i");
  noError();
  check(Res, "z = 1 - 2i");
  cplx("2z+i=z-1");
  check(Res, "z = -1 - i");
  cplx("z^3=1");
  noError();
  check(Res, "z0 = e^(0) = 1");
  check(Res, "z1 = e^(2iπ/3) = -1/2 + i√3/2");
  check(Res, "z2 = e^(-2iπ/3) = -1/2 - i√3/2");
  cplx("z^4=16");
  check(Res, "z1 = 2e^(iπ/2) = 2i");
  cplx("z^2=i");
  check(Res, "z0 = e^(iπ/4) = √2/2 + i√2/2");
  cplx("z^8=1");
  check(Res, "z1 = e^(iπ/4) = √2/2 + i√2/2");

  const char* nastyC[] = {"", "i", "z", "z^3+z=1", "iz^2+z=0", "(1+i", "1+i)", "\x03(-1)", "\x03" "2+\x03" "3",
                          "e^(i)", "1/0", "1/(1-1)", "(1+i)^100", "(1+i)^-100", "z^13=1", "z^3=2", "z^3=1+2i",
                          "zz=1", "z=z", "z=z+1", "((((((((1))))))))", "1++2", "2^^2", "conj z", "abc",
                          "99999999999*99999999999i*i", "z^2+z+1=0", "z^2+\x03" "2z+1=0", "z^2+iz+1=0",
                          "(3+4i)^-64", "0^-1", "i^0", "1.5+2.25i", "-z^2=4", "z^2/2=1"};
  for (const char* in : nastyC) cplx(in);

  // ------------------------------------------------------------ matrices
  mat("[1,2;3,4]");
  noError();
  check(Step, "det(A) = ad - bc = 1×4 - 2×3");
  check(Res, "det(A) = -2");
  check(Step, "A^(-1) = (~~-2~~~~~1~)");
  check(Step, "~~~~~~~~~(~3/2~~-1/2~)");
  mat("[[1,2],[3,4]]", "[[5,6],[7,8]]", "AB");
  noError();
  check(Step, "c11 = 1×5 + 2×7 = 19");
  check(Step, "c12 = 1×6 + 2×8 = 22");
  check(Step, "c21 = 3×5 + 4×7 = 43");
  check(Step, "c22 = 3×6 + 4×8 = 50");
  mat("1,2;3,4", "5,6;7,8", "A+B");
  check(Step, "A + B = (~~6~~~8~)");
  mat("[2,0,1;1,3,2;1,1,1]");
  noError();
  check(Step, "= 6 + 0 + 1 - 3 - 4 - 0");
  check(Res, "det(A) = 0", false);  // 2(3-2) - 0 + 1(1-3) = 0
  mat("[2,0,1;1,3,2;1,1,2]");
  noError();
  check(Res, "det(A) = 6");
  check(Step, "L1 ← L1/2", false);
  mat("[1,2,3;4,5,6;7,8,9]");
  check(Res, "det(A) = 0");
  check(Note, "det(A) = 0 : A n'est pas inversible.");
  mat("[1,2;2,4]", "", "A^-1");
  check(Err, "Matrice non inversible : det(A) = 0");
  mat("[2,1,-1;-3,-1,2;-2,1,2]", "[8;-11;-3]");
  noError();
  check(Res, "x = 2, y = 3, z = -1");
  check(Step, "L2 ← L2 + (3/2)L1", false);
  mat("[2,1,-1;-3,-1,2;-2,1,2]", "[8;-11;-3]", "X");
  check(Res, "x = 2, y = 3, z = -1");
  mat("[1,1;1,1]", "[1;2]");
  check(Res, "Aucune solution (système incompatible)");
  mat("[1,1;2,2]", "[1;2]");
  check(Res, "Infinité de solutions");
  mat("[1,1;0,1]", "", "A^5");
  check(Step, "A^(5) = (~1~~5~)");
  mat("[0.7,0.3;0.4,0.6]");
  noError();
  check(Res, "π = (~4/7~~3/7~)");
  mat("[0.5,0.5,0;0.25,0.5,0.25;0,0.5,0.5]", "", "stable");
  check(Res, "π = (~0,25~~0,5~~0,25~)");
  mat("[1,2;3,4]", "", "det");
  check(Res, "det(A) = -2");
  mat("[1,2;3,4]", "", "2A-3I");
  check(Step, "2A - 3I = (~-1~~4~)");
  check(Step, "~~~~~~~~~~(~~6~~5~)");
  mat("[1,2;3,4]", "", "A^2");
  check(Step, "A² = (~~7~~10~)");
  mat("[1,0,2,1;0,1,0,3;2,0,1,0;1,3,0,1]");
  noError();
  check(Res, "det(A) = 23");
  mat("[1,2,3]", "[1;2;3]");
  check(Res, "AB = (~14~)");
  mat("[1,2;3,4]", "[1,2,3]", "AB");
  check(Err, "Produit impossible : 2 colonne(s) à gauche, 1 ligne(s) à droite");

  const char* nastyM[][3] = {
      {"", "", ""},           {"[", "", ""},          {"[1,2;3]", "", ""},         {"[1,2,3,4,5]", "", ""},
      {"1;2;3;4;5", "", ""},  {"[[1,2],[3,4]", "", ""}, {"[1,2;3,4]", "", "C"},    {"[1,2;3,4]", "", "B"},
      {"[1,2;3,4]", "", "A^999"}, {"[1/0]", "", ""},   {"[1,2;3,4]", "", "((((((((A))))))))"},
      {"[1,2;3,4]", "", "A^-1^2"}, {"[0,0;0,0]", "", ""}, {"[1,2;3,4]", "[1,2]", "A+B"},
      {"[99999999999,1;1,99999999999]", "", "A^5"}, {"[1,2;3,4]", "", "det(B)"}, {"[1,2;3,4]", "", "A/0"},
      {"[1,2;3,4]", "", "X"}, {"[1,2;3,4]", "", "stable"}, {"[0.5,0.5;0.5,0.5]", "", "A^-2"},
      {"[1,2;3,4]", "", "AAAAAAAAAAAAAAAAAAAAAAAAAAA"}, {"[a]", "", ""}, {"[1,,2]", "", ""},
  };
  for (auto& m : nastyM) mat(m[0], m[1], m[2]);

  printf("\n== Caractères non ASCII émis :");
  for (int i = 0; i < g_glyphCount; i++) printf(" %s", g_glyphs[i]);
  printf("\n== %d vérifications, %d échec(s)\n", g_count, g_fail);
  return g_fail ? 1 : 0;
}
