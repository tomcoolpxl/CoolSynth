/* The Synth view (docs/design/screen.md, "The Synth view page"): its lanes are STRIPS, a list of strip
   descriptions (strip.js); this file fills the ones that hold slots from the chain topic. Each filled slot is a
   component in its card view (component.js), built from the synth's own description of the slot (the link's
   slot.describe); a "+" tile ends a strip that has one while a slot in it is free. A card is made again only when its
   slot's type changed, or when the link's structure event finds its description changed: every other card stays as
   it is, a drag in it held. */
(function () {
  "use strict";
  // a list in the list is a row: its strips side by side, sharing its width by their content (strip.js)
  // a strip's add: its menu's head, the words on its "+" while the strip is empty (the panel's, Rack.cpp placeAdd), and
  // those while the whole layer is empty (start)
  const STRIPS = [
    [{ id: "laneSources", kind: "sources", title: "Sources", part: "rack.sources", holds: "slots", group: "sources",
       add: { head: "Add a source to Layer {L}", words: "+ Add a source", start: "+ Add a source to start Layer {L}" } },
     { id: "laneAmp", kind: "ampenv", title: "Amp env", part: "rack.ampenv", holds: "slots", group: "amp" }],
    [{ id: "laneFilters", kind: "filters", title: "Filters", part: "rack.filters", holds: "slots", group: "filters", add: { head: "Add a filter or shaper to Layer {L}", words: "+ Add a filter or shaper" } },
     { id: "laneFilterEnv", kind: "filterenv", title: "Filter env", part: "rack.filterenv", holds: "slots", group: "eg" }],
    // Mods above the Fx row, as the panel's Rack::layOut (D665)
    { id: "laneMods", kind: "modulation", title: "Mods", part: "modrow", holds: "modulators", fold: false },
    [{ id: "laneEffects", kind: "effects", title: "Fx", part: "rack.effects", holds: "slots", group: "effects", add: { head: "Add an effect to Layer {L}", words: "+ Add an effect" } },
     { id: "laneMaster", kind: "master", title: "Master fx", part: "rack.M.effects", holds: "master", add: { head: "Add a master effect", words: "+ Add a master effect" } }],
  ];
  // a strip's slots in the picked layer: the chain topic's, the envelopes one fixed slot each
  function slotsOf(strip, layer, chain, L) {
    if (strip.holds === "master") return chain.master;
    if (strip.group === "amp" || strip.group === "eg") return [{ slot: `p${L}.${strip.group}`, type: "envelope", empty: false }];
    return layer[strip.group] || [];
  }

  Link.ready.then(() => {
    const lanes = SynthStrip.build(document.getElementById("synthLanes"), STRIPS);
    const filled = STRIPS.flat().filter((s) => s.holds === "slots" || s.holds === "master");
    const cards = new Map();      // slot -> { el, type, desc, stop }
    const pending = new Map();    // slot -> the type a description was asked for
    const typesOf = new Map();    // strip id -> the types its menu offers (any of its slots' description)
    let chain = null;
    const letter = () => (Play.state("layer") === "B" && chain && !chain.layers[1].empty ? "B" : "A");
    const boxOf = (id) => lanes[id].querySelector(":scope > .cs-cards");

    function describe(slot) { return Link.action("slot.describe", { slot }).then((d) => (d && d.ok ? d : null)); }

    // a slot's component in its card view, its on/off, ×, head menu and picture wired once it is in the page
    function build(slot, desc, stripId) {
      const env = desc.group === "envelope";
      const entry = { type: desc.type, desc, stop: () => {} };
      const made = SynthComponent.make(desc, "card", {
        slot, dot: !env, clear: !env, menu: !env && desc.types.length > 0, fold: !env, // the envelopes never fold, as the panel's
        onId: env ? null : slot + ".on",
        onClear: () => Link.action("slot.clear", { slot }),
        onTitle: (title) => SynthComponent.menu(title, "Change type", desc.types.map((t) => ({ name: t.name, head: t.head, chosen: t.name === desc.type })),
                                                (name) => Link.action("slot.setType", { slot, type: name })),
      });
      entry.el = made.el;
      entry.wire = () => { entry.stop = made.wire(); };
      made.el._wire = entry.wire;
      // its right-click menu where no control under the pointer has its own (a bound control's is the synth's)
      if (!env) made.el.addEventListener("contextmenu", (ev) => { ev.preventDefault(); slotMenu(slot, made.el, entry.desc); });
      if (!env) grip(made.el);
      if (desc.types.length) typesOf.set(stripId, desc.types);
      return entry;
    }

    /* A slot's menu (the panel's Rack::showSlotMenu): its rows the synth's (slot.menu), in its order with its lines; a
       dim row its reason at the right ("nothing copied", "no empty slot"); a pick the synth's to do (slot.do). Change
       type › and Swap with › open their lists in its place, under the card's name. */
    const later = (fn) => setTimeout(fn, 0); // after the click that picked the row has closed its menu
    // an action's refusal or failure on the hint line, never nothing (the synth's log has it too)
    const refused = (what) => (r) => { if (!r || r.ok === false) hint(what + ": " + ((r && r.error) || "no answer")); return r; };
    const failed = (what) => (err) => hint(what + ": " + ((err && err.message) || err));
    function slotMenu(slot, card, desc) {
      Link.action("slot.menu", { slot }).then(refused("Slot menu")).then((m) => {
        if (!m || !m.ok) return;
        const anchor = card._title || card;
        // a row's words at its right: its key (Ctrl+X), or why it is dim; Keep this size ticked while kept
        const items = (rows) => rows.map((r) => (r.rule ? { rule: true } : { name: r.name + (r.more ? " \u203A" : ""), key: r.note || "", dim: r.dim, chosen: !!r.ticked, row: r }));
        const open = (head, list, pick) => SynthComponent.menu(anchor, head, list, pick, { open: true });
        open(m.head, items(m.rows), (name, it) => {
          const r = it.row;
          if (r.key === "type") later(() => open("Change type", desc.types.map((t) => ({ name: t.name, head: t.head, chosen: t.name === desc.type })),
                                                  (n) => Link.action("slot.setType", { slot, type: n })));
          else if (r.key === "swap") later(() => open("Swap " + m.head + " with", items(r.rows), (n, x) => pick(x.row.key)));
          else pick(r.key);
        });
      }).catch(failed("Slot menu"));
      const pick = (key) => Link.action("slot.do", { slot, key }).then(refused("Slot menu")).catch(failed("Slot menu"));
    }

    /* The mix block before a source whose slot right before holds one (the panel's Combine, Rack.cpp; the chain
       topic's combine): its dot on or off, its foot the mode (a click or the wheel the next mode its type uses, never
       Off; a right click the synth's menu of the setting), Amount its knob. A part of fixed width in the lane: the
       cards give way, it never does (the panel keeps its room before the cards fit). */
    const combines = new Map(); // slot -> { el, key, stop }
    function combineOf(s) {
      const c = s.combine, key = [c.setting, c.amount].concat(c.modes).join("|"), have = combines.get(s.slot);
      if (have && have.key === key) return have.el;
      if (have && Link.held(have.el)) { Link.afterHold(layOut); return have.el; } // its Amount held: made again once let go
      if (have) { have.stop(); have.el.remove(); }
      const el = document.createElement("cs-combine");
      el.setAttribute("variant", "strip");
      el.setAttribute("part", s.slot + ".combine");
      const knob = document.createElement("cs-knob");
      knob.setAttribute("setting", c.amount);
      knob.setAttribute("name", "Amount");
      el.append(knob);
      let now = "Off", remembered = ""; // the mode, and the one the dot turned off
      const step = (by) => { const at = c.modes.indexOf(now); return c.modes[at < 0 ? (by > 0 ? 0 : c.modes.length - 1) : (at + by + c.modes.length) % c.modes.length]; };
      // the kit's own dot and foot clicks step its attributes only: here they go to the synth, before the kit's
      el.addEventListener("click", (ev) => {
        const dot = ev.target.closest(".cs-dot"), foot = ev.target.closest(".cs-mode");
        if (!dot && !foot) return;
        ev.stopPropagation();
        if (dot && now !== "Off") remembered = now;
        Link.setText(c.setting, dot ? (now === "Off" ? remembered || c.modes[0] : "Off") : step(1));
      }, true);
      el.addEventListener("wheel", (ev) => {
        if (!ev.target.closest(".cs-mode") || !ev.deltaY) return;
        ev.preventDefault();
        Link.setText(c.setting, step(ev.deltaY > 0 ? 1 : -1));
      }, { passive: false });
      el.addEventListener("contextmenu", (ev) => { if (!ev.target.closest(".cs-mode")) return; ev.preventDefault(); ev.stopPropagation(); Link.openMenu("menu.show", { id: c.setting }, ev); });
      const stop = Link.on(c.setting, (e) => {
        now = e.text || "Off";
        el.toggleAttribute("on", now !== "Off");
        if (now !== "Off") el.setAttribute("mode", now); else el.removeAttribute("mode");
        // the mode word pale at Off and wherever the mode does nothing (the synth's idle words for Combine, a mode the
        // type does not use), as the panel's (Rack.cpp readWords); the Amount knob pales by its own idle words
        el.toggleAttribute("pale", now === "Off" || !!e.idle || !c.modes.includes(now)); // read_screen's state too
        // a block made new (a type with other modes) hears its value before it is in the page: the kit builds and
        // draws it when it is placed; drawn here, before its parts exist, it threw and the slot's card never came
        if (el.isConnected && el.render) el.render();
      });
      combines.set(s.slot, { el, key, stop });
      return el;
    }

    /* A card dragged by its head along its lane (the panel's GripSpot, Rack::startCardDrag and insertionAt, 0.35.0): a
       press on its head (above its picture; on a folded card anywhere) and DRAG_FROM px of drag lift it; a line in the
       gap by the cards' middles marks where it goes, none in the gaps beside it; let go there it moves (slot.move), the
       cards between one place along; let go on the lane's "+", to the empty slot it stands for. Escape puts it back.
       The hint line says where, in the panel's words. Its own controls (the dot, the ×, Fold, a knob) keep their press. */
    const DRAG_FROM = 5, MARK_W = 3, MARK_OUT = 3; // px: the panel's PressDrag, its insertion line's width and overhang
    const OWN_PRESS = "cs-knob, cs-switch, cs-amount, cs-readout, cs-button, .cs-dot, .cs-x, .cs-arrow";
    const placeIn = (slot) => Number(slot.slice(-1)) - 1; // its place among its kind's slots
    const nameOf = (card) => card.getAttribute("name") || "";
    const hint = (words) => { const h = document.querySelector("cs-hint"); if (h && h.say) h.say(words); };
    function grip(card) {
      card.addEventListener("pointerdown", (ev) => {
        if (ev.button !== 0 || ev.target.closest(OWN_PRESS)) return;
        const pic = card._pic && card._pic.getBoundingClientRect();
        if (card.getAttribute("size") !== "folded" && pic && pic.height > 0 && ev.clientY >= pic.top) return;
        const x0 = ev.clientX, y0 = ev.clientY;
        let drag = null;
        const move = (e) => {
          if (!drag && Math.hypot(e.clientX - x0, e.clientY - y0) < DRAG_FROM) return;
          if (!drag) drag = lift(card, x0, y0);
          drag.at(e.clientX, e.clientY);
        };
        const end = (e, drop) => {
          document.removeEventListener("pointermove", move);
          document.removeEventListener("pointerup", up);
          document.removeEventListener("keydown", key);
          if (!drag) return;
          // the click this press ends in is the drag's, not the card's (its name's type menu, a folded card's open)
          const eat = (c) => { c.stopPropagation(); c.preventDefault(); };
          document.addEventListener("click", eat, true);
          setTimeout(() => document.removeEventListener("click", eat, true), 0);
          drag.end(drop ? e : null);
        };
        const up = (e) => end(e, true);
        const key = (e) => { if (e.key === "Escape") end(e, false); };
        document.addEventListener("pointermove", move);
        document.addEventListener("pointerup", up);
        document.addEventListener("keydown", key);
      });
    }
    /* The card lifted (the panel's drag, Rack.cpp): the card itself raised over its lane and following the pointer
       across, with the float shadow; its place an empty slot with a dashed edge (style.css). Everything measured in the
       px those are placed in (Box.room), the pointer too. */
    function lift(card, x0, y0) {
      const box = card.parentElement, slot = card.getAttribute("slot"), panel = document.querySelector("cs-panel") || document.body;
      const lane = [...box.children].filter((el) => el.tagName === "CS-CARD" && !el.hidden && cards.has(el.getAttribute("slot") || ""));
      const held = lane.indexOf(card), plus = box.querySelector(":scope > cs-add");
      const chip = document.createElement("div"); // its place, dashed
      chip.className = "card-drag-place";
      panel.append(chip);
      const room = Box.room(chip), boxOf = (el) => room.box(el.getBoundingClientRect());
      const home = boxOf(card), from = room.point(x0, y0);
      Object.assign(chip.style, { left: home.left + "px", top: home.top + "px", width: home.width + "px", height: home.height + "px" });
      const mark = document.createElement("div");
      mark.className = "card-drop-mark";
      mark.hidden = true;
      mark.style.setProperty("--mark", card.style.getPropertyValue("--cs-hue")); // the kit's colour of the card's group
      chip.before(mark);
      card.setAttribute("data-lifted", "");
      const stays = "the DAW's lanes and learned controls stay with the place", DOT = " \u00B7 ";
      // where a let-go at the pointer puts it: { to, words } or null (a gap beside it, or nowhere)
      function gapAt({ x, y }) {
        const p = plus && !plus.hidden && plus.dataset.slot ? boxOf(plus) : null;
        if (p && x >= p.left && x <= p.right && y >= p.top && y <= p.bottom) return { to: placeIn(plus.dataset.slot), words: "to the empty slot", on: plus };
        const areas = lane.map((c) => (c === card ? home : boxOf(c))), mid = (r) => r.left + r.width / 2; // the lifted one at its place
        let gap = 0;
        while (gap < lane.length && (gap > held ? mid(areas[gap]) <= x : mid(areas[gap]) < x)) gap++;
        if (gap === held || gap === held + 1) return null;
        const to = placeIn((gap > held ? lane[gap - 1] : lane[gap]).getAttribute("slot"));
        const r = gap === 0 ? null : areas[gap - 1], n = gap === lane.length ? null : areas[gap];
        const at = !r ? n.left - MARK_OUT : !n ? r.right + MARK_OUT : (r.right + n.left) / 2;
        const words = !r ? "before " + nameOf(lane[0]) : !n ? "after " + nameOf(lane[lane.length - 1]) : "between " + nameOf(lane[gap - 1]) + " and " + nameOf(lane[gap]);
        const b = areas[held];
        return { to, words, x: at, top: b.top - MARK_OUT, height: b.height + 2 * MARK_OUT };
      }
      let now = null;
      hint(nameOf(card) + DOT + "drag along its lane: the line marks where it goes" + DOT + "Escape: put it back");
      return {
        at(x, y) {
          const p = room.point(x, y);
          card.style.setProperty("--lift-x", p.x - from.x + "px");
          if (now && now.on) now.on.removeAttribute("data-drop");
          now = gapAt(p);
          mark.hidden = !now || !!now.on;
          if (now && now.on) now.on.setAttribute("data-drop", "");
          else if (now) Object.assign(mark.style, { left: now.x - MARK_W / 2 + "px", top: now.top + "px", width: MARK_W + "px", height: now.height + "px" });
          hint(now ? "Drop to move " + nameOf(card) + " " + now.words + DOT + "Escape: put it back" + DOT + stays
            : nameOf(card) + DOT + "drag along its lane: the line marks where it goes" + DOT + "Escape: put it back");
        },
        end(e) {
          chip.remove(); mark.remove(); card.removeAttribute("data-lifted"); card.style.removeProperty("--lift-x");
          if (now && now.on) now.on.removeAttribute("data-drop");
          const go = e && gapAt(room.point(e.clientX, e.clientY));
          if (go) Link.action("slot.move", { slot, to: go.to }).then(refused("Move")).catch(failed("Move"));
          else hint("Nothing moved.");
        },
      };
    }

    /* The other layer's cards, kept out of the page while this one shows (slot -> card, unwired: its controls unbound,
       nothing watched), put back as they are when their layer shows again and their slot still holds that type; let go
       when their slot's type changes (link.structure's slots), as their descriptions may have. */
    const kept = new Map();
    let asked = []; // the descriptions asked in this layOut, laid out together once all came

    // a slot's card: the one there while its type holds, else a new one once its description came
    function want(slot, type, stripId) {
      const back = kept.get(slot);
      if (back) {
        kept.delete(slot);
        if (back.type === type && !cards.has(slot)) { back.el._wire = back.wire; cards.set(slot, back); }
      }
      const have = cards.get(slot);
      if (have && have.type === type) return have.el;
      if (pending.get(slot) !== type) {
        pending.set(slot, type);
        asked.push(describe(slot).then((desc) => {
          if (pending.get(slot) !== type) return;
          pending.delete(slot);
          if (!desc) return;
          const old = cards.get(slot);
          if (old) { old.stop(); old.el.remove(); }
          const made = build(slot, desc, stripId);
          made.type = type;
          cards.set(slot, made);
        }));
      }
      return have ? have.el : null; // the old card stands until the new one is made: no gap, no flicker
    }

    // a strip's "+" tile: hidden while no slot of it is free; its menu the strip's types
    // its words only while the strip holds no card, else the narrow "+" (the designer's Consolidate: the master
    // effects' tile "+ Add a master effect" while there is none); its start words while the layer holds none
    function tile(strip, free, L, empty, layerEmpty) {
      const box = boxOf(strip.id);
      let t = box.querySelector(":scope > cs-add");
      const words = !empty ? "" : ((layerEmpty && strip.add.start) || strip.add.words || "").replace("{L}", L);
      if (t && (t.getAttribute("words") || "") !== words) {
        if (words) t.setAttribute("words", words); else t.removeAttribute("words");
        t.style.width = "";
        if (t.render) t.render();
      }
      if (!t) {
        t = document.createElement("cs-add");
        if (words) t.setAttribute("words", words);
        t.setAttribute("shows", "#typeMenu");
        t.setAttribute("part", strip.part + ".add");
        t.addEventListener("click", () => {
          const slot = t.dataset.slot, types = typesOf.get(strip.id) || [];
          SynthComponent.menu(t, strip.add.head.replace("{L}", t._layer), types.map((x) => ({ name: x.name, head: x.head })),
                              (name) => Link.action("slot.setType", { slot, type: name }));
        });
      }
      t.hidden = !free;
      t.dataset.slot = free ? free.slot : "";
      t._layer = L; // the layer's letter, for its menu's head
      // the strip's types, asked once, for the tile's menu
      if (free && !typesOf.has(strip.id)) describe(free.slot).then((d) => { if (d && d.types.length) typesOf.set(strip.id, d.types); });
      return t;
    }

    // the cards in their strips, in slot order; elements moved only where the order changed
    function place(box, els) {
      els.forEach((el, i) => { if (box.children[i] !== el) box.insertBefore(el, box.children[i] || null); });
      for (const el of els) if (el._wire) { const w = el._wire; delete el._wire; w(); }
    }

    function layOut() {
      if (!chain) return;
      const L = letter(), layer = chain.layers[L === "B" ? 1 : 0], keep = new Set();
      // the layer empty: every slot of its strips that the chain lists free (the envelopes are no slots of it)
      const layerEmpty = filled.every((s) => s.holds !== "slots" || !layer[s.group] || layer[s.group].every((x) => x.empty));
      for (const strip of filled) {
        const slots = slotsOf(strip, layer, chain, L), els = [];
        for (const s of slots) {
          if (s.empty) continue;
          keep.add(s.slot);
          const el = want(s.slot, s.type, strip.id);
          if (!el) continue;
          if (s.combine) { keep.add(s.slot + ".combine"); els.push(combineOf(s)); }
          els.push(el);
          const name = s.name || "";
          if (name && el.getAttribute("name") !== name) { el.setAttribute("name", name); if (el._title) el.render(); } // "VA" became "VA 1"
        }
        if (strip.add) els.push(tile(strip, slots.find((s) => s.empty), L, els.length === 0, layerEmpty));
        place(boxOf(strip.id), els);
      }
      // a card no more shown: kept while the chain still holds its slot with its type (the other layer's), else let go
      const held = new Map();
      for (const l of chain.layers) for (const strip of filled) for (const s of slotsOf(strip, l, chain, l === chain.layers[1] ? "B" : "A")) if (!s.empty) held.set(s.slot, s.type);
      for (const [slot, c] of cards) {
        if (keep.has(slot)) continue;
        c.stop(); c.el.remove(); cards.delete(slot);
        if (held.get(slot) === c.type) kept.set(slot, c);
      }
      for (const [slot, c] of combines) if (!keep.has(slot + ".combine")) { c.stop(); c.el.remove(); combines.delete(slot); }
      for (const strip of filled) lanes[strip.id].render();
      fit();
      // the cards whose descriptions were asked, laid out once all of them came
      if (asked.length) { const now = asked; asked = []; Promise.allSettled(now).then(() => layOut()); }
    }

    // each row of strips made to fit (strip.js fit): the lanes share its width by their content, cards fold to fit
    function fit() {
      for (const box of new Set(Object.values(lanes).map((l) => (l.parentElement.classList.contains("strip-row") ? l.parentElement : l)))) SynthStrip.fit(box);
    }

    Link.subscribe("chain", (c) => { chain = c; layOut(); });
    Play.onState("layer", () => layOut());
    // the settings changed (a type, a sound): a card whose description is not what it was is made again; the rest stay
    // (a card's settings follow its type alone, CardSettings: only the slots whose type changed are asked; an event that
    // names none, from an older synth, asks every card)
    Link.onStructure(function remake(s) {
      const asks = (slot) => !s || !s.slots || s.slots.includes(slot);
      for (const slot of [...kept.keys()]) if (asks(slot)) kept.delete(slot);
      for (const [slot, c] of cards) {
        if (!asks(slot)) continue;
        describe(slot).then((d) => {
          const now = cards.get(slot);
          if (!d || now !== c || pending.has(slot)) return;
          // a control of it held (a choice that changes its settings): asked again once let go (link.js held)
          if (Link.held(c.el)) { Link.afterHold(() => remake({ slots: [slot] })); return; }
          // a new type is the chain topic's to bring (want); here only the same type with other settings
          if (d.type !== c.desc.type || JSON.stringify(d.settings) === JSON.stringify(c.desc.settings)) return;
          const lane = c.el.closest("cs-lane");
          c.stop(); c.el.remove();
          const made = build(slot, d, lane ? lane.id : "");
          made.type = c.type;
          cards.set(slot, made);
          layOut();
        });
      }
    });
  });
})();
