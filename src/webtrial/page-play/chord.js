/* The Chord card's part that is no setting (docs/design/web-ui-trial.md, "The Play view page"), shown beside its
   settings while the card is wide (lanes.js, component.js): the chord's keys, the kit's cs-keys, two octaves from C3,
   the chord topic's notes on C lit, the root marked. The keys are drawn at their box's size (keys.js asKeyboard,
   data-fills-box), the box the token --chord-keys-w wide (style.css); the room they take in the card is that width and
   the margin the app keeps beside them. */
(function () {
  "use strict";
  const ROOM = 184; // the room the keys take in the wide card where nothing is laid out, as the app's (ClosedLid.h: wide 184 more)
  const C3 = 48;
  const px = (v) => parseFloat(v);

  /* The room in the card: the keys' width as their box has it, and the margin beside them (the app's 184 less its 168
     keys: the token --space-16). */
  function room(part) {
    const keys = part.querySelector("cs-keys");
    if (!keys || typeof getComputedStyle !== "function") return ROOM;
    const w = px(getComputedStyle(keys).width), margin = px(getComputedStyle(document.documentElement).getPropertyValue("--space-16"));
    return w > 0 && margin >= 0 ? w + margin : ROOM;
  }

  SynthComponent.definePart("chordKeys", {
    width: room,
    make(box) {
      const keys = document.createElement("cs-keys");
      for (const [k, v] of Object.entries({ class: "chordkeys", wheels: "none", from: "3", whites: "15", "keys-x": "0", "data-fills-box": "",
                                            hint: "The chord on C, its notes lit, the root marked" })) keys.setAttribute(k, v);
      box.append(keys);
      PlayKeys.asKeyboard(keys);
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
