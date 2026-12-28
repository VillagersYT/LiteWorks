// Banc d'essai de la console Python (compilateur C++ + machine virtuelle en
// mode console), sans le Shell ni SDL : enchaîne des entrées dans une même
// session et compare la sortie à celle attendue.
// Construit et lancé par scripts/python-console-test.sh.
#include <stdio.h>
#include <string.h>

#include "script/repl.h"

namespace lw::platform {
static uint32_t s_now = 0;
uint32_t millis() { return s_now += 7; }
uint32_t random() {
  static uint32_t state = 12345;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}
}  // namespace lw::platform

using namespace lw::script;

struct Output : Console {
  char text[8192];
  int length = 0;
  void write(const char* s, int n) override {
    if (length && length < (int)sizeof(text) - 1) text[length++] = '\n';
    for (int i = 0; i < n && length < (int)sizeof(text) - 1; i++) text[length++] = s[i];
    text[length] = 0;
  }
  void clear() {
    length = 0;
    text[0] = 0;
  }
};

alignas(8) static uint8_t s_arena[ReplSession::kArenaSize];
static Output s_out;
static ReplSession s_session;
static int s_failures = 0, s_passes = 0;

// Exécute une entrée ; renvoie la sortie (et l'erreur éventuelle, préfixée « ! »).
static const char* run(const char* src) {
  s_out.clear();
  ReplSession::Status st = s_session.submit(src, (int)strlen(src));
  int slices = 0;
  while (st == ReplSession::Status::Running) {
    st = s_session.run(20000);
    if (++slices > 100000) {
      s_session.interrupt();
      st = s_session.status();
    }
  }
  if (st == ReplSession::Status::Error) {
    if (s_out.length) s_out.write("", 0);
    const char* e = s_session.error();
    char line[256];
    snprintf(line, sizeof(line), "!%s", e);
    if (s_out.length) {
      s_out.length--;  // write("") a mis un saut de ligne
      s_out.text[s_out.length] = 0;
      s_out.write(line, (int)strlen(line));
    } else {
      s_out.write(line, (int)strlen(line));
    }
  }
  return s_out.text;
}

// expected : sortie exacte, ou « !morceau » : erreur contenant ce morceau.
static void expect(const char* src, const char* expected) {
  const char* got = run(src);
  bool ok;
  if (expected[0] == '!' && expected[1] != 0) {
    ok = got[0] == '!' && strstr(got, expected + 1) != nullptr;
  } else {
    ok = strcmp(got, expected) == 0;
  }
  if (ok) {
    s_passes++;
  } else {
    s_failures++;
    printf("ÉCHEC  %s\n       attendu : %s\n       obtenu  : %s\n", src, expected, got);
  }
}

int main() {
  if (!s_session.begin(s_arena, sizeof(s_arena), sharedVm(), s_out)) {
    printf("réserve trop petite\n");
    return 1;
  }
  printf("Réserve %u o : image %u o, état du compilateur %u o, %d noeuds\n", (unsigned)sizeof(s_arena),
         (unsigned)s_session.image().size(), (unsigned)Compiler::scratchSize(), s_session.nodeCapacity());

  // Expressions et valeurs.
  expect("1 + 2", "3");
  expect("7 / 2", "3.5");
  expect("7 // 2", "3");
  expect("-7 % 3", "2");
  expect("2 ** 10", "1024");
  expect("2 ** 40", "1.099512e+12");
  expect("2147483647 + 1", "2.147484e+09");
  expect("123456789 * 10", "1234567890");
  expect("123456789.0 * 10", "1.234568e+09");
  expect("2 / 3", "0.6666667");
  expect("0.1 + 0.2", "0.3");
  expect("1 / 3 * 1000", "333.3333");
  expect("0.00012", "0.00012");
  expect("0.000012", "1.2e-05");
  expect("100.0", "100.0");
  expect("1e8", "100000000.0");
  expect("-2.5", "-2.5");
  expect("10 / 3", "3.333333");
  expect("'abc'", "'abc'");
  expect("\"l'été\"", "'l\\'été'");
  expect("[1, 'a', [2, [3, 4]], 1.5, None, True]", "[1, 'a', [2, [3, 4]], 1.5, None, True]");
  expect("None", "");
  expect("x = 5", "");
  expect("x", "5");
  expect("x * 2", "10");
  expect("_ + 1", "11");
  expect("_", "11");
  expect("1 if x > 3 else 0", "1");
  expect("not x", "False");
  expect("1 < 2", "True");
  expect("3 in [1, 2, 3]", "True");
  expect("4 not in [1, 2, 3]", "True");
  expect("'ll' in 'hello'", "True");

  // print, plusieurs instructions, blocs.
  expect("print('Bonjour', 42, 1.5, [1, 'a'])", "Bonjour 42 1.5 [1, 'a']");
  expect("print()", "");
  expect("for i in range(3):\n    print(i)\n", "0\n1\n2");
  expect("for i in range(3):\n    i * i\n", "0\n1\n4");
  expect("s = 0\nfor i in range(101):\n    s += i\ns", "5050");
  expect("i", "100");
  expect("n = 0\nwhile n < 5:\n    n += 2\nn", "6");
  expect("if x > 10:\n    print('grand')\nelif x > 3:\n    print('moyen')\nelse:\n    print('petit')\n", "moyen");

  // Fonctions gardées entre les entrées.
  expect("def carre(a):\n    return a * a\n", "");
  expect("carre(7)", "49");
  expect("def fib(n):\n    if n < 2:\n        return n\n    return fib(n - 1) + fib(n - 2)\n", "");
  expect("fib(20)", "6765");
  expect("[carre(2), fib(10)]", "[4, 55]");
  // Redéfinition : les fonctions qui l'appellent voient la nouvelle version.
  expect("def double(a):\n    return carre(a) * 2\n", "");
  expect("double(3)", "18");
  expect("def carre(a):\n    return a * a * 10\n", "");
  expect("double(3)", "180");
  expect("fib(10)", "55");
  // Globale définie après la fonction qui la lit.
  expect("def lire():\n    return plus_tard\n", "");
  expect("lire()", "!« plus_tard » est utilisé avant d'avoir une valeur");
  expect("plus_tard = 9", "");
  expect("lire()", "9");
  expect("def compte():\n    global total\n    total += 1\n    return total\n", "");
  expect("total = 10", "");
  expect("compte()", "11");
  expect("compte()", "12");

  // Listes.
  expect("l = [3, 1, 2]", "");
  expect("l.append(0)", "");
  expect("l", "[3, 1, 2, 0]");
  expect("sorted(l)", "[0, 1, 2, 3]");
  expect("l", "[3, 1, 2, 0]");
  expect("l.sort()", "");
  expect("l", "[0, 1, 2, 3]");
  expect("l.reverse()", "");
  expect("l", "[3, 2, 1, 0]");
  expect("l.insert(1, 9)", "");
  expect("l", "[3, 9, 2, 1, 0]");
  expect("l.remove(9)", "");
  expect("l.index(1)", "2");
  expect("l.count(3)", "1");
  expect("l[1:3]", "[2, 1]");
  expect("l[:2]", "[3, 2]");
  expect("l[-2:]", "[1, 0]");
  expect("l.pop()", "0");
  expect("len(l)", "3");
  expect("sum([1, 2, 3.5])", "6.5");
  expect("sum(range(10))", "45");
  expect("list(range(2, 10, 3))", "[2, 5, 8]");
  expect("range(5)", "[0, 1, 2, 3, 4]");
  expect("reversed([1, 2, 3])", "[3, 2, 1]");
  expect("list('été')", "['é', 't', 'é']");
  expect("min([4, 2, 8])", "2");
  expect("max(3, 9, 1)", "9");

  // Statistiques.
  expect("mean([1, 2, 3, 4])", "2.5");
  expect("median([5, 1, 3])", "3");
  expect("median([4, 1, 3, 2])", "2.5");
  expect("variance([2, 4, 4, 4, 5, 5, 7, 9])", "4.0");
  expect("stdev([2, 4, 4, 4, 5, 5, 7, 9])", "2.0");

  // Maths.
  expect("sqrt(2)", "1.414214");
  expect("sin(pi / 6)", "0.5");
  expect("cos(0)", "1.0");
  expect("tan(pi / 4)", "1.0");
  expect("round(degrees(asin(1)))", "90");
  expect("degrees(acos(0.5))", "60.0");
  expect("degrees(atan(1))", "45.0");
  expect("exp(1)", "2.718282");
  expect("log(e)", "1.0");
  expect("log10(1000)", "3.0");
  expect("log(8, 2)", "3.0");
  expect("floor(-2.5)", "-3");
  expect("ceil(2.1)", "3");
  expect("round(2.567, 2)", "2.57");
  expect("abs(-4)", "4");
  expect("hypot(3, 4)", "5.0");
  expect("pow(2, 0.5)", "1.414214");
  expect("2 ** 0.5", "1.414214");
  expect("radians(180)", "3.141593");
  expect("atan2(1, 1) * 4", "3.141593");

  // Entiers.
  expect("gcd(84, 36)", "12");
  expect("lcm(4, 6, 10)", "60");
  expect("isprime(97)", "True");
  expect("isprime(2147483647)", "True");
  expect("isprime(91)", "False");
  expect("factor(360)", "[2, 2, 2, 3, 3, 5]");
  expect("divisors(28)", "[1, 2, 4, 7, 14, 28]");
  expect("fact(5)", "120");
  expect("fact(20)", "2.432902e+18");
  expect("comb(5, 2)", "10");
  expect("perm(5, 2)", "20");
  expect("bin(10)", "'0b1010'");
  expect("hex(255)", "'0xff'");
  expect("oct(8)", "'0o10'");
  expect("int('ff', 16)", "255");
  expect("int('0b101', 2)", "5");
  expect("int('42')", "42");
  expect("float('3.25')", "3.25");
  expect("int(3.9)", "3");

  // Textes.
  expect("'Bonjour'.upper()", "'BONJOUR'");
  expect("upper('été')", "'ÉTÉ'");
  expect("'ÀB'.lower()", "'àb'");
  expect("'  a b  '.strip()", "'a b'");
  expect("'a b  c'.split()", "['a', 'b', 'c']");
  expect("'1,2,,3'.split(',')", "['1', '2', '', '3']");
  expect("'-'.join(['a', 'b', 'c'])", "'a-b-c'");
  expect("'banane'.replace('an', 'AN')", "'bANANe'");
  expect("'banane'.find('na')", "2");
  expect("'banane'.count('a')", "2");
  expect("'abc'.startswith('ab')", "True");
  expect("ord('A')", "65");
  expect("ord('é')", "233");
  expect("chr(233)", "'é'");
  expect("str(3.0) + str([1])", "'3.0[1]'");
  expect("type(1.5)", "'float'");
  expect("'abc'[1]", "'b'");

  // Hasard (valeurs bornées).
  expect("r = randint(1, 6)\n1 <= r and r <= 6", "True");
  expect("u = uniform(2, 3)\n2 <= u and u <= 3", "True");
  expect("choice([7, 7, 7])", "7");
  expect("m = [1, 2, 3, 4]\nshuffle(m)\nsorted(m)", "[1, 2, 3, 4]");

  // Unités.
  expect("convert(1, 'mi', 'km')", "1.609344");
  expect("convert(100, 'C', 'F')", "212.0");
  expect("convert(0, 'K', 'C')", "-273.15");
  expect("convert(90, 'km/h', 'm/s')", "25.0");
  expect("convert(1, 'kg', 'm')", "!une masse");
  expect("convert(1, 'xx', 'm')", "!inconnue");
  expect("c2f(37)", "98.6");
  expect("f2c(212)", "100.0");

  // Aide.
  expect("help(sqrt)", "sqrt(x)\nRacine carrée de x.");
  expect("help('convert')", "convert(x, \"km\", \"mi\")\nConvertit x : longueurs (m km cm mm mi ft in yd nmi), masses (kg g mg t lb oz), durées (s ms min h j), vitesses (m/s km/h mph kn), aires (m2 km2 cm2 ha a), volumes (L mL cL m3 cm3 gal), énergies (J kJ cal kcal Wh kWh eV), pressions (Pa hPa bar atm mmHg psi), angles (deg rad grad tr), données (o ko Mo Go Kio Mio), températures (C F K).");
  expect("help(truc)", "Pas d'aide pour « truc ». Tapez help() pour la liste.");
  {
    const char* h = run("help()");
    bool ok = strstr(h, "Maths : ") && strstr(h, "gcd") && strstr(h, "convert");
    if (ok) s_passes++;
    else {
      s_failures++;
      printf("ÉCHEC  help()\n%s\n", h);
    }
  }

  // Erreurs : message, puis la session continue.
  expect("1 / 0", "!Division par zéro");
  expect("y = ", "!expression incomplète");
  expect("inconnu + 1", "!nom inconnu « inconnu »");
  expect("[1][5]", "!Indice 5 hors de la liste");
  expect("'a' + 1", "!utilisez str()");
  expect("rect(1, 2, 3, 4, 5)", "!n'existe que dans les plugins");
  expect("while True:\n    pass\n", "!Interrompu : trop long");
  expect("def boucle(n):\n    return boucle(n + 1)\n", "");
  expect("boucle(0)", "!Trop d'appels imbriqués");
  expect("def f(a):\n    return a / 0\n", "");
  expect("f(1)", "!(dans f(), ligne 2)");
  expect("a = []\nwhile True:\n    a.append('xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx' + str(len(a)))\n", "!Mémoire épuisée");
  expect("a = 0", "");
  expect("x", "5");
  expect("carre = 3", "!déjà le nom d'une fonction");
  expect("def x():\n    pass\n", "!déjà une variable");
  expect("sqrt = 3", "!fonction intégrée");
  expect("pi = 3", "");
  expect("pi", "3");
  expect("for k in range(2):\n    k\nk", "0\n1\n1");
  expect("if True:\n    'oui'\n", "'oui'");
  expect("print(1)\n1 +", "!expression incomplète");
  expect("print(2)\n1 / 0", "2\n!Erreur : Division par zéro. (ligne 2)");

  // Beaucoup d'entrées : la mémoire de la session ne grossit pas.
  run("t = 0\nfor j in range(10):\n    t += j * 2\nt");
  uint32_t before = s_session.image().codeSize, strings = s_session.image().stringCount;
  for (int i = 0; i < 300; i++) {
    run("t = 0\nfor j in range(10):\n    t += j * 2\nt");
  }
  expect("t", "90");
  if (s_session.image().codeSize == before && s_session.image().stringCount == strings) {
    s_passes++;
  } else {
    s_failures++;
    printf("ÉCHEC  la session grossit : code %u -> %u, textes %u -> %u\n", before, s_session.image().codeSize, strings,
           s_session.image().stringCount);
  }
  // Redéfinir souvent une fonction ne remplit pas la mémoire.
  for (int i = 0; i < 200; i++) run("def g(a):\n    for i in range(a):\n        a += i\n    return a\n");
  expect("g(4)", "10");
  if (s_session.image().codeSize < 2048 / 2) {
    s_passes++;
  } else {
    s_failures++;
    printf("ÉCHEC  redéfinitions : code %u\n", s_session.image().codeSize);
  }

  // Entrées abîmées : jamais de plantage (les sanitizers arrêteraient le test).
  {
    const char* bases[] = {"def h(a, b):\n    return [a, b, a * b]\n", "for i in range(3):\n    print(i, 'x')\n",
                           "z = [1, 2, 3][1:2] + list('ab')\nz", "w = sorted([3, 1]) if 1 in [1] else 0"};
    const char alphabet[] = " \n\t()[]:=+-*/%<>!.,'\"#\\0123456789abcxyzéifdefwhilereturn_";
    uint32_t seed = 3;
    auto rnd = [&]() { return (seed = seed * 1103515245u + 12345u) >> 8; };
    char src[256];
    for (int k = 0; k < 600; k++) {
      const char* b = bases[rnd() % 4];
      int n = (int)strlen(b);
      memcpy(src, b, n + 1);
      for (int e = 0; e < 1 + (int)(rnd() % 4); e++) {
        int at = (int)(rnd() % (unsigned)(n + 1));
        char c = alphabet[rnd() % (sizeof(alphabet) - 1)];
        int r = (int)(rnd() % 3);
        if (r == 0 && n < 250) {
          memmove(src + at + 1, src + at, n - at + 1);
          src[at] = c;
          n++;
        } else if (r == 1 && at < n) {
          memmove(src + at, src + at + 1, n - at);
          n--;
        } else if (at < n) {
          src[at] = c;
        }
      }
      run(src);
    }
    s_passes++;
  }
  expect("1 + 1", "2");

  // reset : tout est oublié.
  s_session.reset();
  expect("x", "!nom inconnu « x »");
  expect("carre(2)", "!fonction inconnue « carre »");

  printf("%s (%d vérifications réussies)\n", s_failures ? "ÉCHECS" : "Tout est bon", s_passes);
  if (s_failures) printf("ÉCHECS : %d\n", s_failures);
  return s_failures ? 1 : 0;
}
