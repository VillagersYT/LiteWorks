// Données du site : catalogue (web/dist/catalog.json), créations de
// l'utilisateur (IndexedDB, dans ce navigateur uniquement) et sélection
// « Mon LiteWorks ».
"use strict";

LW.store = (function () {
  const DB = "liteworks-bibliotheque", VERSION = 2;
  let dbPromise = null;

  function db() {
    if (!dbPromise) {
      dbPromise = new Promise((resolve, reject) => {
        const req = indexedDB.open(DB, VERSION);
        req.onupgradeneeded = () => {
          const d = req.result;
          if (!d.objectStoreNames.contains("themes")) d.createObjectStore("themes", { keyPath: "id" });
          if (!d.objectStoreNames.contains("plugins")) d.createObjectStore("plugins", { keyPath: "id" });
          if (!d.objectStoreNames.contains("settings")) d.createObjectStore("settings");
          if (!d.objectStoreNames.contains("decks")) d.createObjectStore("decks", { keyPath: "id" });
        };
        req.onsuccess = () => resolve(req.result);
        req.onerror = () => reject(req.error);
      });
    }
    return dbPromise;
  }

  async function tx(store, mode, fn) {
    const d = await db();
    return new Promise((resolve, reject) => {
      const t = d.transaction(store, mode);
      const s = t.objectStore(store);
      let result;
      const r = fn(s);
      if (r && "onsuccess" in r) r.onsuccess = () => (result = r.result);
      t.oncomplete = () => resolve(result);
      t.onerror = () => reject(t.error);
      t.onabort = () => reject(t.error || new Error("transaction annulée"));
    });
  }

  const api = {
    getAll: (store) => tx(store, "readonly", (s) => s.getAll()),
    get: (store, key) => tx(store, "readonly", (s) => s.get(key)),
    put: (store, value, key) => tx(store, "readwrite", (s) => (key === undefined ? s.put(value) : s.put(value, key))),
    delete: (store, key) => tx(store, "readwrite", (s) => s.delete(key)),
  };

  // État en mémoire.
  const state = {
    catalog: { themes: [], plugins: [], app: null, eadk: false, warnings: [] },
    userThemes: [],
    drafts: [],
    decks: [], // paquets de fiches : { id, name, text, install, updated }
    pixelCache: new Map(), // id de thème de bibliothèque -> Uint8Array RGB565
    selection: null,
    listeners: new Set(),
  };

  const DEFAULT_SELECTION = () => ({
    themes: [],
    plugins: [],
    installed: Lwpk.ALL_BUILTINS,
    enabled: Lwpk.DEFAULT_ENABLED,
    defaultTheme: "",
    label: "",
  });

  api.state = state;

  api.load = async function () {
    try {
      const r = await fetch("dist/catalog.json", { cache: "no-cache" });
      if (r.ok) state.catalog = await r.json();
      else state.catalog.warnings = ["Catalogue introuvable : lancez « node scripts/build-web.js »."];
    } catch (e) {
      state.catalog.warnings = ["Catalogue illisible : lancez « node scripts/build-web.js » puis rechargez la page."];
    }
    try {
      state.userThemes = (await api.getAll("themes")).sort((a, b) => (b.updated || 0) - (a.updated || 0));
      state.drafts = (await api.getAll("plugins")).sort((a, b) => (b.updated || 0) - (a.updated || 0));
      state.decks = (await api.getAll("decks")).sort((a, b) => (b.updated || 0) - (a.updated || 0));
      state.selection = Object.assign(DEFAULT_SELECTION(), (await api.get("settings", "selection")) || {});
    } catch (e) {
      state.selection = DEFAULT_SELECTION();
      LW.toast("Stockage du navigateur indisponible : vos créations ne seront pas gardées.", "bad");
    }
    api.prune();
  };

  // Retire de la sélection ce qui n'existe plus.
  api.prune = function () {
    const sel = state.selection;
    sel.themes = sel.themes.filter((ref) => api.themeByRef(ref));
    sel.plugins = sel.plugins.filter((ref) => api.pluginByRef(ref));
    if (sel.defaultTheme && !sel.themes.includes(sel.defaultTheme)) sel.defaultTheme = "";
  };

  api.saveSelection = async function () {
    api.prune();
    try {
      await api.put("settings", state.selection, "selection");
    } catch (e) {
      /* stockage indisponible */
    }
    api.emit();
  };

  api.on = (fn) => state.listeners.add(fn);
  api.emit = () => state.listeners.forEach((fn) => fn());

  // Références : « lib:<id> », « user:<id> » (thèmes) ; « cat:<id> », « user:<id> » (plugins).
  api.themeByRef = function (ref) {
    const [kind, id] = String(ref).split(/:(.*)/);
    if (kind === "lib") {
      const t = state.catalog.themes.find((x) => x.id === id);
      return t && { ref, kind, id, name: t.name, values: t.values, personal: t.personal, item: t };
    }
    if (kind === "user") {
      const t = state.userThemes.find((x) => x.id === id);
      return t && { ref, kind, id, name: t.values.nom || "Sans nom", values: t.values, personal: !!t.personal, item: t };
    }
    return null;
  };
  api.pluginByRef = function (ref) {
    const [kind, id] = String(ref).split(/:(.*)/);
    if (kind === "cat") {
      const p = state.catalog.plugins.find((x) => x.id === id);
      return p && { ref, kind, id, name: p.name, item: p };
    }
    if (kind === "user") {
      const p = state.drafts.find((x) => x.id === id);
      return p && { ref, kind, id, name: p.name || "Sans nom", item: p };
    }
    return null;
  };

  // Pixels RGB565 d'un thème (bibliothèque : chargés à la demande).
  api.themePixels = async function (ref) {
    const t = api.themeByRef(ref);
    if (!t) return null;
    if (t.kind === "user") return t.item.pixels || null;
    if (!t.item.pixels) return null;
    if (!state.pixelCache.has(t.id)) {
      const r = await fetch(t.item.pixels);
      if (!r.ok) throw new Error(`Image du thème « ${t.name} » introuvable`);
      state.pixelCache.set(t.id, new Uint8Array(await r.arrayBuffer()));
    }
    return state.pixelCache.get(t.id);
  };

  api.isSelected = (kind, ref) => state.selection[kind].includes(ref);
  api.toggle = async function (kind, ref, on) {
    const list = state.selection[kind];
    const has = list.includes(ref);
    if (on === undefined) on = !has;
    if (on && !has) list.push(ref);
    if (!on && has) list.splice(list.indexOf(ref), 1);
    await api.saveSelection();
    const c = LW.$("#selection-count");
    if (c) {
      c.classList.add("bump");
      setTimeout(() => c.classList.remove("bump"), 250);
    }
    return on;
  };

  api.saveTheme = async function (theme) {
    theme.updated = Date.now();
    await api.put("themes", theme);
    const i = state.userThemes.findIndex((x) => x.id === theme.id);
    if (i >= 0) state.userThemes.splice(i, 1);
    state.userThemes.unshift(theme);
    api.emit();
  };
  api.deleteTheme = async function (id) {
    await api.delete("themes", id);
    state.userThemes = state.userThemes.filter((x) => x.id !== id);
    await api.saveSelection();
  };
  api.saveDeck = async function (deck) {
    deck.updated = Date.now();
    await api.put("decks", deck);
    const i = state.decks.findIndex((x) => x.id === deck.id);
    if (i >= 0) state.decks.splice(i, 1);
    state.decks.unshift(deck);
    api.emit();
  };
  api.deleteDeck = async function (id) {
    await api.delete("decks", id);
    state.decks = state.decks.filter((x) => x.id !== id);
    api.emit();
  };
  // Paquets à installer (cochés), au format de Lwpk.buildDecks.
  api.installedDecks = () =>
    state.decks.filter((d) => d.install !== false).map((d) => ({ name: d.name, cards: Lwpk.parseCards(d.text) }))
      .filter((d) => d.cards.length);

  api.saveDraft = async function (draft) {
    draft.updated = Date.now();
    await api.put("plugins", draft);
    const i = state.drafts.findIndex((x) => x.id === draft.id);
    if (i >= 0) state.drafts.splice(i, 1);
    state.drafts.unshift(draft);
    api.emit();
  };
  api.deleteDraft = async function (id) {
    await api.delete("plugins", id);
    state.drafts = state.drafts.filter((x) => x.id !== id);
    await api.saveSelection();
  };

  return api;
})();
