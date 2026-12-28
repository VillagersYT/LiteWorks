// Onglet « Mon LiteWorks » : sélection, taille, construction du fichier de
// données LWPK et installation (WebUSB expérimental ou commande nwlink).
"use strict";

LW.Install = (function () {
  const { h, $, store } = LW;
  const MAX_USER_THEMES = Lwpk.MAX_THEMES - Lwpk.BUILTIN_THEMES;
  const REFERENCE_AREA = 4 * 1024 * 1024; // repère indicatif pour la jauge
  let appCodeSize = null;
  let busy = false;

  // ------------------------------------------------------------ résumé
  function themeRow(ref) {
    const t = store.themeByRef(ref);
    const thumb = h("div.thumb");
    store.themePixels(ref).then((pixels) => {
      const c = LW.Preview.thumbnail({ values: t.values, pixels });
      thumb.replaceChildren(c);
    }).catch(() => {});
    const hasImage = t.kind === "user" ? !!t.item.pixels : !!t.item.pixels;
    const dim = ThemeIni.int(t.values.voile, 0, 0, 100);
    const size = hasImage ? (dim > 0 ? 2 : 1) * 150 : 0;
    return h("li", { "data-ref": ref }, [
      h("span.handle", { text: "⠿", title: "Glisser pour réordonner" }),
      thumb,
      h("div.grow", null, [
        h("b", { text: t.name }),
        h("small", { text: `${t.kind === "lib" ? "bibliothèque" : "ma création"}${hasImage ? ` · image${dim > 0 ? " + voilée" : ""} · ${size} Ko` : " · dégradé"}${t.personal ? " · image personnelle" : ""}` }),
      ]),
      h("button.icon-btn", { title: "Retirer", text: "✕", onclick: () => store.toggle("themes", ref, false) }),
    ]);
  }

  function pluginRow(ref) {
    const p = store.pluginByRef(ref);
    const item = p.item;
    const r = LW.Plugins.compile(item.source || "");
    const tile = h("canvas", { width: 64, height: 64, style: { width: "42px", height: "42px", borderRadius: "12px" } });
    LW.Plugins.drawTile(tile, LW.Plugins.iconFrom(item.icon), item.tint || "#4FE3D0");
    return h("li", { "data-ref": ref }, [
      h("span.handle", { text: "⠿" }),
      tile,
      h("div.grow", null, [
        h("b", { text: p.name }),
        h("small", { text: r.ok ? `${r.bytecode.length} octets de bytecode` : `✕ ne compile pas : ${r.errors[0] ? r.errors[0].message : "erreur"}`, style: r.ok ? null : { color: "var(--danger)" } }),
      ]),
      h("button.icon-btn", { title: "Retirer", text: "✕", onclick: () => store.toggle("plugins", ref, false) }),
    ]);
  }

  function render() {
    const sel = store.state.selection;
    const themes = $("#sel-themes");
    themes.replaceChildren(...(sel.themes.length ? sel.themes.map(themeRow) : [h("li.none", null, ["Aucun thème ajouté. ", h("a", { href: "#bibliotheque", text: "Parcourir la bibliothèque" })])]));
    const select = $("#default-theme");
    select.replaceChildren(
      h("option", { value: "", text: "Aurore (intégré) — ou le dernier choisi sur la calculatrice" }),
      ...sel.themes.map((ref) => h("option", { value: ref, text: store.themeByRef(ref).name })));
    select.value = sel.defaultTheme || "";

    $("#sel-ext").replaceChildren(...LW.Library.EXTENSIONS.map((ext, bit) => {
      const inst = !!(sel.installed & (1 << bit)), en = !!(sel.enabled & (1 << bit));
      return h("li", null, [
        h("span.ext-dot", { style: { width: "14px", height: "14px", borderRadius: "5px", background: ext.color, flex: "none" } }),
        h("div.grow", null, [h("b", { text: ext.name }), h("small", { text: inst ? (en ? "installée, activée" : "installée, désactivée par défaut") : "non installée" })]),
        h("label.switch", { title: "Installée" }, [h("input", {
          type: "checkbox", checked: inst, onchange: (e) => {
            sel.installed = e.target.checked ? sel.installed | (1 << bit) : sel.installed & ~(1 << bit);
            store.saveSelection();
          },
        }), h("span")]),
      ]);
    }));

    const plugins = $("#sel-plugins");
    plugins.replaceChildren(...(sel.plugins.length ? sel.plugins.map(pluginRow) : [h("li.none", null, ["Aucun plugin. ", h("a", { href: "#plugins", text: "Écrire un plugin" })])]));
    $("#pack-label").value = sel.label || "";
    renderSize();
  }

  // ------------------------------------------------------------ taille
  function estimate() {
    const sel = store.state.selection;
    let images = 0, personal = false;
    for (const ref of sel.themes) {
      const t = store.themeByRef(ref);
      if (t.personal) personal = true;
      if (t.item.pixels) images++;
    }
    let plugins = 4, broken = 0;
    for (const ref of sel.plugins) {
      const r = LW.Plugins.compile(store.pluginByRef(ref).item.source || "");
      if (r.ok) plugins += 224 + ((r.bytecode.length + 3) & ~3);
      else broken++;
    }
    const themes = 8 + sel.themes.length * 64 + images * (Lwpk.ENTRY_SIZE + Lwpk.IMAGE_BYTES);
    const decks = store.installedDecks();
    let deckBytes = decks.length ? 8 + decks.length * 32 : 0;
    for (const d of decks) for (const c of d.cards) deckBytes += new TextEncoder().encode(c.q + c.a).length + 2;
    const data = 12 + 4 * 12 + themes + 30 + (sel.label || "").length + (sel.plugins.length ? plugins : 0) + deckBytes;
    return { images, themes, data, personal, broken, count: sel.themes.length, pluginCount: sel.plugins.length, deckCount: decks.length };
  }

  async function measureApp() {
    if (appCodeSize !== null || !store.state.catalog.app || !store.state.catalog.eadk) return;
    try {
      const [nwa, eadk] = await Promise.all([fetchBytes("dist/liteworks.nwa"), fetchBytes("dist/eadk.o")]);
      const r = NwaLink.link({
        nwa, eadk, externalData: new Uint8Array(4), flashStart: 0x90000000, flashLength: 8 << 20,
        ramStart: 0x20000000, ramLength: 256 << 10, trampolineStart: 0x90010030,
      });
      appCodeSize = r.image.length - 4;
      renderSize();
    } catch (e) {
      appCodeSize = -1;
      console.warn("Mesure de l'app impossible :", e);
    }
  }

  function renderSize() {
    const e = estimate();
    const app = appCodeSize > 0 ? appCodeSize : (store.state.catalog.app ? Math.round(store.state.catalog.app.size * 0.45) : 0);
    const total = Math.ceil((e.data + app) / 65536) * 65536 + 65536;
    const bar = $("#size-bar");
    bar.style.width = `${Math.min(100, (total / REFERENCE_AREA) * 100)}%`;
    bar.classList.toggle("over", total > REFERENCE_AREA);
    $("#size-text").innerHTML =
      `<b>${LW.kb(total)}</b> à écrire sur la calculatrice : app LiteWorks ${appCodeSize > 0 ? "" : "≈ "}${LW.kb(app)}, ` +
      `données ${LW.kb(e.data)} (${e.images} image${e.images > 1 ? "s" : ""} compressée${e.images > 1 ? "s" : ""}, 37,5 Ko chacune), ` +
      `arrondi par blocs de 64 Ko.<br><span class="muted tiny">La place réellement disponible est lue sur la calculatrice au moment de l'installation par USB ; la jauge prend 4 Mo comme repère.</span>`;
    const limits = [
      [e.count <= MAX_USER_THEMES, `${e.count} / ${MAX_USER_THEMES} thèmes ajoutés (16 au total avec les 5 intégrés)`],
      [e.images <= Lwpk.MAX_WALLPAPERS, `${e.images} / ${Lwpk.MAX_WALLPAPERS} images`],
      [e.pluginCount <= Lwpk.MAX_PLUGINS, `${e.pluginCount} / ${Lwpk.MAX_PLUGINS} plugins`],
      [e.deckCount <= Lwpk.MAX_DECKS, `${e.deckCount} / ${Lwpk.MAX_DECKS} paquets de fiches`],
    ];
    if (e.broken) limits.push([false, `${e.broken} plugin(s) ne compilent pas`]);
    if (!store.state.catalog.app) limits.push([false, "liteworks.nwa absent du site (make, puis node scripts/build-web.js)"]);
    $("#limits").replaceChildren(...limits.map(([ok, text]) => h("li" + (ok ? "" : ".bad"), { text })));
    $("#personal-warning").replaceChildren(e.personal
      ? h("div.warning-box", { html: "<b>Images personnelles :</b> votre sélection contient des images protégées par le droit d'auteur. Le fichier de données est pour votre calculatrice uniquement : <b>ne le partagez pas</b>." })
      : "");
    const sel = store.state.selection;
    $("#summary-line").textContent = `${sel.themes.length} thème(s), ${LW.Library.EXTENSIONS.filter((x, b) => sel.installed & (1 << b)).length} extension(s), ${sel.plugins.length} plugin(s), ${e.deckCount} paquet(s) de fiches`;
    $("#usb-install").disabled = busy || !$("#confirm-replace").checked;
  }

  async function fetchBytes(url) {
    const r = await fetch(url, { cache: "no-cache" });
    if (!r.ok) throw new Error(`${url} introuvable (lancez « node scripts/build-web.js »)`);
    return new Uint8Array(await r.arrayBuffer());
  }

  // ------------------------------------------------------------ construction
  async function buildData() {
    const sel = store.state.selection;
    const e = estimate();
    if (e.count > MAX_USER_THEMES) throw new Error(`Trop de thèmes : ${e.count} (maximum ${MAX_USER_THEMES} en plus des 5 intégrés).`);
    if (e.images > Lwpk.MAX_WALLPAPERS) throw new Error(`Trop d'images : ${e.images} (maximum ${Lwpk.MAX_WALLPAPERS}).`);
    if (e.pluginCount > Lwpk.MAX_PLUGINS) throw new Error(`Trop de plugins : ${e.pluginCount} (maximum ${Lwpk.MAX_PLUGINS}).`);
    const entries = [];
    const names = new Set();
    for (const ref of sel.themes) {
      const t = store.themeByRef(ref);
      const values = Object.assign({}, t.values, { par_defaut: ref === sel.defaultTheme ? "oui" : "non" });
      let name = values.nom || t.name;
      for (let k = 2; names.has(name); k++) name = `${(values.nom || t.name).slice(0, 16)} ${k}`;
      names.add(name);
      values.nom = name;
      const theme = ThemeIni.normalize(values, name, t.name);
      const pixels = await store.themePixels(ref);
      entries.push({ theme, image: pixels, imageName: pixels ? (t.values.image || "image") : null });
    }
    const sections = [];
    if (entries.length) sections.push(["THEM", Lwpk.buildThemes(entries).bytes]);
    sections.push(["CONF", Lwpk.buildConf({ installed: sel.installed, enabled: sel.enabled, label: sel.label || "Mon LiteWorks" })]);
    if (sel.plugins.length) {
      const plugins = [];
      const ids = new Set();
      for (const ref of sel.plugins) {
        const p = store.pluginByRef(ref);
        const item = p.item;
        const r = LW.Plugins.compile(item.source || "");
        if (!r.ok) {
          const er = r.errors[0] || {};
          throw new Error(`Le plugin « ${p.name} » ne compile pas${er.line ? ` (ligne ${er.line})` : ""} : ${er.message || "erreur"}`);
        }
        let id = LW.slug(item.pid || item.id || p.name);
        for (let k = 2; ids.has(id); k++) id = `${id.slice(0, 13)}-${k}`;
        ids.add(id);
        plugins.push({
          id, name: p.name, description: item.description || "", tint: LW.hexToInt(item.tint || "#4FE3D0"),
          code: r.bytecode, icon: LW.Plugins.iconFrom(item.icon),
        });
      }
      sections.push(["PLUG", Lwpk.buildPlugins(plugins)]);
    }
    const decks = store.installedDecks();
    if (decks.length > Lwpk.MAX_DECKS) throw new Error(`Trop de paquets de fiches : ${decks.length} (maximum ${Lwpk.MAX_DECKS}).`);
    if (decks.length) sections.push(["FICH", Lwpk.buildDecks(decks)]);
    return Lwpk.buildPackage(sections);
  }

  // ------------------------------------------------------------ installation
  function log(line) {
    const el = $("#usb-log");
    el.hidden = false;
    const t = new Date().toLocaleTimeString("fr-FR");
    el.textContent += `[${t}] ${line}\n`;
    el.scrollTop = el.scrollHeight;
    console.log("[LiteWorks USB]", line);
  }
  function progress(f, label) {
    const p = $("#usb-progress");
    p.hidden = false;
    p.querySelector("div").style.width = `${Math.round(f * 100)}%`;
    p.querySelector("span").textContent = `${label || ""} ${Math.round(f * 100)} %`;
  }

  async function usbInstall() {
    if (busy) return;
    if (!NumworksUsb.Calculator.supported()) {
      LW.toast("WebUSB indisponible ici : utilisez Chrome ou Edge (PC ou Android), ou la méthode 2.", "bad");
      return;
    }
    if (!store.state.catalog.eadk) {
      LW.toast("eadk.o manquant : lancez « node scripts/build-web.js » sur un PC où nwlink 1.0.0 a déjà servi.", "bad");
      return;
    }
    busy = true;
    renderSize();
    $("#usb-log").textContent = "";
    let calc;
    try {
      // Choix de l'appareil d'abord (le navigateur exige un clic récent).
      calc = await NumworksUsb.Calculator.request(log);
      log("Préparation des données…");
      const [data, nwa, eadk] = await Promise.all([buildData(), fetchBytes("dist/liteworks.nwa"), fetchBytes("dist/eadk.o")]);
      log(`Données LiteWorks : ${LW.kb(data.length)}`);
      const infos = await calc.readInfos();
      // Vérifie la liaison avant toute écriture.
      calc.buildImage([{ nwa, externalData: data }], eadk);
      const ok = await LW.modal.confirm(
        "Remplacer les apps externes ?",
        `Calculatrice ${infos.model}, Epsilon ${infos.version || "?"}. Toutes les apps externes déjà installées vont être supprimées et remplacées par LiteWorks. Ne débranchez pas la calculatrice pendant l'écriture.`,
        "Installer", true);
      if (!ok) {
        log("Installation annulée.");
        await calc.dfu.close();
        return;
      }
      await calc.install([{ nwa, externalData: data }], eadk, progress);
      progress(1, "Terminé");
      log("Installation terminée. Sur la calculatrice : touche Accueil, puis LiteWorks.");
      LW.toast("LiteWorks est installé ✓", "ok");
    } catch (e) {
      if (e && e.name === "NotFoundError") {
        log("Aucune calculatrice choisie.");
      } else {
        log(`ERREUR : ${e.message || e}`);
        LW.toast(`Échec : ${e.message || e}`, "bad");
      }
      if (calc) await calc.dfu.close();
    } finally {
      busy = false;
      renderSize();
    }
  }

  function init() {
    LW.sortable($("#sel-themes"), (refs) => {
      store.state.selection.themes = refs;
      store.saveSelection();
    });
    LW.sortable($("#sel-plugins"), (refs) => {
      store.state.selection.plugins = refs;
      store.saveSelection();
    });
    $("#default-theme").addEventListener("change", (e) => {
      store.state.selection.defaultTheme = e.target.value;
      store.saveSelection();
    });
    $("#pack-label").addEventListener("change", (e) => {
      store.state.selection.label = e.target.value.trim();
      store.saveSelection();
    });
    $("#confirm-replace").addEventListener("change", renderSize);
    $("#usb-install").addEventListener("click", usbInstall);
    $("#download-data").addEventListener("click", async () => {
      try {
        const data = await buildData();
        LW.download(data, "liteworks-data.bin");
        LW.toast(`liteworks-data.bin : ${LW.kb(data.length)}`, "ok");
      } catch (e) {
        LW.toast(e.message, "bad");
      }
    });
    $("#copy-cmd").addEventListener("click", async () => {
      try {
        await navigator.clipboard.writeText($("#nwlink-cmd").textContent);
        LW.toast("Commande copiée", "ok");
      } catch (e) {
        LW.toast("Copie impossible : sélectionnez la commande à la main.", "bad");
      }
    });
    if (!store.state.catalog.app) $("#download-nwa").setAttribute("aria-disabled", "true");
    if (!NumworksUsb.Calculator.supported()) {
      $("#usb-install").title = "WebUSB indisponible dans ce navigateur";
    }
  }

  function show() {
    render();
    measureApp();
  }

  return { init, render, show, buildData };
})();
