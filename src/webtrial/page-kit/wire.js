/* The kit version of the trial's page (docs/design/web-ui-trial.md, "The kit version"): links the kit's elements to the
   synth through the same bridge as ../page/strip.js. The kit's files in kit/ are unchanged copies; everything here works
   from outside them: it replaces each control's move() on the element itself, listens to its pointer and double-click,
   and gives it values as the kit's own norm and text. Inside CoolSynth it talks through JUCE's library, juce/index.js;
   in a plain browser it runs on made-up data. The live meters and the scope's trace are drawn into the kit's own parts. */
(function () {
  "use strict";

  const inJuce = typeof window.__JUCE__ !== "undefined"
    && window.__JUCE__.initialisationData !== undefined
    && typeof window.__JUCE__.postMessage === "function";
  const $ = (id) => document.getElementById(id);
  const clamp = (x) => Math.min(1, Math.max(0, x));

  const controls = {}; // name -> { el, norm, text, table, def, dragging, sentAt }
  let juce = null;
  const sliders = {}, native = {};
  const stats = { frames: 0, draws: 0, rtt: [] };

  // ---- a kit element as a control --------------------------------------------------------------------------------
  // the kit letters text= while the element holds no value of its own (_value), and draws its place from _norm
  function show(c) {
    c.el._norm = c.norm;
    c.el._value = undefined;
    c.el.setAttribute("text", c.text);
    c.el.render();
  }

  function wire(el) {
    const c = { name: el.dataset.control, el, norm: 0.5, text: "", table: null, def: 0.5, dragging: false, sentAt: 0 };
    controls[c.name] = c;
    // the kit's drag, wheel and Shift call move(n) with the new place: ours sends it to the synth instead
    el.move = (n) => { c.norm = clamp(n); show(c); sendValue(c); };
    el.addEventListener("pointerdown", (e) => { if (e.button === 0) { c.dragging = true; if (juce) sliders[c.name].sliderDragStarted(); } });
    const end = () => { if (!c.dragging) return; c.dragging = false; if (juce) sliders[c.name].sliderDragEnded(); };
    el.addEventListener("pointerup", end);
    el.addEventListener("pointercancel", end);
    // the kit puts its own default back at a double-click; the parameter's comes back as its param event
    el.addEventListener("dblclick", () => {
      if (juce) { c.sentAt = performance.now(); native.resetParam(c.name); return; }
      c.norm = c.def; sendValue(c);
    });
  }

  function toScaled(c, norm) { // the panel's 0-to-1 travel to the parameter's own value, from C++'s table of its curve
    const t = c.table;
    if (!t) return norm;
    const x = clamp(norm) * (t.length - 1), i = Math.min(t.length - 2, Math.floor(x));
    return t[i] + (t[i + 1] - t[i]) * (x - i);
  }

  function sendValue(c) {
    c.sentAt = performance.now();
    if (!juce) { c.text = fakeText(c); show(c); return; }
    const s = sliders[c.name], p = s.properties;
    // JUCE's slider takes its own 0-to-1 of its range's start, end and skew; ours is the parameter's real curve
    s.setNormalisedValue(Math.pow(clamp((toScaled(c, c.norm) - p.start) / (p.end - p.start)), p.skew));
  }

  // ---- the bridge -------------------------------------------------------------------------------------------------
  function onParam(e) {
    const c = controls[e.name];
    if (!c) return;
    if (c.sentAt) { stats.rtt.push(performance.now() - c.sentAt); c.sentAt = 0; }
    c.text = e.text;
    if (!c.dragging) c.norm = e.norm;
    show(c);
  }

  function onTables(e) {
    for (const name in e) if (controls[name]) { controls[name].table = e[name].scaled; controls[name].def = e[name].def; }
  }

  async function connect() {
    juce = await import("./juce/index.js");
    for (const name in controls) sliders[name] = juce.getSliderState(name);
    for (const f of ["ready", "stepSound", "resetParam", "pong", "report"]) native[f] = juce.getNativeFunction(f);
    const backend = window.__JUCE__.backend;
    backend.addEventListener("tables", onTables);
    backend.addEventListener("param", onParam);
    backend.addEventListener("strip", showStrip);
    backend.addEventListener("frame", onFrame);
    backend.addEventListener("ping", (e) => native.pong(e.seq));
    setInterval(report, 2000);
    await native.ready(); // C++ sends nothing before this
  }

  function report() {
    const rtt = stats.rtt.slice().sort((a, b) => a - b);
    const pick = (q) => rtt.length ? +rtt[Math.min(rtt.length - 1, Math.floor(q * rtt.length))].toFixed(2) : null;
    const line = {
      page: "kit",
      framesPerSecond: +(stats.frames / 2).toFixed(1),
      drawsPerSecond: +(stats.draws / 2).toFixed(1),
      dragRoundTripMs: { count: rtt.length, median: pick(0.5), p95: pick(0.95), max: rtt.length ? +rtt[rtt.length - 1].toFixed(2) : null },
    };
    $("trialLine").textContent = (juce ? "live (kit page)" : "no synth: made-up data (kit page)")
      + " · " + line.framesPerSecond + " frames/s in · " + line.drawsPerSecond + " draws/s"
      + (rtt.length ? " · drag round trip median " + line.dragRoundTripMs.median + " ms, p95 " + line.dragRoundTripMs.p95 + " ms" : "");
    if (juce) native.report(line);
    stats.frames = 0; stats.draws = 0; stats.rtt = [];
  }

  // ---- the chain and the name: the kit's cs-chain from the strip event ------------------------------------------
  function showStrip(s) {
    $("soundName").textContent = s.name + (s.edited ? " (edited)" : "");
    const chain = $("chain"), text = (chips) => chips.map((x) => x.name).join(" > ");
    const rowA = s.rows.find((r) => r.letter === "A"), rowB = s.rows.find((r) => r.letter === "B");
    chain.setAttribute("a", rowA ? text(rowA.chips) : "");
    if (rowB) { chain.setAttribute("b", text(rowB.chips)); chain.removeAttribute("one-layer"); }
    else { chain.removeAttribute("b"); chain.setAttribute("one-layer", ""); }
    if (s.master.length) chain.setAttribute("master", text(s.master)); else chain.removeAttribute("master");
    chain.render();
    // the kit makes the chips in the chain's order: A, B, then the master effects
    const flags = (rowA ? rowA.chips : []).concat(rowB ? rowB.chips : [], s.master);
    chain.querySelectorAll("cs-chip").forEach((chip, i) => chip.toggleAttribute("off", !!flags[i] && !flags[i].on));
    const idle = (name, yes) => { const el = controls[name].el; if (yes) el.setAttribute("idle", el.dataset.idle); else el.removeAttribute("idle"); };
    idle("faderB", !rowB);
    idle("faderFx", !s.master.length);
  }

  // ---- the meters and the scope: live, drawn into the kit's parts -----------------------------------------------
  const FLOOR_DB = -60, TOP_DB = 6;
  const dbOf = (x) => (x > 0 ? Math.max(FLOOR_DB, 20 * Math.log10(x)) : FLOOR_DB);
  const pct = (db) => (100 * (db - FLOOR_DB)) / (TOP_DB - FLOOR_DB);
  const meters = {}; // key -> { el, level: [l, r] dB, peak, peakAt }
  let frame = null, frameDrawn = true, lastFrameAt = 0;

  function onFrame(f) {
    stats.frames++;
    frame = f; frameDrawn = false;
    const now = performance.now(), seconds = lastFrameAt ? Math.min(0.1, (now - lastFrameAt) / 1000) : 0;
    lastFrameAt = now;
    for (const key in meters) {
      const m = meters[key];
      for (let ch = 0; ch < 2; ch++) {
        const db = dbOf(f[key][ch]);
        m.level[ch] = Math.max(db, m.level[ch] - 24 * seconds); // falls 24 dB a second, rises at once
        if (db >= m.peak[ch]) { m.peak[ch] = db; m.peakAt[ch] = now; }
      }
    }
  }

  // the lettered fader's glass window holds two bars (.cs-mbar): each its bar (i) and peak mark (b), set from the frames
  function drawMeter(m, now) {
    m.el.querySelectorAll(".cs-mbar").forEach((bar, ch) => {
      if (ch > 1) return;
      const fill = bar.querySelector("i") || bar.appendChild(document.createElement("i"));
      const mark = bar.querySelector("b") || bar.appendChild(document.createElement("b"));
      if (now - m.peakAt[ch] > 1000) m.peak[ch] = m.level[ch];
      fill.style.height = pct(m.level[ch]).toFixed(1) + "%";
      mark.style.bottom = pct(m.peak[ch]).toFixed(1) + "%";
      mark.style.display = m.peak[ch] > FLOOR_DB ? "" : "none";
      mark.style.background = m.peak[ch] > 0 ? "#ff6a58" : "";
    });
  }

  // the trace into the kit's scope: its path in a 240 by 50 box; path= keeps it for the kit's next drawing
  function drawScope() {
    if (frameDrawn) return;
    frameDrawn = true;
    let d = "M0 25 L240 25";
    if (frame && frame.who !== 0) {
      const n = frame.low.length, y = (v) => (25 - (v / 127) * 21).toFixed(1), parts = [];
      for (let i = 0; i < n; i++) {
        const x = ((i * 240) / (n - 1)).toFixed(1);
        parts.push((i ? "L" : "M") + x + " " + y(frame.high[i]));
        if (frame.high[i] - frame.low[i] > 4) parts.push("L" + x + " " + y(frame.low[i]));
      }
      d = parts.join(" ");
    }
    const scope = $("scope"), path = scope.querySelector(".cs-box path");
    scope.setAttribute("path", d);
    if (path) path.setAttribute("d", d);
    $("scopeWords").textContent = !frame || frame.who === 0 ? "No note"
      : (frame.stage === 48 ? "Out" : "stage " + frame.stage) + (frame.hz > 0 ? " · " + frame.hz.toFixed(1) + " Hz" : "");
  }

  function animate() {
    stats.draws++;
    const now = performance.now();
    for (const key in meters) drawMeter(meters[key], now);
    drawScope();
    requestAnimationFrame(animate);
  }

  // ---- made-up data, with no synth behind the page --------------------------------------------------------------
  const FAKE_SOUNDS = ["Basic Saw", "Quill Tines", "Acid", "Juno Pad", "Deep Field"];
  let fakeSound = 0;
  function fakeText(c) {
    if (c.name === "pan") return (c.norm * 2 - 1).toFixed(2);
    if (c.name === "glide") return (c.norm * 2000).toFixed(1) + " ms";
    if (c.name.startsWith("fader") || c.name === "volume") return (c.norm <= 0 ? "-inf" : (40 * Math.log10(c.norm * 1.25)).toFixed(1)) + " dB";
    return Math.round(c.norm * 200 - 100) + " %";
  }
  function fakeStart() {
    for (const name in controls) {
      const c = controls[name];
      c.norm = c.def = ["pan", "brightness", "space"].includes(name) ? 0.5 : 0.8;
      c.text = fakeText(c);
      show(c);
    }
    showStrip({
      name: FAKE_SOUNDS[0], edited: false,
      rows: [{ letter: "A", chips: [{ name: "VA", group: "source", on: true }, { name: "Ladder", group: "filter", on: true },
                                    { name: "Amp", group: "amp", on: true }, { name: "Chorus", group: "effect", on: true }] }],
      master: [{ name: "Reverb", group: "effect", on: true }],
    });
    const t0 = performance.now();
    setInterval(() => {
      const t = (performance.now() - t0) / 1000, env = 0.5 + 0.5 * Math.sin(t * 2.1), low = [], high = [];
      for (let c = 0; c < 192; c++) {
        const v = Math.round(127 * Math.sin((c / 192) * 4 * Math.PI + t * 0.5));
        low.push(v - 4); high.push(v + 4);
      }
      onFrame({ a: [0.6 * env, 0.55 * env], b: [0, 0], fx: [0.2 * env, 0.25 * env], out: [0.7 * env, 0.65 * env],
                clip: false, low, high, who: 1, stage: 6, hz: 220 });
    }, 1000 / 60);
    setInterval(report, 2000);
  }

  function step(direction) {
    if (juce) { native.stepSound(direction); return; }
    fakeSound = (fakeSound + direction + FAKE_SOUNDS.length) % FAKE_SOUNDS.length;
    $("soundName").textContent = FAKE_SOUNDS[fakeSound];
  }

  // ---- start, once the kit has drawn the panel ------------------------------------------------------------------
  window.CS.ready.then(() => {
    document.querySelectorAll(".cs-problems").forEach((box) => box.remove()); // only where the address could not say clean=1
    document.querySelectorAll("[data-control]").forEach(wire);
    document.querySelectorAll("cs-fader[data-meter]").forEach((el) => {
      meters[el.dataset.meter] = { el, level: [FLOOR_DB, FLOOR_DB], peak: [FLOOR_DB, FLOOR_DB], peakAt: [0, 0] };
    });
    $("previous").addEventListener("click", () => step(-1));
    $("next").addEventListener("click", () => step(1));
    if (inJuce) connect().catch((err) => { $("trialLine").textContent = "bridge failed: " + err; });
    else fakeStart();
    requestAnimationFrame(animate);
  });
})();
