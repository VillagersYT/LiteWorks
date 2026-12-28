// Onglet « Fiches » : paquets de cartes question / réponse (texte, une carte
// par ligne), gardés dans ce navigateur et installés avec Mon LiteWorks
// (section FICH des données externes, lue par l'app Fiches).
"use strict";

LW.Decks = (function () {
  const { $, h, store } = LW;
  let cur = null;

  const EXAMPLE = "Capitale de l'Italie ? Rome\nH2O = eau\n1789 : Révolution française\nQui a écrit Les Misérables ?\nVictor Hugo";

  function init() {
    $("#deck-new").addEventListener("click", () => newDeck());
    $("#deck-save").addEventListener("click", () => save(false));
    $("#deck-delete").addEventListener("click", remove);
    $("#deck-export").addEventListener("click", exportText);
    $("#deck-input").addEventListener("change", (e) => {
      importFiles(Array.from(e.target.files || []));
      e.target.value = "";
    });
    $("#deck-name").addEventListener("input", touched);
    $("#deck-text").addEventListener("input", touched);
    $("#deck-install").addEventListener("change", () => {
      touched();
      if (cur && cur.stored) save(true);
    });
  }

  function show() {
    if (!cur) {
      if (store.state.decks.length) open(store.state.decks[0].id);
      else newDeck({ name: "Exemple", text: EXAMPLE });
    }
    renderList();
    renderPreview();
  }

  function readForm() {
    cur.name = $("#deck-name").value.trim();
    cur.text = $("#deck-text").value;
    cur.install = $("#deck-install").checked;
  }

  function fillForm() {
    $("#deck-name").value = cur.name || "";
    $("#deck-text").value = cur.text || "";
    $("#deck-install").checked = cur.install !== false;
    renderPreview();
    renderList();
  }

  const autosave = LW.debounce(() => cur && cur.stored && save(true), 1000);
  function touched() {
    if (!cur) return;
    readForm();
    renderPreview();
    autosave();
  }

  async function save(silent) {
    readForm();
    if (!cur.name) cur.name = "Sans nom";
    try {
      const { stored, ...deck } = cur;
      await store.saveDeck(deck);
      cur.stored = true;
      if (!silent) LW.toast(`Paquet « ${cur.name} » enregistré`, "ok");
    } catch (e) {
      LW.toast(`Enregistrement impossible : ${e.message}`, "bad");
    }
    renderList();
  }

  function newDeck(from = {}) {
    cur = { id: LW.uid("d"), name: from.name || "Nouveau paquet", text: from.text || "", install: true, stored: false };
    fillForm();
    $("#deck-text").focus();
  }

  function open(id) {
    const d = store.state.decks.find((x) => x.id === id);
    if (!d) return;
    cur = { ...d, stored: true };
    fillForm();
  }

  async function remove() {
    if (!cur) return;
    if (cur.stored) {
      const ok = await LW.modal.confirm("Supprimer ce paquet ?", `« ${cur.name || "Sans nom"} » sera supprimé de ce navigateur.`, "Supprimer", true);
      if (!ok) return;
      await store.deleteDeck(cur.id);
    }
    cur = null;
    show();
  }

  function exportText() {
    if (!cur) return;
    readForm();
    LW.download(new TextEncoder().encode(cur.text), `${LW.slug(cur.name || "fiches", 40)}.txt`, "text/plain");
  }

  async function importFiles(files) {
    let last = null;
    for (const f of files) {
      const text = await LW.readText(f);
      const deck = { id: LW.uid("d"), name: f.name.replace(/\.[^.]+$/, "").slice(0, 23), text, install: true };
      await store.saveDeck(deck);
      last = deck;
      LW.toast(`« ${deck.name} » importé : ${Lwpk.parseCards(text).length} carte(s)`, "ok");
    }
    if (last) open(last.id);
  }

  function renderList() {
    const list = $("#decks-list");
    if (!list) return;
    const items = store.state.decks.map((d) => {
      const n = Lwpk.parseCards(d.text).length;
      return h("div.mini-item" + (cur && cur.id === d.id ? ".current" : ""), { onclick: () => open(d.id) }, [
        h("div.grow", null, [
          h("b", { text: d.name || "Sans nom" }),
          h("small", { text: `${n} carte${n > 1 ? "s" : ""}${d.install === false ? " · non installé" : ""}` }),
        ]),
      ]);
    });
    list.replaceChildren(...(items.length ? items : [h("p.muted.tiny", { text: "Aucun paquet enregistré." })]));
  }

  function renderPreview() {
    if (!cur) return;
    const cards = Lwpk.parseCards(cur.text);
    const status = $("#deck-status");
    const tooLong = cards.find((c) => new TextEncoder().encode(c.q).length > 400 || new TextEncoder().encode(c.a).length > 400);
    if (cards.length > Lwpk.MAX_CARDS) {
      status.textContent = `${cards.length} cartes : maximum ${Lwpk.MAX_CARDS} par paquet`;
      status.className = "status bad";
    } else if (tooLong) {
      status.textContent = `Carte trop longue : « ${tooLong.q.slice(0, 30)}… » (400 octets au plus)`;
      status.className = "status bad";
    } else {
      status.textContent = cards.length ? `${cards.length} carte${cards.length > 1 ? "s" : ""}` : "Aucune carte reconnue";
      status.className = "status" + (cards.length ? " ok" : "");
    }
    $("#deck-preview").replaceChildren(...cards.slice(0, 60).map((c) => h("li", null, [h("b", { text: c.q }), h("span", { text: c.a })])),
      ...(cards.length > 60 ? [h("li.muted", { text: `… et ${cards.length - 60} autres` })] : []));
  }

  return { init, show, renderList };
})();
