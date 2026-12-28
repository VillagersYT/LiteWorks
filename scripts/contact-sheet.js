// Assemble les captures BMP d'un dossier en une planche PNG (4 colonnes).
// Usage : node scripts/contact-sheet.js output/shots output/shots/planche.png
const fs = require("fs");
const path = require("path");
const zlib = require("zlib");

function readBmp(file) {
  const b = fs.readFileSync(file);
  const offset = b.readUInt32LE(10);
  const width = b.readInt32LE(18);
  const rawHeight = b.readInt32LE(22);
  const height = Math.abs(rawHeight);
  const bpp = b.readUInt16LE(28);
  const compression = b.readUInt32LE(30);
  const stride = Math.ceil((width * bpp) / 32) * 4;
  // Masques de couleur (BI_BITFIELDS) pour le 16 bits.
  const masks = compression === 3 ? [b.readUInt32LE(54), b.readUInt32LE(58), b.readUInt32LE(62)] : [0xf800, 0x07e0, 0x001f];
  const px = Buffer.alloc(width * height * 3);
  for (let y = 0; y < height; y++) {
    const row = offset + (rawHeight > 0 ? height - 1 - y : y) * stride;
    for (let x = 0; x < width; x++) {
      const o = (y * width + x) * 3;
      if (bpp === 24 || bpp === 32) {
        const p = row + x * (bpp / 8);
        px[o] = b[p + 2];
        px[o + 1] = b[p + 1];
        px[o + 2] = b[p];
      } else if (bpp === 16) {
        const v = b.readUInt16LE(row + x * 2);
        masks.forEach((m, i) => {
          const shift = Math.log2(m & -m);
          const max = m >>> shift;
          px[o + i] = Math.round((((v & m) >>> shift) * 255) / max);
        });
      } else {
        throw new Error(`${file} : ${bpp} bpp non géré`);
      }
    }
  }
  return { width, height, px };
}

const crcTable = Array.from({ length: 256 }, (_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});
function crc32(buf) {
  let c = 0xffffffff;
  for (const v of buf) c = crcTable[(c ^ v) & 0xff] ^ (c >>> 8);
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
function writePng(file, width, height, px) {
  const raw = Buffer.alloc((width * 3 + 1) * height);
  for (let y = 0; y < height; y++) px.copy(raw, y * (width * 3 + 1) + 1, y * width * 3, (y + 1) * width * 3);
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(width, 0);
  ihdr.writeUInt32BE(height, 4);
  ihdr[8] = 8;
  ihdr[9] = 2;
  fs.writeFileSync(
    file,
    Buffer.concat([
      Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
      chunk("IHDR", ihdr),
      chunk("IDAT", zlib.deflateSync(raw)),
      chunk("IEND", Buffer.alloc(0)),
    ])
  );
}

const [dir, out] = process.argv.slice(2);
const files = fs.readdirSync(dir).filter((f) => f.endsWith(".bmp")).sort();
const shots = files.map((f) => readBmp(path.join(dir, f)));
const cols = 4, gap = 6, cw = 320, ch = 240;
const rows = Math.ceil(shots.length / cols);
const W = cols * cw + (cols + 1) * gap, H = rows * ch + (rows + 1) * gap;
const sheet = Buffer.alloc(W * H * 3, 0x30);
shots.forEach((s, i) => {
  const ox = gap + (i % cols) * (cw + gap), oy = gap + Math.floor(i / cols) * (ch + gap);
  for (let y = 0; y < s.height; y++) s.px.copy(sheet, ((oy + y) * W + ox) * 3, y * s.width * 3, (y + 1) * s.width * 3);
});
writePng(out, W, H, sheet);
console.log(`${files.length} captures -> ${out}`);
