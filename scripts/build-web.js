// Prépare le site « Bibliothèque LiteWorks » (web/) : remplit web/dist/ avec
//  - liteworks.nwa (copie de output/device/liteworks.nwa, à compiler avant : make) ;
//  - eadk.o, extrait de l'installation locale de nwlink 1.0.0 (code NumWorks,
//    nécessaire à l'installation par WebUSB ; jamais publié, reste sur ce PC) ;
//  - catalog.json : thèmes de library/themes/<id>/ (theme.ini + image) avec
//    aperçu PNG et pixels RGB565 précalculés (themes/<id>.png / .565), et
//    plugins d'exemple de plugins/exemples/*.lsc (sources, compilées dans le
//    navigateur ; en-tête « # nom : … » comme scripts/pack-plugins.js) ;
//  - library/<id>.liteworks : chaque thème et plugin d'exemple dans un fichier
//    .liteworks autonome (docs/fichier-liteworks.md), pour « Télécharger ».
// Usage : node scripts/build-web.js        (puis node scripts/serve-web.js)
// Les images sont converties par ImageMagick (directement sous Linux/WSL,
// via « wsl » sous Windows) ; les conversions déjà faites sont réutilisées.
const fs = require("fs");
const path = require("path");
const os = require("os");
const zlib = require("zlib");

const Pack = require("./pack-themes.js");
const Image565 = require("../web/js/lib/image565.js");
const ThemeIni = require("../web/js/lib/theme-ini.js");
const LscHeader = require("../web/js/lib/lsc-header.js");
const LiteworksFile = require("../web/js/lib/liteworks-file.js");

const ROOT = path.resolve(__dirname, "..");
const DIST = path.join(ROOT, "web", "dist");
const LIBRARY = process.env.LW_LIBRARY ? path.resolve(process.env.LW_LIBRARY) : path.join(ROOT, "library", "themes");
const PLUGINS = process.env.LW_PLUGINS ? path.resolve(process.env.LW_PLUGINS) : path.join(ROOT, "plugins", "exemples");
const NWA = path.join(ROOT, "output", "device", "liteworks.nwa");

const warnings = [];
const warn = (m) => {
  warnings.push(m);
  console.warn(`  ATTENTION : ${m}`);
};

// ------------------------------------------------------------------ PNG

const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();
function crc32(buf) {
  let c = 0xffffffff;
  for (const b of buf) c = CRC_TABLE[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}
function chunk(type, data) {
  const out = Buffer.alloc(12 + data.length);
  out.writeUInt32BE(data.length, 0);
  out.write(type, 4, "latin1");
  data.copy(out, 8);
  out.writeUInt32BE(crc32(out.subarray(4, 8 + data.length)), 8 + data.length);
  return out;
}
function png(rgb, w, h) {
  const raw = Buffer.alloc((w * 3 + 1) * h);
  for (let y = 0; y < h; y++) {
    raw[y * (w * 3 + 1)] = 0;
    Buffer.from(rgb.buffer, rgb.byteOffset + y * w * 3, w * 3).copy(raw, y * (w * 3 + 1) + 1);
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0);
  ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8;
  ihdr[9] = 2;
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr), chunk("IDAT", zlib.deflateSync(raw, { level: 9 })), chunk("IEND", Buffer.alloc(0)),
  ]);
}
function rgb565ToRgb(pixels) {
  const rgba = Image565.rgb565ToRgba(pixels);
  return Image565.rgbaToRgb(rgba);
}

// ---------------------------------------------------------------- eadk.o

// Dossiers où npx range nwlink (Windows et Linux/WSL).
function nwlinkCandidates() {
  const dirs = [];
  const caches = [];
  if (process.env.LOCALAPPDATA) caches.push(path.join(process.env.LOCALAPPDATA, "npm-cache", "_npx"));
  caches.push(path.join(os.homedir(), ".npm", "_npx"));
  if (process.env.npm_config_cache) caches.push(path.join(process.env.npm_config_cache, "_npx"));
  for (const c of caches) {
    if (!fs.existsSync(c)) continue;
    for (const d of fs.readdirSync(c)) dirs.push(path.join(c, d, "node_modules", "nwlink"));
  }
  try {
    dirs.push(path.dirname(require.resolve("nwlink/package.json")));
  } catch (e) {
    /* pas installé localement */
  }
  return dirs.filter((d) => fs.existsSync(path.join(d, "package.json")));
}

// L'objet eadk.o est embarqué dans dist/index.js de nwlink sous la forme
// {type:"Buffer",data:[127,69,76,70,...]} : on prend celui qui définit _start
// et la table d'appels.
function extractEadk() {
  for (const dir of nwlinkCandidates()) {
    const pkg = JSON.parse(fs.readFileSync(path.join(dir, "package.json"), "utf8"));
    if (pkg.version !== "1.0.0") continue;
    const js = fs.readFileSync(path.join(dir, "dist", "index.js"), "utf8");
    const re = /\{type:"Buffer",data:\[(127,69,76,70,[0-9,]+)\]\}/g;
    let m;
    while ((m = re.exec(js))) {
      const bytes = Buffer.from(m[1].split(",").map(Number));
      const text = bytes.toString("latin1");
      if (text.includes("_userland_trampoline_address") && text.includes("_start")) return { bytes, dir };
    }
  }
  return null;
}

// ---------------------------------------------------------------- thèmes

// Fichiers .liteworks téléchargeables (web/dist/library/).
const LIBDIR = path.join(DIST, "library");
const keepLib = new Set();
function writeLiteworks(id, bytes) {
  fs.mkdirSync(LIBDIR, { recursive: true });
  const name = `${id}.liteworks`;
  const file = path.join(LIBDIR, name);
  // Réécrit seulement si le contenu change (date fixe dans l'archive).
  if (!fs.existsSync(file) || Buffer.compare(fs.readFileSync(file), Buffer.from(bytes)) !== 0) fs.writeFileSync(file, bytes);
  keepLib.add(name);
  return `dist/library/${name}`;
}
const ZIP_DATE = new Date(2026, 0, 1);

function buildThemes(catalog) {
  const outDir = path.join(DIST, "themes");
  fs.mkdirSync(outDir, { recursive: true });
  if (!fs.existsSync(LIBRARY)) {
    warn("library/themes/ absent : aucun thème dans la bibliothèque.");
    cleanThemes(outDir, new Set());
    return;
  }
  const entries = Pack.readThemeFolder(LIBRARY, { loadImages: false, skip: (f) => f.startsWith("_") || f.startsWith(".") });
  const keep = new Set();
  for (const e of entries) {
    const id = e.folder.toLowerCase().replace(/[^a-z0-9_-]+/g, "-");
    const item = {
      id,
      name: e.theme.name,
      author: e.values.auteur || "",
      description: e.values.description || "",
      personal: ThemeIni.bool(e.values.personnel, false),
      credits: LiteworksFile.creditsFrom(e.values) || null,
      values: e.values,
      download: null,
      image: null,
      pixels: null,
    };
    if (e.imageFile) {
      const raw = path.join(outDir, `${id}.565`);
      const preview = path.join(outDir, `${id}.png`);
      const srcTime = Math.max(fs.statSync(e.imageFile).mtimeMs, fs.statSync(__filename).mtimeMs);
      let pixels = null;
      if (fs.existsSync(raw) && fs.existsSync(preview) && fs.statSync(raw).mtimeMs >= srcTime) {
        pixels = new Uint8Array(fs.readFileSync(raw));
      } else {
        try {
          process.stdout.write(`  conversion ${path.relative(ROOT, e.imageFile)}… `);
          pixels = Pack.loadWallpaper(e.imageFile);
          fs.writeFileSync(raw, pixels);
          fs.writeFileSync(preview, png(rgb565ToRgb(pixels), 320, 240));
          console.log("ok");
        } catch (err) {
          console.log("échec");
          warn(`${e.folder} : conversion de l'image impossible (${String(err.message).split("\n")[0]})`);
        }
      }
      if (pixels) {
        item.image = `dist/themes/${id}.png`;
        item.pixels = `dist/themes/${id}.565`;
      }
    }
    try {
      const ini = fs.readFileSync(path.join(LIBRARY, e.folder, "theme.ini"), "utf8");
      const image = e.imageFile ? { name: path.basename(e.imageFile), data: new Uint8Array(fs.readFileSync(e.imageFile)) } : null;
      item.download = writeLiteworks(id, LiteworksFile.writeTheme({ ini, values: e.values, image, manifest: { id } }, { date: ZIP_DATE }));
    } catch (err) {
      warn(`${e.folder} : fichier .liteworks impossible (${err.message})`);
    }
    catalog.themes.push(item);
    keep.add(`${id}.565`).add(`${id}.png`);
    console.log(`  thème ${item.name}${item.personal ? " (image personnelle)" : ""}`);
  }
  cleanThemes(outDir, keep);
}

// Retire de web/dist/themes/ les conversions de thèmes qui n'existent plus.
function cleanThemes(outDir, keep) {
  for (const file of fs.readdirSync(outDir)) {
    if (/\.(565|png)$/.test(file) && !keep.has(file)) fs.unlinkSync(path.join(outDir, file));
  }
}

// ---------------------------------------------------------------- plugins

function buildPlugins(catalog) {
  if (!fs.existsSync(PLUGINS)) return;
  for (const file of fs.readdirSync(PLUGINS).sort()) {
    if (!file.endsWith(".lsc")) continue;
    const source = fs.readFileSync(path.join(PLUGINS, file), "utf8");
    // En-tête « # nom : … », « # couleur : #RRGGBB », « # icone : » + dessin (docs/litescript.md).
    const { meta, icon } = LscHeader.read(source);
    const slug = (s) => String(s).toLowerCase().replace(/[^a-z0-9_.-]+/g, "-").slice(0, 15);
    const id = slug(meta.id || path.basename(file, ".lsc"));
    const name = meta.nom || id;
    catalog.plugins.push({
      id, file, name, description: meta.description || "", tint: meta.couleur || "#64748B",
      icon: icon ? Buffer.from(icon).toString("hex") : "", author: meta.auteur || "", source, download: null,
    });
    const item = catalog.plugins[catalog.plugins.length - 1];
    try {
      item.download = writeLiteworks(`plugin-${id}`, LiteworksFile.writePlugin({ source, meta, manifest: { id } }, { date: ZIP_DATE }));
    } catch (err) {
      warn(`${file} : fichier .liteworks impossible (${err.message})`);
    }
    console.log(`  plugin ${name} (${file})`);
  }
}

// ---------------------------------------------------------------- main

function main() {
  fs.mkdirSync(DIST, { recursive: true });
  const catalog = { generated: new Date().toISOString(), app: null, eadk: false, themes: [], plugins: [], warnings };

  if (fs.existsSync(NWA)) {
    fs.copyFileSync(NWA, path.join(DIST, "liteworks.nwa"));
    catalog.app = { file: "dist/liteworks.nwa", size: fs.statSync(NWA).size, built: fs.statSync(NWA).mtime.toISOString() };
    console.log(`  liteworks.nwa (${(catalog.app.size / 1024).toFixed(0)} Ko)`);
  } else {
    warn("output/device/liteworks.nwa absent : lancez « make » (WSL) avant, sinon l'installation sera impossible.");
  }

  const eadk = extractEadk();
  if (eadk) {
    fs.writeFileSync(path.join(DIST, "eadk.o"), eadk.bytes);
    catalog.eadk = true;
    console.log(`  eadk.o (${eadk.bytes.length} octets, depuis ${eadk.dir})`);
  } else {
    warn("nwlink 1.0.0 introuvable dans le cache npx : installation WebUSB indisponible " +
      "(lancez une fois « npx --yes -- nwlink@1.0.0 --help »).");
  }

  buildThemes(catalog);
  buildPlugins(catalog);
  if (fs.existsSync(LIBDIR)) {
    for (const f of fs.readdirSync(LIBDIR)) if (f.endsWith(".liteworks") && !keepLib.has(f)) fs.unlinkSync(path.join(LIBDIR, f));
  }

  fs.writeFileSync(path.join(DIST, "catalog.json"), JSON.stringify(catalog, null, 1));
  console.log(`web/dist/catalog.json : ${catalog.themes.length} thème(s), ${catalog.plugins.length} plugin(s)` +
    (warnings.length ? `, ${warnings.length} avertissement(s)` : ""));
}

try {
  main();
} catch (e) {
  console.error(e.message);
  process.exit(1);
}
