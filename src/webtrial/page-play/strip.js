/* The one strip part (docs/design/web-ui-trial.md, "The Synth view page"): a lane of the kit (cs-lane) made from a
   description, so a view's lanes are a short list of data. A description:
     id      the lane's id, and the key its fold is kept under
     title   the words on its upright name strip (the kit's own for its kind when left out)
     kind    the kit's lane kind: its colours and width (sources, filters, effects, master, ampenv, filterenv,
             modulation, or any with section=)
     part    its part name, for the hint line and the MCP
     holds   what it holds: "slots" (a group of the picked layer: group sources, filters, effects, amp or eg), "master"
             (the master effects), "modulators" (the modulators in use), "html" (fixed content, the html string), or
             "topic": the cards a topic of the link describes, { cards: [{ code, name, settings, groups }] }, each the
             one component part in its card view, filled here (fill()):
               topic    the topic's name ("layerLane")
               cardsOf  (data) -> its cards now, where the topic holds more than one list (the Layer lane's per layer)
               watch    (redo) -> what else makes it show again (the picked layer)
               cards    the cards' part and key prefix ("layer": "layer.output"), frame the kit card's attributes
               cardPart { name, hint, grow }: each card's part shown while it is wide (component.js definePart); grow
                        true: the part is the card's flexible one, the card taking the room its lane leaves and the
                        part all of it past the settings (component.js partShown)
     parts   names of parts (component.js definePart) at the lane's end, after its cards (the Arp's pattern)
     growParts true: those parts take the room its cards leave, as high as its cards, a gap after them (else at the
             lane's end, as wide as they draw)
     open    the cards' fixed open state (component.js fixOpen): true, or a state of the panel as when= has it
             ("view:play"), while it holds; then each card is in its widest open state with no arrow, and the fitting
             pass never narrows or folds it
     fill    true: the lane the whole row wide; in a row of lanes, the one that takes the room the others leave
     hug     true: in a row beside a lane that fills, only as wide as its cards need (its normal end padding); where
             the row lacks room and no card gives any up, it is the one cut at its edge; alone in its row the whole row
     attrs   the lane's other attributes (idle-when=)
     add     a "+" tile at its end while a slot is free: { head, words }, its menu the types the synth offers there
             (the slots' descriptions); none when left out
     fold    false: no eye (the Mods strip, whose own eye button hides its card instead)
   A list of descriptions in the list is a row: its strips side by side, sharing the row's width (fit()).
   Every other strip folds: the eye at the foot of its name strip folds it to the strip alone and opens it again, kept
   per lane while the page lives. What fills a strip is its holder's: synth.js the slots, mods.js the modulators. */
(function () {
  "use strict";
  const folded = new Map(); // lane id -> folded, while the page lives
  const make = (tag, attrs = {}) => { const e = document.createElement(tag); for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined) e.setAttribute(k, attrs[k]); return e; };
  const SVG = "http://www.w3.org/2000/svg";

  // the eye, as the kit's modulation eye: open while the strip is open, struck through while it is folded
  function eye() {
    const s = document.createElementNS(SVG, "svg");
    for (const [k, v] of Object.entries({ width: 14, height: 10, viewBox: "0 0 18 12", "aria-hidden": "true" })) s.setAttribute(k, v);
    for (const [tag, attrs] of [["path", { d: "M1 6 Q9 -3 17 6 Q9 15 1 6 Z", fill: "none", "stroke-width": 1.6 }], ["circle", { cx: 9, cy: 6, r: 2.4 }],
                                ["path", { class: "slash", d: "M3 11 L15 1", fill: "none", "stroke-width": 1.6, "stroke-linecap": "round" }]]) {
      const p = document.createElementNS(SVG, tag);
      for (const [k, v] of Object.entries(attrs)) p.setAttribute(k, v);
      s.append(p);
    }
    return s;
  }

  /* The lane, not yet in the page: its content made for what it holds; the kit puts a slots lane's children in its
     row of cards (.cs-cards) once it is in the page. */
  function element(desc) {
    const lane = make("cs-lane", Object.assign({ id: desc.id, kind: desc.kind, name: desc.title || null, part: desc.part || null, "data-holds": desc.holds,
                                                 "data-fill": desc.fill ? "" : null, "data-hug": desc.hug ? "" : null }, desc.attrs || {}));
    // the modulators' tile row starts with the kit's eye button (the designer's chosen Hide and Show, 25 December
    // 2026): it hides the chosen modulator's card, the tiles stay
    if (desc.holds === "modulators") lane.append(make("cs-modchips"), make("div", { class: "modcard" }));
    if (desc.holds === "html") lane.innerHTML = desc.html || "";
    lane._desc = desc;
    if (desc.fold === false) return lane;
    const button = make("span", { class: "strip-eye", part: desc.part ? desc.part + ".fold" : null });
    button.append(eye());
    const show = () => {
      const f = !!folded.get(desc.id);
      lane.toggleAttribute("folded", f);
      button.setAttribute("hint", (f ? "Open " : "Fold ") + (desc.title || desc.kind) + (f ? "" : " to its name"));
    };
    button.addEventListener("click", (ev) => {
      ev.stopPropagation(); folded.set(desc.id, !folded.get(desc.id)); show();
      fit(lane); // the lanes of its row share again
    });
    lane._eye = button;
    lane.append(button);
    show();
    return lane;
  }

  /* The lanes of a list of descriptions, into a box (before one of its children, else at its end); returns { id: lane }.
     An entry that is a list is a row: its lanes side by side in one .strip-row, sharing its width by their content
     (style.css), their cards folded together to fit it (fit()). */
  function build(box, list, before) {
    const out = {};
    const made = [];
    for (const entry of list) {
      const row = Array.isArray(entry) ? make("div", { class: "strip-row" }) : null;
      if (row) box.insertBefore(row, before || null);
      for (const d of [].concat(entry)) {
        const lane = element(d);
        if (row) row.append(lane); else box.insertBefore(lane, before || null);
        // the eye again after the kit built the lane: its build moves every child into the row of cards
        if (lane._eye) lane.append(lane._eye);
        follow(lane);
        made.push(d);
        out[d.id] = lane;
      }
      const at = row || out[[].concat(entry)[0].id];
      watchRoom(at, at);
    }
    for (const d of made) if (d.holds === "topic") fill(out[d.id]);
    list = made;
    // a lane idle by a state (idle-when=): the kit marks it at the next change of the panel's state, so once now
    const panel = document.querySelector("cs-panel");
    for (const d of list) {
      const key = String((d.attrs || {})["idle-when"] || "").split(":")[0];
      if (key && panel && window.CS && CS.set) CS.set(key, panel.getAttribute(key));
    }
    return out;
  }

  /* A topic's lane: its cards from the topic, each made again only when its description changed, the others kept (a
     drag in them held), in the topic's order; its parts at its end; then its row made to fit. */
  function fill(lane) {
    const desc = lane._desc, made = new Map(); // code -> { el, text, stop }
    const prefix = desc.cards || desc.id;
    let data = null;
    const parts = (desc.parts || []).map((name) => {
      const el = make("div", { class: "lane-part", "data-grow": desc.growParts ? "" : null });
      lane.append(el);
      return { el, stop: SynthComponent.part(name, el).stop };
    });
    const card = (c) => SynthComponent.make({ name: c.name, settings: c.settings, groups: c.groups }, "card", {
      kind: desc.kind, key: prefix + "." + c.code, part: desc.cardPart && desc.cardPart.name, partHint: desc.cardPart && desc.cardPart.hint,
      partGrow: !!(desc.cardPart && desc.cardPart.grow),
      attrs: Object.assign({ part: prefix + "." + c.code.toLowerCase(), "data-code": c.code }, desc.frame || {}),
    });
    const cardsNow = () => [...lane.children].filter((el) => el.tagName === "CS-CARD");
    function show() {
      if (!data) return;
      const cards = (desc.cardsOf ? desc.cardsOf(data) : data.cards) || [];
      const wire = [];
      const els = cards.map((c) => {
        const text = JSON.stringify(c), have = made.get(c.code);
        if (have && have.text === text) return have.el;
        const m = card(c), entry = { el: m.el, text, stop: () => {} };
        if (have) { have.stop(); lane.insertBefore(m.el, have.el); have.el.remove(); } // in its place: no gap
        made.set(c.code, entry);
        wire.push(() => { entry.stop = m.wire(); });
        return m.el;
      });
      for (const [code, m] of made) if (!cards.some((c) => c.code === code)) { m.stop(); m.el.remove(); made.delete(code); }
      const end = parts.length ? parts[0].el : null;
      els.forEach((el, i) => { const at = cardsNow()[i]; if (at !== el) lane.insertBefore(el, at || end); });
      wire.forEach((w) => w());
      fixOpen();
      if (lane.render) lane.render();
      fit(lane);
    }
    // the cards' fixed open state while the lane's open= holds (component.js fixOpen)
    const opened = () => desc.open === true || (typeof desc.open === "string" && holds(desc.open));
    const fixOpen = () => { const on = opened(); for (const c of cardsNow()) SynthComponent.fixOpen(c, on); };
    Link.subscribe(desc.topic, (d) => { data = d; show(); });
    if (desc.watch) desc.watch(show);
    if (typeof desc.open === "string") Play.onState(desc.open.split(":")[0], () => { if (!data) return; fixOpen(); fit(lane); });
  }
  /* A state of the panel as when= has it, "key:value|value": whether it holds now. */
  function holds(cond) {
    const [key, values] = String(cond).split(":");
    return values !== undefined && values.split("|").includes(Play.state(key));
  }

  /* ---- a row of more cards than it holds (the owner's picks of 26 December) -----------------------------------------
     No scrolling. The lanes of a row (.strip-row) share its width by their content (style.css: each as wide as its
     cards, the room left shared out), so a lane takes what its cards need and no fixed share; a lane alone is a row of
     its own in its box. When the lanes' cards need more than the row's real width, the row gives up room one step at a
     time, from the right (the last lane's last card first), only until it fits:
       a wide card narrows;  a card folds to its head (the kit's folded card: its on/off and its name), never a lane's
       only card;  a lane's only card drops its picture, then shows a knob fewer, the rest reached by its "›"
       (component.js shrink).
     The card last opened or widened (kept) gives up its room last. A click on a folded card opens it and folds another.
     Widths are measured: the kit sets each card's width, the row's from its layout. */
  const px = (v, d) => { const n = parseFloat(v); return isNaN(n) ? d : n; };
  const css = (el) => (typeof getComputedStyle === "function" ? getComputedStyle(el) : null);
  const cardsBox = (lane) => lane.querySelector(":scope > .cs-cards") || lane;
  const itemsOf = (lane) => [...cardsBox(lane).children].filter((el) => !el.hidden && (el.tagName === "CS-CARD" || el.tagName === "CS-ADD" || el.classList.contains("lane-part")));
  const cardsOf = (lane) => itemsOf(lane).filter((el) => el.tagName === "CS-CARD");
  const widthOf = (el) => { const s = css(el); return s ? px(s.width, 0) : 0; };
  /* The width a lane needs: folded, its name strip's; else its padding, its cards' widths as drawn (a folded one's is
     the page's, style.css), its "+", its parts and the gaps. */
  function need(lane) {
    if (lane.hasAttribute("folded")) return widthOf(lane);
    const kids = itemsOf(lane), cs = css(cardsBox(lane)), ls = css(lane);
    const gap = cs ? px(cs.columnGap, 6) : 6;
    const chrome = ls ? px(ls.paddingLeft, 28) + px(ls.paddingRight, 6) : 34;
    const w = kids.reduce((sum, el) => sum + itemWidth(el), 0);
    return chrome + w + gap * Math.max(0, kids.length - 1);
  }
  /* An item's width as drawn, in its own CSS px (a computed width is not scaled by the page's zoom, as a rect is). */
  // a card whose part grows needs its own width (the kit's, its part at its least), not the room it grew into
  const itemWidth = (el) => (el.hasAttribute && el.hasAttribute("data-part-grow") && px(el.style.width, NaN)) ||
    px(css(el) && css(el).width, NaN) || px(el.style.width, NaN) || el.offsetWidth || 0;
  /* A lane's row: its .strip-row's lanes and the room they share, the row's content width less its gaps; a lane in no
     row alone in its own width (0 before the page is laid out, or while its view is hidden). */
  const rowBox = (lane) => (lane.parentElement && lane.parentElement.classList.contains("strip-row") ? lane.parentElement : null);
  function rowOf(lane) {
    const row = rowBox(lane);
    if (!row) return { lanes: [lane], room: widthOf(lane) };
    const lanes = [...row.children].filter((el) => el.tagName === "CS-LANE" && !el.hidden), s = css(row);
    const inner = s ? px(s.width, 0) - px(s.paddingLeft, 0) - px(s.paddingRight, 0) : 0;
    return { lanes, room: inner > 0 ? inner - px(s.columnGap, 0) * (lanes.length - 1) : 0 };
  }
  /* Whether a lane's cards end inside its real inner width, as the row's split laid it out: the last item's right edge
     against the cards' box's right less its padding, as drawn, in CSS px (the viewport's rect over the effective zoom,
     currentCSSZoom, as the kit's boxOf), to a part of a pixel. Not scrollWidth: whole pixels at a zoom, and it counts
     what a card's parts draw past the card, which made the row fold a card more than it needed. True where nothing is
     laid out (a hidden view, a stand-in run without rects). */
  function drawn(lane) {
    const box = cardsBox(lane), items = itemsOf(lane);
    if (!items.length || !box.getBoundingClientRect || !(box.clientWidth > 0)) return true;
    const z = box.currentCSSZoom || 1, b = box.getBoundingClientRect();
    if (!(b.width > 0)) return true;
    const right = Math.max(...items.map((el) => el.getBoundingClientRect().right));
    return right / z <= b.right / z - px((css(box) || {}).paddingRight, 0) + 0.5;
  }
  /* A card's size; folded, its name upright under its lamp where it fits the card's height, else across, the card as
     wide as its name (the kit's folded-w=) */
  function size(card, v) {
    if ((card.getAttribute("size") || "normal") === v) return;
    card.setAttribute("size", v);
    card.removeAttribute("data-across");
    card.removeAttribute("folded-w");
    if (card.render) card.render();
    const t = card._title;
    if (v !== "folded" || !t || !t.clientHeight) return; // no layout: a stand-in run
    if (t.scrollHeight <= t.clientHeight + 0.5) return;
    card.setAttribute("data-across", "");
    if (card.render) card.render();
    // across: the lamp, the name after it whole, and the lamp's margin after the name
    card.setAttribute("folded-w", Math.ceil(t.offsetLeft + t.scrollWidth + (card._dot ? card._dot.offsetLeft : t.offsetLeft)));
    if (card.render) card.render();
  }
  /* Every card of a lane whole again, a wide one as it was kept. */
  function open(lane) {
    for (const c of cardsOf(lane)) { size(c, "normal"); SynthComponent.unshrink(c); SynthComponent.showWide(c, SynthComponent.keptWide(c)); }
  }
  /* The steps a card gives up room by, in order; each true when it took one (a lane's only card never folds). */
  // a fixed open card (a lane's open=) takes none of them
  const narrowWide = (c) => { if (!c.hasAttribute("wide") || SynthComponent.isFixedOpen(c)) return false; SynthComponent.showWide(c, false); return true; };
  const STEPS = [
    narrowWide,
    (c, lane) => { if (cardsOf(lane).length < 2 || c.getAttribute("size") === "folded" || SynthComponent.isFixedOpen(c)) return false; size(c, "folded"); return true; },
    (c, lane) => cardsOf(lane).length === 1 && SynthComponent.shrink(c),
  ];
  /* The steps a folded card that does not fit whole is opened narrower by: from wide, then its picture and a knob at a
     time (shrink, component.js). */
  const NARROW = [narrowWide, (c) => SynthComponent.shrink(c)];
  /* Whether a lane gave up room: a card of it folded, narrowed from its kept wide state, or shrunk (component.js). */
  const gave = (lane) => cardsOf(lane).some((c) => c.getAttribute("size") === "folded" || c._shrunk || c._dropped || (SynthComponent.keptWide(c) && !c.hasAttribute("wide")));
  /* The row's split by need, set on its lanes in its one fitting pass: each open lane as wide as its whole cards need,
     the room left over (or still lacking) to the lanes that gave up room, shared evenly; with none given up, to every
     open lane evenly. So a lane whose cards are whole keeps them whole, and the spare goes to the lane whose cards are
     folded, never left empty beside it. A folded lane, a lane in no row and a row not laid out keep the stylesheet's. */
  function split(lanes, room) {
    if (!lanes.length || !rowBox(lanes[0])) return;
    for (const l of lanes) { l.style.flex = ""; l.style.width = ""; }
    // a row with one lane shown (the others hidden by a state) keeps the stylesheet's: its split of before let go
    if (lanes.length < 2 || !room) return;
    // with none given up, a lane that fills (fill=) takes the room left, the others keep their need at their end; a
    // lack with none given up falls on the lanes that hug (hug=), cut at their edge
    const open = lanes.filter((l) => !l.hasAttribute("folded")), giving = open.filter(gave), filling = open.filter((l) => l.hasAttribute("data-fill"));
    if (!open.length) return;
    const needs = new Map(open.map((l) => [l, need(l)]));
    const spare = room - lanes.reduce((sum, l) => sum + (needs.has(l) ? needs.get(l) : need(l)), 0);
    const hugging = open.filter((l) => l.hasAttribute("data-hug"));
    const takers = giving.length ? giving : spare < 0 && hugging.length ? hugging : filling.length ? filling : open;
    for (const l of open) {
      l.style.flex = "none";
      l.style.width = Math.max(0, needs.get(l) + (takers.includes(l) ? spare / takers.length : 0)) + "px";
    }
  }
  /* The row of `lane` (a lane or a .strip-row) made to fit, from open. */
  function fit(at) {
    const first = at.classList && at.classList.contains("strip-row") ? [...at.children].find((el) => el.tagName === "CS-LANE") : at;
    if (!first) return;
    const { lanes, room } = rowOf(first);
    const unfolded = lanes.filter((l) => !l.hasAttribute("folded"));
    unfolded.forEach(open);
    watchItems(lanes);
    split(lanes, room);
    if (!room) return; // no layout (a stand-in run without widths, a hidden view)
    // by the widths, and where the page is laid out, by what it draws: nothing cut at a strip's edge (drawn)
    const short = () => lanes.reduce((sum, l) => sum + need(l), 0) > room + 0.5;
    if (!short() && unfolded.every(drawn)) return;
    // from the right: the last lane's last card first; the kept ones (the card last opened or widened) after all others.
    // A lane gives up room only while the row lacks it or its own cards are cut, so one lane's cut never folds another's
    // cards; the split follows each step
    const lacks = (l) => short() || !drawn(l);
    const keep = (l) => (cardsOf(l).includes(l._keep) ? l._keep : null);
    const order = (kept) => unfolded.slice().reverse().flatMap((l) => cardsOf(l).reverse().filter((c) => (c === keep(l)) === kept).map((c) => [c, l]));
    // each card's whole width, measured once, open, before anything folds
    const whole = new Map(unfolded.flatMap((l) => cardsOf(l).map((c) => [c, itemWidth(c)])));
    for (const kept of [false, true])
      for (const step of STEPS)
        for (const [c, l] of order(kept))
          while (lacks(l) && step(c, l)) split(lanes, room);
    // then, by those widths against the room as split at the end, folded cards open again from the left (the owner's
    // "fold from the right"); one that does not fit whole opens narrowed step by step, and where the row still does not
    // fit it folds back and reopening stops. The folds follow the widths, not the order the steps and the layout ran in
    const total = () => lanes.reduce((sum, l) => sum + need(l), 0);
    const folds = unfolded.flatMap((l) => cardsOf(l).filter((c) => c.getAttribute("size") === "folded" && whole.has(c)));
    const fits = () => total() <= room + 0.5;
    // the card open, narrowed until the row fits; folded back as it was where it never does
    const narrowed = (c) => {
      const wide = c.hasAttribute("wide");
      size(c, "normal");
      for (const step of NARROW) while (!fits() && step(c)) split(lanes, room);
      split(lanes, room);
      if (fits()) return true;
      SynthComponent.unshrink(c); SynthComponent.showWide(c, wide); size(c, "folded"); split(lanes, room);
      return false;
    };
    for (const c of folds) {
      if (total() - itemWidth(c) + whole.get(c) > room + 0.5) { if (narrowed(c)) continue; break; }
      size(c, "normal");
      split(lanes, room);
    }
  }
  /* A row's room watched: when its width changes (the view shown, the window), or a card in it changes size by
     something other than the fit (the kit drew it after the fit measured, a font came in), it fits again, once a frame.
     The fit's own steps end at the sizes they settle on, which the observer then reports no more. */
  function watchRoom(box, at) {
    if (!box || typeof ResizeObserver !== "function") return;
    let queued = false;
    const ro = new ResizeObserver(() => {
      if (queued) return;
      queued = true;
      requestAnimationFrame(() => { queued = false; fit(at); });
    });
    ro.observe(box);
    box._roomWatch = ro;
  }
  // the items of a row's lanes watched by its room's observer (observe() again is a no-op), after each fit
  function watchItems(lanes) {
    for (const l of lanes) {
      const ro = (rowBox(l) || l)._roomWatch;
      if (ro) for (const el of itemsOf(l)) ro.observe(el);
    }
  }
  /* A strip's clicks: a folded card opened, a card widened or narrowed (card-size, component.js) becomes the one that
     stays; then its row fits again. */
  function follow(lane) {
    let opening = null;
    const refit = (card) => {
      lane._keep = card;
      fit(lane);
    };
    lane.addEventListener("click", (ev) => {
      const c = ev.target.closest && ev.target.closest("cs-card");
      opening = c && c.getAttribute("size") === "folded" ? c : null;
    }, true);
    lane.addEventListener("click", () => {
      if (!opening) return;
      const c = opening; opening = null;
      size(c, "normal"); // the kit's own click opened it already
      refit(c);
    });
    lane.addEventListener("card-size", (ev) => refit(ev.target.closest ? ev.target.closest("cs-card") : null));
  }

  window.SynthStrip = { element, build, isFolded: (id) => !!folded.get(id), need, drawn, open, fit, follow };
})();
