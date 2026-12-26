/* The one component part (docs/design/web-ui-trial.md, "The Synth view page"): a module type described once, as the
   link's slot.describe gives it, { type, name, detail, group, settings: [{ id, name, wholeName, main, control, choices }],
   types }, and drawn in one of several views of that one description:
     card   the lane's card: built here
     tile   the chain's tile: not built; the chain stays the kit's cs-chain
     wide   the card grown to all its settings: not built
     big    the full view: not built
   A view is an entry in VIEWS, { element(desc, opts), wire(el, desc, opts) }: a later worker adds one there, or with
   SynthComponent.addView, without touching the description or the other views. Nothing here knows a type: a view
   draws the description's name, group colour and settings; a picture only where pictures.js has one for the type.
   SynthComponent.menu is the type menu the card's head and the strips' "+" tiles share. */
(function () {
  "use strict";
  const make = (tag, attrs) => { const e = document.createElement(tag); for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined && attrs[k] !== false) e.setAttribute(k, attrs[k] === true ? "" : attrs[k]); return e; };

  /* ---- the card view: a kit cs-card, its head the name in its group's colour, its controls the main settings in
     their order (a knob, an upright switch, or a chooser), each bound by its setting= through link.js.
     The element, not yet in the page. opts: slot (its place, "pA.g1"), dot (its on/off), clear (its ×), menu (its head
     opens the type menu), all (every setting, not only the main ones), kind (the kit's section, else the group). */
  function element(desc, opts = {}) {
    const card = make("cs-card", {
      // sub: the description's words dim after the name (none since D604), never the kit's own "Env 1" and "Env 2"
      name: desc.name || desc.type || " ", sub: desc.detail || "", kind: opts.kind || desc.group, slot: opts.slot || null,
      nofold: true, nochoose: true, arrows: "none", nodot: !opts.dot, noclose: !opts.clear, menu: opts.menu ? "#typeMenu" : null,
      "data-type": desc.type,
    });
    if (window.SynthPictures.has(desc.type)) {
      card.setAttribute("path", "M0 0");
      card.setAttribute("view", `${SynthPictures.size.w} ${SynthPictures.size.h}`);
      card.setAttribute("line-w", "2");
    } else {
      card.setAttribute("picture", "none");
      card.setAttribute("knob-x", "40");
    }
    for (const s of desc.settings.filter((x) => opts.all || x.main)) card.append(control(s));
    return card;
  }

  /* A choice's words on an upright switch and under it, short enough for its 9 px column beside the pill: up to 7
     letters as they are; "Cutoff + Pitch" its initials ("C + P", as the panel's Rack.cpp shortValues); one long word
     its first three letters ("Velocity" to "Vel"). The hint and the synth keep the whole words. */
  function shortWord(w) {
    w = String(w);
    if (w.length <= 7) return w;
    const parts = w.split(/\s+/).filter(Boolean);
    if (parts.length > 1) return parts.map((p) => (p === "+" || p === "/" ? p : p[0].toUpperCase())).join(" ");
    return w.slice(0, 3);
  }
  const PILL_MOST = 3; // the most positions an upright switch has; a setting with more choices is a chooser

  function control(s) {
    if (s.control === "switch") {
      const choices = s.choices && s.choices.length ? s.choices : ["Off", "On"];
      if (choices.length > PILL_MOST) return chooser(s);
      // three positions take the designer's wider column (Consolidate: Target 60 wide, a knob 54)
      return make("cs-switch", { variant: "pill", setting: s.id, name: s.name, options: choices.join("|"), labels: choices.map(shortWord).join("|"),
                                 span: choices.length > 2 ? (60 / 54).toFixed(4) : null, hint: s.wholeName });
    }
    if (s.control === "chooser") return chooser(s);
    return make("cs-knob", { setting: s.id, name: s.name });
  }

  // a file or sample chosen from a list, never turned (MainKnobs.h Setting::chooser), or a setting of more choices than
  // a switch has positions: its words in a well, a click opens the setting's choices; kept out of link.js's binding,
  // so a drag does nothing
  function chooser(s) {
    return make("cs-readout", { setting: s.id, name: s.name, "data-link": "off", "data-chooser": "", width: "auto" });
  }

  /* After the card is in the page (the kit has built its dot, its × and its head): the on/off switch, the ×, the head's
     menu, the chooser, the picture. Returns a function that lets everything go. */
  function wire(card, desc, opts = {}) {
    const stops = [];
    if (card._dot && opts.onId) {
      // after the kit's own click, which flipped off=
      card._dot.addEventListener("click", () => Link.set(opts.onId, card.hasAttribute("off") ? 0 : 1));
      stops.push(Link.on(opts.onId, (e) => { if (!e.absent) card.toggleAttribute("off", e.norm < 0.5); }));
    }
    if (card._x && opts.onClear) card._x.addEventListener("click", () => opts.onClear());
    if (card._title && opts.onTitle) card._title.addEventListener("click", () => opts.onTitle(card._title));
    for (const el of card.querySelectorAll("cs-readout[data-chooser]")) {
      el.move = () => {};
      const id = el.getAttribute("setting");
      let choices = [];
      stops.push(Link.on(id, (e) => {
        if (e.absent) return;
        choices = e.choices || [];
        el.setAttribute("text", e.text);
        el.render();
      }));
      el.setAttribute("shows", "#typeMenu");
      el.addEventListener("click", () => menu(el, el.getAttribute("name"), choices.map((c) => ({ name: c, chosen: c === (Link.get(id) || {}).text })), (c) => Link.setText(id, c)));
    }
    stops.push(window.SynthPictures.attach(card, desc));
    return () => stops.forEach((f) => f());
  }

  /* The type menu (and a chooser's list): one cs-menu the kit opens under its opener, which carries shows="#typeMenu";
     made new at each click, before the kit's own click handler opens it. items: [{ name, head, chosen }]; a head
     starts a column ("Filters", "Shapers"); more than 8 without heads go in two columns, as the app's (a long list in
     columns of 15). */
  function menu(opener, head, items, pick) {
    const old = document.getElementById("typeMenu");
    if (old) old.remove();
    const m = make("cs-menu", { id: "typeMenu", head });
    const cols = make("div", { class: "menu-cols" });
    const heads = [...new Set(items.map((i) => i.head).filter(Boolean))];
    const groups = heads.length ? heads.map((h) => items.filter((i) => i.head === h))
      : split(items, items.length > 8 ? Math.max(2, Math.ceil(items.length / 15)) : 1); // a long sample list: 15 rows a column
    groups.forEach((group, g) => {
      const col = make("div", { class: "menu-col" });
      if (heads.length) { const hd = make("cs-item", { heading: true }); hd.textContent = heads[g]; col.append(hd); }
      for (const it of group) {
        const row = make("cs-item", { chosen: !!it.chosen });
        row.textContent = it.name;
        row.addEventListener("click", () => pick(it.name));
        col.append(row);
      }
      cols.append(col);
    });
    m.append(cols);
    document.querySelector("cs-panel").append(m);
    opener.setAttribute("shows", "#typeMenu");
    return m;
  }

  const split = (items, n) => { const per = Math.ceil(items.length / n); return Array.from({ length: n }, (_, i) => items.slice(i * per, (i + 1) * per)).filter((g) => g.length); };

  const VIEWS = {
    card: { element, wire },
    // tile, wide, big: a later worker's, each its own element and wire from the same description
  };

  /* A component in a view: { el, wire }, el not yet in the page, wire() once it is (it answers a function that lets
     everything go). */
  function makeView(desc, view, opts = {}) {
    const v = VIEWS[view];
    if (!v) throw new Error(`no view "${view}" of a component; views: ${Object.keys(VIEWS).join(", ")}`);
    const el = v.element(desc, opts);
    el.setAttribute("data-view", view);
    return { el, wire: () => v.wire(el, desc, opts) };
  }

  // shortWord: an upright switch's words, for the Layer lane's switches too (layer.js)
  window.SynthComponent = { make: makeView, addView: (name, impl) => { VIEWS[name] = impl; }, views: () => Object.keys(VIEWS), menu, shortWord };
})();
