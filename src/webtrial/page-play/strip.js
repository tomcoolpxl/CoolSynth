/* The one strip part (docs/design/web-ui-trial.md, "The Synth view page"): a lane of the kit (cs-lane) made from a
   description, so a view's lanes are a short list of data. A description:
     id      the lane's id, and the key its fold is kept under
     title   the words on its upright name strip (the kit's own for its kind when left out)
     kind    the kit's lane kind: its colours and width (sources, filters, effects, master, ampenv, filterenv,
             modulation, or any with section=)
     part    its part name, for the hint line and the MCP
     holds   what it holds: "slots" (a group of the picked layer: group sources, filters, effects, amp or eg), "master"
             (the master effects), "modulators" (the modulators in use), or "html" (fixed content, the html string)
     add     a "+" tile at its end while a slot is free: { head, words }, its menu the types the synth offers there
             (the slots' descriptions); none when left out
     fold    false: no eye (the Mods strip, whose own eye button hides its card instead)
   Every other strip folds: the eye at the foot of its name strip folds it to the strip alone and opens it again, kept
   per lane while the page lives. What fills a strip is its holder's: synth.js the slots, mods.js the modulators. */
(function () {
  "use strict";
  const folded = new Map(); // lane id -> folded, while the page lives
  const make = (tag, attrs = {}) => { const e = document.createElement(tag); for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined) e.setAttribute(k, attrs[k]); return e; };
  const SVG = "http://www.w3.org/2000/svg";

  // the eye, as the kit's modulation eye: open while the strip is open, struck through while it is folded
  function eye() {
    const s = document.createElementNS(SVG, "svg");
    for (const [k, v] of Object.entries({ width: 14, height: 10, viewBox: "0 0 18 12", "aria-hidden": "true" })) s.setAttribute(k, v);
    for (const [tag, attrs] of [["path", { d: "M1 6 Q9 -3 17 6 Q9 15 1 6 Z", fill: "none", "stroke-width": 1.6 }], ["circle", { cx: 9, cy: 6, r: 2.4 }],
                                ["path", { class: "slash", d: "M3 11 L15 1", fill: "none", "stroke-width": 1.6, "stroke-linecap": "round" }]]) {
      const p = document.createElementNS(SVG, tag);
      for (const [k, v] of Object.entries(attrs)) p.setAttribute(k, v);
      s.append(p);
    }
    return s;
  }

  /* The lane, not yet in the page: its content made for what it holds; the kit puts a slots lane's children in its
     row of cards (.cs-cards) once it is in the page. */
  function element(desc) {
    const lane = make("cs-lane", { id: desc.id, kind: desc.kind, name: desc.title || null, part: desc.part || null, "data-holds": desc.holds });
    // the modulators' tile row starts with the kit's eye button (the designer's chosen Hide and Show, 25 December
    // 2026): it hides the chosen modulator's card, the tiles stay
    if (desc.holds === "modulators") lane.append(make("cs-modchips"), make("div", { class: "modcard" }));
    if (desc.holds === "html") lane.innerHTML = desc.html || "";
    lane._desc = desc;
    if (desc.fold === false) return lane;
    const button = make("span", { class: "strip-eye", part: desc.part ? desc.part + ".fold" : null });
    button.append(eye());
    const show = () => {
      const f = !!folded.get(desc.id);
      lane.toggleAttribute("folded", f);
      button.setAttribute("hint", (f ? "Open " : "Fold ") + (desc.title || desc.kind) + (f ? "" : " to its name"));
    };
    button.addEventListener("click", (ev) => {
      ev.stopPropagation(); folded.set(desc.id, !folded.get(desc.id)); show();
      if (typeof Event === "function") document.dispatchEvent(new Event("strip-fold")); // the strips of its row share again (synth.js)
    });
    lane._eye = button;
    lane.append(button);
    show();
    return lane;
  }

  /* The lanes of a list of descriptions, into a cs-lanes box; returns { id: lane }. */
  function build(box, list) {
    const out = {};
    // the eye again after the kit built the lane: its build moves every child into the row of cards
    for (const d of list) { const lane = element(d); box.append(lane); if (lane._eye) lane.append(lane._eye); out[d.id] = lane; }
    return out;
  }

  window.SynthStrip = { element, build, isFolded: (id) => !!folded.get(id) };
})();
