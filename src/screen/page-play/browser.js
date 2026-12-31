/* The sound browser and Save sound (docs/design/screen.md, "The sound browser"). The page draws them; what
   they list and do is the synth's: the link's topic browser (the tab, the search, the filter lists with their rows,
   the sounds listed with their marks, stars and kinds, the sound loaded, the audition) and its actions, made in C++
   from the panel browser's own code (SoundCatalog), so the filters, the search, the arrow keys, the typing to jump
   and the save's Replace step all happen there. Opened by a click on the sound's name, over the views; the top card
   stays live above it. Its scripts run in the head, so it starts once the document is there (Link.ready), as the
   page's other scripts. */
Link.ready.then(() => {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const make = (tag, cls, text) => {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const act = (name, args) => Link.action(name, args || {});
  const STAR = "\u2605", PLAY = "\u25B6", STOP = "\u25A0";

  // ---- the browser ----------------------------------------------------------------------------------------------------
  const search = $("browserSearch"), rowsEl = $("browserRows");
  let state = { open: false }, stop = null, typingSearch = false, shownLoaded = null;
  let renameTaken = false; // the row's Rename: the name typed is in use, Enter replaces

  // args { id }: a Sample or Grain card's sample setting, the browser that card's on Samples (D442); open already, it
  // becomes that card's
  function open(args) {
    if (stop && !args) return;
    box.show(true);
    Link.act("browser.open", args || {}, "Sound browser").then(() => { if (!stop) stop = Link.subscribe("browser", draw); });
  }
  function closed() {
    if (stop) { stop(); stop = null; }
    box.show(false);
    state = { open: false };
    shownLoaded = null;
  }
  const close = () => act("browser.close").then(closed);
  // its head, ×, Escape and place over the views (shared/box.js); Escape ends an audition first, else closes
  const box = Box.wire($("browser"), { close, escape: () => act("browser.escape").then((r) => { if (r && r.closed) closed(); }) });

  function draw(s) {
    if (!s || !s.open) { closed(); return; }
    state = s;
    for (const b of $("browserTabs").children) b.toggleAttribute("chosen", b.dataset.tab === s.tab);
    const into = s.into === "A" ? "0" : s.into === "B" ? "1" : "-1";
    for (const b of $("browserInto").children) b.toggleAttribute("chosen", b.dataset.layer === into);
    if (!typingSearch) search.value = s.search || "";
    // the Samples tab (the panel browser's): its own search words, "Into" A or B, the For words naming the slot a
    // click fills, Add files under the list while Source is Your files; Clear layer the layer the foot names
    const samples = s.tab === "samples";
    $("browser").toggleAttribute("data-samples", samples);
    search.placeholder = samples ? "Search samples" : "Search by name";
    $("browserIntoWords").textContent = samples ? "Into" : "Load into";
    $("browserFor").textContent = s.for || "";
    $("browserFor").setAttribute("hint", s.forHint || s.for || "");
    $("browserAddFiles").hidden = !s.addFiles;
    // a card's browser (s.card, "A G1"): no Load into and no Clear, its own Undo (the old panel browser's)
    $("browserInto").hidden = $("browserIntoWords").hidden = !!s.card;
    const clear = $("browserClear");
    clear.hidden = !s.clearLayer;
    clear.textContent = "Clear layer " + (s.clearLayer || "A");
    clear.setAttribute("hint", "Clear layer " + (s.clearLayer || "A") + ": empties it, Ctrl+Z takes it back");
    // Preview, at the foot's left: a sound picked here or with ‹ › plays a phrase (D716); not the Samples tab's
    const preview = $("browserPreview");
    preview.hidden = samples;
    if (preview.hasAttribute("on") !== !!s.preview) { preview.toggleAttribute("on", !!s.preview); preview.render(); }
    preview.setAttribute("hint", s.preview ? "Preview: on \u00B7 a sound you pick plays a short phrase \u00B7 click: off"
                                           : "Preview: off \u00B7 click: on, a sound you pick plays a short phrase");
    // the foot's right: the locks a load keeps, Undo while there is one (the edit a load replaced, a card's sample)
    const locks = $("browserLocks"), undo = $("browserUndo");
    locks.hidden = !s.locks;
    locks.textContent = s.locks || "";
    locks.setAttribute("hint", (s.locks || "") + " \u00B7 a load keeps their values");
    undo.hidden = !s.undo;
    undo.textContent = s.undo || "";
    undo.setAttribute("hint", (s.undo || "") + " \u00B7 click");
    drawFilters(s.filters || []);
    // nothing to list: My sounds with none saved (s.empty, its Show folder), else a search or filters that match none
    const none = !s.empty && !(s.rows || []).length, what = samples ? "samples" : "sounds";
    $("browserEmptyWords").textContent = s.empty ? "No saved sounds yet"
      : s.search ? `No ${what} match \u201C${s.search}\u201D` : `No ${what} match these filters`;
    $("browserShowFolder").hidden = !s.empty;
    $("browserEmpty").hidden = !s.empty && !none;
    rowsEl.hidden = !!s.empty || none;
    drawRows(s);
  }

  function drawFilters(filters) {
    const place = $("browserFilters");
    place.replaceChildren(...filters.map((f) => {
      const list = make("cs-list", "browser-filter");
      list.dataset.key = f.key;
      const head = make("div", "box-label", f.name);
      const item = (words, value) => {
        const i = make("cs-item", "", words);
        i.toggleAttribute("chosen", (f.chosen || "") === value);
        i.addEventListener("click", () => act("browser.filter", { key: f.key, value }));
        return i;
      };
      if (f.all) list.append(item(f.all, "")); // the Samples tab's Source has no All row
      list.append(...f.values.map((v) => item(v, v)));
      const column = make("div", "browser-column");
      column.append(head, list);
      return column;
    }));
  }

  function drawRows(s) {
    const ask = s.ask || null;
    // a Rename being typed keeps its field (the topic comes again while it is open)
    const typing = rowsEl.querySelector("input.row-rename");
    if (!ask || ask.what !== "rename") renameTaken = false;
    rowsEl.replaceChildren(...(s.rows || []).map((r, at) => {
      const row = make("cs-item", "browser-row");
      row.dataset.id = r.id;
      row.setAttribute("part", "browser.row." + (at + 1)); // the MCP's name, the list's order as shown
      if (r.marks) row.setAttribute("mark", r.marks); // the layers that have it: the kit list's mark, "A", "B", "AB"
      row.toggleAttribute("chosen", r.id === s.loaded);
      row.toggleAttribute("auditioning", r.id === s.auditioning);
      row.toggleAttribute("missing", !!r.missing);
      row.setAttribute("hint", r.missing ? r.name + ": " + r.missing + " is not installed"
                                : s.tab === "samples" ? r.name + " · click: " + (s.for ? s.for.replace(/^For /, "into ") : "into the layer") + " · double-click: and close · right-click: menu"
                                : r.name + " · click: load · double-click: load and close · right-click: menu");
      if (ask && ask.what === "delete" && ask.id === r.id) { row.append(...deleteAsk(ask)); return row; }
      const play = make("span", "row-play", s.playing === r.id ? STOP : PLAY);
      play.setAttribute("hint", s.playing === r.id ? "Stop" : "Audition: hear it with its kind's phrase, the sound loaded stays");
      play.addEventListener("click", (ev) => { ev.stopPropagation(); act("sound.audition", { id: r.id }); });
      const name = make("span", "row-name", r.name);
      if (ask && ask.what === "rename" && ask.id === r.id) {
        name.textContent = "";
        name.append(typing && Number(typing.dataset.id) === r.id ? typing : renameField(ask));
        if (renameTaken) name.append(make("span", "box-warn", "Name already in use · Enter: replace"));
      }
      const pills = make("span", "row-pills");
      for (const p of r.pills || []) pills.append(make("span", "cs-pill-tag", p));
      const stars = make("span", "row-stars");
      for (let k = 1; k <= 5; k++) {
        const star = make("span", k <= r.stars ? "lit" : "", STAR);
        star.setAttribute("hint", "Rate " + k + (k === 1 ? " star" : " stars") + (k === r.stars ? " · again: none" : ""));
        star.addEventListener("click", (ev) => { ev.stopPropagation(); act("sound.rate", { id: r.id, stars: k }); });
        stars.append(star);
      }
      if (s.tab === "samples") row.append(play, name, make("span", "row-kind", r.style || ""), make("span", "row-room", r.family || ""), stars);
      else row.append(play, name, make("span", "row-kind", r.kind || ""), make("span", "row-room", r.room || ""), pills, stars);
      row.addEventListener("click", () => act("sound.load", { id: r.id }));
      row.addEventListener("dblclick", () => act("sound.load", { id: r.id }).then(close));
      row.addEventListener("contextmenu", (ev) => {
        if (ev.preventDefault) ev.preventDefault();
        if (s.tab === "samples") sampleMenu(r.id, row);
        else Link.openMenu("browser.menu", { id: r.id }, ev);
      });
      return row;
    }));
    // the loaded sound's row in view when it changed, the list scrolled only as far as needed (the page itself never
    // scrolls: scrollIntoView would move it)
    const lit = rowsEl.querySelector("cs-item[chosen]");
    if (lit && s.loaded !== shownLoaded) {
      shownLoaded = s.loaded;
      const top = lit.offsetTop, bottom = top + lit.offsetHeight;
      if (top < rowsEl.scrollTop) rowsEl.scrollTop = top;
      else if (bottom > rowsEl.scrollTop + rowsEl.clientHeight) rowsEl.scrollTop = bottom - rowsEl.clientHeight;
    }
  }

  // a sample row's right-click menu (the old panel's, SampleTab.h rowMenu): its rows the synth's (sample.menu), Load
  // into layer A and B with the slot each fills at the right, Show in folder for the player's own file; a dim row its
  // reason at the right ("no slot free", "built in"); a pick the synth's to do (sample.do). Opened under the row, in
  // the kit's menu; its rows the MCP's parts, sampleMenu.loadA and so on
  function sampleMenu(id, row) {
    Link.act("sample.menu", { id }, "Sample menu").then((m) => {
      if (!m || !m.ok || !row.isConnected) return;
      const items = (m.rows || []).map((r) => (r.rule ? { rule: true } : { name: r.name, key: r.note || "", dim: !!r.dim, part: "sampleMenu." + r.key, row: r }));
      SynthComponent.menu(row.querySelector(".row-name") || row, m.head || "", items, (_, it) => Link.act("sample.do", { id, key: it.row.key }, "Sample menu"), { open: true });
    });
  }

  function renameField(ask) {
    const field = make("input", "row-rename");
    field.type = "text";
    field.dataset.id = ask.id;
    field.value = ask.name;
    field.maxLength = 60;
    field.addEventListener("click", (ev) => ev.stopPropagation());
    field.addEventListener("input", () => { renameTaken = false; });
    field.addEventListener("keydown", (ev) => {
      ev.stopPropagation(); // the browser's keys wait
      if (ev.key === "Enter") {
        act("sound.rename", { id: ask.id, name: field.value, replace: renameTaken }).then((r) => {
          if (r && r.taken) { renameTaken = true; draw(state); }
        });
      } else if (ev.key === "Escape") act("browser.askCancel");
    });
    setTimeout(() => { if (field.focus) field.focus(); if (field.select) field.select(); }, 0);
    return field;
  }

  function deleteAsk(ask) {
    const words = make("span", "row-ask", "Delete \u201C" + ask.name + "\u201D? It goes to the " + ask.bin + ".");
    const yes = make("cs-button", "", "Delete"), no = make("cs-button", "", "Cancel");
    yes.addEventListener("click", (ev) => { ev.stopPropagation(); act("sound.delete", { id: ask.id }); });
    no.addEventListener("click", (ev) => { ev.stopPropagation(); act("browser.askCancel"); });
    return [words, yes, no];
  }

  // the head: the tabs, the search, Load into, ×
  for (const b of $("browserTabs").children) b.addEventListener("click", () => act("browser.tab", { tab: b.dataset.tab }));
  for (const b of $("browserInto").children) b.addEventListener("click", () => act("sound.loadInto", { layer: Number(b.dataset.layer) }));
  $("browserShowFolder").addEventListener("click", () => Link.act("mySounds.showFolder", {}, "Show folder"));
  // Add files: the app's own open window (the page opens none), the result its notice on the hint line
  $("browserAddFiles").addEventListener("click", () => Link.act("files.add", {}, "Add files"));
  $("browserPreview").addEventListener("click", () => Link.act("browser.preview", { on: !state.preview }, "Preview"));
  $("browserClear").addEventListener("click", () => Link.act("layer.clear", { layer: state.clearLayer || "A" }, "Clear layer"));
  $("browserUndo").addEventListener("click", () => Link.act("browser.undo", {}, "Undo"));
  // Cancel: the sound as the browser opened (or became the card's) back, then closed; Done closes and keeps, as the ×
  $("browserCancel").addEventListener("click", () => Link.act("browser.cancel", {}, "Cancel").then(closed));
  $("browserDone").addEventListener("click", close);
  search.addEventListener("focus", () => { typingSearch = true; });
  search.addEventListener("blur", () => { typingSearch = false; });
  search.addEventListener("input", () => act("browser.search", { text: search.value }));

  // the browser's keys (the panel browser's): the arrows load the row above or below, Enter keeps the sound and closes,
  // Escape (the box's, above) ends an audition, else closes; Ctrl+F the search; a letter jumps to the next sound
  // starting with it
  function key(ev) {
    if (!state.open || ev.defaultPrevented) return;
    const inSearch = ev.target === search;
    const used = () => { if (ev.preventDefault) ev.preventDefault(); };
    if (ev.key === "ArrowUp" || ev.key === "ArrowDown") { used(); act("browser.step", { step: ev.key === "ArrowUp" ? -1 : 1 }); }
    else if (ev.key === "Enter") { used(); act("browser.enter").then(closed); }
    else if ((ev.ctrlKey || ev.metaKey) && (ev.key === "f" || ev.key === "F")) { used(); if (search.focus) search.focus(); if (search.select) search.select(); }
    else if (!inSearch && ev.key && ev.key.length === 1 && !ev.ctrlKey && !ev.metaKey && !ev.altKey) { used(); act("browser.type", { key: ev.key }); }
  }
  document.addEventListener("keydown", key);

  $("soundName").addEventListener("click", () => (stop ? close() : open()));
  window.SoundBrowser = { openForCard: (id) => open({ id }) };
  // browser=1 in the address: open from the start (to look at it in a plain browser)
  if (/[?&]browser=1(&|$)/.test(location.search)) open();

  // ---- Save sound -----------------------------------------------------------------------------------------------------
  const saveName = $("saveName");
  let saving = { kind: "", ownTempo: false, asking: "" };

  function showKind() { $("saveKind").textContent = saving.kind || "No kind"; }
  function showStep() {
    // the Replace step: Replace "name"? in the foot, Replace in Save's place; typing goes back to the name
    $("saveAsk").textContent = saving.asking ? "Replace \u201C" + saving.asking + "\u201D?" : "";
    $("saveSave").textContent = saving.asking ? "Replace" : "Save";
  }
  function nameTyped() {
    saving.asking = "";
    showStep();
    act("sound.nameTaken", { name: saveName.value }).then((r) => { $("saveWarn").hidden = !(r && r.taken); });
  }
  function openSave() {
    act("sound.saveStart").then((r) => {
      if (!r || !r.ok) return;
      saving = { kind: r.kind || "", ownTempo: !!r.ownTempo, asking: "" };
      saveName.value = r.name || "";
      showKind();
      const menu = $("saveKinds");
      for (const i of menu.querySelectorAll("cs-item")) i.remove();
      for (const k of r.kinds || []) {
        const i = make("cs-item", "", k);
        i.toggleAttribute("chosen", k === saving.kind);
        i.addEventListener("click", () => {
          saving.kind = k;
          for (const o of menu.querySelectorAll("cs-item")) o.toggleAttribute("chosen", o === i);
          showKind();
        });
        menu.append(i);
      }
      const tempo = $("saveTempo");
      tempo.hidden = !r.tempoApplies;
      tempo.toggleAttribute("chosen", saving.ownTempo);
      tempo.setAttribute("hint", r.tempoWords || "");
      showStep();
      save.show(true);
      nameTyped();
      if (saveName.focus) saveName.focus();
      if (saveName.select) saveName.select();
    });
  }
  const hideSave = () => { save.show(false); saving.asking = ""; };
  function pressSave() {
    act("sound.save", { name: saveName.value, kind: saving.kind, ownTempo: saving.ownTempo, replace: !!saving.asking }).then((r) => {
      if (!r) return;
      if (r.is === "saved") hideSave();
      else if (r.is === "replace") { saving.asking = r.name; $("saveWarn").hidden = false; }
      else if (r.is === "notMoved") saving.asking = "";
      showStep();
    });
  }
  function cancelSave() {
    if (saving.asking) { saving.asking = ""; showStep(); } // Cancel in the step: back to the name
    else hideSave();
  }
  // its head, × and place under Save (shared/box.js); Escape as Cancel, the Replace step back to the name first
  const save = Box.wire($("saveBox"), { close: hideSave, escape: cancelSave });
  $("save").addEventListener("click", () => { if (!$("save").hasAttribute("dim")) openSave(); }); // only while edited, as the panel's
  // Preferences' Save sound…: the same box, edited or not (the old panel's Prefs row)
  window.SaveSound = { open: openSave };
  $("saveTempo").addEventListener("click", () => { saving.ownTempo = !saving.ownTempo; $("saveTempo").toggleAttribute("chosen", saving.ownTempo); });
  $("saveSave").addEventListener("click", pressSave);
  $("saveCancel").addEventListener("click", cancelSave);
  saveName.addEventListener("input", nameTyped);
  saveName.addEventListener("keydown", (ev) => {
    ev.stopPropagation(); // typed, not played
    if (ev.key === "Enter") pressSave();
    else if (ev.key === "Escape") cancelSave();
  });
});
