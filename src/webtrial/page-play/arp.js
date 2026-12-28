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
            row.append(el("text", { x: at.x, y: cy + 3, style: DIM + ";font:var(--cs-weight-label) 9px var(--cs-font-label)" }, name));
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
  function attach(title) {
    const make = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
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
        const note = make("cs-button", "", noteWords(s)), oct = make("cs-button", "", octWords(s.octave));
        note.setAttribute("part", "arp.notes." + s.step);
        note.toggleAttribute("chosen", s.note >= 0);
        note.setAttribute("hint", "Step " + s.step + ": " + (s.note < 0 ? "the order's note" : ordinal(s.note + 1) + " note held") + " \u00B7 click: choose");
        oct.setAttribute("part", "arp.notes." + s.step + ".octave");
        oct.toggleAttribute("dim", s.note < 0);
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
        col.append(make("span", "box-label", String(s.step)), note, oct);
        return col;
      }));
    }
    if (/[?&]arpnotes=1(&|$)/.test(location.search)) show(true);
  }
  window.ArpNotes = { attach };
})();
