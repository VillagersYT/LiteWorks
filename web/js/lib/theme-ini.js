// Fichiers theme.ini de LiteWorks : lecture, écriture, normalisation.
// Mêmes règles que l'ancien scripts/pack-themes.js (voir themes/README.md).
//
// Module UMD : require() sous Node, window.ThemeIni dans le navigateur.
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.ThemeIni = factory();
})(typeof self !== "undefined" ? self : this, function () {
  "use strict";

  const FONTS = { pixel: 0, lisse: 1, points: 2 };
  const DEFAULTS = {
    fond_haut: "#1B1446", fond_bas: "#5A2A7A", accent: "#FF7AB8", surface: "#2C2260",
    texte: "#FFFFFF", texte_secondaire: "#C9B8F0", voile: "0", flou: "3", verre_opacite: "55",
    arrondi: "12", police: "lisse", ombre: "non", halos: "oui",
  };
  // Ordre et commentaires de l'export .ini.
  const KEYS = [
    ["nom", "Nom affiché (19 octets max)"],
    ["auteur", null], ["description", null], ["personnel", null],
    ["oeuvre", "Crédits de l'image : œuvre, année, studio, source, lien"], ["annee", null], ["studio", null],
    ["source", null], ["lien", null],
    ["image", null], ["par_defaut", null],
    ["voile", "Voile du dégradé posé sur l'image (0 = image brute)"], ["fond_haut", null], ["fond_bas", null],
    ["accent", "Couleurs de l'interface"], ["surface", null], ["texte", null], ["texte_secondaire", null],
    ["flou", "Verre dépoli : flou (0-8), opacité de la teinte (%), teinte, arrondi (px)"], ["verre_opacite", null],
    ["verre_teinte", null], ["arrondi", null],
    ["police", "Texte : pixel | lisse | points ; ombre portée ; halos décoratifs"], ["ombre", null], ["halos", null],
  ];

  function parse(text, where = "theme.ini") {
    const values = {};
    for (const raw of String(text).split(/\r?\n/)) {
      // Commentaire de fin de ligne : « # » suivi d'un espace (les couleurs #RRGGBB restent).
      const line = raw.replace(/\s+#\s.*$/, "").trim();
      if (!line || line.startsWith("#") || line.startsWith(";")) continue;
      const eq = line.indexOf("=");
      if (eq < 0) throw new Error(`${where} : ligne invalide « ${raw} »`);
      values[line.slice(0, eq).trim().toLowerCase()] = line.slice(eq + 1).trim();
    }
    return values;
  }

  function serialize(values, title) {
    const lines = [`# Thème LiteWorks${title ? ` : ${title}` : ""}`];
    const done = new Set();
    for (const [key, comment] of KEYS) {
      if (values[key] === undefined || values[key] === "") continue;
      if (comment) lines.push("", `# ${comment}`);
      lines.push(`${key} = ${values[key]}`);
      done.add(key);
    }
    for (const key of Object.keys(values)) {
      if (!done.has(key) && values[key] !== undefined && values[key] !== "") lines.push(`${key} = ${values[key]}`);
    }
    return lines.join("\n") + "\n";
  }

  function color(v, fallback, where) {
    if (v === undefined) return fallback;
    const m = /^#?([0-9a-f]{6})$/i.exec(v);
    if (!m) throw new Error(`${where} : couleur invalide « ${v} » (attendu #RRGGBB)`);
    return parseInt(m[1], 16);
  }

  function int(v, fallback, min, max) {
    if (v === undefined) return fallback;
    const n = parseInt(v, 10);
    return Number.isNaN(n) ? fallback : Math.min(max, Math.max(min, n));
  }

  function bool(v, fallback) {
    if (v === undefined) return fallback;
    return ["oui", "true", "1", "on"].includes(String(v).toLowerCase());
  }

  // Valeurs du .ini -> champs binaires d'un thème (sans l'image).
  function normalize(v, fallbackName, where = "theme.ini") {
    const t = {
      name: v.nom || fallbackName,
      colors: [
        color(v.fond_haut, 0x1b1446, where), color(v.fond_bas, 0x5a2a7a, where),
        color(v.accent, 0xff7ab8, where), color(v.surface, 0x2c2260, where),
        color(v.texte, 0xffffff, where), color(v.texte_secondaire, 0xc9b8f0, where),
      ],
      dim: int(v.voile, 0, 0, 100),
      blur: int(v.flou, 3, 0, 8),
      glassOpacity: int(v.verre_opacite, 55, 0, 100),
      radius: int(v.arrondi, 12, 0, 24),
      font: FONTS[(v.police || "lisse").toLowerCase()] ?? 1,
      shadow: bool(v.ombre, false),
      halos: bool(v.halos, true),
      isDefault: bool(v.par_defaut, false),
    };
    t.colors.push(color(v.verre_teinte, t.colors[3], where));
    return t;
  }

  const hex = (c) => "#" + (c & 0xffffff).toString(16).padStart(6, "0").toUpperCase();

  return { FONTS, DEFAULTS, parse, serialize, normalize, color, int, bool, hex };
});
