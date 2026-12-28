/* The cards' pictures (docs/design/web-ui-trial.md, "The Synth view page"): drawn from what the synth serves, never
   worked out here. A description with picture= (its key) gets the kit's path picture; the link's topic pictures gives
   each key its lines, worked out in C++ by the panel's own drawing (Rack.h cardScreen, Screens.h pictureOf, a
   modulator's Sources.h shapeOf) from the card's settings as they are now: each line a list of points x, y, 0 to 1
   across and down the picture's box. This file scales them into the kit's box and nothing more.
   Where the synth serves fill: true, the light fill under the line, as the old panel filled a filter's, an envelope's
   and a few effects' pictures (Rack.cpp screens::filled): in a layer of its own under the kit's line in the picture's
   box (the kit's repaint leaves it), under the served `under` outline where there is one (an envelope modulator whose
   Loop or One Shot leaves the sustain out of its line). */
(function () {
  "use strict";
  const W = 68, H = 70; // the kit's picture box (windowMeasure::screenWidth and screenHeight)
  const NS = "http://www.w3.org/2000/svg";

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

  /* The fill under the kit's line, in the line's colour (style.css); none where the synth serves none. */
  function under(card, p) {
    const box = card._pic;
    if (!box || !box.querySelector) return;
    let svg = box.querySelector(":scope > svg.pic-under");
    if (!(p && p.fill)) { if (svg) svg.remove(); return; }
    if (!svg) {
      svg = document.createElementNS(NS, "svg");
      for (const [k, v] of Object.entries({ class: "pic-under", viewBox: `0 0 ${W} ${H}`, preserveAspectRatio: "none" })) svg.setAttribute(k, v);
      box.prepend(svg);
    }
    const area = document.createElementNS(NS, "path");
    area.setAttribute("class", "pic-fill");
    area.setAttribute("d", areaOf(p.under || p.lines));
    svg.replaceChildren(area);
  }

  /* Draws the card's picture now and whenever its served lines change; returns a function that stops it. */
  function attach(card, desc) {
    if (!desc.picture) return () => {};
    let last;
    return Link.subscribe("pictures", (all) => {
      const p = all && all.cards && all.cards[desc.picture];
      const path = pathOf(p ? p.lines : []), key = path + JSON.stringify(p ? [p.fill, p.under] : null);
      if (key === last) return;
      last = key;
      card.setAttribute("path", path);
      if (card.repaint) card.repaint();
      under(card, p);
    });
  }

  window.SynthPictures = { has: (desc) => !!(desc && desc.picture), attach, pathOf, size: { w: W, h: H } };
})();
