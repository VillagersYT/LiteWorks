#!/usr/bin/env node
// Compilateur LiteScript en ligne de commande (même compilateur que le site).
// Usage : node scripts/lsc.js plugin.lsc [sortie.lsb]
// Sans sortie : vérifie seulement le programme. Code de retour 1 en cas d'erreur.
"use strict";
const fs = require("fs");
const path = require("path");
const LiteScript = require("../web/js/litescript/compiler.js");

const [input, output] = process.argv.slice(2);
if (!input) {
  console.error("Usage : node scripts/lsc.js plugin.lsc [sortie.lsb]");
  process.exit(2);
}
let source;
try {
  source = fs.readFileSync(input, "utf8");
} catch (e) {
  console.error(`Impossible de lire ${input} : ${e.message}`);
  process.exit(2);
}

const result = LiteScript.compile(source);
if (!result.ok) {
  const lines = source.replace(/\r\n?/g, "\n").split("\n");
  for (const e of result.errors) {
    console.error(`${input}:${e.line}:${e.column} : erreur : ${e.message}`);
    const text = lines[e.line - 1];
    if (text !== undefined) {
      console.error("    " + text.replace(/\t/g, "    "));
      console.error("    " + " ".repeat(Math.max(0, e.column - 1)) + "^");
    }
  }
  process.exit(1);
}
if (output) {
  fs.mkdirSync(path.dirname(path.resolve(output)), { recursive: true });
  fs.writeFileSync(output, result.bytecode);
}
console.log(`${input} : ${result.bytecode.length} octets de bytecode (LiteScript ${LiteScript.version})`);
