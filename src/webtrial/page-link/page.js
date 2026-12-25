/* The link page's own drawing (docs/design/web-ui-trial.md, "The link"). No control is wired here: link.js binds the
   knobs and faders by their setting=. This file only draws what the kit has no live part for, from the link's topics:
   the chain (topic chain), the sound's name (sound), the faders' meters (meters) and the scope's trace (scope); and its
   two arrows call the actions sound.previous and sound.next. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);

  // ---- the chain: the kit's cs-chain from the chain topic ---------------------------------------------------------
  function showChain(c) {
    const filled = (list) => list.filter((s) => !s.empty);
    const chipsOf = (l) => filled(l.sources).concat(filled(l.filters), [{ type: "Amp", on: true }], filled(l.effects));
    const [A, B] = c.layers, master = filled(c.master);
    const rowA = A.empty ? [] : chipsOf(A), rowB = B.empty ? null : chipsOf(B);
    const text = (chips) => chips.map((x) => x.type).join(" > ");
    const chain = $("chain");
    chain.setAttribute("a", rowA.length ? text(rowA) : "");
    if (rowB) { chain.setAttribute("b", text(rowB)); chain.removeAttribute("one-layer"); }
    else { chain.removeAttribute("b"); chain.setAttribute("one-layer", ""); }
    if (master.length) chain.setAttribute("master", text(master)); else chain.removeAttribute("master");
    chain.render();
    // the kit makes the chips in the chain's order: A, B, then the master effects
    const flags = rowA.concat(rowB || [], master);
    chain.querySelectorAll("cs-chip").forEach((chip, i) => chip.toggleAttribute("off", !!flags[i] && !flags[i].on));
  }

  // ---- the meters and the scope, drawn into the kit's parts (as page-kit's wire.js) --------------------------------
  const FLOOR_DB = -60, TOP_DB = 6;
  const dbOf = (x) => (x > 0 ? Math.max(FLOOR_DB, 20 * Math.log10(x)) : FLOOR_DB);
  const pct = (db) => (100 * (db - FLOOR_DB)) / (TOP_DB - FLOOR_DB);
  const meters = {};
  let scope = null, scopeDrawn = true, lastAt = 0;

  function onMeters(f) {
    const t = performance.now(), seconds = lastAt ? Math.min(0.1, (t - lastAt) / 1000) : 0;
    lastAt = t;
    for (const key in meters) {
      const m = meters[key];
      for (let ch = 0; ch < 2; ch++) {
        const db = dbOf(f[key][ch]);
        m.level[ch] = Math.max(db, m.level[ch] - 24 * seconds);
        if (db >= m.peak[ch]) { m.peak[ch] = db; m.peakAt[ch] = t; }
      }
    }
  }

  function drawMeter(m, t) {
    m.el.querySelectorAll(".cs-mbar").forEach((bar, ch) => {
      if (ch > 1) return;
      const fill = bar.querySelector("i") || bar.appendChild(document.createElement("i"));
      const mark = bar.querySelector("b") || bar.appendChild(document.createElement("b"));
      if (t - m.peakAt[ch] > 1000) m.peak[ch] = m.level[ch];
      fill.style.height = pct(m.level[ch]).toFixed(1) + "%";
      mark.style.bottom = pct(m.peak[ch]).toFixed(1) + "%";
      mark.style.display = m.peak[ch] > FLOOR_DB ? "" : "none";
      mark.style.background = m.peak[ch] > 0 ? "#ff6a58" : "";
    });
  }

  function drawScope() {
    if (scopeDrawn) return;
    scopeDrawn = true;
    let d = "M0 25 L240 25";
    if (scope && scope.who !== 0) {
      const n = scope.low.length, y = (v) => (25 - (v / 127) * 21).toFixed(1), parts = [];
      for (let i = 0; i < n; i++) {
        const x = ((i * 240) / (n - 1)).toFixed(1);
        parts.push((i ? "L" : "M") + x + " " + y(scope.high[i]));
        if (scope.high[i] - scope.low[i] > 4) parts.push("L" + x + " " + y(scope.low[i]));
      }
      d = parts.join(" ");
    }
    const el = $("scope"), path = el.querySelector(".cs-box path");
    el.setAttribute("path", d);
    if (path) path.setAttribute("d", d);
    $("scopeWords").textContent = !scope || scope.who === 0 ? "No note"
      : (scope.stage === 48 ? "Out" : "stage " + scope.stage) + (scope.hz > 0 ? " · " + scope.hz.toFixed(1) + " Hz" : "");
  }

  function animate() {
    const t = performance.now();
    for (const key in meters) drawMeter(meters[key], t);
    drawScope();
    requestAnimationFrame(animate);
  }

  Link.ready.then(() => {
    document.querySelectorAll(".cs-problems").forEach((box) => box.remove());
    document.querySelectorAll("cs-fader[data-meter]").forEach((el) => {
      meters[el.dataset.meter] = { el, level: [FLOOR_DB, FLOOR_DB], peak: [FLOOR_DB, FLOOR_DB], peakAt: [0, 0] };
    });
    Link.subscribe("chain", showChain);
    Link.subscribe("sound", (s) => { $("soundName").textContent = s.name + (s.edited ? " (edited)" : ""); });
    Link.subscribe("meters", onMeters);
    Link.subscribe("scope", (s) => { scope = s; scopeDrawn = false; });
    $("previous").addEventListener("click", () => Link.action("sound.previous"));
    $("next").addEventListener("click", () => Link.action("sound.next"));
    requestAnimationFrame(animate);
  });
})();
