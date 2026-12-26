/* The top card's parts that are no setting (docs/design/web-ui-trial.md, "The Play view page"), as page-link's
   page.js draws them: the chain (topic chain, a slot switched off greyed), the faders' meters (meters) and the scope's
   trace and words (scope), drawn into the kit's own parts; the sound's name with "(edited)" (sound), its arrows, Init and Revert
   (the actions sound.previous, sound.next, sound.init, sound.revert). Save is drawn, lit while edited, and does nothing
   here: its box is the app's. */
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
    const flags = rowA.concat(rowB || [], master); // the kit makes the chips in this order
    chain.querySelectorAll("cs-chip").forEach((chip, i) => chip.toggleAttribute("off", !!flags[i] && !flags[i].on));
  }

  // ---- the meters and the scope ------------------------------------------------------------------------------------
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
    $("scopeWords").textContent = scope ? scope.words || "" : ""; // the panel's own words (PlayStrip::scopeWords)
  }

  function animate() {
    const t = performance.now();
    for (const key in meters) drawMeter(meters[key], t);
    drawScope();
    requestAnimationFrame(animate);
  }

  Link.ready.then(() => {
    document.querySelectorAll("cs-fader[data-meter]").forEach((el) => {
      meters[el.dataset.meter] = { el, level: [FLOOR_DB, FLOOR_DB], peak: [FLOOR_DB, FLOOR_DB], peakAt: [0, 0] };
    });
    Link.subscribe("chain", showChain);
    Link.subscribe("meters", onMeters);
    Link.subscribe("scope", (s) => { scope = s; scopeDrawn = false; });
    Link.subscribe("sound", (s) => {
      // the name alone is shortened where it is too long; "(edited)" after it stays whole (the panel's shownName, D656)
      $("soundName").querySelector("b").textContent = s.name;
      $("soundName").querySelector(".edited").textContent = s.edited ? " (edited)" : "";
      $("revert").toggleAttribute("dim", !s.edited);
      $("save").toggleAttribute("dim", !s.edited);
    });
    $("previous").addEventListener("click", () => Link.action("sound.previous"));
    $("next").addEventListener("click", () => Link.action("sound.next"));
    $("init").addEventListener("click", () => Link.action("sound.init"));
    $("revert").addEventListener("click", () => Link.action("sound.revert"));
    requestAnimationFrame(animate);
  });

  // the Init, Save and Revert group beside the sound's name: CSS only, on the group (style.css, .sound-buttons)
  Options.declare("savebuttons", {
    about: "The Init, Save and Revert buttons beside the sound's name",
    values: { light: "Light raised buttons, as today", dark: "One dark joined block, as the name's box beside it" },
    default: "light",
  });
})();
