// Écriture des données externes de LiteWorks (format LWPK, voir
// docs/format-donnees.md) : conteneur, section THEM (LWT2), CONF et PLUG.
// Le lecteur C++ est src/core/package.cpp et src/core/library.cpp.
//
// Module UMD : require() sous Node, window.Lwpk dans le navigateur
// (charger image565.js avant).
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory(require("./image565.js"));
  else root.Lwpk = factory(root.Image565);
})(typeof self !== "undefined" ? self : this, function (Image565) {
  "use strict";

  const MAX_WALLPAPERS = 16;    // images utilisateur (Library::kMaxWallpapers)
  const MAX_THEMES = 16;        // au total, thèmes intégrés compris
  const BUILTIN_THEMES = 5;     // Aurore, Océan, Braise, Nuit, Menthe
  const MAX_PLUGINS = 8;
  const RAW_BYTES = 320 * 240 * 2;              // image brute RGB565
  const IMAGE_BYTES = Image565.BC1_BYTES;         // image compressée BC1 (format par défaut)
  const ENTRY_SIZE = 32;                          // entrée d'image LWT2
  // Ordre des extensions intégrées = ordre de src/main.cpp (bit 0 = Maths,
  // bit 1 = Temps : minuteur et chronomètre).
  const BUILTINS = ["Maths", "Temps", "Snake", "Échecs", "Puissance 4", "2048", "Démineur",
                    "Sudoku", "Morpion", "Blocs", "Casse-briques", "Pong", "Envol", "Esquive",
                    "Solitaire", "Dames", "Bataille navale",
                    "Reversi", "Code secret", "Taquin", "Pendu", "Mémoire", "Astéro", "Python", "Bloc-notes",
                    "Fiches", "Convertisseur"];
  const ALL_BUILTINS = (1 << BUILTINS.length) - 1;
  const DEFAULT_ENABLED = ALL_BUILTINS; // toutes activées par défaut

  const utf8 = (s) => new TextEncoder().encode(String(s));

  // Écrit `text` en UTF-8 dans un champ de `size` octets, toujours terminé
  // par un zéro, sans couper un caractère en deux.
  function writeText(buf, offset, text, size) {
    const bytes = utf8(text);
    let n = Math.min(bytes.length, size - 1);
    while (n > 0 && n < bytes.length && (bytes[n] & 0xc0) === 0x80) n--;
    buf.set(bytes.subarray(0, n), offset);
  }

  function concat(chunks) {
    const total = chunks.reduce((a, c) => a + c.length, 0);
    const out = new Uint8Array(total);
    let o = 0;
    for (const c of chunks) {
      out.set(c, o);
      o += c.length;
    }
    return out;
  }

  // Encodage BC1 d'une image RGB565, mémorisé (le site réencoderait sinon à
  // chaque aperçu) : même objet Uint8Array -> mêmes octets.
  const bc1Cache = typeof WeakMap === "function" ? new WeakMap() : null;
  function compressImage(pixels) {
    let data = bc1Cache && bc1Cache.get(pixels);
    if (!data) {
      data = Image565.encodeBc1(pixels);
      if (bc1Cache) bc1Cache.set(pixels, data);
    }
    return data;
  }
  // Encodage déjà fait (sinon null), sans le lancer.
  function compressedImage(pixels) {
    return (bc1Cache && bc1Cache.get(pixels)) || null;
  }

  // themes : [{ theme: (ThemeIni.normalize), image: Uint8Array RGB565 | null, imageName }]
  // Images compressées en BC1 (37,5 Ko, voile appliqué à l'affichage) ;
  // options.raw : images brutes (150 Ko) + images voilées précalculées, comme
  // avant la compression.
  // Renvoie { bytes, themeCount, imageCount, bakedCount }.
  function buildThemes(entries, options = {}) {
    const themes = [];
    const wallpapers = [];
    const format = options.raw ? Image565.FORMAT_RAW : Image565.FORMAT_BC1;
    for (const e of entries) {
      const t = { ...e.theme, wallpaper: -1, baked: 0xff };
      if (e.image) {
        if (e.image.length !== RAW_BYTES) throw new Error(`${t.name} : image de ${e.image.length} octets (attendu ${RAW_BYTES})`);
        if (wallpapers.length >= MAX_WALLPAPERS) throw new Error(`Maximum ${MAX_WALLPAPERS} images.`);
        t.wallpaper = wallpapers.length;
        wallpapers.push({ name: e.imageName || "image", format, pixels: options.raw ? e.image : compressImage(e.image) });
      }
      themes.push(t);
    }
    // Images brutes seulement : images déjà voilées (préfixe \x01 dans le
    // nom), après les images utilisateur.
    const userWallpapers = wallpapers.length;
    for (const t of themes) {
      if (!options.raw || t.wallpaper < 0 || t.dim === 0) continue;
      t.baked = wallpapers.length;
      wallpapers.push({
        name: "\x01voile",
        format: Image565.FORMAT_RAW,
        pixels: e_bake(wallpapers[t.wallpaper].pixels, t),
      });
    }
    const header = 8, themeSize = 64, entrySize = ENTRY_SIZE;
    let offset = header + themes.length * themeSize + wallpapers.length * entrySize;
    offset = (offset + 3) & ~3;
    const tables = new Uint8Array(offset);
    const dv = new DataView(tables.buffer);
    tables.set(utf8("LWT2"), 0);
    dv.setUint16(4, themes.length, true);
    dv.setUint16(6, wallpapers.length, true);
    themes.forEach((t, i) => {
      const o = header + i * themeSize;
      writeText(tables, o, t.name, 20);
      t.colors.forEach((c, k) => {
        tables[o + 20 + k * 3] = (c >> 16) & 0xff;
        tables[o + 21 + k * 3] = (c >> 8) & 0xff;
        tables[o + 22 + k * 3] = c & 0xff;
      });
      dv.setInt8(o + 41, t.wallpaper);
      [t.dim, t.blur, t.glassOpacity, t.radius, t.font, +t.shadow, +t.halos, +t.isDefault, t.baked].forEach(
        (value, k) => {
          tables[o + 42 + k] = value;
        });
    });
    const chunks = [tables];
    wallpapers.forEach((w, i) => {
      const o = header + themes.length * themeSize + i * entrySize;
      writeText(tables, o, w.name, 20);
      dv.setUint32(o + 20, offset, true);
      dv.setUint32(o + 24, w.pixels.length, true);
      tables[o + 28] = w.format;
      chunks.push(w.pixels);
      offset += w.pixels.length;
    });
    return {
      bytes: concat(chunks),
      themeCount: themes.length,
      imageCount: userWallpapers,
      bakedCount: wallpapers.length - userWallpapers,
    };
  }

  function e_bake(pixels, t) {
    return Image565.bakeVeil(pixels, t.colors[0], t.colors[1], t.dim);
  }

  // conf : { installed (bits), enabled (bits), label }
  function buildConf(conf = {}) {
    const records = [];
    const u32rec = (key, value) => {
      const r = new Uint8Array(6);
      r[0] = key;
      r[1] = 4;
      new DataView(r.buffer).setUint32(2, value >>> 0, true);
      records.push(r);
    };
    // Clé 4 : nombre d'extensions intégrées décrites (les plus récentes,
    // inconnues de ce fichier, sont installées et activées par LiteWorks).
    u32rec(4, BUILTINS.length);
    if (conf.installed !== undefined) u32rec(1, conf.installed & ALL_BUILTINS);
    if (conf.enabled !== undefined) u32rec(2, conf.enabled & ALL_BUILTINS);
    if (conf.label) {
      const bytes = utf8(conf.label);
      let n = Math.min(bytes.length, 255);
      while (n > 0 && n < bytes.length && (bytes[n] & 0xc0) === 0x80) n--;
      const r = new Uint8Array(2 + n);
      r[0] = 3;
      r[1] = n;
      r.set(bytes.subarray(0, n), 2);
      records.push(r);
    }
    return concat(records);
  }

  // plugins : [{ id, name, description, tint (0xRRGGBB), code: Uint8Array, icon: Uint8Array(128) }]
  function buildPlugins(plugins) {
    if (plugins.length > MAX_PLUGINS) throw new Error(`Maximum ${MAX_PLUGINS} plugins.`);
    const entry = 224;
    let offset = 4 + plugins.length * entry;
    const table = new Uint8Array(offset);
    const dv = new DataView(table.buffer);
    dv.setUint16(0, plugins.length, true);
    dv.setUint16(2, 0, true);
    const chunks = [table];
    const ids = new Set();
    plugins.forEach((p, i) => {
      const o = 4 + i * entry;
      const id = String(p.id || "");
      if (!/^[A-Za-z0-9_.-]{1,15}$/.test(id)) throw new Error(`Identifiant de plugin invalide « ${id} » (1 à 15 caractères ASCII)`);
      if (ids.has(id)) throw new Error(`Identifiant de plugin en double « ${id} »`);
      ids.add(id);
      if (!p.name) throw new Error(`Plugin « ${id} » : nom manquant`);
      const code = p.code;
      if (!code || code.length < 4) throw new Error(`Plugin « ${id} » : code compilé manquant`);
      writeText(table, o, id, 16);
      writeText(table, o + 16, p.name, 24);
      writeText(table, o + 40, p.description || "", 40);
      dv.setUint32(o + 80, (p.tint || 0) & 0xffffff, true);
      dv.setUint32(o + 84, offset, true);
      dv.setUint32(o + 88, code.length, true);
      dv.setUint32(o + 92, 0, true);
      if (p.icon) table.set(p.icon.subarray(0, 128), o + 96);
      chunks.push(code);
      offset += code.length;
      const pad = (4 - (offset & 3)) & 3;
      if (pad) {
        chunks.push(new Uint8Array(pad));
        offset += pad;
      }
    });
    return concat(chunks);
  }

  // Paquets de fiches de révision (section FICH, format FCH1, lu par l'app
  // Fiches : src/apps/flashcards_app.cpp).
  // decks : [{ name, cards: [{ q, a }] }]
  const MAX_DECKS = 16, MAX_CARDS = 300, MAX_CARD_BYTES = 400, DECK_NAME_BYTES = 24;
  function buildDecks(decks) {
    decks = decks.filter((d) => d && d.cards && d.cards.some((c) => String(c.q || "").trim() && String(c.a || "").trim()));
    if (decks.length > MAX_DECKS) throw new Error(`Maximum ${MAX_DECKS} paquets de fiches.`);
    const entry = 32;
    let offset = 8 + decks.length * entry;
    const table = new Uint8Array(offset);
    const dv = new DataView(table.buffer);
    table.set(utf8("FCH1"), 0);
    dv.setUint16(4, decks.length, true);
    const chunks = [table];
    const clean = (s) => String(s || "").replace(/\s+/g, " ").trim();
    decks.forEach((d, i) => {
      const name = clean(d.name) || "Fiches";
      const cards = d.cards.map((c) => ({ q: clean(c.q), a: clean(c.a) })).filter((c) => c.q && c.a);
      if (cards.length > MAX_CARDS) throw new Error(`« ${name} » : ${cards.length} cartes (maximum ${MAX_CARDS}).`);
      const o = 8 + i * entry;
      writeText(table, o, name, DECK_NAME_BYTES);
      dv.setUint32(o + 24, offset, true);
      dv.setUint16(o + 28, cards.length, true);
      for (const c of cards) {
        for (const text of [c.q, c.a]) {
          const bytes = utf8(text);
          if (bytes.length > MAX_CARD_BYTES) throw new Error(`« ${name} » : carte trop longue (« ${text.slice(0, 30)}… »).`);
          const z = new Uint8Array(bytes.length + 1);
          z.set(bytes);
          chunks.push(z);
          offset += z.length;
        }
      }
    });
    return concat(chunks);
  }

  // Lecture d'une section FICH (tests, aperçu) : [{ name, cards: [{ q, a }] }].
  function readDecks(bytes) {
    const tag = String.fromCharCode(bytes[0], bytes[1], bytes[2], bytes[3]);
    if (tag !== "FCH1") throw new Error("Section FICH inconnue");
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const dec = new TextDecoder();
    const text = (o, max) => {
      let e = o;
      while (e < o + max && e < bytes.length && bytes[e]) e++;
      return [dec.decode(bytes.subarray(o, e)), e + 1];
    };
    const out = [];
    for (let i = 0, n = dv.getUint16(4, true); i < n; i++) {
      const o = 8 + i * 32;
      let at = dv.getUint32(o + 24, true);
      const cards = [];
      for (let k = 0, m = dv.getUint16(o + 28, true); k < m; k++) {
        const [q, a1] = text(at, MAX_CARD_BYTES + 1);
        const [a, a2] = text(a1, MAX_CARD_BYTES + 1);
        cards.push({ q, a });
        at = a2;
      }
      out.push({ name: text(o, DECK_NAME_BYTES)[0], cards });
    }
    return out;
  }

  // Texte « une carte par ligne » (séparateurs = ? :, comme dans le Bloc-notes)
  // -> [{ q, a }]. Une ligne finissant par « ? » prend la suivante comme réponse.
  function parseCards(text) {
    const cards = [];
    let pending = null;
    for (const raw of String(text || "").split(/\r?\n/)) {
      const line = raw.trim();
      if (!line) continue;
      let m = line.match(/^(.*?\?+)\s*([^?\s].*)$/) || line.match(/^(.*?)\s*=\s*(.+)$/) || line.match(/^(.*?)\s*:\s*(.+)$/);
      if (m && m[1].trim()) {
        cards.push({ q: m[1].trim(), a: m[2].trim() });
        pending = null;
      } else if (pending) {
        cards.push({ q: pending, a: line });
        pending = null;
      } else if (line.endsWith("?")) {
        pending = line;
      }
    }
    return cards;
  }

  // sections : [[tag, Uint8Array], ...] (sections vides omises).
  function buildPackage(sections) {
    sections = sections.filter(([, data]) => data && data.length);
    const headerSize = 12 + sections.length * 12;
    let offset = (headerSize + 3) & ~3;
    const header = new Uint8Array(offset);
    const dv = new DataView(header.buffer);
    header.set(utf8("LWPK"), 0);
    dv.setUint16(4, 1, true);
    dv.setUint16(6, sections.length, true);
    const chunks = [header];
    sections.forEach(([tag, data], i) => {
      if (tag.length !== 4) throw new Error(`Étiquette de section invalide « ${tag} »`);
      const o = 12 + i * 12;
      header.set(utf8(tag), o);
      dv.setUint32(o + 4, offset, true);
      dv.setUint32(o + 8, data.length, true);
      chunks.push(data);
      offset += data.length;
      const pad = (4 - (offset & 3)) & 3;
      if (pad && i < sections.length - 1) {
        chunks.push(new Uint8Array(pad));
        offset += pad;
      }
    });
    dv.setUint32(8, offset, true);
    return concat(chunks);
  }

  // Lecture (pour les tests et l'aperçu) : { version, total, sections: {TAG: Uint8Array} }.
  function readPackage(bytes) {
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const tag = (o) => String.fromCharCode(bytes[o], bytes[o + 1], bytes[o + 2], bytes[o + 3]);
    if (tag(0) === "LWT1") return { version: 0, total: bytes.length, sections: { THEM: bytes } };
    if (tag(0) !== "LWPK") throw new Error("Ce n'est pas un fichier LWPK");
    const n = dv.getUint16(6, true);
    const sections = {};
    for (let i = 0; i < n; i++) {
      const o = 12 + i * 12;
      const off = dv.getUint32(o + 4, true), len = dv.getUint32(o + 8, true);
      sections[tag(o)] = bytes.subarray(off, off + len);
    }
    return { version: dv.getUint16(4, true), total: dv.getUint32(8, true), sections };
  }

  // Taille d'un ensemble de thèmes (octets) : tables + 37,5 Ko par image.
  function estimateThemes(themes) {
    let images = 0;
    for (const t of themes) if (t.hasImage) images++;
    return 8 + themes.length * 64 + images * (ENTRY_SIZE + IMAGE_BYTES);
  }

  // Lecture d'une section THEM (LWT1 ou LWT2), pour les tests et les outils :
  // { version, themes: [{ name, top, bottom, wallpaper, dim, baked }], images: [{ name, format, data }] }.
  function readThemes(bytes) {
    const tag = String.fromCharCode(bytes[0], bytes[1], bytes[2], bytes[3]);
    if (tag !== "LWT1" && tag !== "LWT2") throw new Error("Section THEM inconnue");
    const version = tag === "LWT2" ? 2 : 1;
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const nt = dv.getUint16(4, true), ni = dv.getUint16(6, true);
    const es = version === 2 ? ENTRY_SIZE : 24;
    const text = (o, n) => {
      let e = o;
      while (e < o + n && bytes[e]) e++;
      return new TextDecoder().decode(bytes.subarray(o, e));
    };
    const rgb = (o) => (bytes[o] << 16) | (bytes[o + 1] << 8) | bytes[o + 2];
    const themes = [];
    for (let i = 0; i < nt; i++) {
      const o = 8 + i * 64;
      themes.push({ name: text(o, 20), top: rgb(o + 20), bottom: rgb(o + 23), wallpaper: dv.getInt8(o + 41),
                    dim: bytes[o + 42], baked: bytes[o + 50] });
    }
    const images = [];
    for (let i = 0; i < ni; i++) {
      const o = 8 + nt * 64 + i * es;
      const off = dv.getUint32(o + 20, true);
      const format = version === 2 ? bytes[o + 28] : Image565.FORMAT_RAW;
      const size = version === 2 ? dv.getUint32(o + 24, true) : RAW_BYTES;
      images.push({ name: text(o, 20), format, data: bytes.subarray(off, off + size) });
    }
    return { version, themes, images };
  }

  return {
    MAX_WALLPAPERS, MAX_THEMES, BUILTIN_THEMES, MAX_PLUGINS, IMAGE_BYTES, RAW_BYTES, ENTRY_SIZE, BUILTINS, ALL_BUILTINS,
    DEFAULT_ENABLED, buildThemes, buildConf, buildPlugins, buildPackage, readPackage, readThemes, estimateThemes,
    compressImage, compressedImage, writeText,
    MAX_DECKS, MAX_CARDS, buildDecks, readDecks, parseCards,
  };
});
