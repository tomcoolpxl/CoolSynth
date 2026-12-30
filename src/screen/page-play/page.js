/* The Play view page's frame (docs/design/screen.md, "The Play view page"). No control is wired here: link.js
   binds every element with a setting=. This file turns the synth's state into the panel's states, which the kit's
   when=, idle-when= and the page's CSS follow:
     layers   one | two     layer B empty or not (the chain topic)
     arp      on | off      arpEnabled;  euclid on | off: arpRhythm;  chord on | off: chord.on
     edited   on | off      the sound topic
     layer    A | B         the layer the Layer lane shows: the app's picked layer (the view topic), or the page's own
     view     play | synth | matrix   the view shown under the top card: the app's Play, Synth or Matrix (the view
                            topic); the title bar's switch sets it here and in the app (the link's view.set), with the
                            picked layer
     keys     shown | hidden  the keys, the panel's Keys (the view topic's keys, ViewState keysFolded); the hint line's
                            switch (the kit's cs-hint right=) sets it here and in the app (view.set { keys })
     pinned   shown | hidden  the Synth view's row of pinned knobs, the panel's Controls view (the view topic's
                            controls, ViewState macrosOpen); the hint line's switch beside the keys' (pinned.js) sets
                            it here and in the app (view.set { controls })
   and gives the other files window.Play: Play.state(key), Play.set(key, value), Play.onState(key, fn).

   The Play view is direction A, "picture and knobs" (the owner's pick): the stage lens, the large scope, with the
   faders beside it (lens.js), the eight pinned knobs large under it (pinned.js), the Arp a row of its own, the Layer
   and the Chord side by side (lanes.js), the keys thin (style.css). */
(function () {
  "use strict";
  // the panel's measures the facts serve (ViewState.h designHeights, TopLayout.h topLayout), as tokens for style.css:
  // the window's sections 8 apart and 8 under the bar (sectionGap), the rows of the views 8 apart (laneGap), the hint
  // line 6 under the last (effectsToHint) and its height (hintLine), the pinned row's height (controls); a lane's
  // height and a card's distance from a lane's top and foot (lane, laneTopPad: a card is the lane less that twice;
  // the Mods lane its own fixed height (modulationLane), its padding, tiles and cards, the Layer lane's card
  // lanes.js's); the top card's low row, what its
  // plates and padding leave of it (cardBottom, platesBottom, platesGap, cardPad). Where the facts have none the
  // stylesheet's own stand. Set again once the link is up
  const PAGE_MEASURES = {
    "--section-gap": "designHeights::sectionGap", "--row-gap": "designHeights::laneGap", "--hint-gap": "designHeights::effectsToHint",
    "--hint-line-h": "designHeights::hintLine", "--pinned-row-h": "designHeights::controls", "--lane-h": "designHeights::lane",
    "--lane-pad-y": "designHeights::laneTopPad", "--mods-lane-h": "designHeights::modulationLane",
    "--card-bottom": "topLayout::cardBottom", "--plates-bottom": "topLayout::platesBottom", "--plates-gap": "topLayout::platesGap", "--card-pad": "topLayout::cardPad",
  };
  const measure = (key) => { const m = (window.CS_FACTS && window.CS_FACTS.looks && window.CS_FACTS.looks.measures) || {}, v = Number(m[key]); return isFinite(v) ? v : null; };
  const setMeasures = () => {
    for (const [token, key] of Object.entries(PAGE_MEASURES)) {
      const v = measure(key);
      if (v !== null && document.documentElement.style.setProperty) document.documentElement.style.setProperty(token, v + "px");
    }
  };
  setMeasures();
  Link.ready.then(setMeasures);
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

  // a state's change to the files that follow it
  function tell(key) {
    const now = state(key);
    if (shown[key] === now) return;
    shown[key] = now;
    for (const fn of watchers.get(key) || []) { try { fn(now); } catch (err) { console.error(err); } }
  }
  /* The fit's measuring pass (shared/editor.js measureContent) sets the view state for each view in one task and has
     the files that follow it told at once, so a part a script moves with the view (the faders beside the lens, the
     Mods strip under the Matrix) is where that view has it when measured. While it measures (pass) the app is not told
     of the view; the view put back is told as any change. The observer below then finds nothing new. Then the page's
     layout work that a real switch runs a frame later (the strips' rows fitted to the room they get, strip.js
     fitAll; its settlers) runs now, so the view is measured as it settles when shown. */
  let measuring = false;
  const hooks = (window.EditorFit = window.EditorFit || {});
  hooks.settlers = hooks.settlers || [];
  hooks.follow = (key, pass) => {
    measuring = !!pass;
    try {
      tell(key);
      for (const fn of hooks.settlers) { try { fn(); } catch (err) { console.error(err); } }
    } finally { measuring = false; }
  };

  Link.ready.then(() => {
    document.querySelectorAll(".cs-problems").forEach((box) => box.remove());
    // every change of a panel state, whoever made it (a kit click, this file), to the files that follow it
    new MutationObserver((records) => {
      for (const r of records) tell(r.attributeName);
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
    // the app's picked layer, when it changes there; a pick on the page stands until then (in the Play view) or goes to
    // the app (in the Synth view, as the app's own layer tabs)
    let appLayer = null, appView = null, appKeys = null, appPinned = null;
    Link.subscribe("view", (v) => {
      // the panel's Keys, shown or hidden there (Board::toggleKeys)
      const keys = v.keys === false ? "hidden" : "shown";
      if (keys !== appKeys) { appKeys = keys; set("keys", keys); }
      // the panel's pinned row, its Controls view (ViewState macrosOpen, Board::toggleMacros)
      const pinned = v.controls === false ? "hidden" : "shown";
      if (pinned !== appPinned) { appPinned = pinned; set("pinned", pinned); }
      // the app's Play, Synth and Matrix (its Editor, its Matrix tab)
      const now = !v.editor ? "play" : v.tab === "matrix" ? "matrix" : "synth";
      if (now !== appView) { if (appView !== null) Box.closeLarge(); appView = now; set("view", now); }
      if (v.layer === appLayer) return;
      appLayer = v.layer;
      if (v.layer === "A" || state("layers") === "two") set("layer", v.layer);
    });
    // a view switch (Play, Synth, Matrix, a layer tab) closes the large view open (box.js); the fit's measuring pass
    // switches nothing for real, so it closes nothing
    onState("view", (v) => { if (!measuring && appView !== null && v !== appView) { Box.closeLarge(); appView = v; Link.action("view.set", { view: v, layer: state("layer") }); } });
    let shownLayer = null;
    onState("layer", (l) => { if (shownLayer !== null && l !== shownLayer) Box.closeLarge(); shownLayer = l; });
    onState("keys", (k) => { if (appKeys !== null && k !== appKeys) { appKeys = k; Link.action("view.set", { keys: k === "shown" }); } });
    onState("pinned", (p) => { if (appPinned !== null && p !== appPinned) { appPinned = p; Link.action("view.set", { controls: p === "shown" }); } });
    onState("layer", (l) => { if (state("view") === "synth" && appLayer !== null && l !== appLayer) { appLayer = l; Link.action("view.set", { layer: l }); } });
    timeSwitches();
  });

  /* Timing for the developer's log: log=1 in the address (the app adds it with COOLSYNTH_WEB_LOG=1, ScreenView.cpp), or
     timing=1 in a browser. Each view switch, layer switch and sound load is timed from the click or key that caused it
     (the arrival, where none came in the 1.5 s before) to its settled frame: the last frame that took 25 ms or more
     before six that took less. With it the native calls and events the page sent meanwhile. The app writes the line
     to its flight log ("web view play: ms, native calls (140, 3)"); Link.lastTiming holds it here. Off, nothing runs. */
  function timeSwitches() {
    if (!/[?&](log|timing)=1(&|$)/.test(location.search)) return;
    let input = 0, run = null;
    for (const t of ["pointerdown", "keydown"]) addEventListener(t, (ev) => { input = ev.timeStamp; }, true);
    const time = (what) => {
      if (measuring) return;
      if (run) { run.what += " + " + what; return; } // one input that changed two things: timed as one
      const now = performance.now(), t0 = input && now - input < 1500 ? input : now;
      run = { what, calls: Link.stats.calls };
      let last = now, quiet = 0, settled = 0;
      const frame = () => {
        const n = performance.now();
        if (n - last < 25 && settled) quiet++; else { quiet = 0; settled = n; }
        last = n;
        if (quiet < 6 && n - t0 < 10000) { requestAnimationFrame(frame); return; }
        const line = { timing: run.what, ms: Math.round(settled - t0), calls: Link.stats.calls - run.calls };
        run = null;
        Link.lastTiming = line;
        if (Link.live) Link.call("report", line);
      };
      requestAnimationFrame(frame);
    };
    let view = state("view"), layer = state("layer"), sound = null;
    onState("view", (v) => { if (v !== view) { view = v; time("view " + v); } });
    onState("layer", (l) => { if (l !== layer) { layer = l; time("layer " + l); } });
    Link.subscribe("sound", (s) => { const k = s.program + "|" + s.name; if (sound !== null && k !== sound) time("sound load"); sound = k; });
  }
})();
