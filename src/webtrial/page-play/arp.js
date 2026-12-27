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
    rank: 2, // above the Chord's keys: in a tight row the pattern stays longer (tight=pattern-stays, strip.js)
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
})();
