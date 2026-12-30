/* The lanes of cards the synth describes (docs/design/screen.md, "The Play view page"): the Layer lane, the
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
      cardPart: { name: "chordKeys", hint: "its keys beside it" }, attrs: { "idle-when": "chord:off" } },
  ];

  /* The Layer lane at a lane's height where the facts serve it (ViewState.h lane and laneTopPad), as the slot lanes:
     its cards the lane less a card's distance from its top and foot twice, that distance its padding over and under
     them, so its cards have the slot cards' room under their value line (1.0.0-rc.1's feedback; the panel's 91 in 99
     left the value line half a pixel past the card's foot): 98 with 2 over and under (1.0.0-rc.2's feedback) */
  function layerAtPanel() {
    const m = (window.CS_FACTS && window.CS_FACTS.looks && window.CS_FACTS.looks.measures) || {};
    const lane = Number(m["designHeights::lane"]), pad = Number(m["designHeights::laneTopPad"]);
    if (!isFinite(lane) || !isFinite(pad)) return;
    LAYER.frame = Object.assign({}, LAYER_FRAME, { height: lane - 2 * pad });
    LAYER.pad = pad;
  }

  Link.ready.then(() => {
    layerAtPanel();
    const play = document.querySelector('.view[data-view="play"]');
    // under the Play view's lens and knobs (pinned.js, lens.js; the view's CSS order puts it first)
    // the Layer row, then the Arp a row of its own the whole width. The
    // Layer row is the Layer lane's place in every view: Layer at its left as wide as its cards (hug; the whole row
    // alone), the Chord only in the Play view, taking the rest to the row's right edge (fill), its keys the card's
    // part that grows into it (cardPart grow). In the Play view both lanes' cards are fixed open (open=): the Voices
    // card with its rest settings, the Chord with its keys, no arrow, never folded. The Arp beside the views, shown in
    // the Play view (when=), and measured with it by the fit (shared/editor.js, a part of the views' area that belongs
    // to a view). Where the Layer row cannot hold both with their cards whole (Unison's wider Voices card, a second
    // layer's cards), the Chord moves to the Arp row's end (movesTo), at its own width there.
    // The Arp and the Chord fold by the eye at their tag's foot, as the Synth view's lanes (fold, strip.js).
    // The Arp's pattern is beside the stage lens, under the faders (the owner's pick, 27 December): a plate of its own
    // that lens.js puts in the column beside the lens (data-beside), the Arp's title on it in the lane's hue, idle as
    // the lane is; the lane's parts go in it (partsIn), so the Arp row holds its card alone
    const [ARP, CHORD] = PLAY;
    const inPlay = (d, more) => Object.assign({}, d, more, { fold: true, attrs: Object.assign({ when: "view:play" }, d.attrs) });
    SynthStrip.build(play.parentElement, [[Object.assign({}, LAYER, { open: "view:play", fill: false, hug: true }),
      inPlay(CHORD, { open: "view:play", fill: true, movesTo: ARP.id, cardPart: Object.assign({}, CHORD.cardPart, { grow: true }) })]], play);
    const plate = document.createElement("cs-plate");
    for (const [k, v] of Object.entries({ class: "side-plate", id: "arpWindow", part: "arpWindow", "data-beside": "lens" })) plate.setAttribute(k, v);
    const title = document.createElement("span");
    title.className = "side-title";
    title.textContent = "Arp";
    plate.append(title);
    play.append(plate);
    // the room the Arp row leaves past its card goes into the spacing of its controls (spread, strip.js)
    const lanes = SynthStrip.build(play.parentElement, [[inPlay(ARP, { growParts: true, partsIn: plate.id, spread: true })]], play);
    if (window.ArpView) ArpView.attach(plate, title, lanes[ARP.id]); // the Arp's large view: a click on the window, its button, the lane's tag (arp.js)
  });
})();
