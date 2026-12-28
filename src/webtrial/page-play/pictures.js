/* The cards' pictures (docs/design/web-ui-trial.md, "The Synth view page"): drawn from what the synth serves, never
   worked out here. A description with picture= (its key) gets the kit's path picture; the link's topic pictures gives
   each key its lines, worked out in C++ by the panel's own drawing (Rack.h cardScreen, Screens.h pictureOf, a
   modulator's Sources.h shapeOf) from the card's settings as they are now: each line a list of points x, y, 0 to 1
   across and down the picture's box. This file scales them into the kit's box and nothing more.
   Under the kit's line, in a layer of its own in the picture's box (the kit's repaint leaves it): the served marks
   (rects, dots, strokes: the Layer lane's pictures, the layerpictures option) and, with the picturefill option's panel
   value, the fill under a line the synth serves with fill: true. */
(function () {
  "use strict";
  const W = 68, H = 70; // the kit's picture box (windowMeasure::screenWidth and screenHeight)
  const NS = "http://www.w3.org/2000/svg";
  // the panel filled a filter's, an envelope's and a few effects' pictures under the line in the line's colour (Rack.cpp
  // screens::filled, 18 %); the page draws the line alone
  const fill = Options.declare("picturefill", {
    about: "The fill under a card picture's line: the page's line alone, or the old panel's fill under it",
    values: { none: "Line only (the page)", panel: "Filled under the line (the old panel)" },
    default: "none",
    see: { view: "synth" },
  });

  /* A path= from served lines: each a run of points, 0 to 1, scaled into the box. */
  function pathOf(lines) {
    const out = [];
    for (const line of lines || []) {
      for (let i = 0; i + 1 < line.length; i += 2)
        out.push(`${i ? "L" : "M"}${(line[i] * W).toFixed(1)} ${(line[i + 1] * H).toFixed(1)}`);
    }
    return out.length ? out.join(" ") : "M0 0";
  }
  // each line closed straight down to the box's foot and back (the panel's screens::filled)
  const areaOf = (lines) => (lines || []).filter((l) => l.length >= 4)
    .map((l) => `${pathOf([l])} L${(l[l.length - 2] * W).toFixed(1)} ${H} L${(l[0] * W).toFixed(1)} ${H} Z`).join(" ");

  /* The layer under the kit's line: the fill and the marks, in the line's colour; none when there is nothing to draw. */
  function under(card, p) {
    const box = card._pic;
    if (!box || !box.querySelector) return;
    let svg = box.querySelector(":scope > svg.pic-under");
    const marks = (p && p.marks) || {}, filled = fill === "panel" && p && p.fill;
    if (!filled && !marks.rects && !marks.dots && !marks.strokes) { if (svg) svg.remove(); return; }
    if (!svg) {
      svg = document.createElementNS(NS, "svg");
      for (const [k, v] of Object.entries({ class: "pic-under", viewBox: `0 0 ${W} ${H}`, preserveAspectRatio: "none" })) svg.setAttribute(k, v);
      box.prepend(svg);
    }
    const el = (tag, attrs) => { const e = document.createElementNS(NS, tag); for (const k in attrs) e.setAttribute(k, attrs[k]); return e; };
    const kids = [];
    if (filled) kids.push(el("path", { class: "pic-fill", d: areaOf(p.lines) }));
    for (const [x, y, w, h, op] of marks.rects || []) kids.push(el("rect", { x: x * W, y: y * H, width: w * W, height: h * H, rx: 1.5, opacity: op }));
    for (const [x, y, r, op] of marks.dots || []) kids.push(el("ellipse", { cx: x * W, cy: y * H, rx: r * W, ry: r * W, opacity: op }));
    for (const [x1, y1, x2, y2, w, op] of marks.strokes || [])
      kids.push(el("line", { class: "pic-stroke", x1: x1 * W, y1: y1 * H, x2: x2 * W, y2: y2 * H, "stroke-width": w, opacity: op }));
    svg.replaceChildren(...kids);
  }

  /* Draws the card's picture now and whenever its served lines change; returns a function that stops it. */
  function attach(card, desc) {
    if (!desc.picture) return () => {};
    let last;
    return Link.subscribe("pictures", (all) => {
      const p = all && all.cards && all.cards[desc.picture];
      const path = pathOf(p ? p.lines : []), key = path + JSON.stringify(p ? [p.fill, p.marks] : null);
      if (key === last) return;
      last = key;
      card.setAttribute("path", path);
      if (card.repaint) card.repaint();
      under(card, p);
    });
  }

  window.SynthPictures = { has: (desc) => !!(desc && desc.picture), attach, pathOf, size: { w: W, h: H } };
})();
