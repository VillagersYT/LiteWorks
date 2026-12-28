#include "script/console_help.h"

namespace lw::script {

namespace {

const char* const kCategories[] = {"Mots-clés",   "Maths",  "Entiers",       "Conversions de type",
                                   "Hasard",      "Listes", "Statistiques",  "Textes",
                                   "Unités",      "Console",  "Symboles et touches"};
enum : uint8_t { KW, MATHS, INTS, TYPES, RAND, LISTS, STATS, TEXT, UNITS, CONSOLE, SYMB };

const HelpEntry kHelp[] = {
    // Mots-clés.
    {"if", KW, "if ", "if condition:", "Exécute le bloc si la condition est vraie."},
    {"elif", KW, "elif ", "elif condition:", "Sinon, si cette condition est vraie."},
    {"else", KW, "else:", "else:", "Sinon (dernier cas d'un if)."},
    {"for", KW, "for i in range(", "for i in range(n):", "Répète le bloc pour i = 0, 1 ... n-1 (ou chaque élément d'une liste)."},
    {"while", KW, "while ", "while condition:", "Répète le bloc tant que la condition est vraie."},
    {"def", KW, "def ", "def nom(a, b):", "Définit une fonction (gardée pour toute la session)."},
    {"return", KW, "return ", "return valeur", "Renvoie une valeur depuis une fonction."},
    {"in", KW, " in ", "x in liste", "Vrai si x est dans la liste (ou le texte)."},
    {"and", KW, " and ", "a and b", "Vrai si a et b sont vrais."},
    {"or", KW, " or ", "a or b", "Vrai si a ou b est vrai."},
    {"not", KW, "not ", "not a", "Contraire de a."},
    {"True", KW, "True", "True", "Vrai."},
    {"False", KW, "False", "False", "Faux."},
    {"None", KW, "None", "None", "Rien (valeur d'une fonction sans return)."},
    {"break", KW, "break", "break", "Sort de la boucle."},
    {"continue", KW, "continue", "continue", "Passe au tour suivant de la boucle."},
    {"pass", KW, "pass", "pass", "Instruction vide."},
    {"global", KW, "global ", "global x", "Dans une fonction : x désigne la variable globale."},
    {"range", KW, "range(", "range(début, fin, pas)", "Entiers de début (0) à fin exclue ; liste hors d'un for."},
    // Maths.
    {"sqrt", MATHS, "sqrt(", "sqrt(x)", "Racine carrée de x."},
    {"pow", MATHS, "pow(", "pow(x, y)", "x puissance y (comme x ** y)."},
    {"exp", MATHS, "exp(", "exp(x)", "Exponentielle de x."},
    {"log", MATHS, "log(", "log(x) / log(x, b)", "Logarithme népérien (ln), ou en base b."},
    {"log10", MATHS, "log10(", "log10(x)", "Logarithme décimal."},
    {"sin", MATHS, "sin(", "sin(x)", "Sinus (x en radians)."},
    {"cos", MATHS, "cos(", "cos(x)", "Cosinus (x en radians)."},
    {"tan", MATHS, "tan(", "tan(x)", "Tangente (x en radians)."},
    {"asin", MATHS, "asin(", "asin(x)", "Arc sinus, en radians."},
    {"acos", MATHS, "acos(", "acos(x)", "Arc cosinus, en radians."},
    {"atan", MATHS, "atan(", "atan(x)", "Arc tangente, en radians."},
    {"atan2", MATHS, "atan2(", "atan2(y, x)", "Angle du point (x, y), en radians."},
    {"degrees", MATHS, "degrees(", "degrees(x)", "Radians vers degrés."},
    {"radians", MATHS, "radians(", "radians(x)", "Degrés vers radians."},
    {"hypot", MATHS, "hypot(", "hypot(x, y)", "Longueur sqrt(x² + y²)."},
    {"floor", MATHS, "floor(", "floor(x)", "Partie entière (arrondi vers le bas)."},
    {"ceil", MATHS, "ceil(", "ceil(x)", "Arrondi vers le haut."},
    {"round", MATHS, "round(", "round(x) / round(x, n)", "Arrondi à l'entier, ou à n décimales."},
    {"abs", MATHS, "abs(", "abs(x)", "Valeur absolue."},
    {"min", MATHS, "min(", "min(a, b, ...) / min(liste)", "Plus petite valeur."},
    {"max", MATHS, "max(", "max(a, b, ...) / max(liste)", "Plus grande valeur."},
    {"pi", MATHS, "pi", "pi", "3.141593"},
    {"e", MATHS, "e", "e", "2.718282 (base des exponentielles)."},
    {"tau", MATHS, "tau", "tau", "2 pi"},
    // Entiers.
    {"gcd", INTS, "gcd(", "gcd(a, b, ...)", "PGCD."},
    {"lcm", INTS, "lcm(", "lcm(a, b, ...)", "PPCM."},
    {"isprime", INTS, "isprime(", "isprime(n)", "Vrai si n est premier."},
    {"factor", INTS, "factor(", "factor(n)", "Facteurs premiers : factor(12) donne [2, 2, 3]."},
    {"divisors", INTS, "divisors(", "divisors(n)", "Liste des diviseurs positifs."},
    {"fact", INTS, "fact(", "fact(n)", "Factorielle n! (décimal au-delà de 12!)."},
    {"comb", INTS, "comb(", "comb(n, k)", "Combinaisons : k parmi n."},
    {"perm", INTS, "perm(", "perm(n, k)", "Arrangements de k parmi n."},
    {"//", INTS, "//", "a // b", "Quotient de la division euclidienne."},
    {"%", INTS, "%", "a % b", "Reste de la division euclidienne."},
    // Conversions de type et bases.
    {"int", TYPES, "int(", "int(x) / int(t, base)", "Entier (décimal tronqué, ou texte lu dans la base donnée)."},
    {"float", TYPES, "float(", "float(x)", "Décimal (nombre ou texte)."},
    {"str", TYPES, "str(", "str(x)", "Texte de la valeur."},
    {"bool", TYPES, "bool(", "bool(x)", "Valeur de vérité."},
    {"type", TYPES, "type(", "type(x)", "Type : 'int', 'float', 'str', 'list', 'bool'..."},
    {"bin", TYPES, "bin(", "bin(n)", "Écriture binaire : bin(5) donne '0b101'."},
    {"hex", TYPES, "hex(", "hex(n)", "Écriture hexadécimale : hex(255) donne '0xff'."},
    {"oct", TYPES, "oct(", "oct(n)", "Écriture octale : oct(8) donne '0o10'."},
    // Hasard.
    {"random", RAND, "random()", "random() / random(a, b)", "Décimal dans [0, 1[, ou entier de a à b inclus."},
    {"randint", RAND, "randint(", "randint(a, b)", "Entier au hasard de a à b inclus."},
    {"uniform", RAND, "uniform(", "uniform(a, b)", "Décimal au hasard entre a et b."},
    {"choice", RAND, "choice(", "choice(liste)", "Un élément au hasard."},
    {"shuffle", RAND, "shuffle(", "shuffle(liste)", "Mélange la liste (sur place)."},
    // Listes.
    {"len", LISTS, "len(", "len(x)", "Nombre d'éléments (ou d'octets d'un texte)."},
    {"list", LISTS, "list(", "list(x)", "Copie d'une liste, ou liste des caractères d'un texte."},
    {"sum", LISTS, "sum(", "sum(liste)", "Somme des éléments."},
    {"sorted", LISTS, "sorted(", "sorted(liste)", "Copie triée."},
    {"reversed", LISTS, "reversed(", "reversed(liste)", "Copie à l'envers."},
    {"append", LISTS, ".append(", "l.append(x)", "Ajoute x à la fin."},
    {"pop", LISTS, ".pop(", "l.pop() / l.pop(i)", "Retire et renvoie le dernier élément (ou le n° i)."},
    {"insert", LISTS, ".insert(", "l.insert(i, x)", "Insère x à la position i."},
    {"remove", LISTS, ".remove(", "l.remove(x)", "Retire la première valeur x."},
    {"index", LISTS, ".index(", "l.index(x)", "Position de la première valeur x."},
    {"count", LISTS, ".count(", "l.count(x)", "Nombre de valeurs x."},
    {"sort", LISTS, ".sort()", "l.sort()", "Trie la liste (sur place)."},
    {"reverse", LISTS, ".reverse()", "l.reverse()", "Retourne la liste (sur place)."},
    {"[a:b]", LISTS, "[:]", "l[a:b]", "Tranche : éléments a à b exclu (aussi sur un texte)."},
    // Statistiques.
    {"mean", STATS, "mean(", "mean(liste)", "Moyenne."},
    {"median", STATS, "median(", "median(liste)", "Médiane."},
    {"variance", STATS, "variance(", "variance(liste)", "Variance (de la population, comme au lycée)."},
    {"stdev", STATS, "stdev(", "stdev(liste)", "Écart type (de la population)."},
    // Textes.
    {"upper", TEXT, ".upper()", "t.upper() / upper(t)", "En majuscules."},
    {"lower", TEXT, ".lower()", "t.lower() / lower(t)", "En minuscules."},
    {"strip", TEXT, ".strip()", "t.strip()", "Sans les espaces au début et à la fin."},
    {"split", TEXT, ".split(", "t.split() / t.split(sep)", "Liste des morceaux (coupés aux espaces ou à sep)."},
    {"join", TEXT, ".join(", "sep.join(liste)", "Met bout à bout les textes de la liste, séparés par sep."},
    {"replace", TEXT, ".replace(", "t.replace(a, b)", "Remplace chaque a par b."},
    {"find", TEXT, ".find(", "t.find(a)", "Position de a dans t (-1 si absent)."},
    {"startswith", TEXT, ".startswith(", "t.startswith(a)", "Vrai si t commence par a."},
    {"endswith", TEXT, ".endswith(", "t.endswith(a)", "Vrai si t finit par a."},
    {"ord", TEXT, "ord(", "ord(c)", "Code du caractère."},
    {"chr", TEXT, "chr(", "chr(n)", "Caractère de code n."},
    // Unités.
    {"convert", UNITS, "convert(", "convert(x, \"km\", \"mi\")",
     "Convertit x : longueurs (m km cm mm mi ft in yd nmi), masses (kg g mg t lb oz), durées (s ms min h j), "
     "vitesses (m/s km/h mph kn), aires (m2 km2 cm2 ha a), volumes (L mL cL m3 cm3 gal), énergies (J kJ cal kcal "
     "Wh kWh eV), pressions (Pa hPa bar atm mmHg psi), angles (deg rad grad tr), données (o ko Mo Go Kio Mio), "
     "températures (C F K)."},
    {"c2f", UNITS, "c2f(", "c2f(x)", "Degrés Celsius vers Fahrenheit."},
    {"f2c", UNITS, "f2c(", "f2c(x)", "Degrés Fahrenheit vers Celsius."},
    // Console.
    {"print", CONSOLE, "print(", "print(a, b, ...)", "Affiche les valeurs, séparées par une espace."},
    {"help", CONSOLE, "help(", "help() / help(nom)", "Liste des outils, ou aide sur l'un d'eux."},
    {"_", CONSOLE, "_", "_", "Dernière valeur affichée."},
    {"time", CONSOLE, "time()", "time()", "Secondes écoulées depuis le lancement de LiteWorks."},
    {"millis", CONSOLE, "millis()", "millis()", "Millisecondes écoulées (pour mesurer une durée)."},
    {"clear", CONSOLE, "clear", "clear", "Efface l'écran de la console (garde les variables)."},
    {"reset", CONSOLE, "reset", "reset", "Oublie toutes les variables et fonctions."},
    // Symboles (et leurs touches dans la console).
    {"=", SYMB, "=", "=   touche i", "Affectation : x = 3. Deux fois : == (égal à ?)."},
    {":", SYMB, ":", ":   shift .", "Termine la ligne d'un if, for, while, def."},
    {"[", SYMB, "[", "[ ]   shift ( et shift )", "Liste : [1, 2, 3] ; indice : l[0]."},
    {"]", SYMB, "]", "]   shift )", "Ferme une liste ou un indice."},
    {"\"", SYMB, "\"", "\"   shift +   (alpha 0)", "Texte : \"bonjour\"."},
    {"'", SYMB, "'", "'   palette var", "Texte aussi : 'bonjour'."},
    {"_", SYMB, "_", "_   shift −   (alpha .)", "Dans les noms : ma_variable. Seul : dernière valeur."},
    {"espace", SYMB, " ", "espace   shift 0   (alpha −)", "Sépare les mots : for i in range(3)."},
    {"<", SYMB, "<", "<   shift x^y", "Plus petit que."},
    {">", SYMB, ">", ">   shift x²", "Plus grand que."},
    {"!=", SYMB, "!=", "!=   palette var", "Différent de."},
    {"<=", SYMB, "<=", "<=   palette var", "Inférieur ou égal."},
    {">=", SYMB, ">=", ">=   palette var", "Supérieur ou égal."},
    {"**", SYMB, "**", "**   touche x^y", "Puissance : 2 ** 10. Touche x² : ** 2."},
    {"#", SYMB, "#", "#   shift ÷", "Commentaire jusqu'à la fin de la ligne."},
    {"%", SYMB, "%", "%   shift ×", "Reste de la division."},
};

bool same(const char* a, int n, const char* b) {
  int i = 0;
  for (; i < n; i++) {
    if (b[i] != a[i]) return false;
  }
  return b[i] == 0;
}

}  // namespace

int helpCategoryCount() { return (int)(sizeof(kCategories) / sizeof(kCategories[0])); }
const char* helpCategory(int c) { return c >= 0 && c < helpCategoryCount() ? kCategories[c] : ""; }
int helpCount() { return (int)(sizeof(kHelp) / sizeof(kHelp[0])); }
const HelpEntry& helpEntry(int i) { return kHelp[i < 0 ? 0 : i >= helpCount() ? helpCount() - 1 : i]; }

const HelpEntry* findHelp(const char* name, int length) {
  for (const HelpEntry& e : kHelp) {
    if (same(name, length, e.name)) return &e;
  }
  return nullptr;
}

}  // namespace lw::script
