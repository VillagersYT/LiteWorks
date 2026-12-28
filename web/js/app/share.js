// Partage : fichiers .liteworks (docs/fichier-liteworks.md) — export d'un
// thème ou d'un plugin, import (bouton ou glisser-déposer n'importe où sur la
// page) vers « Mes créations » / « Mes plugins ». Accepte aussi les anciens
// .ini + image et .lsc.
"use strict";

LW.Share = (function () {
  const { h, $, store } = LW;
  const W = 320, H = 240;

  // ------------------------------------------------------------ images
  // Zone recadrée (cover, zoom, position) d'une image -> canvas 320x240.
  function cropCanvas(img, crop = { zoom: 1, panX: 0, panY: 0 }) {
    const c = document.createElement("canvas");
    c.width = W;
    c.height = H;
    const ctx = c.getContext("2d", { willReadFrequently: true });
    const r = Image565.coverRect(img.naturalWidth, img.naturalHeight, W, H, crop.zoom || 1, crop.panX || 0, crop.panY || 0);
    ctx.imageSmoothingEnabled = true;
    ctx.imageSmoothingQuality = "high";
    if (r.sw > W * 3) {
      const mid = document.createElement("canvas");
      mid.width = W * 2;
      mid.height = H * 2;
      const m = mid.getContext("2d");
      m.imageSmoothingQuality = "high";
      m.drawImage(img, r.sx, r.sy, r.sw, r.sh, 0, 0, mid.width, mid.height);
      ctx.drawImage(mid, 0, 0, W, H);
    } else {
      ctx.drawImage(img, r.sx, r.sy, r.sw, r.sh, 0, 0, W, H);
    }
    return c;
  }
  const canvasPixels = (c) => Image565.ditherRgb565(Image565.rgbaToRgb(c.getContext("2d").getImageData(0, 0, W, H).data));
  function pixelsCanvas(pixels) {
    const c = document.createElement("canvas");
    c.width = W;
    c.height = H;
    const id = c.getContext("2d").createImageData(W, H);
    Image565.rgb565ToRgba(pixels, id.data);
    c.getContext("2d").putImageData(id, 0, 0);
    return c;
  }
  const pngOf = (canvas) => new Promise((resolve) => canvas.toBlob(resolve, "image/png"));

  // ------------------------------------------------------------ export
  // Thème : valeurs du .ini + image (canvas 320x240 ou null).
  async function themeFile(values, canvas) {
    const v = Object.assign({}, values);
    v.nom = (v.nom || "Mon thème").trim();
    delete v.image;
    delete v.par_defaut;
    if (ThemeIni.bool(v.personnel, false)) v.personnel = "oui";
    else delete v.personnel;
    let image = null;
    if (canvas) image = { name: "fond.png", data: new Uint8Array(await (await pngOf(canvas)).arrayBuffer()) };
    if (image) v.image = "fond.png";
    const bytes = LiteworksFile.writeTheme({ ini: ThemeIni.serialize(v, v.nom), values: v, image });
    return { bytes, name: LiteworksFile.fileName(v.nom) };
  }

  // Thème enregistré dans le navigateur (image d'origine recadrée si possible).
  async function exportUserTheme(record) {
    let canvas = null;
    if (record.source) {
      try {
        canvas = cropCanvas(await LW.loadImage(record.source), record.crop);
      } catch (e) {
        canvas = null;
      }
    }
    if (!canvas && record.pixels) canvas = pixelsCanvas(record.pixels);
    const f = await themeFile(record.values, canvas);
    LW.download(f.bytes, f.name, LiteworksFile.MIME);
    LW.toast(`Exporté : ${f.name}`, "ok");
  }

  // Plugin : brouillon { name, pid, description, tint, icon, source, author, version }.
  function pluginFile(d) {
    const meta = { nom: d.name || "Mon plugin", description: d.description, couleur: d.tint, id: d.pid || LW.slug(d.name), auteur: d.author, version: d.version };
    const source = LscHeader.write(d.source || "", meta, d.icon);
    const bytes = LiteworksFile.writePlugin({ source, meta: Object.assign({}, meta), manifest: { version: d.version || "1.0" } });
    return { bytes, name: LiteworksFile.fileName(meta.nom) };
  }
  function exportPlugin(d) {
    const f = pluginFile(d);
    LW.download(f.bytes, f.name, LiteworksFile.MIME);
    LW.toast(`Exporté : ${f.name}`, "ok");
  }

  // ------------------------------------------------------------ import
  function compileCheck() {
    if (!window.LiteScript || typeof window.LiteScript.compile !== "function") return null;
    return (src) => {
      try {
        return window.LiteScript.compile(src);
      } catch (e) {
        return { ok: false, errors: [{ message: `erreur interne du compilateur : ${e.message}` }] };
      }
    };
  }

  async function addTheme(item) {
    const m = item.manifest;
    const values = Object.assign({ verre_teinte: item.values.surface }, item.values);
    values.nom = (values.nom || m.nom || "Thème importé").slice(0, 19);
    delete values.image;
    delete values.par_defaut;
    // Crédits du manifeste repris s'ils manquent dans le .ini.
    for (const [k, v] of Object.entries(m.credits || {})) if (LiteworksFile.CREDIT_KEYS.includes(k) && !values[k]) values[k] = String(v);
    if (m.auteur && !values.auteur) values.auteur = m.auteur;
    if (m.description && !values.description) values.description = m.description;
    const personal = ThemeIni.bool(values.personnel, false) || m.personnel === true;
    if (personal) values.personnel = "oui";
    let pixels = null, source = null;
    if (item.image) {
      source = new Blob([item.image.data], { type: item.image.mime });
      let img;
      try {
        img = await LW.loadImage(source);
      } catch (e) {
        throw new Error(`« ${m.nom} » : image illisible par ce navigateur (${item.image.name}).`);
      }
      pixels = canvasPixels(cropCanvas(img));
    }
    const record = { id: LW.uid("t"), values, pixels, source, sourceName: item.image ? item.image.name : "", crop: { zoom: 1, panX: 0, panY: 0 }, personal };
    await store.saveTheme(record);
    return record;
  }

  async function addPlugin(item) {
    const m = item.manifest;
    const header = LscHeader.read(item.source);
    const meta = header.meta;
    const draft = {
      id: LW.uid("p"),
      name: (meta.nom || m.nom || "Plugin").slice(0, 23),
      pid: LW.slug(meta.id || m.id || meta.nom || m.nom),
      description: (meta.description || m.description || "").slice(0, 39),
      tint: /^#[0-9a-f]{6}$/i.test(meta.couleur || "") ? meta.couleur.toUpperCase() : /^#[0-9a-f]{6}$/i.test(m.couleur || "") ? m.couleur.toUpperCase() : "#4FE3D0",
      icon: header.icon ? new Uint8Array(header.icon) : LW.Plugins.defaultIcon(),
      source: LscHeader.stripHeader(item.source),
      author: meta.auteur || m.auteur || "",
      version: meta.version || m.version || "",
    };
    await store.saveDraft(draft);
    return draft;
  }

  // Un fichier .liteworks -> éléments ajoutés.
  async function importLiteworks(file) {
    const bytes = await LW.readBytes(file);
    const compile = compileCheck();
    let parsed;
    try {
      parsed = await LiteworksFile.readAsync(bytes, { compile });
    } catch (e) {
      throw new Error(`${file.name} : ${e.message}`);
    }
    const added = [];
    for (const item of parsed.items) {
      if (item.type === "theme") {
        const record = await addTheme(item);
        added.push({ kind: "theme", name: record.values.nom, record });
      } else {
        const draft = await addPlugin(item);
        added.push({ kind: "plugin", name: draft.name, draft, unchecked: !compile });
      }
    }
    return added;
  }

  // Point d'entrée : liste de fichiers (input ou glisser-déposer).
  async function importFiles(fileList) {
    const files = [...fileList];
    const lw = files.filter((f) => /\.liteworks$/i.test(f.name));
    const lsc = files.filter((f) => /\.(lsc|py)$/i.test(f.name));
    const legacy = files.filter((f) => !lw.includes(f) && !lsc.includes(f));
    const added = [];
    const errors = [];
    for (const f of lw) {
      try {
        added.push(...(await importLiteworks(f)));
      } catch (e) {
        errors.push(e.message);
      }
    }
    for (const f of lsc) {
      try {
        const source = await f.text();
        if (source.length > LiteworksFile.LIMITS.plugin) throw new Error(`${f.name} : fichier trop gros pour un plugin.`);
        // Un .lsc est un brouillon : importé même s'il ne compile pas (signalé).
        const compile = compileCheck();
        const r = compile && compile(source);
        if (r && !r.ok) LW.toast(`${f.name} : importé, mais ne compile pas encore (${r.errors.length} erreur${r.errors.length > 1 ? "s" : ""}).`, "bad");
        const meta = LscHeader.read(source).meta;
        const draft = await addPlugin({ manifest: { nom: meta.nom || f.name.replace(/\.[^.]+$/, ""), id: LW.slug(f.name.replace(/\.[^.]+$/, "")) }, source });
        added.push({ kind: "plugin", name: draft.name, draft });
      } catch (e) {
        errors.push(e.message);
      }
    }
    if (legacy.length) {
      const hasIni = legacy.some((f) => /\.ini$/i.test(f.name));
      const images = legacy.filter((f) => /^image\//.test(f.type));
      if (hasIni || images.length) {
        location.hash = "#createur";
        await LW.Creator.importFiles(legacy);
      } else {
        errors.push(`${legacy.map((f) => f.name).join(", ")} : format non reconnu (attendu : .liteworks, .lsc, ou .ini + image).`);
      }
    }
    report(added, errors);
    return added;
  }

  function report(added, errors) {
    if (added.length) {
      const themes = added.filter((a) => a.kind === "theme"), plugins = added.filter((a) => a.kind === "plugin");
      const parts = [];
      if (themes.length) parts.push(themes.length === 1 ? `thème « ${themes[0].name} » ajouté à Mes créations` : `${themes.length} thèmes ajoutés à Mes créations`);
      if (plugins.length) parts.push(plugins.length === 1 ? `plugin « ${plugins[0].name} » ajouté à Mes plugins` : `${plugins.length} plugins ajoutés à Mes plugins`);
      LW.toast("Importé : " + parts.join(", "), "ok");
      if (added.some((a) => a.unchecked)) LW.toast("Compilateur indisponible : plugin importé sans vérification.", "bad");
    }
    if (errors.length) {
      LW.modal.open(h("div", null, [
        h("h2#modal-title", { text: errors.length > 1 ? "Import impossible pour certains fichiers" : "Import impossible" }),
        h("ul.errors.import-errors", null, errors.map((e) => h("li", { text: e }))),
        h("p.muted.tiny", { text: "Un fichier .liteworks valide est une archive ZIP contenant liteworks.json (voir docs/fichier-liteworks.md)." }),
        h("div.btn-row", null, [h("button.btn.primary", { text: "OK", onclick: () => LW.modal.close() })]),
      ]));
    }
  }

  // Bouton « Importer » réutilisable.
  function pickFiles() {
    const input = h("input", { type: "file", multiple: true, accept: ".liteworks,.lsc,.ini,image/*" });
    input.addEventListener("change", () => input.files.length && importFiles(input.files));
    input.click();
  }

  // Glisser-déposer de .liteworks n'importe où (le recadreur garde ses images).
  function setupDrop() {
    const overlay = h("div.drop-overlay#drop-overlay", { hidden: true }, [h("div", null, [h("b", { text: "Déposez vos fichiers .liteworks" }), h("span", { text: "thèmes et plugins à importer" })])]);
    document.body.append(overlay);
    let depth = 0;
    const isFiles = (e) => e.dataTransfer && [...e.dataTransfer.types].includes("Files");
    const inCropper = (e) => e.target.closest && e.target.closest("#cropper");
    window.addEventListener("dragenter", (e) => {
      if (!isFiles(e) || inCropper(e)) return;
      depth++;
      overlay.hidden = false;
    });
    window.addEventListener("dragleave", () => {
      depth = Math.max(0, depth - 1);
      if (!depth) overlay.hidden = true;
    });
    window.addEventListener("dragover", (e) => {
      if (isFiles(e)) e.preventDefault();
      if (inCropper(e)) overlay.hidden = true;
    });
    window.addEventListener("drop", (e) => {
      depth = 0;
      overlay.hidden = true;
      if (!isFiles(e) || inCropper(e)) return;
      e.preventDefault();
      importFiles(e.dataTransfer.files);
    });
  }

  function init() {
    setupDrop();
    LW.$$("[data-import]").forEach((b) => b.addEventListener("click", pickFiles));
  }

  return { init, importFiles, pickFiles, themeFile, exportUserTheme, pluginFile, exportPlugin, cropCanvas, pixelsCanvas };
})();
