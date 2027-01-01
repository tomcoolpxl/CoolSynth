/* A box over the page (docs/design/screen.md, "A box"): its head with the title and ×, Escape, a press outside
   where asked, and its anchor; the body is the box's own. The anchor is the box's data-box=: "views" over the views,
   which keep their place under it (the newest such box shown, the rest of the views hidden); "under" under its
   opener; "beside" beside an element, placed by Box.place; "dialog" a dialog box centred over the dimmed views, as
   large as its content and no larger than the views (a dim and a place of its own, made here, shown with it; a press
   on the dim closes nothing, so it stays as the page's other dialogs, Save sound and a row's Rename, do); and the two
   places of a large view (the rule in the doc's "Large views"): "in" a place in the page's own layout, which its
   owner puts it in (what belongs to the whole sound, the Arp's large view in the
   scope's place), "over" over the dimmed views (a card picture's large view), in a dim made here as a dialog's,
   centred in it. Its look is style.css's [data-box] rules.

   A large view ("in" or "over") is one at a time: opening one closes the other. It closes by its ×, Escape, its
   opener pressed again (Box.toggle, where the opener shows), a view switch (Box.closeLarge, page.js), and an "over"
   one by a click on its dim, the dimmed views round it (part <box's part>.dim; pressed and let go there, so a drag out
   of the box closes nothing); never by a press outside the views, so the keys and the top bar keep working while it
   is open.

   Box.wire(el, opts) -> { show(on, opener), shown(), title(text), head, dim }
     el's head: its child with data-box-head (its own words, the × added at its end), else one made with a title
     from data-box-title=; the × is el's part= + ".close", its id el's id + "Close", the title's id el's id + "Title"
     opts.close()   what × does, and a press outside; by default the box hides
     opts.escape()  what Escape does (a step back before closing, an audition ended); by default close
     opts.outside   true: a press outside the box closes it (never a large view's)
     show(true, opener) marks the opener data-open while the box shows (its ring), and takes it off after
   Escape goes to the newest box shown, once the kit's menus had it, and not when a handler used it already.
   Box.toggle(ev, isOpen, open, close)  an opener's press: open, or, open already, close; the second press of a
                  double-click never closes, so a double-click opens and leaves it open
   Box.closeLarge()   closes the large view open, if any
   Box.place(el, at)  el beside the element at: right of it, else left, inside the place el is laid out in
   Box.room(el) -> { wide, high, point(x, y), box(rect) }  the place el is laid out in, and the pointer's point
                  (clientX, clientY) or an element's getBoundingClientRect() there, in the px el's left and top take: for
                  every part put at the pointer or on another element (a drag's label, a pop-up)
   Box.own(el), Box.seen(el), Box.zoom(el)   how every other part measures, never a bare getBoundingClientRect(), which
                  the page's zoom is in or not by the web view (kit.js boxOf, D724): own el's box in its own px, for a
                  size or a place written back as a style or an attribute; seen its box in the pointer's px (clientX,
                  clientY, elementFromPoint), for the pointer's place on it; zoom the zoom el is drawn at. A picture
                  drawn at its box's size is out of the flow (position: absolute), so it never sizes that box */
(function () {
  "use strict";
  const all = [], open = []; // every box wired; the boxes shown, the newest last
  const LARGE = ["in", "over"];

  function cover() {
    // the views under a "views" box keep their place, hidden; the newest such box is the one shown
    const top = open.filter((b) => b.anchor === "views").pop();
    for (const b of all) if (b.anchor === "views") {
      b.el.toggleAttribute("data-box-top", b === top);
      if (b.el.parentElement) b.el.parentElement.toggleAttribute("data-box-over", !!top);
    }
  }

  function wire(el, opts = {}) {
    const close = () => (opts.close ? opts.close() : b.show(false));
    let head = [...el.children].find((c) => c.hasAttribute("data-box-head")), title = null;
    if (!head) {
      head = document.createElement("div");
      head.className = "box-head";
      title = document.createElement("span");
      if (el.id) title.setAttribute("id", el.id + "Title");
      title.textContent = el.getAttribute("data-box-title") || "";
      head.append(title);
      el.prepend(head);
    }
    const x = document.createElement("cs-button");
    x.className = "cs-plain";
    if (el.id) x.setAttribute("id", el.id + "Close");
    if (el.getAttribute("part")) x.setAttribute("part", el.getAttribute("part") + ".close");
    x.setAttribute("hint", "Close \u00B7 Esc");
    x.textContent = "\u00D7";
    x.addEventListener("click", close);
    head.append(x);
    const anchor = el.getAttribute("data-box"), large = LARGE.includes(anchor);
    // a dialog's dim, and a large view's over the views: in the box's place, the box in it (a cover: screen.js's click
    // does not land on it for a part under it). A dialog lies in a place of its own beside the dim, which centres it
    // and takes no press, so what is lifted over the dim while a dialog is open (the faders, style.css) stays under it
    let dim = null, place = null;
    if (anchor === "dialog" || anchor === "over") {
      dim = document.createElement("div");
      dim.className = "box-dim";
      dim.setAttribute("data-box-cover", "");
      if (el.parentElement) el.parentElement.insertBefore(dim, el);
      if (anchor === "dialog") {
        place = document.createElement("div");
        place.className = "box-place";
        dim.after(place);
        place.append(el);
        // its top where centring put it when it first showed with its content (not while data-waiting), kept as the
        // box changes size (Preferences' sections), so it grows downward; moved up only as far as the room needs
        if (typeof ResizeObserver === "function") new ResizeObserver(() => keepTop()).observe(el);
        if (typeof MutationObserver === "function") new MutationObserver(() => keepTop()).observe(el, { attributes: true, attributeFilter: ["data-waiting"] });
      } else {
        dim.append(el);
        // a press on the dimmed ground closes the view, as a dialog's scrim does, its opener's place under it included:
        // pressed and let go on the dim itself, so a drag begun in the box and let go outside it does not close it, and
        // not the second press of a double-click (Box.toggle: a double-click on the opener leaves it open)
        if (el.getAttribute("part")) dim.setAttribute("part", el.getAttribute("part") + ".dim");
        dim.setAttribute("aria-label", "Dimmed views");
        dim.setAttribute("hint", "Outside the large view \u00B7 click: close");
        let pressedOn = false;
        dim.addEventListener("pointerdown", (ev) => { pressedOn = ev.target === dim; });
        dim.addEventListener("pointerup", (ev) => { if (ev.target !== dim) pressedOn = false; });
        dim.addEventListener("click", (ev) => {
          const was = pressedOn;
          pressedOn = false;
          if (ev.target !== dim || !was || ev.detail > 1) return;
          close();
        });
        dim.csPressCloses = true;
        // the MCP's click on the dim by name: a place on it off the box (its padding's corner)
        dim.csPoint = () => {
          const r = seenBox(dim), s = getComputedStyle(dim), z = zoomOf(dim);
          return { x: r.left + Math.max(1, parseFloat(s.paddingLeft) * z / 2), y: r.top + Math.max(1, parseFloat(s.paddingTop) * z / 2) };
        };
      }
    }
    let topAt = null;
    function keepTop() {
      if (!place || el.hidden) return;
      const s = getComputedStyle(place), room = place.clientHeight - parseFloat(s.paddingTop) - parseFloat(s.paddingBottom);
      const high = el.offsetHeight, centred = Math.max(0, (room - high) / 2);
      // while it waits for its content, centred by its size then; the first top it shows with content is kept
      if (topAt === null && el.hasAttribute("data-waiting")) { el.style.marginTop = centred + "px"; return; }
      if (topAt === null) topAt = centred;
      el.style.marginTop = Math.max(0, Math.min(topAt, room - high)) + "px";
    }
    const b = {
      el, head, anchor, large, dim, outside: !!opts.outside && !large, close, opener: null,
      escape: () => (opts.escape ? opts.escape() : close()),
      show(on, opener) {
        // a large view opened closes the other
        if (on && large) for (const o of open.slice()) if (o !== b && o.large) o.close();
        const i = open.indexOf(b);
        if (on && i < 0) open.push(b); else if (!on && i >= 0) open.splice(i, 1);
        el.hidden = !on;
        if (dim) dim.hidden = !on;
        if (place) { place.hidden = !on; if (!on) { topAt = null; el.style.marginTop = ""; } else keepTop(); }
        if (b.opener && (!on || (opener && opener !== b.opener))) { b.opener.removeAttribute("data-open"); b.opener = null; }
        if (on && opener) { b.opener = opener; opener.setAttribute("data-open", ""); }
        cover();
      },
      shown: () => open.includes(b),
      title(text) { if (title) title.textContent = text; },
    };
    all.push(b);
    b.show(!el.hidden);
    return b;
  }
  // a box made for one opening (bigpicture.js) let go once it is gone
  function forget(b) { const i = all.indexOf(b); if (i >= 0) all.splice(i, 1); }

  function toggle(ev, isOpen, openIt, closeIt) {
    if (!isOpen) openIt();
    else if (!(ev && ev.detail > 1)) closeIt();
  }
  function closeLarge() { for (const b of open.slice()) if (b.large) b.close(); }

  // beside the element at: right of it, else left, else shifted in, always inside the place el is laid out in (its
  // style's max sizes keep it no bigger); in that place's own pixels (the rects over the page's zoom, as the kit's
  // menus). Placed again whenever its size changes, so a box filled after it opened stays inside too.
  const placedAt = new Map(), resized = typeof ResizeObserver === "function"
    ? new ResizeObserver((entries) => { for (const e of entries) if (!e.target.hidden && placedAt.has(e.target)) put(e.target, placedAt.get(e.target)); })
    : null;
  function put(el, at) {
    const space = room(el), a = at && at.isConnected ? space.box(at.getBoundingClientRect()) : { left: 0, right: 0, top: 0 };
    el.style.left = el.style.top = "0px"; // measured with the whole room to grow in, not squeezed by its last place
    const wide = el.offsetWidth || 0, high = el.offsetHeight || 0;
    const x = a.right + wide <= space.wide ? a.right : a.left - wide >= 0 ? a.left - wide : space.wide - wide;
    el.style.left = Math.max(0, Math.min(x, space.wide - wide)) + "px";
    el.style.top = Math.max(0, Math.min(a.top, space.high - high)) + "px";
  }
  /* The place el is laid out in, in the px its left and top are written in. The page is zoomed as a whole (editor.js
     fit), so the pointer's px, the window's, are not those: el's offsetParent, or the window for a fixed one (the body
     where that is what is scaled, a transform holding what is fixed in it), with the zoom taken out. A rect has the
     zoom in it too, but not in Safari before 26.4 (kit.js rectZoom). */
  const { zoomOf, rectZoom, boxOf, seenBox } = CS.measure;
  function room(el) {
    const scaled = document.documentElement.hasAttribute("data-fit-scaled");
    const at = el.offsetParent || (getComputedStyle(el).position === "fixed" && !scaled ? null : document.body);
    const zoom = zoomOf(at || el), k = rectZoom(at || el); // k: a rect's px to one of the place's
    const r = at ? at.getBoundingClientRect() : { left: 0, top: 0 }, left = r.left / k, top = r.top / k;
    return {
      wide: at ? r.width / k : innerWidth / zoom, high: at ? r.height / k : innerHeight / zoom,
      point: (x, y) => ({ x: x / zoom - left, y: y / zoom - top }),
      box: (b) => ({ left: b.left / k - left, top: b.top / k - top, right: b.right / k - left, bottom: b.bottom / k - top,
                     width: b.width / k, height: b.height / k }),
    };
  }
  function place(el, at) {
    if (resized && !placedAt.has(el)) resized.observe(el);
    placedAt.set(el, at);
    put(el, at);
  }

  // after the kit's own Escape (its menus, registered first); a key a handler already used stays its, and so does one
  // that shut a menu (the kit's handler shuts it without saying so: whether one was open is seen before it runs)
  let menuOpen = false;
  document.addEventListener("keydown", (ev) => { menuOpen = ev.key === "Escape" && !!document.querySelector("cs-menu[open]"); }, true);
  document.addEventListener("keydown", (ev) => {
    if (ev.key !== "Escape" || ev.defaultPrevented || menuOpen || !open.length) return;
    if (ev.preventDefault) ev.preventDefault();
    open[open.length - 1].escape();
  });
  // a press outside closes a box that asks for it; the synth's menus are windows of their own and take no press here
  document.addEventListener("pointerdown", (ev) => {
    for (const b of open.slice()) if (b.outside && !b.el.contains(ev.target)) b.close();
  }, true);

  window.Box = { wire, place, room, own: boxOf, seen: seenBox, zoom: zoomOf, toggle, closeLarge, forget };
})();
