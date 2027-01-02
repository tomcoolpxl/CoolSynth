/* The rings on modulated knobs (docs/design/screen.md, "The Synth view page"), the panel's (src/ui/kit/Draw.cpp
   the rest dot and the spans, src/ui/controls/Knob.cpp restDot and spansShown): every knob of the page whose setting a
   route moves (the routes topic, its target's id), in every view, pinned ones too, wears a layer of the page's own over
   the kit's dial, drawn again after each of the kit's renders:
     the rest dot   in the gap under the ring at 6 o'clock, in its source's colour; several sources the ink
     the reach      the span on the track its routes swing the value over together, while the pointer is on the knob
                    or it has the focus (style.css), in its source's colour, several the ink; to the knob's ends at most.
                    A route's own reach (the topic's) is the share of the knob's travel an amount of 1 is: 1 but for a
                    pitch's, whose 48 st are more than Transpose's travel and many of Fine's
     the live dot   the value in use, moving with the modulation, from the topic live (below), on any knob it names
   The geometry is read from the kit's own drawn track, so the layer follows any knob size. */
(function () {
  "use strict";
  const SVG = "http://www.w3.org/2000/svg";
  // the rest dot's radius, a share of the ring's outer radius, and its least (Draw.cpp geo.dot: 4 across on the 38.72
  // ring); the span's width, the track's less 1 each side and at least its share (Draw.cpp spanWidth)
  const REST_DOT_SHARE = 0.1033, REST_DOT_LEAST = 1.25, SPAN_INSET = 2, SPAN_LEAST_SHARE = 0.4;
  const colourOf = (name) => "var(--cs-" + String(name || "ink").replace(/[A-Z]/g, (c) => "-" + c.toLowerCase()) + ")";
  const sv = (tag, attrs) => { const e = document.createElementNS(SVG, tag); for (const k in attrs) e.setAttribute(k, attrs[k]); return e; };
  const clamp = (x) => Math.min(1, Math.max(0, x));

  Link.ready.then(() => {
    let byTarget = new Map(); // setting id -> its active routes
    let stops = [];

    // the kit's dial: its size, its track's radius and width, its sweep (from the track's start point)
    function geometry(dial) {
      const size = parseFloat(dial.style.width), track = dial.querySelector("path");
      if (!(size > 0) || !track) return null;
      const m = /^M\s*([-\d.]+)\s+([-\d.]+)\s*A\s*([\d.]+)/.exec(track.getAttribute("d") || "");
      if (!m) return null;
      const c = size / 2, tr = Number(m[3]), width = (Number(track.getAttribute("stroke-width")) || 1) - 1;
      const sweep = -2 * Math.asin(Math.max(-1, Math.min(1, (Number(m[1]) - c) / tr))) * 180 / Math.PI;
      return { size, c, mid: tr + 0.5, width, outer: tr + 0.5 + width / 2, sweep };
    }
    const at = (g, r, f) => { const a = (-g.sweep / 2 + g.sweep * f) * Math.PI / 180; return [g.c + r * Math.sin(a), g.c - r * Math.cos(a)]; };
    function span(g, f0, f1) {
      const [x0, y0] = at(g, g.mid, f0), [x1, y1] = at(g, g.mid, f1);
      return `M${x0.toFixed(2)} ${y0.toFixed(2)} A${g.mid} ${g.mid} 0 ${(f1 - f0) * g.sweep > 180 ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`;
    }

    /* The layer made anew only where what it draws changed: the kit keeps its drawing across a new value (it moves the
       arc and the pointer in place), so a drag redraws a ring only when its reach moved. */
    function draw(knob) {
      const old = knob.querySelector(".mod-ring");
      const rows = byTarget.get(knob.getAttribute("setting")) || [];
      knob.toggleAttribute("data-modulated", rows.length > 0);
      if (!rows.length) { if (old) old.remove(); return; }
      const sources = new Set(rows.map((r) => r.source));
      const hue = sources.size > 1 ? colourOf("ink") : colourOf(rows[0].colour);
      const dial = knob.querySelector(".cs-dial");
      const g = dial && geometry(dial);
      let reach = null, dot = null;
      if (g) {
        // the reach of all its routes together: each one's swing below and above the value added up
        const v = Number(knob.norm) || 0;
        let below = 0, above = 0;
        for (const r of rows) {
          const e = r.amount ? Link.get(r.amount) : null, to = clamp(v + (e && Number.isFinite(e.norm) ? 2 * e.norm - 1 : 0) * (r.reach || 1));
          below += Math.max(0, v - Math.min(v, to)); above += Math.max(0, Math.max(v, to) - v);
        }
        const f0 = clamp(v - below), f1 = clamp(v + above);
        if (f1 - f0 > 1e-4) reach = { class: "reach", d: span(g, f0, f1), fill: "none", "stroke-width": Math.max(g.width * SPAN_LEAST_SHARE, g.width - SPAN_INSET), style: `stroke:${hue}` };
        dot = { class: sources.size > 1 ? "rest" : "rest rim", cx: g.c, cy: g.c + g.mid, r: Math.max(REST_DOT_LEAST, g.outer * REST_DOT_SHARE), style: `fill:${hue}` };
      }
      const key = JSON.stringify([g && g.size, reach, dot]);
      if (old && old._drawn === key && old.parentNode === (dial || knob)) return;
      // the same dial: the reach and the dot changed in place
      const set = (e, attrs) => { for (const k in attrs) if (e.getAttribute(k) !== String(attrs[k])) e.setAttribute(k, attrs[k]); };
      if (g && old && old.parentNode === dial && old.getAttribute("width") === String(g.size)) {
        old._drawn = key;
        const had = old.querySelector(".reach"), circle = old.querySelector("circle");
        if (reach && had) set(had, reach); else if (reach) old.insertBefore(sv("path", reach), circle); else if (had) had.remove();
        set(circle, dot);
        return;
      }
      if (old) old.remove();
      const ring = sv("svg", { class: "mod-ring", "aria-hidden": "true" });
      ring._drawn = key;
      (dial || knob).append(ring);
      if (!g) return; // no drawn dial (a stand-in run): the layer stands, empty
      for (const [k, v] of [["width", g.size], ["height", g.size], ["viewBox", `0 0 ${g.size} ${g.size}`]]) ring.setAttribute(k, v);
      if (reach) ring.append(sv("path", reach));
      ring.append(sv("circle", dot));
    }
    // a knob's ring drawn again after each of the kit's renders (a drawing the kit makes anew leaves it out)
    function ensure(knob) {
      if (!knob._ringed) {
        knob._ringed = true;
        const kitRender = knob.render;
        if (typeof kitRender === "function") knob.render = function () { kitRender.apply(this, arguments); draw(this); };
      }
      draw(knob);
    }
    // an element and the knobs in it (a NodeList is no array: concat would add it as one item, so it is spread)
    const knobs = (root) => (root.nodeType === 1 ? [...(root.matches("cs-knob[setting]") ? [root] : []), ...root.querySelectorAll("cs-knob[setting]")] : []);
    const all = () => knobs(document.body).forEach(ensure);

    Link.subscribe("routes", (d) => {
      byTarget = new Map();
      for (const r of (d && d.routes) || []) {
        if (r.fixed || r.bypassed || !r.targetId) continue;
        if (!byTarget.has(r.targetId)) byTarget.set(r.targetId, []);
        byTarget.get(r.targetId).push(r);
      }
      // a route's amount moved: its knob's reach again
      stops.forEach((f) => f());
      stops = [...byTarget].flatMap(([id, rows]) => rows.filter((r) => r.amount).map((r) => Link.on(r.amount, () => document.querySelectorAll(`cs-knob[setting="${id}"]`).forEach(ensure))));
      all();
      document.querySelectorAll("cs-card").forEach(driven);
    });
    /* A card any of whose settings a route moves (a modulator's or a macro's) wears the kit's hidden-mod: folded, the
       panel's driven dot in the middle of its lamp (Rack.cpp, 0.29.0); its settings its description's, shown or not. */
    function driven(card) {
      const ids = ((card._desc && card._desc.settings) || []).map((s) => s.id);
      const on = ids.some((id) => byTarget.has(id));
      if (card.hasAttribute("hidden-mod") === on) return;
      card.toggleAttribute("hidden-mod", on);
      if (card.getAttribute("size") === "folded" && card.render) card.render();
    }
    new MutationObserver((records) => {
      for (const rec of records) {
        if (rec.type === "attributes") { if (rec.target.localName === "cs-card" && rec.target.getAttribute("size") === "folded") driven(rec.target); continue; }
        for (const n of rec.addedNodes) if (n.nodeType === 1) (n.localName === "cs-card" ? [n] : [...n.querySelectorAll("cs-card")]).forEach(driven);
      }
    }).observe(document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ["size"] });
    // the knobs made later (a card made, a view filled), and a knob given another setting (the Layer lane's Split)
    new MutationObserver((records) => {
      for (const rec of records) {
        if (rec.type === "attributes") { if (rec.target.localName === "cs-knob") ensure(rec.target); continue; }
        for (const n of rec.addedNodes) knobs(n).forEach(ensure);
      }
    }).observe(document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ["setting"] });

    /* The live dot (Draw.cpp, the panel's knob): the value in use, moving with the modulation, on the ring's middle line,
       in a layer of its own over the kit's dial, any knob the topic live names (a route's target, a layer's Level and
       Pan, an LFO's Rate). The synth sends a knob's only while it differs from the value set and only when it moved, so
       in silence there are none; here a dot is drawn only more than a pixel of travel from the pointer, as the panel's. */
    const LIVE_DOT_SHARE = 0.1136, LIVE_DOT_LEAST = 1.5;
    let liveNow = {};
    function drawLive(knob) {
      const dial = knob.querySelector(".cs-dial");
      const g = dial && geometry(dial);
      const v = liveNow[knob.getAttribute("setting")];
      const travel = g ? g.mid * g.sweep * Math.PI / 180 : 0;
      let layer = dial && dial.querySelector(":scope > .live-ring");
      const shown = g && Number.isFinite(v) && Math.abs(v - (Number(knob.norm) || 0)) * travel > 1;
      knob.toggleAttribute("data-live", !!shown);
      if (!shown) { if (layer) layer.remove(); return; }
      if (!layer || layer.getAttribute("width") !== String(g.size)) {
        if (layer) layer.remove();
        layer = sv("svg", { class: "live-ring", "aria-hidden": "true", width: g.size, height: g.size, viewBox: `0 0 ${g.size} ${g.size}` });
        layer.append(sv("circle", { class: "live", r: Math.max(LIVE_DOT_LEAST, g.outer * LIVE_DOT_SHARE) }));
      }
      if (layer.parentNode !== dial || dial.lastElementChild !== layer) dial.append(layer); // over the rest dot and the kit's drawing
      const [x, y] = at(g, g.mid, clamp(v));
      const c = layer.firstElementChild;
      c.setAttribute("cx", x.toFixed(2));
      c.setAttribute("cy", y.toFixed(2));
      knob.csLive = v; // read_screen's "in use" (screen.js)
    }
    let liveShown = new Set();
    Link.subscribe("live", (d) => {
      liveNow = (d && d.dots) || {};
      const now = new Set(Object.keys(liveNow));
      for (const id of new Set([...now, ...liveShown]))
        document.querySelectorAll(`cs-knob[setting="${CSS.escape(id)}"]`).forEach(drawLive);
      liveShown = now;
    });
    // a knob's render draws its dial anew: the dot put back over it
    const liveRender = (knob) => {
      if (knob._liveRing) return;
      knob._liveRing = true;
      const kitRender = knob.render;
      if (typeof kitRender === "function") knob.render = function () { kitRender.apply(this, arguments); if (this.getAttribute("setting") in liveNow) drawLive(this); };
    };
    const liveAll = (root) => knobs(root).forEach((k) => { liveRender(k); if (k.getAttribute("setting") in liveNow) drawLive(k); });
    liveAll(document.body);
    new MutationObserver((records) => { for (const rec of records) for (const n of rec.addedNodes) liveAll(n); })
      .observe(document.body, { childList: true, subtree: true });
  });
})();
