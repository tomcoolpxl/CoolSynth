/* Editable pictures (docs/design/screen.md, "Editable pictures"): the one way a picture is edited with the
   mouse, on a card's small picture (pictures.js) and on a large view (bigpicture.js). The synth serves a picture's
   handles in the topic pictures, per key: { name, x, y (0 to 1 of the picture's box, down), axes (x, y or xy), kind
   (point, bend, bar, flag or band), says }, with label (an EQ band's number, a flag's tag), wheel (what the wheel does
   on it), a bar's w and base (its width and the line it stands on), a flag's side (its tag left or right of its line,
   at the top for a y under a half, else at the foot), a band's w (a span centred on x in the flags' tag row, dragged
   whole: a Sample's loop). This file draws each as a data-grip group (its resize or move cursor) with
   its grip mark (.edit-grip, faint at rest, full under the pointer and while held) in the picture's data-editable well,
   and sends what the mouse does; the synth maps it to its settings and serves the picture again:
     a drag        picture.drag { key, handle, x, y, fine, free, phase }: begin at the press, move as the pointer moves
                   (one a frame, the newest), end at the release; x and y where the handle is to go, 0 to 1 of the box
                   (the pointer, less where on the handle it was pressed, so a press off its middle does not jump); fine
                   while Shift is held, as on the page's knobs; free while Alt is (off the synth's snap). A press on a
                   bar's column takes that bar; a drag across the bars draws, each move naming the bar under the
                   pointer. One drag, one undo step (the synth's).
     double-click  picture.reset { key, handle }: the handle's default; off the handles, where the entry says adds,
                   picture.add { key, x, y, free }
     the wheel     picture.wheel { key, handle, steps } on a handle that says what the wheel does (an EQ band's Width)
     a drag off    where the entry says selects (a Sample's), picture.select { key, x, y, phase }: begin at the press,
       the handles a move a frame, end at the release, x and y the pointer's, 0 to 1 of the box; the synth keeps the
                   selection, drops it at a press off the box, and serves it with the picture
   The handle dragged is held at the pointer (on its axes, inside the box) until the synth's answer to the release is
   in, as the Arp's large view holds a bar; not after Shift moved it, which leaves it short of the pointer. The hint line
   says the handle's words and what the mouse does. Each handle is a part for the MCP server, "<key>.<name>", its value
   its words; a click there with a choice "x y" moves it as one drag (screen.js). Nothing here knows a picture. */
(function () {
  "use strict";
  const NS = "http://www.w3.org/2000/svg";
  const el = (tag, attrs) => { const e = document.createElementNS(NS, tag); for (const k in attrs || {}) e.setAttribute(k, attrs[k]); return e; };
  const set = (e, attrs) => { for (const k in attrs) e.setAttribute(k, attrs[k]); };
  const clamp = (v) => Math.min(1, Math.max(0, v));
  const DOT = " \u00B7 ";
  const DRAGS = { x: "drag sideways", y: "drag up and down", xy: "drag" };
  // a handle's mouse words, after its own
  const mouseWords = (h) => [h.kind === "bar" ? "drag, across the bars: draw" : DRAGS[h.axes] || "drag", "Shift: fine", "double-click: default"]
    .concat(h.wheel ? ["wheel: " + h.wheel] : []).join(DOT);
  const wordsOf = (h) => (h.says ? h.says + DOT : "") + mouseWords(h);
  const say = (words) => { const h = document.querySelector("cs-hint"); if (h && h.say) h.say(words); };
  // a token of the picture's in px (style.css), read where the drawing needs a length
  const token = (at, name) => (typeof getComputedStyle === "function" ? parseFloat(getComputedStyle(at).getPropertyValue(name)) || 0 : 0);
  // a drag's end that changed nothing brings no new picture: the handle let go after this long without one (ms)
  const ANSWER_WAIT = 500;

  /* attach(host, key, opts): the handles of picture `key` drawn in opts.svg and worked from host (the well that takes
     the pointer). opts.plot(): the element whose box is the picture's box (the pointer's 0 to 1); opts.size(): that box
     in opts.svg's units { w, h }; opts.origin(): its top left there (default 0, 0); opts.readout(handle or null), where
     given: the handle held, else under the pointer, as it changes (a large view's readout line). Answers { show(entry), redraw(),
     stop() }: show takes the topic's entry for the key each time it comes. */
  function attach(host, key, opts) {
    const layer = el("g", { class: "grips" });
    opts.svg.append(layer);
    const groups = new Map(); // a handle's name -> { g, parts, kind }
    let entry = null, last = "", held = null, drag = null, pointing = "", pressed = "", waiting = false, timer = 0;
    const handles = () => (entry && Array.isArray(entry.handles) ? entry.handles : []);
    const find = (name) => handles().find((h) => h.name === name);
    const barAt = (x) => handles().find((h) => h.kind === "bar" && Math.abs(x - h.x) <= (h.w || 0) / 2);
    const shareAt = (ev) => { const r = opts.plot().getBoundingClientRect(); return { x: (ev.clientX - r.left) / (r.width || 1), y: (ev.clientY - r.top) / (r.height || 1) }; };

    function make(h) {
      const g = el("g", { "data-handle": h.name, "data-grip": ["x", "y", "xy"].includes(h.axes) ? h.axes : "xy", part: key + "." + h.name });
      const parts = {};
      if (h.kind === "bar") {
        // the bar's column (where a press takes it), the bar from its base line, its notch inside its moving edge
        parts.lane = el("rect", { class: "grip-lane" });
        parts.bar = el("rect", { class: "grip-bar" });
        parts.grip = el("rect", { class: "edit-grip" });
        g.append(parts.lane, parts.bar, parts.grip);
      } else if (h.kind === "band") {
        // a span in the flags' tag row (a Sample's loop), dragged whole: its body (where a press takes it) and its grip
        // in its middle
        parts.body = el("rect", { class: "grip-band" });
        parts.grip = el("rect", { class: "edit-grip" });
        g.append(parts.body, parts.grip);
      } else if (h.kind === "flag") {
        // a line across the picture, the room a press finds it in, its tag at the top or the foot with its words (the grip)
        parts.hit = el("rect", { class: "grip-flag-hit" });
        parts.line = el("line", { class: "grip-flag-line" });
        parts.tag = el("rect", { class: "grip-flag-tag" });
        parts.grip = el("text", { class: "edit-grip grip-label grip-flag-label" });
        g.append(parts.hit, parts.line, parts.tag, parts.grip);
      } else {
        // the room a press finds it in, the mark, its grip: a dot in its middle, or its number where it has one
        parts.hit = el("circle", { class: "grip-hit" });
        parts.mark = el("circle", { class: h.kind === "bend" ? "grip-bend" : "grip-point" + (h.label ? " labelled" : "") });
        parts.grip = el(h.label ? "text" : "circle", { class: "edit-grip" + (h.label ? " grip-label" : " grip-dot") });
        g.append(parts.hit, parts.mark, parts.grip);
      }
      g.csMoveTo = (x, y) => moveTo(h.name, x, y); // the MCP's click with a choice "x y" (screen.js)
      layer.append(g);
      return { g, parts, kind: h.kind };
    }
    function place(o, h) {
      const { w, h: H } = opts.size(), at = opts.origin ? opts.origin() : { x: 0, y: 0 };
      let x = h.x, y = h.y;
      if (held && held.name === h.name && !held.fine) { if (h.axes !== "y") x = clamp(held.x); if (h.axes !== "x") y = clamp(held.y); }
      if (h.kind === "bar") {
        const gap = token(host, "--grip-bar-gap"), notch = token(host, "--grip-notch");
        const left = at.x + (x - (h.w || 0) / 2) * w + gap, wide = Math.max(1, (h.w || 0) * w - 2 * gap);
        const base = at.y + (h.base === undefined ? 1 : h.base) * H, top = at.y + y * H;
        set(o.parts.lane, { x: left, y: at.y, width: wide, height: H });
        set(o.parts.bar, { x: left, y: Math.min(base, top), width: wide, height: Math.max(1, Math.abs(base - top)) });
        set(o.parts.grip, { x: left + wide / 4, width: wide / 2, height: notch, y: top <= base ? Math.min(base - notch, top + notch) : Math.max(base, top - 2 * notch) });
      } else if (h.kind === "band") {
        // held at the pointer by its middle, its width as served; in the tag row at the top or the foot as a flag's
        const tall = token(host, "--grip-flag-tag"), grip = token(host, "--grip-band-grip"), notch = token(host, "--grip-notch");
        const wide = Math.max(1, (h.w || 0) * w), left = at.x + x * w - wide / 2, top = y < 0.5 ? at.y : at.y + H - tall;
        set(o.parts.body, { x: left, y: top, width: wide, height: tall });
        const mark = Math.min(grip, wide / 2);
        set(o.parts.grip, { x: left + (wide - mark) / 2, y: top + (tall - notch) / 2, width: mark, height: notch });
      } else if (h.kind === "flag") {
        const lx = at.x + x * w, tall = token(host, "--grip-flag-tag"), pad = token(host, "--grip-flag-pad"), hit = token(host, "--grip-flag-hit");
        o.parts.grip.textContent = h.label || "";
        const wide = (o.parts.grip.getComputedTextLength ? o.parts.grip.getComputedTextLength() : 0) + 2 * pad;
        const right = h.side !== "left", top = y < 0.5 ? at.y : at.y + H - tall, left = right ? lx : lx - wide;
        set(o.parts.line, { x1: lx, x2: lx, y1: at.y, y2: at.y + H });
        set(o.parts.hit, { x: lx - hit, y: at.y, width: 2 * hit, height: H });
        set(o.parts.tag, { x: left, y: top, width: wide, height: tall });
        set(o.parts.grip, { x: left + wide / 2, y: top + tall / 2 });
      } else {
        o.g.setAttribute("transform", `translate(${(at.x + x * w).toFixed(1)} ${(at.y + y * H).toFixed(1)})`);
        if (h.label) o.parts.grip.textContent = h.label;
      }
      o.g.setAttribute("aria-label", h.name);
      o.g.setAttribute("aria-valuetext", h.says || "");
      o.g.setAttribute("hint", wordsOf(h));
      o.g.toggleAttribute("data-held", !!(drag && held && held.name === h.name));
    }
    function draw() {
      const list = handles(), names = new Set(list.map((h) => h.name));
      for (const [n, o] of groups) if (!names.has(n) || o.kind !== find(n).kind) { o.g.remove(); groups.delete(n); }
      for (const h of list) {
        let o = groups.get(h.name);
        if (!o) groups.set(h.name, (o = make(h)));
        place(o, h);
      }
    }
    // the words for the handle held or under the pointer, again when the synth's words for it change; opts.readout(h)
    // too where the picture has a readout line (a large view's): the handle, or null for none
    function sayNow() {
      const h = find(drag && held ? held.name : pointing);
      if (h) say(wordsOf(h));
      if (opts.readout) opts.readout(h || null);
    }
    function show(e) {
      entry = e || null;
      if (waiting) { waiting = false; clearTimeout(timer); held = null; } // the answer to the release is in
      const now = JSON.stringify(handles()) + (held ? "held" : "");
      if (now === last) return;
      last = now;
      draw();
      sayNow();
    }
    function redraw() { last = ""; draw(); }

    // ---- the mouse --------------------------------------------------------------------------------------------------
    let pending = null, queued = false;
    const send = (args, action) => Link.action(action || "picture.drag", Object.assign({ key }, args));
    function flush() { queued = false; if (!pending) return; const a = pending; pending = null; send(a.args, a.action); }
    // a move a frame, the newest (a hidden page draws no frames: a timer too, as link.js's sets)
    function queue(args, action) { pending = { args, action }; if (queued) return; queued = true; requestAnimationFrame(flush); setTimeout(flush, 50); }

    // a drag off the handles where the picture selects: the pointer's place told, the synth's to map and keep
    let selecting = false;
    function selectMove(ev) { if (!selecting) return; const s = shareAt(ev); queue({ phase: "move", x: s.x, y: s.y }, "picture.select"); }
    function selectUp(ev) {
      if (!selecting) return;
      selecting = false;
      for (const [type, fn] of [["pointermove", selectMove], ["pointerup", selectUp], ["pointercancel", selectUp]]) host.removeEventListener(type, fn);
      const s = shareAt(ev);
      pending = null; // the release carries the last place
      send({ phase: "end", x: s.x, y: s.y }, "picture.select");
    }
    function selectDown(ev, s) {
      ev.preventDefault();
      ev.stopPropagation();
      selecting = true;
      send({ phase: "begin", x: s.x, y: s.y }, "picture.select");
      if (host.setPointerCapture && ev.pointerId !== undefined) try { host.setPointerCapture(ev.pointerId); } catch (_) { /* a made-up pointer */ }
      host.addEventListener("pointermove", selectMove);
      host.addEventListener("pointerup", selectUp);
      host.addEventListener("pointercancel", selectUp);
    }
    const handleOf = (ev) => { const g = ev.target && ev.target.closest ? ev.target.closest("[data-handle]") : null; return g && layer.contains(g) ? find(g.getAttribute("data-handle")) : null; };

    function down(ev) {
      if (ev.button !== 0 || !entry || drag || selecting) return;
      const s = shareAt(ev), h = handleOf(ev) || barAt(s.x);
      if (!h) { pressed = ""; if (entry.selects) selectDown(ev, s); return; } // a double-click here is off the handles
      ev.preventDefault();
      ev.stopPropagation(); // the card's own press (its head's drag) is not this one
      const off = h.kind === "bar" ? { x: 0, y: 0 } : { x: h.x - s.x, y: h.y - s.y };
      drag = { name: h.name, kind: h.kind, off, moved: !!ev.shiftKey };
      pressed = h.name;
      held = { name: h.name, x: s.x + off.x, y: s.y + off.y, fine: !!ev.shiftKey };
      waiting = false;
      clearTimeout(timer);
      send({ phase: "begin", handle: h.name, x: held.x, y: held.y, fine: !!ev.shiftKey, free: !!ev.altKey });
      if (host.setPointerCapture && ev.pointerId !== undefined) try { host.setPointerCapture(ev.pointerId); } catch (_) { /* a made-up pointer */ }
      host.addEventListener("pointermove", move);
      host.addEventListener("pointerup", up);
      host.addEventListener("pointercancel", up);
      redraw();
      sayNow();
    }
    function at(ev) {
      const s = shareAt(ev), fine = !!ev.shiftKey;
      // across the bars, the one under the pointer; with Shift the bar pressed alone
      const bar = drag.kind === "bar" && !fine ? barAt(s.x) : null;
      if (drag.kind !== "bar" && fine) drag.moved = true; // a point moved by Shift stays short of the pointer
      return { name: bar ? bar.name : drag.name, x: s.x + drag.off.x, y: s.y + drag.off.y, fine, free: !!ev.altKey };
    }
    function move(ev) {
      if (!drag) return;
      const p = at(ev);
      held = { name: p.name, x: p.x, y: p.y, fine: drag.kind === "bar" ? p.fine : drag.moved };
      queue({ phase: "move", handle: p.name, x: p.x, y: p.y, fine: p.fine, free: p.free });
      redraw();
      sayNow();
    }
    function up(ev) {
      if (!drag) return;
      for (const [type, fn] of [["pointermove", move], ["pointerup", up], ["pointercancel", up]]) host.removeEventListener(type, fn);
      const p = at(ev);
      pending = null; // the release carries the last place
      drag = null;
      send({ phase: "end", handle: p.name, x: p.x, y: p.y, fine: p.fine, free: p.free }).then(() => {
        waiting = true;
        clearTimeout(timer);
        timer = setTimeout(() => { if (!waiting) return; waiting = false; held = null; redraw(); }, ANSWER_WAIT);
      });
      redraw();
    }
    function dbl(ev) {
      // the pointer held by the well while pressed, the click lands on the well: the handle pressed last is the one
      const s = shareAt(ev), h = handleOf(ev) || (pressed && find(pressed)) || barAt(s.x);
      if (!h) {
        // off the handles, on a picture that takes a point there (the synth serves adds: the drawn LFO's)
        if (!entry || !entry.adds || s.x < 0 || s.x > 1 || s.y < 0 || s.y > 1) return;
        ev.preventDefault();
        ev.stopPropagation();
        Link.act("picture.add", { key, x: s.x, y: s.y, free: !!ev.altKey }, "Add a point");
        return;
      }
      ev.preventDefault();
      ev.stopPropagation();
      Link.act("picture.reset", { key, handle: h.name }, "Default");
    }
    function wheel(ev) {
      const h = handleOf(ev);
      if (!h || !h.wheel || !ev.deltaY) return;
      ev.preventDefault();
      ev.stopPropagation();
      Link.act("picture.wheel", { key, handle: h.name, steps: ev.deltaY < 0 ? 1 : -1 }, h.wheel);
    }
    const over = (ev) => { const h = handleOf(ev); pointing = h ? h.name : ""; if (opts.readout && !drag) opts.readout(h || null); };
    host.addEventListener("pointerdown", down);
    host.addEventListener("dblclick", dbl);
    host.addEventListener("wheel", wheel, { passive: false });
    layer.addEventListener("pointerover", over);
    layer.addEventListener("pointerleave", () => { pointing = ""; if (opts.readout && !drag) opts.readout(null); });

    // a handle moved to x, y (0 to 1 of the box) as one drag, without a mouse
    function moveTo(name, x, y) {
      const h = find(name);
      if (!h) return "No handle " + name + " on " + key + ".";
      send({ phase: "begin", handle: name, x: h.x, y: h.kind === "bar" ? y : h.y, fine: false });
      send({ phase: "move", handle: name, x, y, fine: false });
      send({ phase: "end", handle: name, x, y, fine: false });
      return "Moved " + key + "." + name + " to " + x + ", " + y + " of its picture, one drag.";
    }

    function stop() {
      host.removeEventListener("pointerdown", down);
      host.removeEventListener("dblclick", dbl);
      host.removeEventListener("wheel", wheel);
      for (const [type, fn] of [["pointermove", move], ["pointerup", up], ["pointercancel", up],
                                ["pointermove", selectMove], ["pointerup", selectUp], ["pointercancel", selectUp]]) host.removeEventListener(type, fn);
      clearTimeout(timer);
      layer.remove();
    }
    // a selection made as one drag from x0 to x1 (0 to 1 of the box), without a mouse
    function selectAcross(x0, x1) {
      for (const [phase, x] of [["begin", x0], ["move", x1], ["end", x1]]) send({ phase, x, y: 0.5 }, "picture.select");
    }
    // a handle held, or its release not yet answered (pictures.js keeps the grips while so)
    const busy = () => !!(drag || held || waiting);
    return { show, redraw, stop, selectAcross, busy };
  }

  window.PictureGrips = { attach, wordsOf };
})();
