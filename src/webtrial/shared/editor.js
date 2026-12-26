/* The web editor's page half (docs/design/web-ui-trial.md, "The web editor in the plugin"), loaded after link.js.

   The keys: inside CoolSynth, every keydown and keyup the page does not use itself goes to C++ (the native function
   editorKey, WebTrialView.cpp). There the app's computer keys play from it as the panel's do, and in a host it is posted
   to the host's window, so its transport (the space bar), its own computer keyboard and its shortcuts get it.
   Not sent: a key in a text field (it keeps its typing), a key a handler of the page already used (preventDefault),
   Escape (the kit closes its menus with it) and Tab (the focus walks the page). A window blur lets C++ end the notes
   of keys held.

   No scrolling and the fit, on unless fit=0 is in the address: the page never scrolls (no scroll bar, the wheel, keys,
   a selection's drag or a focus jump move nothing; an inner part such as a strip's row of cards still scrolls inside
   itself). The page, 1280 wide, is scaled with CSS zoom (its text laid out again, not stretched) so that its tallest
   state fits both the window's width and its height, the rest the page's background. The tallest state is measured,
   not assumed: the content now, and once more with every view and its when= parts shown, every strip open and the
   modulator's card shown, undone before the browser paints. The largest measured while the page lives counts, and
   tall=<px> in the address (what earlier pages measured, from C++) as a floor, so the zoom stays steady when a view
   switches or a strip folds. Inside CoolSynth the page tells C++ what it measured (editorFit). A page that fills the
   window's height takes --fit-height and lets go of it while data-fit-measuring is on the root (measureTallest). */
(function () {
  "use strict";

  const pageWidth = 1280, background = "#050708";
  const search = typeof location !== "undefined" ? location.search || "" : "";
  const fitOn = !/[?&]fit=0(&|$)/.test(search);
  const floor = Math.max(0, Number((/[?&]tall=(\d+)/.exec(search) || [])[1] || 0));
  const root = document.documentElement;
  const live = () => !!(window.Link && Link.live);

  // ---- no scrolling ---------------------------------------------------------------------------------------------
  if (fitOn) {
    if (document.head && document.createElement) {
      const style = document.createElement("style");
      style.textContent =
        "html { overflow: clip; overscroll-behavior: none; scrollbar-width: none; background: " + background + "; }\n" +
        "html::-webkit-scrollbar { display: none; }\n" +
        "body { overflow: clip; overscroll-behavior: none; display: flow-root; width: " + pageWidth + "px; margin: 0 auto; }\n";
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
  let measured = 0, started = false, told = "";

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
  function measureTallest() {
    if (root.setAttribute) root.setAttribute(MEASURING, "");
    try { return measureContent(); } finally { if (root.removeAttribute) root.removeAttribute(MEASURING); }
  }
  function measureContent() {
    const k = scaleNow(), body = document.body;
    const now = heightOf(body, k);
    const views = [...document.querySelectorAll(".view")];
    const shown = views.find((v) => !v.hidden);
    const lowrow = document.querySelector(".lowrow");
    const shownHeight = heightOf(shown, k), lowNow = heightOf(lowrow, k);
    // the measuring pass: shown, opened and undone in this one task, so the browser never paints it
    const undo = [];
    const unhide = (el) => { if (el.hidden) { el.hidden = false; undo.push(() => { el.hidden = true; }); } };
    let viewsHeight = shownHeight, lowHeight = lowNow;
    try {
      for (const v of views) { unhide(v); v.querySelectorAll("[when][hidden]").forEach(unhide); }
      if (lowrow) lowrow.querySelectorAll("[when][hidden]").forEach(unhide); // any part of the low row shown by a state
      document.querySelectorAll(".view cs-lane[folded]").forEach((l) => { l.removeAttribute("folded"); undo.push(() => l.setAttribute("folded", "")); });
      document.querySelectorAll(".view .modcard").forEach((m) => { const d = m.style.display; m.style.display = "block"; undo.push(() => { m.style.display = d; }); });
      viewsHeight = Math.max(shownHeight, ...views.map((v) => heightOf(v, k)));
      lowHeight = Math.max(lowNow, heightOf(lowrow, k));
    } finally {
      for (let i = undo.length - 1; i >= 0; i--) undo[i]();
    }
    return Math.max(now, now - shownHeight - lowNow + viewsHeight + lowHeight);
  }

  function fit() {
    if (!fitOn) return;
    if (started) measured = Math.max(measured, Math.ceil(measureTallest()));
    const tallest = Math.max(measured, floor) || 900; // 900 only until the page is drawn and measured
    const w = window.innerWidth || pageWidth, h = window.innerHeight || tallest;
    const zoom = Math.round(Math.max(0.25, Math.min(4, w / pageWidth, (h - 1) / tallest)) * 10000) / 10000;
    root.style.zoom = String(zoom);
    // the room the page may fill: the window's height less the pixel the zoom keeps, in CSS px at that zoom
    if (root.style.setProperty) root.style.setProperty("--fit-height", Math.floor(((h - 1) / zoom) * 100) / 100 + "px");
    if (started && live()) {
      const says = tallest + " " + measured;
      if (says !== told) {
        told = says;
        Link.call("editorFit", { tallest, measured, floor, zoom, width: w, height: h }).catch(() => {});
      }
    }
  }

  if (fitOn) {
    window.addEventListener("resize", fit);
    fit();
    // measured from when the kit has drawn, the link is up and the fonts are in; then at every change of the
    // content's size, and every two seconds for what changes in a hidden view (a card made while Play shows)
    const fonts = document.fonts && document.fonts.ready ? document.fonts.ready : Promise.resolve();
    const linked = window.Link && Link.ready ? Link.ready : Promise.resolve();
    Promise.all([fonts, linked.catch(() => {})]).then(() => {
      started = true;
      let queued = false;
      const soon = () => {
        if (queued) return;
        queued = true;
        const run = () => { queued = false; fit(); };
        if (typeof requestAnimationFrame === "function") requestAnimationFrame(run); else setTimeout(run, 16);
      };
      if (typeof ResizeObserver === "function" && document.body) new ResizeObserver(soon).observe(document.body);
      setInterval(soon, 2000);
      fit();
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
    const send = (type, ev) => Link.call("editorKey", {
      type, code: ev.code, key: ev.key, keyCode: ev.keyCode, repeat: !!ev.repeat,
      ctrl: ev.ctrlKey, alt: ev.altKey, shift: ev.shiftKey, meta: ev.metaKey,
    }).catch(() => {});
    // on the window, in the bubbling phase: the page's own handlers (document and below) see the key first
    for (const [name, type] of [["keydown", "down"], ["keyup", "up"]]) {
      window.addEventListener(name, (ev) => {
        if (ev.defaultPrevented || ev.isComposing || pageKeeps(ev) || isTextField(targetOf(ev))) return;
        if (name === "keydown" && ev.code === "Space") ev.preventDefault(); // no scroll, no button pressed by it
        send(type, ev);
      });
    }
    window.addEventListener("blur", () => Link.call("editorKey", { type: "blur" }).catch(() => {}));
  }

  if (window.Link && Link.ready) Link.ready.then(start, () => {});
})();
