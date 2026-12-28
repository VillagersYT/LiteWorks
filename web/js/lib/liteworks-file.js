// Fichiers .liteworks : un thème, une extension (plugin LiteScript) ou un pack
// de plusieurs éléments, dans une archive ZIP ordinaire (docs/fichier-liteworks.md).
//
//  - écriture : ZIP « stocké » (sans compression), noms UTF-8, CRC-32 ;
//  - lecture : ZIP stocké, ou compressé (deflate) si on fournit une fonction
//    de décompression (Node : zlib.inflateRawSync ; navigateur : readAsync,
//    qui utilise DecompressionStream) — pour les fichiers refaits avec un
//    autre outil ;
//  - validation : manifeste liteworks.json, tailles, theme.ini, image, plugin.
//    La compilation du plugin est faite par l'appelant (option compile).
//
// Module UMD : require() sous Node, window.LiteworksFile dans le navigateur.
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.LiteworksFile = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  const FORMAT = 1;
  const MANIFEST = "liteworks.json";
  const EXTENSION = ".liteworks";
  const MIME = "application/x-liteworks";
  const LIMITS = {
    file: 16 << 20,       // fichier .liteworks entier
    entries: 200,         // fichiers dans l'archive
    manifest: 16 << 10,
    ini: 16 << 10,
    image: 8 << 20,
    plugin: 128 << 10,    // source .lsc
    packItems: 32,
  };
  const CREDIT_KEYS = ["oeuvre", "annee", "studio", "source", "lien"];
  const IMAGE_EXT = ["png", "jpg", "jpeg", "webp", "gif", "bmp"];

  const enc = new TextEncoder();
  const dec = new TextDecoder("utf-8", { fatal: true });
  const bytesOf = (d) => (typeof d === "string" ? enc.encode(d) : d instanceof Uint8Array ? d : new Uint8Array(d));
  const fail = (msg) => {
    const e = new Error(msg);
    e.liteworks = true;
    throw e;
  };

  // ------------------------------------------------------------ CRC-32
  const CRC_TABLE = (() => {
    const t = new Uint32Array(256);
    for (let n = 0; n < 256; n++) {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      t[n] = c >>> 0;
    }
    return t;
  })();
  function crc32(bytes) {
    let c = 0xffffffff;
    for (let i = 0; i < bytes.length; i++) c = CRC_TABLE[(c ^ bytes[i]) & 0xff] ^ (c >>> 8);
    return (c ^ 0xffffffff) >>> 0;
  }

  // ------------------------------------------------------------ ZIP (écriture)
  function dosTime(date) {
    const d = date instanceof Date && !isNaN(date) ? date : new Date();
    const y = Math.min(2107, Math.max(1980, d.getFullYear()));
    return {
      time: (d.getHours() << 11) | (d.getMinutes() << 5) | (d.getSeconds() >> 1),
      date: ((y - 1980) << 9) | ((d.getMonth() + 1) << 5) | d.getDate(),
    };
  }

  // files : [{ name, data (Uint8Array | string) }] -> Uint8Array (ZIP stocké).
  function zip(files, options = {}) {
    const { time, date } = dosTime(options.date);
    const parts = [];
    const central = [];
    let offset = 0;
    const seen = new Set();
    for (const f of files) {
      const name = enc.encode(f.name);
      if (seen.has(f.name)) fail(`Nom de fichier en double dans l'archive : ${f.name}`);
      seen.add(f.name);
      const data = bytesOf(f.data);
      const crc = crc32(data);
      const local = new Uint8Array(30 + name.length);
      const lv = new DataView(local.buffer);
      lv.setUint32(0, 0x04034b50, true);
      lv.setUint16(4, 10, true);           // version requise : 1.0
      lv.setUint16(6, 0x0800, true);       // noms en UTF-8
      lv.setUint16(8, 0, true);            // stocké
      lv.setUint16(10, time, true);
      lv.setUint16(12, date, true);
      lv.setUint32(14, crc, true);
      lv.setUint32(18, data.length, true);
      lv.setUint32(22, data.length, true);
      lv.setUint16(26, name.length, true);
      local.set(name, 30);
      const cen = new Uint8Array(46 + name.length);
      const cv = new DataView(cen.buffer);
      cv.setUint32(0, 0x02014b50, true);
      cv.setUint16(4, 0x031e, true);       // créé par : Unix, 3.0
      cv.setUint16(6, 10, true);
      cv.setUint16(8, 0x0800, true);
      cv.setUint16(12, time, true);
      cv.setUint16(14, date, true);
      cv.setUint32(16, crc, true);
      cv.setUint32(20, data.length, true);
      cv.setUint32(24, data.length, true);
      cv.setUint16(28, name.length, true);
      cv.setUint32(38, (0o100644 << 16) >>> 0, true); // fichier ordinaire rw-r--r--
      cv.setUint32(42, offset, true);
      cen.set(name, 46);
      parts.push(local, data);
      central.push(cen);
      offset += local.length + data.length;
    }
    const cenSize = central.reduce((n, c) => n + c.length, 0);
    const end = new Uint8Array(22);
    const ev = new DataView(end.buffer);
    ev.setUint32(0, 0x06054b50, true);
    ev.setUint16(8, files.length, true);
    ev.setUint16(10, files.length, true);
    ev.setUint32(12, cenSize, true);
    ev.setUint32(16, offset, true);
    const out = new Uint8Array(offset + cenSize + 22);
    let p = 0;
    for (const part of [...parts, ...central, end]) {
      out.set(part, p);
      p += part.length;
    }
    return out;
  }

  // ------------------------------------------------------------ ZIP (lecture)
  // -> [{ name, method, crc, size, raw }] (raw : données telles que stockées).
  function listEntries(bytes) {
    bytes = bytesOf(bytes);
    if (bytes.length < 22) fail("Fichier trop court : ce n'est pas un fichier .liteworks.");
    if (bytes.length > LIMITS.file) fail(`Fichier trop gros (${Math.round(bytes.length / 1048576)} Mo, ${LIMITS.file >> 20} Mo au maximum).`);
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    if (dv.getUint32(0, true) !== 0x04034b50) fail("Ce fichier n'est pas un fichier .liteworks (archive ZIP attendue).");
    let eocd = -1;
    for (let i = bytes.length - 22; i >= Math.max(0, bytes.length - 22 - 65535); i--) {
      if (dv.getUint32(i, true) === 0x06054b50) {
        eocd = i;
        break;
      }
    }
    if (eocd < 0) fail("Fichier .liteworks incomplet ou corrompu (fin de l'archive introuvable).");
    const count = dv.getUint16(eocd + 10, true);
    let p = dv.getUint32(eocd + 16, true);
    if (count > LIMITS.entries) fail(`Trop de fichiers dans l'archive (${count}).`);
    const entries = [];
    for (let i = 0; i < count; i++) {
      if (p + 46 > bytes.length || dv.getUint32(p, true) !== 0x02014b50) fail("Fichier .liteworks corrompu (répertoire de l'archive illisible).");
      const flags = dv.getUint16(p + 8, true);
      const method = dv.getUint16(p + 10, true);
      const crc = dv.getUint32(p + 16, true);
      const csize = dv.getUint32(p + 20, true);
      const size = dv.getUint32(p + 24, true);
      const nlen = dv.getUint16(p + 28, true), xlen = dv.getUint16(p + 30, true), clen = dv.getUint16(p + 32, true);
      const lofs = dv.getUint32(p + 42, true);
      const rawName = bytes.subarray(p + 46, p + 46 + nlen);
      let name;
      try {
        name = dec.decode(rawName);
      } catch (e) {
        name = String.fromCharCode(...rawName); // ancien codage : on garde les octets
      }
      p += 46 + nlen + xlen + clen;
      if (flags & 1) fail("Archive chiffrée : non prise en charge.");
      if (name.endsWith("/")) continue; // dossier
      if (lofs + 30 > bytes.length || dv.getUint32(lofs, true) !== 0x04034b50) fail(`Fichier .liteworks corrompu (« ${name} » introuvable).`);
      const start = lofs + 30 + dv.getUint16(lofs + 26, true) + dv.getUint16(lofs + 28, true);
      if (start + csize > bytes.length) fail(`Fichier .liteworks tronqué (« ${name} » incomplet).`);
      if (method !== 0 && method !== 8) fail(`« ${name} » : compression non prise en charge (méthode ${method}).`);
      if (method === 0 && csize !== size) fail(`Fichier .liteworks corrompu (taille de « ${name} »).`);
      if (size > LIMITS.image + LIMITS.plugin) fail(`« ${name} » est trop gros (${Math.round(size / 1024)} Ko).`);
      entries.push({ name, method, crc, size, raw: bytes.subarray(start, start + csize) });
    }
    return entries;
  }

  function finishEntry(e, data) {
    if (data.length !== e.size || crc32(data) !== e.crc) fail(`Fichier .liteworks corrompu : « ${e.name} » est abîmé (somme de contrôle incorrecte).`);
    return { name: e.name, data };
  }

  // Lecture synchrone : [{ name, data }]. inflate(raw) -> Uint8Array pour les entrées compressées.
  function unzip(bytes, options = {}) {
    return listEntries(bytes).map((e) => {
      if (e.method === 0) return finishEntry(e, e.raw);
      if (!options.inflate) fail(`« ${e.name} » est compressé : décompression indisponible ici.`);
      return finishEntry(e, new Uint8Array(options.inflate(e.raw)));
    });
  }

  async function inflateWithStream(raw) {
    if (typeof DecompressionStream === "undefined") fail("Archive compressée : ce navigateur ne sait pas la décompresser. Utilisez un fichier .liteworks exporté par le site.");
    const stream = new Blob([raw]).stream().pipeThrough(new DecompressionStream("deflate-raw"));
    return new Uint8Array(await new Response(stream).arrayBuffer());
  }

  async function unzipAsync(bytes, options = {}) {
    const out = [];
    for (const e of listEntries(bytes)) {
      if (e.method === 0) out.push(finishEntry(e, e.raw));
      else {
        let data;
        try {
          data = options.inflate ? await options.inflate(e.raw) : await inflateWithStream(e.raw);
        } catch (err) {
          if (err.liteworks) throw err;
          fail(`Fichier .liteworks corrompu : « ${e.name} » ne se décompresse pas.`);
        }
        out.push(finishEntry(e, new Uint8Array(data)));
      }
    }
    return out;
  }

  // ------------------------------------------------------------ manifeste
  const slug = (s, max = 40) =>
    String(s || "").normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase()
      .replace(/[^a-z0-9_.-]+/g, "-").replace(/^[-.]+|-+$/g, "").slice(0, max);

  const clean = (o) => {
    const out = {};
    for (const [k, v] of Object.entries(o)) if (v !== undefined && v !== null && v !== "") out[k] = v;
    return out;
  };

  // Crédits d'un theme.ini (clés oeuvre, annee, studio, source, lien).
  function creditsFrom(values) {
    const c = {};
    for (const k of CREDIT_KEYS) if (values[k]) c[k] = String(values[k]);
    return Object.keys(c).length ? c : undefined;
  }

  function themeManifest(values, extra = {}) {
    const personal = ["oui", "true", "1", "on"].includes(String(values.personnel || "").toLowerCase());
    return clean({
      format: FORMAT,
      type: "theme",
      id: slug(extra.id || values.nom || "theme") || "theme",
      nom: values.nom || extra.nom || "Thème",
      description: values.description || extra.description,
      auteur: values.auteur || extra.auteur,
      version: extra.version || "1.0",
      credits: creditsFrom(values),
      personnel: personal || undefined,
      theme: "theme.ini",
      image: extra.image,
    });
  }

  function pluginManifest(meta, extra = {}) {
    return clean({
      format: FORMAT,
      type: "extension",
      id: slug(extra.id || meta.id || meta.nom || "plugin", 15) || "plugin",
      nom: meta.nom || extra.nom || "Plugin",
      description: meta.description || extra.description,
      auteur: meta.auteur || extra.auteur,
      version: extra.version || meta.version || "1.0",
      couleur: meta.couleur || extra.couleur,
      plugin: "plugin.lsc",
    });
  }

  // ------------------------------------------------------------ écriture
  function imageType(bytes) {
    const b = bytes;
    if (b.length > 8 && b[0] === 0x89 && b[1] === 0x50 && b[2] === 0x4e && b[3] === 0x47) return "png";
    if (b.length > 3 && b[0] === 0xff && b[1] === 0xd8 && b[2] === 0xff) return "jpg";
    if (b.length > 12 && b[0] === 0x52 && b[1] === 0x49 && b[2] === 0x46 && b[3] === 0x46 && b[8] === 0x57 && b[9] === 0x45 && b[10] === 0x42 && b[11] === 0x50) return "webp";
    if (b.length > 6 && b[0] === 0x47 && b[1] === 0x49 && b[2] === 0x46) return "gif";
    if (b.length > 2 && b[0] === 0x42 && b[1] === 0x4d) return "bmp";
    return null;
  }
  const IMAGE_MIME = { png: "image/png", jpg: "image/jpeg", webp: "image/webp", gif: "image/gif", bmp: "image/bmp" };

  // Ligne « image = … » du theme.ini remplacée (ou ajoutée / retirée).
  function setIniImage(text, name) {
    const lines = String(text).replace(/\r\n?/g, "\n").split("\n");
    const i = lines.findIndex((l) => /^\s*image\s*=/i.test(l));
    if (name) {
      if (i >= 0) lines[i] = `image = ${name}`;
      else {
        const n = lines.findIndex((l) => /^\s*nom\s*=/i.test(l));
        lines.splice(n >= 0 ? n + 1 : lines.length, 0, `image = ${name}`);
      }
    } else if (i >= 0) lines.splice(i, 1);
    return lines.join("\n");
  }

  // Fichiers d'un thème : ini (texte), image { name, data } facultative.
  function themeFiles({ ini, image, manifest = {} }, values) {
    let imageName = null;
    if (image) {
      const type = imageType(image.data);
      if (!type) fail("Image du thème : format non reconnu (PNG, JPEG, WebP, GIF ou BMP).");
      const base = String(image.name || "fond").replace(/^.*[\\/]/, "").replace(/\.[^.]*$/, "") || "fond";
      imageName = `${slug(base, 40) || "fond"}.${type === "jpg" && /\.jpeg$/i.test(image.name || "") ? "jpeg" : type}`;
    }
    const iniText = setIniImage(ini, imageName);
    const m = Object.assign(themeManifest(values, { image: imageName || undefined }), clean(manifest));
    m.format = FORMAT;
    m.type = "theme";
    m.theme = "theme.ini";
    if (imageName) m.image = imageName;
    else delete m.image;
    const files = [{ name: MANIFEST, data: JSON.stringify(m, null, 2) + "\n" }, { name: "theme.ini", data: iniText.endsWith("\n") ? iniText : iniText + "\n" }];
    if (image) files.push({ name: imageName, data: bytesOf(image.data) });
    return { manifest: m, files };
  }

  function pluginFiles({ source, manifest = {} }, meta) {
    const m = Object.assign(pluginManifest(meta), clean(manifest));
    m.format = FORMAT;
    m.type = "extension";
    m.plugin = "plugin.lsc";
    return { manifest: m, files: [{ name: MANIFEST, data: JSON.stringify(m, null, 2) + "\n" }, { name: "plugin.lsc", data: String(source) }] };
  }

  // Thème : { ini (texte du theme.ini), values (facultatif, sinon lu dans ini),
  //           image: { name, data } | null, manifest: { champs en plus } }.
  function writeTheme(opts, zipOptions) {
    const values = opts.values || parseIni(opts.ini);
    return zip(themeFiles(opts, values).files, zipOptions);
  }

  // Extension : { source (plugin.lsc avec son en-tête), meta (en-tête lu), manifest }.
  function writePlugin(opts, zipOptions) {
    const meta = opts.meta || readHeader(opts.source);
    return zip(pluginFiles(opts, meta).files, zipOptions);
  }

  // Pack : items = [{ type: "theme", ...opts } | { type: "extension", ...opts }].
  function writePack(items, manifest = {}, zipOptions) {
    if (!items.length) fail("Pack vide.");
    if (items.length > LIMITS.packItems) fail(`Trop d'éléments dans le pack (${LIMITS.packItems} au maximum).`);
    const files = [];
    const content = [];
    const used = new Set();
    for (const item of items) {
      const r = item.type === "theme" ? themeFiles(item, item.values || parseIni(item.ini)) : pluginFiles(item, item.meta || readHeader(item.source));
      let dir = `${item.type === "theme" ? "themes" : "extensions"}/${r.manifest.id}`;
      for (let n = 2; used.has(dir); n++) dir = `${item.type === "theme" ? "themes" : "extensions"}/${r.manifest.id}-${n}`;
      used.add(dir);
      content.push(dir);
      for (const f of r.files) files.push({ name: `${dir}/${f.name}`, data: f.data });
    }
    const m = Object.assign({ format: FORMAT, type: "pack", id: slug(manifest.nom || "pack") || "pack", nom: "Pack LiteWorks", version: "1.0" }, clean(manifest));
    m.format = FORMAT;
    m.type = "pack";
    m.contenu = content;
    files.unshift({ name: MANIFEST, data: JSON.stringify(m, null, 2) + "\n" });
    return zip(files, zipOptions);
  }

  // ------------------------------------------------------------ lecture + validation
  // Analyseurs facultatifs (ThemeIni / LscHeader s'ils sont chargés) ; sinon minimal.
  const lib = (name, file) => {
    if (typeof self !== "undefined" && self[name]) return self[name];
    if (typeof require === "function") {
      try {
        return require(file);
      } catch (e) {
        /* absent */
      }
    }
    return null;
  };
  function parseIni(text) {
    const ThemeIni = lib("ThemeIni", "./theme-ini.js");
    if (ThemeIni) return ThemeIni.parse(text);
    const v = {};
    for (const raw of String(text).split(/\r?\n/)) {
      const line = raw.replace(/\s+#\s.*$/, "").trim();
      if (!line || line.startsWith("#") || line.startsWith(";")) continue;
      const eq = line.indexOf("=");
      if (eq > 0) v[line.slice(0, eq).trim().toLowerCase()] = line.slice(eq + 1).trim();
    }
    return v;
  }
  function readHeader(source) {
    const LscHeader = lib("LscHeader", "./lsc-header.js");
    return LscHeader ? LscHeader.read(source).meta : {};
  }

  function safeName(name) {
    return !(name.startsWith("/") || name.includes("\\") || name.split("/").some((p) => p === ".." || p === "") || /^[a-z]:/i.test(name));
  }

  function text(files, name, max, label) {
    const f = files.get(name);
    if (!f) fail(`${label} : fichier « ${name} » absent de l'archive.`);
    if (f.length > max) fail(`${label} : « ${name} » est trop gros (${Math.round(f.length / 1024)} Ko, ${Math.round(max / 1024)} Ko au maximum).`);
    try {
      return dec.decode(f).replace(/^﻿/, "");
    } catch (e) {
      fail(`${label} : « ${name} » n'est pas du texte UTF-8.`);
    }
  }

  function readManifest(files, where) {
    const raw = text(files, MANIFEST, LIMITS.manifest, where || "Fichier .liteworks");
    let m;
    try {
      m = JSON.parse(raw);
    } catch (e) {
      fail(`${where || "Fichier .liteworks"} : liteworks.json n'est pas du JSON valide (${e.message}).`);
    }
    if (!m || typeof m !== "object" || Array.isArray(m)) fail("liteworks.json : objet JSON attendu.");
    if (m.format !== FORMAT) fail(`liteworks.json : format ${JSON.stringify(m.format)} non pris en charge (ce site lit le format ${FORMAT}).`);
    if (!["theme", "extension", "pack"].includes(m.type)) fail(`liteworks.json : type « ${m.type} » inconnu (theme, extension ou pack).`);
    for (const k of ["id", "nom", "description", "auteur", "version"]) {
      if (m[k] !== undefined && typeof m[k] !== "string") fail(`liteworks.json : « ${k} » doit être un texte.`);
    }
    if (!m.nom || !m.nom.trim()) fail("liteworks.json : « nom » manquant.");
    if (m.nom.length > 60) fail("liteworks.json : « nom » trop long (60 caractères au maximum).");
    if (m.id !== undefined && !/^[a-z0-9][a-z0-9_.-]{0,39}$/.test(m.id)) fail(`liteworks.json : identifiant « ${m.id} » invalide (minuscules, chiffres, « - », « _ », « . »).`);
    if (m.credits !== undefined && (typeof m.credits !== "object" || Array.isArray(m.credits))) fail("liteworks.json : « credits » doit être un objet.");
    return m;
  }

  function readItem(files, m, options) {
    const where = `« ${m.nom} »`;
    if (m.type === "theme") {
      const iniName = m.theme || "theme.ini";
      const ini = text(files, iniName, LIMITS.ini, where);
      let values;
      const ThemeIni = lib("ThemeIni", "./theme-ini.js");
      try {
        values = parseIni(ini);
        if (ThemeIni) ThemeIni.normalize(values, m.nom, `${where} (theme.ini)`);
      } catch (e) {
        fail(e.message);
      }
      let image = null;
      const imageName = values.image || m.image;
      if (imageName) {
        const data = files.get(imageName);
        if (!data) fail(`${where} : image « ${imageName} » absente de l'archive.`);
        if (data.length > LIMITS.image) fail(`${where} : image trop grosse (${Math.round(data.length / 1048576)} Mo, ${LIMITS.image >> 20} Mo au maximum).`);
        const type = imageType(data);
        if (!type) fail(`${where} : « ${imageName} » n'est pas une image reconnue (PNG, JPEG, WebP, GIF ou BMP).`);
        image = { name: imageName, data, type, mime: IMAGE_MIME[type] };
      }
      return { type: "theme", manifest: m, ini, values, image };
    }
    if (m.type === "extension") {
      const source = text(files, m.plugin || "plugin.lsc", LIMITS.plugin, where);
      if (!source.trim()) fail(`${where} : plugin.lsc est vide.`);
      if (options.compile) {
        const r = options.compile(source);
        if (!r || !r.ok) {
          const e = (r && r.errors && r.errors[0]) || { message: "erreur inconnue" };
          fail(`${where} : le plugin ne compile pas${e.line ? ` (ligne ${e.line})` : ""} : ${e.message}`);
        }
      }
      return { type: "extension", manifest: m, source, meta: readHeader(source) };
    }
    fail(`${where} : un pack ne peut pas contenir un autre pack.`);
  }

  // entries [{ name, data }] -> { manifest, items: [...] }.
  function parseEntries(entries, options = {}) {
    const files = new Map();
    for (const e of entries) {
      if (!safeName(e.name)) fail(`Nom de fichier interdit dans l'archive : « ${e.name} ».`);
      files.set(e.name, e.data);
    }
    // Archive refaite par un outil qui a tout mis dans un dossier : on descend d'un niveau.
    if (!files.has(MANIFEST)) {
      const tops = new Set([...files.keys()].map((n) => n.split("/")[0]));
      if (tops.size === 1) {
        const top = [...tops][0] + "/";
        if (files.has(top + MANIFEST)) {
          const inner = new Map();
          for (const [k, v] of files) inner.set(k.slice(top.length), v);
          return parseEntries([...inner].map(([name, data]) => ({ name, data })), options);
        }
      }
      fail("Fichier .liteworks invalide : liteworks.json absent.");
    }
    const manifest = readManifest(files);
    if (manifest.type !== "pack") return { manifest, items: [readItem(files, manifest, options)] };
    if (!Array.isArray(manifest.contenu) || !manifest.contenu.length) fail("Pack : liste « contenu » absente ou vide.");
    if (manifest.contenu.length > LIMITS.packItems) fail(`Pack : trop d'éléments (${LIMITS.packItems} au maximum).`);
    const items = manifest.contenu.map((dir) => {
      if (typeof dir !== "string" || !safeName(dir)) fail(`Pack : dossier « ${dir} » invalide.`);
      const prefix = dir.replace(/\/$/, "") + "/";
      const sub = new Map();
      for (const [k, v] of files) if (k.startsWith(prefix)) sub.set(k.slice(prefix.length), v);
      if (!sub.size) fail(`Pack : dossier « ${dir} » absent de l'archive.`);
      return readItem(sub, readManifest(sub, `Pack (${dir})`), options);
    });
    return { manifest, items };
  }

  const read = (bytes, options = {}) => parseEntries(unzip(bytes, options), options);
  const readAsync = async (bytes, options = {}) => parseEntries(await unzipAsync(bytes, options), options);

  const fileName = (nom) => `${slug(nom, 60) || "liteworks"}${EXTENSION}`;

  return {
    FORMAT, MANIFEST, EXTENSION, MIME, LIMITS, CREDIT_KEYS, IMAGE_EXT, IMAGE_MIME,
    crc32, zip, unzip, unzipAsync, listEntries,
    themeManifest, pluginManifest, creditsFrom, imageType, setIniImage, slug, fileName,
    writeTheme, writePlugin, writePack, read, readAsync,
  };
});
