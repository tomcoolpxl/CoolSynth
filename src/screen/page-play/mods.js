/* The Synth view's modulation lane (docs/design/screen.md, "The Synth view page"): a tile for each modulator the
   picked layer shows (the link's modulators topic: those a route has, and those added since the sound loaded), the
   dashed "+ Add modulator" after them, and the chosen one's card, a component in its card view (component.js) as the
   panel's modulator card (Sources.cpp ModulatorRow): its power dot lit while it moves something, its amount bar on one
   of its routes (the routes topic, joined to the tile by source number) with the route's target and a menu of the
   others, or its words while it has none; then every setting in one row, the rest after a hair line; the Matrix
   button under its picture. A tile dragged onto a knob that can take it makes a route (route.add). */
(function () {
  "use strict";
  const make = (tag, attrs = {}) => { const e = document.createElement(tag); for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined && attrs[k] !== false) e.setAttribute(k, attrs[k] === true ? "" : attrs[k]); return e; };
  // the panel's measures: the amount bar 68 wide (Sources.h amountWidth, its words 6 over each side, the kit's
  // cs-amount), a press that moves 5 becomes a drag (Sources.cpp Chip, Drag.h)
  const AMOUNT_W = 68, DRAG_FROM = 5;
  const dot = " \u00B7 ";
  // the target as the bar letters it, the layer's letter off ("VA 2 Detune", Sources.cpp Amount::targetWords)
  const targetWords = (r) => r.tag + " " + r.target;
  /* The tiles' pictures, as the old panel's: each modulator's own curve as the synth serves it for its card (the
     pictures topic, its picture key: an envelope, an LFO whose settings fix its shape, the step sequencer's steps); one
     with none (a key, a wheel, velocity, the chaos, the follower, a random LFO: the panel drew a line at its value) a flat
     line; its hue by its family (an envelope's, an LFO's the Mods', the step sequencer's); a tile that moves nothing dim */
  const HUES = { envelope: "envelope", lfo: "modulation", step: "seq", hands: "var(--cs-well-ink)" };

  // after synth.js made the strips (its Link.ready handler runs first): the modulators strip's tile row and card place
  Link.ready.then(() => {
    const strip = document.querySelector('#synthLanes cs-lane[data-holds="modulators"]');
    const chips = strip.querySelector("cs-modchips"), holder = strip.querySelector(".modcard");
    let data = null, routes = [], chosen = "", asked = "", shownKeys = "", card = null, adder = null, pics = {};
    const barAt = new Map(); // modulator key -> the route its bar shows, while the page lives
    const letter = () => (Play.state("layer") === "B" ? "B" : "A");
    const layerOf = () => (data && data.layers[letter() === "B" ? 1 : 0]) || { list: [], addable: [] };
    // a modulator's routes in the shown layer, the engine's own connections left out
    const routesOf = (m) => routes.filter((r) => r.layer === letter() && !r.fixed && r.source === m.source);

    // the amount bar on one of its routes; several: its name opens the choice of them. None: the card's words
    function amount(m, rows) {
      if (!rows.length) return make("cs-amount", { class: "mod-amount", "data-unused": true, "data-words": (m.idleWords || []).join("\n"), width: AMOUNT_W, part: "modrow.amount" });
      const at = Math.min(barAt.get(m.key) || 0, rows.length - 1), r = rows[at];
      const el = make("cs-amount", { class: "mod-amount", setting: r.amount, name: targetWords(r), width: AMOUNT_W, part: "modrow.amount", "data-menu": rows.length > 1 });
      // several: under the bar which of them it shows, "Route 1 of 2 ›" (the panel's count line, Sources.cpp, the owner's
      // words); a click steps to the next, after the last the first, the bar, its name and the row following it
      if (rows.length > 1) {
        const words = `Route ${at + 1} of ${rows.length}`;
        const step = make("span", { class: "mod-route-step", part: "modrow.route", hint: words + dot + "click: the next route",
                                    "aria-label": "Route", "aria-valuetext": words });
        step.textContent = words + " \u203A";
        // its press its own, not the bar's drag
        step.addEventListener("pointerdown", (ev) => ev.stopPropagation());
        step.addEventListener("click", (ev) => {
          ev.stopPropagation();
          barAt.set(m.key, (at + 1) % rows.length);
          show();
        });
        // the kit's drawing of the bar empties it: the step put back after each
        const put = () => { if (step.parentNode !== el) el.append(step); };
        const draw = el.render;
        if (typeof draw === "function") el.render = function () { draw.apply(this, arguments); put(); };
        requestAnimationFrame(put);
        put();
      }
      if (rows.length > 1) el.addEventListener("click", (ev) => {
        const name = ev.target.closest && ev.target.closest(".cs-name");
        if (!name) return;
        // a row's words its target's, with its Scaled by where two read the same
        const words = (x) => targetWords(x) + (rows.filter((y) => targetWords(y) === targetWords(x)).length > 1 && x.via ? dot + "scaled by " + x.viaName : "");
        SynthComponent.menu(name, m.name + " moves", rows.map((x, i) => ({ name: words(x), chosen: i === at, index: i })), (picked, it) => {
          barAt.set(m.key, it.index);
          show();
        });
      });
      return el;
    }

    // the Matrix button: the Matrix view; on it, back to the layer's Synth view (the panel's "‹ Back to Layer A")
    function matrixButton() {
      const b = make("cs-button", { small: true, class: "mod-matrix", part: "modrow.matrix" });
      const words = () => {
        const on = Play.state("view") === "matrix";
        b.textContent = on ? "\u2039 Back to Layer " + letter() : "Matrix";
        b.setAttribute("hint", on ? "Back to Layer " + letter() : "Matrix: every route of the sound");
        // the card's column under its picture is as wide as these words (the kit's underRoom)
        const c = b.closest("cs-card");
        if (c && c.render) c.render();
      };
      b.addEventListener("click", (ev) => {
        ev.stopPropagation();
        const to = Play.state("view") === "matrix" ? "synth" : "matrix";
        Play.set("view", to);
        // the Matrix with the route the bar shows selected and scrolled to (the panel's, Sources.cpp)
        if (to === "matrix" && window.SynthMatrix) requestAnimationFrame(() => SynthMatrix.select(b._shows || ""));
      });
      words();
      b._words = words;
      return b;
    }

    function showCard(m) {
      const rows = m ? routesOf(m) : [];
      const key = m ? JSON.stringify([m, rows, barAt.get(m.key) || 0]) : "";
      if (card && card.key === key) return;
      // a control of it held (its Shape dragged to one with no picture): made again once let go (link.js held)
      if (card && Link.held(card.el)) { Link.afterHold(show); return; }
      if (card) { card.stop(); card.el.remove(); card = null; }
      if (!m) return;
      // the modulator as a description: its name, its shape's picture where the synth serves one, its settings; every
      // one shown, the drawn ones first; a picture box always, as the panel's (the Matrix button under it)
      const desc = { type: m.name, name: m.name, group: "modulation", settings: m.settings, types: [], picture: m.picture };
      const matrix = matrixButton();
      matrix._shows = rows.length ? rows[Math.min(barAt.get(m.key) || 0, rows.length - 1)].key : ""; // the route the bar shows
      const made = SynthComponent.make(desc, "card", { kind: "modulation", dot: true, oneRow: true, lead: [amount(m, rows)], under: [matrix],
        attrs: m.picture ? { "data-dot-reads": true } : { picture: "flat", "knob-x": null, "data-dot-reads": true } });
      // its power dot read only: lit while a route of it moves something (the panel's sourceMoves)
      made.el.toggleAttribute("data-moves", rows.some((r) => !r.bypassed));
      holder.append(made.el);
      card = { key, el: made.el, stop: made.wire(), matrix };
    }

    // a tile's picture: its modulator's served curve, else the kit's flat line
    function curveOn(c, m) {
      const p = m && m.picture && pics[m.picture], path = p ? SynthPictures.pathOf(p.lines) : "";
      if (c._path === path) return;
      c._path = path;
      if (path) {
        c.setAttribute("view", `${SynthPictures.size.w} ${SynthPictures.size.h}`);
        c.setAttribute("line-w", "2");
        c.setAttribute("path", path);
      } else {
        c.setAttribute("shape", "flat");
        c.removeAttribute("path");
      }
    }

    // the chosen tile is each layer's own: layer B's choice (its first tile, where A's is not in its list) no longer
    // carried back to A, so a layer shown again chooses as a fresh page does
    const chosenOf = {};
    let chosenIn = null;
    function show() {
      if (!data) return;
      const L = letter();
      if (L !== chosenIn) { if (chosenIn) chosenOf[chosenIn] = chosen; chosen = chosenOf[L] || ""; chosenIn = L; }
      const { list, addable } = layerOf();
      // a tile asked for (+ Add modulator) chosen once the topic shows it
      if (asked && list.some((m) => m.key === asked)) { chosen = asked; asked = ""; }
      if (!list.some((m) => m.key === chosen)) chosen = list.length ? list[0].key : "";
      // the tiles made again only when the list or a tile's dimming changes; a click on one only moves chosen (below)
      const keys = list.map((m) => m.key + ":" + routesOf(m).length).join(" ");
      if (keys !== shownKeys) {
        shownKeys = keys;
        chips.querySelectorAll('cs-chip[kind="mod"]').forEach((c) => c.remove());
        for (const m of list) {
          const c = document.createElement("cs-chip");
          c.setAttribute("kind", "mod");
          c.setAttribute("part", "source." + m.key);
          c.setAttribute("hint", m.name + dot + "click: its settings below" + dot + "drag onto a knob: modulate it");
          c.setAttribute("hue", HUES[m.key === "step" ? "step" : m.family] || "modulation");
          c.toggleAttribute("data-unused", !routesOf(m).length);
          c.textContent = m.name;
          c._mod = m.key;
          c.addEventListener("click", () => { if (c._dragged) { c._dragged = false; return; } chosen = m.key; show(); });
          dragFrom(c, m);
          chips.insertBefore(c, adder && adder.parentElement === chips ? adder : null);
        }
        const none = chips.querySelector(".none") || chips.appendChild(Object.assign(document.createElement("span"), { className: "none" }));
        none.textContent = list.length ? "" : "No modulator in use in this layer";
      }
      // each tile's own curve, set again only on the tile whose curve changed; the chosen one marked
      for (const c of chips.querySelectorAll('cs-chip[kind="mod"]')) {
        curveOn(c, list.find((m) => m.key === c._mod));
        if (c.hasAttribute("chosen") !== (c._mod === chosen)) c.toggleAttribute("chosen", c._mod === chosen);
      }
      addTile(addable || []);
      showCard(list.find((m) => m.key === chosen));
    }

    /* "+ Add modulator" after the tiles (the kit's dashed tile, Sources.cpp AddTile): the sources without a tile, in the
       groups the link serves (addable); a pick shows its tile, chosen, no route made (modulator.show) */
    function addTile(groups) {
      if (!adder) {
        adder = make("cs-chip", { kind: "add", part: "source.add", shows: "#typeMenu", hint: "Add modulator" + dot + "click: the sources not shown" });
        adder.textContent = "+ Add modulator";
        adder.addEventListener("click", () => {
          const now = layerOf().addable || [];
          SynthComponent.menu(adder, "Add a modulator to Layer " + letter(), now.flatMap((g) => g.items.map((it) => ({ name: it.name, head: g.head }))), (name) => {
            const it = now.flatMap((g) => g.items).find((x) => x.name === name);
            if (!it) return;
            asked = it.key;
            Link.action("modulator.show", { layer: letter(), key: it.key }).then((a) => { if (!(a && a.ok)) asked = ""; else show(); });
          });
        });
      }
      if (adder.parentElement !== chips) chips.append(adder); // the tiles go in before it (show)
      adder.hidden = !groups.length;
    }

    /* A tile dragged onto a knob (the panel's Chip drag, Rack dropDrag): after the press moved DRAG_FROM, a floating
       chip at the pointer and a line from the tile to it; the knobs that can take the source marked (route.reach) while
       it drags; let go on one of them, a route (route.add) whose ring the knob then wears (rings.js); Escape puts it back */
    function dragFrom(tile, m) {
      tile.addEventListener("pointerdown", (ev) => {
        if (ev.button !== 0) return;
        const x0 = ev.clientX, y0 = ev.clientY;
        let drag = null;
        const move = (e) => {
          if (!drag && Math.hypot(e.clientX - x0, e.clientY - y0) < DRAG_FROM) return;
          if (!drag) drag = startDrag(tile, m);
          drag.at(e.clientX, e.clientY);
        };
        const end = (e, drop) => {
          document.removeEventListener("pointermove", move);
          document.removeEventListener("pointerup", up);
          document.removeEventListener("keydown", key);
          if (!drag) return;
          tile._dragged = true;
          drag.end(drop ? e : null);
        };
        const up = (e) => end(e, true);
        const key = (e) => { if (e.key === "Escape") end(e, false); };
        document.addEventListener("pointermove", move);
        document.addEventListener("pointerup", up);
        document.addEventListener("keydown", key);
      });
    }
    function startDrag(tile, m) {
      const panel = document.querySelector("cs-panel") || document.body;
      const SVG = "http://www.w3.org/2000/svg";
      const floater = make("div", { class: "mod-drag-chip" });
      floater.textContent = m.name;
      const lines = document.createElementNS(SVG, "svg");
      lines.setAttribute("class", "mod-drag-line");
      const line = document.createElementNS(SVG, "line");
      lines.append(line);
      panel.append(lines, floater);
      const r = tile.getBoundingClientRect();
      line.setAttribute("x1", r.left + r.width / 2); line.setAttribute("y1", r.top + r.height / 2);
      let takers = new Set(), over = null;
      const knobs = () => document.querySelectorAll("cs-knob[setting]");
      Link.action("route.reach", { layer: letter(), source: m.source }).then((a) => {
        if (!floater.parentElement || !a || !a.ok) return;
        takers = new Set(a.ids || []);
        for (const k of knobs()) k.toggleAttribute("data-takes", takers.has(k.getAttribute("setting")));
      });
      const knobAt = (x, y) => { const el = document.elementFromPoint(x, y); return (el && el.closest && el.closest("cs-knob[setting]")) || null; };
      // the hint line's words while it drags (the panel's Rack::dragWordsOver): over nothing, over a knob that takes
      // it, over one that cannot ("Chaos can't modulate Octave.")
      const wordsOver = (k) => !k ? m.name + " \u00B7 drop onto a highlighted knob: modulate"
        : takers.has(k.getAttribute("setting")) ? m.name + " \u2192 " + k.getAttribute("name") + " \u00B7 drop: modulate" : m.name + " can't modulate " + k.getAttribute("name") + ".";
      const say = (words) => { const h = document.querySelector("cs-hint"); if (h && h.say) h.say(words); };
      return {
        at(x, y) {
          floater.style.left = x + "px"; floater.style.top = y + "px";
          line.setAttribute("x2", x); line.setAttribute("y2", y);
          const k = knobAt(x, y);
          if (over && over !== k) over.removeAttribute("data-drop");
          over = k && takers.has(k.getAttribute("setting")) ? k : null;
          if (over) over.setAttribute("data-drop", "");
          say(wordsOver(k));
        },
        end(e) {
          floater.remove(); lines.remove();
          for (const k of knobs()) { k.removeAttribute("data-takes"); k.removeAttribute("data-drop"); }
          const k = e && knobAt(e.clientX, e.clientY), id = k && k.getAttribute("setting");
          if (id && takers.has(id)) Link.act("route.add", { layer: letter(), source: m.source, id }, m.name);
          else say(k ? wordsOver(k) : "");
        },
      };
    }

    Link.subscribe("modulators", (d) => { data = d; show(); });
    Link.subscribe("routes", (d) => { routes = (d && d.routes) || []; show(); });
    Link.subscribe("pictures", (d) => { pics = (d && d.cards) || {}; show(); });
    Play.onState("layer", show);
    Play.onState("view", () => { if (card) card.matrix._words(); });
  });
})();
