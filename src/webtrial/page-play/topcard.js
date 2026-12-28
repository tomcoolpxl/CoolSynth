/* The top card's parts that are no setting (docs/design/web-ui-trial.md, "The Play view page"), drawn into the kit's
   own parts: the chain's chips (the chain topic's chips, as the panel's chain computes them), the faders' meters (the
   meters topic, by its rules), the scope's trace and words (scope); the sound's name with "(edited)" (sound), its
   arrows, Init and Revert (the actions sound.previous, sound.next, sound.init, sound.revert). Save is drawn, lit while
   edited, and does nothing here: its box is the app's. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);

  // ---- the chain: the kit's cs-chain from the topic's chips ---------------------------------------------------------
  /* Each chip as the synth gives it: its card ("A.G1", "A.AMP", "M.F1"), its name ("VA 1"), the mode its line adds
     ("LP24"), the join before it ("+", "FM", "" for a chevron), a missing file, its scope code and words. A slot
     switched off is not among them. The kit's chain letters them from its text: "VA 1 + VA 2 > Ladder:LP24 > Amp". */
  let chips = [], output = null, chainKey = "";
  // what the scope shows by choice, as the panel's (PlayStrip chosen, lockedCard): a chip's card, the output's, or ""
  // (the default, the layer in view's Amp)
  let chosen = "", lockedCard = "";
  const scopeEl = () => $("scope");
  const locked = () => scopeEl().hasAttribute("locked");
  const target = () => (locked() ? lockedCard : chosen);
  const chipEls = () => [...$("chain").querySelectorAll("cs-chip")]; // the kit makes them in the topic's order

  function showChain(c) {
    const text = (list) => list.map((x, i) => (i ? (x.join || ">") + " " : "") + x.name + (x.mode ? ":" + x.mode : "")).join(" ");
    const [A, B] = c.layers, a = A.empty ? [] : A.chips, b = B.empty ? null : B.chips, m = c.masterChips.slice(0, 6);
    output = c.output;
    chips = a.concat(b || [], m);
    const key = JSON.stringify([text(a), b && text(b), text(m)]);
    if (key !== chainKey) {
      chainKey = key;
      const chain = $("chain");
      chain.setAttribute("a", text(a));
      if (b) { chain.setAttribute("b", text(b)); chain.removeAttribute("one-layer"); }
      else { chain.removeAttribute("b"); chain.setAttribute("one-layer", ""); }
      if (m.length) chain.setAttribute("master", text(m)); else chain.removeAttribute("master");
      chain.render();
    }
    // the chosen stage goes with its chip; the lock on a chip that went stays, on the output (PlayStrip::showPicture)
    const here = (card) => chips.some((x) => x.card === card);
    if (chosen && chosen !== output.card && !here(chosen)) chosen = "";
    if (locked() && lockedCard !== output.card && !here(lockedCard)) { lockedCard = output.card; scopeEl().setAttribute("stage", output.stage); scopeEl().render(); }
    markChips();
    ask();
  }

  // a missing file's red dot (style.css, the chip's missing=), the ring on the chip the scope shows
  function markChips() {
    chipEls().forEach((el, i) => {
      const x = chips[i];
      if (!x) return;
      el.dataset.card = x.card;
      el.toggleAttribute("missing", !!x.missing);
      if (x.missing) el.setAttribute("hint", "Missing file: " + x.missing); else el.removeAttribute("hint");
      el.toggleAttribute("chosen", x.card === target());
    });
    scopeDrawn = false;
  }

  /* Two layers (the panel's paintChain): the picked layer's row on its plate, behind its chips from the first to the
     last (designer.css puts it 4 outside them), its letter dark; the other row's letter, links and chips at half
     strength. One layer, or an empty picked row: no plate, nothing dimmed. Each element's row is the row whose chips'
     band holds its middle; the master effects and the bracket belong to neither. Again after every drawing of the
     chain (the kit's own included) and when the picked layer changes. */
  function markRows() {
    const chain = $("chain");
    for (const old of chain.querySelectorAll(":scope > .picked-plate")) old.remove();
    for (const el of chain.querySelectorAll("[data-other-row], [data-picked-row]")) { el.removeAttribute("data-other-row"); el.removeAttribute("data-picked-row"); }
    if (chain.hasAttribute("one-layer")) return;
    const px = (v) => parseFloat(v) || 0;
    const box = (el) => ({ x: px(el.style.left), y: px(el.style.top), w: px(el.style.width) || px(el.getAttribute("width")), h: px(el.style.height) || px(el.getAttribute("height")) });
    const bands = {};
    for (const L of ["A", "B"]) {
      const own = [...chain.querySelectorAll(`:scope > cs-chip[part^="chain.${L}."]`)].map(box);
      if (own.length) bands[L] = { x: Math.min(...own.map((b) => b.x)), y: Math.min(...own.map((b) => b.y)), right: Math.max(...own.map((b) => b.x + b.w)), foot: Math.max(...own.map((b) => b.y + b.h)) };
    }
    const picked = Play.state("layer") === "B" ? "B" : "A", other = picked === "A" ? "B" : "A", band = bands[picked];
    if (!band) return;
    const plate = document.createElement("span");
    plate.className = "picked-plate";
    Object.assign(plate.style, { left: band.x + "px", top: band.y + "px", width: band.right - band.x + "px", height: band.foot - band.y + "px" });
    chain.prepend(plate);
    const rowOf = (el) => {
      if (/^chain\.master/.test(el.getAttribute("part") || "") || el.classList.contains("cs-bracket-line")) return null;
      const b = box(el), mid = b.y + b.h / 2;
      return ["A", "B"].find((L) => bands[L] ? mid >= bands[L].y && mid <= bands[L].foot : false) || null;
    };
    for (const el of chain.children) {
      if (el === plate) continue;
      const row = rowOf(el);
      if (row === other) el.setAttribute("data-other-row", "");
      else if (row === picked && el.classList.contains("cs-layer")) el.setAttribute("data-picked-row", "");
    }
  }

  // what the scope shows, asked of the engine as the panel asks it: the target's scope code, -1 the default
  let asked = null;
  function ask() {
    if (!output) return;
    const t = target(), chip = chips.find((x) => x.card === t);
    const code = t === output.card ? output.scope : chip ? chip.scope : -1, layer = Play.state("layer") || "A";
    if (asked === code + layer + locked()) return;
    asked = code + layer + locked();
    // locked: whether the padlock holds it, served back in the scope topic for the stage lens
    Link.action("scope.show", { code, layer, locked: locked() });
  }

  // a chip's click: its stage on the scope, a second the output; locked, the scope stays on its lock (chooseChip)
  function choose(card) {
    if (!card || !output) return;
    chosen = chosen === card ? output.card : card;
    markChips();
    ask();
  }
  // a click on the scope while it is not locked: the output (chooseOutput)
  function chooseOutput() {
    if (locked() || !output) return;
    chosen = output.card;
    markChips();
    ask();
  }
  // the padlock: shut or opened, as the kit's own padlock on the scope does it (the observer below follows)
  function toggleLock() {
    scopeEl().toggleAttribute("locked");
    scopeEl().render();
  }

  // ---- the meters and the scope ------------------------------------------------------------------------------------
  // the meters' rules come with the meters topic (the panel's LevelBar.h levels): the scale, the fall, the holds
  let rules = null, lastAt = 0, clipUntil = 0;
  const meters = {};
  const dbOf = (x) => (x > 0 ? 20 * Math.log10(x) : -Infinity);
  const pct = (db) => Math.max(0, Math.min(100, (100 * (db - rules.low)) / (rules.high - rules.low)));
  let scope = null, scopeDrawn = true;

  function onMeters(f) {
    rules = f.levels;
    const t = performance.now(), seconds = lastAt ? Math.min(0.1, (t - lastAt) / 1000) : 0, fall = rules.fallDbPerSecond * seconds;
    lastAt = t;
    // as the panel's LevelBar: it rises at once and falls; its peak held, then falls with it
    for (const key in meters) {
      const m = meters[key];
      for (let ch = 0; ch < 2; ch++) {
        const db = Math.max(rules.low, dbOf(f[key][ch]));
        m.level[ch] = Math.max(db, m.level[ch] - fall);
        if (db >= m.peak[ch]) { m.peak[ch] = db; m.peakAt[ch] = t; }
        else if (t - m.peakAt[ch] >= rules.peakHoldSeconds * 1000) m.peak[ch] = Math.max(rules.low, m.peak[ch] - fall);
        m.peak[ch] = Math.max(m.peak[ch], m.level[ch]);
      }
    }
    // the clip: its words in its meter's fader's value line, held (Volume's "Clip")
    if (f.clip) clipUntil = t + rules.clipHoldSeconds * 1000;
    const m = meters[rules.clipMeter];
    if (m) alarm(m.el, t < clipUntil ? rules.clipWords : "");
  }

  function alarm(fader, words) {
    if ((fader.getAttribute("data-alarm") || "") === words) return;
    if (words) fader.setAttribute("data-alarm", words); else fader.removeAttribute("data-alarm");
    if (fader.render) fader.render();
  }
  // a fader's value line while it carries data-alarm: those words, after each of the kit's renders
  function withAlarm(fader) {
    const kitRender = fader.render;
    fader.render = function () {
      kitRender.call(this);
      const words = this.getAttribute("data-alarm"), value = this.querySelector(".cs-value");
      if (words && value) value.textContent = words;
    };
  }

  /* A lettered fader drawn at its box's height (the kit has no size for it: its travel and meter window are its
     stylesheet's 91 high, its groove, ticks and cap placed in px of that). After each of the kit's renders the groove,
     its fill, the ticks and the cap are placed again in shares of the travel, from the kit's own drawing: its groove's
     inset and length and its cap's height read once from the kit's styles, each tick's and the cap's place turned into
     its share of the groove. Then data-at-box lets the page's stylesheet give the travel and the window the box's height
     (style.css, beside the lens); where it does not, they keep the kit's 91 and land where the kit put them. */
  function atBoxHeight(fader) {
    const kitRender = fader.render;
    let kit = null; // the kit's lettered drawing: its travel's height, the groove's inset at top and foot, the cap's height
    const px = (v) => parseFloat(v);
    function learn() {
      const travel = fader.querySelector(".cs-travel"), groove = travel && travel.querySelector(".cs-groove"), cap = travel && travel.querySelector(".cs-cap");
      if (!groove || !cap || typeof getComputedStyle !== "function") return null;
      const t = px(getComputedStyle(travel).height), g = getComputedStyle(groove), top = px(g.top), len = px(g.height), capH = px(getComputedStyle(cap).height);
      return [t, top, len, capH].every((v) => v > 0) ? { top, bottom: t - top - len, len, capH } : null;
    }
    fader.render = function () {
      kitRender.call(this);
      if (!kit) { kit = learn(); if (kit) this.setAttribute("data-at-box", ""); }
      if (!kit) return;
      const groove = this.querySelector(".cs-groove"), fill = groove && groove.querySelector("i"), share = (y) => (y - kit.top) / kit.len;
      const along = (s, less) => `calc(${kit.top - less}px + (100% - ${kit.top + kit.bottom}px) * ${s.toFixed(4)})`;
      if (groove) Object.assign(groove.style, { top: kit.top + "px", bottom: kit.bottom + "px", height: "auto" });
      if (fill) fill.style.height = (this.norm * 100).toFixed(2) + "%";
      this.querySelectorAll(".cs-tick").forEach((t) => { t.style.top = along(share(px(t.style.top)), 0); });
      const cap = this.querySelector(".cs-cap");
      if (cap) cap.style.top = along(share(px(cap.style.top) + kit.capH / 2), kit.capH / 2);
    };
    fader.render();
  }

  /* The faders as the old screen's (0.40.0): three options to compare, each a kit attribute set here, so the value
     picked can go into the kit's source as its rule. */
  const volumeTop = Options.declare("fadervolumetop", {
    about: "Volume's 0 dB on its fader: at the very top, or lower with the boost's travel above it (the old screen's)",
    values: { now: "0 dB at the top", old: "Room above 0 dB for the boost" }, default: "now", see: { boost: "6" },
  });
  const volumeFill = Options.declare("fadervolumefill", {
    about: "Volume's track: as now, or filled under its cap as the layer faders (amber past 0 dB)",
    values: { now: "As now", old: "Filled under the cap" }, default: "now", see: { boost: "6" },
  });
  const idleMeter = Options.declare("faderidlemeter", {
    about: "An unused fader (layer B with no layer, FX Mix with no master effect): all of it greyed, or its meter kept dark",
    values: { now: "All greyed", old: "Meter kept dark" }, default: "now", see: { sound: "2" },
  });
  // Volume's boost travel past 0 dB, a share of the fader's own: the synth's InterfaceModel::masterBoostTravel (not
  // served yet); the boost's range (0 to 12 dB) is the setting masterBoost's, from the synth
  const BOOST_SHARE = 0.25, BOOST = "masterBoost";

  /* fadervolumetop=old: Volume's travel the master volume to 0 dB, then its boost (the old panel's PlayStrip volume
     travel). The kit draws it (over-share); here the drag, the wheel and a double-click move both settings, one
     gesture, and the boost's value comes back from the synth. */
  function withBoost(fader) {
    fader.setAttribute("over-share", String(BOOST_SHARE));
    fader.setAttribute("over-setting", BOOST);
    let down = false;
    const linkMove = fader.move; // link.js's: the master's place sent
    fader.move = (n) => {
      const t = Math.max(0, Math.min(1, n)) * (1 + BOOST_SHARE), over = Math.max(0, Math.min(1, (t - 1) / BOOST_SHARE));
      const e = Link.get(BOOST);
      fader._over = over;
      if (!e || Math.abs((e.norm || 0) - over) > 1e-6) Link.set(BOOST, over);
      linkMove(Math.min(1, t));
    };
    const release = () => { if (!down) return; down = false; Link.end(BOOST); };
    fader.addEventListener("pointerdown", (ev) => { if (ev.button === 0 && !down) { down = true; Link.begin(BOOST); } });
    for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) fader.addEventListener(type, release);
    fader.addEventListener("dblclick", () => { fader._over = 0; Link.reset(BOOST); fader.render(); });
    Link.on(BOOST, (e) => { if (!down) { fader._over = e.norm || 0; fader.render(); } });
  }

  function drawMeter(m) {
    if (!rules) return;
    m.el.querySelectorAll(".cs-mbar").forEach((bar, ch) => {
      if (ch > 1) return;
      const fill = bar.querySelector("i") || bar.appendChild(document.createElement("i"));
      const mark = bar.querySelector("b") || bar.appendChild(document.createElement("b"));
      fill.style.height = pct(m.level[ch]).toFixed(1) + "%";
      mark.style.bottom = pct(m.peak[ch]).toFixed(1) + "%";
      mark.style.display = m.peak[ch] > rules.low ? "" : "none";
    });
  }

  // the scope's words for what the engine shows: the chip's whose scope code it is, or the output's
  const wordsOf = (stage) => (output && stage === output.scope ? output.stage : (chips.find((x) => x.scope === stage) || {}).stage || "");

  /* The trace drawn in its box's own size, in its CSS px (client sizes, not scaled by the page's zoom), so it draws at
     any size the page gives the scope: the window's peak to 21/25 of the
     half height, as before; the kit's 240 by 50 where nothing is laid out yet. */
  const SCOPE_BOX = { w: 240, h: 50 }, PEAK = 21 / 25;
  function drawScope() {
    if (scopeDrawn) return;
    scopeDrawn = true;
    const svg = scopeEl().querySelector(".cs-box svg"), w = (svg && svg.clientWidth) || SCOPE_BOX.w, h = (svg && svg.clientHeight) || SCOPE_BOX.h, mid = h / 2;
    let d = `M0 ${mid} L${w} ${mid}`;
    if (scope && scope.who !== 0) {
      const n = scope.low.length, y = (v) => (mid - (v / 127) * mid * PEAK).toFixed(1), parts = [];
      for (let i = 0; i < n; i++) {
        const x = ((i * w) / (n - 1)).toFixed(1);
        parts.push((i ? "L" : "M") + x + " " + y(scope.high[i]));
        if (scope.high[i] - scope.low[i] > 4) parts.push("L" + x + " " + y(scope.low[i]));
      }
      d = parts.join(" ");
    }
    const el = scopeEl();
    el.setAttribute("path", d);
    // the trace in the colour of the chip it shows (the kit's chip hue on the well); the output and the default the
    // scope's own light trace. Unlocked, "Locked to ..." takes the words of what it shows when the padlock shuts
    const i = chips.findIndex((x) => x.card === target()), chipEl = i >= 0 ? chipEls()[i] : null;
    const hue = chipEl ? chipEl.style.getPropertyValue("--cs-hue") : "";
    const words = scope ? wordsOf(scope.stage) : "";
    const again = (el.getAttribute("hue") || "") !== hue || (!locked() && words && el.getAttribute("stage") !== words);
    if (hue) el.setAttribute("hue", hue); else el.removeAttribute("hue");
    if (!locked() && words) el.setAttribute("stage", words);
    if (again) el.render();
    const path = el.querySelector(".cs-box path"), drawnIn = el.querySelector(".cs-box svg");
    if (drawnIn) drawnIn.setAttribute("viewBox", `0 0 ${w} ${h}`); // the kit's render sets its own 240 by 50
    if (path) path.setAttribute("d", d);
    $("scopeWords").textContent = scope ? scope.words || "" : ""; // the panel's own words (PlayStrip::scopeWords)
  }

  function animate() {
    for (const key in meters) drawMeter(meters[key]);
    drawScope();
    requestAnimationFrame(animate);
  }

  Link.ready.then(() => {
    document.querySelectorAll("cs-fader[data-meter]").forEach((el) => {
      meters[el.dataset.meter] = { el, level: [-Infinity, -Infinity], peak: [-Infinity, -Infinity], peakAt: [0, 0] };
      withAlarm(el);
      if (idleMeter === "old") el.setAttribute("idle-meter", "kept");
      if (el.hasAttribute("boost")) {
        if (volumeFill === "old") el.setAttribute("boost", "over");
        if (volumeTop === "old") withBoost(el);
      }
      if (el.getAttribute("variant") === "lettered") atBoxHeight(el);
    });
    // the picked row's plate after every drawing of the chain (the kit's copy is not edited)
    const chainEl = $("chain");
    if (chainEl.render && !chainEl._marksRows) {
      const kitRender = chainEl.render;
      chainEl._marksRows = true;
      chainEl.render = function () { kitRender.apply(this, arguments); markRows(); };
    }
    Play.onState("layer", markRows);
    Link.subscribe("chain", showChain);
    Link.subscribe("meters", onMeters);
    Link.subscribe("scope", (s) => { scope = s; scopeDrawn = false; });
    $("chain").addEventListener("click", (ev) => {
      const el = ev.target.closest && ev.target.closest("cs-chip");
      if (el) choose(el.dataset.card);
    });
    // the padlock's own click stops at it
    scopeEl().addEventListener("click", chooseOutput);
    // the padlock (the kit's) shut: it pins what it shows; nothing chosen pins the layer in view's Amp, or the output
    // while the default follows the tail (lockScope)
    new MutationObserver(() => {
      if (locked()) {
        const tail = !chosen && scope && output && scope.stage === output.scope && scope.who !== 0;
        lockedCard = chosen || (tail ? output.card : (Play.state("layer") || "A") + ".AMP");
      }
      markChips();
      ask();
    }).observe(scopeEl(), { attributes: true, attributeFilter: ["locked"] });
    Play.onState("layer", () => ask());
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

  /* For the stage lens (lens.js), which chooses as the chain and the scope do: choose(card) a stage
     (a chip's click), chooseOutput() (the scope's click), toggleLock() (the padlock); locked(), target() the card the
     scope is on by choice ("" the default); chip(card) the chain topic's chip (its missing file); redrawChain() the
     chain drawn again in its own width (after its row was hidden), its chips marked again. */
  window.TopCard = {
    choose, chooseOutput, toggleLock, locked: () => locked(), target: () => target(), chip: (card) => chips.find((x) => x.card === card) || null,
    redrawChain: () => { $("chain").render(); markChips(); },
  };
})();
