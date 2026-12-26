/* The cards' pictures (docs/design/web-ui-trial.md, "The Synth view page"): drawn from what the synth serves, never
   worked out here. A description with picture= (its key) gets the kit's path picture; the link's topic pictures gives
   each key its lines, worked out in C++ by the panel's own drawing (Rack.h cardScreen, Screens.h pictureOf, a
   modulator's Sources.h shapeOf) from the card's settings as they are now: each line a list of points x, y, 0 to 1
   across and down the picture's box. This file scales them into the kit's box and nothing more. */
(function () {
  "use strict";
  const W = 68, H = 70; // the kit's picture box (windowMeasure::screenWidth and screenHeight)

  /* A path= from served lines: each a run of points, 0 to 1, scaled into the box. */
  function pathOf(lines) {
    const out = [];
    for (const line of lines || []) {
      for (let i = 0; i + 1 < line.length; i += 2)
        out.push(`${i ? "L" : "M"}${(line[i] * W).toFixed(1)} ${(line[i + 1] * H).toFixed(1)}`);
    }
    return out.length ? out.join(" ") : "M0 0";
  }

  /* Draws the card's picture now and whenever its served lines change; returns a function that stops it. */
  function attach(card, desc) {
    if (!desc.picture) return () => {};
    let last;
    return Link.subscribe("pictures", (all) => {
      const p = all && all.cards && all.cards[desc.picture];
      const path = pathOf(p ? p.lines : []);
      if (path === last) return;
      last = path;
      card.setAttribute("path", path);
      if (card.repaint) card.repaint();
    });
  }

  window.SynthPictures = { has: (desc) => !!(desc && desc.picture), attach, pathOf, size: { w: W, h: H } };
})();
