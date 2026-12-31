/* The pop-up hints (docs/design/screen.md, "Pop-up hints"; the old panel's HintPopup, D665, D669, D672): the
   hint line's words for the control under the pointer, laid out as a card beside it. The hint line at the foot stays;
   this is its longer form. What the card says is the synth's (hint.card: its title, place, value and range, notes,
   modulators, gestures and the Unison and Mode pictures, made from the hint line's text); when and where it shows is
   the page's, as the panel's rules:
   - the first card 500 ms after the pointer rests on a control (a move on it starts the wait again), the next at once
     while the pointer goes from control to control, until it rests 1 s on none;
   - 12 px right of the pointer, under the pointer (20) and the control (6), never over the control; past the right
     edge to the pointer's left, past the foot above the control; 8 px from every edge;
   - gone when the pointer leaves the control, at a press, a drag, the wheel and any key; never while a button is held;
     it takes no clicks;
   - gone when a menu opens, and none while one is open, the page's own or the synth's over the page (link.menu), nor
     while a knob is picked for a modulator (mods.js, quiet; D720).
   The title bar's "?" and Preferences' Pop-up hints turn them on and off (the view's popupHints, kept on this computer). Nothing
   runs on a timer but the one wait for the first card. */
Link.ready.then(() => {
  "use strict";
  const FIRST = 500, COOL = 1000, EDGE = 8;
  const line = document.querySelector("cs-hint");
  const panel = document.querySelector("cs-panel");
  if (!line || !panel) return;
  const make = (tag, cls, text) => {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const SVG = "http://www.w3.org/2000/svg";
  const svg = (tag, attrs) => {
    const e = document.createElementNS(SVG, tag);
    for (const [k, v] of Object.entries(attrs || {})) e.setAttribute(k, v);
    return e;
  };

  // ---- the switch: "?" and its lamp on the title bar, before the gear (titlebar.js BarLamp); Preferences' Pop-up hints
  // row sets the same value ------------------------------------------------------------------------------------------
  let on = true;
  const toggle = window.BarLamp("hints.popups", "?");
  const gear = document.querySelector('cs-topbar [part="prefs"]');
  if (gear) gear.before(toggle);
  toggle.addEventListener("click", () => Link.act("view.set", { popupHints: !on }, "Pop-up hints"));
  const showSwitch = () => {
    toggle.toggleAttribute("on", on);
    toggle.setAttribute("hint", on ? "Pop-up hints: on \u00B7 click: off" : "Pop-up hints: off \u00B7 click: on");
  };
  showSwitch();
  Link.subscribe("view", (v) => {
    if (!v || typeof v.popupHints !== "boolean" || v.popupHints === on) return;
    on = v.popupHints;
    showSwitch();
    if (!on) dismiss();
  });

  // ---- the card -------------------------------------------------------------------------------------------------------
  const pop = make("div", "hint-pop");
  pop.setAttribute("part", "hintPopup");
  pop.hidden = true;
  panel.append(pop);

  function fill(c) {
    pop.replaceChildren();
    const head = make("div", "hint-head");
    head.append(make("span", "hint-title", c.title));
    if (c.place) head.append(make("span", "hint-place", c.place));
    pop.append(head);
    for (const n of c.notes || []) pop.append(make("div", "hint-note", n));
    const pic = c.picture;
    if (pic && pic.kind === "unison") {
      const row = make("div", "hint-unison"), h = 6 + 7 * (pic.rows.length - 1) + 2;
      const drawing = svg("svg", { width: 46, height: h, viewBox: "0 0 46 " + h });
      pic.rows.forEach((d, i) => drawing.append(svg("path", { d, class: i < pic.value ? "lit" : "" })));
      row.append(drawing, make("span", "hint-dim", pic.words));
      pop.append(row);
    } else if (pic && pic.kind === "mode") {
      const row = make("div", "hint-modes");
      pic.modes.forEach((m, i) => {
        const cell = make("div", "hint-mode");
        cell.toggleAttribute("lit", i === pic.value);
        const drawing = svg("svg", { width: 44, height: 26, viewBox: "0 0 44 26" });
        drawing.append(svg("path", { d: m.curve }));
        cell.append(drawing, make("span", "", m.name));
        row.append(cell);
      });
      pop.append(row);
    }
    if (c.value) {
      const v = make("div", "hint-value");
      v.append(make("span", "hint-number", c.value));
      if (c.range) v.append(make("span", "hint-dim", c.range));
      pop.append(v);
    }
    if (c.mods && c.mods.length) {
      const m = make("div", "hint-mods");
      m.append(make("span", "hint-dim", "Modulated by"));
      for (const name of c.mods) m.append(make("span", "hint-chip", name));
      pop.append(m);
    }
    if (c.gestures) pop.append(make("div", "hint-gestures", c.gestures));
  }

  /* The panel's placement rule, in the panel's own px (Box.room): `anchor` the pointer as the card came, null
     off the control (its middle then), `box` the control's rect. */
  function place(anchor, box) {
    const room = Box.room(pop), { left, top, right, bottom } = room.box(box);
    const at = anchor ? room.point(anchor.x, anchor.y) : { x: (left + right) / 2, y: (top + bottom) / 2 };
    const w = pop.offsetWidth, h = pop.offsetHeight;
    let x = at.x + 12, y = Math.max(at.y + 20, bottom + 6);
    if (x + w > room.wide - EDGE) x = at.x - 12 - w;
    if (y + h > room.high - EDGE) y = top - 6 - h;
    pop.style.left = Math.round(Math.max(EDGE, Math.min(x, room.wide - EDGE - w))) + "px";
    pop.style.top = Math.round(Math.max(EDGE, Math.min(y, room.high - EDGE - h))) + "px";
  }

  // ---- when -----------------------------------------------------------------------------------------------------------
  let target = null, text = "", since = 0, offSince = 0, hot = false, shown = false, dismissed = false;
  let pointer = { x: 0, y: 0 }, anchor = null, wait = 0, asked = 0, shownText = "";
  const now = () => performance.now();
  const cool = (t) => { if (!target && hot && t - offSince >= COOL) hot = false; };
  // the words the line is given for the control under the pointer (the kit's and the link's, before a notice's)
  let said = "";
  const lineSay = line.say;
  // shown, the card follows its control's words as they change (a meter's level under the pointer changes them each
  // frame while a note plays): asked again at most every FOLLOW ms, the last words always, so the synth is not asked
  // for a card each frame
  const FOLLOW = 250;
  let followAt = 0, followWait = 0;
  line.say = function (t) {
    if (!line._linkSay) line._under = t || ""; // link.js keeps them from its first notice on, never a notice's own words
    lineSay.call(line, t);
    said = line._under;
    if (!shown || !target || said === shownText || followWait) return;
    const due = Math.max(0, followAt + FOLLOW - now());
    followWait = setTimeout(() => { followWait = 0; followAt = now(); if (shown && target && said !== shownText) ask(); }, due);
  };

  function hide() {
    pop.hidden = true;
    shown = false;
    shownText = "";
    clearTimeout(wait);
  }
  function dismiss() {
    if (target) dismissed = true;
    hide();
  }
  // who keeps the cards away now: "menu" the synth's menus, "pick" a knob picked for a modulator
  const quietFor = new Set();
  function quiet(who, held) {
    if (held) { quietFor.add(who); dismiss(); } else quietFor.delete(who);
  }
  Link.listen("link.menu", (m) => quiet("menu", !!(m && m.open)));
  const kept = () => quietFor.size > 0 || !!document.querySelector("cs-menu[open]");
  function pointerOn(el, t) {
    if (el === target) return;
    if (!target) cool(t);
    hide();
    target = el;
    dismissed = false;
    since = t;
    if (!el) { offSince = t; return; }
    schedule(t);
  }
  function schedule(t) {
    clearTimeout(wait);
    if (!target || dismissed || shown) return;
    const due = hot ? 0 : Math.max(0, since + FIRST - t);
    wait = setTimeout(show, due);
  }
  // the card asked of the synth; the newest answer wins
  function ask() {
    const el = target, words = said, seq = ++asked;
    if (!el || !words) { hide(); return; }
    const id = el.getAttribute("setting") || "";
    const knob = el.tagName === "CS-KNOB" && !!el._link; // a bound knob types its value at a Ctrl-click (link.js)
    Link.action("hint.card", { text: words, id, name: el.getAttribute("name") || "", canType: knob }).then((c) => {
      if (seq !== asked || el !== target || dismissed || !on) return;
      if (!c || !c.title) { hide(); return; }
      fill(c);
      shownText = words;
      pop.hidden = false;
      place(anchor, el.getBoundingClientRect());
    });
  }
  function show() {
    if (!target || dismissed || !on || !target.isConnected || kept()) return;
    shown = true;
    hot = true;
    const room = Box.room(target), r = room.box(target.getBoundingClientRect()), p = room.point(pointer.x, pointer.y);
    const inside = p.x >= r.left && p.x <= r.right && p.y >= r.top && p.y <= r.bottom;
    anchor = inside ? { x: pointer.x, y: pointer.y } : null;
    ask();
  }

  // the control the hint line speaks for: the one the kit's line takes its words from (kit.js, its pointerover)
  const CONTROLS = "[hint], cs-knob, cs-fader, cs-readout, cs-switch, cs-button, cs-tab, cs-chip, cs-pin, cs-amount, cs-combine, cs-slider";
  // the control under the pointer, as the kit's line chose it: when its own hint attribute changes (a click switched it,
  // the synth's state moved), the line says the new words at once, as a bound setting's do (link.js), for every control
  // with words of its own, not only when the pointer comes again (0.43.0: the keys' Hold kept "off" after a click)
  let under = null;
  new MutationObserver((changes) => {
    if (!under || !under.isConnected || !under.hasAttribute("hint")) return;
    for (const c of changes)
      if (c.target === under) { line.say(under.getAttribute("hint")); return; }
  }).observe(document.body, { subtree: true, attributes: true, attributeFilter: ["hint"] });
  // a page menu opened with no press here (the Matrix's second one, after the synth's answer): the card goes too
  new MutationObserver((changes) => { if (changes.some((c) => c.target.matches("cs-menu[open]"))) dismiss(); })
    .observe(document.body, { subtree: true, attributes: true, attributeFilter: ["open"] });
  document.addEventListener("pointerover", (ev) => {
    pointer = { x: ev.clientX, y: ev.clientY };
    under = ev.target.closest ? ev.target.closest(CONTROLS) : null;
    if (ev.buttons) return; // a press or a drag going on: no card
    const el = ev.target.closest && !pop.contains(ev.target) ? ev.target.closest(CONTROLS) : null;
    pointerOn(el && el !== toggle && on ? el : null, now());
  });
  document.addEventListener("pointermove", (ev) => {
    pointer = { x: ev.clientX, y: ev.clientY };
    if (ev.buttons) { if (shown) dismiss(); return; }
    if (target && !shown && !dismissed && !hot) { since = now(); schedule(since); }
  });
  document.addEventListener("pointerout", (ev) => { if (!ev.relatedTarget) { under = null; pointerOn(null, now()); } });
  document.addEventListener("pointerdown", dismiss, true);
  document.addEventListener("wheel", dismiss, { capture: true, passive: true });
  document.addEventListener("keydown", dismiss, true);

  window.HintPopup = { shown: () => !pop.hidden, dismiss, quiet };
});
