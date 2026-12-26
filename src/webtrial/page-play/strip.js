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
               cardPart { name, hint }: each card's part shown while it is wide (component.js definePart)
     parts   names of parts (component.js definePart) at the lane's end, after its cards (the Arp's pattern)
     fill    true: the lane the whole row wide
     attrs   the lane's other attributes (idle-when=)
     add     a "+" tile at its end while a slot is free: { head, words }, its menu the types the synth offers there
             (the slots' descriptions); none when left out
     fold    false: no eye (the Mods strip, whose own eye button hides its card instead)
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
                                                 "data-fill": desc.fill ? "" : null }, desc.attrs || {}));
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
      if (typeof Event === "function") document.dispatchEvent(new Event("strip-fold")); // the strips of its row share again (synth.js)
    });
    lane._eye = button;
    lane.append(button);
    show();
    return lane;
  }

  /* The lanes of a list of descriptions, into a box (before one of its children, else at its end); returns { id: lane }. */
  function build(box, list, before) {
    const out = {};
    // the eye again after the kit built the lane: its build moves every child into the row of cards
    for (const d of list) {
      const lane = element(d);
      box.insertBefore(lane, before || null);
      if (lane._eye) lane.append(lane._eye);
      follow(lane);
      if (d.holds === "topic") fill(lane);
      out[d.id] = lane;
    }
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
      const el = make("div", { class: "lane-part" });
      lane.append(el);
      return { el, stop: SynthComponent.part(name, el).stop };
    });
    const card = (c) => SynthComponent.make({ name: c.name, settings: c.settings, groups: c.groups }, "card", {
      kind: desc.kind, key: prefix + "." + c.code, part: desc.cardPart && desc.cardPart.name, partHint: desc.cardPart && desc.cardPart.hint,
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
      if (lane.render) lane.render();
      foldRow(lane);
    }
    Link.subscribe(desc.topic, (d) => { data = d; show(); });
    if (desc.watch) desc.watch(show);
  }

  /* ---- a row of more cards than its strip holds (the owner's pick of 26 December) ----------------------------------
     No scrolling: a wide card narrows first, then cards fold from the right to their head (the kit's folded card: its
     on/off and its name) until the row fits; the card last opened or widened stays as it is. A click on a folded card
     opens it and folds another. From measured widths: the kit sets each card's width, the strip's own from its style,
     for any strip (a cs-lane with its cards in .cs-cards or straight in it, the Layer lane's). */
  const px = (v, d) => { const n = parseFloat(v); return isNaN(n) ? d : n; };
  const css = (el) => (typeof getComputedStyle === "function" ? getComputedStyle(el) : null);
  const boxOf = (lane) => lane.querySelector(":scope > .cs-cards") || lane;
  const itemsOf = (lane) => [...boxOf(lane).children].filter((el) => !el.hidden && (el.tagName === "CS-CARD" || el.tagName === "CS-ADD" || el.classList.contains("lane-part")));
  const cardsOf = (lane) => itemsOf(lane).filter((el) => el.tagName === "CS-CARD");
  /* The width a strip's row needs: its padding, its cards' widths as drawn (a folded one's is the page's, style.css), its
     "+", its parts and the gaps. */
  function need(lane) {
    const kids = itemsOf(lane), cs = css(boxOf(lane)), ls = css(lane);
    const gap = cs ? px(cs.columnGap, 6) : 6;
    const chrome = ls ? px(ls.paddingLeft, 28) + px(ls.paddingRight, 6) : 34;
    const w = kids.reduce((sum, el) => sum + (px(css(el) && css(el).width, NaN) || px(el.style.width, NaN) || el.offsetWidth || 0), 0);
    return chrome + w + gap * Math.max(0, kids.length - 1);
  }
  /* Whether nothing in the row is cut at its edge: by the widths, and where the page is laid out, by what it draws. */
  function fitsIn(lane, room) {
    const box = boxOf(lane);
    return need(lane) <= room + 0.5 && !(box.clientWidth > 0 && box.scrollWidth > box.clientWidth + 0.5);
  }
  const widthOf = (lane) => { const s = css(lane); return s ? px(s.width, 0) : 0; };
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
  /* Every card open again, a wide one as it was kept. */
  function open(lane) {
    for (const c of cardsOf(lane)) { size(c, "normal"); SynthComponent.showWide(c, SynthComponent.keptWide(c)); }
  }
  /* The row made to fit its strip, from open. */
  function foldRow(lane) {
    if (lane.hasAttribute("folded")) return;
    open(lane);
    const room = widthOf(lane);
    if (!room) return; // no layout (a stand-in run)
    const fits = () => fitsIn(lane, room);
    const keep = cardsOf(lane).includes(lane._keep) ? lane._keep : null;
    const order = cardsOf(lane).reverse().filter((c) => c !== keep);
    for (const c of order) { if (fits()) return; if (c.hasAttribute("wide")) SynthComponent.showWide(c, false); }
    for (const c of order) { if (fits()) return; size(c, "folded"); }
    // the one kept last: narrowed, then folded too, so no card is ever cut at the strip's edge
    if (!fits() && keep) SynthComponent.showWide(keep, false);
    if (!fits() && keep) size(keep, "folded");
  }
  /* A strip's clicks: a folded card opened, a card widened or narrowed (card-size, component.js) becomes the one that
     stays; then its row fits again, and the strips of its view share again (strip-fold, synth.js). */
  function follow(lane) {
    let opening = null;
    const refit = (card) => {
      lane._keep = card;
      foldRow(lane);
      if (typeof Event === "function") document.dispatchEvent(new Event("strip-fold"));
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

  window.SynthStrip = { element, build, isFolded: (id) => !!folded.get(id), need, open, foldRow, follow };
})();
