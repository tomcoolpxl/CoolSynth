/* The one strip part (docs/design/screen.md, "The Synth view page"): a lane of the kit (cs-lane) made from a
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
     partsIn the id of a box outside the lane its parts go in instead (lanes.js's Arp window beside the lens): not in
             the row's fit, the box idle with the lane
     growParts true: those parts take the room its cards leave, as high as its cards, a gap after them (else at the
             lane's end, as wide as they draw)
     open    the cards' fixed open state (component.js fixOpen): true, or a state of the panel as when= has it
             ("view:play"), while it holds; then each card is in its widest open state with no arrow, and the fitting
             pass narrows or folds it only where its row lacks room after every other step (release)
     fill    true: the lane the whole row wide; in a row of lanes, the one that takes the room the others leave
     hug     true: in a row beside a lane that fills, only as wide as its cards need (its normal end padding); where
             the row lacks room and no card gives any up, it is the one cut at its edge; alone in its row the whole row
     movesTo the id of a lane in another row: while its own row cannot hold it beside the others (their cards whole,
             the parts that grow at their least), it leaves that row for the end of that lane's row, and comes back
             when it fits again (settle()); there it is a guest: the row's own lanes take its spare room first
     spread  true: the room its row leaves past its whole cards goes into their controls' pitch (the Arp, lanes.js)
     pad     a topic lane's distance from its cards to its top and foot, in px (else the stylesheet's 6)
     attrs   the lane's other attributes (idle-when=)
     add     a "+" tile at its end while a slot is free: { head, words }, its menu the types the synth offers there
             (the slots' descriptions); none when left out
     fold    false: no eye (the Mods strip, whose own eye button hides its card instead)
   A list of descriptions in the list is a row: its strips side by side, sharing the row's width (fit()); a row whose
   lanes are all shown by one state (when=) is shown by it instead of them.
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
    // its tag's click (the kit's lane fold()): every card with a "‹ Fold" folded by the player, or opened again when all
    // are folded (the panel's tag), then the row fits
    lane.fold = () => {
      const cards = cardsOf(lane).filter((c) => c._fold);
      if (!cards.length) return;
      const all = cards.every((c) => c.getAttribute("size") === "folded");
      for (const c of cards) SynthComponent.keepFolded(c, !all);
      fit(lane);
    };
    // its cards' height from their frame, which a folded lane keeps (style.css); a topic lane's distance from its
    // cards to its top and foot (pad, else the stylesheet's)
    if (desc.frame && desc.frame.height) lane.style.setProperty("--lane-card-h", desc.frame.height + "px");
    if (typeof desc.pad === "number") lane.style.setProperty("--lane-frame-pad", desc.pad + "px");
    if (desc.fold === false) return lane;
    const button = make("span", { class: "strip-eye", part: desc.part ? desc.part + ".fold" : null });
    button.append(eye());
    // its name as its tag letters it (the kit's own words for its kind where it has no title, "Arp")
    const name = () => desc.title || (lane._tag && lane._tag.textContent) || desc.kind;
    const show = () => {
      const f = !!folded.get(desc.id);
      lane.toggleAttribute("folded", f);
      button.setAttribute("hint", (f ? "Open " : "Fold ") + name() + (f ? "" : " to its name"));
    };
    lane._showFold = show;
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
        if (lane._eye) { lane.append(lane._eye); lane._showFold(); }
        follow(lane);
        made.push(d);
        out[d.id] = lane;
        // its home row, the lanes' order there, and those of it that may move (settle)
        if (row) {
          lane._home = row;
          (row._order = row._order || []).push(lane);
          if (d.movesTo) (row._movers = row._movers || []).push(lane);
        }
      }
      // a row whose lanes are all shown by one state is shown by it instead (so the fit's measure of a view, which shows
      // the parts beside the views that belong to it, shows the row with its lanes, shared/editor.js)
      if (row) {
        const when = [].concat(entry).map((d) => (d.attrs || {}).when);
        if (when[0] && when.every((w) => w === when[0])) {
          row.setAttribute("when", when[0]);
          for (const d of [].concat(entry)) out[d.id].removeAttribute("when");
        }
      }
      const at = row || out[[].concat(entry)[0].id];
      watchRoom(at, at);
      fitted.push(at);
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
    // its parts at its end, or in the box partsIn names (outside the row: the row's fit leaves them out), that box idle
    // as the lane is (its idle-when=)
    const away = desc.partsIn ? document.getElementById(desc.partsIn) : null;
    if (away) {
      away.setAttribute("data-parts-of", lane.id);
      if (lane.getAttribute("idle-when")) away.setAttribute("idle-when", lane.getAttribute("idle-when"));
    }
    const parts = (desc.parts || []).map((name) => {
      const el = make("div", { class: "lane-part", "data-grow": desc.growParts ? "" : null });
      (away || lane).append(el);
      const p = SynthComponent.part(name, el);
      el._least = p.width; // a part that grows: its least width (component.js definePart)
      return { el, stop: p.stop };
    });
    // a card the topic gives a picture (the Layer lane's: picture, its key in the topic pictures) lays its knobs out
    // after it, as the kit's: the frame's first knob's place is for a card without one
    const frameOf = (c) => { const f = Object.assign({}, desc.frame || {}); if (c.picture) delete f["knob-x"]; return f; };
    const card = (c) => SynthComponent.make({ name: c.name, settings: c.settings, groups: c.groups, picture: c.picture }, "card", {
      kind: desc.kind, key: prefix + "." + c.code, part: desc.cardPart && desc.cardPart.name, partHint: desc.cardPart && desc.cardPart.hint,
      partGrow: !!(desc.cardPart && desc.cardPart.grow),
      attrs: Object.assign({ part: prefix + "." + c.code.toLowerCase(), "data-code": c.code }, frameOf(c)),
    });
    const cardsNow = () => [...lane.children].filter((el) => el.tagName === "CS-CARD");
    // the cards of the topic's other list (the other layer's, cardsOf), out of the page and unwired, by their
    // description: put back as they are when that list shows again; let go when the topic's data changes
    const kept = new Map(); // text -> entry
    function show() {
      if (!data) return;
      const cards = (desc.cardsOf ? desc.cardsOf(data) : data.cards) || [];
      const wire = [];
      const els = cards.map((c) => {
        const text = JSON.stringify(c), have = made.get(c.code);
        if (have && have.text === text) return have.el;
        // a control of it held: made again once let go (link.js held)
        if (have && Link.held(have.el)) { Link.afterHold(show); return have.el; }
        const entry = kept.get(text) || (() => { const m = card(c), e = { el: m.el, text, stop: () => {} }; e.wire = () => { e.stop = m.wire(); }; return e; })();
        kept.delete(text);
        if (have) { have.stop(); lane.insertBefore(entry.el, have.el); have.el.remove(); kept.set(have.text, have); } // in its place: no gap
        made.set(c.code, entry);
        wire.push(entry.wire);
        return entry.el;
      });
      for (const [code, m] of made) if (!cards.some((c) => c.code === code)) { if (Link.held(m.el)) { Link.afterHold(show); continue; } m.stop(); m.el.remove(); made.delete(code); kept.set(m.text, m); }
      // the cards go before the lane's parts at its end; a part in another box (partsIn) is no anchor
      const end = (parts.find((p) => p.el.parentElement === lane) || {}).el || null;
      els.forEach((el, i) => { const at = cardsNow()[i]; if (at !== el) lane.insertBefore(el, at || end); });
      wire.forEach((w) => w());
      fixOpen();
      if (lane.render) lane.render();
      fit(lane);
    }
    // the cards' fixed open state while the lane's open= holds (component.js fixOpen)
    const opened = () => desc.open === true || (typeof desc.open === "string" && holds(desc.open));
    const fixOpen = () => { const on = opened(); for (const c of cardsNow()) SynthComponent.fixOpen(c, on); };
    lane._fixOpen = fixOpen; // again at each fit, for a card that gave its fixed open state up for room (release)
    lane._fixedNow = opened; // whether its cards are fixed open now (a narrowed one widened again, giveWay)
    Link.subscribe(desc.topic, (d) => { data = d; kept.clear(); show(); });
    if (desc.watch) desc.watch(show);
    // its state changed: the lane fitted again where its cards' fixed open state changes; a hidden lane is left as it is
    // and fitted when shown, if it differs then (fit, watchRoom), so a view switch leaving the Arp draws nothing of it
    const differs = () => { const on = opened(); return cardsNow().some((c) => SynthComponent.isFixedOpen(c) !== on); };
    if (typeof desc.open === "string") Play.onState(desc.open.split(":")[0], () => {
      if (!data || !differs()) return;
      if (laidOut(rowBox(lane) || lane)) { fixOpen(); fit(lane); } else (rowBox(lane) || lane)._missed = true;
    });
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
     A fixed open card (open=) gives up room only after all those steps, and after a lane that may move has moved
     (settle): narrowed first, its arrow back, then folded (release).
     The card last opened or widened (kept) gives up its room last. A click on a folded card opens it and folds another.
     Widths are measured: the kit sets each card's width, the row's from its layout. */
  const px = (v, d) => { const n = parseFloat(v); return isNaN(n) ? d : n; };
  const css = (el) => (typeof getComputedStyle === "function" ? getComputedStyle(el) : null);
  const cardsBox = (lane) => lane.querySelector(":scope > .cs-cards") || lane;
  // its cards, its "+", a mix block between two sources (of fixed width, as a "+") and its parts
  const itemsOf = (lane) => [...cardsBox(lane).children].filter((el) => !el.hidden && (el.tagName === "CS-CARD" || el.tagName === "CS-ADD" || el.tagName === "CS-COMBINE" || el.classList.contains("lane-part")));
  const cardsOf = (lane) => itemsOf(lane).filter((el) => el.tagName === "CS-CARD");
  const widthOf = (el) => { const s = css(el); return s ? px(s.width, 0) : 0; };
  /* The width a lane needs: folded, its name strip's; else its padding, its cards' widths as drawn (a folded one's is
     the page's, style.css), its "+", its parts and the gaps. */
  function need(lane) {
    const known = F && F.lanes.get(lane);
    if (lane.hasAttribute("folded")) return known && known.folded !== undefined ? known.folded : widthOf(lane);
    const kids = itemsOf(lane), cs = known ? null : css(cardsBox(lane)), ls = known ? null : css(lane);
    const gap = known ? known.gap : cs ? px(cs.columnGap, 6) : 6;
    const chrome = known ? known.chrome : ls ? px(ls.paddingLeft, 28) + px(ls.paddingRight, 6) : 34;
    const w = kids.reduce((sum, el) => sum + itemWidth(el), 0);
    return chrome + w + gap * Math.max(0, kids.length - 1);
  }
  /* An item's width as drawn, in its own CSS px (a computed width is not scaled by the page's zoom, as a rect is). */
  // a card whose part grows needs its own width (the kit's, its part at its least), not the room it grew into; a
  // lane's part that grows its least (its definePart width, a token), not the room it grew into
  // the attributes the kit's card geometry() reads its width from
  const GEOMETRY = ["size", "knobs", "normal-knobs", "width", "folded-w", "picture", "picture-w", "picture-x", "pitch", "side", "arrows",
    "knob-x", "tail", "more", "rows", "across", "more-pitch", "more-x", "more-pad", "more-note", "more-note-w"];
  function itemWidth(el) {
    if (el.classList && el.classList.contains("lane-part") && el.hasAttribute("data-grow")) {
      const w = typeof el._least === "function" ? el._least(el) : el._least;
      return w > 0 ? w : 0;
    }
    // in a fit (F): a card's width as the kit draws it, from its attributes (its geometry, which its drawing sets as its
    // width), another item's as measured when the fit began; no layout read
    if (F) {
      if (el.tagName === "CS-CARD" && typeof el.geometry === "function") {
        const set = el.hasAttribute("data-part-grow") && px(el.style.width, NaN);
        if (set) return set;
        // the same attributes, the same width: worked out once a fit (the steps ask it many times)
        const key = GEOMETRY.map((a) => el.getAttribute(a)).join("|"), known = F.widths.get(el);
        if (known && known.key === key) return known.w;
        const g = el.geometry(), w = el.size === "all" ? el._normalW || g.w : g.w;
        F.widths.set(el, { key, w });
        return w;
      }
      if (F.items.has(el)) return F.items.get(el);
    }
    return (el.hasAttribute && el.hasAttribute("data-part-grow") && px(el.style.width, NaN)) ||
      px(css(el) && css(el).width, NaN) || px(el.style.width, NaN) || el.offsetWidth || 0;
  }
  /* A lane's row: its .strip-row's lanes and the room they share, the row's content width less its gaps; a lane in no
     row alone in its own width (0 before the page is laid out, or while its view is hidden). */
  const rowBox = (lane) => (lane.parentElement && lane.parentElement.classList.contains("strip-row") ? lane.parentElement : null);
  function rowOf(lane) {
    const row = rowBox(lane);
    if (F && F.row === (row || lane)) return { lanes: F.shown, room: F.room };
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
    // in a fit: by the numbers, its cards' need against the width the split gave it (the row's room where none)
    if (F && F.lanes.has(lane)) return need(lane) <= (px(lane.style.width, 0) || F.room) + 0.5;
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
    if (v !== "folded") return;
    // a name folded before in this look and zoom, on a card of this height: across or not, and its width, as measured then
    const key = foldKey(card), known = key && folds.get(key);
    if (known !== undefined) {
      if (known) { card.setAttribute("data-across", ""); card.setAttribute("folded-w", known); if (card.render) card.render(); }
      return;
    }
    // a folded card's name is measured as drawn: drawn now while the fit holds its drawing back (later)
    if (card._drawNow) card._drawNow();
    const t = card._title;
    if (!t || !t.clientHeight) return; // no layout: a stand-in run
    if (t.scrollHeight <= t.clientHeight + 0.5) { if (key) folds.set(key, 0); return; }
    card.setAttribute("data-across", "");
    if (card.render) card.render();
    // across: the lamp, the name after it whole, and the lamp's margin after the name
    const w = Math.ceil(t.offsetLeft + t.scrollWidth + (card._dot ? card._dot.offsetLeft : t.offsetLeft));
    card.setAttribute("folded-w", w);
    if (card.render) card.render();
    if (key) folds.set(key, w);
  }
  /* What a folded card's name was measured to (size): 0 upright, else the width across, by its name, its look, the page's
     zoom and what sets the card's height; measured again when a font comes in. */
  const folds = new Map();
  if (document.fonts && document.fonts.addEventListener) document.fonts.addEventListener("loadingdone", () => folds.clear());
  function foldKey(card) {
    const t = card._title;
    if (!t) return null;
    const panel = card.closest && card.closest("cs-panel");
    return [t.textContent, panel && panel.getAttribute("look"), panel && panel.style.zoom, document.body.style.zoom,
            card.getAttribute("rows"), card.getAttribute("picture"), card.getAttribute("variant")].join("|");
  }
  /* The parts that grow (stretchy): a lane's (growParts) and a card's (cardPart grow) while they show. */
  const growPartsOf = (lane) => [...cardsBox(lane).children].filter((el) => el.classList && el.classList.contains("lane-part") && el.hasAttribute("data-grow"));
  const isStretchy = (el) => (el.classList && el.classList.contains("lane-part") && el.hasAttribute("data-grow")) ||
    (el.tagName === "CS-CARD" && el.hasAttribute("data-part-grow") && el.hasAttribute("wide") && !el._partHidden);
  // a stretchy part hidden for room, and shown again
  const hideStretchy = (el, on) => { if (el.tagName === "CS-CARD") return SynthComponent.hidePart(el, on); if (el.hidden === on) return false; el.hidden = on; return true; };
  /* Every card of a lane whole again, a wide one as it was kept, a fixed open one fixed open again (open=), its parts
     that grow shown; a card the player folded stays folded (component.js keptFolded). */
  function open(lane) {
    if (lane._fixOpen) lane._fixOpen();
    for (const p of growPartsOf(lane)) p.hidden = false;
    for (const c of cardsOf(lane)) {
      c._released = false; size(c, SynthComponent.keptFolded(c) ? "folded" : "normal"); SynthComponent.unshrink(c); SynthComponent.hidePart(c, false); SynthComponent.showWide(c, SynthComponent.keptWide(c));
    }
  }
  /* The steps a card gives up room by, in order; each true when it took one (a lane's only card never folds). */
  // a fixed open card (a lane's open=) takes none of them
  // true only where it narrowed (a card wide with no arrow of its own, as the Output card let go by release, stays)
  const narrowWide = (c) => { if (!c.hasAttribute("wide") || SynthComponent.isFixedOpen(c)) return false; SynthComponent.showWide(c, false); return !c.hasAttribute("wide"); };
  const STEPS = [
    narrowWide,
    (c, lane) => { if (cardsOf(lane).length < 2 || c.getAttribute("size") === "folded" || SynthComponent.isFixedOpen(c)) return false; size(c, "folded"); return true; },
    (c, lane) => cardsOf(lane).length === 1 && c.getAttribute("size") !== "folded" && SynthComponent.shrink(c),
  ];
  /* The steps a folded card that does not fit whole is opened narrower by: from wide, then its picture and a knob at a
     time (shrink, component.js). */
  const NARROW = [narrowWide, (c) => SynthComponent.shrink(c)];
  /* A fixed open card gives its state up for room only where the row lacks room with every other card's room given
     and its lanes that may move gone (settle): narrowed to its main settings with its arrow back, so it can be opened
     again; then the steps above as any card (fit). Fixed open again at the next fit (open). */
  const release = (c) => {
    if (!SynthComponent.isFixedOpen(c)) return false;
    SynthComponent.fixOpen(c, false);
    SynthComponent.showWide(c, false);
    c._released = true;
    return true;
  };
  /* Whether a lane gave up room: a card of it folded, narrowed from its kept wide or fixed open state, or shrunk
     (component.js). */
  const givenUp = (c) => !!(c._shrunk || c._dropped || c._released || (SynthComponent.keptWide(c) && !c.hasAttribute("wide")));
  const gave = (lane) => growPartsOf(lane).some((p) => p.hidden) || cardsOf(lane).some((c) => c.getAttribute("size") === "folded" || c._partHidden || givenUp(c));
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
    // a lane that fills in a row it joined (a guest, settle) only where none of the row's own fills
    const open = lanes.filter((l) => !l.hasAttribute("folded")), giving = open.filter(gave), fills = open.filter((l) => l.hasAttribute("data-fill"));
    const filling = fills.some((l) => !isGuest(l)) ? fills.filter((l) => !isGuest(l)) : fills;
    if (!open.length) return;
    const needs = new Map(open.map((l) => [l, need(l)]));
    const spare = room - lanes.reduce((sum, l) => sum + (needs.has(l) ? needs.get(l) : need(l)), 0);
    const hugging = open.filter((l) => l.hasAttribute("data-hug"));
    // room left over where some gave up room goes first to the lanes with a part that grows still shown (the Arp's
    // pattern), which take it in, else to those that gave; either way the row's own before a guest
    const own = (ls) => (spare > 0 && ls.some((l) => !isGuest(l)) ? ls.filter((l) => !isGuest(l)) : ls);
    const usable = spare > 0 && giving.length ? open.filter((l) => itemsOf(l).some(isStretchy)) : [];
    const takers = usable.length ? own(usable)
      : giving.length ? own(giving) : spare < 0 && hugging.length ? hugging : filling.length ? filling : open;
    for (const l of open) {
      l.style.flex = "none";
      l.style.width = Math.max(0, needs.get(l) + (takers.includes(l) ? spare / takers.length : 0)) + "px";
    }
  }
  /* ---- a lane that moves (movesTo) ---------------------------------------------------------------------------------
     The order a row too tight gives up room in: the parts that grow shrink to their least (need() counts them so), then
     a lane that may move leaves for the end of the row it names, then the cards narrow and fold, the fixed open ones
     let go (release), and only then the parts that grow hide; a card the player opened gives up nothing (giveWay). Where a lane is is decided at its home row's every fit, from the widths its lanes need
     whole, wherever it is now, never from how they were laid out last, so the move does not swing back and forth; a fit
     of the row it joined decides at its home row. A lane hidden by a state is at home; a home row not laid out (a
     hidden view) keeps it where it is. */
  const isGuest = (l) => !!(l._home && l.parentElement !== l._home);
  const lanesIn = (row) => [...row.children].filter((el) => el.tagName === "CS-LANE");
  const targetOf = (m) => { const t = document.getElementById(m._desc.movesTo); return t ? rowBox(t) : null; };
  // hidden: by its state where it has one (when=), now, whether or not the kit has marked it yet
  const hiddenNow = (l) => (l.getAttribute("when") ? !holds(l.getAttribute("when")) : l.hidden);
  let settling = false;
  // whether the home row holds the lane beside its other shown lanes, each with its cards whole; null where not laid out
  function holdsAtHome(home, m) {
    const s = css(home), inner = s ? px(s.width, 0) - px(s.paddingLeft, 0) - px(s.paddingRight, 0) : 0;
    if (!(inner > 0)) return null;
    const lanes = lanesIn(home).filter((l) => !hiddenNow(l) && l !== m).concat(m);
    const was = F;
    F = numbersOf(home, lanes, inner);
    try {
      for (const l of lanes) if (!l.hasAttribute("folded")) open(l);
      const total = lanes.reduce((sum, l) => sum + need(l), 0) + px(s.columnGap, 0) * (lanes.length - 1);
      return total <= inner + 0.5;
    } finally { F = was; }
  }
  // the lane in a row: at home in its place among the row's own lanes, else at the end of the row it joins
  function place(m, row) {
    if (m.parentElement === row) return;
    const home = m._home;
    if (row === home) row.insertBefore(m, home._order.slice(home._order.indexOf(m) + 1).find((l) => l.parentElement === home) || null);
    else row.append(m);
    m.toggleAttribute("data-guest", row !== home);
  }
  function settle(home) {
    settling = true;
    // every card of the rows it settles drawn once, when all is settled (later)
    const all = [home].concat(home._movers.map(targetOf).filter(Boolean)).flatMap(lanesIn).concat(home._movers);
    const held = later([...new Set(all)].flatMap(cardsOf));
    try {
      const rows = [home];
      for (const m of home._movers) {
        const target = targetOf(m);
        if (!target || target === home) continue;
        if (!rows.includes(target)) rows.push(target);
        const fits = hiddenNow(m) ? true : holdsAtHome(home, m);
        if (fits !== null) place(m, fits ? home : target);      }
      for (const r of rows) { const first = lanesIn(r)[0]; if (first) fitRow(first); }
    } finally { settling = false; held(); }
  }

  /* The row of `at` (a lane or a .strip-row) made to fit, from open; a row with a lane that may move, or a lane that
     moved into it, settled first (settle). */
  // a row not laid out (its view hidden, a state hiding it) is not fitted: with no room to fit to, the fit opened every
  // card and drew it again for nothing (a layer switch drew the hidden Arp row's cards again); marked, it is fitted when
  // shown again (watchRoom)
  const fittedAt = (box) => { box._fitWidth = box.clientWidth; }; // the width it is fitted to (watchRoom)
  function fit(at) {
    const row = at.classList && at.classList.contains("strip-row") ? at : rowBox(at);
    const first = row ? lanesIn(row)[0] : at;
    if (!first) return;
    if (!laidOut(row || at)) { (row || at)._missed = true; return; } // fitted when shown again (watchRoom)
    (row || at)._missed = false;
    if (row && !settling) {
      const homes = (row._movers && row._movers.length ? [row] : []).concat(lanesIn(row).filter(isGuest).map((l) => l._home));
      if (homes.length) { [...new Set(homes)].forEach(settle); fittedAt(row); return; }
    }
    fitRow(first);
    fittedAt(row || at);
  }
  /* ---- a card the player opens (its arrow) wins its row's room ----------------------------------------------------
     A card narrowed for room (by knobs, its picture, its fixed open state let go, its kept wide state) opens whole by its
     arrow (component.js), as a card with rest settings widens; that card then wins: the rest of its row gives way, in
     the row's own order (giveWay), and its arrow, turned, puts the row back. One such card a row, kept while the page
     lives by its key (its wide state's); where even all the rest gives way it does not fit, it is let go and its arrow
     is not offered (data-no-open, style.css). */
  const won = new Map(); // a card's key -> opened by the player
  const keyOf = (c) => c._wideKey || null;
  function setWon(card, on, lane) {
    const key = keyOf(card);
    if (!key) return;
    if (!on) { won.delete(key); return; }
    const row = rowBox(lane);
    for (const l of row ? lanesIn(row) : [lane]) for (const c of cardsOf(l)) won.delete(keyOf(c));
    won.set(key, true);
  }
  /* A lane with spread= (the Arp, lanes.js): its cards at their frame's pitch while the row
     fits, then, where every card of it shows whole, the room its row leaves past them shared into the pitch of their
     controls, an equal whole px each. */
  const pitchOf = (l) => Number((l._desc.frame || {}).pitch) || 0;
  const setPitch = (c, p) => { if (Number(c.getAttribute("pitch")) === p) return; c.setAttribute("pitch", p); if (c.render) c.render(); };
  const spreads = (lanes) => lanes.filter((l) => l._desc && l._desc.spread && pitchOf(l));
  function spread(lanes, room) {
    for (const l of spreads(lanes)) {
      const cards = cardsOf(l);
      if (!room || l.hasAttribute("folded") || cards.some((c) => c.getAttribute("size") === "folded" || givenUp(c))) continue;
      const width = lanes.length > 1 ? px(l.style.width, 0) : room;
      const places = cards.reduce((sum, c) => sum + (Number(c.getAttribute("knobs")) || (c._counts ? c._counts.all : 0)), 0);
      const more = places ? Math.floor((width - need(l)) / places) : 0;
      if (more > 0) for (const c of cards) setPitch(c, pitchOf(l) + more);
    }
  }
  function fitRow(first) {
    if (!laidOut(rowBox(first) || first)) return; // a row it settles with that is not shown (fit)
    const { lanes, room } = rowOf(first);
    // what the fit reads it reads here, once: the row's room, each lane's padding and gap, the items that are no card;
    // from here on it runs on numbers (F) and writes, and the layout is read again only after it
    const was = F;
    F = numbersOf(rowBox(first) || first, lanes, room);
    // its cards drawn once, as the fit ends, each only where it changed (later); not between its tries (fitWhole)
    const held = later(lanes.flatMap(cardsOf));
    try {
      for (const l of spreads(lanes)) for (const c of cardsOf(l)) setPitch(c, pitchOf(l));
      fitWhole(first);
      spread(lanes, room);
    } finally { F = was; held(); }
  }
  /* The numbers a fit runs on (F), read once as it begins: the row (or lone lane) and its shown lanes, its room, each
     lane's padding and gap and its folded width, and the widths of the items that are no card (a "+", a mix block, a
     lane's part that does not grow); a card's width is its geometry's (itemWidth). */
  let F = null;
  function numbersOf(row, shown, room) {
    const lanes = new Map(), items = new Map();
    for (const l of shown) {
      const cs = css(cardsBox(l)), ls = css(l);
      lanes.set(l, { gap: cs ? px(cs.columnGap, 6) : 6, chrome: ls ? px(ls.paddingLeft, 28) + px(ls.paddingRight, 6) : 34,
                     folded: l.hasAttribute("folded") ? widthOf(l) : undefined });
      for (const el of [...cardsBox(l).children])
        if (el.tagName !== "CS-CARD" && !(el.classList && el.classList.contains("lane-part") && el.hasAttribute("data-grow")))
          items.set(el, px(css(el) && css(el).width, NaN) || px(el.style.width, NaN) || el.offsetWidth || 0);
    }
    return { row, shown, room, lanes, items, widths: new Map() };
  }
  function fitWhole(first) {
    const { lanes, room } = rowOf(first);
    const unfolded = lanes.filter((l) => !l.hasAttribute("folded"));
    const cards = unfolded.flatMap(cardsOf);
    let winner = cards.find((c) => won.get(keyOf(c))) || null;
    for (const c of cards) c.removeAttribute("data-no-open");
    if (!giveWay(lanes, unfolded, room, winner) && winner) {
      won.delete(keyOf(winner));
      winner = null;
      giveWay(lanes, unfolded, room, null);
    }
    if (!room) return;
    // the arrows that would open a card narrowed for room: offered only where the rest of the row can give way to it
    // (each tried as the winner, then the row as it was)
    const asks = cards.filter((c) => c !== winner && givenUp(c) && c.getAttribute("arrows") === "one" && c.getAttribute("size") !== "folded");
    if (!asks.length) return;
    const cannot = asks.filter((c) => !giveWay(lanes, unfolded, room, c));
    giveWay(lanes, unfolded, room, winner);
    for (const c of cannot) c.setAttribute("data-no-open", "");
  }
  /* The row made to fit, from open, the card W (the player's, or null) whole and never giving up room; true when it fits.
     The order a row too tight gives way in, each step only while it still lacks room: the parts that grow at their
     least (need() counts them so); a lane that may move gone (settle, before this); cards narrow and fold (STEPS); the
     fixed open ones let go (release) and the steps again; only then the parts that grow hidden, from the right (the
     owner's pick of 27 December, "Pictures stay"; a card the player opened may so hide them). Then what is left
     over goes back, in the opposite order, from the left: folded cards open, narrowed cards widen, hidden parts that
     grow show, each only where the row still fits, so no band is left empty while a card there is narrowed. */
  function giveWay(lanes, unfolded, room, W) {
    const held = later(unfolded.flatMap(cardsOf));
    try { return giveWayNow(lanes, unfolded, room, W); } finally { held(); }
  }
  /* The kit draws a card whole again at each attribute set, and a fit sets many on each card, step by step: while it
     runs, a card's drawing only takes its width from the kit's own geometry (all the fit measures by), and each card
     changed is drawn once when it ends. Returns the function that ends it. */
  // A card that ends the fit with the attributes it began with keeps its drawing and its inline style as they were:
  // not drawn again (a fit opens every card and gives the room up again, mostly to where it was)
  const attrsOf = (c) => [...c.attributes].filter((a) => a.name !== "style").map((a) => a.name + "=" + a.value).join("\n");
  function later(cards) {
    const owned = [], due = new Set(), before = new Map();
    for (const c of cards) {
      if (typeof c.geometry !== "function" || typeof c.render !== "function" || c._drawNow) continue;
      const own = Object.prototype.hasOwnProperty.call(c, "render") ? c.render : null, draw = c.render;
      owned.push([c, own]);
      before.set(c, [attrsOf(c), c.style.cssText]);
      c._drawNow = () => { due.delete(c); c._drawnSince = true; draw.call(c); };
      c.render = function () {
        if (!this._in) return;
        due.add(this);
        const g = this.geometry();
        this.style.width = (this.size === "all" ? this._normalW || g.w : g.w) + "px";
      };
    }
    return () => {
      for (const [c, own] of owned) { if (own) c.render = own; else delete c.render; delete c._drawNow; }
      for (const c of due) {
        const [attrs, style] = before.get(c);
        if (attrsOf(c) === attrs && !c._drawnSince) { if (c.style.cssText !== style) c.style.cssText = style; continue; }
        c.render();
      }
      for (const [c] of owned) delete c._drawnSince;
    };
  }
  /* The cards the player keeps at their size (the slot menu's Keep this size; the synth's view topic `kept`, slot
     prefixes, kept per computer as the panel's pinnedCards): they give up room only when no other card can. A change
     fits their rows again. */
  let keptSlots = new Set();
  const slotOfCard = (c) => c._foldSlot || c.getAttribute("slot") || "";
  const keptSize = (c) => keptSlots.has(slotOfCard(c));
  Link.ready.then(() => Link.subscribe("view", (v) => {
    const now = new Set((v && v.kept) || []);
    const changed = [...now, ...keptSlots].filter((k) => now.has(k) !== keptSlots.has(k));
    keptSlots = now;
    if (!changed.length || typeof CustomEvent !== "function") return;
    for (const c of document.querySelectorAll("cs-card")) {
      // its state for read_screen ("kept"), and its row fitted again
      if (changed.includes(slotOfCard(c))) { c.toggleAttribute("kept", now.has(slotOfCard(c))); c.dispatchEvent(new CustomEvent("card-size", { bubbles: true })); }
    }
  }));
  function giveWayNow(lanes, unfolded, room, W) {
    unfolded.forEach(open);
    for (const c of unfolded.flatMap(cardsOf)) SynthComponent.opened(c, c === W);
    watchItems(lanes);
    split(lanes, room);
    if (!room) return true; // no layout (a stand-in run without widths, a hidden view)
    // by the widths, and where the page is laid out, by what it draws: nothing cut at a strip's edge (drawn)
    const short = () => lanes.reduce((sum, l) => sum + need(l), 0) > room + 0.5;
    if (!short() && unfolded.every(drawn)) return true;
    // from the right: the last lane's last card first; the kept ones (the card last opened or widened) after all others.
    // A lane gives up room only while the row lacks it or its own cards are cut, so one lane's cut never folds another's
    // cards; the split follows each step
    const lacks = (l) => short() || !drawn(l);
    const keep = (l) => (cardsOf(l).includes(l._keep) ? l._keep : null);
    // a card the player keeps at its size (the slot menu's Keep this size) gives way with the kept ones, last
    const order = (kept) => unfolded.slice().reverse().flatMap((l) => cardsOf(l).reverse().filter((c) => c !== W && (c === keep(l) || keptSize(c)) === kept).map((c) => [c, l]));
    // each card's whole width, measured once, open, before anything folds
    const whole = new Map(unfolded.flatMap((l) => cardsOf(l).map((c) => [c, itemWidth(c)])));
    // the parts that grow, at their least while the cards give up room (W's own stays)
    const stretchy = unfolded.flatMap((l) => itemsOf(l).filter((el) => isStretchy(el) && el !== W).map((el) => [el, l]));
    const steps = () => {
      for (const kept of [false, true])
        for (const step of STEPS)
          for (const [c, l] of order(kept))
            while (lacks(l) && step(c, l)) split(lanes, room);
    };
    steps();
    // still short: the fixed open cards give their state up, from the right, each narrowed with its arrow back; then
    // the steps again, so one folds only once all are narrowed (release)
    if (unfolded.some(lacks)) {
      for (const kept of [false, true])
        for (const [c, l] of order(kept))
          if (lacks(l) && release(c)) split(lanes, room);
      steps();
    }
    // only then, where the row still lacks room, the parts that grow hidden, from the right
    for (const [el, l] of stretchy.slice().reverse()) if (lacks(l) && hideStretchy(el, true)) split(lanes, room);
    const fitsNow = !unfolded.some(lacks);
    // then, by those widths against the room as split at the end, folded cards open again from the left (the owner's
    // "fold from the right"); one that does not fit whole opens narrowed step by step, and where the row still does not
    // fit it folds back and reopening stops. The folds follow the widths, not the order the steps and the layout ran in
    const total = () => lanes.reduce((sum, l) => sum + need(l), 0);
    // (a card the player folded stays folded)
    const folds = unfolded.flatMap((l) => cardsOf(l).filter((c) => c.getAttribute("size") === "folded" && whole.has(c) && !SynthComponent.keptFolded(c)));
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
    // the narrowed cards widen again from the left, each whole, then giving up room in its own order only until the row
    // fits: first its rest settings a knob at a time from the right while it still shows more than its main ones (the
    // arrow back), then its fixed open state, its wide state, its picture and a knob at a time. So the room a later,
    // larger step freed (the Voices card's rest settings) goes back to a card narrowed before it (the Layers card's),
    // and a card that cannot widen whole shows what of its rest settings fits rather than leave the band empty
    if (fitsNow) {
      const ok = () => fits() && unfolded.every(drawn);
      const lessWide = (c) => {
        if (!c._counts || !c.hasAttribute("wide")) return false;
        if (SynthComponent.isFixedOpen(c)) { release(c); SynthComponent.showWide(c, true); return true; }
        if (Number(c.getAttribute("knobs")) > c._counts.main + 1) return SynthComponent.shrink(c);
        SynthComponent.unshrink(c); // down to its main ones: the narrow state, below
        return false;
      };
      for (const l of unfolded)
        for (const c of cardsOf(l)) {
          if (c === W || c.getAttribute("size") === "folded" || !givenUp(c)) continue;
          if (c._released && l._fixedNow && l._fixedNow()) { c._released = false; SynthComponent.fixOpen(c, true); }
          SynthComponent.unshrink(c); SynthComponent.showWide(c, SynthComponent.keptWide(c));
          split(lanes, room);
          for (const step of [lessWide, release, narrowWide, SynthComponent.shrink])
            while (!ok() && step(c)) split(lanes, room);
        }
      // then the hidden parts that grow, from the left, each only where the row still fits
      for (const [el] of stretchy) if (hideStretchy(el, false)) { split(lanes, room); if (!ok()) { hideStretchy(el, true); split(lanes, room); } }
    }
    return fitsNow;
  }
  /* A row's room watched: when its width changes (the view shown, the window), or a card in it changes size by
     something other than the fit (the kit drew it after the fit measured, a font came in), it fits again, once a frame.
     The fit's own steps end at the sizes they settle on, which the observer then reports no more. */
  function watchRoom(box, at) {
    if (!box || typeof ResizeObserver !== "function") return;
    // a row shown again (its view or layer back) at the width it was last fitted to, with no fit asked of it while it
    // was hidden (fit), is as it was: not fitted again from open, which drew every card of the Play view again
    // A card or part of it reports its size as soon as it is watched (watchItems, during a fit): that first report is
    // the size the fit gave it and fits nothing, nor does one of no size (its layer or view hidden, out of the page);
    // a size that differs from its last report does (the kit drew it after the fit measured, a font came in). A layer
    // switch fitted its row twice before, the second time to the same result.
    let queued = false;
    const sizes = new WeakMap();
    const own = () => (at.classList && at.classList.contains("strip-row") ? at : rowBox(at)) || at;
    const ro = new ResizeObserver((entries) => {
      const back = entries.some((e) => e.target === box && e.contentRect.width > 0) && box._hiddenNow;
      let moved = false;
      for (const e of entries) {
        if (e.target === box) { box._hiddenNow = e.contentRect.width === 0; moved = true; continue; }
        const w = e.contentRect.width, h = e.contentRect.height;
        if (!(w > 0)) continue;
        const now = w + "x" + h, was = sizes.get(e.target);
        sizes.set(e.target, now);
        if (was !== undefined && was !== now) moved = true;
      }
      if (box._hiddenNow || !moved || (back && !own()._missed && box.clientWidth === own()._fitWidth)) return;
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
  /* A strip's clicks: a folded card opened (the player's fold let go), a card widened, narrowed or folded by its
     button (card-size, component.js) becomes the one that stays; then its row fits again. */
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
      SynthComponent.keepFolded(c, false);
      size(c, "normal"); // the kit's own click opened it already
      refit(c);
    });
    // a card's arrow: the player opened it (it wins its row's room) or put it back (component.js, card._asked)
    lane.addEventListener("card-size", (ev) => {
      const c = ev.target.closest ? ev.target.closest("cs-card") : null;
      if (c && c._asked !== undefined) { setWon(c, c._asked, lane); c._asked = undefined; }
      refit(c);
    });
  }

  /* Every row and lone lane built, fitted now: the fit's measuring pass (shared/editor.js, through page.js's
     EditorFit.follow) runs this in each view it measures, so a view is measured with its rows as its showing makes them
     (the room observer's fit, a frame later on a real switch), and again with the view put back. Only the rows laid
     out now: a row not shown (another view's, one its state hides) has no room to fit to, and the room observer fits
     it from open when it is shown, as a fit with no room would have left it. */
  const fitted = [];
  const laidOut = (el) => typeof el.getClientRects !== "function" || el.getClientRects().length > 0;
  function fitAll() {
    for (const at of fitted) if (at.isConnected !== false && laidOut(at)) fit(at);
  }
  const hooks = (window.EditorFit = window.EditorFit || {});
  (hooks.settlers = hooks.settlers || []).push(fitAll);

  window.SynthStrip = { element, build, isFolded: (id) => !!folded.get(id), need, drawn, open, fit, follow, fitAll };
})();
