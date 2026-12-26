/* The Arp lane's part that is no setting (docs/design/web-ui-trial.md, "The Play view page"), at the lane's end
   (lanes.js): the pattern's picture from the topic arpPattern, a column a step of the page of 16 the step playing is
   on, each note a block at its pitch between the lowest and the highest, a rest a dot, a random step its span, the step
   playing lit; the order's name under it, with "on C E G" while no notes are held (the full view's pattern screen's
   example). The captions and the hair lines are the card's own (component.js, the groups the synth gives). */
(function () {
  "use strict";
  const NS = "http://www.w3.org/2000/svg";
  const W = 244, H = 69, X0 = 6, TOP = 6, FOOT = 50; // the app's pattern screen in the lane, 244 by 69
  const el = (tag, attrs, text) => {
    const e = document.createElementNS(NS, tag);
    for (const k in attrs) e.setAttribute(k, attrs[k]);
    if (text !== undefined) e.textContent = text;
    return e;
  };

  function draw(box, p) {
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
    svg.append(el("text", { x: X0, y: H - 6, style: "fill:var(--cs-well-dim);font:var(--cs-weight-label) 10px var(--cs-font-label)" }, words));
    box.replaceChildren(svg);
  }

  SynthComponent.definePart("arpPattern", {
    make(box) {
      box.setAttribute("hint", "The pattern: the notes the arp plays, a column a step, the step playing lit");
      let last = "";
      return Link.subscribe("arpPattern", (p) => {
        const now = JSON.stringify(p);
        if (now === last) return;
        last = now;
        draw(box, p);
      });
    },
  });
})();
