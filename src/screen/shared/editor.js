/* The web editor's page half (docs/design/screen.md, "The web editor in the plugin"), loaded after link.js.

   The keys: inside CoolSynth, every keydown and keyup the page does not use itself goes to C++ (the native function
   editorKey, ScreenView.cpp). There the app's computer keys play from it as the panel's do, and in a host it is posted
   to the host's window, so its transport (the space bar), its own computer keyboard and its shortcuts get it.
   Not sent: a key in a text field (it keeps its typing), a key a handler of the page already used (preventDefault),
   Escape (the kit closes its menus with it) and Tab (the focus walks the page). A window blur lets C++ end the notes
   of keys held.
   A key whose down was sent always has its up sent, whatever the page is doing by then (0.36.0 on a Mac: notes hung).
   Off Windows C++ knows a held key only from these two events (ComputerKeys::holdFromOutside), so an up the page kept
   left its note sounding for good: the focus in a text field by then, an accent being composed after a held letter,
   a handler that used the up. And macOS sends no up at all for a key let go while Cmd is down: when Cmd comes up,
   every key still counted as down is let go.
   The Mac's app also marks a plain character key as used (preventDefault): its web view otherwise hands the key back
   to macOS as one nobody took, and macOS plays its alert sound at every press and every repeat. Not in a host, which
   gets its keys that way; not with Cmd or Ctrl, the menus' and the system's.

   No scrolling and the fit, on unless fit=0 is in the address: the page never scrolls (no scroll bar, the wheel, keys,
   a selection's drag or a focus jump move nothing; an inner part such as a strip's row of cards still scrolls inside
   itself). The page, 1280 wide, is scaled with CSS zoom (its text laid out again, not stretched) so that its tallest
   state fits both the window's width and its height, the rest the page's background. The tallest state is measured,
   not assumed: the content now, and once more with every view and its when= parts shown, every strip open and the
   modulator's card shown, undone before the browser paints; that pass only when what the tallest state is made of
   changed and the player holds nothing (see "When the fit measures" below). The largest measured while the page lives counts, and
   tall=<px> in the address (what earlier pages measured, from C++) as a floor, so the zoom stays steady when a view
   switches or a strip folds. Inside CoolSynth the page tells C++ what it measured (editorFit). A page that fills the
   window's height takes --fit-height and lets go of it while data-fit-measuring is on the root (measureTallest).
   Where the web view's text does not follow the zoom the body is scaled instead (textStays below).
   Outside CoolSynth (no window of the page's shape) the page lays out at the window's one design size whatever the
   sound, view or viewport: 1280 by the panel's fullest height (designHeight(), from the facts), which the zoom scales
   into the viewport whole, letterboxed, at the top. Content taller than that is cut at the frame's foot, as in that
   window; the root's data-fit-over says by how many px in the state shown now (its view, its rows, its sound), set at
   every fit: once the page has laid out, at every change of the content's size (the panel observed, which grows past
   the frame while the body keeps its height) and every two seconds, a timer standing in where a hidden page gets no
   animation frames. Outside CoolSynth the fit never runs the pass over every view: the design height decides. */
(function () {
  "use strict";

  const pageWidth = 1280, background = "#050708";
  const search = typeof location !== "undefined" ? location.search || "" : "";
  const fitOn = !/[?&]fit=0(&|$)/.test(search);
  const floor = Math.max(0, Number((/[?&]tall=(\d+)/.exec(search) || [])[1] || 0));
  const root = document.documentElement;
  const live = () => !!(window.Link && Link.live);
  /* The window's design height: the C++ panel's fullest two-layer state (ViewState.h designHeights, its static_assert
     "the fullest two-layer panel": the strip, the pinned row, the editor's lanes, the hint line and the keys), from the
     measures the facts serve; 0 where the facts have none (then the tallest state measured, as before). */
  const FULLEST = ["stripTop", "sectionGap", "controls", "editorLanes", "effectsToHint", "hintLine", "keys"];
  function designHeight() {
    const m = window.CS_FACTS && window.CS_FACTS.looks && window.CS_FACTS.looks.measures;
    if (!m) return 0;
    const parts = FULLEST.map((k) => Number(m["designHeights::" + k]));
    return parts.every((x) => isFinite(x)) ? parts.reduce((a, b) => a + b, 0) : 0;
  }
  const FIXED = "data-fit-fixed", OVER = "data-fit-over", SCALED = "data-fit-scaled";
  // the window's design shape, for a page that shows this one in a frame of that shape (page-play/compare.js)
  window.EditorShape = { width: pageWidth, height: designHeight };

  // ---- no scrolling ---------------------------------------------------------------------------------------------
  if (fitOn) {
    if (document.head && document.createElement) {
      const style = document.createElement("style");
      style.textContent =
        "html { overflow: clip; overscroll-behavior: none; scrollbar-width: none; background: " + background + "; }\n" +
        "html::-webkit-scrollbar { display: none; }\n" +
        "body { overflow: clip; overscroll-behavior: none; display: flow-root; width: " + pageWidth + "px; margin: 0 auto; }\n" +
        // outside CoolSynth the page is the window's design size: what is taller is cut at its foot (let go while measured)
        "html[" + FIXED + "]:not([data-fit-measuring]) body { height: var(--fit-height); }\n" +
        "html[" + SCALED + "] body { margin: 0 0 0 var(--fit-left, 0px); transform: scale(var(--fit-scale, 1)); transform-origin: 0 0; }\n";
      document.head.appendChild(style);
    }
    // whatever moves the window's scroll place (a focus jump, scrollIntoView, a selection's drag) is put back
    window.addEventListener("scroll", () => { if (window.scrollX || window.scrollY) window.scrollTo(0, 0); });
    // the wheel: a control that uses it has prevented its default already (the kit's knobs); one over a part that
    // scrolls inside itself (a strip's cards) keeps it; everything else does nothing, Ctrl+wheel (the browser's zoom)
    // included
    const scrollsInside = (ev) => {
      const path = ev.composedPath ? ev.composedPath() : [ev.target];
      for (const el of path) {
        if (!el || el.nodeType !== 1 || el === root || el === document.body) continue;
        const cs = typeof getComputedStyle === "function" ? getComputedStyle(el) : null;
        if (!cs) continue;
        if (/(auto|scroll)/.test(cs.overflowX) && el.scrollWidth > el.clientWidth + 1) return true;
        if (/(auto|scroll)/.test(cs.overflowY) && el.scrollHeight > el.clientHeight + 1) return true;
      }
      return false;
    };
    window.addEventListener("wheel", (ev) => {
      if (ev.defaultPrevented) return;
      if (ev.ctrlKey || !scrollsInside(ev)) ev.preventDefault();
    }, { passive: false });
  }

  // ---- the fit ----------------------------------------------------------------------------------------------------
  let measured = 0, started = false, told = "", scaled = null;

  /* WebKit draws text of 9 px and more never under 9 px of the window, whatever the zoom (minimumLogicalFontSize; its
     newest source scales that least with the zoom). Below a zoom of 1 the words then stay larger than the page around
     them: labels run into each other and the title bar gets wider than the window, its gear outside it, by as much as
     the window is small and its reading long (D724). Seen here on a text of its own at half zoom, not told by a version;
     there the page is laid out at its own 1280 and the body scaled as a whole (a transform, drawn as sharp), so nothing
     in it is ever laid out at a zoom. */
  function textStays() {
    if (!document.body || !document.createElement || !document.body.appendChild) return false;
    const t = document.createElement("span");
    t.textContent = "Low key High key Velocity";
    if (!t.style) return false;
    t.style.cssText = "position:absolute;left:0;top:0;visibility:hidden;white-space:nowrap;font:10px/1 sans-serif;";
    document.body.appendChild(t);
    const whole = t.offsetWidth;
    t.style.zoom = "0.5";
    const half = t.offsetWidth; // in its own px: the same where the text follows
    t.remove();
    return whole > 0 && half > whole * 1.2;
  }

  // CSS px at zoom 1 whatever the zoom does to the box sizes: the body is 1280 wide by its style
  function scaleNow() {
    const w = document.body && document.body.getBoundingClientRect ? document.body.getBoundingClientRect().width : 0;
    return w > 0 ? w / pageWidth : 1;
  }
  const heightOf = (el, k) => (el && el.getBoundingClientRect ? el.getBoundingClientRect().height / k : 0);

  /* The height rule: a page may fill the window's height, its stylesheet giving the part that fills
     min-height: var(--fit-height, 100vh) (fit() sets --fit-height, the window's height in the page's own px at its zoom;
     100vh with the fit off). While the root carries data-fit-measuring the page drops that fill, so the tallest state
     measured is its content's own height, never the window's, and the zoom does not creep. */
  const MEASURING = "data-fit-measuring";
  // { now: the content's height in the state shown, most: the tallest state's }; every: the pass over every view
  // (measureContent), else the state shown alone
  function measureTallest(every) {
    if (root.setAttribute) root.setAttribute(MEASURING, "");
    try {
      if (every) return measureContent(every === true ? null : every);
      const now = heightOf(document.body, scaleNow());
      return { now, most: now };
    } finally { if (root.removeAttribute) root.removeAttribute(MEASURING); }
  }
  /* The page in each view, whichever shows: that view alone shown in the views' area, with the area's own parts that
     belong to it (an element beside the views with when="view:<name>", the Play view's Arp row) and
     without those that belong to another (a part whose when= names no view keeps its state), and the panel's state
     view= set to it, so what follows the view outside the area is as that view has it: the stylesheet's (the top card's
     chain row hidden in the Play view) and, by EditorFit.follow (page.js, the page's own files told
     at once, then its layout work run: the strips' rows fitted), what a script moves (the faders beside the lens, the
     Mods strip under the Matrix) and what a view's showing settles a frame later. The whole page is
     measured in each, so the tallest state is the same number whichever view shows or was opened first. With no part
     following the view it gives the numbers the area alone gave. */
  // the rest of a part's when= but its view, on the panel's state now (the kit's grammar: k:v|w, k:!v, k alone, " or ")
  const holdsBesides = (el, panel) => String(el.getAttribute("when") || "").split(/\s+or\s+/).some((side) => side.trim().split(/\s+/).filter(Boolean).every((p) => {
    const at = p.indexOf(":"), k = at < 0 ? p : p.slice(0, at), v = at < 0 ? null : p.slice(at + 1);
    if (k === "view") return true;
    const now = panel.getAttribute(k);
    if (v === null) return now !== null && now !== "off" && now !== "false";
    if (v.startsWith("!")) return !v.slice(1).split("|").includes(now ?? "");
    return v.split("|").includes(now ?? "");
  }));
  const viewNamed = (el) => { const m = /(?:^|\s)view:([\w|]+)/.exec(el.getAttribute("when") || ""); return m ? m[1].split("|") : null; };
  // each view's height as last measured, by its data-view: a pass measures only the views it is given (a change in one
  // view, measureAll) and takes the others' as they were; every view where none is given
  const heights = new Map();
  function measureContent(only) {
    const k = scaleNow(), body = document.body;
    const now = heightOf(body, k);
    const views = [...document.querySelectorAll(".view")];
    const area = views.length ? views[0].parentElement : null;
    const own = area ? [...area.children].filter((el) => !views.includes(el) && el.hasAttribute && el.hasAttribute("when") && viewNamed(el)) : [];
    const lowrow = document.querySelector(".lowrow");
    const panel = area && area.closest ? area.closest("cs-panel") : null;
    const viewWas = panel && panel.getAttribute ? panel.getAttribute("view") : null;
    // the view state set and the page's followers told; pass: a measuring view (the page tells nobody outside it),
    // else the view put back
    const asView = (name, pass) => {
      panel.setAttribute("view", name);
      const hooks = window.EditorFit;
      if (hooks && typeof hooks.follow === "function") hooks.follow("view", pass);
    };
    // the measuring pass: shown, opened and undone in this one task, so the browser never paints it
    const undo = [];
    const keep = (el) => { const was = el.hidden; undo.push(() => { el.hidden = was; }); };
    const unhide = (el) => { if (el.hidden) { el.hidden = false; undo.push(() => { el.hidden = true; }); } };
    let most = now;
    try {
      if (viewWas !== null) undo.push(() => asView(viewWas, false)); // undone last: the page back in its view, as it was
      for (const v of views) v.querySelectorAll("[when][hidden]").forEach(unhide);
      if (lowrow) lowrow.querySelectorAll("[when][hidden]").forEach(unhide); // any part of the low row shown by a state
      document.querySelectorAll(".view cs-lane[folded]").forEach((l) => { l.removeAttribute("folded"); undo.push(() => l.setAttribute("folded", "")); });
      views.concat(own).forEach(keep);
      for (const v of views) {
        const name = v.getAttribute("data-view");
        if (only && heights.has(name) && !only.has(name)) { most = Math.max(most, heights.get(name)); continue; }
        for (const w of views) w.hidden = w !== v;
        for (const el of own) el.hidden = !(viewNamed(el).includes(name) && (!panel || holdsBesides(el, panel)));
        if (viewWas !== null && name) asView(name, true); // after the view shows: its layout work runs in its room
        const h = heightOf(body, k);
        heights.set(name, h);
        most = Math.max(most, h);
      }
    } finally {
      for (let i = undo.length - 1; i >= 0; i--) undo[i]();
    }
    return { now, most };
  }

  // every: the measuring pass over every view, only inside CoolSynth (outside it the design height decides and the
  // overflow is the state shown's); else the state shown alone
  // every: true, the pass over every view; a Set of views' names, the pass over those, the others as last measured
  function fit(every) {
    if (!fitOn) return;
    const design = live() ? 0 : designHeight();
    if (design) root.setAttribute(FIXED, ""); else if (root.removeAttribute) root.removeAttribute(FIXED);
    const got = started ? measureTallest(!design && (every === true || every instanceof Set) ? every : false) : null;
    if (got) measured = Math.max(measured, Math.ceil(got.most));
    // outside CoolSynth the design size, whatever was measured; the shown state's overflow past it said on the root
    if (design && got) root.setAttribute(OVER, String(Math.max(0, Math.ceil(got.now) - design)));
    const tallest = design || Math.max(measured, floor) || 900; // 900 only until the page is drawn and measured
    const w = window.innerWidth || pageWidth, h = window.innerHeight || tallest;
    // rounded down, so the page at this zoom is never past the window; the whole height, no pixel kept back (that pixel
    // was the page's background, a dark line under the keys and a hair at each side; the root and body clip anyway)
    const zoom = Math.floor(Math.max(0.25, Math.min(4, w / pageWidth, h / tallest)) * 10000) / 10000;
    if (scaled === null) scaled = textStays();
    if (scaled) {
      root.setAttribute(SCALED, "");
      root.style.setProperty("--fit-scale", String(zoom));
      root.style.setProperty("--fit-left", Math.max(0, (w - pageWidth * zoom) / 2) + "px");
    } else root.style.zoom = String(zoom);
    // the room the page may fill. Inside CoolSynth the window's height in CSS px at that zoom: the window has the
    // page's shape already (1280 by the tallest state, from tall=), so this is that shape.
    // Outside it (a plain browser, a pane, a compare frame: no window of that shape) the frame of the window's shape,
    // pageWidth by its design height, scaled as a whole by the zoom above into the viewport and letterboxed,
    // never reflowed to the viewport's own shape
    const frame = live() ? h / zoom : tallest;
    if (root.style.setProperty) root.style.setProperty("--fit-height", Math.floor(frame * 100) / 100 + "px");
    if (started && live()) {
      const says = tallest + " " + measured;
      if (says !== told) {
        told = says;
        Link.call("editorFit", { tallest, measured, floor, zoom, width: w, height: h }).catch(() => {});
      }
    }
  }

  /* When the fit measures (0.36.0 ran the pass over every view every two seconds and at every size change: each pass
     shows every view, refits every strip's row and draws every card again, about a second with many cards, the page
     frozen meanwhile). Now:
       the state shown alone, cheap: once the page has laid out, at every change of the content's size (the body and
       what it holds observed: outside CoolSynth the body keeps the frame's height, the panel in it grows past it) and at
       every window size; outside CoolSynth also every two seconds, a timer standing in where a page in the background
       gets no animation frames;
       the pass over every view, inside CoolSynth only: once the page has laid out, then only when what the tallest
       state is made of changed: a strip's row, a lane, a card or a part shown by a state (when=) added or taken away,
       not moved (a card's own drawing, a value or a picture is none of these), and once after the window's size
       changed (the zoom lays text out again). It waits until the page is idle and nothing is held: no pointer
       pressed, no key down, no note sounding (the keys topic's held and arp notes); everything asked meanwhile is one
       pass. */
  const STRUCTURE = ".view, .strip-row, cs-lane, cs-card, [when]";
  const isPart = (el) => !!(el && el.nodeType === 1 && el.matches && (el.matches(STRUCTURE) || (el.querySelector && el.querySelector(STRUCTURE))));
  if (fitOn) {
    window.addEventListener("resize", () => fit(false));
    fit();
    // measured from when the kit has drawn, the link is up and the fonts are in
    const fonts = document.fonts && document.fonts.ready ? document.fonts.ready : Promise.resolve();
    const linked = window.Link && Link.ready ? Link.ready : Promise.resolve();
    Promise.all([fonts, linked.catch(() => {})]).then(() => {
      started = true;
      // the state shown, once a frame (or a timer where no frame comes)
      let queued = false;
      const soon = () => {
        if (queued) return;
        queued = true;
        let done = false;
        const run = () => { if (done) return; done = true; queued = false; fit(false); };
        if (typeof requestAnimationFrame === "function") requestAnimationFrame(run);
        setTimeout(run, 100);
      };
      if (typeof ResizeObserver === "function" && document.body) {
        const watch = new ResizeObserver(soon);
        watch.observe(document.body);
        for (const el of document.body.children || []) watch.observe(el);
      }
      if (!live()) { setInterval(soon, 2000); fit(false); return; }

      // ---- inside CoolSynth: the pass over every view, when asked and idle ----
      let asked = false, waiting = false, pressed = false, notes = false;
      // the views a change was in since the last pass (null: every view, a change outside them or the window's size)
      let changedViews = new Set();
      const viewOf = (el) => { const v = el && el.closest ? el.closest(".view") : null; return v ? v.getAttribute("data-view") : null; };
      const changedIn = (el) => { const v = viewOf(el); if (!v) changedViews = null; else if (changedViews) changedViews.add(v); };
      const keysDown = new Set();
      const seen = new WeakSet(); // the parts in the page: one added again was moved (a lane to another row), not new
      const mark = (el) => { seen.add(el); if (el.querySelectorAll) el.querySelectorAll(STRUCTURE).forEach((x) => seen.add(x)); };
      const busy = () => pressed || keysDown.size > 0 || notes;
      const idle = (fn) => (typeof requestIdleCallback === "function" ? requestIdleCallback(fn) : setTimeout(fn, 100));
      let parts = null;
      function measureAll() {
        waiting = false;
        if (!asked) return;
        if (busy()) return; // again when the hand lets go (below)
        asked = false;
        const which = changedViews;
        changedViews = new Set();
        fit(which && which.size ? which : true);
        // what the pass itself moved and put back (a lane leaving its row and coming home) asks for nothing
        if (parts) parts.takeRecords();
      }
      const ask = () => {
        asked = true;
        if (waiting || busy()) return;
        waiting = true;
        idle(measureAll);
      };
      const retry = () => { if (asked && !busy()) ask(); };
      if (typeof MutationObserver === "function" && document.body) {
        mark(document.body);
        parts = new MutationObserver((records) => {
          let changed = false;
          for (const r of records) {
            if (r.type === "attributes") { if (r.target.isConnected) { changed = true; mark(r.target); changedIn(r.target); } continue; }
            for (const n of r.addedNodes) if (n.isConnected && isPart(n) && !seen.has(n)) { changed = true; mark(n); changedIn(n); }
            for (const n of r.removedNodes) if (!n.isConnected && isPart(n)) { changed = true; changedIn(r.target); }
          }
          if (changed) ask();
        });
        parts.observe(document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ["when"] });
      }
      window.addEventListener("resize", () => { changedViews = null; ask(); });
      window.addEventListener("pointerdown", () => { pressed = true; }, true);
      const letGo = () => { pressed = false; retry(); };
      window.addEventListener("pointerup", letGo, true);
      window.addEventListener("pointercancel", letGo, true);
      window.addEventListener("keydown", (ev) => { if (ev.code) keysDown.add(ev.code); }, true);
      window.addEventListener("keyup", (ev) => { keysDown.delete(ev.code); retry(); }, true);
      window.addEventListener("blur", () => { pressed = false; keysDown.clear(); retry(); });
      Link.subscribe("keys", (k) => {
        notes = !!k && (((k.held || []).length > 0) || ((k.arp || []).length > 0));
        retry();
      });
      fit(true);
      if (parts) parts.takeRecords();
    });
  }

  // ---- the keys ---------------------------------------------------------------------------------------------------
  const fieldTypes = /^(text|search|email|number|password|tel|url|date|time|datetime-local|month|week)$/i;
  function isTextField(el) {
    if (!el || el.nodeType !== 1) return false;
    if (el.isContentEditable) return true;
    if (el.tagName === "TEXTAREA" || el.tagName === "SELECT") return true;
    return el.tagName === "INPUT" && fieldTypes.test(el.type || "text");
  }
  // the element the key goes to, inside a shadow root too
  const targetOf = (ev) => (ev.composedPath && ev.composedPath()[0]) || ev.target;
  const pageKeeps = (ev) => ev.key === "Escape" || ev.key === "Tab";

  function start() {
    if (!live()) return; // a plain browser: nothing to send to
    const fields = (ev) => ({
      code: ev.code, key: ev.key, keyCode: ev.keyCode,
      ctrl: ev.ctrlKey, alt: ev.altKey, shift: ev.shiftKey, meta: ev.metaKey,
    });
    const tell = (type, f, repeat) => Link.call("editorKey", Object.assign({ type, repeat: !!repeat }, f)).catch(() => {});
    const mac = /Mac/i.test((navigator.userAgentData && navigator.userAgentData.platform) || navigator.platform || navigator.userAgent || "");
    let app = false; // the standalone app, not a host: the keys topic's computer is null in a host
    Link.subscribe("keys", (k) => { app = !!(k && k.computer); });
    const sentDown = new Map(); // code -> its fields: every key whose down went to C++ and whose up has not yet
    const letGoAll = () => {
      for (const f of sentDown.values()) tell("up", Object.assign({}, f, { ctrl: false, alt: false, shift: false, meta: false }), false);
      sentDown.clear();
    };
    const kept = (ev) => ev.defaultPrevented || ev.isComposing || pageKeeps(ev) || isTextField(targetOf(ev));
    // on the window, in the bubbling phase: the page's own handlers (document and below) see the key first
    window.addEventListener("keydown", (ev) => {
      if (kept(ev)) return;
      if (ev.code === "Space") ev.preventDefault(); // no scroll, no button pressed by it
      else if (mac && app && !ev.metaKey && !ev.ctrlKey && typeof ev.key === "string" && ev.key.length === 1)
        ev.preventDefault(); // the Mac's app: a key nobody took makes macOS play its alert sound
      if (ev.code) sentDown.set(ev.code, fields(ev));
      tell("down", fields(ev), ev.repeat);
    });
    window.addEventListener("keyup", (ev) => {
      const wasSent = !!ev.code && sentDown.delete(ev.code);
      if (!wasSent && kept(ev)) return;
      tell("up", fields(ev), false);
      if (ev.key === "Meta") letGoAll(); // macOS sent no up for a key let go while Cmd was down
    });
    window.addEventListener("blur", () => {
      sentDown.clear(); // C++ lets every key go on a blur
      Link.call("editorKey", { type: "blur" }).catch(() => {});
    });
  }

  if (window.Link && Link.ready) Link.ready.then(start, () => {});
})();
