/* The Synth view's modulation lane (docs/design/screen.md, "The Synth view page"): a tile for each modulator the
   picked layer shows (the link's modulators topic: those a route has, and those added since the sound loaded), the
   dashed "+ Add modulator" after them, and under them the open cards, as many as fit across (the tile of each lit),
   each a component in its card view (component.js) as the
   panel's modulator card (Sources.cpp ModulatorRow): its power dot lit while it moves something, its amount bar on one
   of its routes (the routes topic, joined to the tile by source number) with the route's target and a menu of the
   others, or its words while it has none; then every setting in one row, the rest after a hair line; the Matrix
   button under its picture. A tile dragged onto a knob that can take it makes a route (route.add); so do the words of a
   card with no route, dragged, or clicked and then a knob clicked (D720). */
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
  // a modulator taken for something else says what it does, on its tile's and its card's hint line (D720)
  const DOES = { step: "moves a knob step by step, plays no notes (the Arp does)" };
  const nameWords = (m) => m.name + (DOES[m.key] ? dot + DOES[m.key] : "");

  // after synth.js made the strips (its Link.ready handler runs first): the modulators strip's tile row and card place
  Link.ready.then(() => {
    const strip = document.querySelector('#synthLanes cs-lane[data-holds="modulators"]');
    const chips = strip.querySelector("cs-modchips"), holder = strip.querySelector(".modcard");
    let data = null, routes = [], asked = "", shownKeys = "", adder = null, pics = {};
    const cards = new Map(); // modulator key -> its open card: { key (what it was made from), el, stop, matrix }
    const barAt = new Map(); // modulator key -> the route its bar shows, while the page lives
    const letter = () => (Play.state("layer") === "B" ? "B" : "A");
    const layerOf = () => (data && data.layers[letter() === "B" ? 1 : 0]) || { list: [], addable: [] };
    // a modulator's routes in the shown layer, the engine's own connections left out
    const routesOf = (m) => routes.filter((r) => r.layer === letter() && !r.fixed && r.source === m.source);
    // whether anything moves from it, the engine's own connections in (Pitch bend's and Velocity's tiles not dimmed)
    const movesAny = (m) => routes.some((r) => r.layer === letter() && r.source === m.source);

    // the amount bar on one of its routes; several: its name opens the choice of them. None: the card's words
    function amount(m, rows) {
      if (!rows.length) {
        const none = make("cs-amount", { class: "mod-amount", "data-unused": true, "data-words": (m.idleWords || []).join("\n"), width: AMOUNT_W, part: "modrow.amount",
                                         hint: m.name + dot + "no route yet" + dot + "click: pick the knob it moves" + dot + "drag onto a knob: modulate it" });
        dragFrom(none, m);
        none.addEventListener("click", (ev) => { if (none._dragged || none._picked) { none._dragged = none._picked = false; return; } pickKnob(none, m, ev); });
        return none;
      }
      const at = Math.min(barAt.get(m.key) || 0, rows.length - 1), r = rows[at];
      const el = make("cs-amount", { class: "mod-amount", setting: r.amount, name: targetWords(r), width: AMOUNT_W, part: "modrow.amount", "data-menu": rows.length > 1, "data-bent": !!r.pitch });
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

    // a modulator's card, made again only when what it is made from changed; a control of it held (its Shape dragged to
    // one with no picture) keeps it as it is until let go (link.js held), then the lane is drawn again
    function cardOf(m) {
      const rows = routesOf(m);
      const key = JSON.stringify([m, rows, barAt.get(m.key) || 0]);
      const had = cards.get(m.key);
      if (had && had.key === key) return had;
      if (had && Link.held(had.el)) { Link.afterHold(show); return had; }
      // the modulator as a description: its name, its shape's picture where the synth serves one, its settings; every
      // one shown, the drawn ones first; a picture box always, as the panel's (the Matrix button under it)
      const desc = { type: m.name, name: m.name, group: "modulation", settings: m.settings, types: [], picture: m.picture };
      const matrix = matrixButton();
      matrix._shows = rows.length ? rows[Math.min(barAt.get(m.key) || 0, rows.length - 1)].key : ""; // the route the bar shows
      const made = SynthComponent.make(desc, "card", { kind: "modulation", dot: true, oneRow: true, lead: [amount(m, rows)], under: [matrix],
        attrs: m.picture ? { "data-dot-reads": true } : { picture: "flat", "knob-x": null, "data-dot-reads": true } });
      // its power dot read only: lit while a route of it moves something (the panel's sourceMoves)
      const moves = rows.some((r) => !r.bypassed);
      made.el.toggleAttribute("data-moves", moves);
      made.el.dataset.mod = m.key;
      if (had) { had.stop(); had.el.replaceWith(made.el); } else holder.append(made.el);
      const card = { key, el: made.el, stop: made.wire(), matrix };
      // the lamp and the name say what the lamp shows (D720); a click on the lamp never reaches the kit's switch
      for (const el of [made.el._dot, made.el._title]) if (el) el.setAttribute("hint", nameWords(m) + dot + (moves ? "lamp lit, a route is on" : "lamp dark, no route is on"));
      made.el.addEventListener("click", (ev) => { if (ev.target === made.el._dot) ev.stopPropagation(); }, true);
      cards.set(m.key, card);
      return card;
    }
    function closeCard(key) {
      const c = cards.get(key);
      if (!c) return true;
      if (Link.held(c.el)) { Link.afterHold(show); return false; } // never closed under a held control
      c.stop(); c.el.remove(); cards.delete(key);
      return true;
    }

    /* Which cards are open, per layer, while the page lives (1.0.0-rc.1's feedback, the owner's design): as many as fit
       across the lane, in the tiles' order. open the keys, used the order of use, the oldest first; loads the sound load
       they were filled for. A sound loaded (and a layer first shown) opens them from the left until the row is full; a
       click on a tile opens its card, and where it does not fit the cards used longest ago close until it does; a click
       on an open card's tile counts as a use; an added modulator opens at once. */
    const lanes = {};
    const laneState = (L) => lanes[L] || (lanes[L] = { open: [], used: [], loads: null });
    const use = (st, key) => { st.used = st.used.filter((k) => k !== key); st.used.push(key); };
    const room = () => holder.clientWidth;
    function widthUsed(keys) {
      const gap = parseFloat(getComputedStyle(holder).columnGap) || 0;
      return keys.reduce((sum, k) => sum + (cards.has(k) ? Box.own(cards.get(k).el).width : 0), 0) + gap * Math.max(0, keys.length - 1);
    }
    // the open cards made, in the tiles' order, the others closed
    function place(st, list) {
      st.open = list.map((m) => m.key).filter((k) => st.open.includes(k));
      for (const k of [...cards.keys()]) if (!st.open.includes(k) && closeCard(k) === false) st.open.push(k);
      for (const m of list) if (st.open.includes(m.key)) cardOf(m);
      const order = list.map((m) => cards.get(m.key)).filter(Boolean).map((c) => c.el);
      // moved only when out of order, and never with a control held (its capture would go)
      if (order.some((el, i) => holder.children[i] !== el) && !order.some((el) => Link.held(el))) holder.append(...order);
    }
    // from the left, as many as fit (a card wider than the lane alone still opens)
    function fill(st, list) {
      st.open = []; st.used = [];
      for (const m of list) {
        st.open.push(m.key);
        place(st, list);
        if (st.open.length > 1 && widthUsed(st.open) > room() + 0.5) { st.open.pop(); break; }
      }
      place(st, list);
      // the right-most used longest ago: a click on another tile closes from the right
      st.used = [...st.open].reverse();
    }
    // the cards used longest ago closed until the open ones fit, the one just opened and a held one kept
    function fit(st, list, keep) {
      place(st, list);
      while (st.open.length > 1 && widthUsed(st.open) > room() + 0.5) {
        const old = st.used.find((k) => k !== keep && st.open.includes(k) && !(cards.has(k) && Link.held(cards.get(k).el)));
        if (!old) break;
        st.open = st.open.filter((k) => k !== old);
        st.used = st.used.filter((k) => k !== old);
        place(st, list);
      }
    }
    function openCard(key) {
      const st = laneState(letter()), { list } = layerOf();
      if (!list.some((m) => m.key === key)) return;
      use(st, key);
      if (st.open.includes(key)) return;
      st.open.push(key);
      if (room() > 0) fit(st, list, key); else place(st, list);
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
        c.removeAttribute("shape");
      } else {
        c.setAttribute("shape", "flat");
        c.removeAttribute("path");
      }
      // the kit draws a chip as it enters the page and never again by itself: a tile kept the kit's stand-in line
      // whatever its modulator drew
      if (c.render) c.render();
    }

    function show() {
      if (!data) return;
      const st = laneState(letter());
      const { list, addable } = layerOf();
      // the tiles made again only when the list or a tile's dimming changes; a click on one only opens its card (below)
      const keys = list.map((m) => m.key + ":" + movesAny(m)).join(" ");
      if (keys !== shownKeys) {
        shownKeys = keys;
        chips.querySelectorAll('cs-chip[kind="mod"]').forEach((c) => c.remove());
        for (const m of list) {
          const c = document.createElement("cs-chip");
          c.setAttribute("kind", "mod");
          c.setAttribute("part", "source." + m.key);
          c.setAttribute("hint", nameWords(m) + dot + "click: its card below" + dot + "drag onto a knob: modulate it");
          c.setAttribute("hue", HUES[m.key === "step" ? "step" : m.family] || "modulation");
          c.toggleAttribute("data-unused", !movesAny(m));
          c.textContent = m.name;
          c._mod = m.key;
          c.addEventListener("click", () => { if (c._dragged) { c._dragged = false; return; } openCard(m.key); show(); });
          dragFrom(c, m);
          chips.insertBefore(c, adder && adder.parentElement === chips ? adder : null);
        }
        const none = chips.querySelector(".none") || chips.appendChild(Object.assign(document.createElement("span"), { className: "none" }));
        none.textContent = list.length ? "" : "No modulator in use in this layer";
      }
      addTile(addable || []);
      // the open cards: filled from the left for a sound loaded (or a layer first shown) once the lane has its width;
      // an added modulator's opened once the topic shows its tile
      const loads = data.loads ?? 0;
      if (st.loads !== loads && room() > 0) { st.loads = loads; fill(st, list); }
      else {
        place(st, list);
        // an open card grown wider (a route added, a setting shown): the oldest close, the last used kept
        if (st.open.length > 1 && room() > 0 && widthUsed(st.open) > room() + 0.5) fit(st, list, st.used[st.used.length - 1]);
      }
      if (asked && list.some((m) => m.key === asked)) { openCard(asked); asked = ""; }
      // each tile's own curve, set again only on the tile whose curve changed; the open ones lit
      for (const c of chips.querySelectorAll('cs-chip[kind="mod"]')) {
        curveOn(c, list.find((m) => m.key === c._mod));
        const lit = st.open.includes(c._mod);
        if (c.hasAttribute("chosen") !== lit) c.toggleAttribute("chosen", lit);
      }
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
        tile._dragged = false; // a drop elsewhere gave it no click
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
    /* The same with clicks (D720), from the words of a card with no route: a click on them, then a click on a marked
       knob makes the route; a knob that can't take it says so and the pick goes on; Escape or a press on anything else
       ends it. The knob under the pick takes no press of its own. In the Matrix view, which shows no knobs, the Matrix's
       menu of the settings it can move (matrix.js). */
    function pickKnob(from, m, ev) {
      if (Play.state("view") === "matrix") { SynthMatrix.pickTarget(from, letter(), m.source); return; }
      const drag = startDrag(from, m, "click a highlighted knob: modulate" + dot + "Esc: cancel", "click");
      const knobOf = (e) => (e.button === 0 && e.target.closest ? e.target.closest("cs-knob[setting]") : null);
      const swallow = (e) => { e.preventDefault(); e.stopPropagation(); };
      const move = (e) => drag.at(e.clientX, e.clientY);
      const press = (e) => {
        if (knobOf(e)) { swallow(e); return; }
        from._picked = from.contains(e.target); // a second click on the words ends it, no new pick
        end(null);
      };
      const click = (e) => {
        if (!knobOf(e)) return;
        swallow(e);
        if (drag.takes(e.clientX, e.clientY)) end(e); else move(e);
      };
      const key = (e) => { if (e.key === "Escape") end(null); };
      const on = { pointerdown: press, pointermove: move, click, keydown: key };
      function end(e) {
        for (const type in on) document.body.removeEventListener(type, on[type], true);
        HintPopup.quiet("pick", false);
        drag.end(e);
      }
      for (const type in on) document.body.addEventListener(type, on[type], true);
      HintPopup.quiet("pick", true);
      move(ev);
    }
    /* A route there is already, asked for again: its card open with its bar on that route, nothing added */
    function showRoute(m, key) {
      const rows = routesOf(m), at = rows.findIndex((r) => r.key === key), r = rows[at];
      if (!r) return;
      barAt.set(m.key, at);
      openCard(m.key);
      show();
      Link.notice(m.name + " \u2192 " + targetWords(r) + dot + "routed already, its amount is on " + m.name + "'s card");
    }
    /* A refused drop's words stand while the pointer is over that knob: each part of it the pointer comes to would have the
       kit say the knob's own */
    function keepSaying(k, words, say) {
      const over = (e) => { if (k.contains(e.target)) say(words); else stop(); };
      const stop = () => { document.removeEventListener("pointerover", over); document.removeEventListener("pointerdown", stop, true); };
      document.addEventListener("pointerover", over); // after the kit's
      document.addEventListener("pointerdown", stop, true);
      say(words);
    }
    // away: the hint line's words over no knob; how: what makes the route over one that takes it, a drop or a click
    function startDrag(tile, m, away = "drop onto a highlighted knob: modulate", how = "drop") {
      const panel = document.querySelector("cs-panel") || document.body;
      const SVG = "http://www.w3.org/2000/svg";
      const floater = make("div", { class: "mod-drag-chip" });
      floater.textContent = m.name;
      const lines = document.createElementNS(SVG, "svg");
      lines.setAttribute("class", "mod-drag-line");
      const line = document.createElementNS(SVG, "line");
      lines.append(line);
      panel.append(lines, floater);
      const room = Box.room(floater), r = room.box(tile.getBoundingClientRect()); // the label's and the line's own px
      line.setAttribute("x1", r.left + r.width / 2); line.setAttribute("y1", r.top + r.height / 2);
      // the knobs that take it; those it moves already, each with its route's key; why some refuse it (route.reach)
      let takers = new Set(), already = {}, why = {}, over = null, last = null;
      const knobs = () => document.querySelectorAll("cs-knob[setting]");
      Link.action("route.reach", { layer: letter(), source: m.source }).then((a) => {
        if (!floater.parentElement || !a || !a.ok) return;
        takers = new Set(a.ids || []); already = a.already || {}; why = a.why || {};
        for (const k of knobs()) k.toggleAttribute("data-takes", takers.has(k.getAttribute("setting")));
        if (last) at(...last); // the knob the pointer reached first, now it is known
      });
      const knobAt = (x, y) => { const el = document.elementFromPoint(x, y); return (el && el.closest && el.closest("cs-knob[setting]")) || null; };
      // the hint line's words while it drags (the panel's Rack::dragWordsOver): over nothing, over a knob that takes
      // it, over one it moves already, over one that cannot, with the reason where the player can act on it ("Chaos can't
      // modulate Octave: drop it on Semitone.")
      const wordsOver = (k) => {
        if (!k) return m.name + dot + away;
        const id = k.getAttribute("setting"), name = k.getAttribute("name");
        if (takers.has(id)) return m.name + " \u2192 " + name + dot + how + ": modulate";
        if (already[id]) return m.name + " \u2192 " + name + dot + "routed already" + dot + how + ": show the route";
        return m.name + " can't modulate " + name + (why[id] ? ": " + why[id] : "") + ".";
      };
      const say = (words) => { const h = document.querySelector("cs-hint"); if (h && h.say) h.say(words); };
      function at(x, y) {
        last = [x, y];
        const p = room.point(x, y);
        floater.style.left = p.x + "px"; floater.style.top = p.y + "px";
        line.setAttribute("x2", p.x); line.setAttribute("y2", p.y);
        const k = knobAt(x, y);
        if (over && over !== k) over.removeAttribute("data-drop");
        over = k && takers.has(k.getAttribute("setting")) ? k : null;
        if (over) over.setAttribute("data-drop", "");
        say(wordsOver(k));
      }
      // the kit says the hint line's words for what the pointer comes to, or for what holds its capture (a card's words
      // dragged): these after it, so they stand
      const again = (e) => at(e.clientX, e.clientY);
      document.addEventListener("pointerover", again);
      return {
        takes(x, y) { const k = knobAt(x, y), id = k && k.getAttribute("setting"); return !!id && (takers.has(id) || id in already); },
        at,
        end(e) {
          document.removeEventListener("pointerover", again);
          floater.remove(); lines.remove();
          for (const k of knobs()) { k.removeAttribute("data-takes"); k.removeAttribute("data-drop"); }
          const k = e && knobAt(e.clientX, e.clientY), id = k && k.getAttribute("setting");
          if (id && takers.has(id)) Link.act("route.add", { layer: letter(), source: m.source, id }, m.name);
          else if (id && already[id]) showRoute(m, already[id]);
          else if (k) keepSaying(k, wordsOver(k), say);
          else say("");
        },
      };
    }

    Link.subscribe("modulators", (d) => { data = d; show(); });
    Link.subscribe("routes", (d) => { routes = (d && d.routes) || []; show(); });
    Link.subscribe("pictures", (d) => { pics = (d && d.cards) || {}; show(); });
    Play.onState("layer", show);
    // the Matrix buttons' words; the lane drawn again, as a lane hidden had no width to fill
    Play.onState("view", () => { for (const c of cards.values()) c.matrix._words(); requestAnimationFrame(show); });
  });
})();
