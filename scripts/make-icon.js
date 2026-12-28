// Génère assets/icon.png (55x56, icône du menu NumWorks) sans dépendance.
// Usage : node scripts/make-icon.js
const fs = require("fs");
const path = require("path");
const zlib = require("zlib");

const W = 55, H = 56;
const top = [0x1b, 0x14, 0x46], bottom = [0xff, 0x7a, 0xb8];
const px = Buffer.alloc(W * H * 3);

function roundRectCoverage(x, y, rx, ry, rw, rh, r) {
  const cx = rx + rw / 2, cy = ry + rh / 2;
  const qx = Math.abs(x + 0.5 - cx) - (rw / 2 - r);
  const qy = Math.abs(y + 0.5 - cy) - (rh / 2 - r);
  const d = qx > 0 && qy > 0 ? Math.hypot(qx, qy) - r : Math.max(qx, qy) - r;
  return Math.min(1, Math.max(0, 0.5 - d));
}

for (let y = 0; y < H; y++) {
  for (let x = 0; x < W; x++) {
    const t = (x + y) / (W + H - 2);
    let c = top.map((v, i) => v + (bottom[i] - v) * t);
    // « L » blanc arrondi + point d'accent : LiteWorks.
    const l = Math.max(
      roundRectCoverage(x, y, 14, 11, 9, 34, 4.5),
      roundRectCoverage(x, y, 14, 36, 24, 9, 4.5)
    );
    c = c.map((v) => v + (255 - v) * l);
    const dot = roundRectCoverage(x, y, 33, 14, 10, 10, 5);
    c = c.map((v, i) => v + ([0xff, 0xd1, 0xe6][i] - v) * dot);
    c.forEach((v, i) => (px[(y * W + x) * 3 + i] = Math.round(v)));
  }
}

const raw = Buffer.alloc((W * 3 + 1) * H);
for (let y = 0; y < H; y++) px.copy(raw, y * (W * 3 + 1) + 1, y * W * 3, (y + 1) * W * 3);

const crcTable = Array.from({ length: 256 }, (_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});
function crc32(buf) {
  let c = 0xffffffff;
  for (const b of buf) c = crcTable[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}
function chunk(type, data) {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length);
  const body = Buffer.concat([Buffer.from(type), data]);
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(body));
  return Buffer.concat([len, body, crc]);
}

const ihdr = Buffer.alloc(13);
ihdr.writeUInt32BE(W, 0);
ihdr.writeUInt32BE(H, 4);
ihdr[8] = 8; // profondeur
ihdr[9] = 2; // RGB
const png = Buffer.concat([
  Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
  chunk("IHDR", ihdr),
  chunk("IDAT", zlib.deflateSync(raw)),
  chunk("IEND", Buffer.alloc(0)),
]);

const out = path.join(__dirname, "..", "assets", "icon.png");
fs.mkdirSync(path.dirname(out), { recursive: true });
fs.writeFileSync(out, png);
console.log("Écrit :", out);
