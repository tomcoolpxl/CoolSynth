/* The Chord lane's parts that are no setting (docs/design/web-ui-trial.md, "The Play view page"): its › makes the
   card wide, as the app's does, with the chord's keys beside its settings (the kit's cs-keys, two octaves from C3):
   the chord topic's notes on C lit, the root marked. The wide state is the page's own (chordwide=). */
(function () {
  "use strict";
  const NORMAL = 259, WIDE = 443; // the app's 238 and its 21 side column; wide 184 more (ClosedLid.h)
  const C3 = 48;

  Link.ready.then(() => {
    const card = document.getElementById("chordCard"), keys = document.getElementById("chordKeys");
    let notes = new Set([C3]);
    const show = () => {
      PlayKeys.light(keys, notes);
      for (const k of PlayKeys.keysOf(keys)) k.toggleAttribute("data-root", Number(k.dataset.note) === C3);
    };
    Link.subscribe("chord", (c) => {
      notes = new Set((c.semitones && c.semitones.length ? c.semitones : [0]).map((s) => C3 + s));
      show();
    });
    Play.onState("chordwide", (v) => {
      card.setAttribute("width", v === "on" ? WIDE : NORMAL);
      card.render();
      show();
    });
  });
})();
