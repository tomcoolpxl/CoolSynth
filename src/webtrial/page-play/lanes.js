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
  /* The option arpwindow (options.js; the owner chooses): where the Arp's pattern sits in picture and knobs' Play view.
     row: at the Arp row's end, the room its card leaves (as before). beside: in a plate of its own beside the stage lens,
     under the faders (lens.js, a part beside the lens), the Arp's title on it in the lane's hue, idle as the lane is; the
     Arp row then holds its card alone. Nothing changes in the Synth view or in today's Play view. */
  const ARP_WINDOW = Options.declare("arpwindow", {
    about: "Where the Arp's pattern window sits",
    values: { row: "In the Arp row", beside: "Beside the scope" },
    default: "row",
    see: { sound: "4", "opt.play": "picture" },
  });
  const PLAY = [
    { id: "arpLane", kind: "arp", part: "lane.arp", holds: "topic", topic: "arpLane", fold: false, fill: true, cards: "arp", frame: PLAY_FRAME,
      parts: ["arpPattern"], attrs: { "idle-when": "arp:off" } },
    { id: "chordLane", kind: "chord", part: "lane.chord", holds: "topic", topic: "chordLane", fold: false, cards: "chord", frame: PLAY_FRAME,
      cardPart: { name: "chordKeys", hint: "The Chord with its keys beside it" }, attrs: { "idle-when": "chord:off" } },
  ];

  /* The Layer lane at the panel's height where the facts serve it (ViewState.h layerLane, Rack.cpp laneTopPad; the
     made-up synth serves them, shared/link-fake.js): its cards the lane less a card's distance from its top and foot
     twice (the panel's 91 in 99), that distance its padding over and under them */
  function layerAtPanel() {
    const m = (window.CS_FACTS && window.CS_FACTS.looks && window.CS_FACTS.looks.measures) || {};
    const lane = Number(m["designHeights::layerLane"]), pad = Number(m["designHeights::laneTopPad"]);
    if (!isFinite(lane) || !isFinite(pad)) return;
    LAYER.frame = Object.assign({}, LAYER_FRAME, { height: lane - 2 * pad });
    LAYER.pad = pad;
  }

  Link.ready.then(() => {
    layerAtPanel();
    const play = document.querySelector('.view[data-view="play"]');
    if (Options.get("play") === "picture") {
      // picture and knobs: under the Play view's lens and knobs (pinned.js, lens.js; the view's CSS order puts it first)
      // the Layer row, then the Arp a row of its own the whole width, its pattern taking the room its card leaves. The
      // Layer row is the Layer lane's place in every view: Layer at its left as wide as its cards (hug; the whole row
      // alone), the Chord only in the Play view, taking the rest to the row's right edge (fill), its keys the card's
      // part that grows into it (cardPart grow). In the Play view both lanes' cards are fixed open (open=): the Voices
      // card with its rest settings, the Chord with its keys, no arrow, never folded. The Arp beside the views, shown in
      // the Play view (when=), and measured with it by the fit (shared/editor.js, a part of the views' area that belongs
      // to a view). Where the Layer row cannot hold both with their cards whole (Unison's wider Voices card, a second
      // layer's cards), the Chord moves to the Arp row's end (movesTo), at its own width there, the pattern the room left.
      // The Arp and the Chord fold by the eye at their tag's foot, as the Synth view's lanes (fold, strip.js)
      const [ARP, CHORD] = PLAY;
      const inPlay = (d, more) => Object.assign({}, d, more, { fold: true, attrs: Object.assign({ when: "view:play" }, d.attrs) });
      SynthStrip.build(play.parentElement, [[Object.assign({}, LAYER, { open: "view:play", fill: false, hug: true }),
        inPlay(CHORD, { open: "view:play", fill: true, movesTo: ARP.id, cardPart: Object.assign({}, CHORD.cardPart, { grow: true }) })]], play);
      // beside: the pattern's plate, which lens.js puts beside the lens under the faders (data-beside), the lane's parts in it
      let arp = inPlay(ARP, { growParts: true });
      if (ARP_WINDOW === "beside") {
        const plate = document.createElement("cs-plate");
        for (const [k, v] of Object.entries({ class: "side-plate", id: "arpWindow", part: "arpWindow", "data-beside": "lens" })) plate.setAttribute(k, v);
        const title = document.createElement("span");
        title.className = "side-title";
        title.textContent = "Arp";
        plate.append(title);
        play.append(plate);
        arp = Object.assign(arp, { partsIn: plate.id });
      }
      SynthStrip.build(play.parentElement, [[arp]], play);
      return;
    }
    SynthStrip.build(play.parentElement, [LAYER], play);
    SynthStrip.build(play.querySelector("cs-closed"), PLAY);
  });
})();
