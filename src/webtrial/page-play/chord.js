/* The Chord card's part that is no setting (docs/design/web-ui-trial.md, "The Play view page"), shown beside its
   settings while the card is wide (lanes.js, component.js): the chord's keys, the kit's cs-keys, two octaves from C3,
   the chord topic's notes on C lit, the root marked. The keys are drawn at their box's size (keys.js asKeyboard,
   data-fills-box), the box the token --chord-keys-w wide (style.css); the room they take in the card is that width and
   the margin the app keeps beside them. In a part that grows (a lane's cardPart grow, data-grow) the box is the room
   the card gives it: as many white keys as fit it at the token --chord-key-w, centred on the chord's notes, all of
   them shown however narrow; its least width --chord-keys-w. */
(function () {
  "use strict";
  const ROOM = 184; // the room the keys take in the wide card where nothing is laid out, as the app's (ClosedLid.h: wide 184 more)
  const C3 = 48;
  const WHITE = [0, 2, 4, 5, 7, 9, 11];
  const WHITE_OF = [0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6]; // a semitone's white key, a black one's the white under it
  const px = (v) => parseFloat(v);
  const token = (el, name) => (typeof getComputedStyle === "function" ? px(getComputedStyle(el).getPropertyValue(name)) : NaN);

  /* The room in the card: the keys' width as their box has it, and the margin beside them (the app's 184 less its 168
     keys: the token --space-16); a part that grows its least, the token --chord-keys-w (its insets are the card's). */
  function room(part) {
    if (part.hasAttribute("data-grow")) { const least = token(part, "--chord-keys-w"); return least > 0 ? least : ROOM; }
    const keys = part.querySelector("cs-keys");
    if (!keys || typeof getComputedStyle !== "function") return ROOM;
    const w = px(getComputedStyle(keys).width), margin = px(getComputedStyle(document.documentElement).getPropertyValue("--space-16"));
    return w > 0 && margin >= 0 ? w + margin : ROOM;
  }

  /* A part that grows: the white keys its box holds at --chord-key-w (never fewer than the chord spans), the first
     placed so the chord's notes are in the middle. The kit's keys start on a C, so they start on the C before and the
     keys before the first shown lie past the box's left edge (its overflow hidden), the keys as wide as all of them in
     shares of the box. Answers the first key shown, or null where nothing is laid out (a stand-in run). */
  function layout(keys, box, notes) {
    const W = box.clientWidth, kw = token(box, "--chord-key-w");
    if (!(W > 0) || !(kw > 0)) return null;
    const white = (n) => 7 * Math.floor(n / 12) + WHITE_OF[((n % 12) + 12) % 12];
    const lo = white(Math.min(...notes)), hi = white(Math.max(...notes));
    const n = Math.max(hi - lo + 1, Math.floor(W / kw));
    const start = Math.min(lo, Math.max(hi - n + 1, Math.round((lo + hi + 1 - n) / 2)));
    const octave = Math.floor(start / 7), skip = start - 7 * octave;
    const from = String(octave - 1), whites = String(skip + n); // the kit's from=: C of octave `from` is MIDI 12 * (from + 1)
    if (keys.getAttribute("from") !== from || keys.getAttribute("whites") !== whites) {
      keys.setAttribute("from", from); keys.setAttribute("whites", whites);
      if (keys.render) keys.render();
    }
    Object.assign(keys.style, { left: `calc(-100% * ${skip} / ${n})`, width: `calc(100% * ${skip + n} / ${n})` });
    return 12 * octave + WHITE[skip];
  }

  SynthComponent.definePart("chordKeys", {
    width: room,
    rank: 1, // under the Arp's pattern: in a tight row the keys hide first (tight=pattern-stays, strip.js)
    make(box) {
      const keys = document.createElement("cs-keys");
      for (const [k, v] of Object.entries({ class: "chordkeys", wheels: "none", from: "3", whites: "15", "keys-x": "0", "data-fills-box": "",
                                            hint: "The chord on C, its notes lit, the root marked" })) keys.setAttribute(k, v);
      box.append(keys);
      PlayKeys.asKeyboard(keys);
      const grows = box.hasAttribute("data-grow");
      let notes = new Set([C3]);
      const show = () => {
        const first = grows ? layout(keys, box, [...notes]) : null;
        PlayKeys.light(keys, notes);
        for (const k of PlayKeys.keysOf(keys)) {
          k.toggleAttribute("data-root", Number(k.dataset.note) === C3);
          // a black key before the first white shown would be cut at the box's edge: left out
          if (k.classList && k.classList.contains("cs-black")) k.hidden = first !== null && Number(k.dataset.note) < first;
        }
      };
      // a part that grows lays its keys out again when its box changes size
      const ro = grows && typeof ResizeObserver === "function" ? new ResizeObserver(() => show()) : null;
      if (ro) ro.observe(box);
      const stop = Link.subscribe("chord", (c) => {
        notes = new Set((c.semitones && c.semitones.length ? c.semitones : [0]).map((s) => C3 + s));
        show();
      });
      return () => { if (ro) ro.disconnect(); if (stop) stop(); };
    },
  });
})();
