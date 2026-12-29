/* The stage lens (docs/design/screen.md, "The stage lens"): the Play view's large scope, direction A of
   docs/design/mockups/scope-directions-2026-12-26 (a still picture, its look reached here, not its pixels). One trace
   of the chosen stage in that stage's lane colour, pitch-still and at its true level against a quiet scale whose top
   moves in 12 dB steps per note (never stretched continuously), the stage before it faint behind, one soft afterglow
   (the frame before);
   the chain's stages along its top as the selector (the kit's chain chips, "Out" last) with the amp envelope's small
   shape and its moving dot (a click opens the layer's Amp Env large view, bigpicture.js) and the padlock; the stage's name, the one before it, the note, its pitch and the peak along
   its foot. At silence a flat dim line and "No note".
   From the link's topic scope (its stage lens fields: trace, before, stages, chosen, locked, sounding, note, pitch,
   noteName, peak, env; the shape in the doc and shared/link-fake.js). It chooses as the chain and the small scope do
   (topcard.js TopCard): a stage's click scopes it, again the output; the padlock holds it; a click on the trace the
   output. Hover says the stage, the note and the level on the hint line (the kit's hint=, and its line's say while the
   pointer stays). Each picture is drawn in its own box's size in CSS px, its viewBox that size, so it is sharp at any
   size and zoom; the colours are the kit's lane tokens. The faders' plate sits at its right in the Play view, back in
   the top card's chain row in the other views. */
(function () {
  "use strict";

  const SVG = "http://www.w3.org/2000/svg";
  const make = (tag, attrs = {}, text) => {
    const e = document.createElement(tag);
    for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined) e.setAttribute(k, attrs[k]);
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const shape = (tag, attrs = {}) => { const e = document.createElementNS(SVG, tag); for (const k in attrs) e.setAttribute(k, attrs[k]); return e; };
  /* The drawing's own proportions, picture A's: the full scale's share of the half height, the scale's marks in dB and
     their ticks, the lines' widths and strengths. Not layout: the boxes come from the stylesheet. */
  const DRAW = { headroom: 0.9, marks: [0, -6, -12], tick: 4, labelGap: 4, labelShift: 3.5, trace: 1.5, before: 1, beforeOpacity: 0.35, glow: 0.16,
                 grid: 0.06, centre: 0.1, scale: 0.3, peak: 0.45, flat: 0.35, envWidth: 1.2, envLine: 0.75, envIdle: 0.4, envDot: 3, envRest: 2, envSteps: 12,
                 dash: "2 4" };
  /* The scale's top in fixed steps, in dB, as a scope's gain steps (the owner's pick of 27 December, "12 dB steps"):
     a note takes the loudest top at which its loudest peak so far fills `fill` of the box, so the trace fills between a
     quarter and the whole of it, and only ever steps louder during the note. The marks are DRAW.marks under the top. */
  const RANGE = { tops: [0, -12, -24, -36], fill: 0.25 };
  const ampOf = (db) => Math.pow(10, db / 20);
  const minus = (d) => (d < 0 ? "\u2212" + -d : String(d));
  // a stage's lane colour: the kit's well colour of its section, the output the well's ink
  const hueOf = (kind) => (!kind || kind === "out" ? "var(--cs-well-ink)" : `var(--cs-well-${kind})`);
  const dbWords = (a) => {
    if (!(a > 0)) return "\u2212\u221e dB";
    const d = Math.round(20 * Math.log10(a) * 10) / 10;
    return (d < 0 ? "\u2212" : d > 0 ? "+" : "") + Math.abs(d).toFixed(1) + " dB";
  };
  // a box's size in its own CSS px: its client size, else its rect over the page's zoom (as strip.js's drawn)
  function sizeOf(box) {
    if (box.clientWidth > 0 && box.clientHeight > 0) return { w: box.clientWidth, h: box.clientHeight };
    const r = box.getBoundingClientRect ? box.getBoundingClientRect() : null, z = box.currentCSSZoom || 1;
    return r && r.width > 0 && r.height > 0 ? { w: r.width / z, h: r.height / z } : { w: 0, h: 0 };
  }
  /* The boxes' sizes as the ResizeObserver last measured them (a layout already done), so a frame reads no layout; a
     box of no size (the Play view hidden) draws nothing until it has one again. Without the observer, measured now. */
  const sizes = new WeakMap(), watching = typeof ResizeObserver === "function", NONE = { w: 0, h: 0 };
  const sized = (box) => (watching ? sizes.get(box) || NONE : sizeOf(box));
  // an attribute or a style written only when it changes
  const put = (e, k, v) => { if (e.getAttribute(k) !== String(v)) e.setAttribute(k, v); };
  const prop = (e, k, v) => { if (e.style.getPropertyValue(k) !== v) e.style.setProperty(k, v); };
  const whereOf = (card) => (!card || card === "OUT" ? "" : card.startsWith("M.") ? "Master" : "Layer " + card.split(".")[0]);
  const fixed = (v) => v.toFixed(1);

  let data = null, dirty = true, stagesKey = "", envKey = "", scaleKey = "", hovering = false, said = "";
  const el = {};

  function build(play) {
    const row = make("div", { class: "lensrow" });
    const lens = make("cs-plate", { class: "lens", id: "lens", part: "lens" });
    const head = make("div", { class: "lens-head" });
    const stages = make("span", { class: "lens-stages", part: "lens.stages" });
    const env = make("span", { class: "lens-env", part: "lens.env", hint: "The amp envelope: where the newest note is in its life" });
    const envSvg = shape("svg", { "aria-hidden": "true" });
    env.append(make("span", {}, "Amp"), envSvg);
    const lock = make("span", { class: "lens-lock", part: "lens.lock" });
    head.append(stages, env, lock);
    const body = make("div", { class: "lens-body" });
    const scale = shape("svg", { class: "lens-scale", "aria-hidden": "true" });
    const trace = shape("svg", { class: "lens-trace", part: "lens.trace" });
    const silent = make("div", { class: "lens-silent" });
    silent.append(make("span", {}, "No note"));
    body.append(scale, trace, silent);
    const foot = make("div", { class: "lens-foot" });
    const name = make("span", { class: "lens-name" }), before = make("span", { class: "lens-before" }), reading = make("span", { class: "lens-reading" });
    // the foot's swatches and words made once, their colours and words changed in place (showWords)
    const nameDot = make("i"), nameText = document.createTextNode(""), beforeDot = make("i"), beforeText = document.createTextNode("");
    name.append(nameDot, nameText);
    before.append(beforeDot, beforeText);
    foot.append(name, before, reading);
    lens.append(head, body, foot);
    // the column beside the lens: the faders (moved in while the Play view shows), under them what the page puts beside
    // the lens (data-beside="lens": the Arp window, lanes.js), stacked, the last at the lens's foot
    const side = make("div", { class: "lens-side" });
    row.append(lens, side);
    play.prepend(row);
    el.side = side;
    // the trace's layers, back to front: the grid, the stage before, the afterglow, the trace, its peak, the flat line
    const line = (style) => shape("path", { fill: "none", style });
    const grid = line(`stroke: var(--cs-well-ink); stroke-opacity: ${DRAW.grid}`), centre = line(`stroke: var(--cs-well-ink); stroke-opacity: ${DRAW.centre}`);
    const beforePath = line(`stroke: var(--lens-before-hue); stroke-width: ${DRAW.before}; stroke-opacity: ${DRAW.beforeOpacity}; stroke-linejoin: round`);
    const glowPath = shape("path", { style: `fill: var(--lens-hue); stroke: var(--lens-hue); stroke-width: ${DRAW.trace}; opacity: ${DRAW.glow}; stroke-linejoin: round` });
    const mainPath = shape("path", { style: `fill: var(--lens-hue); stroke: var(--lens-hue); stroke-width: ${DRAW.trace}; stroke-linejoin: round` });
    const peak = line(`stroke: var(--lens-hue); stroke-opacity: ${DRAW.peak}; stroke-dasharray: ${DRAW.dash}`);
    const flat = line(`stroke: var(--cs-well-dim); stroke-opacity: ${DRAW.flat}`);
    trace.append(grid, centre, beforePath, glowPath, mainPath, peak, flat);
    const envShape = line(`stroke: var(--cs-well-amp); stroke-width: ${DRAW.envWidth}; stroke-linejoin: round`), envDot = shape("circle", { r: DRAW.envDot });
    envSvg.append(envShape, envDot);
    Object.assign(el, { row, lens, stages, env, envSvg, envShape, envDot, lock, scale, trace, silent, name, nameDot, nameText, before, beforeDot, beforeText, reading, grid, centre, beforePath, glowPath, mainPath, peak, flat });
  }

  // ---- the stages: the kit's chain chips in a row, "›" between, "+" between two sources -----------------------------
  function showStages() {
    const list = data.stages || [], key = JSON.stringify(list);
    if (key !== stagesKey) {
      stagesKey = key;
      el.stages.textContent = "";
      list.forEach((s, i) => {
        if (i) el.stages.append(make("span", { class: "lens-join", "aria-hidden": "true" }, s.kind === "source" && list[i - 1].kind === "source" ? "+" : "\u203a"));
        const chip = make("cs-chip", { kind: s.kind, part: "lens.stage." + s.card.toLowerCase() });
        chip.dataset.type = s.name; chip.dataset.inline = "1"; chip.dataset.card = s.card;
        chip.style.setProperty("--stage-hue", hueOf(s.kind));
        el.stages.append(chip);
      });
    }
    const locked = TopCard.locked();
    el.stages.querySelectorAll("cs-chip").forEach((chip) => {
      const card = chip.dataset.card, s = list.find((x) => x.card === card) || {}, from = TopCard.chip(card);
      chip.toggleAttribute("chosen", card === data.chosen);
      chip.toggleAttribute("missing", !!(from && from.missing));
      chip.toggleAttribute("quiet", !!(from && from.quiet));
      const words = [whereOf(card), s.name].filter(Boolean).join(" \u00b7 ");
      put(chip, "hint", from && from.missing ? "Missing file: " + from.missing
        : words + (locked ? " \u00b7 the scope is locked: the padlock lets it go" : card === data.chosen ? " \u00b7 click: the output" : " \u00b7 click: on the scope"));
    });
  }

  // ---- the padlock: the kit's scope padlock drawn again, shut while the scope holds its stage ----------------------
  let lockShown = null;
  function showLock() {
    const locked = TopCard.locked();
    if (lockShown === locked) return;
    lockShown = locked;
    el.lock.toggleAttribute("on", locked);
    el.lock.setAttribute("hint", locked ? "Unlock the scope: a stage chooses what it shows again" : "Lock the scope to the stage it shows; the trace stays live");
    el.lock.textContent = "";
    const p = shape("svg", { width: 12, height: 12, viewBox: "0 0 12 12", "aria-hidden": "true" });
    p.append(shape("rect", { x: 2, y: 5.5, width: 8, height: 5.5, rx: 1.2, style: "fill: currentColor" }),
      shape("path", { d: locked ? "M4 5.5 V4 a2 2 0 0 1 4 0 V5.5" : "M4 5.5 V3.6 a2 2 0 0 1 4 0", fill: "none", "stroke-width": 1.3, "stroke-linecap": "round", style: "stroke: currentColor" }));
    el.lock.append(p);
  }

  /* ---- the scale: { gain, band, marks }. gain takes a true level (1 the full scale) to the box's (1 its top), for the
     trace before it and the peak line too; band the trace's columns in the box's units; marks [{ at, words }] in the
     box's units, the top one with "dB" */
  let rangeTop = RANGE.tops[0], heard = false, noteWas = -1, stageWas = "", loudest = 0;
  // a note starts at a sounding after silence, another note, or a new attack; its loudest peak so far chooses the top
  function followNote() {
    const stage = data.env ? data.env.stage : "";
    const starts = !!data.sounding && (!heard || data.note !== noteWas || (stage === "attack" && stageWas !== "attack"));
    heard = !!data.sounding; noteWas = data.note; stageWas = stage;
    if (!data.sounding) return;
    if (starts) loudest = 0;
    loudest = Math.max(loudest, data.peak || 0);
    const top = RANGE.tops.find((t) => loudest >= RANGE.fill * ampOf(t)) ?? RANGE.tops[RANGE.tops.length - 1];
    rangeTop = starts ? top : Math.max(rangeTop, top);
  }
  function scaleOf() {
    const trace = data.trace || {}, gain = 1 / ampOf(rangeTop), by = (list) => (list || []).map((v) => v * gain);
    const marks = DRAW.marks.map((d, i) => ({ at: ampOf(rangeTop + d) * gain, words: minus(rangeTop + d) + (i ? "" : " dB") }));
    return { gain, band: { low: by(trace.low), high: by(trace.high) }, marks };
  }

  // ---- the level scale: its marks at their heights, ticks at its edge, words above the middle -----------------------
  function drawScale(h, marks) {
    const { w } = sized(el.scale), key = w + "x" + h + JSON.stringify(marks);
    if (!w || !h || key === scaleKey) return;
    scaleKey = key;
    el.scale.setAttribute("viewBox", `0 0 ${w} ${h}`);
    el.scale.textContent = "";
    const mid = h / 2, hh = mid * DRAW.headroom, ticks = [];
    for (const m of marks) {
      for (const s of [1, -1]) { const y = Math.round(mid - s * m.at * hh) + 0.5; ticks.push(`M${w - DRAW.tick} ${y} H${w}`); }
      const t = shape("text", { x: w - DRAW.tick - DRAW.labelGap, y: fixed(Math.round(mid - m.at * hh) + DRAW.labelShift), "text-anchor": "end" });
      t.textContent = m.words;
      el.scale.append(t);
    }
    ticks.push(`M${w - DRAW.tick - DRAW.labelGap} ${Math.round(mid) + 0.5} H${w}`);
    el.scale.append(shape("path", { d: ticks.join(" "), fill: "none", style: `stroke: var(--cs-well-ink); stroke-opacity: ${DRAW.scale}` }),
      shape("path", { d: `M${w - 0.5} ${fixed(mid - hh)} V${fixed(mid + hh)}`, fill: "none", style: `stroke: var(--cs-well-ink); stroke-opacity: ${DRAW.grid * 2}` }));
  }

  // ---- the trace ---------------------------------------------------------------------------------------------------
  function drawTrace() {
    const { w, h } = sized(el.trace), shown = (data.stages || []).find((s) => s.card === data.chosen) || {};
    prop(el.lens, "--lens-hue", hueOf(shown.kind));
    prop(el.lens, "--lens-before-hue", hueOf(data.before && data.before.kind));
    const sounding = !!data.sounding;
    if (el.silent.hidden !== sounding) el.silent.hidden = sounding;
    for (const p of [el.mainPath, el.glowPath, el.beforePath, el.peak]) prop(p, "display", sounding ? "" : "none");
    prop(el.flat, "display", sounding ? "none" : "");
    if (!w || !h) return; // nothing laid out yet (a hidden view, a stand-in run)
    put(el.trace, "viewBox", `0 0 ${w} ${h}`);
    const scale = scaleOf();
    drawScale(h, scale.marks);
    const mid = h / 2, hh = mid * DRAW.headroom, y = (v) => fixed(mid - v * hh);
    put(el.grid, "d", `M0 ${y(1)} H${w} M0 ${y(-1)} H${w}`);
    put(el.centre, "d", `M0 ${Math.round(mid) + 0.5} H${w}`);
    put(el.flat, "d", `M0 ${Math.round(mid) + 0.5} H${w}`);
    if (!sounding) return;
    // the columns' min and max as one band, the highs forward and the lows back: a line where they meet, never stepped
    const { low, high } = scale.band, n = high.length;
    if (n > 1) {
      const x = (i) => fixed((i * w) / (n - 1)), parts = [];
      for (let i = 0; i < n; i++) parts.push((i ? "L" : "M") + x(i) + " " + y(high[i]));
      for (let i = n - 1; i >= 0; i--) parts.push("L" + x(i) + " " + y(low[i]));
      const d = parts.join(" ") + " Z";
      el.glowPath.setAttribute("d", el.mainPath.getAttribute("d") || d); // one afterglow: the frame before
      el.mainPath.setAttribute("d", d);
    }
    const pts = (data.before && data.before.points) || [];
    put(el.beforePath, "d", pts.length > 1 ? pts.map((v, i) => (i ? "L" : "M") + fixed((i * w) / (pts.length - 1)) + " " + y(v * scale.gain)).join(" ") : "");
    put(el.peak, "d", data.peak > 0 ? `M0 ${Math.round(mid - data.peak * scale.gain * hh) + 0.5} H${w}` : "");
  }

  // ---- the amp envelope's shape and its dot ---------------------------------------------------------------------------
  function drawEnv() {
    const e = data.env;
    if (!e) return;
    // the layer's Amp Env large view a click opens (the synth's opens, as a card's small picture's)
    const opens = e.opens || "";
    if ((el.env.getAttribute("data-opens") || "") !== opens) {
      if (opens) el.env.setAttribute("data-opens", opens); else el.env.removeAttribute("data-opens");
      el.env.setAttribute("hint", opens ? "Amp Env \u00b7 click: the large view" : "The amp envelope: where the newest note is in its life");
    }
    const { w, h } = sized(el.envSvg);
    if (!w || !h) return;
    // the shape: attack, decay and release as wide as the root of their times, the sustain half their sum
    const wa = Math.sqrt(e.attack), wd = Math.sqrt(e.decay), wr = Math.sqrt(e.release), ws = (wa + wd + wr) / 2, k = w / (wa + wd + ws + wr);
    const xa = wa * k, xd = xa + wd * k, xs = xd + ws * k, top = DRAW.envDot, bottom = h - DRAW.envDot, yOf = (lv) => bottom - lv * (bottom - top);
    const decayAt = (q) => e.sustain + (1 - e.sustain) * Math.pow(1 - q, 2);
    const key = [w, h, e.attack, e.decay, e.sustain, e.release].join(" ");
    if (key !== envKey) {
      envKey = key;
      el.envSvg.setAttribute("viewBox", `0 0 ${w} ${h}`);
      const pts = [[0, bottom], [xa, top]], n = DRAW.envSteps;
      for (let i = 1; i <= n; i++) pts.push([xa + ((xd - xa) * i) / n, yOf(decayAt(i / n))]);
      pts.push([xs, yOf(e.sustain)]);
      for (let i = 1; i <= n; i++) pts.push([xs + ((w - xs) * i) / n, yOf(e.sustain * Math.pow(1 - i / n, 2))]);
      el.envShape.setAttribute("d", pts.map(([x, yy], i) => (i ? "L" : "M") + fixed(x) + " " + fixed(yy)).join(" "));
    }
    const p = Math.max(0, Math.min(1, e.progress || 0));
    const x = { attack: xa * p, decay: xa + (xd - xa) * p, sustain: xd + (xs - xd) * 0.5, release: xs + (w - xs) * p }[e.stage];
    const idle = x === undefined;
    prop(el.envShape, "stroke-opacity", String(idle ? DRAW.envIdle : DRAW.envLine));
    put(el.envDot, "cx", fixed(idle ? 0 : x));
    put(el.envDot, "cy", fixed(idle ? bottom : yOf(e.level)));
    put(el.envDot, "r", idle ? DRAW.envRest : DRAW.envDot);
    put(el.envDot, "style", idle ? "fill: var(--cs-well-dim)" : "fill: var(--cs-well-amp)");
  }

  // ---- the foot and the hint --------------------------------------------------------------------------------------
  function showWords() {
    const shown = (data.stages || []).find((s) => s.card === data.chosen) || {}, b = data.before;
    const text = (node, words) => { if (node.data !== words) node.data = words; };
    put(el.nameDot, "style", `--swatch: ${hueOf(shown.kind)}`);
    text(el.nameText, shown.name || "");
    if (el.before.hidden !== !b) el.before.hidden = !b;
    if (b) put(el.beforeDot, "style", `--swatch: ${hueOf(b.kind)}`);
    text(el.beforeText, b ? "Before it: " + b.name : "");
    const note = data.sounding ? `${data.noteName} \u00b7 ${Number(data.pitch).toFixed(1)} Hz` : "";
    const reading = data.sounding ? `${note} \u00b7 Peak ${dbWords(data.peak)}` : "";
    if (el.reading.textContent !== reading) el.reading.textContent = reading;
    const words = [whereOf(shown.card), shown.name].filter(Boolean).join(" \u00b7 ") + " \u00b7 " + (data.sounding ? `${note} \u00b7 peak ${dbWords(data.peak)}` : "No note")
      + (TopCard.locked() ? " \u00b7 locked" : " \u00b7 click: the output");
    put(el.trace, "hint", words);
    if (hovering && words !== said) {
      said = words;
      const line = document.querySelector("cs-hint");
      if (line && line.say) line.say(words);
    }
  }

  /* Drawn in a frame asked for when something changed (a new scope event, a click, the view, a size; Frame.ask), and
     only while the lens has a size: hidden, it keeps what changed for when it shows again. */
  const shownNow = () => sized(el.lens).w > 0;
  function draw() {
    if (!dirty || !data || !shownNow()) return;
    dirty = false;
    showStages();
    showLock();
    drawTrace();
    drawEnv();
    showWords();
  }
  const redraw = () => { dirty = true; Frame.ask(draw); };

  Link.ready.then(() => {
    const play = document.querySelector('.view[data-view="play"]');
    build(play);
    // an event equal to the last one (silence, a held still note) draws nothing; each new one is followed for the scale's
    // top (the note it starts) even while the lens is hidden
    Link.subscribe("scope", (s) => { if (Frame.same(s, data)) return; data = s; followNote(); redraw(); });
    // a chip's missing file comes with the chain (TopCard.chip)
    Link.subscribe("chain", redraw);
    el.stages.addEventListener("click", (ev) => {
      const chip = ev.target.closest && ev.target.closest("cs-chip");
      if (chip) { TopCard.choose(chip.dataset.card); redraw(); }
    });
    el.lock.addEventListener("click", (ev) => { ev.stopPropagation(); TopCard.toggleLock(); redraw(); });
    // the envelope opens its large view, or closes it again (Box.toggle)
    el.env.addEventListener("click", (ev) => {
      const at = el.env.getAttribute("data-opens");
      if (at && window.BigPicture) Box.toggle(ev, BigPicture.shown() === at, () => BigPicture.open(at, el.env), BigPicture.close);
    });
    el.trace.addEventListener("click", () => { TopCard.chooseOutput(); redraw(); });
    el.trace.addEventListener("pointerenter", () => { hovering = true; said = ""; redraw(); });
    el.trace.addEventListener("pointerleave", () => { hovering = false; });
    // the faders' plate beside the lens in the Play view, as tall as it; back after the chain in the other views,
    // where the chain is drawn again in its own width (its row was hidden)
    const faders = document.querySelector(".topcard .faderplate"), chainRow = document.querySelector(".topcard .chainrow");
    Play.onState("view", (v) => {
      for (const part of play.querySelectorAll('[data-beside="lens"]')) if (part.parentElement !== el.side) el.side.append(part);
      if (v === "play") { if (faders.parentElement !== el.side) el.side.prepend(faders); }
      else if (faders.parentElement !== chainRow) chainRow.append(faders);
      if (v !== "play") requestAnimationFrame(() => TopCard.redrawChain());
      redraw();
    });
    // the boxes' sizes, measured where the observer reports them (the lens's tells whether it shows)
    if (watching) {
      const seen = new ResizeObserver((list) => { for (const e of list) sizes.set(e.target, sizeOf(e.target)); redraw(); });
      for (const box of [el.lens, el.trace, el.scale, el.envSvg]) seen.observe(box);
    }
    redraw();
  });
})();
