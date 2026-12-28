// Couleurs automatiques d'un thème LiteWorks à partir de son image.
//
// fromPixels(rgb, width, height) : rgb = octets R, G, B (3 par pixel, ligne
// par ligne ; en pratique l'image recadrée 320x240). Renvoie les clés de
// theme.ini, valeurs en texte prêtes à écrire :
//   fond_haut, fond_bas, accent, surface, texte, texte_secondaire,
//   verre_teinte, voile, flou, verre_opacite, police, ombre, halos
//
// Principe : texte clair sur verre sombre. Le dégradé (posé en voile sur
// l'image) et la teinte du verre reprennent la teinte dominante, très
// assombrie ; l'accent est la couleur vive la plus présente, éclaircie pour
// rester lisible ; voile et opacité du verre augmentent tant que le contraste
// du texte sur le verre (estimé) reste insuffisant.
//
// Fonction pure, sans dépendance. Module UMD : require() sous Node,
// window.Palette dans le navigateur.
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.Palette = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  const clamp = (v, a, b) => Math.min(b, Math.max(a, v));

  function rgbToHsv(r, g, b) {
    r /= 255; g /= 255; b /= 255;
    const max = Math.max(r, g, b), min = Math.min(r, g, b), d = max - min;
    let h = 0;
    if (d > 0) {
      if (max === r) h = ((g - b) / d) % 6;
      else if (max === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h *= 60;
      if (h < 0) h += 360;
    }
    return [h, max === 0 ? 0 : d / max, max];
  }

  function hsvToRgb(h, s, v) {
    h = ((h % 360) + 360) % 360;
    const c = v * s, x = c * (1 - Math.abs(((h / 60) % 2) - 1)), m = v - c;
    let r = 0, g = 0, b = 0;
    if (h < 60) [r, g, b] = [c, x, 0];
    else if (h < 120) [r, g, b] = [x, c, 0];
    else if (h < 180) [r, g, b] = [0, c, x];
    else if (h < 240) [r, g, b] = [0, x, c];
    else if (h < 300) [r, g, b] = [x, 0, c];
    else [r, g, b] = [c, 0, x];
    return [Math.round((r + m) * 255), Math.round((g + m) * 255), Math.round((b + m) * 255)];
  }

  const hex = ([r, g, b]) =>
    "#" + [r, g, b].map((v) => clamp(Math.round(v), 0, 255).toString(16).padStart(2, "0")).join("").toUpperCase();

  // Luminance relative et contraste WCAG.
  function luminance([r, g, b]) {
    const f = (c) => {
      c /= 255;
      return c <= 0.03928 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * f(r) + 0.7152 * f(g) + 0.0722 * f(b);
  }
  function contrast(a, b) {
    const la = luminance(a), lb = luminance(b);
    return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05);
  }
  const mix = (a, b, t) => [0, 1, 2].map((k) => a[k] + (b[k] - a[k]) * t);

  // Teinte moyenne (moyenne circulaire pondérée).
  function meanHue(list) {
    let x = 0, y = 0;
    for (const [h, w] of list) {
      x += Math.cos((h * Math.PI) / 180) * w;
      y += Math.sin((h * Math.PI) / 180) * w;
    }
    if (Math.abs(x) + Math.abs(y) < 1e-9) return null;
    const h = (Math.atan2(y, x) * 180) / Math.PI;
    return h < 0 ? h + 360 : h;
  }

  function fromPixels(rgb, width, height) {
    const total = width * height;
    if (!total || rgb.length < total * 3) throw new Error("palette : image vide ou trop petite");
    const step = Math.max(1, Math.floor(Math.sqrt(total / 6000)));

    // Statistiques globales et par tiers (haut / bas).
    let sum = [0, 0, 0], n = 0, lumSum = 0, lumSq = 0;
    const top = [0, 0, 0, 0], bottom = [0, 0, 0, 0];
    const hues = [];
    const bins = new Map(); // couleur vive quantifiée -> { poids, somme r g b }
    for (let y = 0; y < height; y += step) {
      for (let x = 0; x < width; x += step) {
        const i = (y * width + x) * 3;
        const r = rgb[i], g = rgb[i + 1], b = rgb[i + 2];
        sum[0] += r; sum[1] += g; sum[2] += b; n++;
        const lum = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255;
        lumSum += lum;
        lumSq += lum * lum;
        const band = y < height / 3 ? top : y >= (2 * height) / 3 ? bottom : null;
        if (band) {
          band[0] += r; band[1] += g; band[2] += b; band[3]++;
        }
        const [h, s, v] = rgbToHsv(r, g, b);
        if (s > 0.12 && v > 0.12) hues.push([h, s * v]);
        // Couleurs vives : candidates pour l'accent.
        if (s > 0.3 && v > 0.3) {
          const key = (Math.round(h / 15) % 24) * 16 + Math.min(3, Math.floor(s * 4)) * 4 + Math.min(3, Math.floor(v * 4));
          let bin = bins.get(key);
          if (!bin) bins.set(key, (bin = { w: 0, r: 0, g: 0, b: 0, n: 0 }));
          const w = s * s * v;
          bin.w += w;
          bin.r += r; bin.g += g; bin.b += b; bin.n++;
        }
      }
    }
    const mean = sum.map((c) => c / n);
    const meanLum = lumSum / n;
    const busy = Math.sqrt(Math.max(0, lumSq / n - meanLum * meanLum)); // écart type de luminosité
    const hueAll = meanHue(hues);
    const [mh, ms] = rgbToHsv(...mean);
    const baseHue = hueAll ?? mh;
    const baseSat = clamp(ms * 1.4, 0.18, 0.7);
    const bandColor = (band) => (band[3] ? band.slice(0, 3).map((c) => c / band[3]) : mean);

    // Dégradé : teinte de chaque tiers, très sombre.
    const darkFrom = (c, v) => {
      const [h, s] = rgbToHsv(...c);
      return hsvToRgb(s > 0.08 ? h : baseHue, clamp(s * 1.3, 0.25, 0.75), v);
    };
    const fondHaut = darkFrom(bandColor(top), 0.11);
    const fondBas = darkFrom(bandColor(bottom), 0.17);

    // Accent : couleur vive la plus présente, sinon complémentaire de la teinte dominante.
    let accent;
    let best = null;
    for (const bin of bins.values()) if (!best || bin.w > best.w) best = bin;
    if (best && best.n >= 3) {
      const [h, s] = rgbToHsv(best.r / best.n, best.g / best.n, best.b / best.n);
      accent = hsvToRgb(h, clamp(s, 0.5, 0.75), 0.95);
    } else {
      accent = hsvToRgb(baseHue + 180, 0.5, 0.95);
    }

    const surface = hsvToRgb(baseHue, baseSat * 0.8, 0.24);
    const verre = hsvToRgb(baseHue, baseSat, 0.15);
    const texte = [255, 255, 255];
    const texte2 = hsvToRgb(baseHue, 0.16, 0.95);

    // Voile et opacité du verre : on part de l'image, puis on renforce tant
    // que le texte secondaire n'a pas un contraste suffisant sur le verre.
    let voile = Math.round(clamp(14 + meanLum * 45 + busy * 30, 10, 60));
    let opacite = Math.round(clamp(40 + busy * 60, 40, 70));
    const gradientMid = mix(fondHaut, fondBas, 0.5);
    const glassBackground = () => {
      const veiled = mix(mean, gradientMid, voile / 100);
      // Zones claires de l'image : moyenne + un écart type.
      const bright = mix(veiled, [255, 255, 255], clamp(busy * 0.8, 0, 0.5) * (1 - voile / 100));
      return mix(bright, verre, opacite / 100);
    };
    for (let k = 0; k < 40 && contrast(texte2, glassBackground()) < 4.5; k++) {
      if (voile < 70) voile += 3;
      if (opacite < 85) opacite += 2;
      if (voile >= 70 && opacite >= 85) break;
    }
    // Accent assez lisible sur le verre.
    for (let k = 0; k < 10 && contrast(accent, glassBackground()) < 3; k++) {
      const [h, s, v] = rgbToHsv(...accent);
      accent = hsvToRgb(h, s * 0.85, Math.min(1, v + 0.05));
    }
    const ombre = busy > 0.18 || contrast(texte, glassBackground()) < 7;

    return {
      fond_haut: hex(fondHaut),
      fond_bas: hex(fondBas),
      accent: hex(accent),
      surface: hex(surface),
      texte: hex(texte),
      texte_secondaire: hex(texte2),
      verre_teinte: hex(verre),
      voile: String(voile),
      flou: "4",
      verre_opacite: String(opacite),
      police: "lisse",
      ombre: ombre ? "oui" : "non",
      halos: "non",
    };
  }

  return { fromPixels, contrast, luminance, rgbToHsv, hsvToRgb };
});
