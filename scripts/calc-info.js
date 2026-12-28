// Lit (sans rien écrire) l'occupation mémoire de la calculatrice branchée :
// zone des apps externes (flash), RAM des apps externes, espace de fichiers
// (scripts Python, sauvegardes LiteWorks) avec la liste des fichiers.
// Usage (Windows, calculatrice branchée et allumée) :
//   node scripts/calc-info.js [données externes] [app.nwa]
// Utilise le module `usb` (WebUSB pour Node) du cache de nwlink et le
// lecteur DFU du site (web/js/numworks-usb.js, lecture seule ici).
const fs = require("fs");
const path = require("path");
const os = require("os");
const { execFileSync } = require("child_process");

function findUsb() {
  const cache = path.join(process.env.LOCALAPPDATA || path.join(os.homedir(), ".npm"), "npm-cache", "_npx");
  for (const d of fs.existsSync(cache) ? fs.readdirSync(cache) : []) {
    const p = path.join(cache, d, "node_modules", "usb");
    if (fs.existsSync(path.join(p, "package.json"))) return require(p);
  }
  throw new Error("Module usb introuvable : lancer une fois « npx --yes -- nwlink@1.0.0 --help ».");
}

const ko = (n) => `${(n / 1024).toFixed(1).replace(".", ",")} Ko`;
const mo = (n) => `${(n / 1048576).toFixed(2).replace(".", ",")} Mo`;
const hex = (n) => "0x" + n.toString(16).toUpperCase();

(async () => {
  const usb = findUsb();
  // Node 22 a déjà un objet navigator (sans usb) : on le remplace.
  Object.defineProperty(globalThis, "navigator", { value: { usb: usb.webusb }, configurable: true, writable: true });
  const { Calculator } = require(path.join(__dirname, "..", "web", "js", "numworks-usb.js")).NumworksUsb;
  const calc = await Calculator.request(() => {});
  const infos = await calc.readInfos();
  console.log(`Calculatrice : ${calc.model()}, Epsilon ${infos.version || "?"}`);

  // Apps externes : zone réservée en flash, et place prise par LiteWorks.
  const flashZone = infos.appsFlashEnd - infos.appsFlashStart;
  const ramZone = infos.appsRamEnd - infos.appsRamStart;
  const data = process.argv[2] || path.join("output", "liteworks-data.bin");
  const nwa = process.argv[3] || path.join("output", "device", "liteworks.nwa");
  let used = null;
  try {
    const tmp = path.join(os.tmpdir(), "lw-image.bin");
    execFileSync(process.platform === "win32" ? "npx.cmd" : "npx",
      ["--yes", "--", "nwlink@1.0.0", "nwa-bin", "--external-data", data, nwa, tmp], { stdio: "ignore", shell: true });
    const size = fs.statSync(tmp).size;
    // Comme nwlink : image complétée à 64 Ko, puis 64 Ko de fin.
    used = Math.ceil(size / 65536) * 65536 + 65536;
    console.log(`\nApps externes (flash) : zone de ${mo(flashZone)} (${hex(infos.appsFlashStart)}-${hex(infos.appsFlashEnd)})`);
    console.log(`  LiteWorks + données : ${ko(size)} (${ko(used)} réservés avec l'alignement)`);
    console.log(`  Occupé : ${(100 * used / flashZone).toFixed(1).replace(".", ",")} %  — libre : ${mo(flashZone - used)}`);
  } catch (e) {
    console.log(`\nApps externes (flash) : zone de ${mo(flashZone)} (taille de LiteWorks non calculée : ${e.message})`);
  }
  console.log(`RAM des apps externes : ${ko(ramZone)}`);

  // Espace de fichiers (scripts Python, sauvegardes) : enregistrements
  // « u16 taille, nom\0, données », après la signature 0xBADD0BEE.
  // Lecture par morceaux de 1 Ko (une grande lecture d'un coup expire).
  const raw = new Uint8Array(infos.storageSize);
  for (let off = 0; off < infos.storageSize; off += 1024) {
    const n = Math.min(1024, infos.storageSize - off);
    // Espace de fichiers en RAM : alternative DFU 1 (comme le « slot info »).
    raw.set(new Uint8Array(await calc.dfu.upload(infos.storageAddress + off, n, infos.storageAddress < 0x90000000 ? 1 : 0)), off);
  }
  const v = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
  let p = 4, total = 0;
  const files = [];
  while (p + 2 <= raw.length) {
    const size = v.getUint16(p, true);
    if (size === 0 || p + size > raw.length) break;
    let e = p + 2;
    while (e < p + size && raw[e]) e++;
    files.push({ name: Buffer.from(raw.subarray(p + 2, e)).toString("utf8"), size });
    total += size;
    p += size;
  }
  console.log(`\nEspace de fichiers (scripts Python, sauvegardes) : ${ko(infos.storageSize)}`);
  console.log(`  Utilisé : ${ko(total)} (${(100 * total / infos.storageSize).toFixed(1).replace(".", ",")} %) — libre : ${ko(infos.storageSize - total)}`);
  for (const f of files) console.log(`  - ${f.name.padEnd(28)} ${ko(f.size)}`);
  await calc.dfu.close();
})().catch((e) => {
  console.error("Erreur :", e.message);
  process.exit(1);
});
