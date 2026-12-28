#!/usr/bin/env node
// Fichiers .liteworks en ligne de commande (format : docs/fichier-liteworks.md).
//
//   node scripts/liteworks-file.js pack <dossier> sortie.liteworks
//       <dossier> contient un theme.ini (+ son image) -> thème ;
//                  un fichier .lsc                    -> extension ;
//                  des sous-dossiers de ce type       -> pack.
//       Un liteworks.json présent dans le dossier complète le manifeste
//       (auteur, version, description…).
//   node scripts/liteworks-file.js unpack entree.liteworks <dossier>
//       vérifie le fichier puis extrait son contenu.
//   node scripts/liteworks-file.js info entree.liteworks
"use strict";
const fs = require("fs");
const path = require("path");
const zlib = require("zlib");
const LiteworksFile = require("../web/js/lib/liteworks-file.js");
const LiteScript = (() => {
  try {
    return require("../web/js/litescript/compiler.js");
  } catch (e) {
    return null;
  }
})();

const readJson = (file) => (fs.existsSync(file) ? JSON.parse(fs.readFileSync(file, "utf8")) : {});

// Dossier -> description d'un élément (pour writeTheme / writePlugin / writePack).
function itemFromFolder(dir) {
  const extra = readJson(path.join(dir, "liteworks.json"));
  delete extra.format;
  delete extra.type;
  const ini = path.join(dir, "theme.ini");
  if (fs.existsSync(ini)) {
    const text = fs.readFileSync(ini, "utf8");
    const values = require("../web/js/lib/theme-ini.js").parse(text, ini);
    let image = null;
    if (values.image) {
      const file = path.join(dir, values.image);
      if (!fs.existsSync(file)) throw new Error(`${ini} : image introuvable « ${values.image} »`);
      image = { name: values.image, data: new Uint8Array(fs.readFileSync(file)) };
    }
    if (!extra.id) extra.id = LiteworksFile.slug(path.basename(dir));
    return { type: "theme", ini: text, values, image, manifest: extra };
  }
  const lsc = fs.readdirSync(dir).filter((f) => f.endsWith(".lsc"));
  if (lsc.length === 1) {
    const source = fs.readFileSync(path.join(dir, lsc[0]), "utf8");
    const meta = require("../web/js/lib/lsc-header.js").read(source).meta;
    if (!extra.id && !meta.id) extra.id = LiteworksFile.slug(path.basename(lsc[0], ".lsc"), 15);
    return { type: "extension", source, meta, manifest: extra };
  }
  if (lsc.length > 1) throw new Error(`${dir} : plusieurs fichiers .lsc (un seul par extension ; faites un sous-dossier par plugin pour un pack).`);
  return null;
}

function pack(dir, out) {
  if (!fs.existsSync(dir) || !fs.statSync(dir).isDirectory()) throw new Error(`Dossier introuvable : ${dir}`);
  let bytes;
  const single = itemFromFolder(dir);
  if (single) {
    bytes = single.type === "theme" ? LiteworksFile.writeTheme(single) : LiteworksFile.writePlugin(single);
  } else {
    const items = [];
    for (const sub of fs.readdirSync(dir).sort()) {
      const p = path.join(dir, sub);
      if (sub.startsWith(".") || sub.startsWith("_") || !fs.statSync(p).isDirectory()) continue;
      const item = itemFromFolder(p);
      if (item) items.push(item);
    }
    if (!items.length) throw new Error(`${dir} : ni theme.ini, ni .lsc, ni sous-dossier de thème / d'extension.`);
    const extra = readJson(path.join(dir, "liteworks.json"));
    bytes = LiteworksFile.writePack(items, Object.assign({ nom: path.basename(path.resolve(dir)) }, extra));
  }
  check(bytes);
  fs.writeFileSync(out, bytes);
  console.log(`${out} : ${Math.round(bytes.length / 1024)} Ko`);
}

function check(bytes) {
  return LiteworksFile.read(bytes, { inflate: zlib.inflateRawSync, compile: LiteScript ? LiteScript.compile : null });
}

function describe(r) {
  const m = r.manifest;
  console.log(`${m.type} « ${m.nom} »${m.version ? ` v${m.version}` : ""}${m.auteur ? ` par ${m.auteur}` : ""}`);
  for (const it of r.items) {
    const im = it.manifest;
    const what = it.type === "theme" ? `thème${it.image ? `, image ${it.image.name} (${Math.round(it.image.data.length / 1024)} Ko)` : ", dégradé"}` : `extension, ${it.source.length} caractères`;
    console.log(`  - ${im.nom} (${im.id || "?"}) : ${what}${im.credits ? ` — ${Object.values(im.credits).join(", ")}` : ""}${im.personnel ? " — image personnelle" : ""}`);
  }
}

function unpack(file, dir) {
  const bytes = new Uint8Array(fs.readFileSync(file));
  describe(check(bytes));
  for (const e of LiteworksFile.unzip(bytes, { inflate: zlib.inflateRawSync })) {
    const dest = path.join(dir, ...e.name.split("/"));
    if (!path.resolve(dest).startsWith(path.resolve(dir))) throw new Error(`Nom interdit : ${e.name}`);
    fs.mkdirSync(path.dirname(dest), { recursive: true });
    fs.writeFileSync(dest, e.data);
  }
  console.log(`extrait dans ${dir}`);
}

function main() {
  const [cmd, a, b] = process.argv.slice(2);
  if (cmd === "pack" && a && b) return pack(a, b);
  if (cmd === "unpack" && a && b) return unpack(a, b);
  if (cmd === "info" && a) return describe(check(new Uint8Array(fs.readFileSync(a))));
  console.error("Usage :\n  node scripts/liteworks-file.js pack <dossier> sortie.liteworks\n" +
    "  node scripts/liteworks-file.js unpack entree.liteworks <dossier>\n  node scripts/liteworks-file.js info entree.liteworks");
  process.exit(2);
}

module.exports = { itemFromFolder };

if (require.main === module) {
  try {
    main();
  } catch (e) {
    console.error(e.message);
    process.exit(1);
  }
}
