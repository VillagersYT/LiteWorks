// Démarrage du site : onglets, chargement des données.
"use strict";

(async function () {
  const { $, $$, store } = LW;
  const TABS = ["bibliotheque", "createur", "plugins", "fiches", "installer"];
  let current = null;

  function showTab() {
    const name = (location.hash || "#bibliotheque").slice(1);
    const tab = TABS.includes(name) ? name : "bibliotheque";
    if (tab === current) return;
    current = tab;
    for (const t of TABS) $(`#tab-${t}`).hidden = t !== tab;
    $$(".tabs a").forEach((a) => a.classList.toggle("active", a.dataset.tab === tab));
    if (tab === "bibliotheque") LW.Library.render();
    if (tab === "createur") LW.Creator.show();
    if (tab === "plugins") LW.Plugins.show();
    if (tab === "fiches") LW.Decks.show();
    if (tab === "installer") LW.Install.show();
    window.scrollTo({ top: 0, behavior: "instant" in window ? "instant" : "auto" });
  }

  function refresh() {
    const sel = store.state.selection;
    $("#selection-count").textContent = sel.themes.length + sel.plugins.length + store.installedDecks().length;
    if (current === "bibliotheque") LW.Library.render();
    if (current === "installer") LW.Install.render();
    if (current === "plugins") LW.Plugins.renderDrafts();
    if (current === "createur") LW.Creator.renderMine();
    if (current === "fiches") LW.Decks.renderList();
  }

  $("#modal-close").addEventListener("click", () => {
    LW.modal.close();
    if (LW.modal.onclose) LW.modal.onclose();
    LW.modal.onclose = null;
  });
  $("#modal").addEventListener("click", (e) => {
    if (e.target.id === "modal") $("#modal-close").click();
  });
  document.addEventListener("keydown", (e) => {
    if (e.key === "Escape" && !$("#modal").hidden) $("#modal-close").click();
  });

  await store.load();
  if (window.LiteScriptMissing || !window.LiteScript) {
    store.state.catalog.warnings = (store.state.catalog.warnings || []).concat(
      "Le compilateur LiteScript n'est pas encore disponible : les plugins ne peuvent pas être compilés pour l'instant.");
  }
  LW.Library.init();
  LW.Creator.init();
  LW.Plugins.init();
  LW.Decks.init();
  LW.Install.init();
  LW.Share.init();
  store.on(refresh);
  window.addEventListener("hashchange", showTab);
  showTab();
  refresh();
})();
