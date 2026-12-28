// Compare le décodeur BC1 en C (scripts/wallpaper-test.cpp, compilé par
// wallpaper-test.sh) au décodeur JS (web/js/lib/image565.js) : images
// réelles (thèmes du dossier themes/ et de la bibliothèque) et blocs
// aléatoires (tous les cas : 4 couleurs, 3 couleurs + noir, extrémités
// égales), avec et sans voile.
// Usage : node scripts/wallpaper-test.js <binaire wallpaper-test> <dossier temporaire>
const fs = require("fs");
const path = require("path");
const { execFileSync } = require("child_process");
const Image565 = require("../web/js/lib/image565.js");
const Lwpk = require("../web/js/lib/lwpk.js");

const [bin, tmp] = process.argv.slice(2);
const cases = [];

// Blocs aléatoires (générateur déterministe).
let seed = 42;
const rnd = () => ((seed = (Math.imul(seed, 1103515245) + 12345) >>> 0) >>> 8) & 0xff;
const random = new Uint8Array(Image565.BC1_BYTES);
for (let i = 0; i < random.length; i++) random[i] = rnd();
for (let b = 0; b < random.length / 8; b += 7) {  // extrémités égales de temps en temps
  random[b * 8 + 2] = random[b * 8];
  random[b * 8 + 3] = random[b * 8 + 1];
}
cases.push(["aléatoire", random]);

// Images réelles : output/themes.bin (themes/), sinon une image synthétique encodée.
const bin565 = path.join(__dirname, "..", "output", "themes.bin");
if (fs.existsSync(bin565)) {
  const them = Lwpk.readPackage(new Uint8Array(fs.readFileSync(bin565))).sections.THEM;
  if (them) {
    for (const img of Lwpk.readThemes(them).images) {
      if (img.format === Image565.FORMAT_BC1) cases.push([`themes.bin : ${img.name}`, img.data]);
    }
  }
}
const rgb = new Uint8Array(320 * 240 * 3);
for (let y = 0; y < 240; y++) {
  for (let x = 0; x < 320; x++) {
    const i = (y * 320 + x) * 3;
    rgb[i] = (x * 255) / 319;
    rgb[i + 1] = (y * 255) / 239;
    rgb[i + 2] = ((x >> 3) + (y >> 3)) & 1 ? 200 : 30;
  }
}
cases.push(["dégradé + damier", Image565.encodeBc1(Image565.ditherRgb565(rgb))]);

const veils = [[0x1a0508, 0x2a0a10, 0], [0x120a1e, 0x061810, 18], [0xffffff, 0x000000, 40], [0x00ff00, 0xff00ff, 75], [0x123456, 0x654321, 100]];
let failures = 0, checks = 0;
for (const [name, data] of cases) {
  const input = path.join(tmp, "image.bc1");
  fs.writeFileSync(input, data);
  for (const [top, bottom, dim] of veils) {
    checks++;
    const out = path.join(tmp, "image.565");
    let ok = true;
    try {
      execFileSync(bin, [input, "0x" + top.toString(16), "0x" + bottom.toString(16), String(dim), out], { stdio: ["ignore", "pipe", "pipe"] });
    } catch (e) {
      ok = false;
      console.log(`  ÉCHEC ${name}, voile ${dim} : ${String(e.stderr || e.message).trim()}`);
    }
    if (ok) {
      const c = new Uint8Array(fs.readFileSync(out));
      const js = Image565.decodeBc1(data, dim ? { top, bottom, dim } : null);
      let diff = -1;
      for (let i = 0; i < js.length; i++) if (c[i] !== js[i]) { diff = i; break; }
      if (diff >= 0) {
        ok = false;
        console.log(`  ÉCHEC ${name}, voile ${dim} : C et JS diffèrent au pixel ${diff >> 1}`);
      }
    }
    if (!ok) failures++;
  }
}
console.log(failures ? `${failures} échec(s) sur ${checks} décodages` : `OK : ${checks} décodages C = JS (${cases.length} images x ${veils.length} voiles)`);
process.exit(failures ? 1 : 0);
