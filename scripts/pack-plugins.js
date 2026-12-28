#!/usr/bin/env node
// Empaquette des plugins LiteScript (.lsc) en données externes LWPK avec une
// section PLUG (voir docs/format-donnees.md), pour essayer des plugins sans
// le site :
//
//   node scripts/pack-plugins.js sortie.bin [thèmes.bin] plugin1.lsc plugin2.lsc ...
//   LW_THEMES=sortie.bin make run-sim
//
// thèmes.bin (facultatif) : un fichier LWT1 (output/themes.bin) ou LWPK dont
// les sections THEM et CONF sont reprises telles quelles.
//
// Chaque plugin est décrit par les commentaires de son en-tête :
//   # nom : Casse-briques            (24 octets UTF-8 au plus)
//   # description : Cassez tout !    (40 octets au plus)
//   # couleur : #F97316              (teinte de la tuile)
//   # id : casse-briques             (facultatif : nom du fichier par défaut)
//   # icone :                        (puis jusqu'à 32 lignes « #   ..##.. »,
//   #   ..####..                      « # » ou « X » = pixel allumé ; un dessin
//   #   .#....#.                      plus petit est agrandi et centré)
"use strict";
const fs = require("fs");
const path = require("path");
const LiteScript = require("../web/js/litescript/compiler.js");

const MAX_PLUGINS = 8;
const ENTRY_SIZE = 224;

function fail(message) {
  console.error(message);
  process.exit(1);
}

function align4(n) {
  return (n + 3) & ~3;
}

// Champ texte de taille fixe, coupé sans casser un caractère UTF-8.
function fixedText(text, size) {
  const out = Buffer.alloc(size);
  let bytes = Buffer.from(text, "utf8");
  if (bytes.length > size - 1) {
    let n = size - 1;
    while (n > 0 && (bytes[n] & 0xc0) === 0x80) n--;
    bytes = bytes.subarray(0, n);
  }
  bytes.copy(out);
  return out;
}

function readHeader(source) {
  const meta = {};
  const art = [];
  let inIcon = false;
  for (const raw of source.replace(/\r\n?/g, "\n").split("\n")) {
    const line = raw.trim();
    if (!line.startsWith("#")) {
      if (line === "") continue;
      break;  // fin de l'en-tête : première ligne de code
    }
    const body = line.slice(1);
    if (inIcon) {
      const m = /^\s*([.#X ]+)\s*$/.exec(body);
      if (m && /[.#X]/.test(m[1]) && art.length < 32) {
        art.push(m[1].replace(/ /g, "."));
        continue;
      }
      inIcon = false;
    }
    const kv = /^\s*([a-zéè]+)\s*:\s*(.*)$/i.exec(body);
    if (!kv) continue;
    const key = kv[1].toLowerCase().replace("ô", "o");
    if (key === "icone" || key === "icône") inIcon = true;
    else meta[key] = kv[2].trim();
  }
  return { meta, art };
}

// Dessin ASCII -> 32x32 à 1 bit par pixel (bit de poids fort à gauche).
function iconBits(art) {
  const icon = Buffer.alloc(128);
  if (!art.length) return icon;
  const h = art.length, w = Math.max(...art.map((l) => l.length));
  if (w > 32) fail("icône trop large (32 colonnes au maximum)");
  const scale = Math.max(1, Math.floor(32 / Math.max(w, h)));
  const ox = Math.floor((32 - w * scale) / 2), oy = Math.floor((32 - h * scale) / 2);
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < art[y].length; x++) {
      if (art[y][x] !== "#" && art[y][x] !== "X") continue;
      for (let dy = 0; dy < scale; dy++) {
        for (let dx = 0; dx < scale; dx++) {
          const px = ox + x * scale + dx, py = oy + y * scale + dy;
          icon[py * 4 + (px >> 3)] |= 0x80 >> (px & 7);
        }
      }
    }
  }
  return icon;
}

function parseColor(v, where) {
  if (!v) return 0x64748b;
  const m = /^#?([0-9a-f]{6})$/i.exec(v);
  if (!m) fail(`${where} : couleur invalide « ${v} » (attendu #RRGGBB)`);
  return parseInt(m[1], 16);
}

// Sections THEM / CONF d'un fichier existant.
function readSections(file) {
  const data = fs.readFileSync(file);
  const tag = data.toString("latin1", 0, 4);
  if (tag === "LWT1") return [["THEM", data]];
  if (tag !== "LWPK") fail(`${file} : ni LWT1 ni LWPK`);
  const sections = [];
  const count = data.readUInt16LE(6);
  for (let i = 0; i < count; i++) {
    const e = 12 + i * 12;
    const name = data.toString("latin1", e, e + 4);
    const offset = data.readUInt32LE(e + 4), size = data.readUInt32LE(e + 8);
    if (name !== "PLUG") sections.push([name, data.subarray(offset, offset + size)]);
  }
  return sections;
}

const args = process.argv.slice(2);
if (args.length < 2) fail("Usage : node scripts/pack-plugins.js sortie.bin [thèmes.bin] plugin1.lsc ...");
const out = args.shift();
let sections = [];
const plugins = [];
for (const file of args) {
  if (!file.endsWith(".lsc")) {
    sections = readSections(file);
    continue;
  }
  const source = fs.readFileSync(file, "utf8");
  const r = LiteScript.compile(source);
  if (!r.ok) {
    const e = r.errors[0];
    fail(`${file}:${e.line}:${e.column} : erreur : ${e.message}`);
  }
  const { meta, art } = readHeader(source);
  const id = meta.id || path.basename(file, ".lsc");
  plugins.push({
    id,
    name: meta.nom || id,
    description: meta.description || "",
    tint: parseColor(meta.couleur, file),
    icon: iconBits(art),
    code: Buffer.from(r.bytecode),
  });
}
if (plugins.length > MAX_PLUGINS) fail(`${MAX_PLUGINS} plugins au maximum`);
const ids = new Set();
for (const p of plugins) {
  if (ids.has(p.id)) fail(`identifiant en double : ${p.id}`);
  ids.add(p.id);
}

// Section PLUG.
let cursor = align4(4 + plugins.length * ENTRY_SIZE);
const entries = Buffer.alloc(cursor);
entries.writeUInt16LE(plugins.length, 0);
const codes = [];
plugins.forEach((p, i) => {
  const e = 4 + i * ENTRY_SIZE;
  fixedText(p.id, 16).copy(entries, e);
  fixedText(p.name, 24).copy(entries, e + 16);
  fixedText(p.description, 40).copy(entries, e + 40);
  entries.writeUInt32LE(p.tint, e + 80);
  entries.writeUInt32LE(cursor, e + 84);
  entries.writeUInt32LE(p.code.length, e + 88);
  entries.writeUInt32LE(0, e + 92);
  p.icon.copy(entries, e + 96);
  const padded = Buffer.alloc(align4(p.code.length));
  p.code.copy(padded);
  codes.push(padded);
  cursor += padded.length;
});
sections.push(["PLUG", Buffer.concat([entries, ...codes])]);

// Conteneur LWPK.
const headerSize = 12 + sections.length * 12;
let offset = align4(headerSize);
const header = Buffer.alloc(offset);
header.write("LWPK", 0, "latin1");
header.writeUInt16LE(1, 4);
header.writeUInt16LE(sections.length, 6);
const chunks = [header];
sections.forEach(([tag, data], i) => {
  header.write(tag, 12 + i * 12, "latin1");
  header.writeUInt32LE(offset, 12 + i * 12 + 4);
  header.writeUInt32LE(data.length, 12 + i * 12 + 8);
  const padded = Buffer.alloc(align4(data.length));
  data.copy(padded);
  chunks.push(padded);
  offset += padded.length;
});
header.writeUInt32LE(offset, 8);
fs.mkdirSync(path.dirname(path.resolve(out)), { recursive: true });
fs.writeFileSync(out, Buffer.concat(chunks));
console.log(`${out} : ${plugins.length} plugin(s)${sections.length > 1 ? " + " + sections.slice(0, -1).map((s) => s[0]).join(", ") : ""}, ${offset} octets`);
for (const p of plugins) console.log(`  ${p.id} « ${p.name} » : ${p.code.length} octets`);
