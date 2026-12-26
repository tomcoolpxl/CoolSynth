/* The one strip part (docs/design/web-ui-trial.md, "The Synth view page"): a lane of the kit (cs-lane) made from a
   description, so a view's lanes are a short list of data. A description:
     id      the lane's id, and the key its fold is kept under
     title   the words on its upright name strip (the kit's own for its kind when left out)
     kind    the kit's lane kind: its colours and width (sources, filters, effects, master, ampenv, filterenv,
             modulation, or any with section=)
     part    its part name, for the hint line and the MCP
     holds   what it holds: "slots" (a group of the picked layer: group sources, filters, effects, amp or eg), "master"
             (the master effects), "modulators" (the modulators in use), or "html" (fixed content, the html string)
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
    const lane = make("cs-lane", { id: desc.id, kind: desc.kind, name: desc.title || null, part: desc.part || null, "data-holds": desc.holds });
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

  /* The lanes of a list of descriptions, into a cs-lanes box; returns { id: lane }. */
  function build(box, list) {
    const out = {};
    // the eye again after the kit built the lane: its build moves every child into the row of cards
    for (const d of list) { const lane = element(d); box.append(lane); if (lane._eye) lane.append(lane._eye); follow(lane); out[d.id] = lane; }
    return out;
  }

  /* ---- a row of more cards than its strip holds ---------------------------------------------------------------------
     scroll: the row scrolls sideways inside the strip. fold: no scrolling; a wide card narrows first, then cards fold
     from the right to their head (the kit's folded card: its on/off and its name) until the row fits; the card last
     opened or widened stays as it is. A click on a folded card opens it and folds another. From measured widths: the
     kit sets each card's width, the strip's own from its style, for any strip (a cs-lane with its cards in .cs-cards or
     straight in it, the Layer lane's). */
  const CARDROWS = Options.declare("cardrows", {
    about: "A strip holding more cards than fit its width",
    values: {
      scroll: "The row scrolls sideways inside the strip, as today",
      fold: "No scrolling: wide cards narrow, then cards fold from the right to their head; a click on one opens it and folds another",
    },
    default: "scroll",
    see: { view: "synth", sound: "5" }, // the made-up synth's Five Fx: five effects in the Fx strip
  });
  const px = (v, d) => { const n = parseFloat(v); return isNaN(n) ? d : n; };
  const css = (el) => (typeof getComputedStyle === "function" ? getComputedStyle(el) : null);
  const boxOf = (lane) => lane.querySelector(":scope > .cs-cards") || lane;
  const itemsOf = (lane) => [...boxOf(lane).children].filter((el) => !el.hidden && (el.tagName === "CS-CARD" || el.tagName === "CS-ADD"));
  const cardsOf = (lane) => itemsOf(lane).filter((el) => el.tagName === "CS-CARD");
  /* The width a strip's row needs: its padding, its cards' widths (the kit's style), its "+" and the gaps. */
  function need(lane) {
    const kids = itemsOf(lane), cs = css(boxOf(lane)), ls = css(lane);
    const gap = cs ? px(cs.columnGap, 6) : 6;
    const chrome = ls ? px(ls.paddingLeft, 28) + px(ls.paddingRight, 6) : 34;
    const w = kids.reduce((sum, el) => sum + (px(el.style.width, NaN) || (el.tagName === "CS-ADD" ? px(css(el) && css(el).width, 22) : el.offsetWidth || 0)), 0);
    return chrome + w + gap * Math.max(0, kids.length - 1);
  }
  const widthOf = (lane) => { const s = css(lane); return s ? px(s.width, 0) : 0; };
  const size = (card, v) => { if ((card.getAttribute("size") || "normal") !== v) { card.setAttribute("size", v); if (card.render) card.render(); } };
  /* Every card open again, a wide one as it was kept. */
  function open(lane) {
    if (CARDROWS !== "fold") return;
    for (const c of cardsOf(lane)) { size(c, "normal"); SynthComponent.showWide(c, SynthComponent.keptWide(c)); }
  }
  /* The row made to fit its strip, from open. */
  function foldRow(lane) {
    if (CARDROWS !== "fold" || lane.hasAttribute("folded")) return;
    open(lane);
    const room = widthOf(lane);
    if (!room) return; // no layout (a stand-in run)
    const fits = () => need(lane) <= room + 0.5;
    const keep = cardsOf(lane).includes(lane._keep) ? lane._keep : null;
    const order = cardsOf(lane).reverse().filter((c) => c !== keep);
    for (const c of order) { if (fits()) return; if (c.hasAttribute("wide")) SynthComponent.showWide(c, false); }
    for (const c of order) { if (fits()) return; size(c, "folded"); }
    if (!fits() && keep) SynthComponent.showWide(keep, false);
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
