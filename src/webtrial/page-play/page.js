/* The Play view page's frame (docs/design/web-ui-trial.md, "The Play view page"). No control is wired here: link.js
   binds every element with a setting=. This file turns the synth's state into the panel's states, which the kit's
   when=, idle-when= and the page's CSS follow:
     layers   one | two     layer B empty or not (the chain topic), as the app's low row and Layer lane follow it
     arp      on | off      arpEnabled;  euclid on | off: arpRhythm;  chord on | off: chord.on
     edited   on | off      the sound topic
     layer    A | B         the layer the Layer lane shows: the app's picked layer (the view topic), or the page's own
     view     play          the view shown under the top card; the title bar's switch sets it
   and gives the other files window.Play: Play.state(key), Play.set(key, value), Play.onState(key, fn). */
(function () {
  "use strict";
  const panel = () => document.querySelector("cs-panel");
  const watchers = new Map(); // key -> Set of fn(value)
  let shown = {};

  function state(key) { return panel().getAttribute(key); }
  function set(key, value) {
    if (state(key) === value) return;
    window.CS.set(key, value);
  }
  function onState(key, fn) {
    if (!watchers.has(key)) watchers.set(key, new Set());
    watchers.get(key).add(fn);
    fn(state(key));
  }

  window.Play = { state, set, onState };

  Link.ready.then(() => {
    document.querySelectorAll(".cs-problems").forEach((box) => box.remove());
    // every change of a panel state, whoever made it (a kit click, this file), to the files that follow it
    new MutationObserver((records) => {
      for (const r of records) {
        const key = r.attributeName, now = state(key);
        if (shown[key] === now) continue;
        shown[key] = now;
        for (const fn of watchers.get(key) || []) { try { fn(now); } catch (err) { console.error(err); } }
      }
    }).observe(panel(), { attributes: true });

    const onOff = (key) => (e) => { if (!e.absent) set(key, e.norm >= 0.5 ? "on" : "off"); };
    Link.on("arpEnabled", onOff("arp"));
    Link.on("arpRhythm", onOff("euclid"));
    Link.on("chord.on", onOff("chord"));
    Link.subscribe("sound", (s) => set("edited", s.edited ? "on" : "off"));
    Link.subscribe("chain", (c) => {
      const two = !c.layers[1].empty;
      set("layers", two ? "two" : "one");
      if (!two) set("layer", "A");
    });
    // the app's picked layer, when it changes there; a pick on the page stands until then
    let appLayer = null;
    Link.subscribe("view", (v) => {
      if (v.layer === appLayer) return;
      appLayer = v.layer;
      if (v.layer === "A" || state("layers") === "two") set("layer", v.layer);
    });
  });
})();
