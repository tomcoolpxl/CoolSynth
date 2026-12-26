/* The Layer lane (docs/design/web-ui-trial.md, "The Play view page"): the home of the picked layer's own settings, the
   first row under the top card in the Play view and the Synth view alike, with one layer too. Its cards and their
   settings are the synth's: the link's topic layerLane, made in LinkBridge.cpp from the panel's own table
   (mainKnobs::layerSettings) and its rule of which cards show (one layer: Output and Voices; two: also Range and
   Layers), Unison's settings while Mode is Unison and the Split knob by the Layer Mode. Nothing here names a card or a
   setting: a card shows its main settings in their order, each bound by its setting= through link.js; a setting with
   moves= sends its moves through that action (the Split note in Split, layer.split). A card is made again only when its
   description changed; the others stay, a drag in them held. The lane's name, "Layer {layer}", is the kit's. */
(function () {
  "use strict";
  // the lane's card frame: the kit's voices card as panel.html's Layer lane lays it out, its controls a pitch apart
  const CARD_FRAME = { kind: "voices", nodot: "", noclose: "", nochoose: "", nofold: "", picture: "none", arrows: "none",
                       "knob-x": 34, "knob-y": 40, pitch: 54, width: 230, height: 92 };
  // the Play view's upright switches: the Arp's and the Chord's width (index.html, span=)
  const PILL_SPAN = "0.8889";
  const make = (tag, attrs) => { const e = document.createElement(tag); for (const k in attrs) if (attrs[k] !== null && attrs[k] !== undefined) e.setAttribute(k, attrs[k]); return e; };

  function control(s) {
    const moves = s.moves ? { "data-link-moves": s.moves } : {};
    if (s.control === "switch") {
      const choices = s.choices && s.choices.length ? s.choices : ["Off", "On"];
      return make("cs-switch", Object.assign({ variant: "pill", span: PILL_SPAN, setting: s.id, name: s.name, options: choices.join("|"),
                                               labels: choices.map(SynthComponent.shortWord).join("|"), hint: s.wholeName }, moves));
    }
    return make("cs-knob", Object.assign({ setting: s.id, name: s.name }, moves));
  }

  // a card, not yet in the page: its controls in it before the kit builds it
  function card(c) {
    const el = make("cs-card", Object.assign({ name: c.name, part: "layer." + c.code.toLowerCase(), "data-code": c.code }, CARD_FRAME));
    for (const s of c.settings.filter((x) => x.main)) el.append(control(s));
    return el;
  }

  Link.ready.then(() => {
    const lane = document.querySelector("cs-lane.layerlane");
    const made = new Map(); // code -> { el, text }
    let lanes = null;

    function show() {
      if (!lanes) return;
      const of = lanes.layers.find((l) => l.letter === Play.state("layer")) || lanes.layers[0];
      const els = of.cards.map((c) => {
        const text = JSON.stringify(c), have = made.get(c.code);
        if (have && have.text === text) return have.el;
        const el = card(c);
        if (have) { lane.insertBefore(el, have.el); have.el.remove(); } // in its place: no gap
        made.set(c.code, { el, text });
        return el;
      });
      for (const [code, m] of made) if (!of.cards.some((c) => c.code === code)) { m.el.remove(); made.delete(code); }
      els.forEach((el, i) => { const at = lane.querySelectorAll(":scope > cs-card")[i]; if (at !== el) lane.insertBefore(el, at || null); });
      if (lane.render) lane.render();
    }

    Link.subscribe("layerLane", (d) => { lanes = d; show(); });
    Play.onState("layer", show);
  });
})();
