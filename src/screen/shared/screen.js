/* The page as the app's MCP server sees and works it (src/mcp/CoolSynthTools.cpp: read_screen, click, hover, drag,
   screenshot's areas). C++ runs these through the web view (WebBrowserComponent::evaluateJavascript); each answers
   with plain text, at once. Nothing here knows a part: a part is any element shown with a name, its part= (the
   page's names for the tools), else its setting= (the synth's id), else its id. A part named in a pane not shown (a
   Preferences section) is shown first, by the part its pane names (data-shown-by=). A part may name its own place for
   the pointer (csPoint(): a large view's dim, whose middle its box covers) and its value worked out when read
   (csValue(): a meter's level).

   CS_SCREEN.read(name)        every part shown: "name | tag | words | value | states | x,y,w,h", the box in the
                               view's pixels; first the view's size, the hint line and the focus. With a name, that
                               part and the parts inside it.
   CS_SCREEN.box(name)         "x,y,w,h" of a part shown, or "" (screenshot's area)
   CS_SCREEN.click(target, value, choice)
                               the pointer pressed and let go on the part's middle (or at "x,y"), as the mouse does,
                               on whatever lies there (a part named under an open box is not clicked: the answer
                               names the box and its ×); a value 0 to 1 moves a setting as one drag, a choice types it
                               (a setting's value line, or a text field's text), or picks that row in the page's menu
                               the part's click opens (an arp step's note or octave); on a picture's handle a choice
                               "x y" (0 to 1 of its picture) moves it there as one drag; right true: a right-click,
                               the page's menu there opened (a sample row's, a slot's), its rows clicked after
   CS_SCREEN.hover(target)     the pointer moved onto it ("nothing": off the page)
   CS_SCREEN.drag(from, onto, drop)
                               pressed on from, moved in steps onto onto, let go unless drop is false
   CS_SCREEN.release()         a drag kept in the air (drop false) let go where it is */
(function () {
  "use strict";

  const nameOf = (el) => el.getAttribute("part") || el.getAttribute("setting") || el.id || "";
  const NAMED = "[part], [setting], [id]";

  function shown(el) {
    if (!el.isConnected || el.closest("[hidden]")) return false;
    const r = el.getBoundingClientRect();
    if (!(r.width > 0 && r.height > 0)) return false;
    const s = getComputedStyle(el);
    return s.visibility !== "hidden" && s.display !== "none" && Number(s.opacity) !== 0;
  }

  // a part shown by that name; one in a pane shown one at a time (data-shown-by= the part that shows it: a Preferences
  // section's row in its list) is shown first by a click on that part, itself found the same way, so a tool needs no
  // step of its own
  const REVEAL_DEPTH = 3;
  function find(name, depth = 0) {
    const n = String(name || "");
    if (!n) return null;
    const esc = (v) => (window.CSS && CSS.escape ? CSS.escape(v) : v.replace(/["\\]/g, "\\$&"));
    const named = () => {
      const out = [];
      for (const sel of ['[part="' + esc(n) + '"]', '[setting="' + esc(n) + '"]', "#" + esc(n)]) {
        try { out.push(...document.querySelectorAll(sel)); } catch (e) { /* not a selector */ }
      }
      return out;
    };
    const look = () => named().find(shown) || null;
    const el = look();
    if (el || depth >= REVEAL_DEPTH) return el;
    for (const e of named()) {
      const pane = e.closest("[data-shown-by]");
      const opener = pane && !pane.closest("[hidden]") ? find(pane.getAttribute("data-shown-by"), depth + 1) : null;
      if (opener) { opener.click(); return look(); }
    }
    return null;
  }

  const round = (v) => Math.round(v);
  function boxOf(el) {
    const r = el.getBoundingClientRect();
    return round(r.left) + "," + round(r.top) + "," + round(r.width) + "," + round(r.height);
  }

  // an element's own words: its label, else its text with the named parts inside it left out, short
  function wordsOf(el) {
    const label = el.getAttribute("aria-label") || el.getAttribute("name") || "";
    if (label) return label;
    if (el.matches("input, textarea, select")) return "";
    let text = "";
    const walk = (node) => {
      for (const c of node.childNodes) {
        if (c.nodeType === 3) text += c.textContent;
        else if (c.nodeType === 1 && !c.matches(NAMED) && !c.hidden) walk(c);
      }
    };
    walk(el);
    text = text.replace(/\s+/g, " ").trim();
    return text.length > 80 ? text.slice(0, 79) + "\u2026" : text;
  }

  function valueOf(el) {
    if (el.csValue) return String(el.csValue()); // a value worked out when read (a meter's level)
    const id = el.getAttribute("setting");
    const entry = id && window.Link && Link.get ? Link.get(id) : null;
    // a knob's live dot (rings.js): where the modulation holds it now, in shares of its travel
    const live = el.hasAttribute("data-live") && Number.isFinite(el.csLive) ? " (live dot at " + Math.round(el.csLive * 100) + " %)" : "";
    // a fader's value line showing other words than its value (Volume's "Clip", "Limit -6 dB", topcard.js)
    const alarm = el.getAttribute("data-alarm") ? " (shows: " + el.getAttribute("data-alarm") + ")" : "";
    if (entry && entry.text !== undefined) return String(entry.text) + (entry.idle ? " (idle: " + (entry.idle.words || entry.idle) + ")" : "") + live + alarm;
    if (el.matches("input, textarea, select")) return String(el.value);
    return el.getAttribute("aria-valuetext") || el.getAttribute("value") || "";
  }

  // its states: the attributes set with no value (chosen, dim, on, open...), and aria's pressed, checked, expanded
  function statesOf(el) {
    const out = [];
    for (const a of el.attributes) if (a.value === "" && a.name !== "hidden" && !a.name.startsWith("data-")) out.push(a.name);
    for (const a of ["aria-pressed", "aria-checked", "aria-expanded", "aria-selected"]) {
      const v = el.getAttribute(a);
      if (v === "true") out.push(a.slice(5));
    }
    if (el.disabled) out.push("disabled");
    return out.join(" ");
  }

  function line(el) {
    return [nameOf(el), el.tagName.toLowerCase(), wordsOf(el), valueOf(el), statesOf(el), boxOf(el)].join(" | ");
  }

  function read(name) {
    const within = name ? find(name) : document.body;
    if (!within) return "Nothing named " + name + " is shown.";
    const hint = document.querySelector("cs-hint");
    const focus = document.activeElement && document.activeElement !== document.body ? document.activeElement.closest(NAMED) : null;
    const head = [
      "VIEW " + innerWidth + " x " + innerHeight + " px (boxes in these pixels; the page's own zoom " + ((document.body && document.body.currentCSSZoom) || 1) + ")",
      "HINT LINE: " + (hint ? hint.textContent.replace(/\s+/g, " ").trim() : ""),
      "FOCUS: " + (focus ? nameOf(focus) : "none"),
      "name | tag | words | value | states | x,y,w,h",
    ];
    const parts = [];
    if (name && within !== document.body) parts.push(line(within));
    for (const el of within.querySelectorAll(NAMED)) if (nameOf(el) && shown(el)) parts.push(line(el));
    return head.concat(parts).join("\n");
  }

  function box(name) {
    const el = find(name);
    return el ? boxOf(el) : "";
  }

  // ---- the pointer ------------------------------------------------------------------------------------------------
  // where a target is: "x,y" in the view's pixels, else a part's middle
  function pointOf(target) {
    const m = /^\s*(-?[\d.]+)\s*,\s*(-?[\d.]+)\s*$/.exec(String(target || ""));
    if (m) return { x: Number(m[1]), y: Number(m[2]), el: null };
    const el = find(target);
    if (!el) return null;
    // a part whose middle is covered by what it holds (a large view's dim) names a place of its own
    if (el.csPoint) { const at = el.csPoint(); return { x: at.x, y: at.y, el }; }
    const r = el.getBoundingClientRect();
    return { x: r.left + r.width / 2, y: r.top + r.height / 2, el };
  }

  let over = null, pressed = null; // the element under the pointer, the one pressed while a drag is held
  const base = (x, y, buttons) => ({ bubbles: true, cancelable: true, composed: true, view: window, clientX: x, clientY: y,
    screenX: x, screenY: y, button: 0, buttons, pointerId: 1, pointerType: "mouse", isPrimary: true });
  function send(el, type, x, y, buttons) {
    const init = base(x, y, buttons);
    const ev = type.startsWith("pointer") && typeof PointerEvent === "function" ? new PointerEvent(type, init) : new MouseEvent(type, init);
    el.dispatchEvent(ev);
  }
  function at(x, y) { return document.elementFromPoint(x, y) || document.body; }
  /* A press's pointer capture, as the browser keeps it for a hand's: the browser gives a made-up pointer none, so the
     element a press's setPointerCapture names is kept here and takes the press's moves and its release wherever the
     pointer is, then its lostpointercapture (a knob dragged past its own box goes on moving). */
  let captured = null;
  const realCapture = Element.prototype.setPointerCapture, realRelease = Element.prototype.releasePointerCapture;
  Element.prototype.setPointerCapture = function (id) {
    if (pressed && id === 1) captured = this;
    try { return realCapture.call(this, id); } catch (err) { if (captured !== this) throw err; }
  };
  Element.prototype.releasePointerCapture = function (id) {
    if (captured === this && id === 1) { captured = null; send(this, "lostpointercapture", 0, 0, 0); }
    try { return realRelease.call(this, id); } catch (_) { /* a made-up pointer's */ }
  };
  function moveTo(x, y, buttons) {
    if (pressed && captured && captured.isConnected) { send(captured, "pointermove", x, y, buttons); send(captured, "mousemove", x, y, buttons); return captured; }
    const el = at(x, y);
    if (el !== over) {
      if (over && over.isConnected) { send(over, "pointerout", x, y, buttons); send(over, "pointerleave", x, y, buttons); send(over, "mouseout", x, y, buttons); send(over, "mouseleave", x, y, buttons); }
      over = el;
      send(el, "pointerover", x, y, buttons); send(el, "pointerenter", x, y, buttons); send(el, "mouseover", x, y, buttons); send(el, "mouseenter", x, y, buttons);
    }
    send(el, "pointermove", x, y, buttons); send(el, "mousemove", x, y, buttons);
    return el;
  }
  function down(x, y) {
    const el = moveTo(x, y, 0);
    pressed = { el, x, y };
    send(el, "pointerdown", x, y, 1); send(el, "mousedown", x, y, 1);
    if (el.focus && el.tabIndex >= 0) el.focus();
    return el;
  }
  function up(x, y) {
    const el = at(x, y), from = pressed ? pressed.el : el, holder = captured && captured.isConnected ? captured : null;
    captured = null;
    send(holder || el, "pointerup", x, y, 0); send(el, "mouseup", x, y, 0);
    if (holder) send(holder, "lostpointercapture", x, y, 0);
    if (from === el || from.contains(el) || el.contains(from)) send(el, "click", x, y, 0);
    pressed = null;
    return el;
  }
  const said = (el, x, y) => (el ? nameOf(el.closest(NAMED) || el) || el.tagName.toLowerCase() : "nothing") + " at " + round(x) + "," + round(y);
  // an open box (box.js: [data-box], or a large view's dimmed cover) lying over a part named: the box, else null
  function coverOver(p) {
    if (!p.el) return null;
    const hit = document.elementFromPoint(p.x, p.y), cover = hit && hit.closest("[data-box], [data-box-cover]");
    if (!cover || cover.contains(p.el) || p.el.contains(cover)) return null;
    // a large view's dim takes a press there itself (box.js): the click goes on, and closes the view
    if (hit === cover && cover.csPressCloses) return null;
    // a dim holds its box, or has it in the place beside it (a dialog's, box.js)
    const beside = cover.nextElementSibling && cover.nextElementSibling.querySelector("[data-box]");
    return cover.matches("[data-box]") ? cover : cover.querySelector("[data-box]") || beside || cover;
  }

  // the page's menu open last: its row with those words picked, or why not
  function pickIn(choice, target) {
    const menu = [...document.querySelectorAll("cs-menu[open]")].pop();
    const row = menu && [...menu.querySelectorAll("cs-item")].find((r) => !r.hasAttribute("heading") && r.textContent.trim() === String(choice));
    if (!row) return menu ? "No row \"" + choice + "\" in the menu " + target + " opened." : "Not a field: " + target + " takes no text and opens no menu.";
    if (row.hasAttribute("dim")) return "\"" + choice + "\" is dim in the menu " + target + " opened" + (row.getAttribute("key") ? ": " + row.getAttribute("key") : "") + ".";
    row.click();
    return "Picked \"" + choice + "\" in the menu " + target + " opened.";
  }

  function click(target, value, choice, right) {
    const p = pointOf(target);
    if (!p) return "Nothing named " + target + " is shown.";
    // a right-click: the page's own menu there (a sample row's, a slot's), opened once the synth has answered; its
    // rows a click by their names or words after
    if (right) {
      const el = moveTo(p.x, p.y, 0);
      el.dispatchEvent(new MouseEvent("contextmenu", Object.assign(base(p.x, p.y, 0), { button: 2 })));
      return "Right-clicked " + said(el, p.x, p.y) + ".";
    }
    // a click by name on a part under an open box would land on the box: said, not done
    const none = (v) => v === undefined || v === null || v === "";
    const over = none(value) && (none(choice) || !(p.el && p.el.getAttribute("setting"))) ? coverOver(p) : null;
    if (over) { const n = nameOf(over); return target + " is under the open " + (n || "box") + ": close it first (" + (n ? n + ".close" : "its ×") + ", or Escape)."; }
    const id = p.el && p.el.getAttribute("setting");
    if (value !== undefined && value !== null && value !== "") {
      if (!id || !window.Link) return "Not a setting: " + target + " takes no value.";
      // through the action that moves it where it has one (link.js: data-link-moves, the synth's moves: Volume's
      // whole travel with its boost, the Split knob), as its drag does
      const entry = Link.get(id), via = p.el.dataset.linkMoves || (entry && entry.moves) || "";
      if (via) { Link.action(via, { phase: "begin" }); Link.action(via, { norm: Number(value) }); Link.action(via, { phase: "end" }); }
      else { Link.begin(id); Link.set(id, Number(value)); Link.end(id); }
      return "Set " + target + " to " + Number(value) + " of its travel, one drag.";
    }
    if (choice !== undefined && choice !== null && choice !== "") {
      // a picture's handle (grips.js): a choice "x y", 0 to 1 of its picture, moves it there as one drag
      const handle = p.el && p.el.closest && p.el.closest("[data-handle]");
      if (handle && handle.csMoveTo) {
        const [hx, hy] = String(choice).trim().split(/[\s,]+/).map(Number);
        if (!isFinite(hx) || !isFinite(hy)) return "A handle takes a choice \"x y\", each 0 to 1 of its picture.";
        return handle.csMoveTo(hx, hy);
      }
      // a part that takes a choice of its own (bigpicture.js: a count's number, an overview's span, a point added)
      const chooser = p.el && p.el.closest && p.el.closest("[data-choose]");
      if (chooser && chooser.csChoose) return chooser.csChoose(String(choice).trim());
      const field = p.el && (p.el.matches("input, textarea") ? p.el : p.el.querySelector("input, textarea"));
      if (field) {
        field.focus();
        field.value = String(choice);
        field.dispatchEvent(new Event("input", { bubbles: true }));
        field.dispatchEvent(new Event("change", { bubbles: true }));
        return "Typed \"" + choice + "\" in " + target + ".";
      }
      if (id && window.Link) { Link.setText(id, String(choice)); return "Typed \"" + choice + "\" on " + target + "'s value line."; }
      // a part whose click opens one of the page's menus (an arp step's note): clicked, then the row with those words
      down(p.x, p.y);
      up(p.x, p.y);
      return pickIn(choice, target);
    }
    down(p.x, p.y);
    const el = up(p.x, p.y);
    return "Clicked " + said(el, p.x, p.y) + ".";
  }

  function hover(target) {
    if (String(target) === "nothing") {
      if (over && over.isConnected) { send(over, "pointerout", -1, -1, 0); send(over, "pointerleave", -1, -1, 0); send(over, "mouseout", -1, -1, 0); send(over, "mouseleave", -1, -1, 0); }
      over = null;
      return "The pointer is off the page.";
    }
    const p = pointOf(target);
    if (!p) return "Nothing named " + target + " is shown.";
    return "The pointer rests on " + said(moveTo(p.x, p.y, 0), p.x, p.y) + ".";
  }

  const STEPS = 12; // moves between the press and the place it ends, as a hand's drag sends many
  function drag(from, onto, drop) {
    const a = pointOf(from);
    if (!a) return "Nothing named " + from + " is shown.";
    const b = String(onto || "") === "nothing" ? { x: -1, y: -1 } : pointOf(onto);
    if (!b) return "Nothing named " + onto + " is shown.";
    down(a.x, a.y);
    for (let i = 1; i <= STEPS; i++) moveTo(a.x + (b.x - a.x) * i / STEPS, a.y + (b.y - a.y) * i / STEPS, 1);
    if (drop === false) { pressed.x = b.x; pressed.y = b.y; return "Held over " + said(at(b.x, b.y), b.x, b.y) + ", not let go."; }
    return "Dragged from " + said(a.el, a.x, a.y) + " and let go on " + said(up(b.x, b.y), b.x, b.y) + ".";
  }

  function release() {
    if (!pressed) return "Nothing is held.";
    const { x, y } = pressed;
    return "Let go on " + said(up(x, y), x, y) + ".";
  }

  window.CS_SCREEN = { read, box, click, hover, drag, release };
})();
