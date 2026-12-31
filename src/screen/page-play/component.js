/* The one component part (docs/design/screen.md, "The Synth view page"): a module type described once, as the
   link's slot.describe gives it, { type, name, detail, group, settings: [{ id, name, wholeName, main, control, choices,
   group }], types, groups, picture }, and drawn in a view of that one description:
     card   the lane's card: built here, with its wide state: a card with rest settings shows the kit's single arrow
            at its right edge, which widens it to its rest settings after the main ones and turns to go back (arrow())
   A view is an entry in VIEWS, { element(desc, opts), wire(el, desc, opts) }. Nothing here knows a type: a view
   draws the description's name, group colour and settings; a picture where the description names one (picture=, the
   synth's lines, pictures.js); settings in groups (group=, a hair line between two, a group's caption in its line,
   a lamp in the line that opens its group, as the panel's Arp and Chord cards); a part where a lane gives one
   (opts.part, a drawing registered by definePart: the Chord's keys). SynthComponent.menu is the type menu the card's
   head and the strips' "+" tiles share. */
(function () {
  "use strict";
  const make = (tag, attrs) => { const e = document.createElement(tag); for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined && attrs[k] !== false) e.setAttribute(k, attrs[k] === true ? "" : attrs[k]); return e; };

  /* ---- the card view: a kit cs-card, its head the name in its group's colour, its controls the main settings in
     their order (a knob, an upright switch, or a chooser), each bound by its setting= through link.js; the rest
     settings after them, shown while the card is wide (the kit's knobs= count of the controls it shows).
     The element, not yet in the page. opts: slot (its place, "pA.g1"), dot (its on/off), clear (its ×), menu (its head
     opens the type menu), kind (the kit's section, else the group), key (what its wide and fold states are kept under,
     else its slot, else its name), attrs (the kit card's other attributes, a lane's frame), fold (its "‹ Fold" under the
     picture, fold()), oneRow (every setting shown, the rest after the main ones past a hair line, no arrow: the panel's
     modulator card), lead (controls before the settings, a hair line after them: the modulator's amount bar), under
     (buttons under the picture, the kit's column there: the modulator's Matrix). */
  function element(desc, opts = {}) {
    const main = desc.settings.filter((x) => x.main), rest = desc.settings.filter((x) => !x.main);
    const name = desc.name || desc.type || "";
    const card = make("cs-card", Object.assign({
      // sub: the description's words dim after the name (none since D604), never the kit's own "Env 1" and "Env 2"
      name: name || " ", sub: desc.detail || "", kind: opts.kind || desc.group, slot: opts.slot || null,
      nofold: true, nochoose: true, arrows: "none", nodot: !opts.dot, noclose: !opts.clear, menu: opts.menu ? "#typeMenu" : null,
      "data-type": desc.type, "data-head": !!name, // a card with a name has its head row (style.css)
      "data-part-grow": !!(opts.part && opts.partGrow), // its part the flexible one (partShown, style.css)
    }, window.SynthPictures.has(desc) ? { path: "M0 0", view: `${SynthPictures.size.w} ${SynthPictures.size.h}`, "line-w": "2" }
      : NO_PICTURE, opts.attrs || {}));
    card._desc = desc; // what its picture's large view lays out (bigpicture.js)
    const lead = opts.lead || [];
    for (const el of lead) card.append(el);
    if (lead.length && desc.settings.length) card.append(hair());
    let group = null, line = null, restAt = false;
    for (const s of main.concat(rest)) {
      // oneRow: the rest settings after the main ones past a hair line, all shown
      if (opts.oneRow && !s.main && !restAt) { restAt = true; if (main.length) card.append(hair()); }
      // a new group: the hair line that opens it, after another group or for a lamp of its own
      const lamp = kindOf(s) === "lamp";
      if (s.group !== undefined && s.group !== group && (group !== null || lamp)) card.append(line = sep((desc.groups || [])[s.group] || {}, desc.settings, s.group));
      group = s.group;
      (lamp && line ? line : card).append(control(s));
    }
    // the buttons under the picture (the kit's under column): the player's fold first, as the panel's "‹ Fold"
    if (opts.fold) {
      card._fold = make("cs-button", { small: true, slot: "under", class: "card-fold", part: opts.slot ? opts.slot + ".fold" : null, hint: FOLD_HINT });
      card._fold.textContent = FOLD_WORDS;
      card.append(card._fold);
    }
    for (const el of opts.under || []) { el.setAttribute("slot", "under"); card.append(el); }
    // the counts on every card, so a strip may also narrow one by whole knobs (shrink)
    card._counts = { main: main.length, all: main.length + rest.length };
    if (opts.oneRow) return card;
    card._arrowed = !!(rest.length || opts.part);
    if (card._arrowed) {
      arrowed(card);
      card.setAttribute("knobs", main.length);
      card.toggleAttribute("wide", wideAt(keyOf(desc, opts)));
      if (card.hasAttribute("wide")) card.setAttribute("knobs", card._counts.all);
    }
    return card;
  }
  const keyOf = (desc, opts) => opts.key || opts.slot || desc.name;
  const NO_PICTURE = { picture: "none", "knob-x": "40" }; // a card without a picture: its first knob's middle 40 in

  /* The hair line between two groups (the kit's cs-sep), as wide as the panel's (ArpBox): a plain one, one with its
     group's caption upright beside the line, one holding its group's lamp (the Chord's Learn) over its middle. */
  const SEP = 21, CAPTIONED = 36, LAMPED = 63, SEP_LINE = 10.5, LAMP_LINE = 19;
  const hair = () => make("cs-sep", { width: SEP, line: SEP_LINE });
  function sep(g, settings, at) {
    const lamped = settings.some((s) => s.group === at && kindOf(s) === "lamp");
    const el = make("cs-sep", { width: lamped ? LAMPED : g.caption ? CAPTIONED : SEP, line: SEP_LINE });
    if (g.caption) el.append(Object.assign(make("span", { class: "cap" }), { textContent: g.caption }));
    return el;
  }

  /* A part of a card or a lane that is no setting, drawn by its own file (the Chord's keys, the Arp's pattern):
     definePart(name, { width, make(el) }), make filling el and answering a function that lets it go; width the room
     a card's part takes beside its settings while the card is wide (a part that grows: its least), a number or a
     function of the part's element (a part sized by its own token). */
  const PARTS = new Map();
  function definePart(name, impl) { PARTS.set(name, impl); }
  function partOf(name, el) {
    const p = PARTS.get(name);
    if (!p) { console.error(`no part "${name}"; parts: ${[...PARTS.keys()].join(", ")}`); return { width: 0, stop: () => {} }; }
    el.setAttribute("data-part", name);
    return { width: p.width || 0, stop: p.make(el) || (() => {}) };
  }

  /* ---- wide: the kit's single arrow (arrows="one", its "›" glyph in the side column at the card's right edge) widens
     the card in its row and, turned, brings it back; the kit's own step to all its settings (raised over the lanes) is
     not used. Whether a card is wide is kept per key while the page lives. A card the component made widens to its rest
     settings (knobs=); a hand-written one (the Chord) says what its wide state shows by onWide. */
  const wideOf = new Map(); // key -> wide
  // open=all in the address: every card starts wide, as if its arrow were pressed (the kept state a strip may still
  // narrow for room, strip.js); a card the player narrows stays narrow
  const OPEN_ALL = typeof location !== "undefined" && new URLSearchParams(location.search || "").get("open") === "all";
  const wideAt = (key) => (wideOf.has(key) ? !!wideOf.get(key) : OPEN_ALL);
  // an attribute set only where it changes: the kit draws a card whole again at every attribute set, the same value too,
  // and a row's fitting sets the same ones over and over (a layer switch drew the Layer lane's cards a hundred times)
  const put = (el, k, v) => { if (el.getAttribute(k) !== String(v)) el.setAttribute(k, v); };
  function arrowed(card) { put(card, "arrows", "one"); put(card, "arrow", "\u203a"); put(card, "grows-always", ""); }
  function setWide(card, on) {
    card.toggleAttribute("wide", on);
    if (card._counts) put(card, "knobs", on ? card._counts.all : card._counts.main);
    if (card._onWide) card._onWide(on);
    if (card._part) partShown(card, on && !card._partHidden);
    if (card.render) card.render();
  }
  /* Whether the card shows open as the player opened it: wide, or whole by the row's room given to it (strip.js), and
     not narrowed by knobs or its picture. */
  const shownOpen = (card) => !card._shrunk && !card._dropped && (card.hasAttribute("wide") || card.hasAttribute("data-opened"));
  /* A card the player opened (strip.js: it wins its row's room): whole, its arrow shown turned so it can go back, a card
     without rest settings too; let go, its arrow as the card has it (none for a card with no rest settings, nor for a
     fixed open one). */
  function opened(card, on) {
    on = !!on;
    if (!on && !card._opened) return;
    if (on && card._opened && !card._shrunk && !card._dropped) return; // opened already, nothing to draw again
    card._opened = on;
    card.toggleAttribute("data-opened", on);
    if (on) { unshrink(card); arrowed(card); }
    else if (card._fixedOpen || (!card._arrowed && !card._shrunk)) put(card, "arrows", "none");
    if (card.render) card.render();
  }
  /* A card's part that grows hidden for room (strip.js), the card at its settings' width; shown again while it is wide.
     True when it changed. */
  function hidePart(card, on) {
    on = !!on;
    if (!card._part || !card._part.el.hasAttribute("data-grow") || !!card._partHidden === on) return false;
    card._partHidden = on;
    card.toggleAttribute("data-part-hidden", on);
    partShown(card, card.hasAttribute("wide") && !on);
    if (card.render) card.render();
    return true;
  }
  /* A card's part shown while it is wide, in the room it takes beside the settings, at the side column's edge. */
  function partShown(card, on) {
    const p = card._part;
    p.el.hidden = !on;
    card.removeAttribute("width");
    if (!on || !card.render) return;
    card.render();
    const w = parseFloat(card.style.width), room = typeof p.width === "function" ? p.width(p.el) : p.width;
    if (p.el.hasAttribute("data-grow")) {
      // a part that grows (a lane's cardPart grow): its box from the settings' end to the card's edge, inset as the
      // card's own picture box is at its left (the kit's picture-x, the look's cardPictureX: where the controls start),
      // on its left, top, right and foot; the card at least its settings and the part's own width, growing into the
      // room its lane leaves, the part with it (style.css)
      const inset = parseFloat(card._pic && card._pic.style.left) || 0;
      const side = (card.getAttribute("arrows") === "one" && parseFloat(card._sideLine && card._sideLine.style.right)) || 0;
      card.style.setProperty("--card-inset", inset + "px");
      card.style.setProperty("--card-part-x", w - side + inset + "px");
      card.style.setProperty("--card-part-right", side + inset + "px");
      if (w) card.setAttribute("width", Math.round(w + 2 * inset + room));
      return;
    }
    if (w) card.setAttribute("width", Math.round(w + room));
    // at the side column's edge; a card with no arrow (a fixed open one) has no side column
    p.el.style.right = (card.getAttribute("arrows") === "one" && card._sideLine && card._sideLine.style.right) || "0px";
  }

  /* A fixed open state (a lane's open=, strip.js): the card shown in its widest open state, its rest settings and its
     part beside the main ones, with no arrow to narrow it, and the row's fitting pass narrows, folds or shrinks it only
     where the row lacks room after every other step (strip.js release, which lets it go for that fit).
     Not kept as the player's choice: let go, the card goes back to the wide state the player kept and its arrow. */
  function fixOpen(card, on) {
    on = !!on;
    if (!!card._fixedOpen === on) return;
    card._fixedOpen = on;
    card.toggleAttribute("data-open-fixed", on);
    if (on) put(card, "arrows", "none");
    else if (card._arrowed) arrowed(card);
    setWide(card, on || (card._wideKey ? wideAt(card._wideKey) : card.hasAttribute("wide")));
  }
  /* After the kit built the card: its arrow's click widens or narrows it and keeps that, then tells its row
     (card-size, which bubbles). opts: hint (the arrow's words), part (its part name for the hint line and the MCP),
     onWide(on). Returns a function that lets it go. */
  function arrow(card, key, opts = {}) {
    if (!card._grow) return () => {};
    card._onWide = opts.onWide || null;
    card._wideKey = key;
    const part = opts.part || (card.getAttribute("part") ? card.getAttribute("part") + ".more" : null); // for the hint line and the MCP
    if (part) card._grow.setAttribute("part", part);
    // the page's words always, "Name · click: action", never the kit's own ("All settings · 4 more")
    const hint = () => {
      if (!card._grow) return;
      const action = card.hiddenCount > 0 && card.hasAttribute("data-no-open") ? "all its settings in a box (no room in its row)"
        : card.hiddenCount > 0 || !shownOpen(card) ? opts.hint || "all its settings"
        : card.hasAttribute("wide") && card._counts.all > card._counts.main ? "back to its main settings" : "back to fewer settings, as its row has room";
      // its name, else (a lane's card with none: the Arp's, the Chord's) its lane's label
      const lane = card.closest && card.closest("cs-lane"), label = lane && lane.querySelector(":scope > .cs-label");
      const name = (card.getAttribute("name") || "").trim() || (label ? label.textContent.trim() : "");
      card._grow.setAttribute("hint", [name, "click: " + action].filter(Boolean).join(" \u00B7 "));
    };
    // data-more: settings it does not show now (the kit's hiddenCount): its arrow "›", never turned (style.css)
    const kitRender = card.render, markMore = () => card.toggleAttribute("data-more", card.hiddenCount > 0);
    card.render = function () { kitRender.call(this); markMore(); hint(); }; // the kit letters its own words on the arrow at each render
    markMore(); // as the kit drew it before this wiring
    // before the kit's own click on its arrow (registered on the arrow at its build): the capture on the card comes first.
    // The kit's own step to all its settings (raised over the strips) is never used: a card narrowed for room (by knobs,
    // its picture, its fixed open state let go) opens whole in its row as one with rest settings widens, and the row
    // makes room for it (strip.js, the card's ask, card._asked); a second click puts it back
    // No state is a dead end: "›" (settings not shown) always shows more, in the row where it can make room for the
    // card, else in the card's large view, or a box of its settings alone where its picture opens none (bigpicture.js);
    // "‹" (everything shown) makes it smaller
    const click = (ev) => {
      if (!ev.target.closest || ev.target.closest(".cs-grow") !== card._grow) return;
      ev.stopPropagation();
      const more = card.hiddenCount > 0;
      const inBox = () => {
        const opens = card._pic && !card._pic.hidden && card._pic.getAttribute("data-opens");
        if (opens) BigPicture.open(opens, card._grow); else BigPicture.openControls(card, card._grow);
      };
      if (more && card.hasAttribute("data-no-open") && window.BigPicture) { inBox(); return; }
      const on = more || !shownOpen(card);
      const was = { wide: card.hasAttribute("wide"), kept: wideOf.has(key), at: wideOf.get(key) };
      const resize = () => { if (typeof CustomEvent === "function") card.dispatchEvent(new CustomEvent("card-size", { bubbles: true })); };
      card._asked = on;
      if (card._arrowed) wideOf.set(key, on);
      if (on) { unshrink(card); if (card._arrowed) setWide(card, true); }
      else if (card._fixedOpen) fixOpen(card, false);
      else if (card._arrowed) setWide(card, false);
      resize();
      // its row fitted it at once (strip.js): where it still lacks room for every setting, the ask taken back (the row
      // as it was) and the box, on the same click
      if (on && card.hiddenCount > 0 && window.BigPicture) {
        card._asked = false;
        if (card._arrowed) { if (was.kept) wideOf.set(key, was.at); else wideOf.delete(key); setWide(card, was.wide); }
        resize();
        inBox();
      }
    };
    card.addEventListener("click", click, true);
    if ((wideOf.has(key) || OPEN_ALL) && wideAt(key) !== card.hasAttribute("wide")) setWide(card, wideAt(key));
    else { if (card._part) partShown(card, card.hasAttribute("wide") && !card._partHidden); hint(); }
    return () => { card.removeEventListener("click", click, true); card.render = kitRender; };
  }

  /* ---- folded: one fold state per card, the kit's size= folded (its lamp and its name, style.css), set by the player's
     "‹ Fold" under the picture (opts.fold) or by its row's fitting when the row is tight (strip.js). The player's fold is
     kept per key while the page lives, as the wide state, and a strip keeps that card folded at every fit; one the fitting
     folded opens again when room returns. A click on a folded card opens it and lets the kept fold go (strip.js follow).
     A slot's card's fold is the synth's too, kept per computer as the panel keeps it (ViewState cardSizes, "2 folded"):
     the view topic's `folded` lists the slots folded, and a fold or an open here goes there (view.set { card, folded }). */
  const FOLD_WORDS = "\u2039 Fold", FOLD_HINT = "Fold the card to its name \u00b7 a click on it opens it again";
  const foldOf = new Map(); // key -> folded by the player
  const foldCards = new Map(); // a slot's key -> its card, for the synth's folds
  const keptFolded = (card) => !!(card._foldKey && foldOf.get(card._foldKey));
  function keepFolded(card, on) {
    if (!card._foldKey) return;
    const was = !!foldOf.get(card._foldKey);
    foldOf.set(card._foldKey, !!on);
    if (card._foldSlot && was !== !!on) Link.action("view.set", { card: card._foldSlot, folded: !!on });
  }
  // the synth's folds as they change there (only the changes: a list sent before a fold here arrived changes nothing)
  let heardFolds = null;
  function hearFolds() {
    if (heardFolds) return;
    heardFolds = new Set();
    Link.subscribe("view", (v) => {
      const now = new Set((v && v.folded) || []);
      const changed = [...now].filter((k) => !heardFolds.has(k)).map((k) => [k, true])
        .concat([...heardFolds].filter((k) => !now.has(k)).map((k) => [k, false]));
      heardFolds = now;
      for (const [k, on] of changed) {
        if (!!foldOf.get(k) === on) continue;
        foldOf.set(k, on);
        const card = foldCards.get(k);
        if (card && card.isConnected && typeof CustomEvent === "function") card.dispatchEvent(new CustomEvent("card-size", { bubbles: true }));
      }
    });
  }
  // the "‹ Fold" button's click: the fold kept, its row fits again (card-size, as the arrow's), which folds it; `slot`
  // the synth's slot it is kept under there, if any
  function foldButton(card, key, slot) {
    card._foldKey = key;
    if (slot) { card._foldSlot = slot; foldCards.set(key, card); hearFolds(); }
    const click = (ev) => {
      ev.stopPropagation();
      keepFolded(card, true);
      if (typeof CustomEvent === "function") card.dispatchEvent(new CustomEvent("card-size", { bubbles: true }));
    };
    card._fold.addEventListener("click", click);
    return () => card._fold.removeEventListener("click", click);
  }

  /* The last fallback for a choice's words on an upright switch and under it where the synth gives no short form and
     the whole words do not fit (the kit's fitWords): up to 7 letters as they are; several words their initials; one
     long word its first three letters. The hint and the synth keep the whole words. */
  function shortWord(w) {
    w = String(w);
    if (w.length <= WORD_MOST) return w;
    const parts = w.split(/\s+/).filter(Boolean);
    if (parts.length > 1) return parts.map((p) => (p === "+" || p === "/" ? p : p[0].toUpperCase())).join(" ");
    return w.slice(0, 3);
  }
  const WORD_MOST = 7; // the letters an upright switch's word column holds
  // the most positions an upright switch has, its words set tight from four on (style.css)
  const PILL_MOST = 4;

  /* Which control a setting gets, from the setting's own description, never its name (the owner's picks of 26 December,
     by the number of choices): two to four choices an upright switch with its words, more choices a knob, a number a
     knob; a value that blends between its named positions (blends=, VA's Shape at 40 % from Saw to Pulse) a knob
     whatever their count, only a true either-or choice a switch. The link gives a choice's words in choices= (a choice,
     a switch, a slot value with named positions); a number has none, stepped or not (Voices). */
  function kindOf(s) {
    const words = s.choices || [];
    if (s.control === "chooser" || s.control === "lamp") return s.control;
    if (s.blends) return "knob";
    if (words.length >= 2) return words.length <= PILL_MOST ? "switch" : "knob";
    return s.control === "switch" ? "switch" : "knob";
  }

  function control(s) {
    const kind = kindOf(s);
    if (kind === "switch") {
      const choices = s.choices && s.choices.length ? s.choices : ["Off", "On"];
      // three positions and more take the designer's wider column (Consolidate: Target 60 wide, a knob 54)
      // its words whole where they fit, else the synth's short form of each (s.shorts), else cut (shortWord); the kit
      // measures (Switch fitWords)
      const shorts = choices.map((c, k) => (s.shorts && s.shorts[k]) || (shortWord(c) !== c ? shortWord(c) : ""));
      return make("cs-switch", { variant: "pill", setting: s.id, name: s.name, options: choices.join("|"), shorts: shorts.some(Boolean) ? shorts.join("|") : null,
                                 span: choices.length > 2 ? (60 / 54).toFixed(4) : null });
    }
    if (kind === "chooser") return chooser(s);
    // a lamp: a round button lit while on (the kit's lamp switch), in the hair line that opens its group. A switch's and a
    // lamp's hint line is the synth's (link.js: its value and what a click does), as a knob's
    if (kind === "lamp") return Object.assign(make("cs-switch", { variant: "lamp", setting: s.id, name: s.name, line: LAMP_LINE }), { textContent: s.name });
    // moves: its drag through that action (the Layers card's Split in Split, layer.split; link.js data-link-moves)
    return make("cs-knob", { setting: s.id, name: s.name, "data-link-moves": s.moves || null });
  }

  // a file or sample chosen from a list, never turned (MainKnobs.h Setting::chooser), or a setting of more choices than
  // a switch has positions: its words in a well, a click opens the setting's choices; kept out of link.js's binding,
  // so a drag does nothing
  function chooser(s) {
    // a value that says what it is (selfNamed: a sample's name) its well alone, its name in its hint
    return make("cs-readout", { setting: s.id, name: s.name, "data-link": "off", "data-chooser": "", width: "auto", "data-samples": s.opensSamples ? "" : null,
                                nameless: s.selfNamed ? "" : null });
  }

  /* After the card is in the page (the kit has built its dot, its × and its head): the on/off switch, the ×, the head's
     menu, the chooser, the picture. Returns a function that lets everything go. */
  // everything it adds is let go by the function it returns, so a card taken out of the page and put back (a layer's
  // cards kept while the other is shown, synth.js) is wired again with nothing twice
  function wire(card, desc, opts = {}) {
    const stops = [];
    const listen = (el, fn) => { el.addEventListener("click", fn); stops.push(() => el.removeEventListener("click", fn)); };
    if (card._dot && opts.onId) {
      // after the kit's own click, which flipped off=
      listen(card._dot, () => Link.set(opts.onId, card.hasAttribute("off") ? 0 : 1));
      stops.push(Link.on(opts.onId, (e) => { if (!e.absent) card.toggleAttribute("off", e.norm < 0.5); }));
    }
    if (card._x && opts.onClear) listen(card._x, () => opts.onClear());
    if (card._title && opts.onTitle) listen(card._title, () => opts.onTitle(card._title));
    stops.push(choosers(card));
    stops.push(window.SynthPictures.attach(card, desc));
    if (opts.part) {
      const el = make("div", { class: "card-part", "data-grow": !!opts.partGrow });
      card.append(el);
      const p = partOf(opts.part, el);
      card._part = { el, width: p.width };
      el.hidden = true;
      stops.push(p.stop, () => { el.remove(); if (card._part && card._part.el === el) card._part = null; });
    }
    if (card._counts && !opts.oneRow) stops.push(arrow(card, keyOf(desc, opts), { hint: opts.partHint }));
    if (card._fold) stops.push(foldButton(card, keyOf(desc, opts), opts.key ? null : opts.slot));
    return () => stops.forEach((f) => f());
  }

  /* The choosers in root (a card, a large view): each shows its setting's words; a click opens its choices, a Sample or
     Grain card's sample the sound browser on Samples for its card (the synth says which: opensSamples), after
     opts.beforeSamples() (a large view closes first: the browser opens under it). Returns a function that lets them go. */
  function choosers(root, opts = {}) {
    const stops = [];
    for (const el of root.querySelectorAll("cs-readout[data-chooser]")) {
      el.move = () => {};
      const id = el.getAttribute("setting");
      let choices = [];
      stops.push(Link.on(id, (e) => {
        if (e.absent) return;
        choices = e.choices || [];
        el.setAttribute("text", e.text);
        el.render();
      }));
      const click = el.hasAttribute("data-samples")
        ? () => { if (opts.beforeSamples) opts.beforeSamples(); if (window.SoundBrowser) window.SoundBrowser.openForCard(id); }
        : () => menu(el, el.getAttribute("name"), choices.map((c) => ({ name: c, chosen: c === (Link.get(id) || {}).text })), (c) => Link.setText(id, c));
      if (!el.hasAttribute("data-samples")) el.setAttribute("shows", "#typeMenu");
      el.addEventListener("click", click);
      stops.push(() => el.removeEventListener("click", click));
    }
    return () => stops.forEach((f) => f());
  }

  /* The type menu (and a chooser's list): one cs-menu the kit opens under its opener, which carries shows="#typeMenu";
     made new at each click, before the kit's own click handler opens it. items: [{ name, head, chosen }]; a head
     starts a column ("Filters", "Shapers"); more than 8 without heads go in two columns, as the app's (a long list in
     columns of 15). */
  // an item: name, head (its column's), chosen, dim (no pick; key its reason), key (its right-hand words), part (its
  // name for the MCP), or rule (a line); a list with lines is laid out by its caller, one column. opts.open: opened now under the opener (a right
  // click), not by the opener's next click; opts.wraps: its columns go on in a next row where the panel is full
  function menu(opener, head, items, pick, opts = {}) {
    const old = document.getElementById("typeMenu");
    if (old) old.remove();
    const m = make("cs-menu", { id: "typeMenu", head, "data-wraps": !!opts.wraps });
    const cols = make("div", { class: "menu-cols" });
    const heads = [...new Set(items.map((i) => i.head).filter(Boolean))];
    const groups = heads.length ? heads.map((h) => items.filter((i) => i.head === h)) : items.some((i) => i.rule) ? [items]
      : split(items, items.length > 8 ? Math.max(2, Math.ceil(items.length / 15)) : 1); // a long sample list: 15 rows a column
    groups.forEach((group, g) => {
      const col = make("div", { class: "menu-col" });
      if (heads.length) { const hd = make("cs-item", { heading: true }); hd.textContent = heads[g]; col.append(hd); }
      for (const it of group) {
        if (it.rule) { col.append(make("hr")); continue; }
        const row = make("cs-item", { chosen: !!it.chosen, dim: !!it.dim, key: it.key || null, part: it.part || null });
        row.textContent = it.name;
        if (!it.dim) row.addEventListener("click", () => pick(it.name, it)); // the item too, for rows of the same words
        col.append(row);
      }
      cols.append(col);
    });
    m.append(cols);
    document.querySelector("cs-panel").append(m);
    if (!opts.open) opener.setAttribute("shows", "#typeMenu");
    else { for (const o of document.querySelectorAll("cs-menu[open]")) if (o !== m) o.removeAttribute("open"); m.openAt(opener); }
    return m;
  }

  const split = (items, n) => { const per = Math.ceil(items.length / n); return Array.from({ length: n }, (_, i) => items.slice(i * per, (i + 1) * per)).filter((g) => g.length); };

  const VIEWS = {
    card: { element, wire },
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

  /* ---- narrowed for room: a strip's only card, which never folds, gives up room by its picture first, then a knob at
     a time from the right; the hidden ones reached by its arrow, which opens it whole in its row (arrow(), strip.js).
     shrink(card) takes one such step, false when none is left (one knob shown);
     unshrink(card) gives the card back as described. */
  // a wide card gives up its rest settings first, a knob at a time, its picture only once it shows its main ones (the
  // fit's order: a wide Sample card narrowed for room lost its picture first, its Sample readout then in the picture's
  // place, where a click opened the sound browser instead of the large view)
  function shrink(card) {
    if (!card._counts || card._fixedOpen) return false;
    const extra = card.hasAttribute("wide") && Number(card.getAttribute("knobs") || card._counts.main) > card._counts.main;
    if (card.getAttribute("picture") !== "none" && !extra) {
      card._dropped = { "knob-x": card.getAttribute("knob-x") };
      for (const k in NO_PICTURE) card.setAttribute(k, NO_PICTURE[k]);
    } else {
      const shown = Number(card.getAttribute("knobs") || card._counts.main);
      if (shown <= 1) return false;
      card.setAttribute("knobs", shown - 1);
      card._shrunk = (card._shrunk || 0) + 1;
      arrowed(card);
    }
    if (card.render) card.render();
    return true;
  }
  function unshrink(card) {
    if (!card._dropped && !card._shrunk) return;
    if (card._dropped) {
      card.removeAttribute("picture");
      for (const [k, v] of Object.entries(card._dropped)) if (v === null) card.removeAttribute(k); else card.setAttribute(k, v);
      card._dropped = null;
    }
    if (card._shrunk) {
      card._shrunk = 0;
      put(card, "knobs", card.hasAttribute("wide") ? card._counts.all : card._counts.main);
      if (!card._arrowed) put(card, "arrows", "none");
      if (card.getAttribute("size") === "all") card.setAttribute("size", "normal");
    }
    if (card.render) card.render();
  }

  // keptFolded(card) and keepFolded(card, on): the player's fold (strip.js); isWide(key): what is kept; keptWide(card) and showWide(card, on), for a strip that narrows a wide card for room
  // and widens it again (strip.js), the kept choice untouched; definePart and part(name, el), a card's or a lane's
  // part (strip.js)
  window.SynthComponent = {
    make: makeView, menu,
    // a setting's control as a card has it, its kind, the choosers wired (bigpicture.js's large view)
    control, kindOf, choosers,
    definePart, part: partOf, isWide: wideAt, keptFolded, keepFolded,
    keptWide: (card) => !!(card._wideKey && wideAt(card._wideKey)),
    shrink, unshrink, fixOpen, isFixedOpen: (card) => !!card._fixedOpen, opened, hidePart, shownOpen,
    // a fixed open card stays wide whatever a strip asks
    showWide: (card, on) => { on = on || !!card._fixedOpen; if (card._wideKey && card.hasAttribute("wide") !== on) setWide(card, on); },
  };
})();
