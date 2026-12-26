/* The one component part (docs/design/web-ui-trial.md, "The Synth view page"): a module type described once, as the
   link's slot.describe gives it, { type, name, detail, group, settings: [{ id, name, wholeName, main, control, choices }],
   types }, and drawn in one of several views of that one description:
     card   the lane's card: built here, with its wide state: a card with rest settings shows the kit's single arrow
            at its right edge, which widens it to its rest settings after the main ones and turns to go back (arrow())
     tile   the chain's tile: not built; the chain stays the kit's cs-chain
     big    the full view: not built
   A view is an entry in VIEWS, { element(desc, opts), wire(el, desc, opts) }: a later worker adds one there, or with
   SynthComponent.addView, without touching the description or the other views. Nothing here knows a type: a view
   draws the description's name, group colour and settings; a picture only where pictures.js has one for the type.
   SynthComponent.menu is the type menu the card's head and the strips' "+" tiles share. */
(function () {
  "use strict";
  const make = (tag, attrs) => { const e = document.createElement(tag); for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined && attrs[k] !== false) e.setAttribute(k, attrs[k] === true ? "" : attrs[k]); return e; };

  /* ---- the card view: a kit cs-card, its head the name in its group's colour, its controls the main settings in
     their order (a knob, an upright switch, or a chooser), each bound by its setting= through link.js; the rest
     settings after them, shown while the card is wide (the kit's knobs= count of the controls it shows).
     The element, not yet in the page. opts: slot (its place, "pA.g1"), dot (its on/off), clear (its ×), menu (its head
     opens the type menu), kind (the kit's section, else the group), key (what its wide state is kept under, else its
     slot, else its name), attrs (the kit card's other attributes, a lane's frame). */
  function element(desc, opts = {}) {
    const main = desc.settings.filter((x) => x.main), rest = desc.settings.filter((x) => !x.main);
    const card = make("cs-card", Object.assign({
      // sub: the description's words dim after the name (none since D604), never the kit's own "Env 1" and "Env 2"
      name: desc.name || desc.type || " ", sub: desc.detail || "", kind: opts.kind || desc.group, slot: opts.slot || null,
      nofold: true, nochoose: true, arrows: "none", nodot: !opts.dot, noclose: !opts.clear, menu: opts.menu ? "#typeMenu" : null,
      "data-type": desc.type,
    }, window.SynthPictures.has(desc.type) ? { path: "M0 0", view: `${SynthPictures.size.w} ${SynthPictures.size.h}`, "line-w": "2" }
      : { picture: "none", "knob-x": "40" }, opts.attrs || {}));
    for (const s of main.concat(rest)) card.append(control(s));
    if (rest.length) {
      card._counts = { main: main.length, all: main.length + rest.length };
      arrowed(card);
      card.setAttribute("knobs", main.length);
      card.toggleAttribute("wide", !!wideOf.get(keyOf(desc, opts)));
      if (card.hasAttribute("wide")) card.setAttribute("knobs", card._counts.all);
    }
    return card;
  }
  const keyOf = (desc, opts) => opts.key || opts.slot || desc.name;

  /* ---- wide: the kit's single arrow (arrows="one", its "›" glyph in the side column at the card's right edge) widens
     the card in its row and, turned, brings it back; the kit's own step to all its settings (raised over the lanes) is
     not used. Whether a card is wide is kept per key while the page lives. A card the component made widens to its rest
     settings (knobs=); a hand-written one (the Chord) says what its wide state shows by onWide. */
  const wideOf = new Map(); // key -> wide
  function arrowed(card) { card.setAttribute("arrows", "one"); card.setAttribute("arrow", "\u203a"); card.setAttribute("grows-always", ""); }
  function setWide(card, on) {
    card.toggleAttribute("wide", on);
    if (card._counts) card.setAttribute("knobs", on ? card._counts.all : card._counts.main);
    if (card._onWide) card._onWide(on);
    if (card.render) card.render();
  }
  /* After the kit built the card: its arrow's click widens or narrows it and keeps that, then tells its row
     (card-size, which bubbles). opts: hint (the arrow's words), onWide(on). Returns a function that lets it go. */
  function arrow(card, key, opts = {}) {
    if (!card._grow) return () => {};
    card._onWide = opts.onWide || null;
    card._wideKey = key;
    const part = opts.part || (card.getAttribute("part") ? card.getAttribute("part") + ".more" : null); // for the hint line and the MCP
    if (part) card._grow.setAttribute("part", part);
    const hint = () => { if (card._grow) card._grow.setAttribute("hint", card.hasAttribute("wide") ? "Back to its main settings" : opts.hint || "Its other settings beside these"); };
    const kitRender = card.render;
    card.render = function () { kitRender.call(this); hint(); }; // the kit letters its own words on the arrow at each render
    // before the kit's own click on its arrow (registered on the arrow at its build): the capture on the card comes first
    const click = (ev) => {
      if (!ev.target.closest || ev.target.closest(".cs-grow") !== card._grow) return;
      ev.stopPropagation();
      const on = !card.hasAttribute("wide");
      wideOf.set(key, on);
      setWide(card, on);
      if (typeof CustomEvent === "function") card.dispatchEvent(new CustomEvent("card-size", { bubbles: true }));
    };
    card.addEventListener("click", click, true);
    if (wideOf.has(key) && wideOf.get(key) !== card.hasAttribute("wide")) setWide(card, wideOf.get(key));
    else hint();
    return () => { card.removeEventListener("click", click, true); card.render = kitRender; };
  }

  /* A choice's words on an upright switch and under it, short enough for its 9 px column beside the pill: up to 7
     letters as they are; "Cutoff + Pitch" its initials ("C + P", as the panel's Rack.cpp shortValues); one long word
     its first three letters ("Velocity" to "Vel"). The hint and the synth keep the whole words. */
  function shortWord(w) {
    w = String(w);
    if (w.length <= WORD_MOST) return w;
    const parts = w.split(/\s+/).filter(Boolean);
    if (parts.length > 1) return parts.map((p) => (p === "+" || p === "/" ? p : p[0].toUpperCase())).join(" ");
    return w.slice(0, 3);
  }
  const WORD_MOST = 7; // the letters an upright switch's word column holds
  // the most positions an upright switch has, its words set tight from four on (style.css); a "switch" setting with more
  // choices is a chooser
  const PILL_MOST = 4;

  /* Which control a setting gets: the option choices, from the setting's own description, never its name. The link
     gives a choice's words in choices= (a choice, a switch, a slot value with named positions); a number has none, stepped
     or not (Voices). */
  const CHOICES = Options.declare("choices", {
    about: "The control for a setting that is a choice (Mode, Priority, a filter's Mode), not a number",
    values: {
      knob: "A knob, as today (the panel's own upright switches stay)",
      "by-count": "By the number of choices: 2 to 4 an upright switch with its words, more a knob",
      buttons: "An upright switch with its words wherever they fit as they are, else a knob",
    },
    default: "knob",
    see: { view: "synth" },
  });
  const fits = (words) => words.length <= PILL_MOST && words.every((w) => String(w).length <= WORD_MOST);
  function kindOf(s) {
    const words = s.choices || [];
    if (s.control === "chooser") return "chooser";
    if (CHOICES === "knob" || words.length < 2) return s.control === "switch" ? (words.length > PILL_MOST ? "chooser" : "switch") : "knob";
    if (CHOICES === "by-count") return words.length <= PILL_MOST ? "switch" : "knob";
    return fits(words) ? "switch" : "knob";
  }

  function control(s) {
    const kind = kindOf(s);
    if (kind === "switch") {
      const choices = s.choices && s.choices.length ? s.choices : ["Off", "On"];
      // three positions and more take the designer's wider column (Consolidate: Target 60 wide, a knob 54)
      return make("cs-switch", { variant: "pill", setting: s.id, name: s.name, options: choices.join("|"), labels: choices.map(shortWord).join("|"),
                                 span: choices.length > 2 ? (60 / 54).toFixed(4) : null, hint: s.wholeName });
    }
    if (kind === "chooser") return chooser(s);
    // moves: its drag through that action (the Layers card's Split in Split, layer.split; link.js data-link-moves)
    return make("cs-knob", { setting: s.id, name: s.name, "data-link-moves": s.moves || null });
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
    if (card._counts) stops.push(arrow(card, keyOf(desc, opts)));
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
    // tile, big: a later worker's, each its own element and wire from the same description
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

  // wide(card, key, opts): the wide arrow for a card written by hand (the Chord's, its HTML with the same arrows="one"
  // arrow="›" grows-always as arrowed() gives a made card), the same as a made card's; isWide(key): what is kept;
  // keptWide(card) and showWide(card, on), for a strip that narrows a wide card for room and widens it again
  // (strip.js), the kept choice untouched
  window.SynthComponent = {
    make: makeView, addView: (name, impl) => { VIEWS[name] = impl; }, views: () => Object.keys(VIEWS), menu,
    wide: arrow, isWide: (key) => !!wideOf.get(key),
    keptWide: (card) => !!(card._wideKey && wideOf.get(card._wideKey)),
    showWide: (card, on) => { if (card._wideKey && card.hasAttribute("wide") !== on) setWide(card, on); },
  };
})();
