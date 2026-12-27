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

  SynthComponent.definePart("arpPattern", {
    width: least,
    make(box) {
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
