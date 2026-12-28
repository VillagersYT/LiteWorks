// Transforme les images déposées dans library/themes/_a-importer/ en thèmes
// de la bibliothèque (library/themes/<identifiant>/theme.ini + fond.jpg), avec
// des couleurs choisies automatiquement d'après l'image (web/js/lib/palette.js).
//
// Image : recadrée en 4:3 et réduite en 640x480 (2x l'écran de la calculatrice,
// pour des aperçus nets sur le site ; pack-themes.js la ramène en 320x240),
// JPEG progressif qualité 82 sans métadonnées (~50-120 Ko). Le cadrage garde
// le sujet : position choisie à la main pour les images connues (CADRAGE),
// sinon zone la plus « riche » (couleurs vives, détails) avec une préférence
// pour le centre. Les originaux de _a-importer/ ne sont jamais modifiés.
//
// Les nouveaux thèmes sont marqués « personnel = oui » : à retirer une fois les
// crédits (oeuvre, annee, studio, source, lien) renseignés (library/README.md).
//
// Usage : node scripts/import-themes.js [--force | --images]
//   --force   refait tout (image + theme.ini : les couleurs ajustées sont perdues)
//   --images  refait seulement les images des thèmes existants (theme.ini gardé)
// ImageMagick est lancé dans WSL sous Windows.
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");

const ROOT = path.join(__dirname, "..");
const INBOX = path.join(ROOT, "library", "themes", "_a-importer");
const OUT = path.join(ROOT, "library", "themes");
const W = 320, H = 240;          // écran de la calculatrice (palette)
const IW = 640, IH = 480;        // image enregistrée
const QUALITY = 82;
const force = process.argv.includes("--force");
const imagesOnly = process.argv.includes("--images");

const palette = require(path.join(ROOT, "web", "js", "lib", "palette.js"));

function toWsl(p) {
  const abs = path.resolve(p).replace(/\\/g, "/");
  const m = /^([A-Za-z]):\/(.*)$/.exec(abs);
  return m ? `/mnt/${m[1].toLowerCase()}/${m[2]}` : abs;
}

// ImageMagick : `convert` direct, sinon via WSL (chemins traduits).
let viaWsl = process.platform === "win32";
function magick(args, files) {
  const opts = { maxBuffer: 64 << 20, stdio: ["ignore", "pipe", "pipe"] };
  if (!viaWsl) {
    try {
      return execFileSync("convert", args, opts);
    } catch (err) {
      if (err.code !== "ENOENT") throw err;
      viaWsl = true;
    }
  }
  const wargs = args.map((a, i) => (files.includes(i) ? toWsl(a) : a));
  return execFileSync("wsl", ["-d", process.env.LW_WSL_DISTRO || "Ubuntu", "-u", "root", "--", "convert", ...wargs], opts);
}

function size(file) {
  const [w, h] = String(magick([file, "-auto-orient", "-format", "%w %h", "info:"], [0])).trim().split(/\s+/).map(Number);
  return { w, h };
}

// Pixels RGB w x h de toute l'image (déformée), pour chercher le sujet.
function readRgb(file, w, h) {
  return magick([file, "-auto-orient", "-resize", `${w}x${h}!`, "-depth", "8", "rgb:-"], [0]);
}

// Cadrage automatique : position (0 = bord gauche / haut, 1 = bord droit / bas)
// de la fenêtre 4:3 qui contient le plus de « matière » (saturation + détails),
// pondérée vers le centre (et vers le haut pour une image en hauteur : visages).
function autoFocus(file, w, h) {
  const wide = w * IH >= h * IW;
  const sw = wide ? Math.max(4, Math.round((96 * w) / h)) : 128;
  const sh = wide ? 96 : Math.max(4, Math.round((128 * h) / w));
  const rgb = readRgb(file, sw, sh);
  const n = wide ? sw : sh;                  // axe à parcourir
  const win = wide ? 128 : 96;               // taille de la fenêtre sur cet axe
  if (n <= win) return 0.5;
  const energy = new Float64Array(n);
  const lum = (i) => 0.299 * rgb[i] + 0.587 * rgb[i + 1] + 0.114 * rgb[i + 2];
  for (let y = 1; y < sh; y++) {
    for (let x = 1; x < sw; x++) {
      const i = (y * sw + x) * 3;
      const r = rgb[i], g = rgb[i + 1], b = rgb[i + 2];
      const max = Math.max(r, g, b), min = Math.min(r, g, b);
      const sat = max ? (max - min) / max : 0;
      const grad = Math.abs(lum(i) - lum(i - 3)) + Math.abs(lum(i) - lum(i - sw * 3));
      energy[wide ? x : y] += sat * (max / 255) + grad / 64;
    }
  }
  let best = 0.5, bestScore = -Infinity;
  for (let s = 0; s + win <= n; s++) {
    let e = 0;
    for (let k = s; k < s + win; k++) e += energy[k];
    const pos = s / (n - win);
    const prior = wide ? 1 - 0.35 * Math.abs(pos - 0.5) : 1 - 0.35 * Math.abs(pos - 0.25);
    if (e * prior > bestScore) { bestScore = e * prior; best = pos; }
  }
  return best;
}

// Image -> fond.jpg 640x480 recadré (focus = position du cadre sur l'axe en trop).
function makeImage(src, dst, focus) {
  const { w, h } = size(src);
  const scale = Math.max(IW / w, IH / h);
  const rw = Math.max(IW, Math.round(w * scale)), rh = Math.max(IH, Math.round(h * scale));
  const f = Math.min(1, Math.max(0, focus ?? autoFocus(src, w, h)));
  const x = rw > IW ? Math.round(f * (rw - IW)) : 0;
  const y = rh > IH ? Math.round(f * (rh - IH)) : 0;
  magick([src, "-auto-orient", "-colorspace", "sRGB", "-resize", `${rw}x${rh}!`,
          "-crop", `${IW}x${IH}+${x}+${y}`, "+repage", "-strip", "-interlace", "Plane",
          "-sampling-factor", "4:2:0", "-quality", String(QUALITY), dst], [0, 16]);
  return f;
}

function slug(name) {
  return name.normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase()
    .replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "").slice(0, 40) || "theme";
}

// Titre complet : « Lupin - 1 » -> « Lupin » (numéro de l'image retiré).
function title(name) {
  const words = name.replace(/\s+-\s+\d+$/, "").replace(/_+/g, " ").replace(/\s+/g, " ").trim();
  return words.charAt(0).toUpperCase() + words.slice(1);
}

// Noms courts connus (le nom affiché tient en 19 octets) ; sinon on coupe
// entre deux mots.
const SHORT = {
  "alya sometimes hides her feelings in russian": "Roshidere",
  "assassination classroom": "Assassination",
  "la sorcière invincible tueuse de slime depuis 300 ans": "Sorcière Slime",
  "le quotidien du roi immortel": "Roi Immortel",
  "le voyage de chihiro": "Chihiro",
  "mashle - magic and muscles": "Mashle",
  "moi quand je me réincarne en épée": "Épée réincarnée",
  "moi, quand je me réincarne en slime": "Tensura",
  "myi nstant death ability is so overpowered, no one in this other world stands a chance against me":
    "Instant Death",
  "que ça vous serve de leçon !": "Leçon",
  "rascal does not dream of bunny girl senpai": "Bunny Girl Senpai",
  "spy x family": "Spy×Family",
  "the eminence in shadow": "Eminence in Shadow",
  "your name.": "Your Name",
};

// Cadrage choisi à la main (position horizontale du cadre 4:3 dans l'image
// 16:9 : 0 = à gauche, 0,5 = au centre, 1 = à droite) pour garder les
// personnages principaux.
const CADRAGE = {
  "alya sometimes hides her feelings in russian": 1,
  "arcane": 0.5,
  "assassination classroom": 0.5,
  "fluffy paradise": 1,
  "la sorcière invincible tueuse de slime depuis 300 ans": 0.5,
  "le quotidien du roi immortel": 0.5,
  "le voyage de chihiro": 0.75,
  "lupin": 1,
  "mashle - magic and muscles": 0.5,
  "moi quand je me réincarne en épée": 0.6,
  "moi, quand je me réincarne en slime": 0.5,
  "my dress-up darling": 0.25,
  "myi nstant death ability is so overpowered, no one in this other world stands a chance against me": 0.5,
  "que ça vous serve de leçon !": 0.55,
  "rascal does not dream of bunny girl senpai": 0.5,
  "spy x family": 0.85,
  "the eminence in shadow": 0.5,
  "your name.": 0.55,
};

function shortName(full) {
  const known = SHORT[full.toLowerCase()];
  if (known) return known;
  if (Buffer.byteLength(full, "utf8") <= 19) return full;
  let out = "";
  for (const word of full.split(" ")) {
    const next = out ? out + " " + word : word;
    if (Buffer.byteLength(next, "utf8") > 19) break;
    out = next;
  }
  return out || full;
}

// Nom affiché : 19 octets UTF-8 au plus (taille du champ dans les données).
function fitName(name) {
  let out = "";
  for (const ch of name) {
    if (Buffer.byteLength(out + ch, "utf8") > 19) break;
    out += ch;
  }
  return out.trim();
}

const kb = (file) => `${Math.round(fs.statSync(file).size / 1024)} Ko`;

if (!fs.existsSync(INBOX)) {
  console.log(`Rien à importer : ${path.relative(ROOT, INBOX)} n'existe pas.`);
  process.exit(0);
}
const images = fs.readdirSync(INBOX).filter((f) => /\.(jpe?g|png|webp|bmp|gif|avif)$/i.test(f)).sort();
if (images.length === 0) console.log(`Aucune image dans ${path.relative(ROOT, INBOX)}.`);

for (const file of images) {
  const base = path.basename(file, path.extname(file));
  const full = title(base);
  const id = slug(full);
  const dir = path.join(OUT, id);
  const ini = path.join(dir, "theme.ini");
  const exists = fs.existsSync(ini);
  if (exists && !force && !imagesOnly) {
    console.log(`  ${id} : déjà présent (--images ou --force pour refaire)`);
    continue;
  }
  if (!exists && imagesOnly) continue;
  fs.mkdirSync(dir, { recursive: true });
  const image = path.join(dir, "fond.jpg");
  // Anciennes images (autre extension) remplacées par fond.jpg.
  for (const f of fs.readdirSync(dir)) if (/^fond\./i.test(f) && f !== "fond.jpg") fs.unlinkSync(path.join(dir, f));
  const focus = makeImage(path.join(INBOX, file), image, CADRAGE[full.toLowerCase()]);

  if (imagesOnly) {
    const text = fs.readFileSync(ini, "utf8");
    if (!/^image\s*=\s*fond\.jpg\s*$/m.test(text)) fs.writeFileSync(ini, text.replace(/^image\s*=.*$/m, "image = fond.jpg"));
    console.log(`  ${id} : image refaite (cadrage ${focus.toFixed(2)}, ${kb(image)})`);
    continue;
  }
  const colors = palette.fromPixels(readRgb(image, W, H), W, H);
  const lines = [
    `# Importé de ${file} par scripts/import-themes.js (couleurs automatiques, à ajuster).`,
    `# Crédits à compléter (oeuvre, annee, studio, source, lien) puis retirer « personnel ».`,
    `nom = ${fitName(shortName(full))}`,
    `image = fond.jpg`,
    `personnel = oui`,
    `description = ${full}`,
  ];
  for (const [key, value] of Object.entries(colors)) lines.push(`${key} = ${value}`);
  fs.writeFileSync(ini, lines.join("\n") + "\n");
  console.log(`  ${id} : ${fitName(shortName(full))} (cadrage ${focus.toFixed(2)}, ${kb(image)}, accent ${colors.accent})`);
}
