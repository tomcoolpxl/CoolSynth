/* The cards' pictures (docs/design/screen.md, "The Synth view page"): drawn from what the synth serves, never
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

  /* A card's picture the player edits (grips.js, "Editable pictures"): where the synth serves handles, they are drawn
     over the kit's line in the picture's own size (the kit's line is the box stretched, so a point 0 to 1 of the box
     lies on it) and the picture is a data-editable well; where it serves opens, a click opens that large view
     (bigpicture.js); any other picture does nothing on a click. The picture is a part for the MCP server by its key. */
  function editing(card, key, p) {
    const box = card._pic;
    if (!box || !box.querySelector) return;
    const handles = !!(p && Array.isArray(p.handles) && p.handles.length), opens = (p && p.opens) || "";
    // each written only when it changed: the topic comes again with every move of a setting the picture shows
    const put = (k, v) => { if (box.getAttribute(k) !== v) box.setAttribute(k, v); };
    box.toggleAttribute("data-editable", handles);
    if (handles || opens) put("part", key); else box.removeAttribute("part");
    if (opens) put("data-opens", opens); else box.removeAttribute("data-opens");
    if (opens) put("hint", (card.getAttribute("name") || "") + " \u00B7 click: the large view"); else box.removeAttribute("hint");
    // read_screen lists it as a picture that opens a large view, by the large view's key
    if (opens) { put("aria-label", (card.getAttribute("name") || "") + " picture"); put("aria-valuetext", "opens " + opens); }
    else { box.removeAttribute("aria-label"); box.removeAttribute("aria-valuetext"); }
    if (opens && !box._opens) {
      box._opens = true;
      // a toggle: open, or the same picture pressed again closes it (Box.toggle; a double-click leaves it open)
      box.addEventListener("click", (ev) => {
        const at = box.getAttribute("data-opens");
        if (at && window.BigPicture) Box.toggle(ev, BigPicture.shown() === at, () => BigPicture.open(at, box), BigPicture.close);
      });
    }
    if (!handles) {
      if (card._grips) { card._grips.stop(); card._grips.svg.remove(); card._grips = null; }
      return;
    }
    if (!card._grips) {
      const svg = document.createElementNS(NS, "svg");
      svg.setAttribute("class", "pic-grips");
      box.append(svg);
      const size = () => ({ w: Number(box.dataset.w) || W, h: Number(box.dataset.h) || H });
      card._grips = Object.assign(window.PictureGrips.attach(box, key, { svg, plot: () => svg, size }), { svg });
    }
    if (box.lastElementChild !== card._grips.svg) box.append(card._grips.svg); // over the kit's line, drawn again
    const { w, h } = { w: Number(box.dataset.w) || W, h: Number(box.dataset.h) || H };
    for (const [k, v] of Object.entries({ width: w, height: h, viewBox: `0 0 ${w} ${h}` })) if (card._grips.svg.getAttribute(k) !== String(v)) card._grips.svg.setAttribute(k, v);
    card._grips.show(p);
  }

  /* One subscriber for the topic: it comes as a patch whose unchanged entries keep their objects (link.js patched),
     so only a card whose entry is a new object is told; the others do nothing. */
  const told = new Map(); // a picture's key: the cards that show it
  let cards = {}, stopTopic = null;
  function tell(all) {
    const now = (all && all.cards) || {}, was = cards;
    cards = now;
    for (const [key, fns] of told) if (now[key] !== was[key]) for (const fn of [...fns]) fn(now[key]);
  }
  function listen(key, fn) {
    if (!told.has(key)) told.set(key, new Set());
    told.get(key).add(fn);
    if (!stopTopic) stopTopic = Link.subscribe("pictures", tell); // its data now where the link holds it
    else if (key in cards) fn(cards[key]);
    return () => {
      const fns = told.get(key);
      fns.delete(fn);
      if (!fns.size) told.delete(key);
      if (!told.size && stopTopic) { const stop = stopTopic; stopTopic = null; cards = {}; stop(); }
    };
  }

  /* Draws the card's picture now and whenever its served lines change; returns a function that stops it. Every
     repaint of the card by the kit (a control's move, its render) puts the kit's line last in the box: the card's
     handles are put back over it there, so they sit over its line whatever drew it. */
  function attach(card, desc) {
    if (!desc.picture) return () => {};
    card.setAttribute("data-picture", desc.picture); // the card a large view belongs to (bigpicture.js)
    let last;
    const kitRepaint = card.repaint;
    const repaint = kitRepaint && function () {
      kitRepaint.apply(this, arguments);
      const box = card._pic;
      if (card._grips && box && box.lastElementChild !== card._grips.svg) box.append(card._grips.svg);
    };
    if (repaint) card.repaint = repaint;
    const stop = listen(desc.picture, (p) => {
      const path = pathOf(p ? p.lines : []), key = path + JSON.stringify(p ? [p.fill, p.under] : null);
      if (key !== last) {
        last = key;
        card.setAttribute("path", path);
        if (card.repaint) card.repaint();
        under(card, p);
      }
      editing(card, desc.picture, p);
    });
    return () => {
      stop();
      if (repaint && card.repaint === repaint) card.repaint = kitRepaint;
      if (card._grips) { card._grips.stop(); card._grips.svg.remove(); card._grips = null; }
    };
  }

  window.SynthPictures = { has: (desc) => !!(desc && desc.picture), attach, pathOf, size: { w: W, h: H } };
})();
