// Conversion d'image pour LiteWorks : RGB 8 bits -> RGB565 petit-boutiste
// tramé (Floyd-Steinberg), et image « voilée » précalculée.
//
// Les deux algorithmes doivent rester identiques au bit près :
//  - tramage : celui de l'ancien scripts/pack-themes.js (calculs en
//    Float32Array, même ordre des opérations) ;
//  - voile : backdropRow() / gradientPattern() du code C (src/ui/backdrop.cpp),
//    arithmétique entière identique. La calculatrice copie simplement ces
//    pixels tant que le thème n'est pas modifié.
// Vérifié par scripts/web-test.js.
//
// Module UMD : require() sous Node, window.Image565 dans le navigateur.
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.Image565 = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  const W = 320, H = 240;

  // rgb : W*H*3 octets (R, G, B), ligne par ligne. Renvoie W*H*2 octets.
  function ditherRgb565(rgb, width = W, height = H) {
    if (rgb.length < width * height * 3) throw new Error("image trop petite");
    const px = Float32Array.from(rgb.subarray ? rgb.subarray(0, width * height * 3) : rgb.slice(0, width * height * 3));
    const out = new Uint8Array(width * height * 2);
    const levels = [31, 63, 31];
    const q = [0, 0, 0];
    for (let y = 0; y < height; y++) {
      for (let x = 0; x < width; x++) {
        const i = (y * width + x) * 3;
        for (let k = 0; k < 3; k++) {
          const v = Math.min(255, Math.max(0, px[i + k]));
          q[k] = Math.round((v * levels[k]) / 255);
          const err = v - (q[k] * 255) / levels[k];
          // Même ordre que l'original : (1,0) 7/16, (-1,1) 3/16, (0,1) 5/16, (1,1) 1/16.
          if (x + 1 < width) px[i + 3 + k] += err * (7 / 16);
          if (y + 1 < height) {
            const j = i + width * 3;
            if (x >= 1) px[j - 3 + k] += err * (3 / 16);
            px[j + k] += err * (5 / 16);
            if (x + 1 < width) px[j + 3 + k] += err * (1 / 16);
          }
        }
        const v = (q[0] << 11) | (q[1] << 5) | q[2];
        const o = (y * width + x) * 2;
        out[o] = v & 0xff;
        out[o + 1] = v >> 8;
      }
    }
    return out;
  }

  // RGBA (ImageData.data) -> RGB.
  function rgbaToRgb(rgba) {
    const n = rgba.length >> 2;
    const out = new Uint8Array(n * 3);
    for (let i = 0; i < n; i++) {
      out[i * 3] = rgba[i * 4];
      out[i * 3 + 1] = rgba[i * 4 + 1];
      out[i * 3 + 2] = rgba[i * 4 + 2];
    }
    return out;
  }

  // RGB565 petit-boutiste -> RGBA (pour afficher un aperçu dans un canvas).
  function rgb565ToRgba(pixels, out) {
    const n = pixels.length >> 1;
    out = out || new Uint8ClampedArray(n * 4);
    for (let i = 0; i < n; i++) {
      const v = pixels[i * 2] | (pixels[i * 2 + 1] << 8);
      const r = v >> 11, g = (v >> 5) & 63, b = v & 31;
      out[i * 4] = (r << 3) | (r >> 2);
      out[i * 4 + 1] = (g << 2) | (g >> 4);
      out[i * 4 + 2] = (b << 3) | (b >> 2);
      out[i * 4 + 3] = 255;
    }
    return out;
  }

  // Dégradé tramé (Bayer 4x4) d'une ligne, comme gradientPattern() en C.
  const BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
  function gradientPattern(top, bottom, num, den, y) {
    if (den < 1) den = 1;
    const ch = (c, s) => (c >> s) & 0xff;
    const lerp16 = (a, b) => a * 16 + Math.trunc(((b - a) * 16 * num) / den);
    const r = Math.trunc((lerp16(ch(top, 16), ch(bottom, 16)) * 31) / 255);
    const g = Math.trunc((lerp16(ch(top, 8), ch(bottom, 8)) * 63) / 255);
    const b = Math.trunc((lerp16(ch(top, 0), ch(bottom, 0)) * 31) / 255);
    return [0, 1, 2, 3].map((k) => {
      const d = BAYER[y & 3][k];
      const R = Math.min((r + d) >> 4, 31), G = Math.min((g + d) >> 4, 63), B = Math.min((b + d) >> 4, 31);
      return (R << 11) | (G << 5) | B;
    });
  }

  // Image voilée : pixels (RGB565 LE) recouverts à `dim` % du dégradé top -> bottom.
  function bakeVeil(pixels, top, bottom, dim, width = W, height = H) {
    const a = Math.trunc((Math.min(100, Math.max(0, dim)) * 32) / 100);
    const mask = 0x07e0f81f;
    const out = new Uint8Array(pixels.length);
    for (let y = 0; y < height; y++) {
      const veil = gradientPattern(top, bottom, y, height - 1, y).map((v) => ((v | (v << 16)) & mask) >>> 0);
      for (let x = 0; x < width; x++) {
        const o = (y * width + x) * 2;
        const src = pixels[o] | (pixels[o + 1] << 8);
        const bg = ((src | (src << 16)) & mask) >>> 0;
        const diff = (veil[x & 3] - bg) >>> 0;
        const r = ((((Math.imul(diff, a) >>> 0) >>> 5) + bg) >>> 0) & mask;
        const v = (r | (r >>> 16)) & 0xffff;
        out[o] = v & 0xff;
        out[o + 1] = v >> 8;
      }
    }
    return out;
  }

  // Géométrie d'un recadrage « cover » : source sw x sh vers dw x dh, avec
  // zoom (>= 1) et position (-1..1 sur chaque axe, 0 = centré).
  function coverRect(sw, sh, dw = W, dh = H, zoom = 1, panX = 0, panY = 0) {
    const scale = Math.max(dw / sw, dh / sh) * Math.max(1, zoom);
    const cw = dw / scale, ch = dh / scale; // zone de la source visible
    const sx = (sw - cw) / 2 * (1 + Math.max(-1, Math.min(1, panX)));
    const sy = (sh - ch) / 2 * (1 + Math.max(-1, Math.min(1, panY)));
    return { sx, sy, sw: cw, sh: ch };
  }

  // --- Compression par blocs « BC1 » (4 bits par pixel) --------------------
  //
  // Chaque bloc de 4x4 pixels occupe 8 octets : u16 c0, u16 c1 (RGB565), puis
  // 4 octets d'indices (un par ligne du bloc, 2 bits par pixel, pixel de
  // gauche dans les bits de poids faible). Blocs ligne par ligne.
  // Palette du bloc (calculée en RGB565, mélange arrondi de blend565) :
  //   c0 > c1 : c0, c1, c0 + (c1 - c0) * 11/32, c0 + (c1 - c0) * 21/32
  //   sinon   : c0, c1, c0 + (c1 - c0) * 16/32, noir
  // Le voile du thème est appliqué aux deux extrémités (et au noir) avant le
  // calcul des couleurs intermédiaires, avec la couleur du dégradé au milieu
  // de la ligne de blocs (arrondie, sans trame) : pas d'image voilée à
  // stocker. Décodeur C : src/core/wallpaper.cpp (identique au bit près,
  // vérifié par scripts/wallpaper-test.sh).

  const BC1_BYTES = (W / 4) * (H / 4) * 8;
  const MASK = 0x07e0f81f;

  // dst + (src - dst) * a / 32 par canal, arrondi au plus proche (blend() de
  // src/core/color.h tronque ; ici on ajoute la moitié dans chaque canal).
  const ROUND = 0x02008010;
  function blend565(dst, src, a) {
    const fg = ((src | (src << 16)) & MASK) >>> 0, bg = ((dst | (dst << 16)) & MASK) >>> 0;
    const r = ((((Math.imul((fg - bg) >>> 0, a) + ROUND) >>> 0) >>> 5) + bg >>> 0) & MASK;
    return (r | (r >>> 16)) & 0xffff;
  }

  function bc1Palette(c0, c1, out) {
    out[0] = c0;
    out[1] = c1;
    if (c0 > c1) {
      out[2] = blend565(c0, c1, 11);
      out[3] = blend565(c0, c1, 21);
    } else {
      out[2] = blend565(c0, c1, 16);
      out[3] = 0;
    }
    return out;
  }

  // Couleur du voile de la ligne de blocs by : dégradé au milieu de la ligne
  // de blocs, arrondi (seuil 8 de la trame de Bayer, sans trame).
  function bc1Veil(top, bottom, by, height = H) {
    return gradientPattern(top, bottom, by * 4 + 2, height - 1, 0)[1];
  }

  // Décode une image BC1 en RGB565 petit-boutiste (W*H*2 octets), voile
  // compris si veil = { top, bottom, dim } avec dim > 0.
  function decodeBc1(data, veil = null, width = W, height = H) {
    const out = new Uint8Array(width * height * 2);
    const a = veil ? Math.trunc((Math.min(100, Math.max(0, veil.dim)) * 32) / 100) : 0;
    const pal = [0, 0, 0, 0];
    const bw = width / 4;
    for (let by = 0; by < height / 4; by++) {
      const v = a ? bc1Veil(veil.top, veil.bottom, by, height) : null;
      for (let bx = 0; bx < bw; bx++) {
        const o = (by * bw + bx) * 8;
        let c0 = data[o] | (data[o + 1] << 8), c1 = data[o + 2] | (data[o + 3] << 8);
        const four = c0 > c1;
        if (a) {
          const V = v;
          c0 = blend565(c0, V, a);
          c1 = blend565(c1, V, a);
          pal[0] = c0;
          pal[1] = c1;
          pal[2] = blend565(c0, c1, four ? 11 : 16);
          pal[3] = four ? blend565(c0, c1, 21) : blend565(0, V, a);
        } else {
          bc1Palette(c0, c1, pal);
        }
        for (let j = 0; j < 4; j++) {
          const bits = data[o + 4 + j];
          const p = ((by * 4 + j) * width + bx * 4) * 2;
          for (let i = 0; i < 4; i++) {
            const c = pal[(bits >> (2 * i)) & 3];
            out[p + i * 2] = c & 0xff;
            out[p + i * 2 + 1] = c >> 8;
          }
        }
      }
    }
    return out;
  }

  // Encodeur. Cible : une image RGB565 (déjà tramée par ditherRgb565) :
  //  1. extrémités de chaque bloc : axe principal, puis moindres carrés et
  //     recherche locale (±1 niveau par canal) sur les couleurs réelles de la
  //     palette décodée, dans les deux modes (4 couleurs / 3 couleurs + noir) ;
  //  2. indices : tramage Floyd-Steinberg sur toute l'image, chaque pixel ne
  //     pouvant prendre que les 4 couleurs de son bloc (pas de bandes dans les
  //     dégradés, l'image tramée donnant des extrémités qui les encadrent).
  // Déterministe (mêmes octets sous Node et dans le navigateur).
  const LV = [255 / 31, 255 / 63, 255 / 31];
  function expand565(c, out, o) {
    out[o] = ((c >> 11) & 31) * LV[0];
    out[o + 1] = ((c >> 5) & 63) * LV[1];
    out[o + 2] = (c & 31) * LV[2];
  }

  function makeBlockEncoder() {
    const T = new Float64Array(48);
    const P = new Float64Array(12);
    const pal = [0, 0, 0, 0];
    const idx = new Uint8Array(16), bestIdx = new Uint8Array(16);
    let best = 0, bestC0 = 0, bestC1 = 0;

    function evalPair(c0, c1) {
      bc1Palette(c0, c1, pal);
      for (let k = 0; k < 4; k++) expand565(pal[k], P, k * 3);
      let e = 0;
      for (let i = 0; i < 16 && e < best; i++) {
        const r = T[i * 3], g = T[i * 3 + 1], b = T[i * 3 + 2];
        let m = Infinity, mk = 0;
        for (let k = 0; k < 4; k++) {
          const dr = r - P[k * 3], dg = g - P[k * 3 + 1], db = b - P[k * 3 + 2];
          const d = dr * dr + dg * dg + db * db;
          if (d < m) {
            m = d;
            mk = k;
          }
        }
        idx[i] = mk;
        e += m;
      }
      if (e < best) {
        best = e;
        bestC0 = c0;
        bestC1 = c1;
        bestIdx.set(idx);
      }
    }
    function tryPair(a, b) {
      evalPair(a, b);
      if (a !== b) evalPair(b, a);
    }
    const levels = (f, k) => Math.min(k === 1 ? 63 : 31, Math.max(0, f / LV[k]));
    function candidates(f) {
      const L = [levels(f[0], 0), levels(f[1], 1), levels(f[2], 2)];
      const out = [];
      for (let m = 0; m < 8; m++) {
        const r = m & 1 ? Math.ceil(L[0]) : Math.floor(L[0]);
        const g = m & 2 ? Math.ceil(L[1]) : Math.floor(L[1]);
        const b = m & 4 ? Math.ceil(L[2]) : Math.floor(L[2]);
        const c = (r << 11) | (g << 5) | b;
        if (out.indexOf(c) < 0) out.push(c);
      }
      return out;
    }
    function searchFrom(A, B) {
      const ca = candidates(A), cb = candidates(B);
      for (const a of ca) for (const b of cb) tryPair(a, b);
    }
    // Moindres carrés : T_i ≈ (1 - w) A + w B, w selon l'indice (-1 : ignoré).
    function fit(weights) {
      let aa = 0, ab = 0, bb = 0, n = 0;
      const ra = [0, 0, 0], rb = [0, 0, 0];
      for (let i = 0; i < 16; i++) {
        const w = weights[bestIdx[i]];
        if (w < 0) continue;
        const u = 1 - w;
        n++;
        aa += u * u;
        ab += u * w;
        bb += w * w;
        for (let k = 0; k < 3; k++) {
          ra[k] += u * T[i * 3 + k];
          rb[k] += w * T[i * 3 + k];
        }
      }
      const det = aa * bb - ab * ab;
      if (!n || Math.abs(det) < 1e-9) return null;
      const A = [0, 0, 0], B = [0, 0, 0];
      for (let k = 0; k < 3; k++) {
        A[k] = (bb * ra[k] - ab * rb[k]) / det;
        B[k] = (aa * rb[k] - ab * ra[k]) / det;
      }
      return [A, B];
    }
    const W4 = [0, 1, 11 / 32, 21 / 32], W3 = [0, 1, 0.5, -1];

    // T doit être rempli (16 pixels RGB 0-255). Renvoie [c0, c1].
    function encode() {
      best = Infinity;
      const m = [0, 0, 0];
      for (let i = 0; i < 16; i++) for (let k = 0; k < 3; k++) m[k] += T[i * 3 + k] / 16;
      let c00 = 0, c01 = 0, c02 = 0, c11 = 0, c12 = 0, c22 = 0;
      for (let i = 0; i < 16; i++) {
        const r = T[i * 3] - m[0], g = T[i * 3 + 1] - m[1], b = T[i * 3 + 2] - m[2];
        c00 += r * r; c01 += r * g; c02 += r * b; c11 += g * g; c12 += g * b; c22 += b * b;
      }
      let v0 = 0.577, v1 = 0.577, v2 = 0.577;
      for (let it = 0; it < 8; it++) {
        const x0 = c00 * v0 + c01 * v1 + c02 * v2, x1 = c01 * v0 + c11 * v1 + c12 * v2, x2 = c02 * v0 + c12 * v1 + c22 * v2;
        const n = Math.sqrt(x0 * x0 + x1 * x1 + x2 * x2);
        if (n < 1e-9) break;
        v0 = x0 / n; v1 = x1 / n; v2 = x2 / n;
      }
      let lo = Infinity, hi = -Infinity;
      for (let i = 0; i < 16; i++) {
        const p = (T[i * 3] - m[0]) * v0 + (T[i * 3 + 1] - m[1]) * v1 + (T[i * 3 + 2] - m[2]) * v2;
        if (p < lo) lo = p;
        if (p > hi) hi = p;
      }
      searchFrom([m[0] + v0 * lo, m[1] + v1 * lo, m[2] + v2 * lo], [m[0] + v0 * hi, m[1] + v1 * hi, m[2] + v2 * hi]);
      for (let it = 0; it < 3 && best > 0; it++) {
        const before = best;
        let f = fit(bestC0 > bestC1 ? W4 : W3);
        if (f) searchFrom(f[0], f[1]);
        f = fit(W3);
        if (f) searchFrom(f[0], f[1]);
        if (best >= before) break;
      }
      // Recherche locale : ±1 niveau sur chaque canal de chaque extrémité.
      for (let improved = true; improved && best > 0;) {
        improved = false;
        for (let which = 0; which < 2; which++) {
          for (const [shift, top] of [[11, 31], [5, 63], [0, 31]]) {
            for (const d of [-1, 1]) {
              const c = which ? bestC1 : bestC0;
              const l = ((c >> shift) & top) + d;
              if (l < 0 || l > top) continue;
              const n = (c & ~(top << shift)) | (l << shift);
              const before = best;
              if (which) tryPair(bestC0, n);
              else tryPair(n, bestC1);
              if (best < before) improved = true;
            }
          }
        }
      }
      return [bestC0, bestC1];
    }
    return { T, encode };
  }

  // pixels : RGB565 petit-boutiste (W*H*2), en général sortie de ditherRgb565.
  function encodeBc1(pixels, width = W, height = H) {
    if (width % 4 || height % 4) throw new Error("dimensions non multiples de 4");
    const n = width * height;
    if (pixels.length < n * 2) throw new Error("image trop petite");
    const target = new Float32Array(n * 3);
    for (let i = 0; i < n; i++) expand565(pixels[i * 2] | (pixels[i * 2 + 1] << 8), target, i * 3);
    const bw = width / 4, bh = height / 4;
    const out = new Uint8Array(bw * bh * 8);
    const enc = makeBlockEncoder();
    const pals = new Float32Array(bw * bh * 12);
    const tmp = [0, 0, 0, 0];
    for (let by = 0; by < bh; by++) {
      for (let bx = 0; bx < bw; bx++) {
        for (let j = 0; j < 4; j++) {
          for (let i = 0; i < 4; i++) {
            const s = ((by * 4 + j) * width + bx * 4 + i) * 3, t = (j * 4 + i) * 3;
            enc.T[t] = target[s];
            enc.T[t + 1] = target[s + 1];
            enc.T[t + 2] = target[s + 2];
          }
        }
        const [c0, c1] = enc.encode();
        const b = by * bw + bx, o = b * 8;
        out[o] = c0 & 0xff;
        out[o + 1] = c0 >> 8;
        out[o + 2] = c1 & 0xff;
        out[o + 3] = c1 >> 8;
        bc1Palette(c0, c1, tmp);
        for (let k = 0; k < 4; k++) {
          // Arrondi en float32 : même valeur partout.
          pals[b * 12 + k * 3] = ((tmp[k] >> 11) & 31) * LV[0];
          pals[b * 12 + k * 3 + 1] = ((tmp[k] >> 5) & 63) * LV[1];
          pals[b * 12 + k * 3 + 2] = (tmp[k] & 31) * LV[2];
        }
      }
    }
    // Indices : Floyd-Steinberg contraint à la palette de chaque bloc.
    const px = target;
    for (let y = 0; y < height; y++) {
      for (let x = 0; x < width; x++) {
        const i = (y * width + x) * 3;
        const b = (y >> 2) * bw + (x >> 2);
        const r = Math.min(255, Math.max(0, px[i])), g = Math.min(255, Math.max(0, px[i + 1]));
        const bl = Math.min(255, Math.max(0, px[i + 2]));
        let m = Infinity, mk = 0;
        for (let k = 0; k < 4; k++) {
          const p = b * 12 + k * 3;
          const dr = r - pals[p], dg = g - pals[p + 1], db = bl - pals[p + 2];
          const d = dr * dr + dg * dg + db * db;
          if (d < m) {
            m = d;
            mk = k;
          }
        }
        out[b * 8 + 4 + (y & 3)] |= mk << (2 * (x & 3));
        const p = b * 12 + mk * 3;
        const er = [r - pals[p], g - pals[p + 1], bl - pals[p + 2]];
        for (let k = 0; k < 3; k++) {
          const err = er[k];
          if (x + 1 < width) px[i + 3 + k] += err * (7 / 16);
          if (y + 1 < height) {
            const j = i + width * 3;
            if (x >= 1) px[j - 3 + k] += err * (3 / 16);
            px[j + k] += err * (5 / 16);
            if (x + 1 < width) px[j + 3 + k] += err * (1 / 16);
          }
        }
      }
    }
    return out;
  }

  // Image d'un thème -> RGB565 affichable : { format: 0 (brut) | 1 (BC1), data }.
  const FORMAT_RAW = 0, FORMAT_BC1 = 1;
  function imageTo565(format, data, veil = null) {
    if (format === FORMAT_BC1) return decodeBc1(data, veil);
    return veil && veil.dim > 0 ? bakeVeil(data, veil.top, veil.bottom, veil.dim) : data;
  }

  return {
    W, H, ditherRgb565, rgbaToRgb, rgb565ToRgba, gradientPattern, bakeVeil, coverRect,
    BC1_BYTES, FORMAT_RAW, FORMAT_BC1, blend565, bc1Palette, encodeBc1, decodeBc1, imageTo565,
  };
});
