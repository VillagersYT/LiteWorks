// Onglet « Bibliothèque » : thèmes, extensions intégrées, plugins.
"use strict";

LW.Library = (function () {
  const { h, $, store } = LW;
  let filter = "tous";

  const EXTENSIONS = [
    { name: "Horloge", color: "#F5A623", desc: "Grande horloge plein écran, styles et polices au choix.",
      icon: '<circle cx="16" cy="16" r="11"/><path d="M16 9v7l5 3"/>' },
    { name: "Snake", color: "#2ECC71", desc: "Le serpent classique : vitesse, murs, bonus doré, record.",
      icon: '<path d="M6 22c3-8 7-8 10-4s7 4 10-4"/><circle cx="26" cy="9" r="1.5"/>' },
    { name: "Chronomètre", color: "#3B82F6", desc: "Chronomètre au centième, tours.",
      icon: '<circle cx="16" cy="18" r="10"/><path d="M16 18v-5M13 4h6M16 4v4"/>' },
    { name: "Minuteur", color: "#A855F7", desc: "Minuteur avec alerte à la fin.",
      icon: '<path d="M9 4h14M9 28h14M10 4c0 7 12 9 12 12s-12 5-12 12M22 4c0 7-12 9-12 12s12 5 12 12"/>' },
    { name: "Compte à rebours", color: "#EF4444", desc: "Jours restants jusqu'à une date.",
      icon: '<rect x="5" y="7" width="22" height="20" rx="3"/><path d="M5 13h22M11 4v6M21 4v6M12 20h8"/>' },
    { name: "Maths", color: "#8B5CF6", desc: "Calcul littéral, équations, second degré, fractions, pourcentages, pas à pas.",
      icon: '<path d="M4 17l3 0 3 9 6-20h12"/><path d="M18 14l7 8M25 14l-7 8"/>' },
    { name: "Échecs", color: "#B07A3C", desc: "Échecs complets : contre l'ordi (10 niveaux), à deux, ordi contre ordi, pendule, indices.",
      icon: '<path d="M11 27h12M12 23h10M13 23l1-8h6l1 8M12 15h10M14 15v-3h6v3M17 12V5M14 8h6"/>' },
    { name: "Puissance 4", color: "#2563EB", desc: "Contre l'ordi (5 niveaux) ou à deux.",
      icon: '<rect x="4" y="7" width="24" height="19" rx="3"/><circle cx="10" cy="20" r="2.5"/><circle cx="16" cy="20" r="2.5"/><circle cx="16" cy="14" r="2.5"/><circle cx="22" cy="20" r="2.5"/>' },
    { name: "2048", color: "#EDC22E", desc: "Fusionnez les tuiles : 3x3, 4x4 ou 5x5, annulation.",
      icon: '<rect x="5" y="5" width="10" height="10" rx="2"/><rect x="17" y="5" width="10" height="10" rx="2"/><rect x="5" y="17" width="10" height="10" rx="2"/><rect x="17" y="17" width="10" height="10" rx="2"/>' },
    { name: "Démineur", color: "#64748B", desc: "Trois niveaux, premier coup sûr, meilleurs temps.",
      icon: '<circle cx="16" cy="17" r="7"/><path d="M16 6v4M16 24v4M5 17h4M23 17h4M8 9l3 3M24 9l-3 3"/>' },
    { name: "Sudoku", color: "#7C3AED", desc: "Grilles générées, 3 niveaux, notes, indice.",
      icon: '<rect x="5" y="5" width="22" height="22" rx="2"/><path d="M12.3 5v22M19.6 5v22M5 12.3h22M5 19.6h22"/>' },
    { name: "Morpion", color: "#6366F1", desc: "Contre l'ordi (3 niveaux) ou à deux.",
      icon: '<path d="M12 5v22M20 5v22M5 12h22M5 20h22"/>' },
    { name: "Blocs", color: "#0EA5E9", desc: "Rangez les pièces en lignes, pièce fantôme, niveaux.",
      icon: '<path d="M6 6h12v6H6zM12 12h6v6h-6zM14 20h12v6H14z"/>' },
    { name: "Casse-briques", color: "#F97316", desc: "Niveaux variés, bonus, record.",
      icon: '<path d="M5 6h22v5H5zM11 26h10"/><circle cx="17" cy="18" r="2"/>' },
    { name: "Pong", color: "#22C55E", desc: "Contre l'ordi ou à deux.",
      icon: '<path d="M6 9v8M26 15v8"/><circle cx="17" cy="14" r="2"/>' },
    { name: "Envol", color: "#38BDF8", desc: "Un bouton, des colonnes à franchir.",
      icon: '<circle cx="12" cy="16" r="5"/><path d="M23 4v8M23 20v8"/>' },
    { name: "Esquive", color: "#EF4444", desc: "Trois voies, des obstacles, ça accélère.",
      icon: '<path d="M8 4v24M24 4v24M16 6v4M16 14v4M16 22v4"/>' },
    { name: "Solitaire", color: "#16A34A", desc: "Klondike, tirage 1 ou 3.",
      icon: '<rect x="6" y="6" width="14" height="20" rx="2"/><rect x="12" y="4" width="14" height="20" rx="2"/>' },
    { name: "Dames", color: "#B45309", desc: "Règles internationales, 10x10 ou 8x8, contre l'ordi ou à deux.",
      icon: '<circle cx="12" cy="20" r="5"/><circle cx="20" cy="12" r="5"/>' },
    { name: "Bataille navale", color: "#1D4ED8", desc: "Coulez la flotte de l'ordi (3 niveaux).",
      icon: '<path d="M5 18h22l-3 6H8zM12 18v-6h7v6M16 12V7"/>' },
    { name: "Reversi", color: "#059669", desc: "Retournez les pions : contre l'ordi (3 niveaux) ou à deux, coups possibles affichés.",
      icon: '<rect x="5" y="5" width="22" height="22" rx="3"/><circle cx="12" cy="12" r="4"/><circle cx="20" cy="20" r="4"/>' },
    { name: "Code secret", color: "#DB2777", desc: "Trouvez la combinaison de 4 couleurs en 10 essais, 3 difficultés.",
      icon: '<circle cx="8" cy="16" r="3"/><circle cx="16" cy="16" r="3"/><circle cx="24" cy="16" r="3"/><path d="M6 24h20"/>' },
    { name: "Taquin", color: "#CA8A04", desc: "Tuiles glissantes 3x3, 4x4 ou 5x5, coups et temps records.",
      icon: '<rect x="5" y="5" width="10" height="10" rx="2"/><rect x="17" y="5" width="10" height="10" rx="2"/><rect x="5" y="17" width="10" height="10" rx="2"/>' },
    { name: "Pendu", color: "#0891B2", desc: "Devinez le mot avant que le dessin soit fini, plus de 300 mots.",
      icon: '<path d="M6 27h12M10 27V5h10v4"/><circle cx="20" cy="12" r="3"/><path d="M20 15v6M17 18h6"/>' },
    { name: "Mémoire", color: "#9333EA", desc: "Retrouvez les paires : 4x4, 4x5 ou 6x6, meilleurs temps.",
      icon: '<rect x="5" y="7" width="10" height="14" rx="2"/><rect x="17" y="11" width="10" height="14" rx="2"/>' },
    { name: "Astéro", color: "#E11D48", desc: "Pilotez le vaisseau, brisez les astéroïdes, vagues et record.",
      icon: '<path d="M16 5l6 18-6-4-6 4z"/><circle cx="26" cy="8" r="3"/>' },
    { name: "Python", color: "#3776AB", desc: "Console Python (LiteScript) : variables, fonctions, help(), catalogue.",
      icon: '<rect x="4" y="7" width="24" height="18" rx="3"/><path d="M9 13l4 3-4 3M15 20h7"/>' },
    { name: "Bloc-notes", color: "#F59E0B", desc: "Notes et listes, accents et symboles, enregistrées sur la calculatrice.",
      icon: '<rect x="7" y="5" width="16" height="22" rx="2"/><path d="M11 11h8M11 15h8M11 19h5M26 9l-6 12"/>' },
    { name: "Fiches", color: "#8B5CF6", desc: "Révision par cartes question / réponse, répétition espacée (Bloc-notes ou onglet Fiches).",
      icon: '<rect x="8" y="6" width="18" height="13" rx="2"/><rect x="5" y="12" width="18" height="13" rx="2"/><path d="M12 16a2 2 0 1 1 2 2v1M14 22v.5"/>' },
    { name: "Convertisseur", color: "#14B8A6", desc: "Unités : longueurs, aires, volumes, masses, durées, vitesses, températures, énergie, préfixes...",
      icon: '<path d="M6 11h18l-4-4M26 21H8l4 4"/>' },
  ];

  function themeCard(ref, index) {
    const t = store.themeByRef(ref);
    const selected = store.isSelected("themes", ref);
    const thumb = h("div.thumb", { onclick: () => details(ref), title: "Voir l'aperçu" });
    const badges = h("div.badges");
    if (t.personal) badges.append(h("span.badge.personal", { text: "image personnelle — ne pas partager" }));
    if (t.kind === "user") badges.append(h("span.badge.mine", { text: "ma création" }));
    thumb.append(badges, h("span.check-mark", { text: "✓" }));
    fillThumb(thumb, ref, t);
    const addBtn = h("button.btn.small" + (selected ? ".added" : ".primary"), {
      text: selected ? "✓ Ajouté" : "+ Ajouter",
      onclick: async (e) => {
        e.stopPropagation();
        const on = await store.toggle("themes", ref);
        LW.toast(on ? `« ${t.name} » ajouté à Mon LiteWorks` : `« ${t.name} » retiré`, on ? "ok" : "");
      },
    });
    const credits = creditsOf(t);
    const work = credits.oeuvre ? `${credits.oeuvre}${credits.annee ? ` (${credits.annee})` : ""}` : "";
    const meta = t.kind === "lib" ? (work || (t.item.author ? `par ${t.item.author}` : t.item.description || "Bibliothèque")) : (work || "Créé dans ce navigateur");
    return h("div.card" + (selected ? ".selected" : ""), { "data-ref": ref, "data-kind": "themes", style: { animationDelay: `${Math.min(index, 12) * 35}ms` } }, [
      thumb,
      h("div.body", null, [
        h("div.title", null, [h("span.dot", { style: { background: t.values.accent || "#fff", color: t.values.accent || "#fff" } }), t.name]),
        h("div.meta", { text: meta, title: credits.studio ? `${work} — ${credits.studio}` : null }),
        creditLink(credits),
        h("div.actions", null, [addBtn, h("button.btn.small.ghost", { text: "Aperçu", onclick: () => details(ref) })]),
        downloadButton(ref, true),
      ]),
    ]);
  }

  // Crédits de l'image : clés oeuvre, annee, studio, source, lien du theme.ini.
  function creditsOf(t) {
    const v = t.values || {};
    const c = {};
    for (const k of LiteworksFile.CREDIT_KEYS) if (v[k]) c[k] = String(v[k]);
    return c;
  }
  function safeUrl(u) {
    return /^https?:\/\//i.test(u || "") ? u : null;
  }
  function creditLink(c) {
    if (!c.source && !c.lien) return null;
    const label = `Image : ${c.source || "source"}`;
    const url = safeUrl(c.lien);
    return h("div.credit", null, url
      ? h("a", { href: url, target: "_blank", rel: "noopener noreferrer", text: label, title: `Fiche de l'œuvre sur ${c.source || "le site source"}`, onclick: (e) => e.stopPropagation() })
      : label);
  }

  // « Télécharger (.liteworks) » : fichier précalculé (bibliothèque) ou fait à la volée (créations).
  function downloadButton(ref, compact) {
    const t = store.themeByRef(ref);
    const label = "⤓ Télécharger (.liteworks)";
    const title = "Télécharger (.liteworks) : le thème et son image dans un seul fichier, à partager ou importer";
    if (t.kind === "lib") {
      if (!t.item.download) return null;
      return h("a.btn.small.ghost" + (compact ? ".dl" : ""), { href: t.item.download, download: `${t.id}.liteworks`, text: label, title, "aria-label": "Télécharger (.liteworks)", onclick: (e) => e.stopPropagation() });
    }
    return h("button.btn.small.ghost" + (compact ? ".dl" : ""), {
      text: label, title, "aria-label": "Télécharger (.liteworks)",
      onclick: async (e) => {
        e.stopPropagation();
        try {
          await LW.Share.exportUserTheme(t.item);
        } catch (err) {
          LW.toast(`Export impossible : ${err.message}`, "bad");
        }
      },
    });
  }

  async function fillThumb(thumb, ref, t) {
    const img = t.kind === "lib" && t.item.image ? h("img", { src: t.item.image, alt: "", loading: "lazy" }) : null;
    if (img) thumb.prepend(img);
    try {
      const pixels = await store.themePixels(ref);
      const c = LW.Preview.thumbnail({ values: t.values, pixels });
      if (img) img.replaceWith(c);
      else thumb.prepend(c);
    } catch (e) {
      if (!img) thumb.prepend(h("div.empty", { text: e.message }));
    }
  }

  async function details(ref) {
    const t = store.themeByRef(ref);
    if (!t) return;
    const canvas = h("canvas", { width: 320, height: 240 });
    let pixels = null;
    let view = "accueil";
    const draw = () => LW.Preview.render(canvas, { values: t.values, pixels }, view, { exact: true });
    const seg = h("div.seg", null, ["accueil", "liste", "horloge"].map((v, i) =>
      h("button" + (i === 0 ? ".active" : ""), {
        text: ["Accueil", "Paramètres", "Horloge"][i],
        onclick: (e) => {
          LW.$$("button", seg).forEach((b) => b.classList.toggle("active", b === e.target));
          view = v;
          draw();
        },
      })));
    const selected = () => store.isSelected("themes", ref);
    const addBtn = h("button.btn", {
      onclick: async () => {
        await store.toggle("themes", ref);
        sync();
      },
    });
    const sync = () => {
      addBtn.className = "btn " + (selected() ? "added" : "primary");
      addBtn.textContent = selected() ? "✓ Dans Mon LiteWorks (retirer)" : "+ Ajouter à Mon LiteWorks";
    };
    sync();
    const keys = ["fond_haut", "fond_bas", "accent", "surface", "texte", "texte_secondaire", "verre_teinte"];
    const actions = [addBtn];
    if (t.kind === "user") {
      actions.push(h("button.btn", { text: "Modifier", onclick: () => { LW.modal.close(); LW.Creator.edit(t.item); } }));
      actions.push(h("button.btn.ghost.danger", {
        text: "Supprimer",
        onclick: async () => {
          if (await LW.modal.confirm("Supprimer ce thème ?", `« ${t.name} » sera effacé de ce navigateur.`, "Supprimer", true)) {
            await store.deleteTheme(t.id);
            LW.toast("Thème supprimé");
          }
        },
      }));
    } else {
      actions.push(h("button.btn", {
        text: "Personnaliser",
        title: "Créer une copie modifiable dans le créateur",
        onclick: async () => {
          LW.modal.close();
          LW.Creator.fromLibrary(t, await store.themePixels(ref));
        },
      }));
    }
    const dl = downloadButton(ref, false);
    if (dl) actions.push(dl);
    const credits = creditsOf(t);
    const creditBox = credits.oeuvre || credits.source ? h("div.credits-box", null, [
      credits.oeuvre ? h("div", null, [h("b", { text: credits.oeuvre }), credits.annee ? ` (${credits.annee})` : "", credits.studio ? ` — ${credits.studio}` : ""]) : null,
      creditLink(credits),
    ]) : null;
    LW.modal.open(h("div.detail", null, [
      h("div", null, [h("div.calc", null, [h("div.calc-screen", null, canvas), h("div.calc-brand", { text: "NumWorks · LiteWorks" })]), seg]),
      h("div", null, [
        h("h2#modal-title", { text: t.name }),
        t.personal ? h("div.warning-box.personal", { html: "<b>Image personnelle</b> : œuvre protégée, pour un usage privé uniquement. Ne partagez ni le thème ni le fichier de données qui le contient." }) : null,
        creditBox,
        t.kind === "lib" && t.item.author ? h("p.muted", { text: `Auteur : ${t.item.author}` }) : null,
        t.kind === "lib" && t.item.description ? h("p", { text: t.item.description }) : null,
        h("div.swatches", null, keys.filter((k) => t.values[k]).map((k) => h("i", { style: { background: t.values[k] }, title: `${k} ${t.values[k]}` }))),
        h("p.muted.tiny", { text: `Voile ${t.values.voile || 0} % · flou ${t.values.flou ?? 3} · verre ${t.values.verre_opacite ?? 55} % · police ${t.values.police || "lisse"}` }),
        h("div.btn-row", null, actions),
      ]),
    ]));
    draw();
    try {
      pixels = await store.themePixels(ref);
      draw();
    } catch (e) {
      LW.toast(e.message, "bad");
    }
  }

  function extCard(ext, bit) {
    const sel = store.state.selection;
    const installed = !!(sel.installed & (1 << bit));
    const enabled = !!(sel.enabled & (1 << bit));
    const sw = (checked, disabled, onchange) => h("label.switch", null, [h("input", { type: "checkbox", checked, disabled, onchange }), h("span")]);
    return h("div.card.ext-card" + (installed ? ".selected" : ""), null, [
      h("span.check-mark", { text: "✓" }),
      h("div.ext-icon", { style: { background: ext.color, color: ext.color }, html: `<svg viewBox="0 0 32 32">${ext.icon}</svg>` }),
      h("div.title", { text: ext.name }),
      h("div.meta", { text: ext.desc }),
      h("div.toggle-row", null, ["Installée", sw(installed, false, async (e) => {
        sel.installed = e.target.checked ? sel.installed | (1 << bit) : sel.installed & ~(1 << bit);
        await store.saveSelection();
      })]),
      h("div.toggle-row", null, ["Activée par défaut", sw(enabled && installed, !installed, async (e) => {
        sel.enabled = e.target.checked ? sel.enabled | (1 << bit) : sel.enabled & ~(1 << bit);
        await store.saveSelection();
      })]),
    ]);
  }

  function pluginCard(ref, index) {
    const p = store.pluginByRef(ref);
    const selected = store.isSelected("plugins", ref);
    const item = p.item;
    const tile = h("canvas", { width: 64, height: 64, style: { width: "56px", height: "56px", borderRadius: "16px" } });
    LW.Plugins.drawTile(tile, LW.Plugins.iconFrom(item.icon), item.tint || "#4FE3D0");
    return h("div.card.ext-card" + (selected ? ".selected" : ""), { "data-ref": ref, "data-kind": "plugins", style: { animationDelay: `${Math.min(index, 12) * 35}ms` } }, [
      h("span.check-mark", { text: "✓" }),
      tile,
      h("div.title", null, [p.name, p.kind === "user" ? h("span.badge.mine", { text: "brouillon" }) : null]),
      h("div.meta", { text: item.description || (p.kind === "cat" ? "Exemple" : "Plugin perso") }),
      h("div.actions", null, [
        h("button.btn.small" + (selected ? ".added" : ".primary"), {
          text: selected ? "✓ Ajouté" : "+ Ajouter",
          onclick: async () => {
            const on = await store.toggle("plugins", ref);
            LW.toast(on ? `Plugin « ${p.name} » ajouté` : `Plugin « ${p.name} » retiré`, on ? "ok" : "");
          },
        }),
        h("button.btn.small.ghost", {
          text: p.kind === "user" ? "Modifier" : "Voir le code",
          onclick: () => (p.kind === "user" ? LW.Plugins.open(p.id) : LW.Plugins.fromCatalog(item)),
        }),
      ]),
      p.kind === "cat"
        ? (item.download ? h("a.btn.small.ghost.dl", { href: item.download, download: `${item.id}.liteworks`, text: "⤓ Télécharger (.liteworks)", title: "Le plugin (code, icône, nom, couleur) dans un seul fichier, à partager ou importer" }) : null)
        : h("button.btn.small.ghost.dl", { text: "⤓ Télécharger (.liteworks)", title: "Le plugin dans un seul fichier, à partager ou importer", onclick: () => LW.Share.exportPlugin(item) }),
    ]);
  }

  // Mise à jour légère (sélection seulement) quand la liste n'a pas changé.
  let signature = "";
  function updateSelection() {
    LW.$$("#tab-bibliotheque .card[data-ref]").forEach((card) => {
      const on = store.isSelected(card.dataset.kind, card.dataset.ref);
      card.classList.toggle("selected", on);
      const btn = card.querySelector(".actions .btn");
      btn.className = "btn small " + (on ? "added" : "primary");
      btn.textContent = on ? "✓ Ajouté" : "+ Ajouter";
    });
    $("#ext-grid").replaceChildren(...EXTENSIONS.map(extCard));
  }

  function render() {
    const st = store.state;
    const sig = [filter, st.catalog.themes.map((t) => t.id).join(), st.catalog.plugins.length,
      st.userThemes.map((t) => t.id + t.updated).join(), st.drafts.map((d) => d.id + d.updated).join()].join("|");
    if (sig === signature) return updateSelection();
    signature = sig;
    const warnings = $("#catalog-warnings");
    warnings.replaceChildren(...(st.catalog.warnings || []).map((w) => h("div.warning-box", { text: w })));

    const grid = $("#themes-grid");
    const refs = [];
    if (filter !== "miens") st.catalog.themes.forEach((t) => refs.push(`lib:${t.id}`));
    if (filter !== "bibliotheque") st.userThemes.forEach((t) => refs.push(`user:${t.id}`));
    grid.replaceChildren(...refs.map(themeCard));
    if (!refs.length) {
      grid.append(h("div.empty", null, [
        filter === "miens" ? "Aucune création pour l'instant. " : "La bibliothèque est vide pour l'instant. ",
        h("a", { href: "#createur", text: "Créer un thème à partir d'une image →" }),
      ]));
    }

    $("#ext-grid").replaceChildren(...EXTENSIONS.map(extCard));

    const prefs = [...st.catalog.plugins.map((p) => `cat:${p.id}`), ...st.drafts.map((p) => `user:${p.id}`)];
    $("#plugins-grid").replaceChildren(...prefs.map(pluginCard));
    if (!prefs.length) {
      $("#plugins-grid").append(h("div.empty", null, ["Aucun plugin pour l'instant. ", h("a", { href: "#plugins", text: "Écrire un plugin →" })]));
    }
  }

  function init() {
    LW.$$(".filters .chip").forEach((chip) =>
      chip.addEventListener("click", () => {
        filter = chip.dataset.filter;
        LW.$$(".filters .chip").forEach((c) => c.classList.toggle("active", c === chip));
        render();
      }));
  }

  return { init, render, details, EXTENSIONS };
})();
