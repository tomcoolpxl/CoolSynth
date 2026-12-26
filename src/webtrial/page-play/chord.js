/* The Chord card's part that is no setting (docs/design/web-ui-trial.md, "The Play view page"), shown beside its
   settings while the card is wide (lanes.js, component.js): the chord's keys, the kit's cs-keys, two octaves from C3,
   the chord topic's notes on C lit, the root marked. */
(function () {
  "use strict";
  const ROOM = 184; // the room the keys take in the wide card, as the app's (ClosedLid.h: wide 184 more)
  const C3 = 48;

  SynthComponent.definePart("chordKeys", {
    width: ROOM,
    make(box) {
      const keys = document.createElement("cs-keys");
      for (const [k, v] of Object.entries({ class: "chordkeys", wheels: "none", from: "3", whites: "15", "keys-x": "0", "keys-right": "168",
                                            hint: "The chord on C, its notes lit, the root marked" })) keys.setAttribute(k, v);
      box.append(keys);
      let notes = new Set([C3]);
      const show = () => {
        PlayKeys.light(keys, notes);
        for (const k of PlayKeys.keysOf(keys)) k.toggleAttribute("data-root", Number(k.dataset.note) === C3);
      };
      return Link.subscribe("chord", (c) => {
        notes = new Set((c.semitones && c.semitones.length ? c.semitones : [0]).map((s) => C3 + s));
        show();
      });
    },
  });
})();
