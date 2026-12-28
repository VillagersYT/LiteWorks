// Outils communs du site : DOM, notifications, fichiers.
"use strict";
window.LW = window.LW || {};

LW.$ = (sel, root = document) => root.querySelector(sel);
LW.$$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));

// Crée un élément : LW.h("div.card.selected", { onclick }, [enfants ou texte]).
LW.h = function (tag, attrs, children) {
  const [head, ...classes] = tag.split(".");
  const [name, id] = head.split("#");
  const el = document.createElement(name || "div");
  if (id) el.id = id;
  if (classes.length) el.className = classes.join(" ");
  if (attrs) {
    for (const [k, v] of Object.entries(attrs)) {
      if (v === undefined || v === null || v === false) continue;
      if (k.startsWith("on")) el.addEventListener(k.slice(2), v);
      else if (k === "text") el.textContent = v;
      else if (k === "html") el.innerHTML = v;
      else if (k === "style" && typeof v === "object") Object.assign(el.style, v);
      else if (k in el && typeof v !== "string") el[k] = v;
      else el.setAttribute(k, v === true ? "" : v);
    }
  }
  for (const c of [].concat(children || [])) {
    if (c === null || c === undefined || c === false) continue;
    el.append(c instanceof Node ? c : document.createTextNode(String(c)));
  }
  return el;
};

LW.toast = function (message, kind = "") {
  const t = LW.h("div.toast" + (kind ? "." + kind : ""), { text: message });
  LW.$("#toasts").append(t);
  setTimeout(() => {
    t.style.transition = "opacity .3s, transform .3s";
    t.style.opacity = "0";
    t.style.transform = "translateY(8px)";
    setTimeout(() => t.remove(), 320);
  }, kind === "bad" ? 5200 : 2600);
};

LW.modal = {
  open(content) {
    const body = LW.$("#modal-body");
    body.replaceChildren(content);
    LW.$("#modal").hidden = false;
    document.body.style.overflow = "hidden";
  },
  close() {
    LW.$("#modal").hidden = true;
    LW.$("#modal-body").replaceChildren();
    document.body.style.overflow = "";
  },
  // Confirmation : renvoie une promesse booléenne.
  confirm(title, text, okLabel = "Confirmer", danger = false) {
    return new Promise((resolve) => {
      const done = (v) => {
        LW.modal.close();
        resolve(v);
      };
      LW.modal.open(LW.h("div", null, [
        LW.h("h2#modal-title", { text: title }),
        LW.h("p.muted", { text }),
        LW.h("div.btn-row", null, [
          LW.h("button.btn" + (danger ? ".danger" : ".primary"), { text: okLabel, onclick: () => done(true) }),
          LW.h("button.btn.ghost", { text: "Annuler", onclick: () => done(false) }),
        ]),
      ]));
      LW.modal.onclose = () => resolve(false);
    });
  },
};

LW.download = function (data, name, type = "application/octet-stream") {
  const blob = data instanceof Blob ? data : new Blob([data], { type });
  const url = URL.createObjectURL(blob);
  const a = LW.h("a", { href: url, download: name });
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 4000);
};

LW.readText = (file) => file.text();
LW.readBytes = async (file) => new Uint8Array(await file.arrayBuffer());

LW.loadImage = function (blob) {
  return new Promise((resolve, reject) => {
    const url = URL.createObjectURL(blob);
    const img = new Image();
    img.onload = () => resolve(img);
    img.onerror = () => {
      URL.revokeObjectURL(url);
      reject(new Error("Image illisible (format non pris en charge par le navigateur ?)"));
    };
    img.src = url;
  });
};

LW.hexToInt = (h) => parseInt(String(h).replace("#", ""), 16) || 0;
LW.intToHex = (v) => "#" + ((v >>> 0) & 0xffffff).toString(16).padStart(6, "0").toUpperCase();
LW.hexToRgb = (h) => {
  const v = LW.hexToInt(h);
  return [(v >> 16) & 255, (v >> 8) & 255, v & 255];
};
LW.kb = (bytes) => (bytes >= 1048576 ? `${(bytes / 1048576).toFixed(2).replace(".", ",")} Mo` : `${Math.round(bytes / 1024)} Ko`);
LW.debounce = function (fn, ms) {
  let t = 0;
  return (...a) => {
    clearTimeout(t);
    t = setTimeout(() => fn(...a), ms);
  };
};
LW.uid = (prefix) => `${prefix}${Date.now().toString(36)}${Math.random().toString(36).slice(2, 6)}`;
LW.slug = (s, max = 15) =>
  String(s || "").normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase()
    .replace(/[^a-z0-9_.-]+/g, "-").replace(/^-+|-+$/g, "").slice(0, max) || "plugin";

// Glisser-déposer pour réordonner une liste (souris et tactile).
LW.sortable = function (list, onReorder) {
  let dragged = null;
  list.addEventListener("pointerdown", (e) => {
    const handle = e.target.closest(".handle");
    if (!handle) return;
    dragged = handle.closest("li");
    dragged.classList.add("dragging");
    handle.setPointerCapture(e.pointerId);
    e.preventDefault();
  });
  list.addEventListener("pointermove", (e) => {
    if (!dragged) return;
    const over = document.elementFromPoint(e.clientX, e.clientY);
    const li = over && over.closest("li");
    if (!li || li === dragged || li.parentNode !== list) return;
    const r = li.getBoundingClientRect();
    list.insertBefore(dragged, e.clientY < r.top + r.height / 2 ? li : li.nextSibling);
  });
  const end = () => {
    if (!dragged) return;
    dragged.classList.remove("dragging");
    dragged = null;
    onReorder(LW.$$("li[data-ref]", list).map((li) => li.dataset.ref));
  };
  list.addEventListener("pointerup", end);
  list.addEventListener("pointercancel", end);
};
