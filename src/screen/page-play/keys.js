/* The keys (docs/design/screen.md, "The Play view page"): the kit's cs-keys, played with the mouse through the
   link's actions note.on and note.off, louder the lower on a key the press lands (as the app's keys), a drag across
   them glides from key to key; lit from the keys topic: the keys held (the page's, the panel's, a keyboard's) and the
   note each arp plays now. Where they start follows the topic's first key (the panel's KeysRow::firstShown: C0 moved
   by the octave shift); the octave's ‹ › in the hint line move it (keys.octave). While the Chord's Learn listens
   (the topic's learn) a press puts the key's note into the chord or takes it out again (chord.learnKey), no glide: the
   keys in it stay down in the synth until Learn is clicked again, which stores them. The wheels as the panel's strips:
   Pitch springs back to the middle on release, Mod stays; dragged up or down, sent as a keyboard's wheels
   (wheel.pitch, wheel.mod), drawn where the sound heard them, their words the panel's. window.PlayKeys.number(el)
   gives any cs-keys' spans their MIDI note (data-note), for chord.js. */
(function () {
  "use strict";
  const WHITE = [0, 2, 4, 5, 7, 9, 11];
  const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
  const noteName = (n) => NAMES[((n % 12) + 12) % 12] + (Math.floor(n / 12) - 1); // the app's C0 is 12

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

  /* Every cs-keys of the page drawn as a real keyboard, after each of the kit's renders (the kit's copy is not edited):
     a black key between its two whites, never wider than the kit's own share of a white key (its width where a look
     gives none), so black keys keep gaps between them however narrow the keys are; none after E and B, as the kit
     draws them. The look's black key (Ice's 14) stays where it is narrower than that share (the main keys, 24 a white).
     With data-fills-box the keys are drawn at their box's size: the key bed from keys-x to the box's right, each key's
     place and width a share of it, the white keys' gap the kit's own in px. */
  const BLACK_SHARE = 0.6; // the kit's own black key: this share of a white key (kit.js Keys)
  function shape(el) {
    const bed = el.querySelector(".cs-keybed");
    if (!bed) return;
    const whites = [...bed.querySelectorAll(".cs-white")], blacks = [...bed.querySelectorAll(".cs-black")];
    const px = (v) => parseFloat(v), bedW = px(bed.style.width), n = whites.length;
    if (!(bedW > 0) || !n) return; // nothing drawn in px (a stand-in run)
    const kw = bedW / n, gap = kw - px(whites[0].style.width);
    if (!el.hasAttribute("data-fills-box")) {
      for (const b of blacks) {
        const w = px(b.style.width), mid = px(b.style.left) + w / 2, to = Math.min(w, kw * BLACK_SHARE);
        Object.assign(b.style, { left: (mid - to / 2).toFixed(2) + "px", width: to.toFixed(2) + "px" });
      }
      return;
    }
    const share = (x) => `calc(100% * ${(x / bedW).toFixed(5)})`;
    bed.style.width = `calc(100% - ${px(bed.style.left) || 0}px)`;
    whites.forEach((k, i) => Object.assign(k.style, { left: share(i * kw), width: `calc(100% / ${n} - ${gap.toFixed(2)}px)` }));
    for (const b of blacks) {
      const mid = px(b.style.left) + px(b.style.width) / 2;
      Object.assign(b.style, { left: share(mid - (kw * BLACK_SHARE) / 2), width: share(kw * BLACK_SHARE) });
    }
  }
  /* A keyboard drawn at its box's size (data-fills-box) as long as a real one: its white keys the token
     --white-key-length times as long as they are wide, at most the height of the room its box gives, as --keys-length
     (style.css puts it to use where the keys sit in such a room). Again after each render and when the box changes size
     (chord.js). Nothing where the token or the sizes are not there (a stand-in run). */
  function fitLength(el) {
    if (!el.hasAttribute("data-fills-box") || typeof getComputedStyle !== "function") return;
    const ratio = parseFloat(getComputedStyle(el).getPropertyValue("--white-key-length"));
    const n = el.querySelectorAll(".cs-white").length, w = el.clientWidth, room = el.parentElement ? el.parentElement.clientHeight : 0;
    if (!(ratio > 0) || !n || !(w > 0)) return;
    const length = (ratio * w) / n;
    el.style.setProperty("--keys-length", (room > 0 ? Math.min(length, room) : length).toFixed(2) + "px");
  }
  function asKeyboard(el) {
    if (el._asKeyboard || !el.render) return;
    el._asKeyboard = true;
    const kitRender = el.render;
    el.render = function () { kitRender.apply(this, arguments); shape(this); fitLength(this); };
    el.render();
  }

  window.PlayKeys = { number, keysOf, light, noteName, asKeyboard, fitLength };

  Link.ready.then(() => {
    const keys = document.getElementById("keys");
    asKeyboard(keys);
    let held = new Set(), mine = null, pointer = null, state = null;
    const show = () => light(keys, mine === null ? held : new Set([...held, mine]));

    /* The wheels: drawn at the topic's places unless the hand holds one (Pitch -1 to 1 drawn 0 to 1). A drag places
       one from the pointer as the panel's strip (KeysRow::Strip::dragTo, 3 in from its top and foot), sent once a frame;
       Pitch back to 0 when let go. Found at each press: the kit draws them anew when the keys move. */
    let at = [0, 0], hand = -1, pending = null;
    // the mod wheel's fill from its handle's middle down while it is up (the panel's Strip::paint; designer.css draws it)
    const draw = () => {
      if (!keys.wheelsAt) return;
      keys.wheelsAt([(at[0] + 1) / 2, at[1]]);
      const mod = wheelsNow()[1], b = mod && mod.firstElementChild;
      if (!b) return;
      mod.toggleAttribute("data-filled", at[1] > 0);
      const mid = b.offsetTop + b.offsetHeight / 2;
      if (isFinite(mid)) mod.style.setProperty("--wheel-handle-mid", mid.toFixed(1) + "px");
    };
    const wheelsNow = () => [...keys.querySelectorAll(".cs-wheel")];
    const send = () => { if (pending === null || pending.i < 0) return; Link.action(pending.i === 0 ? "wheel.pitch" : "wheel.mod", { value: pending.v }); pending = null; };
    const placeWheel = (el, i, y) => {
      const room = Box.room(el), r = room.box(el.getBoundingClientRect());
      const up = Math.max(0, Math.min(1, (r.bottom - 3 - room.point(0, y).y) / Math.max(1, r.height - 6)));
      at[i] = i === 0 ? 2 * up - 1 : up;
      draw();
      if (pending === null) requestAnimationFrame(send);
      pending = { i, v: at[i] };
      const line = document.querySelector("cs-hint");
      if (line && line.say && state) line.say(i === 0 ? state.bendWords : state.modWords);
    };
    keys.addEventListener("pointerdown", (ev) => {
      const w = ev.button === 0 && ev.target.closest ? ev.target.closest(".cs-wheel") : null;
      if (!w) return;
      ev.preventDefault();
      hand = wheelsNow().indexOf(w);
      keys.setPointerCapture(ev.pointerId);
      placeWheel(w, hand, ev.clientY);
    });
    keys.addEventListener("pointermove", (ev) => { if (hand >= 0) { const w = wheelsNow()[hand]; if (w) placeWheel(w, hand, ev.clientY); } });
    const letGo = () => {
      if (hand < 0) return;
      if (hand === 0) { at[0] = 0; draw(); pending = { i: 0, v: 0 }; } // the bend springs back, as the panel's and a keyboard's
      hand = -1;
      send();
    };
    keys.addEventListener("pointerup", letGo);
    keys.addEventListener("pointercancel", letGo);
    keys.addEventListener("lostpointercapture", letGo);

    // the octave's ‹ reading › at the hint line's right, before its own words
    const line = document.querySelector("cs-hint");
    const oct = document.createElement("span");
    oct.className = "keys-octave";
    const mk = (cls, text, hint, part) => { const s = document.createElement("span"); s.className = cls; s.textContent = text; if (hint) s.setAttribute("hint", hint); if (part) s.setAttribute("part", part); return s; };
    const down = mk("oct-arrow", "\u2039", "", "keys.octave.down"), up = mk("oct-arrow", "\u203a", "", "keys.octave.up"), reading = mk("oct-reading", "", "", "keys.octave");
    oct.append(mk("oct-word", "Octave"), down, reading, up);
    if (line) line.insertBefore(oct, line._right || line.querySelector(".cs-right")); // before the kit's own switch for the keys
    down.addEventListener("click", () => Link.action("keys.octave", { steps: -1 }));
    up.addEventListener("click", () => Link.action("keys.octave", { steps: 1 }));

    /* The computer keys (ComputerKeys): Keys, the title bar's switch after the Arp (titlebar.js BarLamp), turns them on
       or off; on the hint line after the octave, Velocity the one C and V step, Hold Space's; the app's only (the keys
       topic's computer, null in a host, where all three stay hidden). Velocity and Hold show while the keys are on.
       Hold is the arp's Hold while the arp is on (computer.arp; the synth switches arpLatch), a sustain while it is off. */
    const lens = (word, part) => { const s = mk("keys-switch", "", "", part); s.append(mk("keys-lens", ""), mk("keys-word", word)); return s; };
    const typing = window.BarLamp("keys.computer", "Keys"), hold = lens("Hold", "keys.hold"), vel = mk("keys-velocity", "", "", "keys.velocity");
    typing.hidden = true;
    const arpButton = document.querySelector('cs-topbar [part="play.arp"]');
    if (arpButton) arpButton.after(typing);
    oct.append(vel, hold);
    let computer = null;
    typing.addEventListener("click", () => computer && Link.act("keys.computer", { on: !computer.on }, "Keys"));
    hold.addEventListener("click", () => computer && Link.act("keys.hold", { on: !computer.hold }, "Hold"));
    let computerWas = "";
    const showComputer = (c) => {
      const now = JSON.stringify(c || null);
      if (now === computerWas) return; // the keys topic comes every frame; drawn again only when it changed
      computerWas = now;
      computer = c || null;
      typing.hidden = !computer;
      vel.hidden = hold.hidden = !computer || !computer.on;
      if (!computer) return;
      typing.toggleAttribute("on", !!computer.on);
      hold.toggleAttribute("on", !!computer.hold);
      typing.setAttribute("hint", computer.on ? "Keys: the computer keys play the notes \u00B7 click: off" : "Keys: off \u00B7 click: play the notes on the computer keys");
      // with the arp on it is the arp's own Hold (computer.arp, 0.43.0), the same switch as the arp card's
      hold.setAttribute("hint", computer.arp
        ? (computer.hold ? "Hold: the arp's Hold, on: the arp keeps playing after the keys are let go \u00B7 Space \u00B7 click: off"
                         : "Hold: the arp's Hold, off \u00B7 Space \u00B7 click: the arp keeps playing after the keys are let go")
        : (computer.hold ? "Hold: on, the notes keep sounding \u00B7 Space \u00B7 click: off" : "Hold: the notes keep sounding until Hold is off \u00B7 Space \u00B7 click"));
      vel.replaceChildren(mk("oct-word", "Velocity"), mk("oct-reading", String(computer.velocity)));
      vel.setAttribute("hint", "Velocity: " + computer.velocity + " for the computer keys \u00B7 C: softer \u00B7 V: louder");
    };

    /* On the keys (the old keys row's): the computer keys' letters on the keys they play while they are on, and the
       line over the player's keyboard (its notes from the synth), clipped to the keys shown; drawn again only when
       they or the keys' start changed, and after each of the kit's renders, which makes the keys anew. The line's
       place is the white keys' own px (the kit's, this keyboard is not drawn at its box's size). */
    let marksWas = "";
    const marks = () => {
      const letters = state && state.computer && state.computer.letters, range = state && state.keyboard;
      for (const l of keys.querySelectorAll(".key-letter")) l.remove();
      const bed = keys.querySelector(".cs-keybed");
      let line = bed && bed.querySelector(".keys-range");
      if (letters) {
        for (const k of keysOf(keys)) {
          const n = Number(k.dataset.note), letter = letters.each[n - letters.low];
          if (!letter) continue;
          const s = mk("key-letter", letter, "", "keys.letter." + noteName(n));
          k.append(s);
        }
      }
      const whites = [...keys.querySelectorAll(".cs-white")].filter((k) => range && Number(k.dataset.note) >= range.low && Number(k.dataset.note) <= range.high);
      if (!bed || !whites.length) { if (line) line.remove(); return; }
      if (!line) { line = mk("keys-range", "", "", "keys.range"); bed.append(line); }
      const px = (v) => parseFloat(v) || 0, first = whites[0], last = whites[whites.length - 1];
      const x0 = px(first.style.left), x1 = px(last.style.left) + px(last.style.width);
      Object.assign(line.style, { left: (x0 + 1).toFixed(2) + "px", width: Math.max(0, x1 - x0 - 2).toFixed(2) + "px" });
      line.setAttribute("hint", range.says);
      line.setAttribute("aria-label", range.says);
    };
    const showMarks = () => {
      const now = JSON.stringify([state && state.computer && state.computer.letters, state && state.keyboard, keys.getAttribute("from")]);
      if (now === marksWas) return;
      marksWas = now;
      marks();
    };
    const keysRender = keys.render;
    keys.render = function () { keysRender.apply(this, arguments); number(keys); marks(); };

    Link.subscribe("keys", (k) => {
      state = k;
      showComputer(k.computer);
      held = new Set([...(k.held || []), ...(k.arp || [])]);
      // where the keys start: the kit's from= is the first C's octave
      if (typeof k.first === "number") {
        const from = String(Math.floor(k.first / 12) - 1);
        if (keys.getAttribute("from") !== from) { keys.setAttribute("from", from); if (keys.render) keys.render(); number(keys); }
        const last = k.first + (k.span || 0);
        reading.textContent = noteName(k.first);
        reading.setAttribute("hint", "Octave: the keys " + noteName(k.first) + " to " + noteName(last));
        const most = k.maxOctave || 3;
        down.toggleAttribute("dim", k.octave <= -most);
        up.toggleAttribute("dim", k.octave >= most);
        down.setAttribute("hint", "Octave down: " + noteName(k.first - 12) + " to " + noteName(last - 12) + " \u00b7 click");
        up.setAttribute("hint", "Octave up: " + noteName(k.first + 12) + " to " + noteName(last + 12) + " \u00b7 click");
      }
      const ws = wheelsNow();
      if (ws[0]) ws[0].setAttribute("hint", k.bendWords || "Pitch");
      if (ws[1]) ws[1].setAttribute("hint", k.modWords || "Mod");
      for (const i of [0, 1]) if (hand !== i) at[i] = i === 0 ? k.bend || 0 : k.mod || 0;
      draw();
      show();
      showMarks();
    });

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
      if (state && state.learn) { Link.action("chord.learnKey", { note: Number(key.dataset.note), velocity: velocityOf(key, ev.clientY) }); return; }
      pointer = ev.pointerId;
      keys.setPointerCapture(pointer);
      press(key, ev.clientY);
    });
    keys.addEventListener("pointermove", (ev) => {
      if (ev.pointerId !== pointer || mine === null) return;
      const key = keyAt(ev.clientX, ev.clientY);
      if (key && Number(key.dataset.note) !== mine) { lift(); press(key, ev.clientY); }
    });
    const upKey = (ev) => { if (ev.pointerId === pointer) { pointer = null; lift(); } };
    keys.addEventListener("pointerup", upKey);
    keys.addEventListener("pointercancel", upKey);
    keys.addEventListener("lostpointercapture", upKey);
  });
})();
