// Empaquette les thèmes perso (themes/<dossier>/theme.ini + image) en données
// externes LiteWorks au format LWPK (docs/format-donnees.md) : section THEM
// (thèmes + images 320x240 compressées en BC1, 37,5 Ko chacune, voir
// docs/format-donnees.md) et section CONF (réglages par défaut).
// LW_IMAGE_FORMAT=brut : images brutes RGB565 (150 Ko) + images voilées
// précalculées, comme avant la compression.
// Les images (tout format lu par ImageMagick) sont recadrées en 320x240.
// Le format binaire est écrit par web/js/lib/ (code partagé avec le site).
// Usage : node scripts/pack-themes.js themes output/themes.bin
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");

const Image565 = require("../web/js/lib/image565.js");
const ThemeIni = require("../web/js/lib/theme-ini.js");
const Lwpk = require("../web/js/lib/lwpk.js");

const W = 320, H = 240;

// Chemin Windows -> chemin WSL (F:\a\b -> /mnt/f/a/b).
function wslPath(file) {
  const abs = path.resolve(file);
  const m = /^([A-Za-z]):[\\/](.*)$/.exec(abs);
  return m ? `/mnt/${m[1].toLowerCase()}/${m[2].replace(/\\/g, "/")}` : abs.replace(/\\/g, "/");
}

// ImageMagick : directement sous Linux / WSL, via « wsl » sous Windows.
function magick(args) {
  const opts = { maxBuffer: 64 << 20, stdio: ["ignore", "pipe", "pipe"] };
  if (process.platform === "win32") {
    return execFileSync("wsl", ["-d", process.env.LW_WSL_DISTRO || "Ubuntu", "-u", "root", "--", "convert", ...args], opts);
  }
  return execFileSync("convert", args, opts);
}

// Image -> RGB 8 bits recadrée au centre en 320x240.
function loadRgb(file) {
  const src = process.platform === "win32" ? wslPath(file) : file;
  return magick([
    src, "-auto-orient", "-resize", `${W}x${H}^`, "-gravity", "center", "-extent", `${W}x${H}`,
    "-depth", "8", "rgb:-",
  ]);
}

// Image -> RGB565 petit-boutiste tramé.
function loadWallpaper(file) {
  return Image565.ditherRgb565(new Uint8Array(loadRgb(file)), W, H);
}

// Lit les thèmes d'un dossier : [{ folder, values, theme, image, imageName, imageFile }].
function readThemeFolder(dir, options = {}) {
  const out = [];
  for (const folder of fs.existsSync(dir) ? fs.readdirSync(dir).sort() : []) {
    if (options.skip && options.skip(folder)) continue;
    const ini = path.join(dir, folder, "theme.ini");
    if (!fs.existsSync(ini)) continue;
    const where = path.relative(".", ini);
    const values = ThemeIni.parse(fs.readFileSync(ini, "utf8"), where);
    const entry = { folder, values, theme: ThemeIni.normalize(values, folder, where), image: null, imageName: null };
    if (values.image) {
      const file = path.join(dir, folder, values.image);
      if (!fs.existsSync(file)) throw new Error(`${where} : image introuvable « ${values.image} »`);
      entry.imageFile = file;
      entry.imageName = values.image;
      if (options.loadImages !== false) entry.image = loadWallpaper(file);
    }
    out.push(entry);
  }
  return out;
}

// Conteneur LWPK : THEM + CONF par défaut.
function buildPackage(entries, options = {}) {
  const raw = options.raw !== undefined ? options.raw : /^(brut|raw)$/i.test(process.env.LW_IMAGE_FORMAT || "");
  const them = Lwpk.buildThemes(entries, { raw });
  const conf = Lwpk.buildConf({ installed: Lwpk.ALL_BUILTINS, enabled: Lwpk.DEFAULT_ENABLED });
  return { bytes: Lwpk.buildPackage([["THEM", them.bytes], ["CONF", conf]]), them };
}

function main() {
  const [dir, out] = process.argv.slice(2);
  if (!dir || !out) {
    console.error("Usage : node scripts/pack-themes.js <dossier des thèmes> <sortie.bin>");
    process.exit(2);
  }
  const entries = readThemeFolder(dir);
  for (const e of entries) console.log(`  ${e.theme.name}${e.imageName ? ` (image ${e.imageName})` : ""}`);
  if (entries.filter((e) => e.image).length > Lwpk.MAX_WALLPAPERS) throw new Error(`Maximum ${Lwpk.MAX_WALLPAPERS} images.`);
  const { bytes, them } = buildPackage(entries);
  fs.mkdirSync(path.dirname(out), { recursive: true });
  fs.writeFileSync(out, bytes);
  console.log(
    `${them.themeCount} thème(s), ${them.imageCount} image(s) + ${them.bakedCount} précalculée(s) -> ` +
      `${out} (LWPK, ${(bytes.length / 1024).toFixed(0)} Ko)`);
}

module.exports = { W, H, wslPath, magick, loadRgb, loadWallpaper, readThemeFolder, buildPackage };

if (require.main === module) {
  try {
    main();
  } catch (e) {
    console.error(e.message);
    process.exit(1);
  }
}
