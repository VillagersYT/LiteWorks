// Tests de LiteScript.
//   node scripts/litescript-test.js            -> compilateur seul
//   node scripts/litescript-test.js lsrun      -> + machine virtuelle (banc
//       d'essai scripts/lsrun.cpp, voir scripts/litescript-vm-test.sh)
"use strict";
const fs = require("fs");
const os = require("os");
const path = require("path");
const { spawnSync } = require("child_process");
const LiteScript = require("../web/js/litescript/compiler.js");

let failures = 0, passes = 0;
function check(name, ok, detail) {
  if (ok) {
    passes++;
  } else {
    failures++;
    console.log("ÉCHEC  " + name + (detail ? "\n       " + detail : ""));
  }
}

// --- Cohérence avec src/script/bytecode.h ------------------------------------

{
  const header = fs.readFileSync(path.join(__dirname, "../src/script/bytecode.h"), "utf8");
  const ops = /enum Op : uint8_t \{([\s\S]*?)\};/.exec(header)[1]
    .split("\n").map((l) => l.replace(/\/\/.*$/, "").trim().replace(/,$/, "")).filter(Boolean)
    .map((l) => l.split("=")[0].trim());
  const opNames = ops.filter((n) => n !== "OpCount");
  const js = LiteScript._internals.OP;
  const jsNames = Object.keys(js).sort((a, b) => js[a] - js[b]);
  check("opcodes : même nombre", opNames.length === jsNames.length, opNames.length + " / " + jsNames.length);
  jsNames.forEach((n, i) => {
    const cpp = "Op" + n.toLowerCase().replace(/(^|_)([a-z0-9])/g, (m, a, c) => c.toUpperCase());
    check("opcode " + n, js[n] === i + 1, "numéro " + js[n]);
    void cpp;
  });
  const builtins = /enum Builtin : uint8_t \{([\s\S]*?)\};/.exec(header)[1]
    .split("\n").map((l) => l.replace(/\/\/.*$/, "").trim().replace(/,$/, "")).filter(Boolean)
    .map((l) => l.split("=")[0].trim()).filter((n) => n !== "BuiltinCount");
  check("fonctions intégrées : même nombre", builtins.length === LiteScript._internals.BUILTINS.length,
    builtins.length + " / " + LiteScript._internals.BUILTINS.length);
  LiteScript._internals.BUILTINS.forEach((b, i) => check("fonction intégrée " + b[0], b[1] === i));
}

// --- Compilateur : programmes valides ----------------------------------------

const exemples = path.join(__dirname, "../plugins/exemples");
if (fs.existsSync(exemples)) {
  for (const f of fs.readdirSync(exemples).filter((f) => f.endsWith(".lsc"))) {
    const r = LiteScript.compile(fs.readFileSync(path.join(exemples, f), "utf8"));
    check("exemple " + f, r.ok, JSON.stringify(r.errors));
  }
}

const valid = {
  "vide": "",
  "commentaires": "# rien\n\n   # indenté\n",
  "fonctions": "def f(a, b):\n    return a + b\nx = f(1, 2)\n",
  "appel avant définition": "x = g()\ndef g():\n    return 1\n",
  "bloc sur une ligne": "x = 1\nif x: x = 2\nwhile x > 0: x -= 1\n",
  "global": "n = 0\ndef inc():\n    global n\n    n += 1\ninc()\n",
  "global déclaré seulement en fonction": "def f():\n    global z\n    z = 3\nf()\ny = z\n",
  "listes": "a = [1, 2, [3, 4]]\na[0] = 5\na[2][1] += 1\na.append(6)\nb = a.pop()\nc = a.pop(0)\n",
  "for": "s = 0\nfor i in range(10):\n    s += i\nfor i in range(10, 0, -2):\n    s -= i\nfor c in 'abc':\n    pass\n",
  "imbrications": "def f(n):\n    t = 0\n    for i in range(n):\n        for j in range(i):\n            if j % 2 == 0:\n                continue\n            t += j\n        if t > 100:\n            break\n    return t\n",
  "expressions": "x = 1 if 2 > 1 else 0\ny = not x and (x or 3)\nz = -x ** 2 + ~5 & 0xFF | 1 << 3\nw = 'a' + \"b\" 'c'\n",
  "constantes": "c = ACCENT\nk = LEFT + K0 + EXE\nw = WIDTH / 2 + PI\n",
  "dessin": "def update(dt):\n    clear(BLACK)\n    text('x', 1, 2)\n    text_center('y', 3, 4, 2)\n    text('z', 1, 2, 1, RED)\n    glass(0, 0, 10, 10)\n    glass(0, 0, 10, 10, 4)\n",
  "on_back": "def on_back():\n    return True\n",
  "update sans paramètre": "def update():\n    pass\n",
  "parenthèses sur plusieurs lignes": "x = (1 +\n     2)\ny = [1,\n  2,\n]\n",
  "affectation en chaîne": "a = b = c = 0\n",
  "tabulations": "if True:\n\tx = 1\n",
  "accents dans les noms": "vitesse_éclair = 3\n",
  "fin de fichier sans saut de ligne": "x = 1",
  "texte avec accents": "t = 'Équipe très forte ✓'\n",
};
for (const [name, src] of Object.entries(valid)) {
  const r = LiteScript.compile(src);
  check("valide : " + name, r.ok && r.bytecode instanceof Uint8Array, JSON.stringify(r.errors));
  if (r.ok) {
    const b = r.bytecode;
    check("valide : " + name + " (en-tête)", b[0] === 0x4c && b[1] === 0x53 && b[2] === 0x42 && b[3] === 0x31 && b.length % 4 === 0);
  }
}

// --- Compilateur : erreurs ---------------------------------------------------
// [source, ligne attendue, morceau du message attendu]

const invalid = [
  ["x = ", 1, "expression incomplète"],
  ["x = 1\ny = (2 + 3\n", 2, "jamais refermé"],
  ["if x\n    y = 1\n", 1, "« : » attendu"],
  ["y = z + 1\n", 1, "nom inconnu « z »"],
  ["x = 1\n  y = 2\n", 2, "retrait"],
  ["if True:\n        x = 1\n    y = 2\n", 3, "indentation incohérente"],
  ["while True:\nx = 1\n", 2, "bloc vide ou non indenté"],
  ["print('a')\n", 1, "print()"],
  ["a, b = 1, 2\n", 1, "affectation multiple"],
  ["rect(1, 2)\n", 1, "rect() attend 5 arguments, 2 donnés"],
  ["def f(a):\n    return a\nf(1, 2)\n", 3, "f() attend 1 argument, 2 donnés"],
  ["x = 'abc\n", 1, "texte non terminé"],
  ["def update(a, b):\n    pass\n", 1, "au plus un paramètre"],
  ["break\n", 1, "en dehors d'une boucle"],
  ["return 1\n", 1, "return en dehors d'une fonction"],
  ["x = 1 < 2 < 3\n", 1, "comparaisons enchaînées"],
  ["x = 0\nx.foo()\n", 2, "méthode « .foo() » inconnue"],
  ["import math\n", 1, "import"],
  ["class A:\n    pass\n", 1, "classes"],
  ["x = {}\n", 1, "dictionnaires"],
  ["x = 1\nif x = 2:\n    pass\n", 2, ""],
  ["def f():\n    def g():\n        pass\n", 2, "imbriquées"],
  ["def f():\n    pass\ndef f():\n    pass\n", 3, "définie deux fois"],
  ["rect = 3\n", 1, "fonction intégrée"],
  ["LEFT = 3\n", 1, "constante intégrée"],
  ["x = range(3)\n", 1, "range()"],
  ["for i in range():\n    pass\n", 1, "range attend 1 à 3 arguments"],
  ["x = true\n", 1, "écrivez True"],
  ["x = 012\n", 1, "ne commence pas par 0"],
  ["x = 99999999999\n", 1, "trop grand"],
  ["x = [i for i in range(3)]\n", 1, "compréhension"],
  ["x = [1, 2][0:1]\n", 1, "tranches"],
  ["x = 1 ! 2\n", 1, "not"],
  ["def f(a=1):\n    pass\n", 1, "valeurs par défaut"],
  ["x = random(3)\n", 1, "random()"],
  ["x = f\ndef f():\n    pass\n", 1, "est une fonction"],
  ["x = 1\nx()\n", 2, "est une variable"],
  ["x = 1\nfoo()\n", 2, "fonction inconnue « foo »"],
  ["x = 'a' 3\n", 1, "fin de ligne attendue"],
  ["global x\n", 1, "à l'intérieur d'une fonction"],
  ["def on_back(x):\n    pass\n", 1, "on_back"],
  ["x = (1, 2)\n", 1, "tuples"],
  ["x = 1\nelse:\n    pass\n", 2, "sans « if »"],
];
for (const [src, line, part] of invalid) {
  const r = LiteScript.compile(src);
  const e = r.errors[0] || {};
  check("erreur : " + JSON.stringify(src), !r.ok && r.bytecode === null && e.line === line && e.message.includes(part) && e.column >= 1,
    JSON.stringify(r.errors));
}
check("erreur : source non texte", !LiteScript.compile(null).ok);
check("version", typeof LiteScript.version === "string");

// --- Machine virtuelle ----------------------------------------------------------

const lsrun = process.argv[2];
if (lsrun) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "litescript-"));
  let counter = 0;
  function run(src, frames, keys, bytecode) {
    let code = bytecode;
    if (!code) {
      const r = LiteScript.compile(src);
      if (!r.ok) return { out: "COMPILATION " + JSON.stringify(r.errors), status: 0 };
      code = r.bytecode;
    }
    const file = path.join(dir, "t" + counter++ + ".lsb");
    fs.writeFileSync(file, code);
    const p = spawnSync(lsrun, [file, String(frames || 1), keys || ""], { encoding: "utf8", timeout: 20000 });
    return { out: (p.stdout || "") + (p.stderr || ""), status: p.status };
  }
  const P = "def p(x):\n    text(x, 0, 0)\n";
  function lines(out) {
    return out.split("\n").filter((l) => l && !l.startsWith("STATS") && !l.startsWith("STORE"));
  }

  const programs = [
    ["arithmétique entière",
      "p(1 + 2)\np(7 // 2)\np(-7 // 2)\np(-7 % 3)\np(7 % -3)\np(2 ** 10)\np(0xFF)\np(5 & 3)\np(1 << 4)\np(-16 >> 2)\np(~0)\np(2147483647 + 1)\np(abs(-5))\np(-2 ** 2)\np(7 - 10)\np(6 * 7)",
      ["3", "3", "-4", "2", "-2", "1024", "255", "1", "16", "-4", "-1", "-2147483648", "5", "-4", "-3", "42"]],
    ["décimaux",
      "p(7 / 2)\np(2 ** -1)\np(0.1 + 0.2)\np(10 / 3)\np(1e10)\np(3.0)\np(int(3.9))\np(int(-3.9))\np(round(2.5))\np(round(-2.5))\np(floor(-1.5))\np(sqrt(16))\np(-0.5)\np(1.5e-5)\np(100.25)\np(float(2))",
      ["3.5", "0.5", "0.3", "3.333333", "1.0e+10", "3.0", "3", "-3", "3", "-3", "-2", "4.0", "-0.5", "1.5e-05", "100.25", "2.0"]],
    ["fonctions mathématiques",
      "p(round(sin(PI / 2) * 1000))\np(round(cos(0) * 1000))\np(round(atan2(1, 1) * 1000))\np(round(2 ** 0.5 * 10000))\np(min(3, 1, 2))\np(max([4, 9, 2]))\np(rgb(255, 128, 0))\np(rgb(300, -5, 1.9))",
      ["1000", "1000", "785", "14142", "1", "9", "16744448", "16711681"]],
    ["textes",
      "a = 'Bon' + 'jour'\np(a)\np(len(a))\np(a[0] + a[-1])\np('ab' * 3)\np(str(42) + str(1.5) + str(True) + str(None))\np('abc' == 'ab' + 'c')\np('abc' < 'abd')\np(int('-12') + 1)\nfor c in 'xy':\n    p(c)\np('é')",
      ["Bonjour", "7", "Br", "ababab", "421.5TrueNone", "True", "True", "-11", "x", "y", "é"]],
    ["listes",
      "a = [1, 2, 3]\na.append(4)\np(len(a))\np(a[-1])\na[0] = 10\np(a)\np(a.pop())\np(a.pop(0))\np(a)\nb = [0] * 3 + [7]\np(b)\nm = [[1, 2], [3, 4]]\nm[1][0] += 5\np(m[1][0])\np(m)\nt = 0\nfor v in a:\n    t += v\np(t)\np(a == a)\np([] == [])\np(['x', 1.5])\nif []:\n    p('vrai')\nelse:\n    p('faux')",
      ["4", "4", "[10, 2, 3, 4]", "4", "10", "[2, 3]", "[0, 0, 0, 7]", "8", "[[...], [...]]", "5", "True", "False", "['x', 1.5]", "faux"]],
    ["contrôle",
      "i = 0\nwhile True:\n    i += 1\n    if i < 3:\n        continue\n    if i > 5:\n        break\np(i)\ns = ''\nfor k in range(10, 0, -3):\n    s = s + str(k) + ' '\np(s)\nfor k in range(3):\n    pass\np(k)\nx = 5\nif x < 3:\n    p('a')\nelif x < 6:\n    p('b')\nelse:\n    p('c')\np(0 or 'défaut')\np(2 and 3)\np(None and 1)\np('oui' if x > 1 else 'non')\np(not 0)",
      ["6", "10 7 4 1 ", "2", "b", "défaut", "3", "None", "oui", "True"]],
    ["fonctions et portées",
      "n = 1\ndef fib(k):\n    if k < 2:\n        return k\n    return fib(k - 1) + fib(k - 2)\np(fib(15))\ndef locale():\n    n = 50\n    return n\np(locale())\np(n)\ndef inc():\n    global n\n    n += 1\ninc()\ninc()\np(n)\ndef rien():\n    pass\np(rien())\ndef boucle():\n    for i in range(100):\n        if i == 7:\n            return i\np(boucle())",
      ["610", "50", "1", "3", "None", "7"]],
    ["mémoire : ramasse-miettes",
      "garde = []\nfor i in range(40):\n    garde.append('n' + str(i))\nfor i in range(3000):\n    tmp = 'déchet ' * 10 + str(i)\n    l = [i, i, i, i, i, i]\np(len(garde))\np(garde[0] + garde[39])\np(tmp)",
      ["40", "n0n39", "déchet déchet déchet déchet déchet déchet déchet déchet déchet déchet 2999"]],
  ];
  for (const [name, body, expected] of programs) {
    const r = run(P + body);
    const got = lines(r.out);
    check("vm : " + name, r.status === 0 && JSON.stringify(got) === JSON.stringify(expected),
      "attendu " + JSON.stringify(expected) + "\n       obtenu  " + JSON.stringify(got) + (r.status ? " (code " + r.status + ")" : ""));
  }

  // Erreurs d'exécution : message et ligne.
  const errors = [
    ["division par zéro", "x = 0\ny = 1\nz = y / x\n", 3, "Division par zéro"],
    ["modulo zéro", "x = 5 % 0\n", 1, "modulo"],
    ["indice", "a = [1]\nb = a[3]\n", 2, "Indice 3 hors de la liste (taille 1)"],
    ["indice texte", "a = 'ab'\nb = a[-3]\n", 2, "hors du texte"],
    ["type +", "x = 'score : ' + 3\n", 1, "impossible entre texte et entier (utilisez str())"],
    ["type comparaison", "x = 'a' < 1\n", 1, "Comparaison"],
    ["boucle infinie (init)", "x = 0\nwhile True:\n    x += 1\n", 2, "trop de temps"],
    ["boucle infinie (update)", "def update(dt):\n    while True:\n        pass\n", 2, "trop de temps"],
    ["récursion", "def f(n):\n    return f(n + 1)\nf(0)\n", 2, "Trop d'appels imbriqués"],
    ["avant affectation (globale)", "def update(dt):\n    p(score)\nif False:\n    score = 1\n", 2, "« score » est utilisé avant d'avoir une valeur"],
    ["avant affectation (locale)", "def f():\n    if False:\n        v = 1\n    return v\nf()\n", 4, "Variable locale"],
    ["mémoire", "a = []\nwhile True:\n    a.append('xxxxxxxxxxxxxxxxxxxxxxxx' + str(len(a)))\n", 3, "Mémoire du plugin épuisée"],
    ["liste trop longue", "a = [0] * 2000\n", 1, "Liste trop longue"],
    ["texte immuable", "s = 'abc'\ns[0] = 'x'\n", 2, "ne peut pas être modifié"],
    ["pop vide", "a = []\na.pop()\n", 2, "liste vide"],
    ["store_set décimal", "store_set(0, 1.5)\n", 1, "entier"],
    ["store case", "store_get(8)\n", 1, "0 à 7"],
    ["couleur", "clear('rouge')\n", 1, "Couleur attendue"],
    ["trop de dessins", "for i in range(300):\n    rect(i, 0, 1, 1, RED)\n", 2, "Trop de dessins"],
    ["range pas nul", "for i in range(0, 5, 0):\n    pass\n", 1, "pas ne peut pas être 0"],
    ["range décimal", "for i in range(0, 2.5):\n    pass\n", 1, "range() attend des entiers"],
    ["sqrt négatif", "x = sqrt(-1)\n", 1, "sqrt"],
    ["len nombre", "x = len(5)\n", 1, "len()"],
    ["random a > b", "x = random(5, 1)\n", 1, "random"],
    ["puissance négative non entière", "x = (-8) ** 0.5\n", 1, "négatif"],
    ["int texte", "x = int('12a')\n", 1, "int()"],
  ];
  for (const [name, src, line, part] of errors) {
    const r = run(P + src, 5);
    const prefixLines = 2;
    const m = /ERREUR ligne (\d+) : (.*)/.exec(r.out);
    check("vm erreur : " + name, r.status === 0 && m && Number(m[1]) === line + prefixLines && m[2].includes(part),
      r.out.trim() + (r.status ? " (code " + r.status + ")" : ""));
  }

  // update, touches, on_back, exit, store, liste d'affichage.
  {
    const src = P + "n = 0\ndef update(dt):\n    global n\n    if key_pressed(OK):\n        n += 1\n    p('n=' + str(n))\n";
    const r = run(src, 30, "5:ok 15:ok");
    check("vm : key_pressed", lines(r.out)[0] === "n=2", r.out);
    check("vm : redessin seulement si l'image change", /images=3\b/.test(r.out), r.out);
  }
  {
    const r = run(P + "def update(dt):\n    p('x')\n", 10, "3:back");
    check("vm : Retour quitte par défaut", lines(r.out).includes("RETOUR"), r.out);
  }
  {
    const r = run(P + "b = 0\ndef on_back():\n    global b\n    b += 1\n    return b < 2\ndef update(dt):\n    p(b)\n", 40, "3:back 20:back");
    check("vm : on_back garde puis quitte", lines(r.out).includes("RETOUR") && lines(r.out)[0] === "1", r.out);
  }
  {
    const r = run(P + "t = 0\ndef update(dt):\n    global t\n    t += dt\n    if t >= 160:\n        exit()\n        p('jamais')\n    p(t)\n", 100);
    check("vm : exit()", JSON.stringify(lines(r.out)) === JSON.stringify(["144", "EXIT"]), r.out);
  }
  {
    const r = run(P + "store_set(2, store_get(2) + 41)\np(store_get(2))\n", 1);
    check("vm : store_get / store_set", lines(r.out)[0] === "41" && /STORE 2=41/.test(r.out), r.out);
  }
  {
    const r = run(P + "def update(dt):\n    p(key_down(LEFT))\n", 6, "2:left");
    check("vm : key_down", lines(r.out)[0] === "False", r.out);
    const r2 = run(P + "def update(dt):\n    p(key_down(LEFT))\n", 3, "2:left");
    check("vm : key_down (maintenu)", lines(r2.out)[0] === "True", r2.out);
  }
  {
    const r = run(P + "clear(BLACK)\nrect(1, 2, 3, 4, RED)\nround_rect(0, 0, 9, 9, 2, BLUE)\ncircle(5, 5, 3, GREEN)\nring(5, 5, 3, 1, WHITE)\nline(0, 0, 9, 9, 2, YELLOW)\ntext_center('ok', 160, 100, 3, ACCENT)\nbackground()\nglass(1, 2, 3, 4)\np(text_width('abc'))\np(text_width('abc', 2))\n", 1);
    check("vm : fonctions de dessin", JSON.stringify(lines(r.out)) === JSON.stringify(["ok", "17", "34"]) && /commandes=11/.test(r.out), r.out);
  }

  // Bytecode abîmé : jamais de plantage (les sanitizers arrêteraient lsrun).
  {
    const bad = [new Uint8Array(0), new Uint8Array([1, 2, 3]), new TextEncoder().encode("LSB1" + "\0".repeat(60))];
    bad.forEach((b, i) => {
      const r = run(null, 3, "", b);
      check("vm : bytecode invalide " + i, r.status === 0 && /ERREUR/.test(r.out), r.out);
    });
    const base = LiteScript.compile(fs.readFileSync(path.join(exemples, "casse-briques.lsc"), "utf8")).bytecode
      || LiteScript.compile(P + "def update(dt):\n    p(str(dt) + 'x')\n").bytecode;
    let seed = 1;
    const rand = () => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff;
    let crashes = 0;
    const runs = Number(process.env.LS_FUZZ || 300);
    for (let k = 0; k < runs; k++) {
      const b = Uint8Array.from(base);
      const n = 1 + Math.floor(rand() * 8);
      for (let j = 0; j < n; j++) {
        const at = rand() < 0.3 ? Math.floor(rand() * 48) : Math.floor(rand() * b.length);
        b[at] = Math.floor(rand() * 256);
      }
      const r = run(null, 20, "3:left 6:ok 9:right", b);
      if (r.status !== 0) {
        crashes++;
        if (crashes <= 3) console.log("       plantage (essai " + k + ") : " + r.out.slice(0, 400));
      }
    }
    check("vm : " + runs + " bytecodes abîmés au hasard sans plantage", crashes === 0, crashes + " plantages");
  }
  fs.rmSync(dir, { recursive: true, force: true });
}

console.log((failures ? "ÉCHECS : " + failures : "Tout est bon") + " (" + passes + " vérifications réussies)");
process.exit(failures ? 1 : 0);
