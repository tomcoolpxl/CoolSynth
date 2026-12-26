/* The Layer lane (docs/design/web-ui-trial.md, "The Play view page"): the home of the picked layer's own settings, the
   first row under the top card in the Play view and the Synth view alike, with one layer too. Its cards and their
   settings are the synth's: the link's topic layerLane, made in LinkBridge.cpp from the panel's own table
   (mainKnobs::layerSettings) and its rule of which cards show (one layer: Output and Voices; two: also Range and
   Layers), Unison's settings while Mode is Unison and the Split knob by the Layer Mode. Nothing here names a card or a
   setting: each card is the one component part in its card view (component.js), its main settings first, its rest
   behind its wide arrow; a setting with moves= sends its moves through that action (the Split note in Split,
   layer.split). A card is made again only when its description changed; the others stay, a drag in them held. The
   lane's name, "Layer {layer}", is the kit's. */
(function () {
  "use strict";
  // the lane's card frame: the kit's voices card as panel.html's Layer lane lays it out, its controls a pitch apart;
  // its width the kit's, from its controls (a wide one grows)
  const CARD_FRAME = { "knob-x": 34, "knob-y": 40, pitch: 54, height: 92 };

  Link.ready.then(() => {
    const lane = document.querySelector("cs-lane.layerlane");
    const made = new Map(); // code -> { el, text, stop }

    function card(c) {
      const m = SynthComponent.make({ name: c.name, settings: c.settings }, "card",
        { kind: "voices", key: "layer." + c.code, attrs: Object.assign({ part: "layer." + c.code.toLowerCase(), "data-code": c.code }, CARD_FRAME) });
      return { el: m.el, wire: m.wire };
    }

    let lanes = null;
    function show() {
      if (!lanes) return;
      const of = lanes.layers.find((l) => l.letter === Play.state("layer")) || lanes.layers[0];
      const wire = [];
      const els = of.cards.map((c) => {
        const text = JSON.stringify(c), have = made.get(c.code);
        if (have && have.text === text) return have.el;
        const m = card(c), entry = { el: m.el, text, stop: () => {} };
        if (have) { have.stop(); lane.insertBefore(m.el, have.el); have.el.remove(); } // in its place: no gap
        made.set(c.code, entry);
        wire.push(() => { entry.stop = m.wire(); });
        return m.el;
      });
      for (const [code, m] of made) if (!of.cards.some((c) => c.code === code)) { m.stop(); m.el.remove(); made.delete(code); }
      els.forEach((el, i) => { const at = lane.querySelectorAll(":scope > cs-card")[i]; if (at !== el) lane.insertBefore(el, at || null); });
      wire.forEach((w) => w());
      if (lane.render) lane.render();
      SynthStrip.foldRow(lane); // more cards than its width: the strips' own rule (strip.js, cardrows)
    }
    SynthStrip.follow(lane);

    Link.subscribe("layerLane", (d) => { lanes = d; show(); });
    Play.onState("layer", show);
  });
})();
