/* The eight pinned knobs (docs/design/web-ui-trial.md, "Options and the compare page", the option play), only with
   opt.play=picture: a row of eight large knobs in the Play view under its large scope, each with its name line and its
   value line, a free knob an empty circle with "+".
   From the link's topic pinned, { knobs: [{ number, kind, id, name, tag, text }] }, the shape C++ could serve straight
   from InterfaceModel's eight knobs (knobKind: pin, default, macro or free; knobTarget, the setting a knob moves, a
   free one's ""; knobName; knobTag; the value's words); the made-up synth serves it now (shared/link-fake.js). A knob
   that moves a setting is the kit's knob bound by its setting= alone (link.js), so it turns that setting as the panel's
   own knob does, its value line the synth's words; a knob is made again only when its entry's kind, setting or name
   changed. The size is the page's size class knob-large (style.css): the kit's own diameter= set from the token
   --knob-large, read here once. */
(function () {
  "use strict";
  if (Options.get("play") !== "picture") return;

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

  function knob(k, diameter) {
    const part = `pinned.${k.number}`;
    if (k.kind === "free" || !k.id) {
      const free = make("span", { class: "knob-large knob-free", "data-knob": k.number, "data-kind": "free", part,
                                  hint: `Knob ${k.number}: free · right-click a setting › Pin to knob › ${k.number}` });
      free.append(make("i", {}, "+"), make("span", { class: "cs-name" }, k.name || "Free"));
      return free;
    }
    return make("cs-knob", { class: "knob-large", "data-knob": k.number, "data-kind": k.kind, setting: k.id, name: k.name, part, diameter });
  }

  Link.ready.then(() => {
    const play = document.querySelector('.view[data-view="play"]');
    const row = make("cs-plate", { class: "pinned-knobs", id: "pinnedKnobs", part: "pinned" });
    play.insertBefore(row, play.querySelector("cs-closed"));
    const diameter = large();
    const made = new Map(); // number -> { el, key }
    Link.subscribe("pinned", (p) => {
      const knobs = (p && p.knobs) || [];
      knobs.forEach((k, i) => {
        const key = JSON.stringify([k.kind, k.id, k.name]), have = made.get(k.number);
        if (have && have.key === key) return;
        const el = knob(k, diameter);
        row.insertBefore(el, have ? have.el : row.children[i] || null); // in its place
        if (have) have.el.remove();
        made.set(k.number, { el, key });
      });
    });
  });
})();
