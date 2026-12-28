/* The Arp lane's part that is no setting (docs/design/web-ui-trial.md, "The Play view page"), at the lane's end
   (lanes.js): the pattern's picture from the topic arpPattern, a column a step of the page of 16 the step playing is
   on, each note a block at its pitch between the lowest and the highest, a rest a dot, a random step its span, the step
   playing lit; the order's name under it, with "on C E G" while no notes are held (the full view's pattern screen's
   example). The captions and the hair lines are the card's own (component.js, the groups the synth gives). */
(function () {
  "use strict";
  const NS = "http://www.w3.org/2000/svg";
  // the app's pattern screen in the lane, 244 by 69: its margins, the blocks' foot 50 down and the words' line under it
  const W0 = 244, H0 = 69, X0 = 6, TOP = 6, FOOT0 = 50, WORDS = 6;
  const el = (tag, attrs, text) => {
    const e = document.createElementNS(NS, tag);
    for (const k in attrs) e.setAttribute(k, attrs[k]);
    if (text !== undefined) e.textContent = text;
    return e;
  };
  /* The picture's size: the app's 244 by 69, or, in a part that grows (strip.js growParts), its box's own size in CSS
     px, so it draws sharp at whatever room the lane gives it; the room under the blocks for the words stays the app's. */
  function sizeOf(box) {
    if (!box.hasAttribute("data-grow") || !(box.clientWidth > 0 && box.clientHeight > 0)) return { W: W0, H: H0 };
    return { W: box.clientWidth, H: box.clientHeight };
  }

  function draw(box, p) {
    const { W, H } = sizeOf(box), FOOT = H - (H0 - FOOT0);
    const svg = el("svg", { width: W, height: H, viewBox: `0 0 ${W} ${H}` });
    const col = (W - 2 * X0) / 16;
    const low = p.low, span = Math.max(1, p.high - p.low);
    const y = (n) => p.high === p.low ? (TOP + FOOT) / 2 : FOOT - 3 - ((n - low) / span) * (FOOT - TOP - 6);
    p.steps.forEach((s, i) => {
      const x = X0 + i * col;
      if (i === p.playing) svg.append(el("rect", { x: x + 0.5, y: TOP - 3, width: col - 1, height: FOOT - TOP + 3, rx: 2, style: "fill:var(--cs-well-ink);opacity:.16" }));
      if (s.rest) { svg.append(el("circle", { cx: x + col / 2, cy: FOOT - 2, r: 1.2, style: "fill:var(--cs-well-dim)" })); return; }
      if (s.range) { svg.append(el("rect", { x: x + 2, y: y(s.high) - 1.5, width: col - 4, height: y(s.low) - y(s.high) + 3, rx: 1.5, style: "fill:var(--cs-well-arp, var(--cs-arp));opacity:.35" })); return; }
      for (const n of s.notes)
        svg.append(el("rect", { x: x + 2, y: y(n) - 1.5, width: col - 4, height: 3, rx: 1.5, style: `fill:var(--cs-well-arp, var(--cs-arp));opacity:${i === p.playing ? 1 : 0.8}` }));
    });
    const words = (p.pattern || "") + (p.example ? " · on C E G" : "") + (p.pages > 1 ? `  ${p.page + 1}/${p.pages}` : "");
    svg.append(el("text", { x: X0, y: H - WORDS, style: "fill:var(--cs-well-dim);font:var(--cs-weight-label) 10px var(--cs-font-label)" }, words));
    box.replaceChildren(svg);
  }

  // in a part that grows, its least width: the token --arp-pattern-least (style.css), what a row too tight leaves it
  const least = (box) => (typeof getComputedStyle === "function" ? parseFloat(getComputedStyle(box).getPropertyValue("--arp-pattern-least")) || 0 : 0);

  /* What the Arp window beside the lens shows (lanes.js puts the pattern there): the pattern as now; the steps, the
     pattern's notes by pitch over each step's velocity, length and on/off (the arp's host settings arpStepVelocity1 to
     16, arpStepLength1 to 16, arpStepOn1 to 16, dragged and clicked there); or the pattern over the two Euclid loops as
     rows of dots (the arp topic's loops). Each drawn in the box's size, again only when what it shows changed. */
  const WINDOW = Options.declare("arpwindow", {
    about: "What the Arp window beside the scope shows: the pattern, the steps with their velocity, length and on/off, or the pattern over the Euclid loops",
    values: { pattern: "The pattern (now)", steps: "Steps: notes, velocity, length, on", loops: "The pattern over the Euclid loops" },
    default: "pattern",
    see: { view: "play", arp: "on", euclid: "on", chord: "60,64,67" },
  });
  const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
  const noteName = (n) => NAMES[n % 12] + (Math.floor(n / 12) - 2);
  const pct = (v) => Math.round(v * 100) + " %";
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

  /* The steps: the pattern, then per step its velocity (a bar up from the foot), its length (a bar along) and its on/off
     (a numbered key, lit while on); a step past the arp's Steps dim. Velocity and length dragged up and down, on/off
     clicked; the hint line says the step's value, a length of the Gate's too. */
  const ids = (n) => ({ on: "arpStepOn" + n, velocity: "arpStepVelocity" + n, length: "arpStepLength" + n });
  function stepsWindow(box) {
    let p = null, queued = false, rows = null, W = 0;
    const value = (id) => { const e = Link.get(id); return e && typeof e.norm === "number" ? e.norm : 0; };
    const plainOf = (id) => { const e = Link.get(id); return e && typeof e.value === "number" ? e.value : 0; };
    function draw() {
      queued = false;
      if (!p) return;
      const s = sizeOf(box); W = s.W;
      const H = s.H, top = 10, room = H - top - 10;
      const ph = Math.round(room * 0.45), vh = Math.round(room * 0.29), lh = Math.max(8, Math.round(room * 0.1));
      rows = { x: 4, w: W - 8, pattern: [top, ph], velocity: [top + ph + 4, vh], length: [top + ph + 4 + vh + 3, lh] };
      rows.on = [rows.length[0] + lh + 3, Math.max(10, H - (rows.length[0] + lh + 3) - 1)];
      const svg = el("svg", { width: W, height: H, viewBox: `0 0 ${W} ${H}` }), col = rows.w / 16, count = plainOf("arpSteps") || 16;
      notesIn(svg, p, { x: rows.x, y: rows.pattern[0], w: rows.w, h: rows.pattern[1] });
      for (let i = 0; i < 16; i++) {
        const x = rows.x + i * col, id = ids(i + 1), g = el("g", { opacity: i < count ? 1 : 0.3 });
        const [vy, vH] = rows.velocity, [ly, lH] = rows.length, [oy, oH] = rows.on, v = value(id.velocity), l = value(id.length), on = value(id.on) >= 0.5;
        g.append(el("rect", { x: x + 1.5, y: vy, width: col - 3, height: vH, rx: 1.5, style: DIM + ";opacity:.15" }),
          el("rect", { x: x + 1.5, y: vy + vH * (1 - v), width: col - 3, height: vH * v, rx: 1.5, style: ARP + (on ? "" : ";opacity:.35") }),
          el("rect", { x: x + 1.5, y: ly, width: col - 3, height: lH, rx: 1.5, style: DIM + ";opacity:.15" }),
          el("rect", { x: x + 1.5, y: ly, width: (col - 3) * l, height: lH, rx: 1.5, style: ARP + (on ? "" : ";opacity:.35") }),
          el("rect", { x: x + 1, y: oy, width: col - 2, height: oH, rx: 2, style: on ? "fill:var(--cs-well-ink);opacity:.85" : "fill:none;stroke:var(--cs-well-dim);stroke-width:1" }),
          el("text", { x: x + col / 2, y: oy + oH / 2 + 3, "text-anchor": "middle", style: `fill:${on ? "var(--cs-well, #10161a)" : "var(--cs-well-dim)"};font:var(--cs-weight-label-bold) 8px var(--cs-font-mono)` }, String(i + 1)));
        svg.append(g);
      }
      box.replaceChildren(svg);
    }
    const later = () => { if (!queued) { queued = true; requestAnimationFrame(draw); } };
    // where the pointer is: the step and the row
    function at(ev) {
      const svg = box.firstChild;
      if (!rows || !svg || !svg.getBoundingClientRect) return null;
      const b = svg.getBoundingClientRect(), k = b.width / W || 1, x = (ev.clientX - b.left) / k, y = (ev.clientY - b.top) / k;
      const step = Math.min(15, Math.max(0, Math.floor((x - rows.x) / (rows.w / 16)))) + 1;
      const row = ["pattern", "velocity", "length", "on"].find((r) => y >= rows[r][0] - 2 && y <= rows[r][0] + rows[r][1] + 2) || null;
      return { step, row, y };
    }
    function words(a) {
      if (!a || !a.row) return "";
      const id = ids(a.step);
      if (a.row === "velocity") return `Velocity, step ${a.step}  ${pct(value(id.velocity))} of the key's velocity \u00B7 drag`;
      if (a.row === "length") { const l = value(id.length), g = plainOf("arpGate"); return `Length, step ${a.step}  ${pct(l)} of Gate ${pct(g)} = ${pct(l * g)} \u00B7 drag`; }
      if (a.row === "on") return `Step ${a.step}: ${value(id.on) >= 0.5 ? "on \u00B7 click: off" : "off \u00B7 click: on"}`;
      const s = p && p.steps[a.step - 1];
      return s ? `Step ${a.step}: ${s.rest ? "rest" : s.range ? "random" : s.notes.map(noteName).join(" ")}` : "";
    }
    box.addEventListener("pointermove", (ev) => { if (!box._dragging) say(words(at(ev))); });
    box.addEventListener("pointerdown", (ev) => {
      const a = at(ev);
      if (!a || ev.button !== 0) return;
      const id = ids(a.step);
      if (a.row === "on") { Link.set(id.on, value(id.on) >= 0.5 ? 0 : 1); say(words(a)); return; }
      if (a.row !== "velocity" && a.row !== "length") return;
      // velocity: the bar's top where the pointer is; length: up and down from where it was, the band's height 4 times
      const target = id[a.row], [y0, h] = rows[a.row], from = value(target), start = a.y;
      const set = (e) => { const b = at(e) || a; const v = a.row === "velocity" ? 1 - (b.y - y0) / h : from + (start - b.y) / (h * 4); Link.set(target, Math.min(1, Math.max(0, v))); say(words(a)); };
      box._dragging = true; Link.begin(target); set(ev);
      if (box.setPointerCapture) box.setPointerCapture(ev.pointerId);
      const up = () => { box._dragging = false; Link.end(target); box.removeEventListener("pointermove", set); box.removeEventListener("pointerup", up); };
      box.addEventListener("pointermove", set); box.addEventListener("pointerup", up);
    });
    const stops = [Link.subscribe("arpPattern", (x) => { p = x; later(); })];
    for (let n = 1; n <= 16; n++) for (const id of Object.values(ids(n))) stops.push(Link.on(id, later));
    stops.push(Link.on("arpSteps", later), Link.on("arpGate", later));
    return { redraw: later, stop: () => stops.forEach((s) => s && s()) };
  }

  /* The pattern over the Euclid loops: the pattern as now in the upper part; under it the trigger loop and the note loop,
     a dot a slot, lit where it plays, the slot playing ringed; dim while Euclid is off. */
  function loopsWindow(box) {
    let p = null, loops = null, queued = false;
    const ROW = 13, LABEL = 40;
    function draw() {
      queued = false;
      if (!p) return;
      const { W, H } = sizeOf(box), svg = el("svg", { width: W, height: H, viewBox: `0 0 ${W} ${H}` });
      const foot = loops ? 2 * ROW + 6 : 0;
      notesIn(svg, p, { x: 4, y: 10, w: W - 8, h: H - 10 - foot - 4 });
      if (loops) {
        const g = el("g", { opacity: loops.on ? 1 : 0.35 }), pitch = (W - LABEL - 6) / 16;
        [["Trigger", loops.trigger], ["Note", loops.note]].forEach(([name, loop], r) => {
          const cy = H - foot + 3 + r * ROW + ROW / 2;
          g.append(el("text", { x: 4, y: cy + 3, style: DIM + ";font:var(--cs-weight-label) 9px var(--cs-font-label)" }, name));
          loop.hits.forEach((hit, i) => {
            const cx = LABEL + i * pitch + pitch / 2;
            g.append(el("circle", { cx, cy, r: hit ? 3.2 : 2, style: hit ? ARP : DIM + ";opacity:.5" }));
            if (loops.on && i === loop.now) g.append(el("circle", { cx, cy, r: 5, style: "fill:none;stroke:var(--cs-well-ink);stroke-width:1.2" }));
          });
        });
        svg.append(g);
      }
      box.replaceChildren(svg);
    }
    const later = () => { if (!queued) { queued = true; requestAnimationFrame(draw); } };
    box.addEventListener("pointermove", () => {
      if (!loops) return;
      const l = (x) => `${x.length} slots, ${x.hits.filter(Boolean).length} triggers`;
      say(loops.on ? `Euclid  Trigger loop: ${l(loops.trigger)} \u00B7 Note loop: ${l(loops.note)}` : "Euclid off: the loops do nothing \u00B7 turn on Euclid");
    });
    const stops = [Link.subscribe("arpPattern", (x) => { p = x; later(); }),
      Link.subscribe("arp", (a) => { const now = JSON.stringify(a && a.loops); if (now !== JSON.stringify(loops)) { loops = (a && a.loops) || null; later(); } })];
    return { redraw: later, stop: () => stops.forEach((s) => s && s()) };
  }

  SynthComponent.definePart("arpPattern", {
    width: least,
    make(box) {
      if (WINDOW !== "pattern" && box.hasAttribute("data-grow")) {
        const w = (WINDOW === "steps" ? stepsWindow : loopsWindow)(box);
        box.setAttribute("hint", WINDOW === "steps" ? "The steps: the notes, each step's velocity, length and on/off" : "The pattern over the Euclid loops");
        const ro = typeof ResizeObserver === "function" ? new ResizeObserver(w.redraw) : null;
        if (ro) ro.observe(box);
        return () => { if (ro) ro.disconnect(); w.stop(); };
      }
      box.setAttribute("hint", "The pattern: the notes the arp plays, a column a step, the step playing lit");
      let last = "", shown = null, size = "";
      // a part that grows draws again when its box changes size
      const ro = box.hasAttribute("data-grow") && typeof ResizeObserver === "function"
        ? new ResizeObserver(() => { const s = sizeOf(box); if (shown && s.W + "x" + s.H !== size) { size = s.W + "x" + s.H; draw(box, shown); } }) : null;
      if (ro) ro.observe(box);
      const stop = Link.subscribe("arpPattern", (p) => {
        const now = JSON.stringify(p);
        if (now === last) return;
        last = now; shown = p;
        draw(box, p);
      });
      return () => { if (ro) ro.disconnect(); stop(); };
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
