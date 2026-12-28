// Compare le compilateur LiteScript C++ (src/script/compiler.cpp, via
// output/lsc/lscpp) au compilateur JS (web/js/litescript/compiler.js) :
// bytecode identique octet pour octet sur les plugins d'exemple et de
// nombreux extraits ; mêmes erreurs (ligne, colonne, message) sur les
// programmes invalides.
//   node scripts/lsc-compare-test.js output/lsc/lscpp
// Lancé par scripts/lsc-compare-test.sh.
"use strict";
const fs = require("fs");
const os = require("os");
const path = require("path");
const { spawnSync } = require("child_process");
const LiteScript = require("../web/js/litescript/compiler.js");

const lscpp = process.argv[2];
const dir = fs.mkdtempSync(path.join(os.tmpdir(), "lsc-compare-"));
let passes = 0, failures = 0, counter = 0;
function check(name, ok, detail) {
  if (ok) passes++;
  else {
    failures++;
    console.log("ÉCHEC  " + name + (detail ? "\n       " + detail : ""));
  }
}

function cpp(src) {
  const file = path.join(dir, "s" + counter + ".lsc");
  const out = path.join(dir, "s" + counter++ + ".lsb");
  fs.writeFileSync(file, src);
  const p = spawnSync(lscpp, [file, out], { encoding: "utf8", timeout: 20000 });
  if (p.status === 0) return { ok: true, bytecode: new Uint8Array(fs.readFileSync(out)) };
  const m = /^ERREUR (\d+):(\d+) (.*)$/m.exec(p.stdout || "");
  if (!m) return { ok: false, crash: true, out: (p.stdout || "") + (p.stderr || "") + " code " + p.status };
  return { ok: false, line: Number(m[1]), column: Number(m[2]), message: m[3] };
}

function hexDiff(a, b) {
  const n = Math.min(a.length, b.length);
  for (let i = 0; i < n; i++) {
    if (a[i] !== b[i]) return "premier écart à l'octet " + i + " (JS " + a[i] + ", C++ " + b[i] + "), tailles " + a.length + " / " + b.length;
  }
  return "tailles " + a.length + " / " + b.length;
}

// Différences de messages documentées (compiler.h) : nombre cité tel qu'écrit.
function sameMessage(js, c) {
  return js === c || js.replace(/le nombre [^ ,)]+/, "le nombre #") === c.replace(/le nombre [^ ,)]+/, "le nombre #");
}

function compare(name, src) {
  const js = LiteScript.compile(src);
  const c = cpp(src);
  if (c.crash) return check(name, false, "plantage : " + c.out);
  if (js.ok) {
    check(name, c.ok && Buffer.compare(Buffer.from(js.bytecode), Buffer.from(c.bytecode)) === 0,
      c.ok ? hexDiff(js.bytecode, c.bytecode) : "C++ : " + c.line + ":" + c.column + " " + c.message);
  } else {
    const e = js.errors[0];
    check(name + " (erreur)", !c.ok && c.line === e.line && c.column === e.column && sameMessage(e.message, c.message),
      "JS  " + e.line + ":" + e.column + " " + e.message + "\n       C++ " + (c.ok ? "compilé" : c.line + ":" + c.column + " " + c.message));
  }
}

// Plugins d'exemple.
const exemples = path.join(__dirname, "../plugins/exemples");
for (const f of fs.readdirSync(exemples).filter((f) => f.endsWith(".lsc"))) {
  compare("exemple " + f, fs.readFileSync(path.join(exemples, f), "utf8").replace(/\r\n?/g, "\n"));
}

// Extraits des tests du compilateur JS (scripts/litescript-test.js).
const testSrc = fs.readFileSync(path.join(__dirname, "litescript-test.js"), "utf8");
const snippets = [];
{
  // Programmes valides et invalides, et corps des programmes de la VM.
  const valid = /const valid = (\{[\s\S]*?\n\});/.exec(testSrc);
  if (valid) Object.values(eval("(" + valid[1] + ")")).forEach((s) => snippets.push(s));
  const invalid = /const invalid = (\[[\s\S]*?\n\]);/.exec(testSrc);
  if (invalid) eval(invalid[1]).forEach((x) => snippets.push(x[0]));
  const P = "def p(x):\n    text(x, 0, 0)\n";
  const programs = /const programs = (\[[\s\S]*?\n  \]);/.exec(testSrc);
  if (programs) eval(programs[1]).forEach((x) => snippets.push(P + x[1]));
  const errors = /const errors = (\[[\s\S]*?\n  \]);/.exec(testSrc);
  if (errors) eval(errors[1]).forEach((x) => snippets.push(P + x[1]));
}
snippets.forEach((s, i) => compare("extrait " + i + " " + JSON.stringify(s.slice(0, 40)), s));

// Extraits supplémentaires (cas limites du lexique et de la génération).
const extra = [
  "x = 1.5e3\ny = .25\nz = 1_000_000\nw = 0b1010_1010\nv = 0xFFFF_FFFF\nu = 1.\nt = 3e-7\ns = 123456789.123\n",
  "x = -2147483647 - 1\ny = -128\nz = -129\nw = 127\nq = 128\nr = -0.0\n",
  "x = 0.1\ny = 0.2\nz = 0.30000000000000004\nw = 1e38\nv = 3.4028235e38\nu = 1e-45\nt = 2.5e-300\n",
  "a = 'x' \"y\"\nb = ('long'\n  'texte')\nc = 'é\\x41\\xe9\\t\\n\\\\\\'\"'\nd = ''\ne = \"a\\\nb\"\n",
  "def f(a, b, c):\n    global g\n    g = a\n    for i in range(a):\n        for j in range(b, c, -1):\n            if i == j:\n                break\n            elif i > j:\n                continue\n            else:\n                pass\n    while a > 0:\n        a -= 1\n        if a == 3: break\n    return [a, b, c]\nx = f(5, 6, 0)\ny = g\n",
  "l = [1, 2, 3]\nfor e in l:\n    for c in 'ab':\n        l[0] += 1\nl[1] //= 2\nl[2] **= 3\nl[0] <<= 1\nl[0] >>= 1\nl[0] &= 7\nl[0] |= 8\nl[0] ^= 1\nl[0] %= 5\nl[0] *= 2\nl[0] /= 2\nl[0] -= 1\n",
  "x = 3 if True else 4 if False else 5\ny = not not x\nz = x and x or x\nw = (x or 1) and (x and 2)\n",
  "x = 1\nx = - x\ny = + x\nz = ~ x\nw = -x ** -2\nv = 2 ** 3 ** 2\nu = -(3)\n",
  "def update(dt):\n    clear(BLACK)\n    for i in range(10):\n        circle(i * 10, 20, 5, rgb(i * 20, 0, 0))\n    text_center(str(dt), WIDTH / 2, HEIGHT / 2, 2, ACCENT)\ndef on_back():\n    return False\n",
  "# rien\n",
  "\n\n\n",
  "x = [\n  1,\n  [2,\n   3],  # commentaire\n]\n",
  "if True:\n    if True:\n        if True:\n            x = 1\n        y = 2\n    z = 3\nw = 4\n",
  "def a():\n    return b()\ndef b():\n    return 1\nx = a()\n",
  "s = 0\nfor i in range(3):\n    s += i\nfor i in range(3):\n    s += i\nfor c in 'xyz':\n    s += 1\n",
  "x = 1 # fin\n\ty = 2\n",
  "def f(x):\n  return x\nprint_ = f(3)\n",
  "très_long_nom_accentué_ñ = 1\nΔ = 2\n",
  "x = 'a' + str(len([1, 2]))\nx = x * 3\nm = max(1, 2, 3, 4, 5, 6, 7, 8)\n",
  "a = b = c = d = 5\n",
  "def g():\n    x = 1\n    def h():\n        pass\n",
  "x = ((((((((((1))))))))))\n",
  "x = 1 +\n",
  "x = 'abc\n",
  "def f(a, a):\n    pass\n",
  "x = 0x\n",
  "x = 0b2\n",
  "x = 1e\n",
  "x = 12abc\n",
  "x = 1 @ 2\n",
  "x = 'a\\q'\n",
  "x = (1]\n",
  "x = ]\n",
  "def f():\n    return\nf()\nf(1)\n",
  "for x in 3:\n    pass\n",
  "x = [1, 2][0] = 3\n",
  "a, = 1\n",
  "if x:\npass\n",
  "x = -2147483648\ny = 2147483648\n",
  "x = 4294967295\n",
  "x = 0xFFFFFFFF\ny = 0x100000000\n",
  "while True: pass\n",
  "x = 1\nif x: y = 2\nelse: y = 3\n",
  "def f():\n    global x\n    x = 1\n    for x in range(3):\n        pass\nf()\n",
  "x = 1\ndef f():\n    for x in range(2):\n        pass\n    return x\n",
  "def f(n):\n    if n:\n        return f(n - 1)\n    return 0\n",
  "x = 'é' 'à' \"ü\"\ny = 'é'\n",
  "x = None\ny = x == None\n",
  "x = 5\nx.append(1)\nx.pop()\nx.pop(0)\n",
  "def update(dt, x):\n    pass\n",
  "text = 3\n",
  "x = PI * 2\ny = -PI\n",
  "x = -1.5\ny = -0.0\nz = -1e10\n",
  "x = 1 if 2 else\n",
  "x = 1 < 2 == 3\n",
  "x = a b\n",
  "x = (1,)\n",
  "def f(x) -> int:\n    pass\n",
  "x = lambda: 1\n",
  "x = 1\n  \n# ok\nx = 2\n",
  "x = 1 \\\n  + 2\n",
  "x = 3\ndel x\n",
];
extra.forEach((s, i) => compare("supplément " + i + " " + JSON.stringify(s.slice(0, 40)), s));

// Grands programmes générés : beaucoup de textes, de globales, de fonctions.
{
  let s = "";
  for (let i = 0; i < 120; i++) s += "v" + i + " = 'texte " + i + "' + str(" + i + ")\n";
  for (let i = 0; i < 40; i++) s += "def f" + i + "(a, b):\n    t = a\n    for i in range(b):\n        t += i * " + i + "\n    return t\n";
  for (let i = 0; i < 40; i++) s += "v" + i + " = f" + i + "(" + i + ", 3)\n";
  compare("généré : 120 globales, 40 fonctions", s);
  let big = "";
  for (let i = 0; i < 130; i++) big += "w" + i + " = " + i + "\n";
  compare("généré : trop de globales", big);
  let longStr = "x = '" + "a".repeat(4001) + "'\n";
  compare("généré : texte trop long", longStr);
  let deep = "x = 1\n";
  for (let i = 0; i < 12; i++) deep += " ".repeat(i * 2) + "if x:\n";
  deep += " ".repeat(24) + "x = 2\n";
  compare("généré : blocs imbriqués", deep);
}

// Sources abîmées au hasard (insertion, suppression, remplacement de
// caractères) : même résultat des deux côtés, sans plantage.
{
  const bases = fs.readdirSync(exemples).filter((f) => f.endsWith('.lsc'))
    .map((f) => fs.readFileSync(path.join(exemples, f), "utf8").replace(/\r\n?/g, "\n")).concat(extra);
  const alphabet = " \n\t()[]:=+-*/%<>!.,'\"#\\0123456789abcxyzéifdefwhilereturn_";
  let seed = 7;
  const rand = () => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff;
  const runs = Number(process.env.LSC_FUZZ || 400);
  let bad = 0;
  for (let k = 0; k < runs; k++) {
    let src = bases[Math.floor(rand() * bases.length)];
    const edits = 1 + Math.floor(rand() * 3);
    for (let e = 0; e < edits; e++) {
      const at = Math.floor(rand() * (src.length + 1));
      const r = rand();
      const ch = alphabet[Math.floor(rand() * alphabet.length)];
      if (r < 0.4) src = src.slice(0, at) + ch + src.slice(at);
      else if (r < 0.7) src = src.slice(0, at) + src.slice(at + 1);
      else src = src.slice(0, at) + ch + src.slice(at + 1);
    }
    const before = failures;
    compare('abîmé ' + k, src);
    if (failures > before && ++bad >= 5) break;
  }
}

fs.rmSync(dir, { recursive: true, force: true });
console.log((failures ? "ÉCHECS : " + failures : "Tout est bon") + " (" + passes + " comparaisons réussies)");
process.exit(failures ? 1 : 0);
