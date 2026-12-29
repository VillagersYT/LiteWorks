// Tests des modules partagés du site (web/js/lib) :
//  1. lwpk.js : conteneur LWPK, sections THEM / CONF / PLUG vérifiés octet par
//     octet d'après docs/format-donnees.md ;
//  2. image565.js + lwpk.js : la section THEM de themes/apothicaire est
//     identique quand les modules sont chargés comme sous Node (require) ou
//     comme dans le navigateur (scripts sans module), et identique à
//     l'empreinte de référence (tramage + encodeur BC1 inchangés) —
//     nécessite ImageMagick. Décodeur C = JS : bash scripts/wallpaper-test.sh ;
//  3. palette.js : clés et formats attendus, contraste du texte ;
//  4. nwalink.js : l'image liée est identique à « nwlink nwa-bin » pour deux
//     plans mémoire (nécessite output/device/liteworks.nwa, nwlink 1.0.0 et
//     les données externes output/themes.bin ; --rapide pour sauter) ;
//  5. liteworks-file.js : fichiers .liteworks (ZIP) écrits puis relus à
//     l'identique, section THEM d'un thème .liteworks identique à celle du
//     dossier d'origine (ImageMagick), fichiers abîmés refusés.
// Usage : node scripts/web-test.js [--rapide]
const fs = require("fs");
const path = require("path");
const crypto = require("crypto");
const { execFileSync } = require("child_process");

const ROOT = path.resolve(__dirname, "..");
const Image565 = require("../web/js/lib/image565.js");
const Lwpk = require("../web/js/lib/lwpk.js");
const ThemeIni = require("../web/js/lib/theme-ini.js");
const Palette = require("../web/js/lib/palette.js");
const NwaLink = require("../web/js/lib/nwalink.js");
const LiteworksFile = require("../web/js/lib/liteworks-file.js");

// Section THEM de themes/ (LWT2, image BC1).
// Avant la compression (ancien pack-themes.js, LWT1, 307320 octets par image) :
const OLD_THEMES_RAW_SHA256 = "fa0857068c3edb54677f0cfadc05b1d2c5f9b47fa4cd52598cf42b0834aaec52";
const THEMES_SHA256 = "4c550ca3aa4d87d1585f292dc6ad6fc1aaa7a25803e56e52bd2b7d56c52e6985";
const APOTHICAIRE_SHA256 = "1a61d6d689e3ab6d936fd3108ffc2e2c04f3cd20c8cc2e83c317b6a2f7c8099e";
// Image tramée RGB565 de themes/apothicaire (inchangée depuis l'ancien packer).
const APOTHICAIRE_565_SHA256 = "80d4092703a42502e3304e16cce2fff28bdee2ceee78105a041ae42e9c5b0006";

let failures = 0, checks = 0;
function ok(cond, what) {
  checks++;
  if (!cond) {
    failures++;
    console.log(`  ÉCHEC : ${what}`);
  }
}
function eq(actual, expected, what) {
  ok(actual === expected, `${what} : ${actual} au lieu de ${expected}`);
}
const u16 = (b, o) => b[o] | (b[o + 1] << 8);
const u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;
const str = (b, o, n) => {
  let e = o;
  while (e < o + n && b[e]) e++;
  return Buffer.from(b.subarray(o, e)).toString("utf8");
};
const sha = (b) => crypto.createHash("sha256").update(b).digest("hex");
const same = (a, b) => Buffer.compare(Buffer.from(a), Buffer.from(b)) === 0;

// ------------------------------------------------------------ 1. LWPK
function testFormat() {
  console.log("1. Format LWPK");
  // Image synthétique : dégradé.
  const rgb = new Uint8Array(320 * 240 * 3);
  for (let y = 0; y < 240; y++) {
    for (let x = 0; x < 320; x++) {
      const i = (y * 320 + x) * 3;
      rgb[i] = x * 255 / 319; rgb[i + 1] = y * 255 / 239; rgb[i + 2] = 128;
    }
  }
  const image = Image565.ditherRgb565(rgb);
  eq(image.length, 153600, "taille image");
  const a = ThemeIni.normalize(ThemeIni.parse("nom = Été très long nom ici\nvoile = 40\naccent = #112233\npolice = points\nombre = oui\npar_defaut = oui"), "a");
  const b = ThemeIni.normalize({ nom: "Sans image", halos: "non" }, "b");
  const them = Lwpk.buildThemes([{ theme: a, image, imageName: "fond.png" }, { theme: b }]);
  const t = them.bytes;
  eq(str(t, 0, 4), "LWT2", "THEM magique");
  eq(u16(t, 4), 2, "nb thèmes");
  eq(u16(t, 6), 1, "nb images (BC1 : pas d'image voilée)");
  eq(str(t, 8, 20), "Été très long no", "nom tronqué à 19 octets UTF-8 sans couper un caractère");
  eq(t[8 + 19], 0, "nom terminé par 0");
  eq(t[8 + 26], 0x11, "accent R");
  eq(t[8 + 27], 0x22, "accent G");
  eq(t[8 + 28], 0x33, "accent B");
  eq(t[8 + 38] << 16 | t[8 + 39] << 8 | t[8 + 40], 0x2c2260, "teinte du verre = surface par défaut");
  eq(t[8 + 41], 0, "image du thème 0");
  eq(t[8 + 42], 40, "voile");
  eq(t[8 + 46], 2, "police points");
  eq(t[8 + 47], 1, "ombre");
  eq(t[8 + 48], 1, "halos par défaut");
  eq(t[8 + 49], 1, "par défaut");
  eq(t[8 + 50], 0xff, "pas d'image voilée précalculée");
  eq(t[72 + 41], 0xff, "thème 1 sans image (i8 -1)");
  eq(t[72 + 48], 0, "thème 1 halos non");
  eq(t[72 + 50], 0xff, "thème 1 sans image voilée");
  const entries = 8 + 2 * 64;
  eq(str(t, entries, 20), "fond.png", "nom de l'image");
  const first = u32(t, entries + 20);
  eq(first, (entries + 32 + 3) & ~3, "position des données alignée");
  eq(u32(t, entries + 24), 38400, "taille des données BC1");
  eq(t[entries + 28], 1, "format BC1");
  const bc1 = Image565.encodeBc1(image);
  ok(same(t.subarray(first, first + 38400), bc1), "données BC1 de l'image");
  eq(t.length, first + 38400, "taille THEM");
  eq(Lwpk.estimateThemes([{ hasImage: true }, {}]), t.length, "estimation de la taille");
  const rt = Lwpk.readThemes(t);
  eq(rt.version, 2, "relecture : version");
  eq(rt.images.length === 1 && rt.images[0].format, 1, "relecture : format");
  eq(rt.themes[0].dim, 40, "relecture : voile");
  // Qualité : décodage proche de l'image tramée (PSNR), voile comparé au voile brut.
  const psnr = (x, y) => {
    let e = 0;
    for (let i = 0; i < x.length; i += 2) {
      const p = x[i] | (x[i + 1] << 8), q = y[i] | (y[i + 1] << 8);
      const d = [((p >> 11) - (q >> 11)) * 255 / 31, (((p >> 5) & 63) - ((q >> 5) & 63)) * 255 / 63, ((p & 31) - (q & 31)) * 255 / 31];
      e += d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    }
    return 10 * Math.log10(255 * 255 / (e / (x.length / 2 * 3)));
  };
  const plain = psnr(Image565.decodeBc1(bc1), image);
  ok(plain > 30, `BC1 : PSNR ${plain.toFixed(1)} dB (> 30)`);
  const veiled = psnr(Image565.decodeBc1(bc1, { top: a.colors[0], bottom: a.colors[1], dim: 40 }),
                      Image565.bakeVeil(image, a.colors[0], a.colors[1], 40));
  ok(veiled > 30, `BC1 voilé : PSNR ${veiled.toFixed(1)} dB (> 30)`);
  // Option images brutes : image + image voilée précalculée, format 0.
  const rawThem = Lwpk.buildThemes([{ theme: a, image, imageName: "fond.png" }, { theme: b }], { raw: true }).bytes;
  eq(u16(rawThem, 6), 2, "brut : nb images (1 + 1 voilée)");
  eq(rawThem[8 + 50], 1, "brut : index de l'image voilée");
  eq(rawThem[entries + 28], 0, "brut : format 0");
  eq(rawThem[entries + 32], 1, "brut : image voilée, préfixe \\x01");
  const r0 = u32(rawThem, entries + 20), r1 = u32(rawThem, entries + 52);
  eq(r1, r0 + 153600, "brut : image voilée après l'image");
  ok(same(rawThem.subarray(r0, r0 + 153600), image), "brut : pixels de l'image");
  ok(same(rawThem.subarray(r1, r1 + 153600), Image565.bakeVeil(image, a.colors[0], a.colors[1], 40)), "brut : pixels voilés");

  const conf = Lwpk.buildConf({ installed: 0b10110, enabled: 0b00110, label: "Mon paquet" });
  // Clé 4 = nombre d'extensions intégrées (longueur de Lwpk.BUILTINS).
  const countHex = Lwpk.BUILTINS.length.toString(16).padStart(2, "0") + "000000";
  eq(Buffer.from(conf).toString("hex"), "0404" + countHex + "01041600000002040600000003" + "0a" + Buffer.from("Mon paquet").toString("hex"), "CONF");

  const icon = new Uint8Array(128);
  icon[0] = 0x80;
  icon[127] = 0x01;
  const code1 = new Uint8Array([0x4c, 0x53, 0x42, 0x31, 9, 9, 9]); // « LSB1 » + 3 octets
  const code2 = new Uint8Array([0x4c, 0x53, 0x42, 0x31, 1, 2, 3, 4]);
  const plug = Lwpk.buildPlugins([
    { id: "flappy", name: "Flappy", description: "Un oiseau", tint: 0xffaa00, code: code1, icon },
    { id: "b", name: "Deuxième plugin au nom très long", tint: 0x123456, code: code2 },
  ]);
  eq(u16(plug, 0), 2, "PLUG nb");
  eq(u16(plug, 2), 0, "PLUG réservé");
  eq(str(plug, 4, 16), "flappy", "PLUG id");
  eq(str(plug, 4 + 16, 24), "Flappy", "PLUG nom");
  eq(str(plug, 4 + 40, 40), "Un oiseau", "PLUG description");
  eq(u32(plug, 4 + 80), 0xffaa00, "PLUG teinte");
  eq(u32(plug, 4 + 84), 4 + 2 * 224, "PLUG décalage du code 1");
  eq(u32(plug, 4 + 88), 7, "PLUG taille du code 1");
  eq(u32(plug, 4 + 92), 0, "PLUG options");
  eq(plug[4 + 96], 0x80, "PLUG icône premier octet");
  eq(plug[4 + 96 + 127], 0x01, "PLUG icône dernier octet");
  eq(str(plug, 228 + 16, 24), "Deuxième plugin au nom", "PLUG nom tronqué (23 octets max)");
  eq(u32(plug, 228 + 84), 4 + 2 * 224 + 8, "PLUG code 2 aligné sur 4");
  eq(str(plug, u32(plug, 228 + 84), 4), "LSB1", "PLUG code 2");
  eq(plug.length, 4 + 2 * 224 + 8 + 8, "PLUG taille");

  const pk = Lwpk.buildPackage([["THEM", t], ["CONF", conf], ["PLUG", plug]]);
  eq(str(pk, 0, 4), "LWPK", "LWPK magique");
  eq(u16(pk, 4), 1, "LWPK version");
  eq(u16(pk, 6), 3, "LWPK nb sections");
  eq(u32(pk, 8), pk.length, "LWPK taille totale");
  const sections = {};
  for (let i = 0; i < 3; i++) {
    const o = 12 + i * 12;
    const tag = str(pk, o, 4), off = u32(pk, o + 4), len = u32(pk, o + 8);
    sections[tag] = pk.subarray(off, off + len);
    eq(off & 3, 0, `section ${tag} alignée`);
    ok(off + len <= pk.length, `section ${tag} dans le fichier`);
  }
  eq(u32(pk, 16), 48, "THEM juste après l'en-tête (12 + 3 x 12)");
  ok(Buffer.compare(Buffer.from(sections.THEM), Buffer.from(t)) === 0, "contenu THEM");
  ok(Buffer.compare(Buffer.from(sections.CONF), Buffer.from(conf)) === 0, "contenu CONF");
  ok(Buffer.compare(Buffer.from(sections.PLUG), Buffer.from(plug)) === 0, "contenu PLUG");
  const back = Lwpk.readPackage(pk);
  eq(Object.keys(back.sections).join(","), "THEM,CONF,PLUG", "relecture");
}

// ----------------------------------------- 2. Node = navigateur, référence
// Charge image565.js et lwpk.js comme le fait la page (balises <script>, sans
// module : branche « navigateur » de l'en-tête UMD) dans un contexte isolé.
function browserModules() {
  const vm = require("vm");
  const sandbox = { TextEncoder, TextDecoder };
  sandbox.self = sandbox;
  vm.createContext(sandbox);
  for (const f of ["image565.js", "lwpk.js"]) {
    vm.runInContext(fs.readFileSync(path.join(ROOT, "web", "js", "lib", f), "utf8"), sandbox, { filename: f });
  }
  return { Image565: sandbox.Image565, Lwpk: sandbox.Lwpk };
}

function testPackers() {
  console.log("2. Section THEM : Node = navigateur, empreinte de référence (themes/apothicaire)");
  const Pack = require("./pack-themes.js");
  let entries;
  try {
    entries = Pack.readThemeFolder(path.join(ROOT, "themes"));
  } catch (e) {
    console.log(`  ignoré : ImageMagick indisponible (${String(e.message).split("\n")[0]})`);
    return;
  }
  const { bytes } = Pack.buildPackage(entries, { raw: false });
  const pk = Lwpk.readPackage(bytes);
  const browser = browserModules();
  ok(browser.Image565 && browser.Lwpk && browser.Lwpk !== Lwpk, "modules chargés comme dans le navigateur");
  const rgb = new Uint8Array(Pack.loadRgb(path.join(ROOT, "themes", "apothicaire", "fond.jpg")));
  const image = Image565.ditherRgb565(rgb);
  eq(sha(image), APOTHICAIRE_565_SHA256, "SHA-256 de l'image tramée (inchangée)");
  const browserImage = browser.Image565.ditherRgb565(rgb);
  ok(same(browserImage, image), "tramage : navigateur = Node");
  const browserThem = browser.Lwpk.buildThemes(entries.map((e) => (e.image ? { ...e, image: browserImage } : e))).bytes;
  ok(same(browserThem, pk.sections.THEM), "section THEM : navigateur = Node");
  eq(sha(pk.sections.THEM), THEMES_SHA256, "SHA-256 de la section THEM");
  // Images brutes (LW_IMAGE_FORMAT=brut) : mêmes tables et pixels que l'ancien
  // LWT1 (reconstruit : magique LWT1, entrées de 24 octets).
  const raw = Lwpk.buildThemes(entries, { raw: true }).bytes, rt = Lwpk.readThemes(raw);
  const nt = rt.themes.length, ni = rt.images.length;
  let off = (8 + 64 * nt + 24 * ni + 3) & ~3;
  const head = new Uint8Array(off);
  head.set(raw.subarray(0, 8 + 64 * nt));
  head.set(Buffer.from("LWT1"), 0);
  const parts = [head];
  rt.images.forEach((im, i) => {
    const o = 8 + 64 * nt + 24 * i;
    head.set(raw.subarray(8 + 64 * nt + 32 * i, 8 + 64 * nt + 32 * i + 20), o);
    new DataView(head.buffer).setUint32(o + 20, off, true);
    parts.push(im.data);
    off += im.data.length;
  });
  eq(sha(Buffer.concat(parts.map((x) => Buffer.from(x)))), OLD_THEMES_RAW_SHA256, "images brutes : identiques à l'ancien LWT1");
  const current = path.join(ROOT, "output", "themes.bin");
  if (fs.existsSync(current)) {
    const cur = Lwpk.readPackage(new Uint8Array(fs.readFileSync(current)));
    ok(Buffer.compare(Buffer.from(cur.sections.THEM), Buffer.from(pk.sections.THEM)) === 0, "output/themes.bin : même section THEM");
  }
  // Palette sur la vraie image.
  const p = Palette.fromPixels(rgb, 320, 240);
  console.log(`  palette automatique : ${JSON.stringify(p)}`);
}

// --------------------------------------------------------- 3. palette
function testPalette() {
  console.log("3. Palette automatique");
  const keys = ["fond_haut", "fond_bas", "accent", "surface", "texte", "texte_secondaire", "verre_teinte", "voile", "flou", "verre_opacite", "police", "ombre", "halos"];
  const make = (f) => {
    const rgb = new Uint8Array(320 * 240 * 3);
    for (let y = 0; y < 240; y++) for (let x = 0; x < 320; x++) rgb.set(f(x, y), (y * 320 + x) * 3);
    return rgb;
  };
  const images = {
    blanc: make(() => [250, 250, 250]),
    noir: make(() => [3, 3, 3]),
    ciel: make((x, y) => [80 + y / 3, 150 + y / 4, 240]),
    damier: make((x, y) => ((x >> 4) + (y >> 4)) & 1 ? [255, 220, 0] : [20, 10, 60]),
  };
  for (const [name, rgb] of Object.entries(images)) {
    const p = Palette.fromPixels(rgb, 320, 240);
    eq(Object.keys(p).sort().join(","), keys.slice().sort().join(","), `${name} : clés`);
    for (const k of keys.slice(0, 7)) ok(/^#[0-9A-F]{6}$/.test(p[k]), `${name} : ${k} = ${p[k]}`);
    for (const k of ["voile", "flou", "verre_opacite"]) ok(/^\d+$/.test(p[k]), `${name} : ${k} = ${p[k]}`);
    ok(["oui", "non"].includes(p.ombre), `${name} : ombre`);
    const c = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
    ok(Palette.contrast(c(p.texte), c(p.verre_teinte)) >= 7, `${name} : texte lisible sur la teinte du verre`);
    ok(Palette.contrast(c(p.accent), c(p.verre_teinte)) >= 3, `${name} : accent lisible sur la teinte du verre`);
  }
}

// ------------------------------------------------------- 5. .liteworks
// ZIP compressé (deflate), comme le ferait un autre outil.
function deflatedZip(files) {
  const zlib = require("zlib");
  const parts = [], central = [];
  let offset = 0;
  for (const f of files) {
    const name = Buffer.from(f.name), data = Buffer.from(f.data), comp = zlib.deflateRawSync(data);
    const crc = LiteworksFile.crc32(data);
    const loc = Buffer.alloc(30);
    loc.writeUInt32LE(0x04034b50, 0); loc.writeUInt16LE(20, 4); loc.writeUInt16LE(0x0800, 6); loc.writeUInt16LE(8, 8);
    loc.writeUInt32LE(crc, 14); loc.writeUInt32LE(comp.length, 18); loc.writeUInt32LE(data.length, 22); loc.writeUInt16LE(name.length, 26);
    const cen = Buffer.alloc(46);
    cen.writeUInt32LE(0x02014b50, 0); cen.writeUInt16LE(20, 4); cen.writeUInt16LE(20, 6); cen.writeUInt16LE(0x0800, 8); cen.writeUInt16LE(8, 10);
    cen.writeUInt32LE(crc, 16); cen.writeUInt32LE(comp.length, 20); cen.writeUInt32LE(data.length, 24); cen.writeUInt16LE(name.length, 28);
    cen.writeUInt32LE(offset, 42);
    parts.push(loc, name, comp);
    central.push(cen, name);
    offset += 30 + name.length + comp.length;
  }
  const cd = Buffer.concat(central), end = Buffer.alloc(22);
  end.writeUInt32LE(0x06054b50, 0); end.writeUInt16LE(files.length, 8); end.writeUInt16LE(files.length, 10);
  end.writeUInt32LE(cd.length, 12); end.writeUInt32LE(offset, 16);
  return new Uint8Array(Buffer.concat([...parts, cd, end]));
}

function testLiteworksFile() {
  console.log("5. Fichiers .liteworks");
  const LiteScript = require("../web/js/litescript/compiler.js");
  const zlib = require("zlib");
  const rejects = (bytes, re, what, opts = {}) => {
    let msg = "";
    try {
      LiteworksFile.read(bytes, opts);
    } catch (e) {
      msg = e.message;
    }
    ok(msg && re.test(msg), `${what} refusé (« ${msg || "accepté !"} »)`);
  };

  eq(LiteworksFile.crc32(Buffer.from("123456789")), 0xcbf43926, "CRC-32 de référence");

  // ZIP brut : écriture -> lecture identique (noms UTF-8, fichier vide, binaire).
  const bin = new Uint8Array(70000).map((_, i) => (i * 7919) & 255);
  const files = [{ name: "a.txt", data: "Été ✓" }, { name: "vide", data: "" }, { name: "dossier/bin.dat", data: bin }];
  const z = LiteworksFile.zip(files);
  const back = LiteworksFile.unzip(z);
  eq(back.map((f) => f.name).join(","), "a.txt,vide,dossier/bin.dat", "zip : noms");
  ok(Buffer.from(back[0].data).toString("utf8") === "Été ✓" && back[1].data.length === 0 && same(back[2].data, bin), "zip : contenus identiques");
  ok(same(LiteworksFile.zip(files, { date: new Date(2026, 0, 1) }), LiteworksFile.zip(files, { date: new Date(2026, 0, 1) })), "zip : déterministe à date fixe");

  // Thème (themes/apothicaire, image d'origine telle quelle).
  const dir = path.join(ROOT, "themes", "apothicaire");
  const ini = fs.readFileSync(path.join(dir, "theme.ini"), "utf8");
  const values = ThemeIni.parse(ini);
  const imageFile = path.join(dir, values.image);
  const image = new Uint8Array(fs.readFileSync(imageFile));
  const themeBytes = LiteworksFile.writeTheme({ ini, image: { name: values.image, data: image }, manifest: { auteur: "Test", version: "2.1" } });
  const t = LiteworksFile.read(themeBytes);
  eq(t.manifest.type, "theme", "thème : type");
  eq(t.manifest.nom, values.nom, "thème : nom");
  eq(t.manifest.auteur, "Test", "thème : auteur");
  eq(t.manifest.version, "2.1", "thème : version");
  eq(t.items.length, 1, "thème : un élément");
  ok(same(t.items[0].image.data, image), "thème : image identique");
  eq(t.items[0].ini.trim(), ini.trim(), "thème : theme.ini identique");
  eq(JSON.stringify(t.items[0].values), JSON.stringify(values), "thème : valeurs identiques");
  // Réécriture du fichier relu : mêmes octets (à date fixe).
  const d = { date: new Date(2026, 0, 1) };
  const w1 = LiteworksFile.writeTheme({ ini, image: { name: values.image, data: image } }, d);
  const r1 = LiteworksFile.read(w1).items[0];
  const w2 = LiteworksFile.writeTheme({ ini: r1.ini, image: r1.image, manifest: r1.manifest }, d);
  ok(same(w1, w2), "thème : écrire -> lire -> écrire identique");

  // Crédits (nouvelles clés de theme.ini) : tolérées et reprises dans le manifeste.
  const creditIni = "nom = Crédit\noeuvre = Le Voyage de Chihiro\nannee = 2001\nstudio = Studio Ghibli\nsource = TMDB\nlien = https://www.themoviedb.org/movie/129\n";
  const cr = LiteworksFile.read(LiteworksFile.writeTheme({ ini: creditIni, image: null }));
  eq(JSON.stringify(cr.manifest.credits), JSON.stringify({ oeuvre: "Le Voyage de Chihiro", annee: "2001", studio: "Studio Ghibli", source: "TMDB", lien: "https://www.themoviedb.org/movie/129" }), "crédits dans le manifeste");
  eq(cr.items[0].values.lien, "https://www.themoviedb.org/movie/129", "lien gardé par theme.ini");
  eq(cr.items[0].image, null, "thème sans image");
  ok(!/^image\s*=/m.test(cr.items[0].ini), "pas de ligne image sans image");
  const pkThemes = Lwpk.buildThemes([{ theme: ThemeIni.normalize(cr.items[0].values, "x") }]);
  ok(pkThemes.bytes.length === 8 + 64, "crédits ignorés par le format binaire");

  // Section THEM identique au dossier d'origine (ImageMagick).
  const Pack = require("./pack-themes.js");
  const tmp = fs.mkdtempSync(path.join(require("os").tmpdir(), "lw-file-"));
  try {
    const out = path.join(tmp, "apothicaire");
    fs.mkdirSync(out);
    for (const e of LiteworksFile.unzip(themeBytes)) if (e.name !== "liteworks.json") fs.writeFileSync(path.join(out, e.name), e.data);
    let a, b;
    try {
      a = Pack.readThemeFolder(path.join(ROOT, "themes"), { skip: (f) => f !== "apothicaire" });
      b = Pack.readThemeFolder(tmp);
    } catch (e) {
      console.log(`  section THEM ignorée : ImageMagick indisponible (${String(e.message).split("\n")[0]})`);
    }
    if (a && b) {
      ok(same(Lwpk.buildThemes(a).bytes, Lwpk.buildThemes(b).bytes), "thème .liteworks : section THEM identique au dossier");
      eq(sha(Lwpk.buildThemes(b).bytes), APOTHICAIRE_SHA256, "thème .liteworks : SHA-256 de référence");
    }
  } finally {
    fs.rmSync(tmp, { recursive: true, force: true });
  }

  // Extension.
  const source = fs.readFileSync(path.join(ROOT, "plugins", "exemples", "casse-briques.lsc"), "utf8");
  const pb = LiteworksFile.writePlugin({ source, manifest: { auteur: "Moi" } });
  const p = LiteworksFile.read(pb, { compile: LiteScript.compile });
  eq(p.manifest.type, "extension", "extension : type");
  eq(p.items[0].source, source, "extension : source identique");
  eq(p.manifest.nom, p.items[0].meta.nom, "extension : nom de l'en-tête");
  ok(/^#[0-9A-F]{6}$/i.test(p.manifest.couleur), "extension : couleur");
  eq(p.manifest.auteur, "Moi", "extension : auteur");
  ok(p.manifest.id.length <= 15, "extension : id de 15 caractères au plus");

  // Pack.
  const pack = LiteworksFile.writePack([
    { type: "theme", ini, image: { name: values.image, data: image } },
    { type: "extension", source },
    { type: "extension", source }, // même id : dossier renommé
  ], { nom: "Mon pack" });
  const pk = LiteworksFile.read(pack, { compile: LiteScript.compile });
  eq(pk.manifest.type, "pack", "pack : type");
  eq(pk.items.map((i) => i.type).join(","), "theme,extension,extension", "pack : éléments");
  eq(new Set(pk.manifest.contenu).size, 3, "pack : dossiers distincts");
  ok(same(pk.items[0].image.data, image) && pk.items[2].source === source, "pack : contenus identiques");

  // Archive refaite par un autre outil : compressée, dans un dossier racine.
  const entries = LiteworksFile.unzip(pb).map((e) => ({ name: "mon-plugin/" + e.name, data: e.data }));
  const dz = deflatedZip(entries);
  rejects(dz, /compress/, "ZIP compressé sans décompresseur");
  const dr = LiteworksFile.read(dz, { inflate: zlib.inflateRawSync, compile: LiteScript.compile });
  eq(dr.items[0].source, source, "ZIP compressé + dossier racine : relu");

  // Fichiers abîmés ou invalides.
  const flip = (bytes, at) => {
    const c = new Uint8Array(bytes);
    c[at] ^= 0x55;
    return c;
  };
  const off = Buffer.from(themeBytes).indexOf(Buffer.from(image.subarray(0, 64)));
  ok(off > 0, "image trouvée dans l'archive (stockée)");
  rejects(flip(themeBytes, off + 1000), /somme de contrôle/, "image modifiée (CRC)");
  rejects(themeBytes.subarray(0, themeBytes.length - 30), /corrompu|incomplet/, "fichier tronqué");
  rejects(themeBytes.subarray(0, 10), /trop court/, "fichier minuscule");
  rejects(image, /pas un fichier .liteworks/, "image renommée");
  rejects(LiteworksFile.zip([{ name: "theme.ini", data: ini }]), /liteworks.json absent/, "sans manifeste");
  const mk = (m, extra = []) => LiteworksFile.zip([{ name: "liteworks.json", data: typeof m === "string" ? m : JSON.stringify(m) }, ...extra]);
  rejects(mk("{ pas du json"), /JSON valide/, "manifeste illisible");
  rejects(mk({ format: 2, type: "theme", nom: "x" }), /format 2/, "format inconnu");
  rejects(mk({ format: 1, type: "jeu", nom: "x" }), /type « jeu »/, "type inconnu");
  rejects(mk({ format: 1, type: "theme" }), /nom/, "sans nom");
  rejects(mk({ format: 1, type: "theme", nom: "x", id: "../x" }), /identifiant/, "identifiant invalide");
  rejects(mk({ format: 1, type: "theme", nom: "x" }), /theme.ini.*absent/, "thème sans theme.ini");
  rejects(mk({ format: 1, type: "theme", nom: "x" }, [{ name: "theme.ini", data: "nom = x\naccent = rouge\n" }]), /couleur invalide/, "couleur invalide");
  rejects(mk({ format: 1, type: "theme", nom: "x" }, [{ name: "theme.ini", data: "nom = x\nimage = fond.png\n" }]), /absente/, "image absente");
  rejects(mk({ format: 1, type: "theme", nom: "x" }, [{ name: "theme.ini", data: "nom = x\nimage = fond.png\n" }, { name: "fond.png", data: "pas une image" }]), /image reconnue/, "image invalide");
  rejects(mk({ format: 1, type: "theme", nom: "x" }, [{ name: "theme.ini", data: "nom = x\n" }, { name: "../evil", data: "x" }]), /interdit/, "chemin « .. »");
  rejects(mk({ format: 1, type: "extension", nom: "x" }, [{ name: "plugin.lsc", data: "def update(dt)\n    pass\n" }]), /ne compile pas/, "plugin qui ne compile pas", { compile: LiteScript.compile });
  rejects(mk({ format: 1, type: "extension", nom: "x" }, [{ name: "plugin.lsc", data: "x".repeat(LiteworksFile.LIMITS.plugin + 1) }]), /trop gros/, "plugin trop gros");
  rejects(mk({ format: 1, type: "pack", nom: "x", contenu: ["themes/absent"] }), /absent/, "pack incomplet");
}

// ----------------------------------------------------------- 4. liaison
function findNwlinkBin() {
  // Même recherche que build-web.js : le cache npx.
  const caches = [];
  if (process.env.LOCALAPPDATA) caches.push(path.join(process.env.LOCALAPPDATA, "npm-cache", "_npx"));
  caches.push(path.join(require("os").homedir(), ".npm", "_npx"));
  for (const c of caches) {
    if (!fs.existsSync(c)) continue;
    for (const d of fs.readdirSync(c)) {
      const dir = path.join(c, d, "node_modules", "nwlink");
      if (fs.existsSync(path.join(dir, "package.json")) && require(path.join(dir, "package.json")).version === "1.0.0") return dir;
    }
  }
  return null;
}

function testLinker() {
  console.log("4. Édition de liens identique à nwlink nwa-bin");
  const nwa = path.join(ROOT, "output", "device", "liteworks.nwa");
  const data = path.join(ROOT, "output", "themes.bin");
  const eadk = path.join(ROOT, "web", "dist", "eadk.o");
  const nwlink = findNwlinkBin();
  if (!fs.existsSync(nwa) || !fs.existsSync(data) || !nwlink || !fs.existsSync(eadk)) {
    console.log("  ignoré : il faut output/device/liteworks.nwa, output/themes.bin, nwlink 1.0.0 et web/dist/eadk.o (node scripts/build-web.js)");
    return;
  }
  const tmp = fs.mkdtempSync(path.join(require("os").tmpdir(), "lw-link-"));
  const configs = [
    { flashStart: 0x90000000, flashLength: 8 << 20, ramStart: 0x20000000, ramLength: 256 << 10, trampolineStart: 0x90010030 },
    { flashStart: 0x90180000, flashLength: 0x680000, ramStart: 0x24000000, ramLength: 0x30000, trampolineStart: 0x90020044 },
  ];
  for (const c of configs) {
    const out = path.join(tmp, "ref.bin");
    execFileSync(process.execPath, [path.join(nwlink, "bin", "nwlink"), "nwa-bin", "--external-data", data,
      "-fs", "0x" + c.flashStart.toString(16), "-fl", String(c.flashLength), "-rs", "0x" + c.ramStart.toString(16),
      "-rl", String(c.ramLength), "-ts", "0x" + c.trampolineStart.toString(16), nwa, out], { stdio: "pipe" });
    const ref = fs.readFileSync(out);
    const ours = NwaLink.link({ ...c, nwa: fs.readFileSync(nwa), eadk: fs.readFileSync(eadk), externalData: fs.readFileSync(data) }).image;
    let diff = -1;
    for (let i = 0; i < Math.max(ref.length, ours.length); i++) if (ref[i] !== ours[i]) { diff = i; break; }
    ok(diff < 0 && ref.length === ours.length,
      `flash 0x${c.flashStart.toString(16)} : ${diff < 0 ? "tailles" : "différence à l'octet 0x" + diff.toString(16)} (${ours.length} / ${ref.length})`);
    console.log(`  flash 0x${c.flashStart.toString(16)} : ${ours.length} octets ${diff < 0 && ref.length === ours.length ? "identiques" : "DIFFÉRENTS"}`);
  }
  // Sans données externes : erreur explicite.
  let message = "";
  try {
    NwaLink.link({ ...configs[0], nwa: fs.readFileSync(nwa), eadk: fs.readFileSync(eadk) });
  } catch (e) {
    message = e.message;
  }
  ok(/_eadk_external_data/.test(message), `erreur sans données externes (« ${message} »)`);
  fs.rmSync(tmp, { recursive: true, force: true });
}

testFormat();
testPalette();
testLiteworksFile();
testPackers();
if (!process.argv.includes("--rapide")) testLinker();
console.log(failures ? `${failures} échec(s) sur ${checks} vérifications` : `OK : ${checks} vérifications`);
process.exit(failures ? 1 : 0);
