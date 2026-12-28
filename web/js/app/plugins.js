// Onglet « Mes plugins » : éditeur LiteScript, compilation, brouillons
// (IndexedDB), import / export .lsc, icône 32x32 1 bit.
"use strict";

LW.Plugins = (function () {
  const { h, $, store } = LW;

  const TEMPLATE = `# Un point qui suit les flèches. Retour : quitter.

x = 160
y = 120

def update(dt):
    global x, y
    if key_down(LEFT):
        x -= 3
    if key_down(RIGHT):
        x += 3
    if key_down(UP):
        y -= 3
    if key_down(DOWN):
        y += 3
    background()
    text_center("Bonjour !", 160, 40)
    circle(x, y, 12, ACCENT)
`;

  let cur = null;
  let icon = new Uint8Array(128);
  let errorLines = new Set();

  // ------------------------------------------------------------ icônes
  function defaultIcon() {
    const out = new Uint8Array(128);
    const set = (x, y) => (out[y * 4 + (x >> 3)] |= 0x80 >> (x & 7));
    // Étoile à 5 branches (polygone à 10 sommets).
    const pts = [];
    for (let k = 0; k < 10; k++) {
      const a = -Math.PI / 2 + (k * Math.PI) / 5, r = k % 2 ? 6.2 : 14.5;
      pts.push([15.5 + r * Math.cos(a), 16.5 + r * Math.sin(a)]);
    }
    const inside = (px, py) => {
      let c = false;
      for (let i = 0, j = pts.length - 1; i < pts.length; j = i++) {
        const [xi, yi] = pts[i], [xj, yj] = pts[j];
        if (yi > py !== yj > py && px < ((xj - xi) * (py - yi)) / (yj - yi) + xi) c = !c;
      }
      return c;
    };
    for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) if (inside(x + 0.5, y + 0.5)) set(x, y);
    return out;
  }

  function iconFrom(v) {
    if (v instanceof Uint8Array && v.length >= 128) return v.subarray(0, 128);
    if (typeof v === "string" && /^[0-9a-f]{256}$/i.test(v.trim())) {
      const out = new Uint8Array(128);
      for (let i = 0; i < 128; i++) out[i] = parseInt(v.substr(i * 2, 2), 16);
      return out;
    }
    return defaultIcon();
  }
  const bit = (b, x, y) => (b[y * 4 + (x >> 3)] >> (7 - (x & 7))) & 1;

  function drawTile(canvas, bytes, tint) {
    const ctx = canvas.getContext("2d");
    const s = canvas.width;
    ctx.clearRect(0, 0, s, s);
    const g = ctx.createLinearGradient(0, 0, 0, s);
    g.addColorStop(0, tint);
    g.addColorStop(1, tint);
    ctx.fillStyle = g;
    ctx.beginPath();
    ctx.roundRect ? ctx.roundRect(0, 0, s, s, s * 0.24) : ctx.rect(0, 0, s, s);
    ctx.fill();
    ctx.fillStyle = "rgba(0,0,0,0.12)";
    ctx.fillRect(0, s * 0.9, s, s * 0.1);
    ctx.fillStyle = "#fff";
    const cell = (s * 0.7) / 32, o = s * 0.15;
    for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) if (bit(bytes, x, y)) ctx.fillRect(o + x * cell, o + y * cell, cell + 0.1, cell + 0.1);
  }

  function drawIconEditor() {
    const c = $("#icon-canvas");
    const ctx = c.getContext("2d");
    const cell = c.width / 32;
    ctx.fillStyle = $("#pl-tint").value;
    ctx.fillRect(0, 0, c.width, c.height);
    ctx.fillStyle = "#fff";
    for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) if (bit(icon, x, y)) ctx.fillRect(x * cell, y * cell, cell, cell);
    ctx.strokeStyle = "rgba(0,0,0,0.18)";
    ctx.lineWidth = 1;
    ctx.beginPath();
    for (let k = 1; k < 32; k++) {
      ctx.moveTo(k * cell + 0.5, 0);
      ctx.lineTo(k * cell + 0.5, c.height);
      ctx.moveTo(0, k * cell + 0.5);
      ctx.lineTo(c.width, k * cell + 0.5);
    }
    ctx.stroke();
    ctx.strokeStyle = "rgba(0,0,0,0.35)";
    ctx.beginPath();
    ctx.moveTo(c.width / 2 + 0.5, 0);
    ctx.lineTo(c.width / 2 + 0.5, c.height);
    ctx.moveTo(0, c.height / 2 + 0.5);
    ctx.lineTo(c.width, c.height / 2 + 0.5);
    ctx.stroke();
    drawTile($("#tile-canvas"), icon, $("#pl-tint").value);
    $("#tile-name").textContent = $("#pl-name").value || "Mon plugin";
  }

  function setupIconEditor() {
    const c = $("#icon-canvas");
    let paint = null;
    const at = (e) => {
      const r = c.getBoundingClientRect();
      return [Math.floor(((e.clientX - r.left) / r.width) * 32), Math.floor(((e.clientY - r.top) / r.height) * 32)];
    };
    const apply = (x, y) => {
      if (x < 0 || y < 0 || x > 31 || y > 31) return;
      const i = y * 4 + (x >> 3), m = 0x80 >> (x & 7);
      icon[i] = paint ? icon[i] | m : icon[i] & ~m;
    };
    c.addEventListener("pointerdown", (e) => {
      c.setPointerCapture(e.pointerId);
      const [x, y] = at(e);
      paint = !bit(icon, x, y);
      apply(x, y);
      drawIconEditor();
      touched();
    });
    c.addEventListener("pointermove", (e) => {
      if (paint === null) return;
      const [x, y] = at(e);
      apply(x, y);
      drawIconEditor();
    });
    const end = () => {
      if (paint !== null) touched();
      paint = null;
    };
    c.addEventListener("pointerup", end);
    c.addEventListener("pointercancel", end);
    $("#icon-clear").addEventListener("click", () => { icon = new Uint8Array(128); drawIconEditor(); touched(); });
    $("#icon-invert").addEventListener("click", () => { icon = icon.map((b) => ~b & 0xff); drawIconEditor(); touched(); });
    $("#icon-default").addEventListener("click", () => { icon = defaultIcon(); drawIconEditor(); touched(); });
  }

  // ------------------------------------------------------------ éditeur
  function updateGutter() {
    const code = $("#code");
    const n = code.value.split("\n").length;
    const g = $("#gutter");
    const parts = [];
    for (let i = 1; i <= n; i++) parts.push(errorLines.has(i) ? `<span class="err">${i}</span>` : String(i));
    g.innerHTML = parts.join("\n") + "\n";
    g.scrollTop = code.scrollTop;
  }

  function setupEditor() {
    const code = $("#code");
    code.addEventListener("input", () => {
      updateGutter();
      touched();
    });
    code.addEventListener("scroll", () => ($("#gutter").scrollTop = code.scrollTop));
    code.addEventListener("keydown", (e) => {
      if (e.key === "Tab") {
        e.preventDefault();
        const s = code.selectionStart, end = code.selectionEnd;
        if (e.shiftKey) {
          const lineStart = code.value.lastIndexOf("\n", s - 1) + 1;
          const m = /^ {1,4}/.exec(code.value.slice(lineStart));
          if (m) code.setRangeText("", lineStart, lineStart + m[0].length, "end");
        } else {
          code.setRangeText("    ", s, end, "end");
        }
        code.dispatchEvent(new Event("input"));
      } else if (e.key === "Enter" && !e.isComposing) {
        // Garde l'indentation ; l'augmente après « : ».
        const s = code.selectionStart;
        const lineStart = code.value.lastIndexOf("\n", s - 1) + 1;
        const line = code.value.slice(lineStart, s);
        let indent = /^\s*/.exec(line)[0];
        if (/:\s*(#.*)?$/.test(line)) indent += "    ";
        e.preventDefault();
        code.setRangeText("\n" + indent, s, code.selectionEnd, "end");
        code.dispatchEvent(new Event("input"));
      } else if ((e.ctrlKey || e.metaKey) && e.key === "s") {
        e.preventDefault();
        save();
      }
    });
  }

  function gotoLine(line, column) {
    const code = $("#code");
    const lines = code.value.split("\n");
    let pos = 0;
    for (let i = 0; i < line - 1 && i < lines.length; i++) pos += lines[i].length + 1;
    pos += Math.max(0, (column || 1) - 1);
    code.focus();
    code.setSelectionRange(pos, pos);
    const lh = parseFloat(getComputedStyle(code).lineHeight) || 21;
    code.scrollTop = Math.max(0, (line - 4) * lh);
  }

  // ------------------------------------------------------------ compilation
  function compiler() {
    return window.LiteScript && typeof window.LiteScript.compile === "function" ? window.LiteScript : null;
  }

  function compile(source) {
    const c = compiler();
    if (!c) return { ok: false, bytecode: null, errors: [{ line: 0, column: 0, message: "Compilateur LiteScript indisponible (web/js/litescript/compiler.js manquant)." }] };
    try {
      return c.compile(source);
    } catch (e) {
      return { ok: false, bytecode: null, errors: [{ line: 0, column: 0, message: `Erreur interne du compilateur : ${e.message}` }] };
    }
  }

  function runCompile() {
    const r = compile($("#code").value);
    const status = $("#compile-status");
    const list = $("#errors");
    errorLines = new Set((r.errors || []).map((e) => e.line).filter(Boolean));
    updateGutter();
    if (r.ok) {
      status.className = "status ok";
      status.textContent = `✓ Compilé : ${r.bytecode.length} octets de bytecode`;
      list.replaceChildren();
    } else {
      status.className = "status bad";
      status.textContent = `✕ ${r.errors.length} erreur${r.errors.length > 1 ? "s" : ""}`;
      list.replaceChildren(...r.errors.map((e) =>
        h("li", { onclick: () => e.line && gotoLine(e.line, e.column) }, [h("b", { text: e.line ? `ligne ${e.line}${e.column ? `:${e.column}` : ""}` : "—" }), e.message])));
    }
    return r;
  }

  // ------------------------------------------------------------ brouillons
  function readForm() {
    cur.name = $("#pl-name").value.trim();
    cur.pid = LW.slug($("#pl-id").value || cur.name);
    cur.description = $("#pl-desc").value.trim();
    cur.tint = $("#pl-tint").value.toUpperCase();
    cur.icon = new Uint8Array(icon);
    cur.source = $("#code").value;
  }

  function fillForm() {
    $("#pl-name").value = cur.name || "";
    $("#pl-id").value = cur.pid || "";
    $("#pl-desc").value = cur.description || "";
    $("#pl-tint").value = (cur.tint || "#4FE3D0").toLowerCase();
    $("#code").value = cur.source || "";
    icon = new Uint8Array(iconFrom(cur.icon));
    errorLines = new Set();
    $("#errors").replaceChildren();
    $("#compile-status").className = "status";
    $("#compile-status").textContent = compiler() ? "Prêt à compiler" : "Compilateur LiteScript indisponible pour l'instant";
    updateGutter();
    drawIconEditor();
    renderDrafts();
  }

  const autosave = LW.debounce(() => cur && cur.stored && save(true), 1200);
  function touched() {
    if (!cur) return;
    $("#tile-name").textContent = $("#pl-name").value || "Mon plugin";
    autosave();
  }

  async function save(silent) {
    readForm();
    if (!cur.name) cur.name = "Sans nom";
    try {
      await store.saveDraft({ ...cur, icon: new Uint8Array(cur.icon) });
      cur.stored = true;
      if (!silent) LW.toast(`Brouillon « ${cur.name} » enregistré`, "ok");
    } catch (e) {
      LW.toast(`Enregistrement impossible : ${e.message}`, "bad");
    }
    renderDrafts();
  }

  function newDraft(from = {}) {
    // Les métadonnées de l'en-tête (« # nom : … », docs/litescript.md) passent dans le formulaire.
    const header = LscHeader.read(from.source || "");
    const meta = header.meta;
    cur = {
      id: LW.uid("p"),
      name: from.name || meta.nom || "Mon plugin",
      pid: LW.slug(from.id || meta.id || from.pid || meta.nom || "mon-plugin"),
      description: from.description || meta.description || "",
      tint: from.tint || meta.couleur || "#4FE3D0",
      icon: iconFrom(from.icon || header.icon),
      source: from.source ? LscHeader.stripHeader(from.source) : TEMPLATE,
      author: from.author || meta.auteur || "",
      version: from.version || meta.version || "",
      stored: false,
    };
    fillForm();
  }

  function renderDrafts() {
    const list = $("#drafts-list");
    const items = store.state.drafts.map((d) => {
      const tile = h("canvas", { width: 64, height: 64, style: { width: "40px", height: "40px", borderRadius: "11px" } });
      drawTile(tile, iconFrom(d.icon), d.tint || "#4FE3D0");
      return h("div.mini-item" + (cur && cur.id === d.id ? ".current" : ""), { onclick: () => open(d.id) }, [
        tile,
        h("div.grow", null, [h("b", { text: d.name || "Sans nom" }), h("small", { text: store.isSelected("plugins", `user:${d.id}`) ? "dans Mon LiteWorks" : d.pid })]),
      ]);
    });
    list.replaceChildren(...(items.length ? items : [h("p.muted.tiny", { text: "Aucun brouillon enregistré." })]));
  }

  function open(id, navigate = true) {
    const d = store.state.drafts.find((x) => x.id === id);
    if (!d) return;
    cur = { ...d, icon: new Uint8Array(iconFrom(d.icon)), stored: true };
    if (navigate) location.hash = "#plugins";
    fillForm();
  }

  function fromCatalog(item) {
    location.hash = "#plugins";
    newDraft({ source: item.source, name: item.name, id: item.id, description: item.description, tint: item.tint, icon: item.icon, author: item.author });
    LW.toast("Copie de l'exemple ouverte : enregistrez-la pour la garder.");
  }

  // Import .liteworks / .lsc (module de partage) ; le dernier plugin importé s'ouvre.
  async function importFiles(files) {
    const added = (await LW.Share.importFiles(files)) || [];
    const plugins = added.filter((a) => a.kind === "plugin");
    if (plugins.length) open(plugins[plugins.length - 1].draft.id);
  }

  function init() {
    setupEditor();
    setupIconEditor();
    ["#pl-name", "#pl-id", "#pl-desc"].forEach((s) => $(s).addEventListener("input", touched));
    $("#pl-tint").addEventListener("input", () => {
      drawIconEditor();
      touched();
    });
    $("#pl-compile").addEventListener("click", runCompile);
    $("#pl-save").addEventListener("click", () => save(false));
    $("#pl-add").addEventListener("click", async () => {
      const r = runCompile();
      if (!r.ok && !(await LW.modal.confirm("Le plugin ne compile pas", "Il sera ajouté quand même, mais l'installation échouera tant qu'il y a des erreurs.", "Ajouter quand même"))) return;
      await save(true);
      await store.toggle("plugins", `user:${cur.id}`, true);
      LW.toast(`« ${cur.name} » ajouté à Mon LiteWorks`, "ok");
      renderDrafts();
    });
    $("#pl-export").addEventListener("click", () => {
      readForm();
      const r = compile(cur.source);
      if (!r.ok && compiler()) LW.toast("Attention : le plugin ne compile pas, le fichier sera refusé à l'import.", "bad");
      LW.Share.exportPlugin(cur);
    });
    $("#pl-export-lsc").addEventListener("click", () => {
      readForm();
      const text = LscHeader.write(cur.source, { nom: cur.name, description: cur.description, couleur: cur.tint, id: cur.pid, auteur: cur.author, version: cur.version }, cur.icon);
      LW.download(text, `${cur.pid || "plugin"}.lsc`, "text/plain");
    });
    $("#pl-delete").addEventListener("click", async () => {
      if (!cur.stored) return newDraft();
      if (!(await LW.modal.confirm("Supprimer ce brouillon ?", `« ${cur.name} » sera effacé de ce navigateur.`, "Supprimer", true))) return;
      await store.deleteDraft(cur.id);
      if (store.state.drafts[0]) open(store.state.drafts[0].id);
      else newDraft();
    });
    $("#plugin-new").addEventListener("click", () => newDraft());
    $("#lsc-input").addEventListener("change", (e) => {
      importFiles([...e.target.files]);
      e.target.value = "";
    });
    if (store.state.drafts[0]) open(store.state.drafts[0].id, false);
    else newDraft();
  }

  function show() {
    renderDrafts();
    updateGutter();
  }

  return { init, show, open, fromCatalog, compile, drawTile, iconFrom, defaultIcon, renderDrafts };
})();
