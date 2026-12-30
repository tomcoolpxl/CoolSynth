/* A card picture's large view (docs/design/screen.md, "Editable pictures" and "Large views"): an envelope's,
   the EQ's, a drawn LFO's or a Sample's, opened by a click on the card's small picture (pictures.js, where the synth
   serves the small picture's opens= key) or on what else names it (the stage lens's envelope, lens.js). A plate with
   the card's name in its colour, its buttons and ×, under it a well holding the picture at its size: the time or
   frequency ruler under it, the level or gain lines beside, the synth's line and fill, and its handles (grips.js),
   worked as on a card.
   The picture is the synth's, served in the topic pictures by its key like a card's ({ name, card, lines, fill,
   handles, rulers: { x: [{ at, words, main }], y: [...] } }, each at 0 to 1 of the plot), with where it has them:
     buttons  its head's: { name, words, kind: press, toggle (on) or count (value, low, high), says }; a press is
              picture.press { key, button }, a count's − and + and a number typed picture.press { key, button, value }
     words    what it says while it has nothing to edit, in the well's middle
     adds     a double-click off the handles adds a point there (grips.js)
     spans    stretches across it tinted, [from, to] (a loop)
     zoom     it shows a span of a recording: { least, notch, scroll, seconds }. The span is this page's (the wheel zooms
              round the pointer, Shift-wheel scrolls, the overview strip under the well drags it, a double-click there
              shows the whole); it is told as picture.view { key, from, to, columns } and the synth serves the rest for
              it: the handles, the rulers and the spans over the span shown, the topic's waves[key] (its peaks in the
              columns, { from, to, low, high }, -1 to 1) and overviews[key] (the whole's); zoom.ask [from, to, n] a span
              the synth asks to be shown (Zoom to selection), taken once for each n
     selects  a drag off the handles selects (grips.js, picture.select); the plot is the part <key>.select, a choice
              "x0 x1" one drag across it
     selection  { from, to, words }: shaded over the wave in the part's colour with its edges, its words on the readout
              line while no handle's are; a press on the overview lets it go (picture.select clear)
     a button's dim: drawn dim, its click does nothing
   This file draws it. It opens in a large view's box over the dimmed views (box.js's anchor "over", the owner's pick
   of 28 December), sized by its content with the card's controls under the picture (the owner's pick of 29 December,
   layOut below); it closes as every large view does (box.js: ×, Escape,
   its opener again, a view switch, another large view opened; a zooming one tells picture.view with no columns).
   While it says it has nothing to edit (words), the card's own small picture is drawn faint behind the words, so the
   shape it plays shows. Open, it follows the topic pictures only; closed, nothing (D687). picture=<key> in the address
   (pA.amp.large) opens that picture at start. */
(function () {
  "use strict";
  const NS = "http://www.w3.org/2000/svg";
  const make = (tag, cls) => { const e = document.createElement(tag); if (cls) e.className = cls; return e; };
  const sv = (tag, attrs) => { const e = document.createElementNS(NS, tag); for (const k in attrs || {}) e.setAttribute(k, attrs[k]); return e; };
  const token = (at, name) => parseFloat(getComputedStyle(at).getPropertyValue(name)) || 0;
  const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));

  let now = null; // the picture open: { key, card, box, dim, well, svg, grips, stops, ro, view, ... }

  /* The box's layout (docs/design/screen.md, "Large views"; the owner's pick of 29 December, "under"), one rule for
     every card from a description of it: its picture (a recording, which zooms, is a wave; any other a curve), its
     switches and choices and its knobs (the card's settings, main and rest, in its order: the card's own description,
     component.js), its tools (the picture's buttons, in the head). The picture at a working size per kind (style.css
     --large-plot-h, --large-aspect-wave and -curve), never stretched to the room; the controls in rows under it as wide
     as it; the box as large as that, centred over the dim (box.js's dim); smaller only where the room is.
     The controls are the card's own kind of control bound to the same settings (component.js control), so a knob moves
     its handle and a handle its knob, one undo step each; under the picture a readout line says the handle held or
     under the pointer, the hint line's words for it. */
  // passes of the fit to the room: each measures the box laid out and shrinks the picture by what is over
  const FIT_PASSES = 3;

  // peaks { low, high } as a band across a box: the highs left to right, the lows back
  function bandOf(p, X, Y) {
    const n = (p && p.low && p.low.length) || 0;
    if (!n) return "";
    const at = (i) => X((i + 0.5) / n);
    let d = "";
    for (let i = 0; i < n; i++) d += (i ? " L" : "M") + at(i) + " " + Y(p.high[i]);
    for (let i = n - 1; i >= 0; i--) d += " L" + at(i) + " " + Y(p.low[i]);
    return d + " Z";
  }

  // ---- the picture drawn at the well's size --------------------------------------------------------------------------
  function draw(v) {
    const e = v.entry;
    if (!e) return;
    const W = v.well.clientWidth, H = v.well.clientHeight;
    if (!(W > 0 && H > 0)) return;
    const scale = token(v.well, "--big-picture-scale"), foot = token(v.well, "--big-picture-foot"), pad = token(v.well, "--big-picture-pad");
    const plot = { x: scale, y: pad, w: Math.max(1, W - scale - pad), h: Math.max(1, H - pad - foot) };
    v.plotBox = plot;
    for (const [k, val] of Object.entries({ width: W, height: H, viewBox: `0 0 ${W} ${H}` })) v.svg.setAttribute(k, val);
    const X = (f) => (plot.x + f * plot.w).toFixed(1), Y = (f) => (plot.y + f * plot.h).toFixed(1);
    const rulers = sv("g", { class: "big-picture-rulers" });
    const r = e.rulers || {};
    for (const m of r.x || []) {
      rulers.append(sv("line", { x1: X(m.at), x2: X(m.at), y1: Y(0), y2: Y(1), class: m.main ? "main" : "" }));
      // its words in the middle of the foot under the plot, clear of the flags' tags at the plot's foot (grips.js)
      if (m.words) { const t = sv("text", { x: X(m.at), y: plot.y + plot.h + foot / 2, "text-anchor": "middle", "dominant-baseline": "central" }); t.textContent = m.words; rulers.append(t); }
    }
    for (const m of r.y || []) {
      rulers.append(sv("line", { x1: X(0), x2: X(1), y1: Y(m.at), y2: Y(m.at), class: m.main ? "main" : "" }));
      if (m.words) { const t = sv("text", { x: plot.x - pad, y: Y(m.at), "text-anchor": "end", "dominant-baseline": "middle" }); t.textContent = m.words; rulers.append(t); }
    }
    // the stretches tinted (a loop) under the rest
    const spans = sv("g", { class: "big-picture-spans" });
    for (const [a, b] of e.spans || []) spans.append(sv("rect", { x: X(a), y: Y(0), width: Math.max(0, (b - a) * plot.w).toFixed(1), height: plot.h }));
    // a recording's peaks over the span shown: -1 at the foot, 1 at the top
    const wave = sv("g", { class: "big-picture-wave" });
    if (v.wave) wave.append(sv("path", { d: bandOf(v.wave, X, (s) => Y(0.5 - s / 2)) }));
    // a selection (a Sample's) over the wave: shaded in the part's colour, its two edges, kept inside the plot
    const sel = sv("g", { class: "big-picture-selection" });
    if (e.selection) {
      const a = clamp(e.selection.from, 0, 1), b = clamp(e.selection.to, 0, 1);
      sel.append(sv("rect", { x: X(a), y: Y(0), width: Math.max(0, (b - a) * plot.w).toFixed(1), height: plot.h }));
      for (const [edge, at] of [[e.selection.from, a], [e.selection.to, b]])
        if (edge >= 0 && edge <= 1) sel.append(sv("line", { x1: X(at), x2: X(at), y1: Y(0), y2: Y(1) }));
    }
    // the plot is the selection's part for the MCP where the picture selects: its value the selection's words
    if (e.selects) {
      for (const [k, val] of Object.entries({ part: v.key + ".select", "data-choose": "", "aria-label": "Selection",
                                             "aria-valuetext": e.selection ? e.selection.words : "no selection" })) v.plotRect.setAttribute(k, val);
    } else for (const k of ["part", "data-choose", "aria-label", "aria-valuetext"]) v.plotRect.removeAttribute(k);
    const lines = (e.lines || []).filter((l) => l.length >= 4);
    const pathOf = (l) => l.reduce((s, c, i) => (i % 2 ? s + Y(c) : s + (i ? " L" : "M") + X(c) + " "), "");
    const drawn = sv("g", { class: "big-picture-line" });
    if (e.fill) for (const l of lines) drawn.append(sv("path", { class: "fill", d: `${pathOf(l)} L${X(l[l.length - 2])} ${Y(1)} L${X(l[0])} ${Y(1)} Z` }));
    for (const l of lines) drawn.append(sv("path", { class: "stroke", d: pathOf(l) }));
    // nothing to edit yet: the shape it plays (the card's small picture) faint behind the words
    if (e.words && !lines.length) for (const l of (v.ghost || []).filter((g) => g.length >= 4)) drawn.append(sv("path", { class: "ghost", d: pathOf(l) }));
    v.plotRect.setAttribute("x", plot.x); v.plotRect.setAttribute("y", plot.y);
    v.plotRect.setAttribute("width", plot.w); v.plotRect.setAttribute("height", plot.h);
    v.drawing.replaceChildren(spans, rulers, wave, sel, drawn);
    roomForWords(rulers, W, H, pad);
    v.words.textContent = e.words || "";
    v.words.hidden = !e.words;
    v.grips.redraw();
    if (e.zoom) { tellView(v); drawOverview(v); }
  }
  // a ruler's words where they fit: moved in to keep the well's inset (gap) from its edges, none over another (the main
  // line's first, then in order); one too large for the well left out
  function roomForWords(rulers, W, H, gap) {
    const kept = [];
    const texts = [...rulers.querySelectorAll("text")];
    const main = new Set(texts.filter((t) => t.previousElementSibling && t.previousElementSibling.classList.contains("main")));
    const into = (at, size, room) => (at < gap ? gap - at : at + size > room - gap ? room - gap - (at + size) : 0);
    for (const t of [...main, ...texts.filter((x) => !main.has(x))]) {
      let b = t.getBBox();
      const dx = into(b.x, b.width, W), dy = into(b.y, b.height, H);
      if (dx || dy) {
        t.setAttribute("x", Number(t.getAttribute("x")) + dx);
        t.setAttribute("y", Number(t.getAttribute("y")) + dy);
        b = { x: b.x + dx, y: b.y + dy, width: b.width, height: b.height };
      }
      const box = { l: b.x - gap / 2, r: b.x + b.width + gap / 2, t: b.y, b: b.y + b.height };
      const inside = b.x >= 0 && b.x + b.width <= W && b.y >= 0 && b.y + b.height <= H;
      if (!inside || kept.some((k) => box.l < k.r && box.r > k.l && box.t < k.b && box.b > k.t)) t.remove();
      else kept.push(box);
    }
  }

  // ---- the head's buttons ---------------------------------------------------------------------------------------------
  function buttons(v) {
    const e = v.entry, list = (e && e.buttons) || [], s = JSON.stringify(list);
    if (s === v.buttonsShown) return;
    v.buttonsShown = s;
    const press = (name, words, value) => Link.act("picture.press", Object.assign({ key: v.key, button: name }, value === undefined ? {} : { value }), words);
    v.tools.replaceChildren(...list.map((b) => {
      const part = v.key + "." + b.name;
      if (b.kind === "count") {
        // its name, − its number +; a number typed (the MCP's choice) sets it
        const box = make("span", "big-picture-count");
        for (const [k, val] of Object.entries({ part, "data-choose": "", "aria-label": b.words, "aria-valuetext": String(b.value), hint: b.says || "" })) box.setAttribute(k, val);
        const step = (d, sign) => {
          const btn = make("cs-button");
          btn.setAttribute("part", part + (d < 0 ? ".less" : ".more"));
          btn.setAttribute("small", "");
          btn.setAttribute("hint", b.words + ": " + (d < 0 ? "fewer" : "more"));
          btn.textContent = sign;
          if ((d < 0 && b.value <= b.low) || (d > 0 && b.value >= b.high)) btn.setAttribute("dim", "");
          btn.addEventListener("click", () => { const to = clamp(b.value + d, b.low, b.high); if (to !== b.value) press(b.name, b.words, to); });
          return btn;
        };
        const words = make("span", "big-picture-count-words"), value = make("span", "big-picture-count-value");
        words.textContent = b.words;
        value.textContent = String(b.value);
        box.append(words, step(-1, "\u2212"), value, step(1, "+"));
        box.csChoose = (text) => {
          const n = Math.round(Number(text));
          if (!isFinite(n)) return b.words + " takes a number, " + b.low + " to " + b.high + ".";
          press(b.name, b.words, clamp(n, b.low, b.high));
          return "Set " + part + " to " + clamp(n, b.low, b.high) + ".";
        };
        return box;
      }
      const btn = make("cs-button");
      for (const [k, val] of Object.entries({ part, hint: b.says || b.words, small: "" })) btn.setAttribute(k, val);
      btn.textContent = b.words;
      // a toggle on chosen, as the kit's chosen button; a press that does nothing now dim (the synth says why)
      if (b.kind === "toggle") { btn.toggleAttribute("chosen", !!b.on); btn.setAttribute("aria-valuetext", b.on ? "on" : "off"); }
      btn.toggleAttribute("dim", !!b.dim);
      btn.addEventListener("click", () => { if (!b.dim) press(b.name, b.words); });
      return btn;
    }));
  }

  // ---- a zooming picture's span: the page's, told to the synth -----------------------------------------------------------
  let viewQueued = false;
  function tellView(v) {
    const columns = Math.max(1, Math.round(v.plotBox.w)), s = [v.view.from, v.view.to, columns].join(" ");
    if (s === v.viewTold) return;
    v.viewTold = s;
    if (viewQueued) return;
    viewQueued = true;
    // a span a frame, the newest (a hidden page draws no frames: a timer too)
    const send = () => {
      if (!viewQueued) return;
      viewQueued = false;
      if (now !== v) return;
      Link.action("picture.view", { key: v.key, from: v.view.from, to: v.view.to, columns: Math.max(1, Math.round(v.plotBox.w)) });
    };
    requestAnimationFrame(send);
    setTimeout(send, 50);
  }
  function setView(v, from, to) {
    const z = (v.entry && v.entry.zoom) || {}, least = Math.min(1, Math.max(1e-9, z.least || 0));
    const span = clamp(to - from, least, 1);
    from = clamp(from, 0, 1 - span);
    v.view = { from, to: from + span };
    tellView(v);
    drawOverview(v);
  }
  function wheel(v, ev) {
    const z = v.entry && v.entry.zoom;
    if (!z || !ev.deltaY || ev.defaultPrevented) return;
    ev.preventDefault();
    const { from, to } = v.view, span = to - from, sign = Math.sign(ev.deltaY);
    if (ev.shiftKey) { setView(v, from + sign * span * z.scroll, to + sign * span * z.scroll); return; }
    // round the place under the pointer: a notch up keeps `notch` of the span, down shows as much more
    const r = v.plotRect.getBoundingClientRect(), share = clamp((ev.clientX - r.left) / (r.width || 1), 0, 1), around = from + share * span;
    const k = sign < 0 ? z.notch : 1 / z.notch;
    setView(v, around - (around - from) * k, around + (to - around) * k);
  }
  function drawOverview(v) {
    const o = v.overview;
    if (!o) return;
    const W = o.clientWidth, H = o.clientHeight;
    if (!(W > 0 && H > 0)) return;
    for (const [k, val] of Object.entries({ width: W, height: H, viewBox: `0 0 ${W} ${H}` })) v.overSvg.setAttribute(k, val);
    const whole = v.overviewPeaks;
    v.overWave.setAttribute("d", bandOf(whole, (f) => (f * W).toFixed(1), (s) => ((0.5 - s / 2) * H).toFixed(1)));
    v.overBox.setAttribute("x", (v.view.from * W).toFixed(1));
    v.overBox.setAttribute("width", Math.max(1, (v.view.to - v.view.from) * W).toFixed(1));
    v.overBox.setAttribute("height", H);
    o.setAttribute("aria-valuetext", v.view.from.toFixed(3) + " to " + v.view.to.toFixed(3) + " of the recording");
  }
  function overview(v) {
    const o = make("div", "big-picture-overview");
    for (const [k, val] of Object.entries({ part: v.key + ".overview", "data-choose": "", "aria-label": "Overview",
                                           hint: "Overview: the whole recording, the box the part shown \u00B7 drag the box \u00B7 double-click: the whole" })) o.setAttribute(k, val);
    v.overSvg = sv("svg");
    v.overWave = sv("path", { class: "big-picture-overview-wave" });
    v.overBox = sv("rect", { class: "big-picture-overview-box", y: 0 });
    v.overSvg.append(v.overWave, v.overBox);
    o.append(v.overSvg);
    const shareAt = (ev) => { const r = o.getBoundingClientRect(); return clamp((ev.clientX - r.left) / (r.width || 1), 0, 1); };
    let grab = null;
    const move = (ev) => { if (grab === null) return; const span = v.view.to - v.view.from, from = shareAt(ev) - grab; setView(v, from, from + span); };
    const up = () => { grab = null; o.removeEventListener("pointermove", move); o.removeEventListener("pointerup", up); o.removeEventListener("pointercancel", up); };
    o.addEventListener("pointerdown", (ev) => {
      if (ev.button !== 0) return;
      ev.preventDefault();
      // a press here lets a selection go, as a press off the wave did on the old screen
      if (v.entry && v.entry.selection) Link.action("picture.select", { key: v.key, phase: "clear" });
      const s = shareAt(ev), span = v.view.to - v.view.from;
      // the box taken where it was pressed; a press beside it brings its middle there
      grab = s >= v.view.from && s <= v.view.to ? s - v.view.from : span / 2;
      if (o.setPointerCapture && ev.pointerId !== undefined) try { o.setPointerCapture(ev.pointerId); } catch (_) { /* a made-up pointer */ }
      o.addEventListener("pointermove", move);
      o.addEventListener("pointerup", up);
      o.addEventListener("pointercancel", up);
      move(ev);
    });
    o.addEventListener("dblclick", (ev) => { ev.preventDefault(); setView(v, 0, 1); });
    o.addEventListener("wheel", (ev) => wheel(v, ev), { passive: false });
    o.csChoose = (text) => {
      const [a, b] = String(text).split(/[\s,]+/).map(Number);
      if (!isFinite(a) || !isFinite(b)) return "The overview takes a choice \"from to\", each 0 to 1 of the recording.";
      setView(v, Math.min(a, b), Math.max(a, b));
      return "Shows " + v.view.from.toFixed(3) + " to " + v.view.to.toFixed(3) + " of the recording.";
    };
    return o;
  }

  // ---- the card's controls in the box ---------------------------------------------------------------------------------
  // the card's description: its own (component.js keeps it on the card), else the synth's for its slot
  function descOf(v) {
    if (v.cardEl) return Promise.resolve(v.cardEl._desc || null); // a card's settings alone (openControls)
    const card = v.entry && v.entry.card ? document.querySelector(`cs-card[data-picture="${CSS.escape(v.entry.card)}"]`) : null;
    if (card && card._desc) return Promise.resolve(card._desc);
    if (!v.asked) v.asked = Link.action("slot.describe", { slot: v.entry.card }).then((d) => (d && d.ok ? d : null), () => null);
    return v.asked;
  }
  // the readout line: the handle held or under the pointer, its words as the hint line has them; else a selection's
  // (a Sample's: its ends and its length, the synth's words); else what it is for
  const READOUT_IDLE = "Point at a handle to read its setting and value";
  function readout(v, h) {
    v.pointed = h || null;
    const words = h ? h.says || h.label || h.name : (v.entry && v.entry.selection && v.entry.selection.words) || "";
    v.readout.textContent = words || READOUT_IDLE;
    v.readout.toggleAttribute("data-idle", !words);
  }
  // a setting's name for the MCP: its whole name's letters and digits ("Loop Start" loopstart), numbered where two match
  const wordOf = (s) => String(s.wholeName || s.name || s.id).toLowerCase().replace(/[^a-z0-9]+/g, "");
  function controlsOf(v) {
    if (!v.controls || !v.entry) return;
    descOf(v).then((desc) => {
      if (now !== v || !desc || desc === v.desc) return;
      // a control of them held: made again once let go (link.js held)
      if (Link.held(v.controls)) { Link.afterHold(() => controlsOf(v)); return; }
      v.desc = desc;
      if (v.stopChoosers) v.stopChoosers();
      // the switches and choices first, then the knobs, each in the card's order (main, then rest)
      const all = (desc.settings || []).map((s) => ({ s, kind: SynthComponent.kindOf(s) })).filter((x) => x.kind !== "lamp");
      const ordered = all.filter((x) => x.kind !== "knob").concat(all.filter((x) => x.kind === "knob"));
      const used = new Map();
      v.units = 0;
      v.controls.replaceChildren(...ordered.map(({ s, kind }) => {
        const el = SynthComponent.control(s), word = wordOf(s), n = (used.get(word) || 0) + 1;
        used.set(word, n);
        el.setAttribute("part", `${v.key}.knob.${word}${n > 1 ? n : ""}`);
        const cell = make("div", "large-cell");
        // a chooser's words take two places
        if (kind === "chooser") cell.setAttribute("data-wide", "");
        v.units += kind === "chooser" ? 2 : 1;
        cell.append(el);
        return cell;
      }));
      // a Sample's or Grain's sample opens the sound browser, which shows under the dim: this view closes first
      v.stopChoosers = SynthComponent.choosers(v.controls, { beforeSamples: close });
      // a chooser as many places as its name and words take (the readout's room), two at least; its words cut inside
      // its well where the row has less (kit.css)
      const cellW = parseFloat(getComputedStyle(v.box).getPropertyValue("--large-cell-w")) || 0;
      for (const cell of v.controls.querySelectorAll(":scope > [data-wide]")) {
        const room = cellW && cell.firstElementChild.room ? cell.firstElementChild.room() : null;
        const n = room ? Math.max(2, Math.ceil(room / cellW)) : 2;
        cell.dataset.span = n;
        cell.style.gridColumn = "span " + n;
        v.units += n - 2;
      }
      // a knob whose name is wider than a place ("Combine Amount") takes as many, as on a card (the kit's nameRoom), so
      // it never runs into its neighbour or past the box's edge
      for (const cell of v.controls.querySelectorAll(":scope > :not([data-wide])")) {
        const name = cellW && cell.querySelector(":scope > cs-knob > .cs-name");
        const range = name && document.createRange();
        if (range) range.selectNodeContents(name);
        const n = range ? Math.ceil(range.getBoundingClientRect().width / cellW) : 1;
        if (n < 2) continue;
        cell.setAttribute("data-wide", "");
        cell.dataset.span = n;
        cell.style.gridColumn = "span " + n;
        v.units += n - 1;
      }
      layOut(v);
    });
  }

  /* The box's size by its content: the controls in rows of the same length (as many places a row as the picture's
     working width for its kind allows, balanced over the rows), the picture as wide as those rows and no narrower
     than a curve's working width (--large-plot-h by --large-aspect-curve), the rows' places stretched to the picture's
     edges; then measured in the room the dim leaves and the picture shrunk, its shape kept, by what is over, a few
     passes, the rows balanced again in its width. */
  function layOut(v) {
    if (!v.entry || !v.box.isConnected) return;
    const cs = getComputedStyle(v.box), t = (n) => parseFloat(cs.getPropertyValue(n)) || 0;
    // a card's settings alone (openControls): rows as long as a wave's working width allows, no picture to keep wide
    const plotH = t("--large-plot-h"), aspect = t(v.entry.zoom || v.cardEl ? "--large-aspect-wave" : "--large-aspect-curve");
    const cellW = t("--large-cell-w"), scale = t("--big-picture-scale"), pad = t("--big-picture-pad");
    const wides = [...v.controls.querySelectorAll(":scope > [data-wide]")], spans = wides.map((c) => Number(c.dataset.span) || 2);
    const units = Math.max(1, v.units), wide = Math.max(1, ...spans);
    // the picture's column (the well with its rulers' room) for a shown width; the places a row in a column that wide
    const outer = (w) => w + scale + pad;
    const colsIn = (W) => {
      const most = Math.max(wide, Math.min(units, Math.floor(W / cellW)));
      return Math.max(wide, Math.ceil(units / Math.ceil(units / most)));
    };
    const apply = (w, h) => {
      const cols = colsIn(outer(w));
      v.box.style.setProperty("--large-shown-w", w + "px");
      v.box.style.setProperty("--large-shown-h", h + "px");
      v.box.style.setProperty("--large-cols", cols);
      // places the rows leave over (a count that does not divide) go to the first chooser, so every row ends flush
      const slack = Math.ceil(units / cols) * cols - units;
      wides.forEach((c, i) => { c.style.gridColumn = "span " + (spans[i] + (i === 0 ? slack : 0)); });
      // none to take them (knobs alone, 9 in rows of 5 and 4): the last row's places spread over the same width, in a
      // grid of cols by that row's count, so it too ends flush
      const cells = wides.length ? [] : [...v.controls.children], last = units - (Math.ceil(units / cols) - 1) * cols;
      const spread = cells.length && slack > 0;
      if (spread) v.box.style.setProperty("--large-cols", cols * last);
      cells.forEach((c, i) => { c.style.gridColumn = spread ? "span " + (i < units - last ? last : cols) : ""; });
    };
    const widest = outer(plotH * aspect), least = v.cardEl ? 0 : outer(plotH * t("--large-aspect-curve"));
    let w = Math.max(least, Math.min(widest, colsIn(widest) * cellW)) - scale - pad, h = plotH;
    apply(w, h);
    // the room: the dim's inside; the box over it gives up picture, its shape kept
    const d = getComputedStyle(v.dim), roomW = v.dim.clientWidth - parseFloat(d.paddingLeft) - parseFloat(d.paddingRight);
    const roomH = v.dim.clientHeight - parseFloat(d.paddingTop) - parseFloat(d.paddingBottom);
    for (let i = 0; i < FIT_PASSES; i++) {
      // the box's content (its overflow hidden: its scroll size, which leaves out its far padding), not its size held
      // to the room
      const b = getComputedStyle(v.box);
      const overW = v.box.scrollWidth + parseFloat(b.paddingRight) - roomW, overH = v.box.scrollHeight + parseFloat(b.paddingBottom) - roomH;
      if (overW <= 0 && overH <= 0) break;
      const k = Math.min(overW > 0 ? Math.max(0, w - overW) / w : 1, overH > 0 && !v.cardEl ? Math.max(0, h - overH) / h : 1);
      if (k >= 1) break; // nothing a picture's size can give (a card's settings alone)
      w = Math.floor(w * k); h = Math.floor(h * k);
      apply(w, h);
    }
  }

  // ---- open and close -------------------------------------------------------------------------------------------------
  function close() {
    const v = now;
    if (!v) return;
    now = null;
    if (v.overview) Link.action("picture.view", { key: v.key, columns: 0 }); // its span shown no more
    v.wired.show(false);
    Box.forget(v.wired);
    if (v.stopChoosers) v.stopChoosers();
    v.stops.forEach((s) => s && s());
    if (v.ro) v.ro.disconnect();
    v.grips.stop();
    v.dim.remove();
  }

  // the card's colours on the plate: its name and its line in its part's colour (its strip's tag, style.css)
  function colours(v, cardKey) {
    const card = cardKey ? document.querySelector(`cs-card[data-picture="${CSS.escape(cardKey)}"]`) : null;
    if (!card) return;
    v.coloured = true;
    const cs = getComputedStyle(card);
    for (const name of ["--cs-hue", "--cs-tag-hue"]) { const c = cs.getPropertyValue(name); if (c) v.box.style.setProperty(name, c.trim()); }
  }

  /* Opens the large view of key; opener the element pressed (marked open while it shows). Box.toggle in the openers
     makes the same opener close it again. */
  function open(key, opener) {
    if (now && now.key === key) return;
    close();
    const box = make("cs-box", "big-picture");
    for (const [k, val] of Object.entries({ id: "bigPicture", part: "picture", "data-box": "over", "data-box-title": "", hidden: "" })) box.setAttribute(k, val);
    const well = make("div", "big-picture-well");
    well.setAttribute("data-editable", "");
    well.setAttribute("part", key);
    const svg = sv("svg");
    const drawing = sv("g"), plotRect = sv("rect", { class: "big-picture-plot" });
    svg.append(plotRect, drawing);
    const words = make("div", "big-picture-words");
    words.hidden = true;
    well.append(svg, words);
    const v = { key, box, well, svg, drawing, plotRect, words, entry: null, stops: [], plotBox: { x: 0, y: 0, w: 1, h: 1 },
                view: { from: 0, to: 1 }, viewTold: "", buttonsShown: "", wave: null, overview: null, overviewPeaks: null, ghost: null, coloured: false,
                pic: null, controls: null, readout: null, desc: null, units: 0, stopChoosers: null, pointed: null, askTaken: undefined };
    // the picture's column (the well, its overview, the readout line) and the controls under it
    const body = make("div", "large-body");
    v.pic = make("div", "large-picture");
    v.controls = make("div", "large-controls");
    v.readout = make("div", "large-readout");
    for (const [k, val] of Object.entries({ part: key + ".readout", "aria-label": "Readout", "aria-live": "polite" })) v.readout.setAttribute(k, val);
    readout(v, null);
    v.pic.append(well, v.readout);
    body.append(v.pic, v.controls);
    box.append(body);
    v.grips = window.PictureGrips.attach(well, key, { svg, plot: () => plotRect, size: () => ({ w: v.plotBox.w, h: v.plotBox.h }), origin: () => ({ x: v.plotBox.x, y: v.plotBox.y }),
                                                      readout: (h) => readout(v, h) });
    // in the views first: box.js puts an "over" box in a dim of its own there (a cover: screen.js's click does not land
    // on it for a part under it)
    document.getElementById("views").append(box);
    v.wired = Box.wire(box, { close });
    v.dim = v.wired.dim;
    // the buttons in the head, before its ×
    v.tools = make("div", "big-picture-tools");
    v.wired.head.insertBefore(v.tools, v.wired.head.lastElementChild);
    // the MCP's choice "x y" on the well adds a point where the picture takes one (grips.js's double-click)
    well.csChoose = (text) => {
      const [x, y] = String(text).split(/[\s,]+/).map(Number);
      if (!(v.entry && v.entry.adds)) return "Nothing to add on " + key + ".";
      if (!isFinite(x) || !isFinite(y)) return "The picture takes a choice \"x y\", each 0 to 1 of it, and adds a point there.";
      Link.act("picture.add", { key, x, y }, "Add a point");
      return "Added a point at " + x + ", " + y + " of " + key + ".";
    };
    // the MCP's choice "x0 x1" on the plot (its part <key>.select where the picture selects): a selection as one drag
    plotRect.csChoose = (text) => {
      const [a, b] = String(text).split(/[\s,]+/).map(Number);
      if (!(v.entry && v.entry.selects)) return "Nothing to select on " + key + ".";
      if (!isFinite(a) || !isFinite(b)) return "The selection takes a choice \"x0 x1\", each 0 to 1 of the picture across, as one drag.";
      v.grips.selectAcross(a, b);
      return "Dragged across " + key + " from " + a + " to " + b + " of the picture.";
    };
    well.addEventListener("wheel", (ev) => wheel(v, ev), { passive: false });
    now = v;
    v.wired.show(true, opener || null);
    v.ro = typeof ResizeObserver === "function" ? new ResizeObserver((all) => {
      if (all.some((r) => r.target === v.dim)) layOut(v); // the room changed
      draw(v); drawOverview(v);
    }) : null;
    if (v.ro) { v.ro.observe(well); v.ro.observe(v.dim); }
    let shown = "", latest = null;
    const again = () => { if (now === v) onPictures(latest); };
    v.stops.push(Link.subscribe("pictures", onPictures));
    function onPictures(all) {
      latest = all;
      const e = all && all.cards && all.cards[key];
      // the card's picture gone (its type changed, the sound did, an LFO's Shape went to S&H): closed, but not under a
      // knob of it held, which would lose its drag; once let go, closed if it is still gone (link.js held)
      if (!e) { if (Link.held(box)) Link.afterHold(again); else close(); return; }
      v.entry = e;
      if (!v.coloured) colours(v, e.card);
      const small = (e.words && e.card && all.cards[e.card]) || null, ghost = small ? small.lines : null;
      if (JSON.stringify(ghost) !== JSON.stringify(v.ghost)) { v.ghost = ghost; shown = ""; }
      if (e.name && e.name !== box.getAttribute("data-box-title")) { box.setAttribute("data-box-title", e.name); v.wired.title(e.name); }
      well.toggleAttribute("data-choose", !!e.adds);
      buttons(v);
      if (e.zoom && !v.overview) { v.overview = overview(v); v.pic.insertBefore(v.overview, v.readout); layOut(v); }
      controlsOf(v);
      const wave = (all.waves && all.waves[key]) || null, whole = (all.overviews && all.overviews[key]) || null;
      if (whole !== v.overviewPeaks) { v.overviewPeaks = whole; drawOverview(v); }
      // a span the synth asks for (Zoom to selection), each once
      const ask = e.zoom && e.zoom.ask;
      if (ask && ask[2] !== v.askTaken) { v.askTaken = ask[2]; setView(v, ask[0], ask[1]); }
      const s = JSON.stringify([e.lines, e.rulers, e.fill, e.spans, e.words, e.zoom, e.selects, e.selection]);
      if (s !== shown || wave !== v.wave) { shown = s; v.wave = wave; draw(v); }
      v.grips.show(e);
      readout(v, v.pointed); // a selection's words as they change, unless a handle's are shown
    }
    if (now !== v) v.stops.forEach((s) => s && s()); // closed at once: no such picture served
  }
  // picture=<key> in the address: opened at start, once its card is made (the strips are laid out after the chain
  // comes); looked for a few times at start only
  const asked = new URLSearchParams(location.search).get("picture");
  const START_TRIES = 40, START_WAIT = 100;
  if (asked) Link.ready.then(() => {
    let tries = 0, stop = null;
    const look = (all) => {
      const e = all && all.cards && all.cards[asked];
      const card = e && e.card ? document.querySelector(`cs-card[data-picture="${CSS.escape(e.card)}"]`) : null;
      if (card) { open(asked, card._pic || null); return true; }
      return false;
    };
    let last = null;
    stop = Link.subscribe("pictures", (all) => { last = all; });
    const again = () => {
      if (look(last) || ++tries > START_TRIES) { stop(); return; }
      setTimeout(again, START_WAIT);
    };
    again();
  });

  /* A card's every setting in the same box with no picture (a card whose row has no room to show it whole, and whose
     picture opens no large view: component.js's arrow): its name in the head, its controls in rows under it as a large
     view lays them out; it closes as every large view does. */
  function openControls(card, opener) {
    const key = (card.getAttribute("part") || card.getAttribute("slot") || "card") + ".all";
    if (now && now.key === key) return;
    close();
    const box = make("cs-box", "big-picture");
    const name = (card.getAttribute("name") || "").trim() || "Settings";
    for (const [k, val] of Object.entries({ id: "bigPicture", part: key, "data-box": "over", "data-box-title": name, hidden: "" })) box.setAttribute(k, val);
    const body = make("div", "large-body"), controls = make("div", "large-controls");
    body.append(controls);
    box.append(body);
    document.getElementById("views").append(box);
    const wired = Box.wire(box, { close });
    const v = { key, box, controls, cardEl: card, entry: { card: null }, wired, dim: wired.dim, stops: [], units: 0, desc: null,
                stopChoosers: null, grips: { stop() {} }, ro: null, overview: null };
    wired.title(name);
    const cs = getComputedStyle(card);
    for (const n of ["--cs-hue", "--cs-tag-hue"]) { const c = cs.getPropertyValue(n); if (c) box.style.setProperty(n, c.trim()); }
    now = v;
    wired.show(true, opener || null);
    v.ro = typeof ResizeObserver === "function" ? new ResizeObserver(() => layOut(v)) : null;
    if (v.ro) v.ro.observe(v.dim);
    controlsOf(v);
  }

  window.BigPicture = { open, openControls, close, shown: () => (now ? now.key : "") };
})();
