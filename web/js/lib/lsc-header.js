// En-tête des fichiers .lsc (plugins LiteScript) : lignes de commentaire en
// tête de fichier, mêmes règles que scripts/pack-plugins.js et
// docs/litescript.md :
//   # nom : Casse-briques
//   # description : Cassez tout !
//   # couleur : #F97316
//   # id : casse-briques
//   # auteur : Camille             (facultatif, repris dans les .liteworks)
//   # version : 1.2                (facultatif)
//   # icone :
//   #   ..####..          (« # » ou « X » = pixel allumé ; 32x32 au plus,
//   #   .#....#.           un dessin plus petit est agrandi et centré)
//
// Module UMD : require() sous Node, window.LscHeader dans le navigateur.
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.LscHeader = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  function read(source) {
    const meta = {};
    const art = [];
    let inIcon = false;
    for (const raw of String(source).replace(/\r\n?/g, "\n").split("\n")) {
      const line = raw.trim();
      if (!line.startsWith("#")) {
        if (line === "") continue;
        break; // première ligne de code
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
      const kv = /^\s*([a-zéèô]+)\s*:\s*(.*)$/i.exec(body);
      if (!kv) continue;
      const key = kv[1].toLowerCase().replace("ô", "o");
      if (key === "icone") inIcon = true;
      else meta[key] = kv[2].trim();
    }
    return { meta, art, icon: art.length ? iconBits(art) : null };
  }

  // Dessin ASCII -> 32x32, 1 bit par pixel (bit de poids fort à gauche).
  function iconBits(art) {
    const icon = new Uint8Array(128);
    if (!art.length) return icon;
    const h = art.length, w = Math.min(32, Math.max(...art.map((l) => l.length)));
    const scale = Math.max(1, Math.floor(32 / Math.max(w, h)));
    const ox = Math.floor((32 - w * scale) / 2), oy = Math.floor((32 - h * scale) / 2);
    for (let y = 0; y < h; y++) {
      for (let x = 0; x < Math.min(32, art[y].length); x++) {
        if (art[y][x] !== "#" && art[y][x] !== "X") continue;
        for (let dy = 0; dy < scale; dy++) {
          for (let dx = 0; dx < scale; dx++) {
            const px = ox + x * scale + dx, py = oy + y * scale + dy;
            if (px < 32 && py < 32) icon[py * 4 + (px >> 3)] |= 0x80 >> (px & 7);
          }
        }
      }
    }
    return icon;
  }

  // Icône 32x32 -> lignes « #   ..##.. » (rognée aux lignes / colonnes vides
  // seulement si le dessin reste centré au même endroit : sinon 32x32).
  function iconArt(icon) {
    const rows = [];
    for (let y = 0; y < 32; y++) {
      let s = "";
      for (let x = 0; x < 32; x++) s += (icon[y * 4 + (x >> 3)] >> (7 - (x & 7))) & 1 ? "#" : ".";
      rows.push(s);
    }
    return rows;
  }

  // Code sans l'en-tête de métadonnées (garde les autres commentaires).
  function stripHeader(source) {
    const lines = String(source).replace(/\r\n?/g, "\n").split("\n");
    const out = [];
    let inHeader = true, inIcon = false;
    for (const raw of lines) {
      const line = raw.trim();
      if (inHeader) {
        if (!line.startsWith("#") && line !== "") inHeader = false;
        else if (line.startsWith("#")) {
          const body = line.slice(1);
          if (inIcon && /^\s*[.#X ]+\s*$/.test(body) && /[.#X]/.test(body)) continue;
          inIcon = false;
          const kv = /^\s*([a-zéèô]+)\s*:/i.exec(body);
          const key = kv && kv[1].toLowerCase().replace("ô", "o");
          if (key === "icone") {
            inIcon = true;
            continue;
          }
          if (["nom", "description", "couleur", "id", "auteur", "version"].includes(key)) continue;
        }
      }
      out.push(raw);
    }
    while (out.length && !out[0].trim()) out.shift();
    return out.join("\n");
  }

  // Source avec un en-tête à jour (métadonnées + icône).
  function write(source, meta, icon) {
    const head = [];
    if (meta.nom) head.push(`# nom : ${meta.nom}`);
    if (meta.description) head.push(`# description : ${meta.description}`);
    if (meta.couleur) head.push(`# couleur : ${meta.couleur}`);
    if (meta.id) head.push(`# id : ${meta.id}`);
    if (meta.auteur) head.push(`# auteur : ${meta.auteur}`);
    if (meta.version) head.push(`# version : ${meta.version}`);
    if (icon && icon.some((b) => b)) {
      head.push("# icone :");
      for (const row of iconArt(icon)) head.push(`#   ${row}`);
    }
    return head.join("\n") + "\n\n" + stripHeader(source);
  }

  return { read, write, iconBits, iconArt, stripHeader };
});
