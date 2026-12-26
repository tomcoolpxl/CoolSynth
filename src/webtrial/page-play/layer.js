/* The Layer lane (docs/design/web-ui-trial.md, "The Play view page"): its knobs marked data-layer show the picked
   layer's settings, pA. or pB. by the panel's state layer=; link.js binds them again when their setting= changes. The
   Layers card's Split is the split note (layer B's Low key, moved through layer.split with A's High key) in Split
   mode and the velocity split otherwise, as the app's Layers card (MainKnobs.cpp splitId, splitPlaces). The lane's name, "Layer {layer}", is the kit's. */
(function () {
  "use strict";
  Link.ready.then(() => {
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
