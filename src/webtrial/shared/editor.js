/* The web editor's page half (docs/design/web-ui-trial.md, "The web editor in the plugin"), loaded after link.js.

   The keys: inside CoolSynth, every keydown and keyup the page does not use itself goes to C++ (the native function
   editorKey, WebTrialView.cpp). There the app's computer keys play from it as the panel's do, and in a host it is posted
   to the host's window, so its transport (the space bar), its own computer keyboard and its shortcuts get it.
   Not sent: a key in a text field (it keeps its typing), a key a handler of the page already used (preventDefault),
   Escape (the kit closes its menus with it) and Tab (the focus walks the page). A window blur lets C++ end the notes
   of keys held.

   The fit: with fit=1 in the address (the web editor's), the page, 1280 wide, is scaled to the window's width with
   CSS zoom, so its text is laid out again at the new size rather than stretched as a picture. */
(function () {
  "use strict";

  const pageWidth = 1280;
  if (/[?&]fit=1(&|$)/.test(location.search)) {
    const fit = () => {
      const zoom = Math.max(0.25, Math.min(4, window.innerWidth / pageWidth));
      document.documentElement.style.zoom = String(zoom);
      document.documentElement.style.overflowX = "hidden";
    };
    window.addEventListener("resize", fit);
    fit();
  }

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
    if (!window.Link || !Link.live) return; // a plain browser: nothing to send to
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
