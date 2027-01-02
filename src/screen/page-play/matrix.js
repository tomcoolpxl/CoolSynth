/* The Matrix view and a setting's routes box (docs/design/screen.md, "The Matrix view"). The page draws them;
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

  const list = $("routeList"), view = $("matrixView");
  let data = null, boxFor = null; // boxFor: { id, key, moves } while the box is open
  let selected = "";              // the route a modulator's Matrix button shows (select, below)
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
    amount.toggleAttribute("data-bent", !!r.pitch); // small pitch amounts easy to set (link.js bentPlace)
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

  /* ---- + Add route (D720): under each layer's routes, in the Modulator column: a menu of the sources, in the columns
     Modulate with has, then one of the settings the source can move (route.reach), a column a card; the pick makes the
     route (route.add, +25 % or -25 % as a drop), whose row is lit, its amount, Scaled by and Curve to set there. A source's
     name is the synth's choice for it (a matrix row's Source), a macro's its own (the topic pinned); a pinned knob is no
     source. */
  let sourceNames = [], pins = [];
  Link.on("pA.mod1.src", (e) => { sourceNames = e.choices || []; });
  Link.subscribe("pinned", (p) => { pins = (p && p.knobs) || []; });
  function sourceItems() {
    const knobOf = (name) => pins.find((k) => name === "Macro " + k.number);
    return (data.sourceGroups || []).flatMap((g) => g.sources.filter((s) => sourceNames[s]).map((s) => {
      const knob = knobOf(sourceNames[s]);
      return { name: knob && knob.kind === "macro" ? knob.name : sourceNames[s], head: g.name, source: s, pin: !!knob && knob.kind === "pin" };
    })).filter((it) => !it.pin);
  }
  function addRow(letter) {
    const el = make("div", "route"), b = make("cs-button", "route-add", "+ Add route");
    b.setAttribute("part", "matrix.add." + letter);
    b.setAttribute("hint", "Add route" + dot + "click: pick a modulator, then what it moves in Layer " + letter);
    b.addEventListener("click", () => SynthComponent.menu(b, "Modulator", sourceItems(), (name, it) => pickTarget(b, letter, it.source)));
    el.append(make("span"), b);
    return el;
  }
  // the settings a source can move in a layer, as a menu under `opener`; also a modulator's card's words in the Matrix
  // view (mods.js)
  function pickTarget(opener, letter, source) {
    const it = sourceItems().find((x) => x.source === source), name = it ? it.name : sourceNames[source] || "";
    return Link.act("route.reach", { layer: letter, source }, name).then((a) => {
      if (!a || !a.ok) return;
      if (!a.ids.length) { Link.notice(name + dot + "nothing left for it to move in Layer " + letter); return; }
      // described by the synth for this menu only: what nothing else on the page shows is let go again
      const stops = a.ids.map((id) => Link.on(id, () => {}));
      Link.watch(a.ids).then((all) => {
        stops.forEach((stop) => stop());
        const items = a.ids.filter((id) => all[id] && !all[id].absent)
          .map((id) => ({ id, name: all[id].name, head: all[id].where.replace(/^[AB] /, "").replace(/^[AB]?$/, "Layer " + letter) }));
        // in a task of its own: the click that asked for it first shuts the menu it was in (the kit's, on the document)
        setTimeout(() => SynthComponent.menu(opener, name + " moves", items, (words, to) =>
          Link.act("route.add", { layer: letter, source, id: to.id }, name).then((r) => {
            if (!r || !r.ok) return;
            select(r.key); // lit now, or once the routes topic has its row (draw)
            Link.notice(name + arrow + to.head + dot + words + dot + "set its amount in its row");
          }), { open: true, wraps: true }), 0);
      });
    });
  }

  // ---- the list -------------------------------------------------------------------------------------------------------
  // the rows are made again only when the routes changed (the topic's data): the amounts move by their setting=
  let drawn = "";
  function draw() {
    if (!data) return;
    const now = JSON.stringify(data.routes) + JSON.stringify(data.groups) + JSON.stringify(data.columns) + [...opened].join();
    if (now === drawn) return;
    // an amount held (its words change as it moves): the rows made again once it is let go (link.js held)
    if (Link.held(list) || Link.held($("routeBoxRows"))) { Link.afterHold(draw); return; }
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
      if (i < 2) out.push(addRow("AB"[i])); // the layers' own groups (RouteLines.h groupName: Layer A, Layer B, then the effects')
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
    fitTarget();
    if (selected) select(selected); // made again: the shown route lit again
    drawBox();
  }
  // the target column as wide as its longest words shown (the routes' own, with their tags, and the column's word):
  // each row laid at its own words' width, the widest kept for all (style.css --route-target); again when the view
  // shows, as a hidden list has no widths
  let fitted = "";
  function fitTarget() {
    if (fitted === drawn) return;
    view.style.setProperty("--route-target", "max-content");
    const widest = Math.max(0, ...[...list.querySelectorAll(":scope > :is(.route, .route-columns) > .route-target")].map((c) => Box.own(c).width));
    if (widest > 0) { view.style.setProperty("--route-target", Math.ceil(widest) + "px"); fitted = drawn; }
    else view.style.removeProperty("--route-target");
  }

  // ---- the Mods strip under the list while the Matrix shows ---------------------------------------------------------
  const mods = document.querySelector('#synthLanes cs-lane[data-holds="modulators"]');
  const home = mods ? { parent: mods.parentElement, next: mods.nextElementSibling } : null;
  Play.onState("view", (v) => {
    if (v === "matrix") requestAnimationFrame(fitTarget); // laid out now: the target's words have their widths
    if (!mods) return;
    if (v === "matrix" && mods.parentElement !== view) view.append(mods);
    else if (v !== "matrix" && mods.parentElement === view) home.parent.insertBefore(mods, home.next);
  });

  // ---- the box: a setting's routes beside its knob, after Modulate with -------------------------------------------
  function drawBox() {
    if (!boxFor || !data) return;
    // every route on what the setting stands for: a pitch's rows stay as an amount takes one from Fine to Transpose
    const made = (data.routes || []).find((r) => r.key === boxFor.key && !r.fixed);
    if (made) boxFor.moves = made.moves;
    const mine = (data.routes || []).filter((r) => (boxFor.moves ? r.moves === boxFor.moves : r.targetId === boxFor.id) && !r.fixed);
    const first = mine[0];
    box.title(first ? first.targetName : boxFor.id);
    if (Link.held($("routeBoxRows"))) { Link.afterHold(drawBox); return; }
    $("routeBoxRows").replaceChildren(...mine.map((r) => rowOf(r, r.key === boxFor.key)));
  }
  function closeBox() { box.show(false); boxFor = null; }
  // its head, ×, Escape, a press outside and the place beside the knob (shared/box.js)
  const box = Box.wire($("routeBox"), { close: closeBox, outside: true });
  function openBox(e) {
    if (!e || !e.id) return;
    boxFor = { id: e.id, key: e.key };
    drawBox();
    box.show(true);
    Box.place(box.el, Link.opener(e.id));
  }
  Link.listen("route.made", openBox);

  Link.subscribe("routes", (d) => { data = d; draw(); });

  /* The route a modulator's Matrix button shows (the panel's: the Matrix with the route the bar shows selected and
     scrolled to): lit, in view, until another is shown; read_screen lists it as a lit row (its state). */
  function select(key) {
    selected = key || "";
    for (const row of list.querySelectorAll(".route[data-key]")) {
      const on = row.dataset.key === selected;
      row.toggleAttribute("lit", on);
      if (on) row.scrollIntoView({ block: "nearest" });
    }
  }
  window.SynthMatrix = { select, pickTarget };
});
