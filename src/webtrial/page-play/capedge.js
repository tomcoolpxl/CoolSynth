/* The knob's rim where the cap meets the ring (the designer's report, 28 December: stair-steps on every knob in the
   app's web view). Measured headless (Edge, device scales 1 to 2, page zooms 0.74 to 1): the steps are the ring's
   mask in shared/designer.css, a radial-gradient whose two stops sit at the same place; a gradient's hard stop is
   drawn without anti-aliasing. The cap's own edge, its shadows, its gradient and its fractional place are smooth.

   An option (options.js) with four ways to give that edge a smooth one, each general: every knob size, the light and
   the dark cap. It changes each knob after the kit drew it (the kit's copies are not edited by hand: whichever is
   picked goes into the kit's source, docs/design/prototyping/kit/kit.js, Knob.render, and the mask's rule in
   designer.css). Nothing here runs on a timer; it runs when the kit draws a knob.
     vector   the cap drawn in the ring's own SVG over the ring: its face a gradient circle, its inner highlight and
              shade as radial gradients, its soft outer shadow as radial gradients under the ring; no HTML cap, no mask
     softrim  as now, the mask's edge a ramp one device pixel wide (the rim's last pixel faded)
     gradient the HTML cap over the ring, its two inner shadows folded into its background as gradients; its outer
              shadows on a plain circle under the ring, so the ring still lies over them; no mask
     under    the HTML cap over the ring (the ring's track runs under it) with its shadows as now, the outer ones
              under the ring as in gradient, and a thin ring of the cap's own colour round it; no mask */
(function () {
  "use strict";
  const mode = Options.declare("capedge", {
    about: "The knob's edge where the cap meets the ring (stair-steps as now)",
    values: { now: "As now", vector: "Cap drawn as a vector", softrim: "Soft rim", gradient: "Shadows as gradient", under: "Ring under the cap" },
    default: "now",
  });
  const NS = "http://www.w3.org/2000/svg";
  const sv = (tag, attrs) => { const e = document.createElementNS(NS, tag); for (const k in attrs) e.setAttribute(k, attrs[k]); return e; };

  // one device pixel in CSS px, for the soft rim's ramp; again when the window moves to a screen of another scale
  const dpx = () => {
    document.documentElement.style.setProperty("--capedge-dpx", (1 / (window.devicePixelRatio || 1)) + "px");
    matchMedia(`(resolution: ${window.devicePixelRatio}dppx)`).addEventListener("change", dpx, { once: true });
  };
  dpx();
  // a knob's way: the page's option, or the value of a part marked data-capedge round it (capedge.html's rows)
  const wayOf = (knob) => { const host = knob.closest("[data-capedge]"); return host ? host.getAttribute("data-capedge") : mode; };

  // a box-shadow list as its parts: inset or not, offsets, blur, spread (px; an em is the cap's radius, the kit's font-size), colour
  const split = (s) => s.split(/,(?![^(]*\))/).map((x) => x.trim()).filter(Boolean);
  function shadows(list, em) {
    return split(list || "").map((one) => {
      const colour = (one.match(/rgba?\([^)]*\)|hsla?\([^)]*\)|#[0-9a-f]{3,8}\b|\b[a-z]+\b(?<!inset)/i) || ["#000"])[0];
      const n = [...one.replace(colour, "").matchAll(/(-?[\d.]+)(px|em)?/g)].map((m) => parseFloat(m[1]) * (m[2] === "em" ? em : 1));
      return { inset: /\binset\b/.test(one), dx: n[0] || 0, dy: n[1] || 0, blur: n[2] || 0, spread: n[3] || 0, colour, text: one };
    });
  }
  // a linear-gradient(<deg>, colour pos, ...) as its angle and stops
  function linear(fill) {
    const m = /linear-gradient\(\s*([-\d.]+)deg\s*,(.*)\)\s*$/i.exec(fill || "");
    if (!m) return null;
    const stops = split(m[2]).map((s) => { const p = /\s([-\d.]+)%\s*$/.exec(s); return { colour: p ? s.slice(0, p.index).trim() : s, at: p ? parseFloat(p[1]) / 100 : null }; });
    stops.forEach((s, i) => { if (s.at === null) s.at = stops.length > 1 ? i / (stops.length - 1) : 0; });
    return { angle: parseFloat(m[1]), stops };
  }
  // an inner shadow of a circle (radius r, centre cx, cy) as a radial gradient: clear inside the circle moved by the
  // offset, its colour outside it, the blur a ramp of twice the blur radius (CSS: a Gaussian of half the blur radius)
  const innerCss = (s, r) => {
    const a = Math.max(0, r - s.spread - s.blur), b = Math.max(a + 0.01, r - s.spread + s.blur);
    return `radial-gradient(circle at calc(50% + ${s.dx}px) calc(50% + ${s.dy}px), transparent ${a}px, ${s.colour} ${b}px)`;
  };

  // the ways that change the knob's parts (softrim is a rule in capedge.css alone)
  const CHANGED = new Set(["vector", "gradient", "under"]);
  let uid = 0;
  // the kit's knob drawing wrapped once it is defined, and the knobs it drew before that drawn again
  const K = customElements.get("cs-knob") ? Promise.resolve() : customElements.whenDefined("cs-knob");
  K.then(() => {
    const proto = customElements.get("cs-knob").prototype, render = proto.render;
    proto.render = function () {
      render.apply(this, arguments);
      try { edge(this); } catch (e) { console.warn("capedge: " + e.message); }
    };
    for (const k of document.querySelectorAll("cs-knob")) if (k.querySelector(".cs-dial") && CHANGED.has(wayOf(k))) k.render();
  });

  function edge(knob) {
    const way = wayOf(knob);
    if (!CHANGED.has(way)) return;
    const dial = knob.querySelector(":scope > .cs-dial"), cap = dial && dial.querySelector(":scope > .cs-cap");
    const ring = dial && dial.querySelector(":scope > svg:not(.cs-pointer)");
    if (!cap || !ring || cap.classList.contains("cs-image")) return;
    // the kit's own measures (kit.js, Knob.render): its look's knob style, the variant's over it
    const panel = knob.closest("cs-panel"), base = (panel && panel._knobStyle) || {};
    const variants = (panel && panel._look && panel._look.knobVariants) || {}, v = knob.getAttribute("variant");
    const ks = v && variants[v] ? Object.assign({}, base, variants[v]) : base;
    const size = parseFloat(ring.getAttribute("width")), c = size / 2;
    const r = parseFloat(cap.style.width) / 2;
    const all = shadows(ks.capShadow, r), outer = all.filter((s) => !s.inset), inner = all.filter((s) => s.inset);

    if (way === "vector") {
      const id = "ce" + (++uid), defs = sv("defs", {});
      const grad = (s, i, clearInside) => {
        // centre moved by the offset; clear to the colour (inner shadow) or the colour to clear (outer)
        const a = Math.max(0, r + (clearInside ? -s.spread : s.spread) - s.blur), b = r + (clearInside ? -s.spread : s.spread) + s.blur;
        const g = sv("radialGradient", { id: `${id}s${i}`, gradientUnits: "userSpaceOnUse", cx: c + s.dx, cy: c + s.dy, r: b, fx: c + s.dx, fy: c + s.dy });
        const at = b > 0 ? a / b : 0;
        // the clear end in the shadow's own colour at no opacity (SVG blends stops unpremultiplied: "transparent" is a
        // clear black and would darken the ramp)
        g.append(sv("stop", { offset: at, "stop-color": s.colour, "stop-opacity": clearInside ? 0 : 1 }),
                 sv("stop", { offset: 1, "stop-color": s.colour, "stop-opacity": clearInside ? 1 : 0 }));
        defs.append(g);
        return { url: `url(#${id}s${i})`, r: clearInside ? r : b, cx: clearInside ? c : c + s.dx, cy: clearInside ? c : c + s.dy };
      };
      // the outer shadows under the ring
      const under = sv("g", { class: "capedge-shadow" });
      outer.forEach((s, i) => { const g = grad(s, i, false); under.append(sv("circle", { cx: g.cx, cy: g.cy, r: g.r, fill: g.url })); });
      // the face: the look's linear gradient, along the CSS angle (0 up, clockwise; the line long enough for the corners)
      const lin = linear(ks.capFill), face = sv("g", { class: "capedge-face" });
      if (lin) {
        const t = lin.angle * Math.PI / 180, sx = Math.sin(t), sy = -Math.cos(t), half = (Math.abs(sx) + Math.abs(sy)) * r;
        const g = sv("linearGradient", { id: id + "f", gradientUnits: "userSpaceOnUse", x1: c - sx * half, y1: c - sy * half, x2: c + sx * half, y2: c + sy * half });
        for (const s of lin.stops) g.append(sv("stop", { offset: s.at, "stop-color": s.colour }));
        defs.append(g);
        face.append(sv("circle", { cx: c, cy: c, r, fill: `url(#${id}f)` }));
      } else face.append(sv("circle", { cx: c, cy: c, r, fill: ks.capFill || "#eee" }));
      inner.forEach((s, i) => { const g = grad(s, outer.length + i, true); face.append(sv("circle", { cx: c, cy: c, r, fill: g.url })); });
      ring.prepend(defs, under);
      ring.append(face);
      cap.remove();
      return;
    }

    // gradient and under: the outer shadows on a plain circle under the ring, the cap over it
    const shade = document.createElement("span");
    shade.className = "capedge-shade";
    shade.style.cssText = `left:${cap.style.left};top:${cap.style.top};width:${cap.style.width};height:${cap.style.height};box-shadow:${outer.map((s) => s.text.replace(/(-?[\d.]+)em/g, (m, x) => parseFloat(x) * r + "px")).join(",") || "none"}`;
    dial.insertBefore(shade, ring);
    if (way === "gradient") {
      cap.style.background = [...inner.map((s) => innerCss(s, r)), ks.capFill].filter(Boolean).join(",");
      cap.style.boxShadow = "none";
    } else {
      // under: the cap's inner shadows as they are, and a thin ring of its own colour (its gradient's middle)
      const lin = linear(ks.capFill), mid = lin ? lin.stops[Math.floor(lin.stops.length / 2)].colour : ks.capFill;
      cap.style.boxShadow = [...inner.map((s) => s.text), `0 0 0 var(--capedge-dpx, .5px) ${mid}`].join(",");
    }
  }
})();
