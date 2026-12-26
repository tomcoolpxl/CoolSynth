/* The Synth view (docs/design/web-ui-trial.md, "The Synth view page"): its lanes are STRIPS, a list of strip
   descriptions (strip.js); this file fills the ones that hold slots from the chain topic. Each filled slot is a
   component in its card view (component.js), built from the synth's own description of the slot (the link's
   slot.describe); a "+" tile ends a strip that has one while a slot in it is free. A card is made again only when its
   slot's type changed, or when the link's structure event finds its description changed: every other card stays as
   it is, a drag in it held. */
(function () {
  "use strict";
  const STRIPS = [
    { id: "laneSources", kind: "sources", title: "Sources", part: "rack.sources", holds: "slots", group: "sources", add: { head: "Add a source to Layer {L}" } },
    { id: "laneAmp", kind: "ampenv", title: "Amp env", part: "rack.ampenv", holds: "slots", group: "amp" },
    { id: "laneFilters", kind: "filters", title: "Filters", part: "rack.filters", holds: "slots", group: "filters", add: { head: "Add a filter or shaper to Layer {L}" } },
    { id: "laneFilterEnv", kind: "filterenv", title: "Filter env", part: "rack.filterenv", holds: "slots", group: "eg" },
    { id: "laneEffects", kind: "effects", title: "Fx", part: "rack.effects", holds: "slots", group: "effects", add: { head: "Add an effect to Layer {L}" } },
    { id: "laneMaster", kind: "master", title: "Master fx", part: "rack.M.effects", holds: "master", add: { head: "Add a master effect", words: "+ Add a master effect" } },
    { id: "laneMods", kind: "modulation", title: "Mods", part: "modrow", holds: "modulators", fold: false },
  ];
  // option rows (options.js): where the Mods strip sits; it only reorders the list above
  const rows = Options.declare("rows", {
    about: "The order of the Synth view's strips: Mods at the foot, or above Fx as the panel has it (Rack::layOut, D665)",
    values: { "mods-low": "Mods at the foot (today)", "mods-above-fx": "Mods above Fx (the panel, D665)" },
    default: "mods-low",
    see: { view: "synth" },
  });
  const at = (id) => STRIPS.findIndex((s) => s.id === id);
  if (rows === "mods-above-fx") STRIPS.splice(at("laneEffects"), 0, ...STRIPS.splice(at("laneMods"), 1));
  // a strip's slots in the picked layer: the chain topic's, the envelopes one fixed slot each
  function slotsOf(strip, layer, chain, L) {
    if (strip.holds === "master") return chain.master;
    if (strip.group === "amp" || strip.group === "eg") return [{ slot: `p${L}.${strip.group}`, type: "envelope", empty: false }];
    return layer[strip.group] || [];
  }

  Link.ready.then(() => {
    const lanes = SynthStrip.build(document.getElementById("synthLanes"), STRIPS);
    const filled = STRIPS.filter((s) => s.holds === "slots" || s.holds === "master");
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
        slot, dot: !env, clear: !env, menu: !env && desc.types.length > 0,
        onId: env ? null : slot + ".on",
        onClear: () => Link.action("slot.clear", { slot }),
        onTitle: (title) => SynthComponent.menu(title, "Change type", desc.types.map((t) => ({ name: t.name, head: t.head, chosen: t.name === desc.type })),
                                                (name) => Link.action("slot.setType", { slot, type: name })),
      });
      entry.el = made.el;
      made.el._wire = () => { entry.stop = made.wire(); };
      if (desc.types.length) typesOf.set(stripId, desc.types);
      return entry;
    }

    // a slot's card: the one there while its type holds, else a new one once its description came
    function want(slot, type, stripId) {
      const have = cards.get(slot);
      if (have && have.type === type) return have.el;
      if (pending.get(slot) !== type) {
        pending.set(slot, type);
        describe(slot).then((desc) => {
          if (pending.get(slot) !== type) return;
          pending.delete(slot);
          if (!desc) return;
          const old = cards.get(slot);
          if (old) { old.stop(); old.el.remove(); }
          const made = build(slot, desc, stripId);
          made.type = type;
          cards.set(slot, made);
          layOut();
        });
      }
      return have ? have.el : null; // the old card stands until the new one is made: no gap, no flicker
    }

    // a strip's "+" tile: hidden while no slot of it is free; its menu the strip's types
    // its words only while the strip holds no card, else the narrow "+" (the designer's Consolidate: the master
    // effects' tile "+ Add a master effect" while there is none)
    function tile(strip, free, L, empty) {
      const box = boxOf(strip.id);
      let t = box.querySelector(":scope > cs-add");
      const words = strip.add.words && empty ? strip.add.words : "";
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
      t._layer = L; // not data-layer: the Layer lane's knobs carry that (layer.js)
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
      for (const strip of filled) {
        const slots = slotsOf(strip, layer, chain, L), els = [];
        for (const s of slots) {
          if (s.empty) continue;
          keep.add(s.slot);
          const el = want(s.slot, s.type, strip.id);
          if (!el) continue;
          els.push(el);
          const name = s.name || "";
          if (name && el.getAttribute("name") !== name) { el.setAttribute("name", name); if (el._title) el.render(); } // "VA" became "VA 1"
        }
        if (strip.add) els.push(tile(strip, slots.find((s) => s.empty), L, els.length === 0));
        place(boxOf(strip.id), els);
      }
      for (const [slot, c] of cards) if (!keep.has(slot)) { c.stop(); c.el.remove(); cards.delete(slot); }
      for (const strip of filled) lanes[strip.id].render();
      fit();
    }

    /* The strips side by side share their row: a strip whose cards and "+" do not fit in its own width takes what it
       lacks from the strip beside it, while that one keeps room for its own; only cards that fit in neither scroll.
       Widths from the cards' own style (the kit sets each card's width), so it works while the view is hidden. */
    const ROWS = [["laneSources", "laneAmp"], ["laneFilters", "laneFilterEnv"], ["laneEffects", "laneMaster"]];
    const px = (v, d) => { const n = parseFloat(v); return isNaN(n) ? d : n; };
    const css = (el) => (typeof getComputedStyle === "function" ? getComputedStyle(el) : null);
    function need(lane) {
      const box = boxOf(lane.id), kids = [...box.children].filter((el) => !el.hidden);
      const cs = css(box), ls = css(lane);
      const gap = cs ? px(cs.columnGap, 6) : 6;
      const chrome = ls ? px(ls.paddingLeft, 28) + px(ls.paddingRight, 6) : 34;
      const w = kids.reduce((sum, el) => sum + (px(el.style.width, NaN) || (el.tagName === "CS-ADD" ? px(css(el) && css(el).width, 22) : el.offsetWidth || 0)), 0);
      return chrome + w + gap * Math.max(0, kids.length - 1);
    }
    function fit() {
      for (const ids of ROWS) {
        const pair = ids.map((id) => lanes[id]);
        pair.forEach((l) => { l.style.width = ""; });
        const base = pair.map((l) => { const s = css(l); return s ? px(s.width, l.dataset.base || 0) : 0; });
        if (!base[0] || !base[1]) continue; // no layout (a stand-in run)
        const total = base[0] + base[1], want = pair.map(need);
        for (const i of [0, 1]) {
          const j = 1 - i;
          if (pair[i].hasAttribute("folded") || want[i] <= base[i]) continue;
          const room = total - (pair[j].hasAttribute("folded") ? base[j] : Math.max(want[j], 0));
          if (room >= want[i]) { pair[i].style.width = Math.ceil(want[i]) + "px"; if (!pair[j].hasAttribute("folded")) pair[j].style.width = (total - Math.ceil(want[i])) + "px"; }
        }
      }
    }
    document.addEventListener("strip-fold", fit);

    Link.subscribe("chain", (c) => { chain = c; layOut(); });
    Play.onState("layer", () => layOut());
    // the settings changed (a type, a sound): a card whose description is not what it was is made again; the rest stay
    Link.onStructure(() => {
      for (const [slot, c] of cards) {
        describe(slot).then((d) => {
          const now = cards.get(slot);
          if (!d || now !== c || pending.has(slot)) return;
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
