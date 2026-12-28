// Onglet « Créer un thème » : image recadrée (320x240), couleurs automatiques
// ou réglées à la main, aperçu en direct, enregistrement dans le navigateur,
// export / import .liteworks (et .ini + image en option avancée).
"use strict";

LW.Creator = (function () {
  const { h, $, store } = LW;
  const W = 320, H = 240;

  const FIELDS = [
    { group: "Fond" },
    { key: "voile", label: "Voile sur l'image", type: "range", min: 0, max: 100, unit: " %" },
    { key: "fond_haut", label: "Dégradé haut", type: "color" },
    { key: "fond_bas", label: "Dégradé bas", type: "color" },
    { key: "halos", label: "Halos décoratifs", type: "toggle" },
    { group: "Couleurs" },
    { key: "accent", label: "Accent", type: "color" },
    { key: "surface", label: "Panneaux (surface)", type: "color" },
    { key: "texte", label: "Texte", type: "color" },
    { key: "texte_secondaire", label: "Texte secondaire", type: "color" },
    { group: "Verre dépoli" },
    { key: "flou", label: "Flou", type: "range", min: 0, max: 8 },
    { key: "verre_opacite", label: "Opacité de la teinte", type: "range", min: 0, max: 100, unit: " %" },
    { key: "verre_teinte", label: "Teinte du verre", type: "color" },
    { key: "arrondi", label: "Arrondi des panneaux", type: "range", min: 0, max: 24, unit: " px" },
    { group: "Texte" },
    { key: "police", label: "Police", type: "select", options: [["lisse", "Lisse"], ["pixel", "Pixel"], ["points", "Points"]] },
    { key: "ombre", label: "Ombre sous le texte", type: "toggle" },
    { group: "Partage" },
    { key: "personnel", label: "Image personnelle (œuvre protégée, ne pas partager)", type: "toggle" },
  ];

  const AURORE = {
    fond_haut: "#1B1446", fond_bas: "#5A2A7A", accent: "#FF7AB8", surface: "#2C2260", texte: "#FFFFFF",
    texte_secondaire: "#C9B8F0", verre_teinte: "#2C2260", voile: "0", flou: "3", verre_opacite: "55", arrondi: "12",
    police: "lisse", ombre: "non", halos: "oui", personnel: "non",
  };

  let cur = null;          // thème en cours d'édition
  let img = null;          // image source (HTMLImageElement)
  let view = "accueil";
  let dirty = false;
  const controls = {};

  function blank() {
    return { id: null, values: Object.assign({ nom: "" }, AURORE), pixels: null, source: null, sourceName: "", crop: { zoom: 1, panX: 0, panY: 0 }, fixed: false };
  }

  // ------------------------------------------------------------ champs
  function buildFields() {
    const box = $("#theme-fields");
    box.replaceChildren();
    for (const f of FIELDS) {
      if (f.group) {
        box.append(h("div.group", { text: f.group }));
        continue;
      }
      let input, out = null;
      if (f.type === "range") {
        out = h("output");
        input = h("input", { type: "range", min: f.min, max: f.max, step: 1 });
        input.addEventListener("input", () => {
          out.textContent = input.value + (f.unit || "");
          set(f.key, input.value);
        });
      } else if (f.type === "color") {
        input = h("input", { type: "color" });
        input.addEventListener("input", () => set(f.key, input.value.toUpperCase()));
      } else if (f.type === "select") {
        input = h("select", null, f.options.map(([v, l]) => h("option", { value: v, text: l })));
        input.addEventListener("change", () => set(f.key, input.value));
      } else {
        input = h("input", { type: "checkbox" });
        input.addEventListener("change", () => set(f.key, input.checked ? "oui" : "non"));
      }
      const wrap = f.type === "toggle" ? h("label.switch", null, [input, h("span")]) : input;
      controls[f.key] = { input, out, f };
      box.append(h("label.ctl", null, [h("span", { text: f.label }), wrap, out]));
    }
  }

  function syncFields() {
    const v = cur.values;
    for (const [key, { input, out, f }] of Object.entries(controls)) {
      const val = v[key] ?? AURORE[key] ?? "";
      if (f.type === "toggle") input.checked = ThemeIni.bool(val, false);
      else if (f.type === "color") input.value = /^#[0-9a-f]{6}$/i.test(val) ? val.toLowerCase() : "#000000";
      else input.value = val;
      if (out) out.textContent = input.value + (f.unit || "");
    }
    $("#theme-name").value = v.nom || "";
    $("#crop-zoom").value = cur.crop.zoom;
    $("#drop-hint").hidden = !!(img || cur.pixels);
    $("#crop-zoom").disabled = !img;
    renderMine();
  }

  function set(key, value) {
    cur.values[key] = value;
    // Comme dans theme.ini, la teinte du verre suit la surface tant qu'on ne l'a pas réglée.
    if (key === "surface" && !cur.tintTouched) {
      cur.values.verre_teinte = value;
      const c = controls.verre_teinte;
      if (c) c.input.value = value.toLowerCase();
    }
    if (key === "verre_teinte") cur.tintTouched = true;
    dirty = true;
    schedulePreview();
  }

  // ------------------------------------------------------------ aperçu
  let raf = 0;
  function schedulePreview() {
    if (raf) return;
    raf = requestAnimationFrame(() => {
      raf = 0;
      LW.Preview.render($("#preview-canvas"), { values: cur.values, pixels: cur.pixels }, view, { exact: true });
    });
  }

  // ------------------------------------------------------------ recadrage
  function cropRect() {
    return Image565.coverRect(img.naturalWidth, img.naturalHeight, W, H, cur.crop.zoom, cur.crop.panX, cur.crop.panY);
  }

  function drawCrop() {
    const c = $("#crop-canvas");
    const ctx = c.getContext("2d");
    ctx.clearRect(0, 0, c.width, c.height);
    if (img) {
      const r = cropRect();
      ctx.imageSmoothingQuality = "high";
      ctx.drawImage(img, r.sx, r.sy, r.sw, r.sh, 0, 0, c.width, c.height);
    } else if (cur.pixels) {
      const t = document.createElement("canvas");
      t.width = W;
      t.height = H;
      const id = t.getContext("2d").createImageData(W, H);
      Image565.rgb565ToRgba(cur.pixels, id.data);
      t.getContext("2d").putImageData(id, 0, 0);
      ctx.imageSmoothingEnabled = false;
      ctx.drawImage(t, 0, 0, c.width, c.height);
    }
    if (img) {
      ctx.strokeStyle = "rgba(255,255,255,0.25)";
      ctx.lineWidth = 1;
      for (let k = 1; k < 3; k++) {
        ctx.beginPath();
        ctx.moveTo((c.width * k) / 3, 0);
        ctx.lineTo((c.width * k) / 3, c.height);
        ctx.moveTo(0, (c.height * k) / 3);
        ctx.lineTo(c.width, (c.height * k) / 3);
        ctx.stroke();
      }
    }
  }

  // RGB 320x240 de la zone recadrée.
  function cropRgb() {
    const c = document.createElement("canvas");
    c.width = W;
    c.height = H;
    const ctx = c.getContext("2d", { willReadFrequently: true });
    const r = cropRect();
    ctx.imageSmoothingEnabled = true;
    ctx.imageSmoothingQuality = "high";
    // Réduction en deux temps pour les grandes images (moins de crénelage).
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
    return { rgb: Image565.rgbaToRgb(ctx.getImageData(0, 0, W, H).data), canvas: c };
  }

  const recompute = LW.debounce(() => {
    if (!img) return;
    cur.pixels = Image565.ditherRgb565(cropRgb().rgb);
    schedulePreview();
  }, 90);

  function cropChanged() {
    dirty = true;
    drawCrop();
    recompute();
  }

  function setupCropper() {
    const box = $("#cropper");
    let drag = null;
    const pointers = new Map();
    box.addEventListener("pointerdown", (e) => {
      if (!img) return;
      box.setPointerCapture(e.pointerId);
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });
      drag = { x: e.clientX, y: e.clientY, panX: cur.crop.panX, panY: cur.crop.panY, zoom: cur.crop.zoom, dist: pinchDist() };
      box.classList.add("dragging");
    });
    const pinchDist = () => {
      const p = [...pointers.values()];
      return p.length >= 2 ? Math.hypot(p[0].x - p[1].x, p[0].y - p[1].y) : 0;
    };
    box.addEventListener("pointermove", (e) => {
      if (!drag || !pointers.has(e.pointerId)) return;
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });
      if (pointers.size >= 2) {
        const d = pinchDist();
        if (drag.dist > 0) {
          cur.crop.zoom = Math.min(4, Math.max(1, drag.zoom * (d / drag.dist)));
          $("#crop-zoom").value = cur.crop.zoom;
          cropChanged();
        } else {
          drag.dist = d;
          drag.zoom = cur.crop.zoom;
        }
        return;
      }
      const rect = box.getBoundingClientRect();
      const r = cropRect();
      const sw = img.naturalWidth, sh = img.naturalHeight;
      const dxSrc = ((e.clientX - drag.x) / rect.width) * r.sw;
      const dySrc = ((e.clientY - drag.y) / rect.height) * r.sh;
      const rx = (sw - r.sw) / 2, ry = (sh - r.sh) / 2;
      cur.crop.panX = rx > 0.5 ? Math.max(-1, Math.min(1, drag.panX - dxSrc / rx)) : 0;
      cur.crop.panY = ry > 0.5 ? Math.max(-1, Math.min(1, drag.panY - dySrc / ry)) : 0;
      cropChanged();
    });
    const up = (e) => {
      pointers.delete(e.pointerId);
      if (!pointers.size) {
        drag = null;
        box.classList.remove("dragging");
      } else if (drag) {
        const p = [...pointers.values()][0];
        Object.assign(drag, { x: p.x, y: p.y, panX: cur.crop.panX, panY: cur.crop.panY, dist: 0 });
      }
    };
    box.addEventListener("pointerup", up);
    box.addEventListener("pointercancel", up);
    box.addEventListener("wheel", (e) => {
      if (!img) return;
      e.preventDefault();
      cur.crop.zoom = Math.min(4, Math.max(1, cur.crop.zoom * (e.deltaY < 0 ? 1.08 : 1 / 1.08)));
      $("#crop-zoom").value = cur.crop.zoom;
      cropChanged();
    }, { passive: false });
    box.addEventListener("keydown", (e) => {
      if (!img) return;
      const step = 0.05;
      const k = { ArrowLeft: [-step, 0], ArrowRight: [step, 0], ArrowUp: [0, -step], ArrowDown: [0, step] }[e.key];
      if (!k) return;
      e.preventDefault();
      cur.crop.panX = Math.max(-1, Math.min(1, cur.crop.panX + k[0]));
      cur.crop.panY = Math.max(-1, Math.min(1, cur.crop.panY + k[1]));
      cropChanged();
    });
    $("#crop-zoom").addEventListener("input", (e) => {
      cur.crop.zoom = parseFloat(e.target.value);
      cropChanged();
    });
    $("#crop-reset").addEventListener("click", () => {
      cur.crop = { zoom: 1, panX: 0, panY: 0 };
      $("#crop-zoom").value = 1;
      cropChanged();
    });
    $("#crop-remove").addEventListener("click", () => {
      img = null;
      cur.pixels = null;
      cur.source = null;
      cur.fixed = false;
      cur.values.voile = cur.values.voile || "0";
      dirty = true;
      syncFields();
      drawCrop();
      schedulePreview();
    });
    $("#drop-hint").addEventListener("click", () => $("#image-input").click());
    // Glisser-déposer.
    ["dragenter", "dragover"].forEach((t) => box.addEventListener(t, (e) => {
      e.preventDefault();
      box.classList.add("drop");
    }));
    ["dragleave", "drop"].forEach((t) => box.addEventListener(t, () => box.classList.remove("drop")));
    box.addEventListener("drop", (e) => {
      e.preventDefault();
      const files = [...e.dataTransfer.files];
      const ini = files.find((f) => /\.ini$/i.test(f.name));
      if (files.some((f) => /\.(liteworks|lsc)$/i.test(f.name))) importShared(files);
      else if (ini) importFiles(files);
      else if (files[0]) setImage(files[0], true);
    });
  }

  async function setImage(file, autoColors) {
    if (!file || !/^image\//.test(file.type || "image/")) {
      LW.toast("Ce fichier n'est pas une image.", "bad");
      return;
    }
    try {
      img = await LW.loadImage(file);
    } catch (e) {
      LW.toast(e.message, "bad");
      return;
    }
    cur.source = file;
    cur.sourceName = file.name || "image";
    cur.fixed = false;
    cur.crop = cur.crop && cur.keepCrop ? cur.crop : { zoom: 1, panX: 0, panY: 0 };
    cur.keepCrop = false;
    cur.pixels = Image565.ditherRgb565(cropRgb().rgb);
    if (!cur.values.nom) cur.values.nom = (file.name || "").replace(/\.[^.]+$/, "").replace(/[-_ ]+\d*$/, "").slice(0, 19);
    if (autoColors) applyAuto(false);
    dirty = true;
    syncFields();
    drawCrop();
    schedulePreview();
  }

  function applyAuto(announce = true) {
    let rgb;
    if (img) rgb = cropRgb().rgb;
    else if (cur.pixels) rgb = Image565.rgbaToRgb(Image565.rgb565ToRgba(cur.pixels));
    else {
      LW.toast("Choisissez d'abord une image.", "bad");
      return;
    }
    const auto = Palette.fromPixels(rgb, W, H);
    Object.assign(cur.values, auto);
    cur.tintTouched = false;
    dirty = true;
    syncFields();
    schedulePreview();
    if (announce) LW.toast("Couleurs calculées à partir de l'image ✦", "ok");
  }

  // ------------------------------------------------------------ fichiers
  async function importFiles(files) {
    files = [...files];
    const iniFile = files.find((f) => /\.ini$/i.test(f.name) || f.type === "text/plain");
    const images = files.filter((f) => /^image\//.test(f.type));
    if (!iniFile) {
      if (images[0]) return setImage(images[0], true);
      return LW.toast("Choisissez un fichier .ini (et son image).", "bad");
    }
    let values;
    try {
      values = ThemeIni.parse(await iniFile.text(), iniFile.name);
      ThemeIni.normalize(values, "x", iniFile.name); // valide les couleurs
    } catch (e) {
      return LW.toast(e.message, "bad");
    }
    if (dirty && !(await LW.modal.confirm("Remplacer le thème en cours ?", "Les modifications non enregistrées seront perdues.", "Importer"))) return;
    cur = blank();
    img = null;
    cur.values = Object.assign({}, AURORE, { verre_teinte: values.surface || AURORE.verre_teinte }, values);
    delete cur.values.image;
    delete cur.values.par_defaut;
    const image = images.find((f) => values.image && f.name === values.image) || images[0];
    if (image) await setImage(image, false);
    else if (values.image) LW.toast(`Image « ${values.image} » non fournie : choisissez-la aussi.`, "bad");
    dirty = true;
    syncFields();
    drawCrop();
    schedulePreview();
    LW.toast(`Thème « ${cur.values.nom || "importé"} » importé`, "ok");
  }

  // Export .liteworks : theme.ini + image recadrée 320x240 (PNG, sans perte).
  async function exportLiteworks() {
    const v = Object.assign({}, cur.values);
    v.nom = $("#theme-name").value.trim() || v.nom || "Mon thème";
    const canvas = img ? cropRgb().canvas : cur.pixels ? LW.Share.pixelsCanvas(cur.pixels) : null;
    try {
      const f = await LW.Share.themeFile(v, canvas);
      LW.download(f.bytes, f.name, LiteworksFile.MIME);
      LW.toast(`Exporté : ${f.name}`, "ok");
    } catch (e) {
      LW.toast(`Export impossible : ${e.message}`, "bad");
    }
  }

  // Import via le module de partage ; un seul thème importé s'ouvre ici.
  async function importShared(files) {
    const added = await LW.Share.importFiles(files);
    const themes = (added || []).filter((a) => a.kind === "theme");
    if (themes.length === 1) edit(themes[0].record); // demande confirmation si le thème en cours n'est pas enregistré
  }

  async function exportFiles() {
    const v = Object.assign({}, cur.values);
    v.nom = $("#theme-name").value.trim() || v.nom || "Mon thème";
    const slug = LW.slug(v.nom, 30);
    const personal = ThemeIni.bool(v.personnel, false);
    if (!personal) delete v.personnel;
    else v.personnel = "oui";
    let png = null;
    if (img || cur.pixels) {
      v.image = `${slug}.png`;
      const c = img ? cropRgb().canvas : (() => {
        const t = document.createElement("canvas");
        t.width = W;
        t.height = H;
        const id = t.getContext("2d").createImageData(W, H);
        Image565.rgb565ToRgba(cur.pixels, id.data);
        t.getContext("2d").putImageData(id, 0, 0);
        return t;
      })();
      png = await new Promise((r) => c.toBlob(r, "image/png"));
    }
    LW.download(ThemeIni.serialize(v, v.nom), "theme.ini", "text/plain");
    if (png) setTimeout(() => LW.download(png, v.image), 400);
    LW.toast(`Exporté : placez theme.ini${png ? ` et ${v.image}` : ""} dans themes/${slug}/`, "ok");
  }

  // ------------------------------------------------------------ stockage
  async function save(addToSelection) {
    const name = $("#theme-name").value.trim();
    if (!name) {
      $("#theme-name").focus();
      return LW.toast("Donnez un nom au thème.", "bad");
    }
    cur.values.nom = name;
    if (img) cur.pixels = Image565.ditherRgb565(cropRgb().rgb);
    const record = {
      id: cur.id || LW.uid("t"),
      values: Object.assign({}, cur.values),
      pixels: cur.pixels,
      source: cur.source || null,
      sourceName: cur.sourceName || "",
      crop: cur.crop,
      personal: ThemeIni.bool(cur.values.personnel, false),
    };
    try {
      await store.saveTheme(record);
    } catch (e) {
      return LW.toast(`Enregistrement impossible : ${e.message}`, "bad");
    }
    cur.id = record.id;
    dirty = false;
    if (addToSelection) await store.toggle("themes", `user:${record.id}`, true);
    LW.toast(addToSelection ? `« ${name} » enregistré et ajouté à Mon LiteWorks` : `« ${name} » enregistré`, "ok");
    renderMine();
  }

  function renderMine() {
    const list = $("#my-themes");
    const items = store.state.userThemes.map((t) => {
      const thumb = h("canvas", { width: 320, height: 240 });
      LW.Preview.render(thumb, { values: t.values, pixels: t.pixels });
      return h("div.mini-item" + (cur && cur.id === t.id ? ".current" : ""), { onclick: () => edit(t) }, [
        thumb,
        h("div.grow", null, [h("b", { text: t.values.nom || "Sans nom" }), h("small", { text: store.isSelected("themes", `user:${t.id}`) ? "dans Mon LiteWorks" : "enregistré" })]),
        h("button.icon-btn", {
          title: "Supprimer", text: "🗑", onclick: async (e) => {
            e.stopPropagation();
            if (await LW.modal.confirm("Supprimer ce thème ?", `« ${t.values.nom} » sera effacé de ce navigateur.`, "Supprimer", true)) {
              await store.deleteTheme(t.id);
              if (cur.id === t.id) cur.id = null;
              renderMine();
            }
          },
        }),
      ]);
    });
    list.replaceChildren(...(items.length ? items : [h("p.muted.tiny", { text: "Vos thèmes enregistrés apparaîtront ici." })]));
  }

  async function edit(record) {
    if (dirty && cur && cur.id !== record.id && !(await LW.modal.confirm("Abandonner les modifications ?", "Le thème en cours n'est pas enregistré.", "Continuer"))) return;
    cur = {
      id: record.id, values: Object.assign({}, AURORE, record.values), pixels: record.pixels || null,
      source: record.source || null, sourceName: record.sourceName || "", crop: Object.assign({ zoom: 1, panX: 0, panY: 0 }, record.crop), fixed: !record.source && !!record.pixels,
      tintTouched: true,
    };
    img = null;
    if (record.source) {
      try {
        img = await LW.loadImage(record.source);
      } catch (e) {
        img = null;
      }
    }
    dirty = false;
    location.hash = "#createur";
    syncFields();
    drawCrop();
    schedulePreview();
  }

  function fromLibrary(t, pixels) {
    cur = blank();
    img = null;
    cur.values = Object.assign({}, AURORE, t.values, { nom: `${t.name} perso`.slice(0, 19) });
    delete cur.values.image;
    delete cur.values.par_defaut;
    delete cur.values.auteur;
    delete cur.values.description;
    if (t.personal) cur.values.personnel = "oui";
    cur.pixels = pixels || null;
    cur.fixed = !!pixels;
    cur.tintTouched = true;
    dirty = true;
    location.hash = "#createur";
    syncFields();
    drawCrop();
    schedulePreview();
    LW.toast("Copie modifiable créée : pensez à l'enregistrer.");
  }

  async function reset() {
    if (dirty && !(await LW.modal.confirm("Nouveau thème ?", "Le thème en cours n'est pas enregistré.", "Nouveau"))) return;
    cur = blank();
    img = null;
    dirty = false;
    syncFields();
    drawCrop();
    schedulePreview();
  }

  function init() {
    cur = blank();
    buildFields();
    setupCropper();
    syncFields();
    drawCrop();
    $("#image-input").addEventListener("change", (e) => {
      if (e.target.files[0]) setImage(e.target.files[0], true);
      e.target.value = "";
    });
    $("#ini-input").addEventListener("change", (e) => {
      importShared([...e.target.files]);
      e.target.value = "";
    });
    $("#auto-colors").addEventListener("click", () => applyAuto(true));
    $("#theme-name").addEventListener("input", (e) => {
      cur.values.nom = e.target.value;
      dirty = true;
    });
    $("#theme-save").addEventListener("click", () => save(false));
    $("#theme-add").addEventListener("click", () => save(true));
    $("#theme-new").addEventListener("click", reset);
    $("#theme-export").addEventListener("click", exportLiteworks);
    $("#theme-export-ini").addEventListener("click", exportFiles);
    LW.$$("#tab-createur .seg button").forEach((b) =>
      b.addEventListener("click", () => {
        view = b.dataset.view;
        LW.$$("#tab-createur .seg button").forEach((x) => x.classList.toggle("active", x === b));
        schedulePreview();
      }));
    window.addEventListener("beforeunload", (e) => {
      if (dirty) {
        e.preventDefault();
        e.returnValue = "";
      }
    });
  }

  function show() {
    schedulePreview();
    renderMine();
  }

  return { init, show, edit, fromLibrary, renderMine, importFiles, get current() { return cur; } };
})();
