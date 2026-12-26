/* The Matrix view and a setting's routes box (docs/design/web-ui-trial.md, "The Matrix view"). The page draws them;
   what they list and do is the synth's: the link's topic routes (made in C++ by the panel Matrix's own code,
   RouteLines.h: the groups, the lines, the target's words, the source's colour), the amount bound by its setting=,
   the Source, Scaled by and Curve menus the synth's (route.menu), bypass and remove its actions (route.set,
   route.remove). After a knob menu's Modulate with the synth says which route it made (the event route.made): the box
   opens beside that knob with the setting's routes, the new one lit. The Mods strip of the Synth view stands under the
   list while the Matrix shows. Its scripts run in the head, so it starts once the document is there (Link.ready). */
Link.ready.then(() => {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const make = (tag, cls, text) => {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const dot = " \u00B7 ", arrow = " \u2192 ";
  // a look colour by its name, as the kit sets them on the panel ("seqHue": --cs-seq-hue)
  const colourOf = (name) => "var(--cs-" + String(name || "ink").replace(/[A-Z]/g, (c) => "-" + c.toLowerCase()) + ")";

  const list = $("routeList"), view = $("matrixView"), box = $("routeBox");
  let data = null, boxFor = null; // boxFor: { id, key } while the box is open
  const opened = new Set();      // the groups whose fixed rows are unfolded: the page's own, as the panel's view

  // ---- a route's row: the list's and the box's --------------------------------------------------------------------
  function menuButton(r, field, words, hint) {
    const b = make("cs-button", "route-" + field, words);
    b.setAttribute("part", "matrix.route." + field);
    b.setAttribute("hint", hint + dot + "click: change");
    b.addEventListener("click", (ev) => Link.openMenu("route.menu", { key: r.key, field }, ev));
    return b;
  }

  function rowOf(r, lit) {
    const el = make("div", "route");
    el.dataset.key = r.key;
    el.style.setProperty("--route-hue", colourOf(r.colour));
    el.toggleAttribute("idle", !!(r.stale || r.slotEmpty));
    el.toggleAttribute("fixed", !!r.fixed);
    el.toggleAttribute("bypassed", !!r.bypassed);
    el.toggleAttribute("lit", !!lit);
    if (r.idle) el.setAttribute("hint", r.sourceName + arrow + r.targetName + dot + r.idle);
    // the target: its tag (a slot's name, "VA 2"; "AMP") and what follows ("Detune", "Ladder · Cutoff")
    const target = make("span", "route-target");
    target.append(make("span", "cs-pill-tag", r.tag), make("span", "route-words", r.target));
    if (r.fixed) {
      // a connection the engine always makes: read only (D378)
      el.append(make("span", "route-lamp-place"), make("span", "route-source route-name", r.sourceName), make("span", "route-amount"), target,
                make("span", "route-via route-name", r.viaName), make("span", "route-curve route-name", r.curveName), make("span", "route-remove-place"));
      el.setAttribute("hint", r.sourceName + arrow + r.targetName + ": fixed");
      return el;
    }
    const lamp = make("cs-switch", "route-lamp");
    lamp.setAttribute("data-link", "off");
    lamp.setAttribute("part", "matrix.route.bypass");
    lamp.toggleAttribute("on", !r.bypassed);
    lamp.setAttribute("hint", (r.bypassed ? "Bypassed: the modulation moves nothing" : "On: the modulation moves its target") + dot + "click: " + (r.bypassed ? "on" : "bypass"));
    lamp.addEventListener("click", () => Link.action("route.set", { key: r.key, field: "bypass", value: !r.bypassed }));
    const amount = make("cs-amount", "route-amount");
    amount.setAttribute("setting", r.amount);
    amount.setAttribute("part", "matrix.route.amount");
    const remove = make("cs-button", "cs-plain route-remove", "\u00D7");
    remove.setAttribute("part", "matrix.route.remove");
    remove.setAttribute("hint", "Remove modulation" + dot + "click");
    remove.addEventListener("click", () => Link.action("route.remove", { key: r.key }));
    el.append(lamp, menuButton(r, "source", r.sourceName, "Source: " + r.sourceName), amount, target,
              menuButton(r, "via", r.viaName, "Scaled by: " + r.viaName), menuButton(r, "curve", r.curveName, "Curve: " + r.curveName), remove);
    return el;
  }

  // the head line over the first group: the synth's word for each column (the panel list's: source, amount, target,
  // what scales it, curve), laid on a row's own columns (style.css), the lamp's and the ×'s left empty
  function columnsLine(words) {
    const el = make("div", "route-columns");
    const fields = ["source", "amount", "target", "via", "curve"];
    el.append(make("span"), ...fields.map((f, k) => make("span", "route-" + f, words[k] || "")), make("span"));
    return el;
  }

  // ---- the list -------------------------------------------------------------------------------------------------------
  // the rows are made again only when the routes changed (the topic's data): the amounts move by their setting=
  let drawn = "";
  function draw() {
    if (!data) return;
    const now = JSON.stringify(data.routes) + JSON.stringify(data.groups) + JSON.stringify(data.columns) + [...opened].join();
    if (now === drawn) return;
    drawn = now;
    const out = [];
    const routes = data.routes || [];
    if (!routes.some((r) => !r.fixed)) out.push(make("div", "route-empty", data.empty));
    let headed = false;
    (data.groups || []).forEach((g, i) => {
      const mine = routes.filter((r) => r.group === i), free = mine.filter((r) => !r.fixed), fixed = mine.filter((r) => r.fixed);
      if (!g.shown) return;
      if (!headed) { headed = true; out.push(columnsLine(data.columns || [])); }
      out.push(make("div", "route-head", g.head));
      for (const r of free) out.push(rowOf(r, false));
      if (!fixed.length) return;
      // the fixed rows last, folded into one line that opens into them
      const open = opened.has(i);
      const fold = make("div", "route-fold", (open ? "\u25BE " : "\u25B8 ") + g.fixed);
      fold.setAttribute("part", "matrix.fixed");
      fold.setAttribute("hint", g.fixed + dot + (open ? "click: hide" : "click: show"));
      fold.addEventListener("click", () => { if (open) opened.delete(i); else opened.add(i); draw(); });
      out.push(fold);
      if (open) for (const r of fixed) out.push(rowOf(r, false));
    });
    list.replaceChildren(...out);
    drawBox();
  }

  // ---- the Mods strip under the list while the Matrix shows ---------------------------------------------------------
  const mods = document.querySelector('#synthLanes cs-lane[data-holds="modulators"]');
  const home = mods ? { parent: mods.parentElement, next: mods.nextElementSibling } : null;
  Play.onState("view", (v) => {
    if (!mods) return;
    if (v === "matrix" && mods.parentElement !== view) view.append(mods);
    else if (v !== "matrix" && mods.parentElement === view) home.parent.insertBefore(mods, home.next);
  });

  // ---- the box: a setting's routes beside its knob, after Modulate with -------------------------------------------
  function drawBox() {
    if (!boxFor || !data) return;
    const mine = (data.routes || []).filter((r) => r.targetId === boxFor.id && !r.fixed);
    const first = mine[0];
    $("routeBoxHead").textContent = first ? first.targetName : boxFor.id;
    $("routeBoxRows").replaceChildren(...mine.map((r) => rowOf(r, r.key === boxFor.key)));
  }
  function openBox(e) {
    if (!e || !e.id) return;
    boxFor = { id: e.id, key: e.key };
    drawBox();
    box.hidden = false;
    // beside the knob: right of it, else left, inside the place it is laid out in; in that place's own pixels (the
    // rects over the page's zoom, as the kit's menus)
    const knob = Link.opener(e.id), place = box.offsetParent || document.body;
    const k = place.currentCSSZoom || 1, room = place.getBoundingClientRect();
    const at = knob && knob.isConnected ? knob.getBoundingClientRect() : { left: room.left, right: room.left, top: room.top };
    const wide = box.offsetWidth || 0, high = box.offsetHeight || 0, roomWide = room.width / k, roomHigh = room.height / k;
    const right = (at.right - room.left) / k, left = (at.left - room.left) / k, top = (at.top - room.top) / k;
    box.style.left = Math.max(0, right + wide <= roomWide ? right : left - wide) + "px";
    box.style.top = Math.max(0, Math.min(top, roomHigh - high)) + "px";
  }
  function closeBox() { box.hidden = true; boxFor = null; }
  Link.listen("route.made", openBox);
  $("routeBoxClose").addEventListener("click", closeBox);
  document.addEventListener("keydown", (ev) => { if (ev.key === "Escape" && boxFor) closeBox(); });
  // a press outside closes it; the synth's menu, opened from a row in it, is a window of its own and takes no press here
  document.addEventListener("pointerdown", (ev) => { if (boxFor && !box.contains(ev.target)) closeBox(); }, true);

  Link.subscribe("routes", (d) => { data = d; draw(); });
});
