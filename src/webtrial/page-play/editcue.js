/* The cue that a picture can be edited (docs/design/web-ui-trial.md, its paragraph "Editable pictures"): a well that is drawn as the
   scope's display but takes drags and clicks. A page option while the owner picks (editcue); each value a general
   thing any editable picture can carry, its look style.css's rules under the root class opt-editcue-<value>:
     none   no cue (the state before the option)
     frame  the panel holding the picture framed and titled in its part's hue
     grow   the panel grows out of the small picture it opens from, and back into it on close (EditCue.grow, shrink)
     tabs   the panel's head names the display it takes the place of and itself as tabs (EditCue.tabs)
     grips  each draggable mark a grip that lights under the pointer, the well a shade lighter than a display's

   EditCue.mark(panel, picture, hue)  panel (the frame: a box, a card) data-edit-panel, picture (the well that takes
     the pointer) data-editable, both --edit-hue: hue (a CSS colour, the lane's own token)
   EditCue.grip(parent, attrs)        an SVG grip mark in parent (a draggable mark's group, which carries data-grip),
     attrs its x, y, width, height; it lights under the pointer and while the group has data-held
   EditCue.tabs(tabs)                 a box head (data-box-head) of tabs [{ name, part, hint, lit, press }], or null
     when the option is not tabs; Box.wire adds the × at its end
   EditCue.grow(el, from)             el, just shown, grows out of from's rect (the option grow; else nothing)
   EditCue.shrink(el, to, done)       el shrinks into to's rect, then done(); without the option done() at once.
     The time is the token --edit-grow-time (0 under prefers-reduced-motion: no motion, done at once). Both move el by
     a transform only: nothing is laid out or drawn again while it runs. */
(function () {
  "use strict";
  const CUE = Options.declare("editcue", {
    about: "How an editable picture (first the larger Arp view) shows it can be edited",
    values: { none: "No cue (now)", frame: "Frame and title in the part's colour", grow: "Grows out of the small Arp window",
      tabs: "Tabs: Scope and Arp steps", grips: "Grips on the bars, a lighter well" },
    default: "none",
    see: { view: "play", arp: "on", euclid: "on", chord: "60,64,67", arpview: "open" },
  });
  const NS = "http://www.w3.org/2000/svg";

  function mark(panel, picture, hue) {
    for (const e of [panel, picture]) if (e) e.style.setProperty("--edit-hue", hue);
    if (panel) panel.setAttribute("data-edit-panel", "");
    if (picture) picture.setAttribute("data-editable", "");
  }

  function grip(parent, attrs) {
    const g = document.createElementNS(NS, "rect");
    g.setAttribute("class", "edit-grip");
    for (const k in attrs) g.setAttribute(k, attrs[k]);
    parent.append(g);
    return g;
  }

  function tabs(list) {
    if (CUE !== "tabs") return null;
    const head = document.createElement("div");
    head.className = "box-head edit-tabs-head";
    head.setAttribute("data-box-head", "");
    const seg = document.createElement("span");
    seg.className = "cs-seg edit-tabs";
    for (const t of list) {
      const b = document.createElement("cs-tab");
      b.textContent = t.name;
      if (t.part) b.setAttribute("part", t.part);
      if (t.hint) b.setAttribute("hint", t.hint);
      b.toggleAttribute("chosen", !!t.lit);
      if (t.press) b.addEventListener("click", (ev) => { ev.stopPropagation(); t.press(); });
      seg.append(b);
    }
    head.append(seg);
    return head;
  }

  // the grow's time from its token, in ms; 0 where motion is not wanted (style.css)
  const time = (el) => (typeof getComputedStyle === "function" ? parseFloat(getComputedStyle(el).getPropertyValue("--edit-grow-time")) || 0 : 0);
  // the transform that lays el's rect a over rect b, in el's own px (the page's zoom taken out, as box.js)
  function over(el, a, b) {
    const k = el.currentCSSZoom || 1;
    return `translate(${(b.left - a.left) / k}px, ${(b.top - a.top) / k}px) scale(${b.width / (a.width || 1)}, ${b.height / (a.height || 1)})`;
  }
  const usable = (r) => r && r.width > 0 && r.height > 0;
  const EASE = "cubic-bezier(.2,.7,.2,1)";

  function grow(el, from) {
    if (CUE !== "grow" || !from || !el.animate) return;
    const ms = time(el), a = el.getBoundingClientRect();
    if (!ms || !usable(from) || !usable(a)) return;
    el.animate([{ transform: over(el, a, from), transformOrigin: "0 0", opacity: 0.6 }, { transform: "none", transformOrigin: "0 0", opacity: 1 }],
      { duration: ms, easing: EASE });
  }
  // into rect to (measured by the caller, el still in sight); done() when it lands
  function shrink(el, to, done) {
    const ms = time(el), a = el.getBoundingClientRect();
    if (CUE !== "grow" || !el.animate || !ms || !usable(to) || !usable(a)) { done(); return; }
    const run = el.animate([{ transform: "none", transformOrigin: "0 0", opacity: 1 }, { transform: over(el, a, to), transformOrigin: "0 0", opacity: 0.6 }],
      { duration: ms, easing: EASE, fill: "forwards" });
    let landed = false;
    const land = () => { if (landed) return; landed = true; done(); run.cancel(); };
    run.onfinish = land;
    run.oncancel = land;
  }

  window.EditCue = { value: CUE, mark, grip, tabs, grow, shrink };
})();
