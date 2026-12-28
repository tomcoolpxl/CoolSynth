/* The Arp lane's part that is no setting (docs/design/web-ui-trial.md, "The Play view page"), in the Arp window beside
   the lens (lanes.js): the pattern from the topic arpPattern, a column a step of the page of 16 the step playing is on,
   the beats' lines over it, each note a bar at its pitch between the lowest and the highest, a rest nothing, a random
   step its span, the step playing shaded; under it the two Euclid loops from the arp topic's loops (as the engine
   builds them), a row of dots each. The captions and the hair lines are the card's own (component.js). */
(function () {
  "use strict";
  const NS = "http://www.w3.org/2000/svg";
  // the app's pattern screen in the lane, 244 by 69: the size where a box has none yet
  const W0 = 244, H0 = 69;
  const el = (tag, attrs, text) => {
    const e = document.createElementNS(NS, tag);
    for (const k in attrs) e.setAttribute(k, attrs[k]);
    if (text !== undefined) e.textContent = text;
    return e;
  };
  /* The picture's size: the app's 244 by 69, or, in a part that grows (strip.js growParts), its box's own size in CSS
     px, so it draws sharp at whatever room the lane gives it. */
  function sizeOf(box) {
    if (!box.hasAttribute("data-grow") || !(box.clientWidth > 0 && box.clientHeight > 0)) return { W: W0, H: H0 };
    return { W: box.clientWidth, H: box.clientHeight };
  }

  // in a part that grows, its least width: the token --arp-pattern-least (style.css), what a row too tight leaves it
  const least = (box) => (typeof getComputedStyle === "function" ? parseFloat(getComputedStyle(box).getPropertyValue("--arp-pattern-least")) || 0 : 0);

  const say = (words) => { const h = document.querySelector("cs-hint"); if (h && h.say) h.say(words); };
  const ARP = "fill:var(--cs-well-arp, var(--cs-arp))", DIM = "fill:var(--cs-well-dim)";

  /* The pattern's notes in a region { x, y, w, h }: the beats' lines and numbers over it (a beat 4 steps), the step
     playing shaded, each note a bar at its pitch, a rest nothing, a random step its span. */
  function notesIn(svg, p, r) {
    const col = r.w / 16, low = p.low, span = Math.max(1, p.high - p.low);
    const y = (n) => (p.high === p.low ? r.y + r.h / 2 : r.y + r.h - 3 - ((n - low) / span) * (r.h - 6));
    for (let b = 0; b < 4; b++) {
      const x = r.x + b * 4 * col;
      if (b) svg.append(el("line", { x1: x, y1: r.y - 9, x2: x, y2: r.y + r.h, style: "stroke:var(--cs-well-dim);stroke-width:1;opacity:.35" }));
      svg.append(el("text", { x: x + 2, y: r.y - 2, style: "fill:var(--cs-well-dim);font:var(--cs-weight-label) 9px var(--cs-font-label)" }, String(b + 1)));
    }
    p.steps.forEach((s, i) => {
      const x = r.x + i * col;
      if (i === p.playing) svg.append(el("rect", { x, y: r.y, width: col, height: r.h, style: "fill:var(--cs-well-ink);opacity:.16" }));
      if (s.rest) return;
      if (s.range) { svg.append(el("rect", { x: x + 1.5, y: y(s.high) - 1.5, width: col - 3, height: y(s.low) - y(s.high) + 3, rx: 1.5, style: ARP + ";opacity:.35" })); return; }
      for (const n of s.notes) svg.append(el("rect", { x: x + 1.5, y: y(n) - 1.5, width: col - 3, height: 3, rx: 1.5, style: ARP + `;opacity:${i === p.playing ? 1 : 0.8}` }));
    });
  }

  /* The two Euclid loops' rows in `svg` (the arp topic's loops, as the engine builds them): from at.x and at.y down, a
     row at.row high each, its name, then a dot a slot at.w / 16 apart after at.label, lit where it plays, the slot
     playing ringed; the rows dim while Euclid is off. show(loops) makes the dots again only when Euclid's on or a
     loop's length or hits changed, and else moves only a ring whose slot changed. Each row is a part for the MCP
     server's read_screen (at.prefix + "trigger" or "note"), its value its slots, its hits and the slot playing. */
  const LOOP_ROWS = [["trigger", "Trigger"], ["note", "Note"]];
  const loopWords = (loop, on) => {
    const hits = loop.hits.map((h, i) => (h ? i + 1 : 0)).filter(Boolean);
    return `${loop.length} slots, ${hits.length} triggers` + (hits.length ? " on " + hits.join(" ") : "")
      + (!on ? ", Euclid off" : loop.now >= 0 ? `, slot ${loop.now + 1} playing` : "");
  };
  function loopDots(svg, at) {
    const g = el("g", {}), rows = [];
    svg.append(g);
    let shape = "";
    function show(loops) {
      const now = loops ? JSON.stringify([loops.on, loops.trigger.length, loops.trigger.hits, loops.note.length, loops.note.hits]) : "";
      if (now !== shape) {
        shape = now;
        rows.length = 0;
        g.replaceChildren();
        if (loops) {
          g.setAttribute("opacity", loops.on ? 1 : 0.35);
          const pitch = (at.w - at.label) / 16;
          LOOP_ROWS.forEach(([key, name], r) => {
            const cy = at.y + r * at.row + at.row / 2;
            const row = el("g", { part: at.prefix + key, "aria-label": name + " loop" });
            if (at.names !== false) row.append(el("text", { x: at.x, y: cy + 3, style: DIM + ";font:var(--cs-weight-label) 9px var(--cs-font-label)" }, name));
            const xs = loops[key].hits.map((hit, i) => {
              const cx = at.x + at.label + i * pitch + pitch / 2;
              row.append(el("circle", { cx, cy, r: hit ? 3.2 : 2, style: hit ? ARP : DIM + ";opacity:.5" }));
              return cx;
            });
            const ring = el("circle", { cx: 0, cy, r: 5, visibility: "hidden", style: "fill:none;stroke:var(--cs-well-ink);stroke-width:1.2" });
            row.append(ring);
            g.append(row);
            rows.push({ key, row, ring, xs, at: -2, words: "" });
          });
        }
      }
      if (!loops) return;
      for (const r of rows) {
        const loop = loops[r.key], slot = loops.on && loop.now >= 0 && loop.now < r.xs.length ? loop.now : -1;
        if (slot !== r.at) {
          r.at = slot;
          if (slot >= 0) r.ring.setAttribute("cx", r.xs[slot]);
          r.ring.setAttribute("visibility", slot >= 0 ? "visible" : "hidden");
        }
        const words = loopWords(loop, loops.on);
        if (words !== r.words) { r.words = words; r.row.setAttribute("aria-valuetext", words); }
      }
    }
    return { show };
  }

  /* The Arp window: the pattern in its upper part, the loops' rows at its foot, drawn in the box's size; the pattern
     drawn again only when it changed, the loops as loopDots says, the whole again at a new size. */
  const ROW = 13, LABEL = 36, FOOT = LOOP_ROWS.length * ROW + 6;
  function patternWindow(box) {
    let p = null, loops = null, last = "", size = "", notes = null, dots = null;
    function build() {
      const { W, H } = sizeOf(box);
      size = W + "x" + H;
      last = "";
      const svg = el("svg", { width: W, height: H, viewBox: `0 0 ${W} ${H}` });
      notes = el("g", {});
      svg.append(notes);
      dots = loopDots(svg, { x: 4, y: H - FOOT + 3, w: W - 10, row: ROW, label: LABEL, prefix: "arp.loops." });
      box.replaceChildren(svg);
    }
    function showNotes() {
      if (!p) return;
      const now = JSON.stringify(p);
      if (now === last) return;
      last = now;
      const { W, H } = sizeOf(box);
      notes.replaceChildren();
      notesIn(notes, p, { x: 4, y: 10, w: W - 8, h: H - 10 - FOOT - 4 });
    }
    function resize() {
      const s = sizeOf(box);
      if (s.W + "x" + s.H === size) return;
      build();
      showNotes();
      dots.show(loops);
    }
    build();
    box.addEventListener("pointermove", () => {
      if (!loops) return;
      const l = (x) => `${x.length} slots, ${x.hits.filter(Boolean).length} triggers`;
      say(loops.on ? `Euclid  Trigger loop: ${l(loops.trigger)} \u00B7 Note loop: ${l(loops.note)}` : "Euclid off: the loops do nothing \u00B7 turn on Euclid");
    });
    const stops = [Link.subscribe("arpPattern", (x) => { p = x; showNotes(); }),
      Link.subscribe("arp", (a) => { loops = (a && a.loops) || null; dots.show(loops); })];
    return { resize, stop: () => stops.forEach((s) => s && s()) };
  }

  SynthComponent.definePart("arpPattern", {
    width: least,
    make(box) {
      box.setAttribute("hint", "The pattern: the notes the arp plays, a column a step, the step playing shaded; under it the Euclid loops");
      const w = patternWindow(box);
      // a part that grows draws again when its box changes size
      const ro = box.hasAttribute("data-grow") && typeof ResizeObserver === "function" ? new ResizeObserver(w.resize) : null;
      if (ro) ro.observe(box);
      return () => { if (ro) ro.disconnect(); w.stop(); };
    },
  });

  /* The arp's own notes per step (the panel's Notes lane, ArpStepGrid; kept with the sound, D672): a box beside the
     Arp's plate, opened by Notes on its title; a step follows the order, or plays a held note (1st the lowest; past the
     notes held it counts round) shifted by whole octaves, -2 to +2. From the arp topic's stepNotes; a pick is
     arp.setNote { step, note, octave } (note left out: the order's), one undo step; Clear edits arp.clearNotes. The
     steps shown: the arp's steps (layer A's), all of them while it has none. */
  const NOTES = 8, OCTAVES = [-2, -1, 0, 1, 2];
  const ordinal = (n) => n + (n % 10 === 1 && n % 100 !== 11 ? "st" : n % 10 === 2 && n % 100 !== 12 ? "nd" : n % 10 === 3 && n % 100 !== 13 ? "rd" : "th");
  const octWords = (o) => (o === 0 ? "0 oct" : (o > 0 ? "+" : "\u2212") + Math.abs(o) + " oct");
  const noteWords = (s) => (s.note < 0 ? "Order" : ordinal(s.note + 1));
  const make = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
  /* A step's note and octave buttons (the Notes box's and the larger view's), their parts under prefix: a click opens
     the step's choices, a pick is arp.setNote */
  function noteButtons(s, prefix) {
    // each with its short words too, shown where a column is too narrow for the long (the larger view's data-short)
    const words = (long, short) => { const b = make("cs-button"); b.setAttribute("aria-label", long); b.append(make("span", "words-long", long), make("span", "words-short", short)); return b; };
    const note = words(noteWords(s), s.note < 0 ? "Ord" : ordinal(s.note + 1)), oct = words(octWords(s.octave), octWords(s.octave).replace(" oct", ""));
    note.setAttribute("part", prefix + s.step);
    note.toggleAttribute("chosen", s.note >= 0);
    note.setAttribute("hint", "Step " + s.step + ": " + (s.note < 0 ? "the order's note" : ordinal(s.note + 1) + " note held") + " \u00B7 click: choose");
    oct.setAttribute("part", prefix + s.step + ".octave");
    oct.toggleAttribute("dim", s.note < 0);
    oct.setAttribute("hint", "Step " + s.step + ": " + (s.note < 0 ? "the order's octave" : octWords(s.octave)) + " \u00B7 click: choose");
    const set = (n, o) => Link.act("arp.setNote", n < 0 ? { step: s.step, octave: 0 } : { step: s.step, note: n, octave: o }, "Step " + s.step);
    note.addEventListener("click", (ev) => {
      ev.stopPropagation();
      const items = [{ name: "Order", chosen: s.note < 0, n: -1 }].concat(Array.from({ length: NOTES }, (_, i) => ({ name: ordinal(i + 1) + " note", chosen: s.note === i, n: i })));
      SynthComponent.menu(note, "Step " + s.step, items, (_, it) => set(it.n, s.octave), { open: true });
    });
    oct.addEventListener("click", (ev) => {
      ev.stopPropagation();
      if (s.note < 0) return;
      SynthComponent.menu(oct, "Step " + s.step, OCTAVES.map((o) => ({ name: octWords(o), chosen: s.octave === o, o })), (_, it) => set(s.note, it.o), { open: true });
    });
    return [note, oct];
  }
  function attach(title) {
    const open = make("cs-button", "cs-plain side-more", "Notes\u2026");
    open.setAttribute("part", "arp.notes");
    open.setAttribute("hint", "Notes: each step's own note, or the order's");
    title.append(open);
    const box = make("cs-box", "arp-notes");
    for (const [k, v] of Object.entries({ id: "arpNotes", part: "arp.notes.box", "data-box": "beside", "data-box-title": "Arp notes", hidden: "" })) box.setAttribute(k, v);
    const grid = make("div", "arp-notes-steps"), foot = make("div", "box-row"), clear = make("cs-button", "", "Clear edits");
    clear.setAttribute("part", "arp.notes.clear");
    clear.addEventListener("click", () => { if (!clear.hasAttribute("dim")) Link.act("arp.clearNotes", {}, "Clear edits"); });
    foot.append(clear);
    box.append(grid, foot);
    document.getElementById("views").append(box);
    const wired = Box.wire(box, { close: () => show(false) }); // ×, Escape or Notes again close it (its menus are outside it)
    let stop = null, last = "";
    function show(on) {
      wired.show(on);
      if (!on) { if (stop) { stop(); stop = null; } last = ""; return; }
      if (!stop) stop = Link.subscribe("arp", draw);
      Box.place(box, title.parentElement);
    }
    open.addEventListener("click", (ev) => { ev.stopPropagation(); show(!wired.shown()); });
    function draw(a) {
      const own = (a && a.stepNotes) || [], count = (a && a.layers && a.layers[0] && a.layers[0].steps) || own.length;
      const shown = own.slice(0, count), now = JSON.stringify(shown);
      if (now === last) return;
      last = now;
      const edited = own.filter((s) => s.note >= 0).length;
      clear.textContent = "Clear edits" + (edited ? " (" + edited + (edited === 1 ? " step)" : " steps)") : "");
      clear.toggleAttribute("dim", !edited);
      grid.replaceChildren(...shown.map((s) => {
        const col = make("div", "arp-notes-step");
        col.append(make("span", "box-label", String(s.step)), ...noteButtons(s, "arp.notes."));
        return col;
      }));
    }
    if (/[?&]arpnotes=1(&|$)/.test(location.search)) show(true);
  }
  window.ArpNotes = { attach };

  /* The larger Arp view (the option arpview; the stand-in's mock-up, no C++ of its own): over the views, opened by Open
     on the Arp window's title and on the Arp lane's tag, closed by its × or Escape. Its head is the Arp lane again (the
     same description, strip.js: the arp's settings with Euclid's); under it a well a column a step (16) holding, by its
     rows (style.css, shares of the well): the pattern's notes with the beats' lines and the step playing shaded, each
     step's velocity and length (the engine's arpStepVelocity1 to 16 and arpStepLength1 to 16, dragged), its on/off key
     (arpStepOn1 to 16, clicked), its own note and octave (the Notes box's buttons), the two Euclid loops' dots (loopDots).
     A step past the arp's Steps dim. Built at its first opening; while closed it follows nothing. A value change moves
     only its own step's bar; the notes are drawn again only when the pattern changed, the lanes again at a new size. */
  const BIG = Options.declare("arpview", {
    about: "A larger Arp view over the Play view, opened by Open on the Arp window and the Arp lane",
    values: { off: "None (now)", on: "The larger Arp view" },
    default: "off",
    see: { view: "play", arp: "on", euclid: "on", chord: "60,64,67", arpview: "open" },
  });
  /* Its size (the option arpviewsize, with arpview on): whole, over the views (box.js's "views"); overscope, in the
     lens's place, the lens hidden (style.css .lensrow[data-arp-view]); split, beside the lens, each half the scope's
     width; drawer, over the rows between the lens and the Arp row, on the Arp row's top (measured from those rows at
     each change of their size); box, a box over the dimmed views, centred. The sizes that leave the Arp row in sight
     (overscope, split, drawer) have no head of their own: the Arp's controls are in that row. */
  const SIZE = Options.declare("arpviewsize", {
    about: "The larger Arp view's size: over the whole Play view, or a part of it",
    values: { whole: "Over the whole Play view (now)", overscope: "In the scope's place", split: "Half the scope's width, the scope live",
      drawer: "Up from the Arp row over the knobs and the Layer row", box: "A box over the dimmed Play view" },
    default: "whole",
    see: { view: "play", arp: "on", euclid: "on", chord: "60,64,67", arpview: "open", "opt.arpview": "on" },
  });
  const ANCHOR = { whole: "views", box: "float" }[SIZE] || "in"; // box.js's anchor: "in" a place of the Play view
  const HEADED = SIZE === "whole" || SIZE === "box";
  const STEPS = 16;
  const stepIds = (n) => ({ velocity: "arpStepVelocity" + n, length: "arpStepLength" + n, on: "arpStepOn" + n });
  const pct = (v) => Math.round(v * 100) + " %";
  const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
  const noteName = (n) => NAMES[n % 12] + (Math.floor(n / 12) - 2);
  const normOf = (id) => { const e = Link.get(id); return e && typeof e.norm === "number" ? e.norm : 0; };
  const valueOf = (id) => { const e = Link.get(id); return e && typeof e.value === "number" ? e.value : 0; };
  // the well's rows: [key, label]; their heights style.css's (grid rows of .arp-view-steps)
  const VIEW_ROWS = [["notes", ""], ["velocity", "Velocity"], ["length", "Length"], ["on", "On/Off"], ["note", "Note"], ["octave", "Octave"], ["loops", LOOP_ROWS.map((r) => r[1] + " loop")]];

  function arpView(lane) {
    const box = make("cs-box", "arp-view");
    for (const [k, v] of Object.entries({ id: "arpView", part: "arpView", "data-box": ANCHOR, "data-size": SIZE, "data-box-title": "Arp", hidden: "" })) box.setAttribute(k, v);
    const well = make("div", "arp-view-steps"), cells = {};
    well.style.setProperty("--arp-view-steps", STEPS); // the note and octave buttons' columns (style.css)
    for (const [key, label] of VIEW_ROWS) {
      const name = make("span", "arp-view-label"), cell = make("div", "arp-view-" + key);
      for (const words of [].concat(label)) name.append(make("span", "", words)); // the loops' row: a name a loop
      name.style.gridRow = cell.style.gridRow = String(VIEW_ROWS.findIndex((r) => r[0] === key) + 1);
      well.append(name, cell);
      cells[key] = cell;
    }
    box.append(well);
    // its place: over the views, in the lens's row (before the lens, or after it for split), or the box with a veil
    // under it that takes a press outside. The lens's row is made after the Arp's (lens.js), so it is found at the
    // first opening
    const views = document.getElementById("views");
    views.append(box);
    let veil = null, lensrow = null, under = null;
    if (SIZE === "box") { veil = make("div", "arp-view-veil"); veil.hidden = true; views.insertBefore(veil, box); }
    const wired = Box.wire(box, { close: () => show(false), outside: SIZE === "box" });
    function home() {
      if (lensrow) return;
      lensrow = views.querySelector(".lensrow");
      const lens = lensrow && lensrow.querySelector(".lens");
      under = lensrow && lensrow.nextElementSibling;
      if (SIZE === "overscope" && lens) lensrow.insertBefore(box, lens);
      else if (SIZE === "split" && lens) lens.after(box);
    }
    // drawer: from the top of the row under the lens (the knobs) to the Arp row's top, as wide as the Arp row; the
    // rows' own rects, measured again only when one of them changes size
    const arpRow = lane.parentElement;
    function placeDrawer() {
      if (SIZE !== "drawer" || !under || !arpRow) return;
      box.style.visibility = arpRow.getClientRects().length ? "" : "hidden"; // the Arp row not shown (another view): nor the drawer
      const k = views.currentCSSZoom || 1, v = views.getBoundingClientRect(), a = under.getBoundingClientRect(), r = arpRow.getBoundingClientRect();
      Object.assign(box.style, { left: (r.left - v.left) / k + "px", top: (a.top - v.top) / k + "px", width: r.width / k + "px", height: Math.max(0, r.top - a.top) / k + "px" });
    }
    const placed = SIZE === "drawer" && typeof ResizeObserver === "function" ? new ResizeObserver(placeDrawer) : null;
    let head = null, stops = [], size = "", p = null, lastNotes = "", lastSteps = "", count = STEPS, bars = [], dots = null;
    const svgIn = (cell) => {
      const w = cell.clientWidth || 0, h = cell.clientHeight || 0, svg = el("svg", { width: w, height: h, viewBox: `0 0 ${w} ${h}` });
      cell.replaceChildren(svg);
      return { svg, w, h, col: w / STEPS };
    };

    // the notes, again only when the pattern changed (or the size)
    function showNotes() {
      if (!p) return;
      const now = JSON.stringify(p);
      if (now === lastNotes) return;
      lastNotes = now;
      const { svg, w, h } = svgIn(cells.notes);
      notesIn(svg, p, { x: 0, y: ROW, w, h: h - ROW });
    }
    // each step's velocity, length and on/off: made at a size; a value sets only its own step's marks
    function build() {
      const v = svgIn(cells.velocity), l = svgIn(cells.length), o = svgIn(cells.on);
      bars = [];
      for (let i = 0; i < STEPS; i++) {
        const n = i + 1, id = stepIds(n), x = i * v.col;
        const vg = el("g", { setting: id.velocity, "data-link": "off", "aria-label": "Velocity, step " + n });
        const vbar = el("rect", { x: x + 1.5, width: v.col - 3, rx: 1.5, style: ARP });
        vg.append(el("rect", { x: x + 1.5, y: 0, width: v.col - 3, height: v.h, rx: 1.5, style: DIM + ";opacity:.15" }), vbar);
        const lg = el("g", { setting: id.length, "data-link": "off", "aria-label": "Length, step " + n });
        const lbar = el("rect", { x: x + 1.5, y: 0, height: l.h, rx: 1.5, style: ARP });
        lg.append(el("rect", { x: x + 1.5, y: 0, width: l.col - 3, height: l.h, rx: 1.5, style: DIM + ";opacity:.15" }), lbar);
        const og = el("g", { setting: id.on, "data-link": "off", "aria-label": "Step " + n + " on" });
        const key = el("rect", { x: x + 1, y: 0.5, width: o.col - 2, height: o.h - 1, rx: 2 });
        const num = el("text", { x: x + o.col / 2, y: o.h / 2 + 3, "text-anchor": "middle" }, String(n));
        og.append(key, num);
        v.svg.append(vg); l.svg.append(lg); o.svg.append(og);
        bars.push({ vg, vbar, lg, lbar, og, key, num, vh: v.h, lw: l.col - 3 });
      }
      for (let n = 1; n <= STEPS; n++) mark(n);
      dim();
    }
    function mark(n) {
      const b = bars[n - 1];
      if (!b) return;
      const id = stepIds(n), v = normOf(id.velocity), l = normOf(id.length), on = normOf(id.on) >= 0.5;
      b.vbar.setAttribute("y", b.vh * (1 - v));
      b.vbar.setAttribute("height", b.vh * v);
      b.lbar.setAttribute("width", b.lw * l);
      for (const bar of [b.vbar, b.lbar]) bar.style.opacity = on ? "" : ".35";
      b.key.setAttribute("style", on ? "fill:var(--cs-well-ink);opacity:.85" : "fill:none;stroke:var(--cs-well-dim);stroke-width:1");
      b.num.setAttribute("style", `fill:${on ? "var(--cs-well, #10161a)" : "var(--cs-well-dim)"};font:var(--cs-weight-label-bold) var(--text-9) var(--cs-font-mono)`);
      b.vg.setAttribute("aria-valuetext", pct(v));
      b.lg.setAttribute("aria-valuetext", pct(l));
      b.og.setAttribute("aria-valuetext", on ? "On" : "Off");
    }
    // a step past the arp's Steps dim
    function dim() {
      bars.forEach((b, i) => { for (const g of [b.vg, b.lg, b.og]) g.setAttribute("opacity", i < count ? 1 : 0.3); });
      for (const c of [...cells.note.children, ...cells.octave.children]) c.toggleAttribute("data-past", Number(c.dataset.step) > count);
    }
    // each step's own note and octave, again only when they changed
    function showSteps(a) {
      const own = (a && a.stepNotes) || [], now = JSON.stringify(own);
      if (now === lastSteps) return;
      lastSteps = now;
      const notes = [], octaves = [];
      for (const s of own.slice(0, STEPS)) {
        const [note, oct] = noteButtons(s, "arpView.notes.");
        note.dataset.step = oct.dataset.step = s.step;
        notes.push(note); octaves.push(oct);
      }
      cells.note.replaceChildren(...notes);
      cells.octave.replaceChildren(...octaves);
      dim();
      tight();
    }
    // the buttons' short words where a long one does not fit its column (at a new size or new buttons only)
    function tight() {
      well.removeAttribute("data-short");
      const buttons = [...cells.note.children, ...cells.octave.children];
      well.toggleAttribute("data-short", buttons.some((b) => b.scrollWidth > b.clientWidth + 1));
    }
    function resize() {
      const now = cells.velocity.clientWidth + "x" + well.clientHeight;
      if (now === size) return;
      size = now;
      lastNotes = "";
      showNotes();
      build();
      const { svg, w, h } = svgIn(cells.loops);
      dots = loopDots(svg, { x: 0, y: 0, w, row: h / LOOP_ROWS.length, label: 0, names: false, prefix: "arpView.loops." }); // the rows' names are the well's labels
      dots.show(loopsNow);
      tight();
    }
    let loopsNow = null;
    const ro = typeof ResizeObserver === "function" ? new ResizeObserver(resize) : null;

    // the hint line: what the pointer is on, with its value
    function at(ev) {
      const cell = VIEW_ROWS.map((r) => cells[r[0]]).find((c) => c.contains(ev.target));
      if (!cell || !cell.getBoundingClientRect) return null;
      const b = cell.getBoundingClientRect(), key = VIEW_ROWS.find((r) => cells[r[0]] === cell)[0];
      const step = Math.min(STEPS - 1, Math.max(0, Math.floor(((ev.clientX - b.left) / (b.width || 1)) * STEPS))) + 1;
      return { key, step, y: ev.clientY - b.top, h: b.height, w: b.width };
    }
    // set: a value just sent, before the synth's answer comes back
    function words(a, set = {}) {
      if (!a) return "";
      const id = stepIds(a.step), now = (k) => (k in set ? set[k] : normOf(k));
      if (a.key === "velocity") return `Velocity, step ${a.step}  ${pct(now(id.velocity))} of the key's velocity \u00B7 drag`;
      if (a.key === "length") { const l = now(id.length), g = valueOf("arpGate"); return `Length, step ${a.step}  ${pct(l)} of Gate ${pct(g)} = ${pct(l * g)} \u00B7 drag`; }
      if (a.key === "on") return `Step ${a.step}: ${now(id.on) >= 0.5 ? "on \u00B7 click: off" : "off \u00B7 click: on"}`;
      if (a.key === "notes") {
        const s = p && p.steps[a.step - 1];
        return s ? `Step ${a.step}: ${s.rest ? "rest" : s.range ? "random" : s.notes.map(noteName).join(" ")}` : "";
      }
      if (a.key === "loops" && loopsNow) {
        const [k, name] = LOOP_ROWS[a.y < a.h / 2 ? 0 : 1];
        return `${name} loop: ${loopWords(loopsNow[k], loopsNow.on)}`;
      }
      return "";
    }
    let dragging = false;
    well.addEventListener("pointermove", (ev) => { if (!dragging) { const w = words(at(ev)); if (w) say(w); } });
    well.addEventListener("pointerdown", (ev) => {
      const a = at(ev);
      if (!a || ev.button !== 0) return;
      const id = stepIds(a.step);
      if (a.key === "on") { const v = normOf(id.on) >= 0.5 ? 0 : 1; Link.set(id.on, v); say(words(a, { [id.on]: v })); return; }
      if (a.key !== "velocity" && a.key !== "length") return;
      // velocity: the bar's top where the pointer is; length: the bar's end where the pointer is
      const target = id[a.key], cell = cells[a.key];
      const set = (e) => {
        const b = cell.getBoundingClientRect(), x = (e.clientX - b.left) / (b.width || 1) * STEPS - (a.step - 1);
        const v = a.key === "velocity" ? 1 - (e.clientY - b.top) / (b.height || 1) : x;
        const to = Math.min(1, Math.max(0, v));
        Link.set(target, to);
        say(words(a, { [target]: to }));
      };
      dragging = true; Link.begin(target); set(ev);
      if (well.setPointerCapture) well.setPointerCapture(ev.pointerId);
      const up = () => { dragging = false; Link.end(target); well.removeEventListener("pointermove", set); well.removeEventListener("pointerup", up); };
      well.addEventListener("pointermove", set); well.addEventListener("pointerup", up);
    });

    function show(on) {
      if (on) home();
      wired.show(on);
      if (lensrow && ANCHOR === "in" && SIZE !== "drawer") { if (on) lensrow.setAttribute("data-arp-view", SIZE); else lensrow.removeAttribute("data-arp-view"); } // the lens hidden or halved
      if (veil) { veil.hidden = !on; views.toggleAttribute("data-arp-veil", on); } // the views dimmed under the box
      if (!on) { stops.forEach((s) => s && s()); stops = []; if (ro) ro.disconnect(); if (placed) placed.disconnect(); return; }
      if (placed) { placeDrawer(); for (const e of [views, under, arpRow]) placed.observe(e); }
      // the head: the Arp lane again, its cards the same topic's (strip.js), built once; not where the Arp row is in sight
      if (!head && HEADED) {
        const d = lane._desc;
        head = SynthStrip.build(box, [[Object.assign({}, d, { id: "arpViewLane", part: "arpView.lane", cards: "arpView", parts: [], partsIn: null,
          growParts: false, fold: false, spread: true,
          attrs: Object.fromEntries(Object.entries(d.attrs || {}).filter(([k]) => k !== "when")) })]], well); // idle as the lane, in any view
      }
      size = "";
      lastNotes = lastSteps = "";
      resize();
      if (ro) ro.observe(well);
      stops.push(Link.subscribe("arpPattern", (x) => { p = x; showNotes(); }),
        Link.subscribe("arp", (a) => {
          loopsNow = (a && a.loops) || null;
          if (dots) dots.show(loopsNow);
          showSteps(a);
          const c = Math.min(STEPS, valueOf("arpSteps") || STEPS);
          if (c !== count) { count = c; dim(); }
        }),
        Link.on("arpSteps", () => { const c = Math.min(STEPS, valueOf("arpSteps") || STEPS); if (c !== count) { count = c; dim(); } }));
      for (let n = 1; n <= STEPS; n++) for (const id of Object.values(stepIds(n))) stops.push(Link.on(id, () => mark(n)));
    }
    return { show, shown: () => wired.shown() };
  }

  /* With the option on: Open on the Arp window's title and on the Arp lane's tag (lanes.js calls this once both are
     made); arpview=open in the address opens the view at start. */
  function attachView(title, lane) {
    if (BIG !== "on" || !lane) return;
    let view = null;
    const open = () => { if (!view) view = arpView(lane); view.show(true); };
    const button = make("cs-button", "cs-plain side-more", "Open");
    button.setAttribute("part", "arp.open");
    button.setAttribute("hint", "Open: the larger Arp view");
    button.addEventListener("click", (ev) => { ev.stopPropagation(); open(); });
    title.append(button);
    // on the lane's tag, above its eye: the eye's own place and look (strip.js, style.css)
    const tag = make("span", "strip-open");
    tag.setAttribute("part", (lane.getAttribute("part") || lane.id) + ".open");
    tag.setAttribute("hint", "Open the larger Arp view");
    const icon = el("svg", { viewBox: "0 0 14 14", width: 14, height: 14 });
    icon.append(el("path", { d: "M8 2h4v4M6 12H2V8M12 2 8 6M2 12l4-4", style: "fill:none;stroke:currentColor;stroke-width:1.4;stroke-linecap:round" }));
    tag.append(icon);
    tag.addEventListener("click", (ev) => { ev.stopPropagation(); open(); });
    lane.append(tag);
    // at start once every part is made (lens.js's row comes after the lanes'): after the other ready handlers
    if (/[?&]arpview=open(&|$)/.test(location.search)) Link.ready.then(open);
  }
  window.ArpView = { attach: attachView };
})();
