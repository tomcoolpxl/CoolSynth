/* A box over the page (docs/design/web-ui-trial.md, "A box"): its head with the title and ×, Escape, a press outside
   where asked, and its anchor; the body is the box's own. The anchor is the box's data-box=: "views" over the views,
   which keep their place under it (the newest such box shown, the rest of the views hidden); "under" under its
   opener; "beside" beside an element, placed by Box.place; "in" a place in the page's own layout, which its owner puts
   it in (the larger Arp view, in the lens's place). Its look is style.css's [data-box] rules.

   Box.wire(el, opts) -> { show(on), shown(), title(text), head }
     el's head: its child with data-box-head (its own words, the × added at its end), else one made with a title
     from data-box-title=; the × is el's part= + ".close", its id el's id + "Close", the title's id el's id + "Title"
     opts.close()   what × does, and a press outside; by default the box hides
     opts.escape()  what Escape does (a step back before closing, an audition ended); by default close
     opts.outside   true: a press outside the box closes it
   Escape goes to the newest box shown, once the kit's menus had it, and not when a handler used it already.
   Box.place(el, at)  el beside the element at: right of it, else left, inside the place el is laid out in. */
(function () {
  "use strict";
  const all = [], open = []; // every box wired; the boxes shown, the newest last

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
    const b = {
      el, head, anchor: el.getAttribute("data-box"), outside: !!opts.outside, close,
      escape: () => (opts.escape ? opts.escape() : close()),
      show(on) {
        const i = open.indexOf(b);
        if (on && i < 0) open.push(b); else if (!on && i >= 0) open.splice(i, 1);
        el.hidden = !on;
        cover();
      },
      shown: () => open.includes(b),
      title(text) { if (title) title.textContent = text; },
    };
    all.push(b);
    b.show(!el.hidden);
    return b;
  }

  // beside the element at: right of it, else left, else shifted in, always inside the place el is laid out in (its
  // style's max sizes keep it no bigger); in that place's own pixels (the rects over the page's zoom, as the kit's
  // menus). Placed again whenever its size changes, so a box filled after it opened stays inside too.
  const placedAt = new Map(), resized = typeof ResizeObserver === "function"
    ? new ResizeObserver((entries) => { for (const e of entries) if (!e.target.hidden && placedAt.has(e.target)) put(e.target, placedAt.get(e.target)); })
    : null;
  function put(el, at) {
    const room = (el.offsetParent || document.body), k = room.currentCSSZoom || 1, r = room.getBoundingClientRect();
    const a = at && at.isConnected ? at.getBoundingClientRect() : { left: r.left, right: r.left, top: r.top };
    el.style.left = el.style.top = "0px"; // measured with the whole room to grow in, not squeezed by its last place
    const wide = el.offsetWidth || 0, high = el.offsetHeight || 0, roomWide = r.width / k, roomHigh = r.height / k;
    const right = (a.right - r.left) / k, left = (a.left - r.left) / k, top = (a.top - r.top) / k;
    const x = right + wide <= roomWide ? right : left - wide >= 0 ? left - wide : roomWide - wide;
    el.style.left = Math.max(0, Math.min(x, roomWide - wide)) + "px";
    el.style.top = Math.max(0, Math.min(top, roomHigh - high)) + "px";
  }
  function place(el, at) {
    if (resized && !placedAt.has(el)) resized.observe(el);
    placedAt.set(el, at);
    put(el, at);
  }

  // after the kit's own Escape (its menus, registered first); a key a handler already used stays its
  document.addEventListener("keydown", (ev) => {
    if (ev.key !== "Escape" || ev.defaultPrevented || !open.length) return;
    if (ev.preventDefault) ev.preventDefault();
    open[open.length - 1].escape();
  });
  // a press outside closes a box that asks for it; the synth's menus are windows of their own and take no press here
  document.addEventListener("pointerdown", (ev) => {
    for (const b of open.slice()) if (b.outside && !b.el.contains(ev.target)) b.close();
  }, true);

  window.Box = { wire, place };
})();
