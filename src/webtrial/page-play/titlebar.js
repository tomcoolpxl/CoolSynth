/* The title bar's parts that are no setting (docs/design/web-ui-trial.md, "The Play view page"): the tempo from the
   tempo topic, dragged as a knob (tempo.set, a double-click 120); undo and redo (dim from the sound topic); Panic;
   the reading (the load topic); Layer B as "+ Layer B" while there is none. Play, Synth and Matrix are the kit's
   sets="view:..." buttons (page.js takes a change to the app); Matrix stays dim, its view is not on the page. */
(function () {
  "use strict";
  Link.ready.then(() => {
    const bar = document.querySelector("cs-topbar");
    const q = (sel) => bar.querySelector(sel);

    // the tempo: its words, and a drag up or down, 2 px a BPM (Shift: 0.1 a pixel), 40 to 240
    const tempo = q(".cs-tempo");
    let bpm = 120, dragging = false;
    const showTempo = (x) => { tempo.firstChild.textContent = x.toFixed(1); };
    Link.subscribe("tempo", (t) => { bpm = t.bpm; if (!dragging) showTempo(bpm); });
    tempo.addEventListener("pointerdown", (ev) => {
      if (ev.button !== 0) return;
      tempo.setPointerCapture(ev.pointerId);
      dragging = true;
      let last = ev.clientY, now = bpm;
      const move = (e) => {
        now = Math.min(240, Math.max(40, now + (last - e.clientY) * (e.shiftKey ? 0.1 : 0.5)));
        last = e.clientY;
        showTempo(now);
        Link.action("tempo.set", { bpm: Math.round(now * 10) / 10 });
      };
      const up = () => { dragging = false; tempo.removeEventListener("pointermove", move); tempo.removeEventListener("pointerup", up); };
      tempo.addEventListener("pointermove", move);
      tempo.addEventListener("pointerup", up);
    });
    tempo.addEventListener("dblclick", () => Link.action("tempo.set", { bpm: 120 }));

    // undo, redo and Panic: the link's actions; undo and redo dim with nothing to take back or do again
    const undo = q('[part="undo"]'), redo = q('[part="redo"]');
    undo.addEventListener("click", () => Link.action("undo"));
    redo.addEventListener("click", () => Link.action("redo"));
    q('[part="play.panic"]').addEventListener("click", () => Link.action("panic"));
    const gear = q('[part="prefs"]'); // the Preferences are the app's, left out here
    gear.setAttribute("dim", "");
    gear.setAttribute("hint", "Preferences: in the app only");
    Link.subscribe("sound", (s) => {
      undo.toggleAttribute("dim", !s.canUndo);
      redo.toggleAttribute("dim", !s.canRedo);
    });

    // the reading: the voices playing of the limit, and the audio thread's load
    const load = q(".cs-load");
    Link.subscribe("load", (l) => { load.textContent = `${l.voices}/${l.voiceLimit} voices · CPU ${l.cpu}%`; });

    // Layer B: "+ Layer B", dim and still, while there is no layer B (adding one is the app's)
    const b = document.getElementById("layerB");
    Play.onState("layers", (v) => {
      const two = v === "two";
      b.textContent = two ? "Layer B" : "+ Layer B";
      b.toggleAttribute("dim", !two);
      if (two) b.setAttribute("sets", "layer:B"); else b.removeAttribute("sets");
    });
  });
})();
