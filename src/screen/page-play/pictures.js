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
    // its one path, set in place as the line changes
    let area = svg.firstElementChild;
    if (!area) {
      area = document.createElementNS(NS, "path");
      area.setAttribute("class", "pic-fill");
      svg.append(area);
    }
    area.setAttribute("d", areaOf(p.under || p.lines));
  }

  /* The mark of a picture that has a large view, at its top right (style.css .large-mark). The picture takes the click;
     one edited in place leaves it to the mark, which is then a part of its own, "<key>.open". */
  function openMark(card, box, key, opens, editable) {
    let mark = box.querySelector(":scope > .large-mark");
    if (!opens) { if (mark) mark.remove(); return; }
    if (!mark) {
      mark = document.createElement("span");
      mark.className = "large-mark";
      box.prepend(mark);
    }
    const name = card.getAttribute("name") || "";
    const words = { part: key + ".open", hint: name + " \u00B7 click: the large view", "aria-label": name + " large view", "aria-valuetext": "opens " + opens };
    for (const [k, v] of Object.entries(words)) if (!editable) mark.removeAttribute(k); else if (mark.getAttribute(k) !== v) mark.setAttribute(k, v);
  }

  /* A card's picture the player edits (grips.js, "Editable pictures"): where the synth serves handles, they are drawn
     over the kit's line in the picture's own size (the kit's line is the box stretched, so a point 0 to 1 of the box
     lies on it) and the picture is a data-editable well; where it serves opens, a click opens that large view
     (bigpicture.js) and its mark shows (openMark); any other picture does nothing on a click. The picture is a part for
     the MCP server by its key. */
  function editing(card, key, p) {
    const box = card._pic;
    if (!box || !box.querySelector) return;
    let handles = !!(p && Array.isArray(p.handles) && p.handles.length), opens = (p && p.opens) || "";
    // served with both and a gap (the EQ's card): edited in place while its handles lie `gap` px apart or more at the
    // size it is drawn (v0.35.1's editable()), its mark alone then opening the large view, else a click anywhere on it
    // does; a drag going on keeps its grips
    if (handles && opens && p.gap) {
      const w = Number(box.dataset.w) || box.clientWidth || W, h = Number(box.dataset.h) || box.clientHeight || H, hs = p.handles;
      const apart = hs.every((a, i) => hs.slice(i + 1).every((b) => Math.hypot((a.x - b.x) * w, (a.y - b.y) * h) >= p.gap));
      if (!apart && !(card._grips && card._grips.busy())) handles = false;
    }
    // each written only when it changed: the topic comes again with every move of a setting the picture shows
    const put = (k, v) => { if (box.getAttribute(k) !== v) box.setAttribute(k, v); };
    box.toggleAttribute("data-editable", handles);
    if (handles || opens) put("part", key); else box.removeAttribute("part");
    if (opens) put("data-opens", opens); else box.removeAttribute("data-opens");
    openMark(card, box, key, opens, handles);
    const whole = opens && !handles; // a click anywhere on it opens the large view
    if (whole) put("hint", (card.getAttribute("name") || "") + " \u00B7 click: the large view"); else box.removeAttribute("hint");
    // read_screen lists it as a picture that opens a large view, by the large view's key
    if (whole) { put("aria-label", (card.getAttribute("name") || "") + " picture"); put("aria-valuetext", "opens " + opens); }
    else { box.removeAttribute("aria-label"); box.removeAttribute("aria-valuetext"); }
    if (opens && !box._opens) {
      box._opens = true;
      // a toggle: open, or the same picture pressed again closes it (Box.toggle; a double-click leaves it open)
      box.addEventListener("click", (ev) => {
        const at = box.getAttribute("data-opens");
        if (box.hasAttribute("data-editable") && !(ev.target.closest && ev.target.closest(".large-mark"))) return; // edited in place: a drag ends in a click too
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

  /* A Layer lane card's picture (v0.35.1 Rack.cpp paintLayer, 0.34.0 D665), drawn here from the values the synth serves
     (`layer`: picture 0 Output, 1 Range, 3 Layers, Voices none; shows, the layer; values, each setting's place and units
     in pairs; Output's geometry, its places, its dot served as a handle): two colours, so no served line. Layer A's hue the look's --cs-arp (the drawing's blue), B's the
     sources' colour, the rest the screen's ink at the panel's shares (style.css .pic-layer). */
  const BLACK = [false, true, false, true, false, false, true, false, true, false, true, false];
  const whiteIndex = (note) => { let w = 0; for (let n = 0; n < Math.max(0, Math.min(128, note)); n++) if (!BLACK[n % 12]) w++; return w; };
  function layerPicture(card, l, key) {
    const box = card._pic;
    if (!box || !box.querySelector) return;
    let svg = box.querySelector(":scope > svg.pic-layer");
    if (!l) { if (svg) svg.remove(); return; }
    if (!svg) {
      svg = document.createElementNS(NS, "svg");
      for (const [k, v] of Object.entries({ class: "pic-layer", viewBox: `0 0 ${W} ${H}`, "aria-hidden": "true" })) svg.setAttribute(k, v);
    }
    // last in the box but for the handles (grips.js) over it, moved only when out of place: a move mid-drag would end it
    const grips = card._grips && card._grips.svg.parentNode === box ? card._grips.svg : null;
    if (svg.parentNode !== box || svg.nextElementSibling !== grips) box.insertBefore(svg, grips);
    const v = l.values || [], place = (i) => Number(v[2 * i]) || 0, note = (i) => Math.round(Number(v[2 * i + 1]) || 0);
    const hueOf = (layer) => (layer === 1 ? "var(--layer-b-hue)" : "var(--layer-a-hue)"), hue = hueOf(l.shows);
    const m = 5, w = W, h = H, out = [];
    const rect = (x, y, rw, rh, r, fill, cls) => out.push(`<rect x="${x.toFixed(2)}" y="${y.toFixed(2)}" width="${Math.max(0, rw).toFixed(2)}" height="${Math.max(0, rh).toFixed(2)}" rx="${r}" class="${cls || ""}" style="fill:${fill}"/>`);
    const line = (x0, y0, x1, y1, sw, cls) => out.push(`<line x1="${x0.toFixed(2)}" y1="${y0.toFixed(2)}" x2="${x1.toFixed(2)}" y2="${y1.toFixed(2)}" stroke-width="${sw}" class="${cls}"/>`);
    const keyboard = (x, y, kwAll, kh, lit) => {
      const kw = kwAll / 75, xOf = (n) => x + whiteIndex(n) * kw;
      rect(x, y, kwAll, kh, 1.5, "var(--layer-ink)", "ink-16");
      for (const [from, to, fill, op] of lit) {
        const x0 = xOf(Math.min(from, to)), x1 = xOf(Math.max(from, to)) + kw;
        out.push(`<rect x="${x0.toFixed(2)}" y="${y.toFixed(2)}" width="${Math.max(1, x1 - x0).toFixed(2)}" height="${kh.toFixed(2)}" rx="1.5" style="fill:${fill};opacity:${op}"/>`);
      }
      for (let o = 1; o <= 10; o++) line(xOf(o * 12), y + kh * 0.55, xOf(o * 12), y + kh, 0.8, "ink-50");
    };
    const velocity = (x0, y, bw, from, to, fill) => {
      rect(x0, y - 1.5, bw, 3, 1.5, "var(--layer-ink)", "ink-22");
      const lo = Math.max(1, Math.min(127, Math.min(from, to))), hi = Math.max(1, Math.min(127, Math.max(from, to)));
      const a = bw * (lo - 1) / 126, b = bw * (hi - 1) / 126;
      rect(x0 + a, y - 2, Math.max(2, b - a), 4, 2, fill);
    };
    switch (l.picture) {
      case 0: { // Output: the level on a bar at the left, the pan as a dot on a line with its centre tick, at the places
        // the synth serves (geometry, pictureEdit::outputPicture), where its dot is the handle grips.js drags
        const g = l.geometry || {}, level = Math.max(0, Math.min(1, place(0)));
        const barX = g.barX * w, barW = g.barW * w, barTop = g.barTop * h, barH = (g.barFoot - g.barTop) * h;
        rect(barX, barTop, barW, barH, 1.5, "var(--layer-ink)", "ink-20");
        rect(barX, barTop + barH * (1 - level), barW, barH * level, 1.5, hue);
        const x0 = g.panFrom * w, x1 = g.panTo * w, y = g.panY * h, mid = (x0 + x1) / 2;
        line(x0, y, x1, y, 1.5, "ink-40");
        line(mid, y - 6, mid, y + 6, 1, "ink-60");
        out.push(`<circle cx="${(x0 + (x1 - x0) * Math.max(0, Math.min(1, place(1)))).toFixed(2)}" cy="${y}" r="3.5" style="fill:${hue}"/>`);
        break;
      }
      case 1: // Range: the layer's keys lit, its velocities on the bar at the foot
        keyboard(m, m, w - 2 * m, h * 0.46, [[note(0), note(1), hue, 0.9]]);
        velocity(m, h - m - 6, w - 2 * m, note(2), note(3), hue);
        break;
      default: { // Layers: both layers' keys, A blue, B in the hue, the split line through; by velocity the bar split
        const mode = note(4), keysW = w - 2 * m, keysY = m + 4, keysH = h * 0.5;
        keyboard(m, keysY, keysW, keysH, [[note(0), note(1), hueOf(0), 0.75], [note(2), note(3), hueOf(1), 0.9]]);
        let splitX = -1;
        if (mode === 1) splitX = m + whiteIndex(Math.max(note(0), note(2))) * keysW / 75;
        else if (mode === 2) {
          const barY = keysY + keysH + 6, at = (note(5) - 1) / 126;
          velocity(m, barY, keysW, 1, note(5) - 1, hueOf(0));
          velocity(m + keysW * at, barY, keysW * (1 - at), 1, 127, hueOf(1));
          splitX = m + keysW * at;
        }
        if (splitX >= 0) line(splitX, 3, splitX, h - 3, 1.2, "ink-100");
        out.push(`<text x="${m + 2}" y="${h - 7}" class="letter">A</text>`, `<text x="${w - m - 2}" y="${h - 7}" class="letter" text-anchor="end">B</text>`);
        break;
      }
    }
    const text = out.join("");
    if (svg._drawn !== text) { svg._drawn = text; svg.innerHTML = text; }
    // read_screen: what it draws, the synth's words
    box.setAttribute("aria-label", (card.getAttribute("name") || "") + " picture");
    box.setAttribute("aria-valuetext", l.says || "");
    if (box.getAttribute("part") !== key) box.setAttribute("part", key); // read_screen's name, "pA.layer.output"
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
      layerPicture(card, p && p.layer, desc.picture); // after: its read_screen words and part over editing's
    });
    return () => {
      stop();
      if (repaint && card.repaint === repaint) card.repaint = kitRepaint;
      if (card._grips) { card._grips.stop(); card._grips.svg.remove(); card._grips = null; }
    };
  }

  window.SynthPictures = { has: (desc) => !!(desc && desc.picture), attach, pathOf, size: { w: W, h: H } };
})();
