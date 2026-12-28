/* A card's large picture (docs/design/web-ui-trial.md, "Editable pictures"): an envelope's or the EQ's, opened by a
   click on the card's small picture (pictures.js, where the synth serves the small picture's opens= key). A plate with
   the card's name in its colour and ×, under it a well holding the picture at its size: the time or frequency ruler
   under it, the level or gain lines beside, the synth's line and fill, and its handles (grips.js), worked as on a card.
   The picture is the synth's, served in the topic pictures by its key like a card's ({ name, card, lines, fill,
   handles, rulers: { x: [{ at, words, main }], y: [...] } }, each at 0 to 1 of the plot); this file draws and places it.
   Open, it follows the topic pictures only; closed, nothing (D687). Escape or × closes it; it stays open when the view
   changes (the fit's measuring pass switches views), placed again in that view's place.

   Where it opens is the option bigpicture (options.js; compare.html?option=bigpicture):
     scope  in the scope's place, as the larger Arp view: the Synth view's chain plate (its scope with it), the faders
            beside it; in the Play view the lens's place. The rows under it stay as they are (the default)
     card   in its card's row, right of the card, the row's other cards giving way and folding (strip.js fit)
     box    in a box over the dimmed views, closed too by a press outside it
   picture=<key> in the address (pA.amp.large) opens that picture at start. */
(function () {
  "use strict";
  const NS = "http://www.w3.org/2000/svg";
  const make = (tag, cls) => { const e = document.createElement(tag); if (cls) e.className = cls; return e; };
  const sv = (tag, attrs) => { const e = document.createElementNS(NS, tag); for (const k in attrs || {}) e.setAttribute(k, attrs[k]); return e; };
  const token = (at, name) => parseFloat(getComputedStyle(at).getPropertyValue(name)) || 0;

  const where = Options.declare("bigpicture", {
    about: "Where a card's large picture opens (an envelope's, the EQ's): a click on the card's small picture",
    values: { scope: "In the scope's place, as the larger Arp view", card: "In its card's row, beside the card", box: "In a box over the view" },
    default: "scope",
    see: { view: "synth", sound: "3", picture: "pA.amp.large" },
  });

  let now = null; // the picture open: { key, card, box, well, svg, grips, stop, ro, home }

  // ---- the picture drawn at the well's size --------------------------------------------------------------------------
  function draw(v) {
    const e = v.entry;
    if (!e) return;
    const W = v.well.clientWidth, H = v.well.clientHeight;
    if (!(W > 0 && H > 0)) return;
    const scale = token(v.well, "--big-picture-scale"), foot = token(v.well, "--big-picture-foot"), pad = token(v.well, "--big-picture-pad");
    const plot = { x: scale, y: pad, w: Math.max(1, W - scale - pad), h: Math.max(1, H - pad - foot) };
    v.plotBox = plot;
    for (const [k, val] of Object.entries({ width: W, height: H, viewBox: `0 0 ${W} ${H}` })) v.svg.setAttribute(k, val);
    const X = (f) => (plot.x + f * plot.w).toFixed(1), Y = (f) => (plot.y + f * plot.h).toFixed(1);
    const rulers = sv("g", { class: "big-picture-rulers" });
    const r = e.rulers || {};
    for (const m of r.x || []) {
      rulers.append(sv("line", { x1: X(m.at), x2: X(m.at), y1: Y(0), y2: Y(1), class: m.main ? "main" : "" }));
      if (m.words) { const t = sv("text", { x: X(m.at), y: H - foot / 3, "text-anchor": "middle" }); t.textContent = m.words; rulers.append(t); }
    }
    for (const m of r.y || []) {
      rulers.append(sv("line", { x1: X(0), x2: X(1), y1: Y(m.at), y2: Y(m.at), class: m.main ? "main" : "" }));
      if (m.words) { const t = sv("text", { x: plot.x - pad, y: Y(m.at), "text-anchor": "end", "dominant-baseline": "middle" }); t.textContent = m.words; rulers.append(t); }
    }
    const lines = (e.lines || []).filter((l) => l.length >= 4);
    const pathOf = (l) => l.reduce((s, c, i) => (i % 2 ? s + Y(c) : s + (i ? " L" : "M") + X(c) + " "), "");
    const drawn = sv("g", { class: "big-picture-line" });
    if (e.fill) for (const l of lines) drawn.append(sv("path", { class: "fill", d: `${pathOf(l)} L${X(l[l.length - 2])} ${Y(1)} L${X(l[0])} ${Y(1)} Z` }));
    for (const l of lines) drawn.append(sv("path", { class: "stroke", d: pathOf(l) }));
    v.plotRect.setAttribute("x", plot.x); v.plotRect.setAttribute("y", plot.y);
    v.plotRect.setAttribute("width", plot.w); v.plotRect.setAttribute("height", plot.h);
    v.drawing.replaceChildren(rulers, drawn);
    roomForWords(rulers, W, H, pad);
    v.grips.redraw();
  }
  // a ruler's words where they fit: inside the well, none over another (the main line's first, then in order)
  function roomForWords(rulers, W, H, gap) {
    const kept = [];
    const texts = [...rulers.querySelectorAll("text")];
    const main = new Set(texts.filter((t) => t.previousElementSibling && t.previousElementSibling.classList.contains("main")));
    for (const t of [...main, ...texts.filter((x) => !main.has(x))]) {
      const b = t.getBBox(), box = { l: b.x - gap / 2, r: b.x + b.width + gap / 2, t: b.y, b: b.y + b.height };
      const inside = b.x >= 0 && b.x + b.width <= W && b.y >= 0 && b.y + b.height <= H;
      if (!inside || kept.some((k) => box.l < k.r && box.r > k.l && box.t < k.b && box.b > k.t)) t.remove();
      else kept.push(box);
    }
  }

  // ---- where it opens -------------------------------------------------------------------------------------------------
  const views = () => document.getElementById("views");
  function unhome(v) {
    if (!v.home) return;
    const h = v.home;
    v.home = null;
    if (h.row) h.row.removeAttribute("data-big-picture");
    if (h.dim) h.dim.remove();
    if (h.part) {
      h.part.remove();
      if (v.card._bigPart === h.part) delete v.card._bigPart;
      v.card.removeAttribute("data-grown");
      if (h.lane && window.SynthStrip) SynthStrip.fit(h.lane);
    }
  }
  function home(v) {
    unhome(v);
    if (where === "box") {
      const dim = make("div", "big-picture-dim");
      dim.append(v.box);
      views().append(dim);
      v.home = { dim };
      return;
    }
    if (where === "card") {
      const lane = v.card.closest("cs-lane"), box = v.card.parentElement;
      if (lane && box) {
        const part = make("div", "lane-part big-picture-part");
        part.setAttribute("data-grow", "");
        part._least = (el) => token(el, "--big-picture-least");
        part.append(v.box);
        box.insertBefore(part, v.card.nextSibling);
        v.card._bigPart = part; // synth.js keeps it after its card when it lays the strip out again
        v.card.setAttribute("data-grown", "");
        lane._keep = v.card; // the card stays whole: the others give way first
        v.home = { part, lane };
        if (window.SynthStrip) SynthStrip.fit(lane);
        return;
      }
    }
    // the scope's place: the Play view's lens, the other views' chain plate (its scope in it)
    const play = Play.state("view") === "play";
    const row = play ? views().querySelector(".lensrow") : document.querySelector(".topcard .chainrow");
    const at = row && row.querySelector(play ? ":scope > .lens" : ":scope > .chainplate");
    if (!row || !at) { views().append(v.box); v.home = {}; return; }
    row.insertBefore(v.box, at);
    row.setAttribute("data-big-picture", "");
    v.home = { row };
  }

  // ---- open and close -------------------------------------------------------------------------------------------------
  function close() {
    const v = now;
    if (!v) return;
    now = null;
    v.wired.show(false);
    v.stops.forEach((s) => s && s());
    if (v.ro) v.ro.disconnect();
    v.grips.stop();
    unhome(v);
    v.box.remove();
    if (v.opener && v.opener.isConnected) v.opener.removeAttribute("data-open");
  }

  function open(key, card) {
    if (now && now.key === key) return;
    close();
    if (!card) return;
    const box = make("cs-box", "big-picture");
    for (const [k, val] of Object.entries({ id: "bigPicture", part: "picture", "data-box": "in", "data-box-title": card.getAttribute("name") || "", hidden: "" })) box.setAttribute(k, val);
    // the card's colours on the plate: its name in its family's (its strip's tag), the line in the card's picture's
    const cs = getComputedStyle(card);
    for (const name of ["--cs-hue", "--cs-hue-well", "--cs-tag-hue"]) { const c = cs.getPropertyValue(name); if (c) box.style.setProperty(name, c.trim()); }
    const well = make("div", "big-picture-well");
    well.setAttribute("data-editable", "");
    well.setAttribute("part", key);
    const svg = sv("svg");
    const drawing = sv("g"), plotRect = sv("rect", { class: "big-picture-plot" });
    svg.append(plotRect, drawing);
    well.append(svg);
    box.append(well);
    const v = { key, card, box, well, svg, drawing, plotRect, entry: null, stops: [], plotBox: { x: 0, y: 0, w: 1, h: 1 } };
    v.grips = window.PictureGrips.attach(well, key, { svg, plot: () => plotRect, size: () => ({ w: v.plotBox.w, h: v.plotBox.h }), origin: () => ({ x: v.plotBox.x, y: v.plotBox.y }) });
    v.wired = Box.wire(box, { close, outside: where === "box" });
    v.opener = card._pic || null;
    if (v.opener) v.opener.setAttribute("data-open", "");
    now = v;
    home(v);
    v.wired.show(true);
    v.ro = typeof ResizeObserver === "function" ? new ResizeObserver(() => draw(v)) : null;
    if (v.ro) v.ro.observe(well);
    let shown = "";
    v.stops.push(Link.subscribe("pictures", (all) => {
      const e = all && all.cards && all.cards[key];
      if (!e) { close(); return; } // the card's picture gone (its type changed, the sound did)
      v.entry = e;
      if (e.name && e.name !== box.getAttribute("data-box-title")) { box.setAttribute("data-box-title", e.name); v.wired.title(e.name); }
      const s = JSON.stringify([e.lines, e.rulers, e.fill]);
      if (s !== shown) { shown = s; draw(v); }
      v.grips.show(e);
    }));
  }
  // the view changed (the player, or the fit's measuring pass): the scope's place is that view's
  let viewNow = null;
  Link.ready.then(() => Play.onState("view", (view) => {
    if (view === viewNow) return;
    viewNow = view;
    if (now && where === "scope") { home(now); draw(now); }
  }));

  // picture=<key> in the address: opened at start, once its card is made (the strips are laid out after the chain
  // comes); looked for a few times at start only
  const asked = new URLSearchParams(location.search).get("picture");
  const START_TRIES = 40, START_WAIT = 100;
  if (asked) Link.ready.then(() => {
    let tries = 0, stop = null;
    const look = (all) => {
      const e = all && all.cards && all.cards[asked];
      const card = e && e.card ? document.querySelector(`cs-card[data-picture="${CSS.escape(e.card)}"]`) : null;
      if (card) { open(asked, card); return true; }
      return false;
    };
    let last = null;
    stop = Link.subscribe("pictures", (all) => { last = all; });
    const again = () => {
      if (look(last) || ++tries > START_TRIES) { stop(); return; }
      setTimeout(again, START_WAIT);
    };
    again();
  });

  window.BigPicture = { open, close, shown: () => (now ? now.key : "") };
})();
