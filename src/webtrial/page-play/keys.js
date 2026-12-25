/* The keys (docs/design/web-ui-trial.md, "The Play view page"): the kit's cs-keys, played with the mouse through the
   link's actions note.on and note.off, louder the lower on a key the press lands (as the app's keys), a drag across
   them glides from key to key; the keys held, the page's or the synth's, lit from the keys topic. The wheels are the
   kit's, drawn still. window.PlayKeys.number(el) gives any cs-keys' spans their MIDI note (data-note), for chord.js. */
(function () {
  "use strict";
  const WHITE = [0, 2, 4, 5, 7, 9, 11];

  /* The kit draws the white keys first, then the black ones (none after E and B); C of octave `from` is MIDI
     12 * (from + 1), so the app's C0 is 12. */
  function number(el) {
    const from = Number(el.getAttribute("from") || 2), base = 12 * (from + 1);
    const whites = [...el.querySelectorAll(".cs-white")], blacks = [...el.querySelectorAll(".cs-black")];
    whites.forEach((k, i) => { k.dataset.note = base + 12 * Math.floor(i / 7) + WHITE[i % 7]; });
    let j = 0;
    for (let i = 0; i < whites.length - 1; i++) {
      if (i % 7 === 2 || i % 7 === 6) continue;
      if (blacks[j]) blacks[j++].dataset.note = base + 12 * Math.floor(i / 7) + WHITE[i % 7] + 1;
    }
  }
  function keysOf(el) {
    const first = el.querySelector(".cs-white");
    if (first && first.dataset.note === undefined) number(el);
    return el.querySelectorAll("[data-note]");
  }
  function light(el, notes) {
    for (const k of keysOf(el)) k.toggleAttribute("lit", notes.has(Number(k.dataset.note)));
  }
  window.PlayKeys = { number, keysOf, light };

  Link.ready.then(() => {
    const keys = document.getElementById("keys");
    let held = new Set(), mine = null, pointer = null;
    const show = () => light(keys, mine === null ? held : new Set([...held, mine]));
    Link.subscribe("keys", (k) => { held = new Set(k.held); show(); });

    const keyAt = (x, y) => { const el = document.elementFromPoint(x, y); return el && el.closest && keys.contains(el) ? el.closest("[data-note]") : null; };
    const velocityOf = (key, y) => {
      const r = key.getBoundingClientRect();
      return Math.max(1, Math.min(127, Math.round(20 + 107 * (y - r.top) / Math.max(1, r.height))));
    };
    const press = (key, y) => {
      mine = Number(key.dataset.note);
      Link.action("note.on", { note: mine, velocity: velocityOf(key, y) });
      show();
    };
    const lift = () => {
      if (mine === null) return;
      Link.action("note.off", { note: mine });
      mine = null;
      show();
    };

    keys.addEventListener("pointerdown", (ev) => {
      if (ev.button !== 0) return;
      keysOf(keys);
      const key = ev.target.closest("[data-note]");
      if (!key) return;
      ev.preventDefault();
      pointer = ev.pointerId;
      keys.setPointerCapture(pointer);
      press(key, ev.clientY);
    });
    keys.addEventListener("pointermove", (ev) => {
      if (ev.pointerId !== pointer || mine === null) return;
      const key = keyAt(ev.clientX, ev.clientY);
      if (key && Number(key.dataset.note) !== mine) { lift(); press(key, ev.clientY); }
    });
    const up = (ev) => { if (ev.pointerId === pointer) { pointer = null; lift(); } };
    keys.addEventListener("pointerup", up);
    keys.addEventListener("pointercancel", up);
    keys.addEventListener("lostpointercapture", up);
  });
})();
