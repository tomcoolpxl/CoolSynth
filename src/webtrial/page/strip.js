/* The strip as a web page (docs/design/web-ui-trial.md). Inside CoolSynth (WebView2) it talks through JUCE's own
   frontend library, juce/index.js, copied from JUCE's juce_gui_extra; in a plain browser, with no JUCE behind it, it
   runs on made-up data so the page can be looked at alone. No framework, no build step. */
(function () {
  "use strict";

  const inJuce = typeof window.__JUCE__ !== "undefined"
    && window.__JUCE__.initialisationData !== undefined
    && typeof window.__JUCE__.postMessage === "function";

  const FADERS = [
    { name: "faderA", cap: "A", meter: "a" },
    { name: "faderB", cap: "B", meter: "b" },
    { name: "faderFx", cap: "Fx", meter: "fx" },
    { name: "volume", cap: "Vol", meter: "out" },
  ];
  const KNOBS = [
    { name: "brightness", label: "Brightness" },
    { name: "space", label: "Space" },
    { name: "glide", label: "Glide" },
    { name: "pan", label: "Pan" },
  ];
  const DRAG_PIXELS = 180, FINE_DRAG_PIXELS = 800; // the panel's knob (Knob.h)

  // ---- the controls' state --------------------------------------------------------------------------------------
  const controls = {}; // name -> { norm, text, table, def, dragging, view: { draw() } }
  for (const c of FADERS.concat(KNOBS))
    controls[c.name] = { name: c.name, norm: 0.5, text: "", table: null, def: 0.5, dragging: false, sentAt: 0 };

  // the panel's 0-to-1 travel to the parameter's own value, from C++'s table of its curve
  function toScaled(control, norm) {
    const t = control.table;
    if (!t) return norm;
    const x = Math.min(1, Math.max(0, norm)) * (t.length - 1);
    const i = Math.min(t.length - 2, Math.floor(x));
    return t[i] + (t[i + 1] - t[i]) * (x - i);
  }

  // ---- the bridge: JUCE's or a pretend one -----------------------------------------------------------------------
  let juce = null;           // JUCE's module, inside CoolSynth
  const sliders = {};        // name -> JUCE's SliderState
  const native = {};         // name -> function
  const stats = { frames: 0, draws: 0, rtt: [] };

  function sendValue(control) {
    control.sentAt = performance.now();
    if (!juce) {
      control.text = fakeText(control);
      control.view.draw();
      return;
    }
    const s = sliders[control.name];
    const p = s.properties;
    const scaled = toScaled(control, control.norm);
    // JUCE's slider takes its own 0-to-1, its range's start, end and skew; ours is the parameter's real curve
    const relayNorm = Math.pow(Math.min(1, Math.max(0, (scaled - p.start) / (p.end - p.start))), p.skew);
    s.setNormalisedValue(relayNorm);
  }

  function dragStarted(control) { if (juce) sliders[control.name].sliderDragStarted(); }
  function dragEnded(control) { if (juce) sliders[control.name].sliderDragEnded(); }
  function resetControl(control) {
    if (juce) { control.sentAt = performance.now(); native.resetParam(control.name); return; }
    control.norm = control.def;
    sendValue(control);
  }

  function onParam(e) {
    const control = controls[e.name];
    if (!control) return;
    if (control.sentAt) { // the page's move back as the parameter's change: the round trip
      stats.rtt.push(performance.now() - control.sentAt);
      control.sentAt = 0;
    }
    control.text = e.text;
    if (!control.dragging) control.norm = e.norm;
    control.view.draw();
  }

  function onTables(e) {
    for (const name in e) {
      if (!controls[name]) continue;
      controls[name].table = e[name].scaled;
      controls[name].def = e[name].def;
    }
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
      framesPerSecond: +(stats.frames / 2).toFixed(1),
      drawsPerSecond: +(stats.draws / 2).toFixed(1),
      dragRoundTripMs: { count: rtt.length, median: pick(0.5), p95: pick(0.95), max: rtt.length ? +rtt[rtt.length - 1].toFixed(2) : null },
    };
    document.getElementById("trialLine").textContent = (juce ? "live" : "no synth: made-up data")
      + " · " + line.framesPerSecond + " frames/s in · " + line.drawsPerSecond + " draws/s"
      + (rtt.length ? " · drag round trip median " + line.dragRoundTripMs.median + " ms, p95 " + line.dragRoundTripMs.p95 + " ms" : "");
    if (juce) native.report(line);
    stats.frames = 0; stats.draws = 0; stats.rtt = [];
  }

  // ---- made-up data, with no synth behind the page ---------------------------------------------------------------
  const FAKE_SOUNDS = ["Basic Saw", "Quill Tines", "Acid", "Juno Pad", "Deep Field"];
  let fakeSound = 0;
  function fakeText(control) {
    if (control.name === "pan") return (control.norm * 2 - 1).toFixed(2);
    if (control.name === "glide") return (control.norm * 2000).toFixed(1) + " ms";
    if (FADERS.some((f) => f.name === control.name)) return (control.norm <= 0 ? "-inf" : (40 * Math.log10(control.norm * 1.25)).toFixed(1)) + " dB";
    return Math.round(control.norm * 200 - 100) + " %";
  }
  function fakeStart() {
    for (const name in controls) {
      const c = controls[name];
      c.norm = c.def = name === "pan" || name === "brightness" || name === "space" ? 0.5 : 0.8;
      c.text = fakeText(c);
    }
    showStrip({
      name: FAKE_SOUNDS[0], edited: false,
      rows: [{ letter: "A", chips: [{ name: "VA", group: "source", on: true }, { name: "Ladder", group: "filter", on: true },
                                    { name: "Amp", group: "amp", on: true }, { name: "Chorus", group: "effect", on: true }] }],
      master: [{ name: "Reverb", group: "effect", on: true }],
    });
    const t0 = performance.now();
    setInterval(() => {
      const t = (performance.now() - t0) / 1000;
      const env = 0.5 + 0.5 * Math.sin(t * 2.1);
      const low = [], high = [];
      for (let c = 0; c < 192; c++) {
        const v = Math.round(127 * Math.sin((c / 192) * 4 * Math.PI + t * 0.5));
        low.push(v - 4); high.push(v + 4);
      }
      onFrame({
        a: [0.6 * env, 0.55 * env], b: [0, 0], fx: [0.2 * env, 0.25 * env],
        out: [0.7 * env, 0.65 * env], clip: false, low: low, high: high, who: 1, stage: 6, hz: 220,
      });
    }, 1000 / 60);
  }

  // ---- the chain -------------------------------------------------------------------------------------------------
  function el(tag, cls, text) {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  }

  function showStrip(s) {
    document.getElementById("soundName").textContent = s.name + (s.edited ? " (edited)" : "");
    const chain = document.getElementById("chain");
    chain.textContent = "";
    s.rows.forEach((row, r) => {
      const line = el("div", "row");
      line.appendChild(el("div", "letter", row.letter));
      row.chips.forEach((chip, i) => {
        if (i > 0) line.appendChild(el("div", "chevron", "\u203A"));
        line.appendChild(el("div", "tile " + chip.group + (chip.on ? "" : " off"), chip.name));
      });
      if (r === 0 && s.master.length) { // the master effects after a mark, on the first row
        line.appendChild(el("div", "master-mark"));
        s.master.forEach((chip) => line.appendChild(el("div", "tile " + chip.group + (chip.on ? "" : " off"), chip.name)));
      }
      chain.appendChild(line);
    });
  }

  // ---- the faders and their meters -------------------------------------------------------------------------------
  const meters = {}; // meter key -> { level: [l, r] dB, peak: [l, r] dB, peakAt: [t, t] }
  const FLOOR_DB = -60, TOP_DB = 6;
  const dbOf = (x) => (x > 0 ? Math.max(FLOOR_DB, 20 * Math.log10(x)) : FLOOR_DB);

  function buildFaders() {
    const plate = document.getElementById("faders");
    for (const f of FADERS) {
      const control = controls[f.name];
      const box = el("div", "fader");
      const travel = el("div", "travel");
      travel.appendChild(el("div", "groove"));
      const cap = el("div", "cap", f.cap);
      travel.appendChild(cap);
      const meter = el("canvas");
      meter.width = 44; meter.height = 200;
      const value = el("div", "value");
      box.append(travel, meter, value);
      plate.appendChild(box);
      meters[f.meter] = { canvas: meter, level: [FLOOR_DB, FLOOR_DB], peak: [FLOOR_DB, FLOOR_DB], peakAt: [0, 0], fill: f.meter === "out" ? "--volumeFill" : "--meterFill" };
      control.view = {
        draw() {
          const h = travel.clientHeight - 8;
          cap.style.top = (4 + (1 - control.norm) * h) + "px";
          value.textContent = control.text;
        },
      };
      dragOn(box, control);
    }
  }

  function drawMeter(m, now) {
    const c = m.canvas, g = c.getContext("2d"), css = getComputedStyle(document.documentElement);
    const h = c.height, w = c.width / 2;
    g.clearRect(0, 0, c.width, h);
    for (let ch = 0; ch < 2; ch++) {
      const y = (db) => h * (1 - (db - FLOOR_DB) / (TOP_DB - FLOOR_DB));
      g.fillStyle = css.getPropertyValue("--meterTrack");
      g.fillRect(ch * w + 4, 0, w - 8, h);
      g.fillStyle = css.getPropertyValue(m.fill);
      g.fillRect(ch * w + 4, y(m.level[ch]), w - 8, h - y(m.level[ch]));
      if (now - m.peakAt[ch] > 1000) m.peak[ch] = m.level[ch];
      g.fillStyle = m.peak[ch] > 0 ? css.getPropertyValue("--alarmOnDark") : css.getPropertyValue("--meterAmber");
      g.fillRect(ch * w + 4, y(m.peak[ch]) - 1, w - 8, 3);
    }
  }

  // ---- the knobs -------------------------------------------------------------------------------------------------
  const NS = "http://www.w3.org/2000/svg";
  function arc(norm) { // a ring from 7:30 to 4:30, 270 degrees
    const a0 = 0.75 * Math.PI, a1 = a0 + 1.5 * Math.PI * norm, r = 11, cx = 13, cy = 13;
    const p = (a) => (cx + r * Math.cos(a)).toFixed(2) + " " + (cy + r * Math.sin(a)).toFixed(2);
    return "M " + p(a0) + " A " + r + " " + r + " 0 " + (a1 - a0 > Math.PI ? 1 : 0) + " 1 " + p(a1);
  }

  function buildKnobs() {
    const row = document.getElementById("knobs");
    for (const k of KNOBS) {
      const control = controls[k.name];
      const box = el("div", "knob");
      const svg = document.createElementNS(NS, "svg");
      svg.setAttribute("viewBox", "0 0 26 26");
      const ring = document.createElementNS(NS, "path");
      ring.setAttribute("class", "ring");
      ring.setAttribute("d", arc(1));
      const band = document.createElementNS(NS, "path");
      band.setAttribute("class", "band");
      const cap = document.createElementNS(NS, "circle");
      cap.setAttribute("class", "cap");
      cap.setAttribute("cx", 13); cap.setAttribute("cy", 13); cap.setAttribute("r", 7.5);
      const pointer = document.createElementNS(NS, "line");
      pointer.setAttribute("class", "pointer");
      svg.append(ring, band, cap, pointer);
      const words = el("div");
      const value = el("div", "value");
      words.append(el("div", "name", k.label), value);
      box.append(svg, words);
      row.appendChild(box);
      control.view = {
        draw() {
          band.setAttribute("d", control.norm > 0.001 ? arc(control.norm) : "");
          const a = 0.75 * Math.PI + 1.5 * Math.PI * control.norm;
          pointer.setAttribute("x1", 13 + 2 * Math.cos(a)); pointer.setAttribute("y1", 13 + 2 * Math.sin(a));
          pointer.setAttribute("x2", 13 + 6.5 * Math.cos(a)); pointer.setAttribute("y2", 13 + 6.5 * Math.sin(a));
          value.textContent = control.text;
        },
      };
      dragOn(box, control);
    }
  }

  // drag up and down as the panel's knob: 180 px the whole travel, 800 with Shift; double-click: its default
  function dragOn(target, control) {
    let lastY = 0;
    target.addEventListener("pointerdown", (e) => {
      if (e.button !== 0) return;
      target.setPointerCapture(e.pointerId);
      lastY = e.clientY;
      control.dragging = true;
      dragStarted(control);
    });
    target.addEventListener("pointermove", (e) => {
      if (!control.dragging) return;
      const dy = lastY - e.clientY;
      lastY = e.clientY;
      if (dy === 0) return;
      control.norm = Math.min(1, Math.max(0, control.norm + dy / (e.shiftKey ? FINE_DRAG_PIXELS : DRAG_PIXELS)));
      control.view.draw();
      sendValue(control);
    });
    const end = (e) => {
      if (!control.dragging) return;
      control.dragging = false;
      target.releasePointerCapture(e.pointerId);
      dragEnded(control);
    };
    target.addEventListener("pointerup", end);
    target.addEventListener("pointercancel", end);
    target.addEventListener("dblclick", () => resetControl(control));
  }

  // ---- the scope and the frames ----------------------------------------------------------------------------------
  let frame = null, lastFrameAt = 0;
  function onFrame(f) {
    stats.frames++;
    frame = f;
    const now = performance.now();
    const seconds = lastFrameAt ? Math.min(0.1, (now - lastFrameAt) / 1000) : 0;
    lastFrameAt = now;
    for (const key of ["a", "b", "fx", "out"]) {
      const m = meters[key];
      for (let ch = 0; ch < 2; ch++) {
        const db = dbOf(f[key][ch]);
        // falls at 24 dB a second, as a meter does; rises at once
        m.level[ch] = Math.max(db, m.level[ch] - 24 * seconds);
        if (db >= m.peak[ch]) { m.peak[ch] = db; m.peakAt[ch] = now; }
      }
    }
  }

  function drawScope() {
    const c = document.getElementById("scope"), g = c.getContext("2d");
    const css = getComputedStyle(document.documentElement);
    g.clearRect(0, 0, c.width, c.height);
    const mid = c.height / 2, swing = c.height * 0.42;
    g.strokeStyle = css.getPropertyValue("--scopeTrace");
    g.lineWidth = 2;
    g.beginPath();
    if (!frame || frame.who === 0) {
      g.moveTo(0, mid); g.lineTo(c.width, mid);
    } else {
      const n = frame.low.length, dx = c.width / n;
      for (let i = 0; i < n; i++) {
        const x = i * dx;
        const yLow = mid - (frame.low[i] / 127) * swing, yHigh = mid - (frame.high[i] / 127) * swing;
        if (i === 0) g.moveTo(x, yHigh); else g.lineTo(x, yHigh);
        if (yLow - yHigh > 2) g.lineTo(x, yLow);
      }
    }
    g.stroke();
    document.getElementById("scopeWords").textContent = !frame || frame.who === 0 ? "No note"
      : (frame.stage === 48 ? "Out" : "stage " + frame.stage) + (frame.hz > 0 ? " · " + frame.hz.toFixed(1) + " Hz" : "");
  }

  function animate() {
    stats.draws++;
    const now = performance.now();
    for (const key in meters) drawMeter(meters[key], now);
    drawScope();
    requestAnimationFrame(animate);
  }

  // ---- start -----------------------------------------------------------------------------------------------------
  function start() {
    buildFaders();
    buildKnobs();
    document.getElementById("previous").addEventListener("click", () => step(-1));
    document.getElementById("next").addEventListener("click", () => step(1));
    if (inJuce) {
      connect().catch((err) => { document.getElementById("trialLine").textContent = "bridge failed: " + err; });
    } else {
      fakeStart();
      setInterval(report, 2000);
    }
    for (const name in controls) controls[name].view.draw();
    requestAnimationFrame(animate);
    window.addEventListener("resize", () => { for (const name in controls) controls[name].view.draw(); });
  }

  function step(direction) {
    if (juce) { native.stepSound(direction); return; }
    fakeSound = (fakeSound + direction + FAKE_SOUNDS.length) % FAKE_SOUNDS.length;
    document.getElementById("soundName").textContent = FAKE_SOUNDS[fakeSound];
  }

  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", start);
  else start();
})();
