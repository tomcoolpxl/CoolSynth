/* The eight pinned knobs (docs/design/web-ui-trial.md, "Options and the compare page", the option play, and "The
   Synth view page"): a row of eight knobs, each with its name line and its value line, a free knob an empty circle
   with "+". One part, two places: with opt.play=picture the Play view's row of large knobs under its large scope; in
   either value the Synth view's row at the kit's knob size under the top card, shown or hidden by the hint line's
   switch beside the keys' (the state pinned, shown | hidden: the panel's Controls view, ViewState macrosOpen, the view
   topic's controls; page.js sends it to the app).
   From the link's topic pinned, { knobs: [{ number, kind, id, name, tag, text }] }, the shape C++ could serve straight
   from InterfaceModel's eight knobs (knobKind: pin, default, macro or free; knobTarget, the setting a knob moves, a
   free one's ""; knobName; knobTag; the value's words); the made-up synth serves it now (shared/link-fake.js). A knob
   that moves a setting is the kit's knob bound by its setting= alone (link.js), so it turns that setting as the panel's
   own knob does, its value line the synth's words; a knob is made again only when its entry's kind, setting or name
   changed. The large size is the page's size class knob-large (style.css): the kit's own diameter= set from the token
   --knob-large, read here once; the normal size the kit's own. */
(function () {
  "use strict";
  const make = (tag, attrs = {}, text) => {
    const e = document.createElement(tag);
    for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined) e.setAttribute(k, attrs[k]);
    if (text !== undefined) e.textContent = text;
    return e;
  };
  // the large knob's diameter, the token's px; where it cannot be read (no layout), the kit's own size stands
  const large = () => {
    const v = typeof getComputedStyle === "function" ? parseFloat(getComputedStyle(document.documentElement).getPropertyValue("--knob-large")) : NaN;
    return isNaN(v) ? null : v;
  };

  // a knob of the row: prefix its parts' names ("pinned" for pinned.1), big the size class knob-large
  function knob(k, prefix, big, diameter) {
    const part = `${prefix}.${k.number}`, size = big ? "knob-large " : "";
    if (k.kind === "free" || !k.id) {
      const free = make("span", { class: size + "knob-free", "data-knob": k.number, "data-kind": "free", part,
                                  hint: `Knob ${k.number}: free · right-click a setting › Pin to knob › ${k.number}` });
      free.append(make("i", {}, "+"), make("span", { class: "cs-name" }, k.name || "Free"));
      return free;
    }
    return make("cs-knob", { class: big ? "knob-large" : null, "data-knob": k.number, "data-kind": k.kind, setting: k.id, name: k.name, part, diameter: big ? diameter : null });
  }

  /* The row, before `before` in `box`: { id, part, big, when }. */
  function row(box, before, o) {
    const el = make("cs-plate", { class: "pinned-knobs", id: o.id, part: o.part, when: o.when || null });
    box.insertBefore(el, before || null);
    const diameter = o.big ? large() : null;
    const made = new Map(); // number -> { el, key }
    Link.subscribe("pinned", (p) => {
      const knobs = (p && p.knobs) || [];
      knobs.forEach((k, i) => {
        const key = JSON.stringify([k.kind, k.id, k.name]), have = made.get(k.number);
        if (have && have.key === key) return;
        const kEl = knob(k, o.part, o.big, diameter);
        el.insertBefore(kEl, have ? have.el : el.children[i] || null); // in its place
        if (have) have.el.remove();
        made.set(k.number, { el: kEl, key });
      });
    });
    return el;
  }

  /* The Synth view's switch in the hint line, before the keys' octave: the kit's toggles= on the state pinned, as the
     kit's own switch for the keys (cs-hint right=), its words as that one's, shown in the Synth view. */
  function hintSwitch() {
    const line = document.querySelector("cs-hint");
    if (!line) return;
    const sw = make("span", { class: "cs-right pinned-fold", toggles: "pinned:shown|hidden", part: "pinned.fold", when: "view:synth" });
    line.insertBefore(sw, line.querySelector(".keys-octave") || line._right || null);
    Play.onState("pinned", (v) => {
      const shown = v === "shown";
      sw.textContent = shown ? "\u25BE Hide pinned" : "\u25B4 Show pinned";
      sw.setAttribute("hint", shown ? "Hide the pinned knobs" : "Show the eight pinned knobs under the top card");
    });
  }

  Link.ready.then(() => {
    const play = document.querySelector('.view[data-view="play"]'), views = play.parentElement;
    if (Options.get("play") === "picture") row(play, play.querySelector("cs-closed"), { id: "pinnedKnobs", part: "pinned", big: true });
    // the Synth view's: the views' area's first part, shown in the Synth view while the state pinned is shown (and
    // measured with that view by the fit, shared/editor.js)
    row(views, views.firstChild, { id: "pinnedSynth", part: "pinned.synth", when: "view:synth pinned:shown" });
    hintSwitch();
    if (window.CS && CS.set) CS.set("pinned", Play.state("pinned") || "hidden"); // its when= marked now, as the kit marks at a change
  });
})();
