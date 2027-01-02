/* The link's page half (docs/design/screen.md, "The link"): the one binder between a web page and the synth.
   A page loads ../shared/kit/facts.js, kit.js, the look, then this file, and needs no wiring of its own: every kit
   element carrying setting="<id>" is bound by itself (value in, drags out with begin and end, double-click reset,
   the synth's text shown, its hint line the synth's, a right-click its menu, Ctrl-click typing a value), also
   elements added later. Inside CoolSynth it talks through JUCE's library
   (./juce/index.js beside this file) to src/screen/LinkBridge.cpp; in a plain browser it runs on a made-up synth
   fed from the kit's facts, so any setting id works there too.

   window.Link:
     ready                     a promise, resolved once connected (or once the made-up synth runs)
     live                      true inside CoolSynth
     watch(ids)                -> promise of { id: description }; on(id, fn) and bound elements watch by themselves
     unwatch(ids)
     on(id, fn)                fn(entry) at once if known and at each change; returns a function that stops it
     get(id)                   the entry: the description with the newest value, or undefined
     set(id, norm)             sent once per animation frame, the newest value of each id
     setText(id, text)         -> promise of the value the synth took
     begin(id), end(id)        a drag: one host gesture, one undo step
     reset(id)                 back to its default
     menu(el, ev)              the bound element's right-click menu: the synth's own, opened by C++ at the pointer
                               (menu.show); its Enter value… types on the element's value line, a macro's
                               Rename… on its name line (link.type); its notices on the hint line (link.notice);
                               a MIDI learn marks the control it waits for (the learn topic), Escape stops it
     openMenu(name, args, ev)  any other menu C++ opens at the pointer: the action with args and the point; a press
                               closes it
     opener(id)                the element whose right-click opened the setting's menu last
     listen(event, fn)         fn(payload) at each of the synth's events by that name (route.made)
     type(el)                  a value typed on the bound element's value line, Return sets it, Escape leaves it
     subscribe(topic, fn)      fn(data) now and at each change; returns a function that stops it
     action(name, args)        -> promise of { ok, ... }
     act(name, args, what)     the same; a refusal or a failure said on the hint line, "what: why"
     notice(words)             the page's own words on the hint line, held there as a refusal's are
     onStructure(fn)           fn({ present, absent, slots, described }) after a type changed or a sound loaded, the
                               changed descriptions taken: slots the slots whose type changed
     list()                    -> promise of { topics, actions }
     bind(el), unbind(el)      by hand, for an element the observer cannot see (data-link="off" keeps it unbound)
     call(name, ...args)       -> promise of a native function's answer, for calls outside the link (editor.js's keys)
     stats                     what the page measured, as the two-second report sends it
*/
(function () {
  "use strict";

  const inJuce = typeof window.__JUCE__ !== "undefined"
    && window.__JUCE__.initialisationData !== undefined
    && typeof window.__JUCE__.postMessage === "function";
  const clamp = (x) => Math.min(1, Math.max(0, Number(x) || 0));
  const now = () => performance.now();
  const here = document.currentScript ? document.currentScript.src : location.href;
  const debug = /[?&]debug=1(&|$)/.test(location.search); // the measurements' line shown on a page that hides it

  const entries = new Map();   // id -> { id, ...description, norm, value, text, idle, absent, els: Set, fns: Set, dragging }
  const topics = new Map();    // name -> { data, fns: Set }
  const structureFns = new Set();
  let backend = null;          // { call(name, ...args) -> promise, listen(event, fn) }
  let watchQueue = null, subscribeQueue = null;
  const pendingSets = new Map(), pendingMoves = new Map();
  let flushQueued = false;
  const sentAt = new Map();
  const stats = { ticks: 0, draws: 0, rtt: [], calls: 0 }; // calls: the native calls and events sent, all told (page.js timing)
  let learning = { id: "" }; // the learn topic: the setting a MIDI learn waits for, and the tag its value line shows

  // ---- entries ----------------------------------------------------------------------------------------------------
  function entryOf(id) {
    let e = entries.get(id);
    if (!e) { e = { id, els: new Set(), fns: new Set(), dragging: 0, known: false }; entries.set(id, e); }
    return e;
  }

  function take(id, data, full) {
    const e = entryOf(id);
    if (full) { for (const k of Object.keys(e)) if (!["id", "els", "fns", "dragging", "known"].includes(k)) delete e[k]; }
    else if (data.text !== undefined && !("short" in data)) delete e.short; // a new text without a short form of its own
    Object.assign(e, data);
    e.known = true;
    if (data.absent) e.absent = true; else if (full) e.absent = false;
    if (sentAt.has(id) && !data.absent) { stats.rtt.push(now() - sentAt.get(id)); sentAt.delete(id); }
    for (const el of e.els) show(el, e);
    // the hint line follows the synth's words for the control under the pointer or being dragged (the value, what
    // moves it), as the panel's does
    if (data.hint !== undefined) for (const el of e.els) if (e.dragging || hovered(el)) sayHint(el);
    for (const fn of e.fns) { try { fn(e); } catch (err) { console.error(err); } }
  }
  const hovered = (el) => { try { return !!el.matches && el.matches(":hover"); } catch (_) { return false; } };
  function sayHint(el) {
    const line = document.querySelector("cs-hint");
    if (line && line.say && el.hintText) line.say(el.hintText());
  }

  // watches made in one go: every id asked for in the same turn, one call
  function watch(ids) {
    ids = [].concat(ids);
    if (!watchQueue) {
      const q = watchQueue = { ids: new Set(), promise: null };
      q.promise = Promise.resolve().then(async () => {
        watchQueue = null;
        await Link.ready;
        const reply = await backend.call("linkWatch", [...q.ids]) || {};
        for (const id in reply) take(id, reply[id], true);
        return reply;
      });
    }
    for (const id of ids) watchQueue.ids.add(id);
    const q = watchQueue;
    return q.promise.then((reply) => { const out = {}; for (const id of ids) out[id] = reply[id]; return out; });
  }

  /* An id nothing uses any more, let go in the next task, every such id in one call: a part made anew (a card switched,
     a view rebuilt) unbinds its old controls and binds the new ones in between, so an id bound again keeps its entry and
     its value, with no watch to wait for, and the rest go together, not a call each. */
  let unwatchQueue = null;
  function unwatchIfUnused(e) {
    if (e.els.size || e.fns.size) return;
    if (!unwatchQueue) {
      const q = unwatchQueue = new Set();
      setTimeout(() => {
        unwatchQueue = null;
        const gone = [...q].filter((id) => { const x = entries.get(id); return x && !x.els.size && !x.fns.size; });
        for (const id of gone) entries.delete(id);
        if (gone.length) Link.ready.then(() => backend.send("linkUnwatch", { ids: gone }));
      }, 0);
    }
    unwatchQueue.add(e.id);
  }

  // ---- sets: the newest value of each id, once per animation frame -------------------------------------------------
  function set(id, norm) {
    if (!sentAt.has(id)) sentAt.set(id, now());
    pendingSets.set(id, clamp(norm));
    queueFlush();
  }
  // a move through an action (data-link-moves): its newest place, once per frame as a set's
  function actionMove(name, norm) {
    pendingMoves.set(name, clamp(norm));
    queueFlush();
  }
  function queueFlush() {
    if (flushQueued) return;
    flushQueued = true;
    requestAnimationFrame(flush);
    setTimeout(flush, 50); // a hidden page draws no frames
  }

  function flush() {
    if (!flushQueued) return;
    flushQueued = false;
    if (!backend) return;
    // events, not calls: nothing waits for an answer (a call's answer is a second message back from the synth each)
    for (const [name, norm] of pendingMoves) backend.send("linkMove", { name, norm });
    pendingMoves.clear();
    if (!pendingSets.size) return;
    const values = Object.fromEntries(pendingSets);
    pendingSets.clear();
    backend.send("linkSet", { values });
  }

  /* The controls a press holds now, and what waits for them to be let go. A part that draws itself anew from a topic (a
     card made again when its picture or settings change, the Matrix's rows) asks held(root) first and, while it holds
     one, waits with afterHold(fn): a control taken out of the page under the pointer loses its capture and ends the drag
     (the Voice LFO's Shape, whose card went at Smooth Random, which has no picture). Values still come to a held one;
     its place is its drag's (show). */
  const held = new Set(), afterHeld = new Set();
  const isHeld = (root) => { for (const el of held) if (root === el || (root && root.contains && root.contains(el))) return true; return false; };
  const afterHold = (fn) => { if (!held.size) fn(); else afterHeld.add(fn); };
  function letGo(el) {
    if (!held.delete(el) || held.size) return;
    const fns = [...afterHeld];
    afterHeld.clear();
    fns.forEach((fn) => fn());
  }

  function begin(id) { flush(); const e = entryOf(id); e.dragging++; backend && backend.send("linkBegin", { id }); }
  function end(id, redraw = true) {
    flush(); // the drag's last value inside its gesture
    const e = entryOf(id);
    if (e.dragging > 0) e.dragging--;
    backend && backend.send("linkEnd", { id });
    if (!e.dragging && redraw) for (const el of e.els) show(el, e); // the place the synth holds, now the drag let go
  }

  // ---- a kit element as a control ---------------------------------------------------------------------------------
  const kindOf = (el) => typeof el.move === "function" && "norm" in el ? "valued"
    : el.tagName === "CS-SWITCH" ? "switch" : el.tagName === "CS-BUTTON" ? "button" : null;

  function show(el, e) {
    if (!e.known) return;
    if (el.querySelector && el.querySelector(".link-typing")) return; // a value being typed keeps its box (type)
    const learnNow = !!learning.id && learning.id === e.id; // a MIDI learn waits for it (learnShown)
    el.toggleAttribute("data-link-learning", learnNow);
    el.classList.toggle("link-absent", !!e.absent);
    if (el.dataset.linkIdle !== "off") {
      const idle = e.absent ? "not in this sound" : e.idle || "";
      if (idle) el.setAttribute("idle", idle); else el.removeAttribute("idle");
    }
    if (e.absent) { if (el.render) el.render(); return; }
    if ("linkName" in el.dataset && e.name) el.setAttribute("name", e.name);
    const kind = kindOf(el);
    if (kind === "valued") {
      // the kit letters text= while the element holds no value of its own (_value); its place is _norm. The whole
      // text where it fits its value's place, else the panel's short form where the synth gave one (D439); past that
      // the value's place cuts it with an ellipsis (style.css)
      if (!e.dragging) el._norm = bentPlace(el, e.norm);
      overOf(el, e);
      el._value = undefined;
      // while a MIDI learn waits for it, its value line the synth's tag ("Learn"), as the panel's knob
      el.setAttribute("text", learnNow ? learning.tag : e.text);
      if (learnNow) el._short = null; else shortWhereCut(el, e, "text");
    } else if (kind === "switch") {
      const v = el.getAttribute("variant");
      if (v === "pair" || v === "pill") el.setAttribute("value", e.text);
      else el.toggleAttribute("on", e.norm >= 0.5);
      // an upright switch's value stays one of its options: its short forms are the description's (shorts=, the kit's
      // Switch fitWords), a short value here would move its dot
    } else if (kind === "button") {
      el.toggleAttribute("chosen", e.norm >= 0.5);
    }
    if (el.render) el.render();
    fitShort(el, true);
  }

  /* A pitch route's amount (data-bent, the Matrix's rows and the modulator cards' bars): its place on the bar bent by the
     square law the Filter Env's amount has in the synth (egIntPitchCurve), so a drag or the wheel is fine about the middle:
     a quarter of the way to an end is 3 st, not 12. The screen's alone: the setting keeps its own even travel. bentPlace a
     setting's norm to its place, straightNorm a place back to the norm; any other control's are the same */
  const bentPlace = (el, n) => { if (!("bent" in el.dataset)) return n; const a = 2 * n - 1; return (1 + Math.sign(a) * Math.sqrt(Math.abs(a))) / 2; };
  const straightNorm = (el, p) => { if (!("bent" in el.dataset)) return p; const t = 2 * clamp(p) - 1; return (1 + t * Math.abs(t)) / 2; };

  /* A fader whose travel goes on past its setting's top into another setting (the synth's `over`: Volume's boost,
     { setting: "masterBoost", share }): the kit draws it from over-share and over-setting and the other setting's place
     (_over), which follows that setting here, so a boost set elsewhere (a loaded sound, the DAW, undo) shows; the moves
     go through the setting's `moves` action (bind). */
  function overOf(el, e) {
    const b = el._link, o = e.over && e.over.setting ? e.over : null;
    if (!b || (b.overId || "") === (o ? o.setting : "")) return;
    if (b.overOff) { b.overOff(); b.overOff = null; }
    b.overId = o ? o.setting : "";
    if (!o) { el.removeAttribute("over-share"); el.removeAttribute("over-setting"); el._over = undefined; return; }
    el.setAttribute("over-share", String(o.share));
    el.setAttribute("over-setting", o.setting);
    b.overOff = on(o.setting, (oe) => { if (!entryOf(e.id).dragging && !oe.absent) { el._over = oe.norm || 0; if (el.render) el.render(); } });
  }

  /* The short form where the whole text does not fit the value's place, picked with no layout read: the place's width
     as one shared ResizeObserver last saw the element's value line (watched after each drawing; a line drawn anew is
     watched in its stead), the width of the words the element letters for the whole (its value line's text after a
     drawing with the whole: an upright switch letters its own short words) measured once per text and font on a
     canvas. One made while hidden (a view not shown, width 0) letters the whole until it is laid out; a new size, a new
     look (its font read again) or a font that finished loading picks again. */
  const shortEls = new Set(), widths = new Map();
  let pen = null;
  const shortSeen = typeof ResizeObserver === "function" ? new ResizeObserver((list) => {
    for (const r of list) {
      const el = r.target._shortOf, w = r.contentRect.width;
      if (!el || !el._shortAt || el._shortAt.value !== r.target) continue;
      if (!r.target.isConnected) { fitShort(el, false); continue; } // drawn anew by another's render: its new line watched
      if (el._shortAt.room === w) continue;
      el._shortAt.room = w;
      el._shortAt.font = null; // read again with the size: a window size preference may set other type
      fitShort(el, false);
    }
  }) : null;
  if (document.fonts && document.fonts.addEventListener) document.fonts.addEventListener("loadingdone", () => {
    widths.clear();
    for (const el of shortEls) fitShort(el, false);
  });
  // the value's short form kept with the element at each new value (attr: the attribute that letters it); show()
  // letters the whole first and picks after its drawing (fitShort)
  function shortWhereCut(el, e, attr) {
    el._short = e.short && el.render ? { attr, text: e.text, short: e.short } : null;
    if (el._short) shortEls.add(el); else shortEls.delete(el);
  }
  function textWidth(at, text) {
    const key = at.font + "\n" + at.spacing + "\n" + text;
    let w = widths.get(key);
    if (w === undefined) {
      pen = pen || document.createElement("canvas").getContext("2d");
      pen.font = at.font;
      if ("letterSpacing" in pen) pen.letterSpacing = at.spacing;
      widths.set(key, w = pen.measureText(text).width);
    }
    return w;
  }
  /* After a drawing (drawnWhole: show()'s, with the whole in its attribute) or a new size: its value line watched, the
     whole's words kept, and the whole or the short form put in its attribute, drawn again where that changed it. */
  function fitShort(el, drawnWhole) {
    const s = el._short;
    if (!s || !shortSeen) return;
    const at = el._shortAt || (el._shortAt = { value: null, room: undefined, font: null, look: null, whole: "" });
    const watch = () => {
      const v = el.querySelector && el.querySelector(".cs-value");
      if (v === at.value) return;
      if (at.value) { shortSeen.unobserve(at.value); at.value._shortOf = null; }
      at.value = v;
      if (v) { v._shortOf = el; shortSeen.observe(v); }
    };
    watch();
    if (!at.value) return;
    if (drawnWhole) at.whole = at.value.textContent;
    let pick = s.text;
    if (at.room && at.whole) {
      const look = (el.panel && el.panel._look) || null;
      if (!at.font || at.look !== look) {
        const cs = getComputedStyle(at.value);
        at.font = `${cs.fontStyle} ${cs.fontWeight} ${cs.fontSize} ${cs.fontFamily}`;
        at.spacing = cs.letterSpacing === "normal" ? "0px" : cs.letterSpacing;
        at.look = look;
      }
      if (Math.round(textWidth(at, at.whole)) > Math.round(at.room)) pick = s.short;
    }
    if (el.getAttribute(s.attr) === pick) return;
    el.setAttribute(s.attr, pick);
    el.render();
    if (pick === s.text) at.whole = at.value.isConnected ? at.value.textContent : at.whole;
    watch();
  }

  function bind(el) {
    if (el._link || el.dataset.link === "off") return;
    const id = el.getAttribute("setting");
    const kind = kindOf(el);
    if (!id || !kind) return;
    const e = entryOf(id);
    const b = el._link = { id, off: [] };
    const on = (type, fn, opts) => { el.addEventListener(type, fn, opts); b.off.push(() => el.removeEventListener(type, fn, opts)); };
    e.els.add(el);
    // its hint line the synth's words (the panel's Knob::hint), the kit's own until they come; a switch, moved by a
    // click, the synth's line for a click (clickHint: the choice it goes to, in place of the drag's words)
    const kitHint = el.hintText;
    el.hintText = () => (kind === "switch" && entryOf(id).clickHint) || entryOf(id).hint || (kitHint ? kitHint.call(el) : el.textContent.trim().replace(/\s+/g, " "));
    b.off.push(() => { if (kitHint) el.hintText = kitHint; else delete el.hintText; });
    on("contextmenu", (ev) => { ev.preventDefault(); ev.stopPropagation(); menu(el, ev); });
    if (kind === "valued") {
      // the kit's drag, Shift and wheel call move(n) with the new place: ours sends it to the synth. With
      // data-link-moves="<action>" the moves go to that action instead, which moves the setting and what goes with it
      // as one gesture (layer.split): { phase: "begin" }, { norm } once a frame, { phase: "end" }, a double-click
      // { phase: "reset" }; its value and text still come from setting=. The synth's description may name the action
      // itself (moves: Volume's volume.travel, its norm the place on the whole travel, the boost's included)
      const via = () => el.dataset.linkMoves || entryOf(id).moves || "";
      const kitMove = el.move;
      let down = false, moved = false; // a press held, and whether the kit moved the control during it
      // the place drawn at once: a fader whose travel goes on past its setting (over-share) splits it (the kit's placeAt)
      const place = (n) => { if (typeof el.placeAt === "function") el.placeAt(n); else el._norm = clamp(n); };
      // a stepped setting's stops as the synth describes them (a choice's offered entries, a count's values): the kit's drag
      // gives each its travel, its wheel moves a whole one. A place stands for the stop whose equal share of the travel it
      // is in, so a sweep stops on each for as long, the first and the last too (rounding gave those half)
      el.stops = () => {
        if (via()) return 0;
        const e = entryOf(id), n = e.choices ? e.choices.length : e.stepped ? Number(e.steps) || 0 : 0;
        return n >= 2 && n <= 128 ? n : 0;
      };
      const stopOf = (n) => { const k = el.stops(); return k ? Math.min(k - 1, Math.floor(clamp(n) * k)) / (k - 1) : n; };
      el.move = (n) => { if (down) moved = true; n = stopOf(n); place(n); el.render(); if (via()) actionMove(via(), n); else set(id, straightNorm(el, n)); };
      // taken out of the page mid-drag (no lostpointercapture comes then): its gesture ended, or the setting would stay
      // dragging and no value would place its next control
      b.off.push(() => { el.move = kitMove; delete el.stops; if (down) { down = false; release(false); } letGo(el); });
      const press = () => { held.add(el); if (!via()) return begin(id); entryOf(id).dragging++; action(via(), { phase: "begin" }); };
      // a press that moved nothing is not drawn again at its release: the pressed part stays in the page, so the browser
      // fires its click, and two make the double-click that resets it (a drawing at each release took the part away, and
      // no double-click came: UI Events fire a click only where the press's target is still there)
      const release = (redraw) => {
        if (!via()) return end(id, redraw);
        flush();
        const e2 = entryOf(id);
        if (e2.dragging > 0) e2.dragging--;
        action(via(), { phase: "end" });
        if (!e2.dragging && redraw) show(el, e2);
      };
      on("pointerdown", (ev) => { if (ev.button === 0 && !down) { down = true; moved = false; press(); } });
      const up = (ev) => {
        if (!down) return;
        down = false;
        release(moved);
        letGo(el);
        // Ctrl-click (Cmd-click on a Mac) types a value, as the panel's knob (Knob::mouseUp): at the release of a press
        // that moved nothing, so a click that does not come (a part drawn anew under the press) leaves it typing too
        if (ev.type === "pointerup" && (ev.ctrlKey || ev.metaKey) && !moved) type(el);
      };
      on("pointerup", up);
      on("pointercancel", up);
      on("lostpointercapture", up);
      // let go where its release never came here (outside the window): the next move with the button up ends it
      on("pointermove", (ev) => { if (down && !(ev.buttons & 1)) up(ev); });
      // the kit puts its own default back at a double-click; the synth's comes back as a value
      on("dblclick", () => { if (via()) action(via(), { phase: "reset" }); else reset(id); show(el, entryOf(id)); });
      // a Ctrl-click with no press before it (a script's): the same; typing already open stays as it is
      on("click", (ev) => { if (ev.ctrlKey || ev.metaKey) type(el); });
    } else if (kind === "switch") {
      // after the kit's own click (registered first): a lamp's on, a pair's or pill's option by its text
      on("click", () => {
        const v = el.getAttribute("variant");
        if (v === "pair" || v === "pill") setText(id, el.getAttribute("value")); else set(id, el.hasAttribute("on") ? 1 : 0);
      });
    } else if (kind === "button") {
      on("click", () => set(id, (entryOf(id).norm || 0) >= 0.5 ? 0 : 1));
    }
    if (e.known) show(el, e); else watch(id);
  }

  function unbind(el) {
    const b = el._link;
    if (!b) return;
    for (const f of b.off) f();
    if (b.overOff) b.overOff();
    delete el._link;
    shortEls.delete(el);
    if (el._shortAt) { if (el._shortAt.value) { shortSeen.unobserve(el._shortAt.value); el._shortAt.value._shortOf = null; } delete el._shortAt; }
    const e = entries.get(b.id);
    if (e) { e.els.delete(el); unwatchIfUnused(e); }
  }

  function bindAll(root) {
    if (root.nodeType !== 1) return;
    if (root.hasAttribute("setting")) bind(root);
    root.querySelectorAll("[setting]").forEach(bind);
  }
  function unbindAll(root) {
    if (root.nodeType !== 1) return;
    if (root._link) unbind(root);
    root.querySelectorAll("[setting]").forEach(unbind);
  }

  function observe() {
    new MutationObserver((records) => {
      for (const r of records) {
        if (r.type === "attributes") { unbind(r.target); bindAll(r.target); continue; }
        r.removedNodes.forEach((n) => { if (!n.isConnected) unbindAll(n); });
        r.addedNodes.forEach(bindAll);
      }
    }).observe(document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ["setting"] });
    bindAll(document.body);
  }

  // ---- the rest of the API ------------------------------------------------------------------------------------------
  function setText(id, text) {
    sentAt.set(id, now());
    return Link.ready.then(() => backend.call("linkSetText", id, String(text))).then((v) => { if (v) take(id, v, false); return v; });
  }
  function reset(id) { sentAt.set(id, now()); Link.ready.then(() => backend.send("linkReset", { id })); }

  /* The right-click menu of a bound element: the synth's own, the panel's (LinkBridge showMenu), opened by C++ over
     the page at the pointer: menu.show with the setting, the point in the viewport and the viewport's size, which C++
     maps onto the web view. Its Enter value… comes back as the event link.type, which types on the element last
     right-clicked for that setting. The made-up synth has no menu.show, so nothing opens; the browser's own menu never
     does. A press anywhere in the page closes an open menu (menu.close): the web view's window takes that press, and
     JUCE's menu does not see it. */
  const menuOpener = new Map(); // id -> the element whose right-click opened its menu
  let menuOpen = false;
  function menu(el, ev) {
    const id = el._link && el._link.id;
    if (!id) return;
    menuOpener.set(id, el);
    openMenu("menu.show", { id }, ev);
  }
  // any menu C++ opens over the page (a sound's row, a route's Source): the action with the pointer's point and the
  // viewport's size; a press anywhere closes it as the setting's
  function openMenu(name, args, ev) {
    const at = ev || {};
    menuOpen = true;
    return action(name, Object.assign({}, args, { x: at.clientX || 0, y: at.clientY || 0, width: window.innerWidth, height: window.innerHeight }));
  }
  /* The element a setting's menu was opened on, for what opens beside it (Modulate's route box): the one right-clicked,
     else, drawn anew since (a card's render), the one now in its place (its part), else the setting's shown in a card
     before any other (a pinned copy elsewhere), else its first shown */
  function opener(id) {
    const el = menuOpener.get(id);
    if (el && el.isConnected) return el;
    const shown = (x) => x.getClientRects().length > 0;
    const part = el && el.getAttribute("part"), same = part && [...document.querySelectorAll(`[part="${CSS.escape(part)}"]`)].find(shown);
    if (same) return same;
    const all = [...document.querySelectorAll(`[setting="${CSS.escape(id)}"]`)].filter(shown);
    return all.find((x) => x.closest("cs-card")) || all[0] || null;
  }
  function closeMenu() {
    if (!menuOpen) return;
    menuOpen = false;
    action("menu.close");
  }
  // link.type { id }: Enter value…; { id, text, action, maxLength }: a name typed on the name line (a macro's Rename…)
  // from the synth's text, Return sends { id, text } to the action
  function typeFromMenu(e) {
    const el = e && opener(e.id);
    if (!el) return;
    if (e.action) type(el, { line: ".cs-name, .cs-pname", text: e.text, most: e.maxLength, done: (text) => action(e.action, { id: e.id, text }) });
    else type(el);
  }

  /* A value typed on a bound element's value line (its .cs-value), as the panel's typing box over its number: the
     text selected, Return sets it through setText (the synth reads it as its own words), Escape or leaving puts the
     value back. opts (link.type with an action): line, the line typed on; text, what it starts from; most, its
     letters; done(text), Return's doing in place of setText, an empty text too. */
  function type(el, opts = {}) {
    const id = el._link && el._link.id, at = el.querySelector && el.querySelector(opts.line || ".cs-value, .cs-pvalue");
    if (!id || !at || el.querySelector(".link-typing")) return;
    const box = document.createElement("input");
    box.className = "link-typing";
    box.value = (opts.text !== undefined ? String(opts.text) : entryOf(id).text || "").trim();
    if (opts.most) box.maxLength = opts.most;
    at.textContent = "";
    at.append(box);
    box.focus();
    box.select();
    let done = false;
    const close = (text) => {
      if (done) return;
      done = true;
      box.remove();
      if (text !== undefined && opts.done) { opts.done(text); show(el, entryOf(id)); }
      else if (text !== undefined && text !== "") setText(id, text); else show(el, entryOf(id));
    };
    box.addEventListener("keydown", (ev) => {
      ev.stopPropagation(); // the page's own keys (the computer keys, the octave) wait
      if (ev.key === "Enter") close(box.value);
      else if (ev.key === "Escape") close();
    });
    box.addEventListener("pointerdown", (ev) => ev.stopPropagation()); // no drag of the control under it
    box.addEventListener("blur", () => close());
  }

  /* The synth's notice (link.notice { words, ms }: a pin, a lock, a MIDI learn's prompt and what it heard, a rename):
     on the hint line over the mouse's words, as the panel's HintLine, for ms (0: until the next), empty words none. */
  let notice = null; // { words, until }
  function onNotice(n) {
    const line = document.querySelector("cs-hint");
    if (!line || !line.say) return;
    if (!line._linkSay) {
      line._linkSay = line.say;
      // _under: the words for the control under the pointer, a notice over them or not (hints.js)
      line.say = (t) => { line._under = t || ""; line._linkSay.call(line, notice && now() < notice.until ? notice.words : t); };
    }
    notice = n && n.words ? { words: n.words, until: n.ms > 0 ? now() + n.ms : Infinity } : null;
    line._linkSay.call(line, notice ? notice.words : "");
    const mine = notice;
    if (mine && n.ms > 0) setTimeout(() => { if (notice === mine) { notice = null; line._linkSay.call(line, ""); } }, n.ms);
  }

  /* The learn topic: the control a MIDI learn waits for marked (data-link-learning, its value line the tag), its old
     one shown again; Escape stops the page's own learn (learn.cancel), as the panel's. */
  function learnShown(l) {
    const was = learning.id;
    learning = l && l.id ? l : { id: "" };
    for (const id of new Set([was, learning.id])) { const e = id && entries.get(id); if (e) for (const el of e.els) show(el, e); }
  }

  function on(id, fn) {
    const e = entryOf(id);
    e.fns.add(fn);
    if (e.known) fn(e); else watch(id);
    return () => { e.fns.delete(fn); unwatchIfUnused(e); };
  }

  function subscribe(name, fn) {
    let t = topics.get(name);
    if (!t) { t = { data: undefined, fns: new Set() }; topics.set(name, t); }
    t.fns.add(fn);
    if (t.data !== undefined) fn(t.data);
    else {
      if (!subscribeQueue) {
        const q = subscribeQueue = new Set();
        Promise.resolve().then(async () => {
          subscribeQueue = null;
          await Link.ready;
          const reply = await backend.call("linkSubscribe", [...q]) || {};
          for (const n in reply) giveTopic(n, reply[n]);
        });
      }
      subscribeQueue.add(name);
    }
    return () => {
      t.fns.delete(fn);
      if (!t.fns.size) { topics.delete(name); Link.ready.then(() => backend.send("linkUnsubscribe", { names: [name] })); }
    };
  }

  // a topic sent as a patch (LinkBridge's tick: the pictures', the live meters and scope): `gone` the entries no longer
  // there, by object ({ cards: ["pA.amp"] }; a field with no keys gone whole), then each object's changed entries over the
  // last data, and any other field (a list, a number, none) whole as sent
  function patched(old, p) {
    const out = Object.assign({}, old);
    for (const k in p.gone || {}) {
      if (!p.gone[k].length) { delete out[k]; continue; }
      out[k] = Object.assign({}, out[k]);
      for (const key of p.gone[k]) delete out[k][key];
    }
    for (const k in p) {
      if (k === "patch" || k === "gone") continue;
      const v = p[k], entries = v && typeof v === "object" && !Array.isArray(v);
      out[k] = entries ? Object.assign({}, out[k] && typeof out[k] === "object" && !Array.isArray(out[k]) ? out[k] : {}, v) : v;
    }
    return out;
  }

  function giveTopic(name, data) {
    const t = topics.get(name);
    if (!t) return;
    if (data && data.patch) { if (t.data === undefined) return; data = patched(t.data, data); } // a patch before the whole: the whole comes with the subscribe's answer
    t.data = data;
    for (const fn of t.fns) { try { fn(data); } catch (err) { console.error(err); } }
  }

  function action(name, args) { return Link.ready.then(() => backend.call("linkAction", name, args || {})); }
  // a part's action whose refusal the player must see: the synth's reason on the hint line, never nothing
  // held on the line as the synth's notices are (LinkBridge's 4000), so it wins over a notice just before it
  const REFUSAL_MS = 4000;
  function act(name, args, what) {
    const say = (why) => onNotice({ words: (what || name) + ": " + why, ms: REFUSAL_MS });
    return action(name, args).then((r) => { if (!r || r.ok === false) say((r && r.error) || "no answer"); return r; },
                                    (err) => { say((err && err.message) || String(err)); return { ok: false, error: String(err) }; });
  }

  // ---- events from the synth ----------------------------------------------------------------------------------------
  // each tick said taken once handled (linkTaken): C++ sends the next only then, so ticks never line up behind a busy
  // page; what changed meanwhile comes in the next one, its newest state
  function onTick(t) {
    stats.ticks++;
    try {
      const values = t.values || {}, changed = t.topics || {};
      for (const id in values) if (entries.has(id)) take(id, values[id], false);
      for (const name in changed) giveTopic(name, changed[name]);
    } finally {
      if (backend && backend.taken) backend.taken();
    }
  }

  // the synth sends the descriptions that changed (a type's settings, a route's target) and only those are taken; the
  // rest stand. An event without them (an older synth) has every id watched again.
  async function onStructure(s) {
    if (s.described) { for (const id in s.described) if (entries.has(id)) take(id, s.described[id], true); }
    else { const ids = [...entries.keys()]; if (ids.length) await watch(ids); }
    for (const fn of structureFns) { try { fn(s); } catch (err) { console.error(err); } }
  }

  // ---- the two-second report, as the first pages send it -----------------------------------------------------------
  function report() {
    const rtt = stats.rtt.slice().sort((a, b) => a - b);
    const pick = (q) => rtt.length ? +rtt[Math.min(rtt.length - 1, Math.floor(q * rtt.length))].toFixed(2) : null;
    const line = {
      page: document.documentElement.dataset.linkPage || "link",
      framesPerSecond: +(stats.ticks / 2).toFixed(1),
      drawsPerSecond: +(stats.draws / 2).toFixed(1),
      dragRoundTripMs: { count: rtt.length, median: pick(0.5), p95: pick(0.95), max: rtt.length ? +rtt[rtt.length - 1].toFixed(2) : null },
      watched: entries.size,
      topics: topics.size,
    };
    Link.lastReport = line;
    // the line at the foot: shown where the page does not hide it, or with debug=1 in the address; in the app the
    // numbers go to the log either way (report)
    const el = document.getElementById("trialLine");
    if (el && debug) el.hidden = false;
    if (el && !el.hidden) el.textContent = (inJuce ? "live (link)" : "no synth: made-up data (link)")
      + " · " + line.framesPerSecond + " ticks/s in · " + line.drawsPerSecond + " draws/s · " + line.watched + " settings watched"
      + (rtt.length ? " · round trip median " + line.dragRoundTripMs.median + " ms, p95 " + line.dragRoundTripMs.p95 + " ms" : "");
    if (inJuce) backend.call("report", line);
    stats.ticks = 0; stats.draws = 0; stats.rtt = [];
  }
  // the frames the page draws, counted only with debug=1 (a frame asked for each frame keeps the page drawing)
  function countDraws() { if (!debug) return; stats.draws++; requestAnimationFrame(countDraws); }

  // ---- the two backends ---------------------------------------------------------------------------------------------
  async function juceBackend() {
    const juce = await import(new URL("juce/index.js", here).href);
    const fns = {};
    const b = window.__JUCE__.backend;
    const backendOf = {
      call: (name, ...args) => (fns[name] || (fns[name] = juce.getNativeFunction(name)))(...args),
      listen: (event, fn) => b.addEventListener(event, fn),
      taken: () => b.emitEvent("linkTaken", {}), // an event to C++, no answer to wait for (onTick)
      send: (event, payload) => b.emitEvent(event, payload), // the same for a set, a drag's begin and end, an unwatch
    };
    backendOf.listen("ping", (e) => backendOf.call("pong", e.seq));
    return backendOf;
  }

  function loadScript(src) {
    return new Promise((resolve, reject) => {
      const s = document.createElement("script");
      s.src = src;
      s.onload = resolve;
      s.onerror = () => reject(new Error("could not load " + src));
      document.head.appendChild(s);
    });
  }

  const Link = window.Link = {
    live: inJuce, ready: null, stats, lastReport: null,
    watch, unwatch: (ids) => { for (const id of [].concat(ids)) { const e = entries.get(id); if (e) { e.fns.clear(); unwatchIfUnused(e); } } },
    on, get: (id) => entries.get(id), set, setText, begin, end, reset, subscribe, action, act, menu, openMenu, type,
    opener,
    notice: (words) => onNotice({ words, ms: REFUSAL_MS }),
    listen: (event, fn) => Link.ready.then(() => backend.listen(event, fn)),
    onStructure: (fn) => { structureFns.add(fn); return () => structureFns.delete(fn); },
    list: () => Link.ready.then(() => backend.call("linkList")),
    bind, unbind, held: isHeld, afterHold,
    // a native function by name, for the page's own calls outside the link (shared/editor.js: editorKey)
    call: (name, ...args) => Link.ready.then(() => backend.call(name, ...args)),
  };

  Link.ready = (async () => {
    // the kit draws first: its elements have their move() and render() once CS.ready is done
    if (window.CS && window.CS.ready) await window.CS.ready;
    if (!inJuce && !window.LinkFake) await loadScript(new URL("link-fake.js" + new URL(here).search, here).href); // link.js's ?t= too
    backend = inJuce ? await juceBackend() : window.LinkFake.backend();
    for (const k of ["call", "send"]) { const fn = backend[k]; if (fn) backend[k] = (...a) => { stats.calls++; return fn.apply(backend, a); }; }
    backend.listen("link.tick", onTick);
    backend.listen("link.structure", onStructure);
    backend.listen("link.type", typeFromMenu);
    backend.listen("link.notice", onNotice);
    document.addEventListener("pointerdown", closeMenu, true);
    document.addEventListener("keydown", (ev) => { if (ev.key === "Escape" && learning.id) action("learn.cancel"); });
    if (inJuce) await backend.call("ready"); // C++ sends nothing before this
    setInterval(report, 2000);
    requestAnimationFrame(countDraws);
    return Link;
  })();
  // how a value control moves, as the panel's knobs (the knobs topic): the kit's drag and wheel read the panel's
  // drag-px=, fine-px= and wheel-step=
  Link.ready.then(() => subscribe("learn", learnShown));
  Link.ready.then(() => subscribe("knobs", (k) => {
    for (const p of document.querySelectorAll("cs-panel")) {
      if (k.dragPixels) p.setAttribute("drag-px", k.dragPixels);
      if (k.fineDragPixels) p.setAttribute("fine-px", k.fineDragPixels);
      if (k.wheelStep) p.setAttribute("wheel-step", k.wheelStep);
    }
  }));
  Link.ready.then(observe).catch((err) => {
    const el = document.getElementById("trialLine");
    if (el) { el.hidden = false; el.textContent = "link failed: " + err; }
    console.error(err);
  });
})();
