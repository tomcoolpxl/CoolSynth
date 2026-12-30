/* The title bar's parts that are no setting (docs/design/screen.md, "The Play view page"): the tempo from the
   tempo topic, dragged as a knob in the app (tempo.set), the host's and still in a host; undo and redo (dim from the
   sound topic); Panic; the reading (the load topic); Layer B as "+ Layer B" while there is none (layer.add). Play,
   Synth and Matrix are the kit's sets="view:..." buttons (page.js takes a change to the app). The Arp button is the kit's arplamp, bound by its setting= as any control. */
(function () {
  "use strict";
  /* A title bar switch with a lamp, as the Arp button: its face stays the bar's button, only the lamp lights (on= on
     it; panel-look.css draws both the same). keys.js's Keys and hints.js's "?" are made with it; the tools reach them
     by their part. The caller places it and sets on= and the hint. */
  window.BarLamp = (part, words) => {
    const b = document.createElement("cs-button");
    b.className = "bar-switch";
    b.setAttribute("part", part);
    const lamp = document.createElement("span");
    lamp.className = "bar-lamp";
    b.append(lamp, words);
    return b;
  };
  Link.ready.then(() => {
    const bar = document.querySelector("cs-topbar");
    const q = (sel) => bar.querySelector(sel);

    // the tempo, as the panel's (TempoWell): in the app its own, dragged (the topic's range over its dragPixels, Shift
    // fineDragPixels), the wheel (wheelStep, Shift fineWheelStep), a double-click its reset; in a host the host's, read
    // only (settable false). Every number from the tempo topic; the newest drag value goes once a frame
    const tempo = q(".cs-tempo");
    let t = null, dragging = false, want = null;
    const showTempo = (x) => { tempo.firstChild.textContent = x.toFixed(1); };
    const shown = () => (t.settable ? t.app : t.bpm);
    Link.subscribe("tempo", (x) => {
      t = x;
      tempo.classList.toggle("fixed", !t.settable);
      if (!dragging) showTempo(shown());
    });
    const send = (bpm) => {
      const first = want === null;
      want = Math.min(t.high, Math.max(t.low, bpm));
      showTempo(want);
      if (first) requestAnimationFrame(() => { Link.action("tempo.set", { bpm: Math.round(want * 10) / 10 }); want = null; });
    };
    tempo.addEventListener("pointerdown", (ev) => {
      if (ev.button !== 0 || !t || !t.settable) return;
      tempo.setPointerCapture(ev.pointerId);
      dragging = true;
      let last = ev.clientY, now = shown();
      const move = (e) => {
        now = Math.min(t.high, Math.max(t.low, now + ((last - e.clientY) * (t.high - t.low)) / (e.shiftKey ? t.fineDragPixels : t.dragPixels)));
        last = e.clientY;
        send(now);
      };
      const up = () => { dragging = false; tempo.removeEventListener("pointermove", move); tempo.removeEventListener("pointerup", up); };
      tempo.addEventListener("pointermove", move);
      tempo.addEventListener("pointerup", up);
    });
    tempo.addEventListener("wheel", (ev) => {
      if (!t || !t.settable || !ev.deltaY) return;
      ev.preventDefault();
      send((want !== null ? want : shown()) + Math.sign(-ev.deltaY) * (ev.shiftKey ? t.fineWheelStep : t.wheelStep));
    }, { passive: false });
    tempo.addEventListener("dblclick", () => { if (t && t.settable) send(t.reset); });

    // undo, redo and Panic: the link's actions; undo and redo dim with nothing to take back or do again
    const undo = q('[part="undo"]'), redo = q('[part="redo"]');
    undo.addEventListener("click", () => Link.action("undo"));
    redo.addEventListener("click", () => Link.action("redo"));
    q('[part="play.panic"]').addEventListener("click", () => Link.action("panic"));
    // the gear opens Preferences, the logo About (prefs.js)
    Link.subscribe("sound", (s) => {
      undo.toggleAttribute("dim", !s.canUndo);
      redo.toggleAttribute("dim", !s.canRedo);
    });

    // the reading: the voices playing of the limit, and the audio thread's load
    const load = q(".cs-load");
    Link.subscribe("load", (l) => { load.textContent = `${l.voices}/${l.voiceLimit} voices · CPU ${l.cpu}%`; });

    // Layer B: "+ Layer B" while there is none; a click adds it (the link's layer.add, the panel's "+ Layer B") and
    // picks it once the chain has it
    const b = document.getElementById("layerB");
    let adding = false;
    Play.onState("layers", (v) => {
      const two = v === "two";
      b.textContent = two ? "Layer B" : "+ Layer B";
      if (two) b.setAttribute("sets", "layer:B"); else b.removeAttribute("sets");
      if (two && adding) { adding = false; Play.set("layer", "B"); }
    });
    b.addEventListener("click", () => {
      if (Play.state("layers") === "two") return;
      Link.act("layer.add", {}, "Layer B").then((r) => { if (r && r.ok && r.added) { adding = true; if (Play.state("layers") === "two") { adding = false; Play.set("layer", "B"); } } });
    });

    /* A layer's menu on a right click of its button (the panel's Editor::showLayerMenu): its rows the synth's
       (layer.menu), in their columns by each row's head, a dim row its reason at the right; a pick the synth's to do
       (layer.do), what it did on the hint line (its notice). Layer B's only while there is one. */
    const layerMenu = (L, opener) => Link.act("layer.menu", { layer: L }, "Layer menu").then((m) => {
      if (!m || m.ok === false) return;
      const items = m.rows.map((r) => (r.rule ? { rule: true, head: r.head } : { name: r.name, head: r.head, key: r.note, dim: r.dim, chosen: r.ticked, row: r }));
      // each column under its own head (the layer's, then "Copy one card to Layer B"), so the menu has none of its own
      SynthComponent.menu(opener, "", items, (name, it) => Link.act("layer.do", { layer: L, key: it.row.key }, name), { open: true });
    });
    for (const [L, sel] of [["A", '[part="tab.layerA"]'], ["B", '[part="tab.layerB"]']]) {
      const el = q(sel);
      el.setAttribute("hint", el.getAttribute("hint") + " \u00B7 right-click: menu");
      el.addEventListener("contextmenu", (ev) => {
        if (ev.preventDefault) ev.preventDefault();
        if (L === "B" && Play.state("layers") !== "two") return;
        layerMenu(L, el);
      });
    }
  });
})();
