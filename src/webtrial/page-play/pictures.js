/* The Synth view's special pictures (docs/design/web-ui-trial.md, "The Synth view page"): the one place a card type
   is named in script. A type listed here gets a picture drawn live from its card's own values; every other type has
   none. Each entry names the settings it reads (by the description's whole names) and draws a path into the kit's
   picture box, 68 by 70, through the card's path= (the kit's "path" picture). To give a type a picture: one line
   in PICTURE_OF and, for a new kind of drawing, one function in DRAW. */
(function () {
  "use strict";
  const W = 68, H = 70, PAD = 6;
  const X = (f) => (PAD + f * (W - 2 * PAD)).toFixed(1), Y = (f) => (H - PAD - f * (H - 2 * PAD)).toFixed(1);

  const DRAW = {
    // an envelope from its Attack, Decay, Sustain and Release, each time as its knob's travel (the synth's own skew,
    // whatever unit the setting keeps)
    envelope: { reads: ["Attack", "Decay", "Sustain", "Release"], draw(v) {
      const t = (e) => Math.max(0, Math.min(1, e.norm));
      const a = 0.02 + 0.28 * t(v.Attack), d = 0.03 + 0.28 * t(v.Decay), r = 0.05 + 0.3 * t(v.Release);
      const sus = Math.max(0, Math.min(1, v.Sustain.norm)) * 0.9, s0 = a + d, s1 = Math.max(s0, 1 - r);
      const ease = (x0, y0, x1, y1) => Array.from({ length: 13 }, (_, i) => { const k = i / 12, e = 1 - Math.pow(1 - k, 3); return `L${X(x0 + (x1 - x0) * k)} ${Y(y0 + (y1 - y0) * e)}`; }).join(" ");
      return `M${X(0)} ${Y(0)} L${X(a)} ${Y(0.9)} ${ease(a, 0.9, s0, sus)} L${X(s1)} ${Y(sus)} ${ease(s1, sus, 1, 0)}`;
    } },
    // a filter's curve from its Cutoff, Resonance and Mode: a two-pole response (four-pole for a 24 dB mode) on a
    // log axis from 20 Hz to 20 kHz, the resonance a peak at the cutoff; HP, BP and Notch by the mode's words
    filter: { reads: ["Cutoff", "Resonance", "Mode"], draw(v) {
      const fc = Math.max(20, Number(v.Cutoff.value) || 1000), q = 0.6 + 9 * Math.max(0, Math.min(1, v.Resonance.norm));
      const mode = String(v.Mode.text || "").toUpperCase(), poles = /24|4/.test(mode) ? 2 : 1;
      const pts = [];
      for (let i = 0; i <= 60; i++) {
        const f = 20 * Math.pow(1000, i / 60), x = f / fc;
        const re = 1 - x * x, im = x / q, mag = 1 / Math.sqrt(re * re + im * im), butter = 1 / Math.sqrt(re * re + 2 * x * x);
        let g = /HP/.test(mode) ? x * x * mag : /BP/.test(mode) ? im * mag : /NOTCH|BR/.test(mode) ? Math.abs(re) * mag : mag;
        if (poles === 2) g *= /HP/.test(mode) ? x * x * butter : /BP/.test(mode) ? 1 : butter;
        const db = Math.max(-36, Math.min(18, 20 * Math.log10(Math.max(1e-6, g))));
        pts.push(`${i ? "L" : "M"}${X(i / 60)} ${Y((db + 36) / 54 * 0.9)}`);
      }
      return pts.join(" ");
    } },
  };

  // the types with a picture: a card's type (the description's type) to its drawing
  const PICTURE_OF = { "Amp Env": "envelope", "Filter Env": "envelope", Envelope: "envelope", Ladder: "filter", SVF: "filter", Diode: "filter" };

  /* Draws the card's picture now and at every change of the values it reads; returns a function that stops it. */
  function attach(card, desc) {
    const d = DRAW[PICTURE_OF[desc.type]];
    if (!d) return () => {};
    const ids = {}, entries = {};
    for (const s of desc.settings) if (d.reads.includes(s.wholeName) && !ids[s.wholeName]) ids[s.wholeName] = s.id;
    let queued = false;
    const paint = () => {
      queued = false;
      if (!d.reads.every((n) => entries[n])) return;
      card.setAttribute("path", d.draw(entries));
      if (card.repaint) card.repaint();
    };
    const stops = d.reads.filter((n) => ids[n]).map((n) => Link.on(ids[n], (e) => {
      if (e.absent) return;
      entries[n] = { value: e.value, norm: e.norm, text: e.text };
      if (!queued) { queued = true; requestAnimationFrame(paint); }
    }));
    for (const n of d.reads) if (!ids[n]) entries[n] = { value: 0, norm: 0, text: "" }; // a mode-less filter: its default curve
    return () => stops.forEach((f) => f());
  }

  window.SynthPictures = { has: (type) => !!DRAW[PICTURE_OF[type]], attach, size: { w: W, h: H } };
})();
