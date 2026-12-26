/* The lanes of cards the synth describes (docs/design/web-ui-trial.md, "The Play view page"): the Layer lane, the
   first row under the top card in the Play view and the Synth view alike, and the Play view's Arp and Chord lanes.
   Each is a description for the one strip part (strip.js, holds "topic"); its cards are the synth's, from the link's
   topics layerLane, arpLane and chordLane, made in LinkBridge.cpp from the panel's own tables (mainKnobs::layerSettings
   and its rule of which cards show; mainKnobs::playCardGroups, ArpBox's groups and captions), each the one component
   part in its card view (component.js). Nothing here names a setting. What is no setting is a declared part: the
   Arp's pattern at the lane's end (arp.js), the Chord's keys beside its settings while it is wide (chord.js). */
(function () {
  "use strict";
  // the kit card's frame: the voices card as panel.html's Layer lane lays it out, its controls a pitch apart; the lid
  // closed's card for the Arp and the Chord (ClosedLid.h: knobs 27 down, the card 85 high, no name)
  const LAYER_FRAME = { "knob-x": 34, "knob-y": 40, pitch: 54, height: 92 };
  const PLAY_FRAME = { "knob-x": 30, "knob-y": 27, pitch: 54, height: 85 };

  const LAYER = {
    id: "layerLane", kind: "voices", title: "Layer {layer}", part: "lane.layer", holds: "topic", topic: "layerLane", fold: false, fill: true,
    cards: "layer", frame: LAYER_FRAME,
    // the picked layer's cards
    cardsOf: (d) => (d.layers.find((l) => l.letter === Play.state("layer")) || d.layers[0]).cards,
    watch: (redo) => Play.onState("layer", redo),
  };
  const PLAY = [
    { id: "arpLane", kind: "arp", part: "lane.arp", holds: "topic", topic: "arpLane", fold: false, fill: true, cards: "arp", frame: PLAY_FRAME,
      parts: ["arpPattern"], attrs: { "idle-when": "arp:off" } },
    { id: "chordLane", kind: "chord", part: "lane.chord", holds: "topic", topic: "chordLane", fold: false, cards: "chord", frame: PLAY_FRAME,
      cardPart: { name: "chordKeys", hint: "The Chord with its keys beside it" }, attrs: { "idle-when": "chord:off" } },
  ];

  Link.ready.then(() => {
    const play = document.querySelector('.view[data-view="play"]');
    if (Options.get("play") === "picture") {
      // picture and knobs: the Arp a row of its own, the whole width as today, the Play view's last (under the lens and
      // the knobs, pinned.js and lens.js); after the view the Layer and the Chord side by side in one row (a strip row:
      // they share its width, their cards narrowed and folded by the one fitting pass), the Layer lane's place in every
      // view, the Chord there only in the Play view. The Arp inside the view, so the fit measures it in every view
      // (shared/editor.js); the Layer row as high with the Chord as without (the cards' one height)
      const [ARP, CHORD] = PLAY;
      SynthStrip.build(play.parentElement, [[LAYER, Object.assign({}, CHORD, { attrs: Object.assign({ when: "view:play" }, CHORD.attrs) })]], play);
      SynthStrip.build(play, [ARP]);
      return;
    }
    SynthStrip.build(play.parentElement, [LAYER], play);
    SynthStrip.build(play.querySelector("cs-closed"), PLAY);
  });
})();
