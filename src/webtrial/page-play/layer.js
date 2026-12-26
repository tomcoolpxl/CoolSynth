/* The Layer lane (docs/design/web-ui-trial.md, "The Play view page"): its knobs marked data-layer show the picked
   layer's settings, pA. or pB. by the panel's state layer=; link.js binds them again when their setting= changes. The
   Layers card's Split is the split note (layer B's Low key, moved through layer.split with A's High key) in Split
   mode and the velocity split otherwise, as the app's Layers card (MainKnobs.cpp splitId, splitPlaces). The lane's name, "Layer {layer}", is the kit's. */
(function () {
  "use strict";
  // option layerlane (options.js): the same lane also heads the Synth view, as the panel's editor (D665); it is moved,
  // not copied, so one lane, its knobs and their bindings serve both views
  const layerLane = Options.declare("layerlane", {
    about: "With two layers, whether the Synth view starts with the Layer lane (Output, Range, Voices, Layers), as the panel's editor (D665)",
    values: { "play-only": "In the Play view only (today)", "synth-too": "Also the Synth view's first row (the panel, D665)" },
    default: "play-only",
    see: { view: "synth", sound: "3" },
  });
  Link.ready.then(() => {
    if (layerLane === "synth-too") {
      const lane = document.querySelector("cs-lane.layerlane"), home = lane.parentNode, after = lane.nextSibling, synth = document.getElementById("synthView");
      Play.onState("view", (v) => { if (v === "synth") synth.prepend(lane); else home.insertBefore(lane, after); });
    }
    Play.onState("layer", (layer) => {
      const p = layer === "B" ? "pB." : "pA.";
      for (const k of document.querySelectorAll("[data-layer][setting]")) {
        const now = k.getAttribute("setting"), want = now.replace(/^p[AB]\./, p);
        if (want !== now) k.setAttribute("setting", want);
      }
    });
    // in Split the split note moves B's Low key and A's High key under it as one undo step: its moves go to the link's
    // layer.split (data-link-moves, before setting= rebinds it)
    const split = document.getElementById("split");
    Link.on("part.mode", (e) => {
      if (e.absent) return;
      const byKey = e.text === "Split", want = byKey ? "pB.mix.keyLow" : "part.velSplit";
      if (split.getAttribute("setting") === want) return;
      if (byKey) split.dataset.linkMoves = "layer.split"; else split.removeAttribute("data-link-moves");
      split.setAttribute("setting", want);
    });
  });
})();
