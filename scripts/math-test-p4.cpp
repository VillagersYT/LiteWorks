// Banc d'essai de la phase 4 des maths (triangles, trigonométrie, vecteurs),
// compilé pour le PC avec ASan + UBSan :
//   bash scripts/math-test-p4.sh
// Affiche chaque compte rendu et vérifie les lignes attendues.

#include <stdio.h>
#include <string.h>

#include "math/report.h"

using namespace lw::math;

static Report g_report;
static int g_fail = 0, g_count = 0;
static char g_glyphs[128][8];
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
    if (!known && g_glyphCount < 128) strcpy(g_glyphs[g_glyphCount++], g);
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
    default: return "TABLE ";
  }
}

static void printReport(const Report& r) {
  for (int i = 0; i < r.count; i++) {
    const Report::Item& it = r.items[i];
    collectGlyphs(it.text);
    if ((int)strlen(it.text) >= Report::kTextSize - 1 || strstr(it.text, "...")) {
      printf("!! texte trop long\n");
      g_fail++;
    }
    printf("%s %s\n", kindName(it.kind), it.text);
  }
  if (r.truncated) printf("  (tronqué)\n");
}

static bool hasItem(Report::Kind kind, const char* expected) {
  for (int i = 0; i < g_report.count; i++)
    if (g_report.items[i].kind == kind && strcmp(g_report.items[i].text, expected) == 0) return true;
  return false;
}

static bool hasError() {
  for (int i = 0; i < g_report.count; i++)
    if (g_report.items[i].kind == Report::Kind::Error) return true;
  return false;
}

static const Report::Kind Res = Report::Kind::Result, Step = Report::Kind::Step, Note = Report::Kind::Note,
                          Err = Report::Kind::Error, Title = Report::Kind::Title;

static void run3(Tool tool, const char* a, const char* b, const char* c) {
  const char* fields[3] = {a, b ? b : "", c ? c : ""};
  printf("\n### %s : %s | %s | %s\n", toolName(tool), a, b ? b : "", c ? c : "");
  runFields(tool, fields, g_report);
  printReport(g_report);
}

// Ligne attendue dans le dernier compte rendu.
static void C(Report::Kind kind, const char* expected) {
  g_count++;
  if (!hasItem(kind, expected)) {
    printf("!!!! ÉCHEC : attendu %s « %s »\n", kindName(kind), expected);
    g_fail++;
  }
}

// Pas d'erreur dans le dernier compte rendu.
static void OK() {
  g_count++;
  if (hasError()) {
    printf("!!!! ÉCHEC : erreur inattendue\n");
    g_fail++;
  }
}

static void TRI(const char* sides, const char* angles, const char* thales = "") {
  run3(Tool::Triangle, sides, angles, thales);
}
static void TRG(const char* in) { run3(Tool::Trigonometry, in, "", ""); }
static void VEC(const char* a, const char* b, const char* c = "") { run3(Tool::Vectors, a, b, c); }

static void triangles() {
  // Pythagore : hypoténuse.
  TRI("3;4;?", ";;90");
  OK();
  C(Res, "AB = 5");
  C(Step, "AB² = 3² + 4² = 9 + 16 = 25");
  C(Res, "tan A = BC/AC = 0,75 donc A ≈ 36,87°");
  C(Res, "B = 90° - A ≈ 53,13°");
  C(Res, "Aire = BC × AC / 2 = 6");
  C(Res, "Périmètre = BC + AC + AB = 12");
  TRI("3;5;", ";;90");
  C(Res, "AB = √34 ≈ 5,83");
  // Pythagore : un côté de l'angle droit.
  TRI("?;12;13", ";;90");
  C(Res, "BC = 5");
  TRI("5;;4", ";;90");
  C(Err, "L'hypoténuse doit être le plus grand côté");
  TRI("1;1;", ";;90");
  C(Res, "AB = √2 ≈ 1,41");
  C(Res, "tan A = BC/AC = 1 donc A = 45°");
  TRI("2.5;6;", ";;90");
  C(Res, "AB = 6,5");
  // Angle droit en A : hypoténuse BC.
  TRI(";6;8", "90");
  C(Res, "BC = 10");
  // Réciproque.
  TRI("5;12;13", "");
  C(Res, "Égalité : d'après la réciproque du théorème de Pythagore, ABC est rectangle en C");
  TRI("4;5;6", "");
  OK();
  C(Res,
    "AB² ≠ BC² + AC² : d'après la contraposée du théorème de Pythagore, ABC n'est pas rectangle");
  C(Res, "Aire = √(p(p - BC)(p - AC)(p - AB)) = √(1575/16) = 15√7/4 ≈ 9,92");
  C(Res, "C ≈ 82,82°");
  // SOH CAH TOA : 1 côté + 1 angle aigu.
  TRI(";;10", "30;;90");
  C(Res, "sin A = BC/AB donc BC = 10 × sin(30°) = 5");
  C(Res, "cos A = AC/AB donc AC = 10 × cos(30°) = 5√3 ≈ 8,66");
  TRI(";4;", "40;;90");
  C(Res, "cos A = AC/AB donc AB = 4 / cos(40°) ≈ 5,22");
  C(Res, "tan A = BC/AC donc BC = 4 × tan(40°) ≈ 3,36");
  TRI("7;;", "35;;90");
  C(Res, "sin A = BC/AB donc AB = 7 / sin(35°) ≈ 12,2");
  // Al-Kashi : côté.
  TRI(";4;5", "60");
  C(Res, "BC = √21 ≈ 4,58");
  C(Step, "BC² = 4² + 5² - 40 × cos(60°) = 21");
  C(Res, "Aire = AC × AB × sin A / 2 = 5√3 ≈ 8,66");
  TRI(";3;5", "120");
  C(Res, "BC = 7");
  C(Res, "B ≈ 21,79°");
  // Al-Kashi : angles (3 côtés).
  TRI("7;3;5", "");
  C(Res, "A = 120°");
  C(Step, "cos A = (9 + 25 - 49)/30 = -0,5");
  TRI("1;1;1", "");
  C(Res, "A = 60°");
  C(Res, "Aire = √(p(p - BC)(p - AC)(p - AB)) = √(3/16) = √3/4 ≈ 0,43");
  // Héron entier.
  TRI("13;14;15", "");
  C(Res, "Aire = √(p(p - BC)(p - AC)(p - AB)) = √(7056) = 84");
  // Loi des sinus : 1 côté + 2 angles.
  TRI("10;;", "30;45;");
  C(Step, "C = 180° - 30° - 45° = 105°");
  C(Res, "AC = BC × sin B / sin A = 10 × sin(45°)/sin(30°) = 10√2 ≈ 14,14");
  // Cas ambigu.
  TRI("6;8;", "40;;");
  C(Note, "Deux triangles possibles : B ≈ 58,99° ou 121,01° (suite avec le 1er)");
  // Erreurs.
  TRI("1;2;3", "");
  C(Err, "Triangle aplati : A, B et C sont alignés");
  TRI("1;2;5", "");
  C(Err, "Pas de triangle : le plus grand côté dépasse la somme des deux autres");
  TRI("3;4;", "");
  C(Err, "Données insuffisantes : ajouter un angle");
  TRI("", "30;60;90");
  C(Err, "Il faut connaître au moins une longueur");
  TRI("-3;4;", ";;90");
  C(Err, "Une longueur doit être strictement positive");
  TRI("3;4;5", "100;100;");
  C(Err, "La somme de deux angles doit être inférieure à 180°");
  TRI("3;4;5", ";;80");
  C(Err, "Données incohérentes : les angles ne correspondent pas aux côtés");
  TRI("3;4;6", ";;90");
  C(Err, "Côtés incompatibles avec l'angle droit (Pythagore non vérifié)");
  TRI("", "");
  C(Err, "Saisir des côtés et/ou des angles (vide ou ? = inconnu)");
  // Angle en radians.
  TRI(";;10", "pi/6;;pi/2");
  C(Res, "sin A = BC/AB donc BC = 10 × sin(30°) = 5");
  // Thalès.
  TRI("", "", "2;5;3;;4;");
  C(Res, "AC = 7,5");
  C(Res, "BC = 10");
  TRI("", "", "2;5;3;7.5;;");
  C(Res, "AM/AB = AN/AC : d'après la réciproque du théorème de Thalès, (MN) ∥ (BC)");
  TRI("", "", "2;5;3;7;;");
  C(Res,
    "AM/AB ≠ AN/AC : d'après la contraposée du théorème de Thalès, (MN) et (BC) ne sont pas parallèles");
  TRI("", "", "2;5;;;;");
  C(Err, "Thalès : il manque une longueur dans un 2e rapport");
  TRI("", "", ";;;;;");
  C(Err, "Thalès : il faut un rapport complet (ex. AM et AB)");
  TRI("", "", "3;;;;2;6");
  C(Res, "AB = 9");
}

static void trigonometry() {
  TRG("5pi/6");
  OK();
  C(Step, "5π/6 rad = 5π/6 × 180°/π = 150°");
  C(Step, "5π/6 = π - π/6");
  C(Res, "cos(5π/6) = -cos(π/6) = -√3/2 ≈ -0,866");
  C(Res, "sin(5π/6) = sin(π/6) = 1/2");
  C(Res, "tan(5π/6) = -tan(π/6) = -√3/3 ≈ -0,577");
  C(Step, "Point du cercle trigonométrique : M(-√3/2 ; 1/2)");
  TRG("cos(5pi/6)");
  C(Res, "cos(5π/6) = -cos(π/6) = -√3/2 ≈ -0,866");
  TRG("sin(7pi/4)");
  C(Res, "sin(7π/4) = sin(-π/4) = -sin(π/4) = -√2/2 ≈ -0,707");
  TRG("tan(pi/3)");
  C(Res, "tan(π/3) = √3 ≈ 1,732");
  TRG("tan(pi/2)");
  C(Res, "tan(π/2) n'existe pas (cos = 0)");
  TRG("150");
  C(Step, "150° = 150 × π/180 rad = 5π/6 rad");
  C(Res, "cos(150°) = -cos(30°) = -√3/2 ≈ -0,866");
  TRG("17pi/3");
  C(Step, "17π/3 = -π/3 + 3 × 2π");
  C(Res, "Mesure principale : -π/3");
  C(Res, "cos(17π/3) = cos(-π/3) = cos(π/3) = 1/2");
  TRG("-2pi/3");
  C(Res, "sin(-2π/3) = -sin(π/3) = -√3/2 ≈ -0,866");
  TRG("390");
  C(Step, "390° = 30° + 360°");
  TRG("pi");
  C(Res, "cos(π) = -1");
  TRG("pi/5");
  C(Res, "cos(π/5) ≈ 0,809");
  TRG("1rad");
  C(Res, "cos(1 rad) ≈ 0,5403");
  TRG("\xcf\x80/4");
  C(Res, "sin(π/4) = √2/2 ≈ 0,707");
  TRG("((((30))))");
  C(Res, "sin(30°) = 1/2");
  TRG("2cos(pi/3)+1");
  C(Res, "Valeur = 2");
  // Équations.
  TRG("cos(x)=1/2");
  OK();
  C(Res, "x = π/3 + 2kπ ou x = -π/3 + 2kπ (k ∈ ℤ)");
  C(Res, "Dans ]-π ; π] : S = {-π/3 ; π/3}");
  C(Res, "Dans [0 ; 2π[ : S = {π/3 ; 5π/3}");
  TRG("sin(x)=-\x03(2)/2");
  C(Res, "x = -π/4 + 2kπ ou x = 5π/4 + 2kπ (k ∈ ℤ)");
  C(Res, "Dans ]-π ; π] : S = {-3π/4 ; -π/4}");
  C(Res, "Dans [0 ; 2π[ : S = {5π/4 ; 7π/4}");
  TRG("tan(x)=\x03" "3");
  C(Res, "x = π/3 + kπ (k ∈ ℤ)");
  C(Res, "Dans ]-π ; π] : S = {-2π/3 ; π/3}");
  TRG("cos(x)=0");
  C(Res, "x = π/2 + kπ (k ∈ ℤ)");
  TRG("cos(x)=-1");
  C(Res, "x = π + 2kπ (k ∈ ℤ)");
  C(Res, "Dans ]-π ; π] : S = {π}");
  TRG("sin(x)=0");
  C(Res, "x = kπ (k ∈ ℤ)");
  C(Res, "Dans [0 ; 2π[ : S = {0 ; π}");
  TRG("2sin(x)+1=0");
  C(Res, "x = -π/6 + 2kπ ou x = 7π/6 + 2kπ (k ∈ ℤ)");
  TRG("cos(2x+pi/3)=1/2");
  C(Res, "x = kπ ou x = -π/3 + kπ (k ∈ ℤ)");
  C(Res, "Dans ]-π ; π] : S = {-π/3 ; 0 ; 2π/3 ; π}");
  TRG("cos(x)=2");
  C(Res, "Pas de solution : -1 ≤ cos ≤ 1, S = ∅");
  TRG("cos(x)=0.3");
  C(Res, "Dans ]-π ; π] : S ≈ {-1,266 ; 1,266}");
  TRG("cos(x)<1/2");
  C(Err, "Inéquations trigonométriques non traitées : résoudre l'équation associée");
  TRG("cos(x)=cos(x)");
  C(Err, "Un seul cos, sin ou tan de x est accepté");
  TRG("x=1");
  C(Err, "x n'est pas attendu ici");
  TRG("");
  C(Err, "Saisir un angle (5pi/6, 150) ou une équation (cos(x)=1/2)");
  TRG("cos(x^2)=1");
  C(Err, "Expression non prise en charge (inconnue au plus au 1er degré)");
  TRG("cos(x+1)=1");
  C(Err, "Argument attendu : ax + b, b multiple de π (ex. 2x + pi/3)");
}

static void vectors() {
  VEC("1;2", "4;6");
  OK();
  C(Res, "AB(4 - 1 ; 6 - 2) = AB(3 ; 4)");
  C(Res, "AB = 5");
  C(Res, "I((xA + xB)/2 ; (yA + yB)/2) = I(5/2 ; 4)");
  C(Res, "(AB) : 4x - 3y + 2 = 0");
  C(Res, "Équation réduite : y = 4x/3 + 2/3");
  C(Res, "(x - 1)² + (y - 2)² = 25");
  C(Step, "x² + y² - 2x - 4y - 20 = 0");
  VEC("(0;0)", "(1;1)");
  C(Res, "AB = √2 ≈ 1,414");
  C(Res, "(AB) : x - y = 0");
  C(Res, "Équation réduite : y = x");
  VEC("2;1", "2;5");
  C(Res, "(AB) : x = 2 (parallèle à l'axe des ordonnées)");
  // Trois points.
  VEC("1;1", "3;3", "5;5");
  C(Res, "AB et AC sont colinéaires : A, B et C sont alignés");
  VEC("0;0", "4;0", "0;3");
  C(Res, "AB·AC = 0 : (AB) et (AC) sont perpendiculaires, ABC est rectangle en A");
  C(Res, "AB et AC ne sont pas colinéaires : A, B et C ne sont pas alignés");
  C(Step, "ABCD parallélogramme ⇔ vecteurs AB = DC : D = A + C - B = D(-4 ; 3)");
  VEC("0;0", "1;0", "1;1");
  C(Res, "Angle BAC = 45° = π/4 rad");
  VEC("0;0", "1;0", "-1;1.7320508");
  OK();
  // 3D.
  VEC("1;2;3", "4;6;3");
  C(Res, "AB(4 - 1 ; 6 - 2 ; 3 - 3) = AB(3 ; 4 ; 0)");
  C(Res, "AB = 5");
  VEC("0;0;0", "1;2;3", "2;4;6");
  C(Res, "AB et AC sont colinéaires : A, B et C sont alignés");
  // Cercle.
  VEC("1;-2", "", "3");
  C(Res, "(x - 1)² + (y + 2)² = 9");
  VEC("0;0", "1;1", "\x03" "2");
  C(Res, "AB = r : B est sur le cercle");
  VEC("0;0", "3;0", "2");
  C(Res, "AB > r : B est à l'extérieur du cercle");
  // Droites.
  VEC("2x+y-5=0", "x-y-1=0");
  OK();
  C(Res, "det ≠ 0 : d₁ et d₂ sont sécantes");
  C(Res, "Intersection : I(2 ; 1)");
  VEC("y=2x+1", "y=-x/2+3");
  C(Res, "u₁·u₂ = a₁a₂ + b₁b₂ = 0 : d₁ et d₂ sont perpendiculaires");
  C(Res, "Intersection : I(4/5 ; 13/5)");
  VEC("y=2x+1", "4x-2y+7=0");
  C(Res, "det = 0 : d₁ et d₂ sont strictement parallèles (pas d'intersection)");
  VEC("y=2x+1", "4x-2y+2=0");
  C(Res, "det = 0 et équations proportionnelles : d₁ et d₂ sont confondues");
  VEC("x=3", "y=-1");
  C(Res, "Intersection : I(3 ; -1)");
  // Droite et point.
  VEC("4x-3y+2=0", "1;2");
  C(Res, "L'équation est vérifiée : B ∈ d");
  C(Res, "Perpendiculaire à d par B : 3x + 4y - 11 = 0");
  VEC("3x+4y=0", "5;5");
  C(Res, "Distance de B à d = |axB + byB + c|/√(a² + b²) = 35/√25 = 7");
  C(Res, "Parallèle à d passant par B : 3x + 4y - 35 = 0");
  VEC("y=x/2+1", "");
  C(Res, "d : y = x/2 + 1 ; pente 1/2");
  // Erreurs.
  VEC("1;2", "1;2");
  C(Err, "A et B sont confondus");
  VEC("1;2", "");
  C(Err, "Saisir 2 ou 3 points (x ; y), ou une ou deux droites");
  VEC("1;2", "3;4;5");
  C(Err, "Points : même nombre de coordonnées attendu (plan ou espace)");
  VEC("x^2+y=1", "1;1");
  C(Err, "Équation de droite attendue (degré 1 en x et y)");
  VEC("z=1", "");
  C(Err, "Droite : seules les lettres x et y sont acceptées");
  VEC("pi;1", "1;1");
  C(Err, "Coordonnée : nombre rationnel attendu (ex. 1/2 ; -3)");
  VEC("0=0", "");
  C(Err, "Ce n'est pas une équation de droite (x et y s'éliminent)");
}

static void hostile() {
  const char* nasty[] = {
      "",
      ";",
      ";;;;;;;;",
      "?",
      "()",
      "((((((((((1))))))))))",
      "1/0",
      "0^0",
      "2^99",
      "99999999999999999999",
      "123456789012345;987654321098765",
      "pi^5",
      "\x03(-1)",
      "\x03",
      "cos(",
      "cos()",
      "sin(cos(x))=1",
      "cos(x)=",
      "=1",
      "x=x",
      "1e5",
      "....",
      "3;4;5;6",
      "1/3;1/7;1/11",
      "0.000001;1000000;1000000",
      "999999999;999999999;999999999",
      "tan(x)=99999999999",
      "cos(1000000000x)=1/2",
      "cos(x/1000000000)=1/2",
      "cos(99999999999pi/7)",
      "sin(x)=sin(x)+1",
      "-0",
      "°°°",
      "30°°",
      "rad",
      "2x+3y=",
      "x^2=1",
      "1/x=2",
      "((x))=((y))",
      "y=99999999999999x+1",
      "\x03\x03\x03\x03\x03\x03\x03\x03\x03\x03" "2",
  };
  for (const char* in : nasty) {
    for (int t = (int)Tool::Triangle; t <= (int)Tool::Vectors; t++) {
      const char* combos[3][3] = {{in, "", ""}, {in, in, in}, {"", in, in}};
      for (auto& c : combos) run3((Tool)t, c[0], c[1], c[2]);
    }
  }
}

int main() {
  triangles();
  trigonometry();
  vectors();
  hostile();
  printf("\n== Caractères non ASCII émis :");
  for (int i = 0; i < g_glyphCount; i++) printf(" %s", g_glyphs[i]);
  printf("\n== %d vérifications, %d échec(s)\n", g_count, g_fail);
  return g_fail ? 1 : 0;
}
