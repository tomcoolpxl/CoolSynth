/* The Synth view's modulation lane (docs/design/web-ui-trial.md, "The Synth view page"): a tile for each modulator in
   use in the picked layer (the link's modulators topic: a routing with it, a destination and an amount), and the
   chosen one's drawn settings as a component in its card view (component.js), in the strip
   synth.js made for the modulators. No routing editor, no amounts, no "+". */
(function () {
  "use strict";
  // after synth.js made the strips (its Link.ready handler runs first): the modulators strip's tile row and card place
  Link.ready.then(() => {
    const strip = document.querySelector('#synthLanes cs-lane[data-holds="modulators"]');
    const chips = strip.querySelector("cs-modchips"), holder = strip.querySelector(".modcard");
    let data = null, chosen = "", shownKeys = "", card = null;

    function showCard(m) {
      const key = m ? m.key + JSON.stringify(m.settings) : "";
      if (card && card.key === key) return;
      if (card) { card.stop(); card.el.remove(); card = null; }
      if (!m) return;
      // the modulator as a description: its name, an envelope's picture for the envelopes, its settings; the card shows
      // the drawn ones (main), as every card
      const desc = { type: m.family === "envelope" ? "Envelope" : m.name, name: m.name, group: "modulation", settings: m.settings, types: [] };
      const made = SynthComponent.make(desc, "card", { kind: "modulation" });
      holder.append(made.el);
      card = { key, el: made.el, stop: made.wire() };
    }

    function show() {
      if (!data) return;
      const L = Play.state("layer") === "B" ? 1 : 0, list = (data.layers[L] || { list: [] }).list;
      if (!list.some((m) => m.key === chosen)) chosen = list.length ? list[0].key : "";
      const keys = list.map((m) => m.key).join(" ") + "|" + chosen;
      if (keys !== shownKeys) {
        shownKeys = keys;
        chips.querySelectorAll("cs-chip").forEach((c) => c.remove());
        for (const m of list) {
          const c = document.createElement("cs-chip");
          c.setAttribute("kind", "mod");
          c.setAttribute("shape", m.shape === "env" ? "env" : m.shape === "flat" ? "flat" : "lfo");
          c.setAttribute("part", "source." + m.key);
          c.setAttribute("hint", m.name + ": its settings below");
          c.toggleAttribute("chosen", m.key === chosen);
          c.textContent = m.name;
          c.addEventListener("click", () => { chosen = m.key; show(); });
          chips.append(c);
        }
        const none = chips.querySelector(".none") || chips.appendChild(Object.assign(document.createElement("span"), { className: "none" }));
        none.textContent = list.length ? "" : "No modulator in use in this layer";
      }
      showCard(list.find((m) => m.key === chosen));
    }

    Link.subscribe("modulators", (d) => { data = d; show(); });
    Play.onState("layer", show);
  });
})();
