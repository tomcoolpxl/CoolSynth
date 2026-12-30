/* The top card's parts that are no setting (docs/design/screen.md, "The Play view page"), drawn into the kit's
   own parts: the chain's chips (the chain topic's chips, as the panel's chain computes them), the faders' meters (the
   meters topic, by its rules), the scope's trace and words (scope); the sound's name with "(edited)" (sound), its
   arrows, Init and Revert (the actions sound.previous, sound.next, sound.init, sound.revert). Save is drawn, lit while
   edited, and does nothing here: its box is the app's. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);

  // ---- the chain: the kit's cs-chain from the topic's chips ---------------------------------------------------------
  /* Each chip as the synth gives it: its card ("A.G1", "A.AMP", "M.F1"), its name ("VA 1"), the mode its line adds
     ("LP24"), the join before it ("+", "FM", "" for a chevron), a missing file, quiet (its part silent while notes
     play, the chip dimmed), its scope code and words. A slot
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

  // a chip's hint after its name: what a click on it does now (choose: a stage on the scope, again the output; locked
  // the padlock holds the scope)
  function clickWords(card) {
    if (locked()) return " \u00B7 the scope is locked: the padlock lets it go";
    return card === target() ? " \u00B7 click: back to the output on the scope"
      : " \u00B7 click: show this stage on the scope \u00B7 click again: back to the output";
  }
  // a missing file's red dot (style.css, the chip's missing=), the ring on the chip the scope shows
  function markChips() {
    chipEls().forEach((el, i) => {
      const x = chips[i];
      if (!x) return;
      el.dataset.card = x.card;
      el.toggleAttribute("missing", !!x.missing);
      el.toggleAttribute("quiet", !!x.quiet); // its part silent while notes play (the kit's quiet chip)
      // what a click does, plainly (the stage lens's chips say the same, lens.js)
      el.setAttribute("hint", x.missing ? "Missing file: " + x.missing : (el.label || x.card) + clickWords(x.card));
      el.toggleAttribute("chosen", x.card === target());
    });
    scopeDrawn = false;
    Frame.ask(drawScope);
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
  let rules = null, lastAt = 0, eventAt = 0, gap = 0, clipUntil = 0, resting = true;
  const meters = {};
  const dbOf = (x) => (x > 0 ? 20 * Math.log10(x) : -Infinity);
  const pct = (db) => Math.max(0, Math.min(100, (100 * (db - rules.low)) / (rules.high - rules.low)));
  let scope = null, scopeDrawn = true;

  /* Each event moves the meters by the time since the last move (stepMeters) and they are drawn in the next frame,
     each bar only where it changed: an event equal to the last one at rest writes nothing and asks for no frame. While
     they still fall, hold a peak or show the clip, and no event comes when the next was due (the time between the last
     two), a frame moves them as that event would have (followMeters), so they come to rest without the synth sending
     its silence. */
  function onMeters(f) {
    rules = f.levels;
    const t = performance.now();
    gap = eventAt ? t - eventAt : 0;
    eventAt = t;
    // the first event after a rest (the synth sends nothing while the levels stand): its level set as it is, no fall
    // for the time the meters stood
    if (resting) lastAt = t;
    for (const key in meters) {
      const m = meters[key];
      for (let ch = 0; ch < 2; ch++) {
        if (resting && m.input[ch] >= m.peak[ch]) m.peakAt[ch] = t; // at rest the level held its peak until now
        m.input[ch] = Math.max(rules.low, dbOf(f[key][ch]));
      }
    }
    // the clip: its words in its meter's fader's value line, held (Volume's "Clip")
    if (f.clip) clipUntil = t + rules.clipHoldSeconds * 1000;
    limitDb = f.limit || 0;
    stepMeters(t);
  }

  // as the panel's LevelBar: it rises at once and falls; its peak held, then falls with it
  function stepMeters(t) {
    const seconds = lastAt ? Math.min(0.1, (t - lastAt) / 1000) : 0, fall = rules.fallDbPerSecond * seconds;
    lastAt = t;
    let rests = t >= clipUntil, moved = false;
    for (const key in meters) {
      const m = meters[key];
      for (let ch = 0; ch < 2; ch++) {
        const db = m.input[ch], was = m.level[ch] + "/" + m.peak[ch];
        m.level[ch] = Math.max(db, m.level[ch] - fall);
        if (db >= m.peak[ch]) { m.peak[ch] = db; m.peakAt[ch] = t; }
        else if (t - m.peakAt[ch] >= rules.peakHoldSeconds * 1000) m.peak[ch] = Math.max(rules.low, m.peak[ch] - fall);
        m.peak[ch] = Math.max(m.peak[ch], m.level[ch]);
        if (m.level[ch] > db || m.peak[ch] > m.level[ch]) rests = false;
        if (was !== m.level[ch] + "/" + m.peak[ch]) moved = true;
      }
    }
    const m = meters[rules.clipMeter];
    if (m) alarm(m.el, ...alarmWords(t));
    if (moved) Frame.ask(drawMeters);
    resting = rests;
    if (!resting) Frame.ask(followMeters);
  }
  function followMeters() {
    if (resting) return;
    const t = performance.now();
    if (t - eventAt >= gap && t - lastAt >= gap) stepMeters(t); else Frame.ask(followMeters);
  }
  function drawMeters() { for (const key in meters) drawMeter(meters[key]); }

  // kind: "clip" or "limit", for the words' colour (style.css: the looks' alarm and meterOver)
  function alarm(fader, words, kind) {
    if ((fader.getAttribute("data-alarm") || "") === words) return;
    if (words) {
      fader.setAttribute("data-alarm", words);
      fader.setAttribute("data-alarm-kind", kind);
    } else {
      fader.removeAttribute("data-alarm");
      fader.removeAttribute("data-alarm-kind");
    }
    if (fader.render) fader.render();
  }
  // a fader's value line while it carries data-alarm: those words, after each of the kit's renders; its hint then says
  // what holds the level and what to do (D696)
  function withAlarm(fader) {
    const kitRender = fader.render;
    fader.render = function () {
      kitRender.call(this);
      const words = this.getAttribute("data-alarm"), value = this.querySelector(".cs-value");
      if (words && value) value.textContent = words;
    };
    const kitHint = fader.hintText;
    if (kitHint) fader.hintText = function () {
      const words = this.getAttribute("data-alarm");
      return kitHint.call(this) + (words && rules ? " \u00B7 " + words + ": " + rules.limitHint : "");
    };
  }
  // the clip held, else the limiter's reduction while it works ("Limit -6 dB", whole dB, from half a dB)
  let limitDb = 0;
  function alarmWords(t) {
    if (t < clipUntil) return [rules.clipWords, "clip"];
    if (limitDb >= rules.limitFromDb) return [rules.limitWords + " \u2212" + Math.max(1, Math.round(limitDb)) + " dB", "limit"];
    return ["", ""];
  }

  // the bars' fill and peak mark, found again only when a render of the kit made the fader's drawing anew (m.bars),
  // each written only when it changed
  function drawMeter(m) {
    if (!m.bars) wireMeter(m);
    if (!rules) return;
    if (!m.bars) m.bars = [...m.el.querySelectorAll(".cs-mbar")].slice(0, 2).map((bar) => ({
      fill: bar.querySelector("i") || bar.appendChild(document.createElement("i")),
      mark: bar.querySelector("b") || bar.appendChild(document.createElement("b")), shown: [] }));
    m.bars.forEach((bar, ch) => {
      const now = [pct(m.level[ch]).toFixed(1) + "%", pct(m.peak[ch]).toFixed(1) + "%", m.peak[ch] > rules.low ? "" : "none"];
      if (now[0] !== bar.shown[0]) bar.fill.style.height = now[0];
      if (now[1] !== bar.shown[1]) bar.mark.style.bottom = now[1];
      if (now[2] !== bar.shown[2]) bar.mark.style.display = now[2];
      bar.shown = now;
    });
    // under the pointer, its words follow the level (not while the fader is held: its drag says its own)
    if (m.hover && m.win && !m.el.matches(":active")) {
      const words = meterWords(m);
      if (m.win.getAttribute("hint") !== words) {
        m.win.setAttribute("hint", words);
        const line = document.querySelector("cs-hint");
        if (line && line.say) line.say(words);
      }
    }
  }

  /* The meter's own words, the old panel's (PlayStrip's meter, WP11): its name, the louder side's level as the bars
     show it ("-6.0 dB peak", "-inf dB" at the floor), over 0 dB on a layer's or the effects' meter (Volume's says Clip
     in its value line), then what a drag there moves: "Layer A meter: -6.0 dB peak · drag: Layer A fader". */
  const METER_NAMES = { a: "Layer A meter", b: "Layer B meter", fx: "Effects meter", out: "Out" };
  function peakWords(m) {
    const db = Math.max(m.level[0], m.level[1]);
    return !rules || !(db > rules.low) ? "-inf dB" : (db > 0 ? "+" : "") + db.toFixed(1) + " dB peak";
  }
  const overWords = (m) => (rules && m.key !== rules.clipMeter && Math.max(m.peak[0], m.peak[1]) > 0 ? ", over 0 dB" : "");
  const alarmHint = (m) => (m.el.getAttribute("data-alarm") && rules ? " \u00B7 " + m.el.getAttribute("data-alarm") + ": " + rules.limitHint : "");
  const meterWords = (m) => (METER_NAMES[m.key] || m.key) + ": " + peakWords(m) + overWords(m) + alarmHint(m) + " \u00B7 drag: " + (m.el.getAttribute("name") || "the") + " fader";
  // the bars' window as a part of its own (meter.layerA ... meter.volume), made again with a render of the kit
  function wireMeter(m) {
    const win = m.el.querySelector(".cs-window");
    if (!win || win === m.win) return;
    m.win = win;
    m.hover = false;
    const part = m.el.getAttribute("part");
    if (part) win.setAttribute("part", part.replace(/^fader\./, "meter."));
    win.setAttribute("aria-label", METER_NAMES[m.key] || m.key);
    win.csValue = () => peakWords(m) + overWords(m);
    win.addEventListener("pointerover", () => { m.hover = true; win.setAttribute("hint", meterWords(m)); });
    win.addEventListener("pointerleave", () => { m.hover = false; });
  }

  // the scope's words for what the engine shows: the chip's whose scope code it is, or the output's
  const wordsOf = (stage) => (output && stage === output.scope ? output.stage : (chips.find((x) => x.scope === stage) || {}).stage || "");

  /* The trace drawn in its box's own size, in its CSS px (client sizes, not scaled by the page's zoom), so it draws at
     any size the page gives the scope: the window's peak to 21/25 of the
     half height, as before; the kit's 240 by 50 where nothing is laid out yet. */
  const SCOPE_BOX = { w: 240, h: 50 }, PEAK = 21 / 25;
  /* Its size as the ResizeObserver last measured the kit's svg (watched again when a render of the kit makes it anew),
     so a drawing reads no layout; while the scope has no size (the Play view hides the chain row) it waits for one. */
  let scopeSize = null, scopeSvg = null;
  const scopeSeen = typeof ResizeObserver === "function" ? new ResizeObserver((list) => {
    const s = list[list.length - 1].target, size = { w: s.clientWidth, h: s.clientHeight };
    if (scopeSize && size.w === scopeSize.w && size.h === scopeSize.h) return;
    scopeSize = size;
    scopeDrawn = false;
    Frame.ask(drawScope);
  }) : null;
  function watchScope(svg) {
    if (!scopeSeen || svg === scopeSvg) return;
    if (scopeSvg) scopeSeen.unobserve(scopeSvg);
    scopeSvg = svg;
    if (svg) scopeSeen.observe(svg);
  }
  function drawScope() {
    if (scopeDrawn) return;
    const svg = scopeEl().querySelector(".cs-box svg");
    watchScope(svg);
    const box = scopeSeen ? scopeSize : svg && { w: svg.clientWidth, h: svg.clientHeight };
    scopeDrawn = true;
    // not laid out (hidden): its words and colour kept up to date (a lock takes them), the trace drawn once it shows
    const hidden = !!scopeSeen && !(box && box.w);
    const w = (box && box.w) || SCOPE_BOX.w, h = (box && box.h) || SCOPE_BOX.h, mid = h / 2;
    let d = `M0 ${mid} L${w} ${mid}`;
    if (!hidden && scope && scope.who !== 0 && scope.trace) {
      // the lens's trace at its true level over the window's own peak, -127..127 as the engine's columns (LinkBridge
      // scope: served once, for both scopes)
      const full = Math.max(scope.peak || 0, 0.001) / 127, low = scope.trace.low.map((v) => v / full), high = scope.trace.high.map((v) => v / full);
      const n = low.length, y = (v) => (mid - (v / 127) * mid * PEAK).toFixed(1), parts = [];
      for (let i = 0; i < n; i++) {
        const x = ((i * w) / (n - 1)).toFixed(1);
        parts.push((i ? "L" : "M") + x + " " + y(high[i]));
        if (high[i] - low[i] > 4) parts.push("L" + x + " " + y(low[i]));
      }
      d = parts.join(" ");
    }
    const el = scopeEl();
    const put = (e, k, v) => { if (e.getAttribute(k) !== v) e.setAttribute(k, v); };
    put(el, "path", d);
    // the trace in the colour of the chip it shows (the kit's chip hue on the well); the output and the default the
    // scope's own light trace. Unlocked, "Locked to ..." takes the words of what it shows when the padlock shuts
    const i = chips.findIndex((x) => x.card === target()), chipEl = i >= 0 ? chipEls()[i] : null;
    const hue = chipEl ? chipEl.style.getPropertyValue("--cs-hue") : "";
    const words = scope ? wordsOf(scope.stage) : "";
    const again = (el.getAttribute("hue") || "") !== hue || (!locked() && words && el.getAttribute("stage") !== words);
    if (hue) put(el, "hue", hue); else el.removeAttribute("hue");
    if (!locked() && words) put(el, "stage", words);
    if (again) el.render();
    const path = el.querySelector(".cs-box path"), drawnIn = el.querySelector(".cs-box svg");
    watchScope(drawnIn);
    if (drawnIn) put(drawnIn, "viewBox", `0 0 ${w} ${h}`); // the kit's render sets its own 240 by 50
    if (path) put(path, "d", d);
    const said = scope ? scope.words || "" : ""; // the panel's own words (PlayStrip::scopeWords)
    if ($("scopeWords").textContent !== said) $("scopeWords").textContent = said;
  }

  Link.ready.then(() => {
    document.querySelectorAll("cs-fader[data-meter]").forEach((el) => {
      const m = meters[el.dataset.meter] = { el, key: el.dataset.meter, level: [-Infinity, -Infinity], peak: [-Infinity, -Infinity], peakAt: [0, 0],
                                             input: [-Infinity, -Infinity], bars: null, win: null, hover: false };
      withAlarm(el);
      // a lettered fader drawn at its box's height: the kit places its groove, ticks and cap in shares of the travel,
      // and data-at-box lets the page's stylesheet give the travel and the window that height (style.css, by the lens)
      if (el.getAttribute("variant") === "lettered") el.setAttribute("data-at-box", "");
      // a render that made the fader's drawing anew has new bars: found again and drawn as they stand
      const kitRender = el.render;
      el.render = function () {
        kitRender.apply(this, arguments);
        if (m.bars && !this.contains(m.bars[0].fill)) m.bars = null;
        drawMeter(m);
      };
      el.render();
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
    // an event equal to the last one (silence, a held still note) draws nothing
    Link.subscribe("scope", (s) => { if (Frame.same(s, scope)) return; scope = s; scopeDrawn = false; Frame.ask(drawScope); });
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
  });

  /* For the stage lens (lens.js), which chooses as the chain and the scope do: choose(card) a stage
     (a chip's click), chooseOutput() (the scope's click), toggleLock() (the padlock); locked(), target() the card the
     scope is on by choice ("" the default); chip(card) the chain topic's chip (its missing file); redrawChain() the
     chain drawn again in its own width (after its row was hidden), its chips marked again. */
  window.TopCard = {
    choose, chooseOutput, toggleLock, locked: () => locked(), target: () => target(), chip: (card) => chips.find((x) => x.card === card) || null, clickWords,
    redrawChain: () => { $("chain").render(); markChips(); },
  };
})();
