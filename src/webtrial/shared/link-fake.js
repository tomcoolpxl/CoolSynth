/* The link's made-up synth (docs/design/web-ui-trial.md, "The link"), for a page opened in a plain browser: link.js
   loads it by itself when no CoolSynth is behind the page. It answers the same calls and sends the same events as
   src/webtrial/LinkBridge.cpp, from the kit's facts (window.CS_FACTS, kit/facts.js, made from facts/settings.json),
   so any setting id the facts know works: its name, range, default, choices and a text in its unit. Live meters and
   a scope are a slow sine; the chain is VA > Ladder > Amp > Chorus with Reverb on the master, and slot.setType
   changes it. Nothing here is the synth's real wording: the texts are approximations. */
(function () {
  "use strict";

  const settings = new Map();
  for (const s of (window.CS_FACTS && window.CS_FACTS.settings && window.CS_FACTS.settings.settings) || []) settings.set(s.id, s);

  const SOUNDS = ["Basic Saw", "Quill Tines", "Acid", "Juno Pad", "Deep Field"];
  const TYPES = { "pA.g1": "VA", "pA.p1": "Ladder", "pA.i1": "Chorus", f1: "Reverb" };
  const clamp = (x) => Math.min(1, Math.max(0, Number(x) || 0));

  const values = new Map();   // id -> norm, set ones only
  const watched = new Set(), subscribed = new Map(), dirty = new Set(), listeners = {};
  const held = new Set(), arpNotes = new Array(16).fill(null).map(() => ({ note: -1, octave: 0 }));
  let sound = 0, edited = false, tempo = 120;

  // ---- one setting, from the facts --------------------------------------------------------------------------------
  const count = (s) => s.choices ? s.choices.length : s.kind === "bool" ? 2 : s.kind === "int" ? Number(s.max) - Number(s.min) + 1 : 0;
  function defaultNorm(s) {
    const d = s.default === null || s.default === undefined ? 0 : Number(s.default), min = Number(s.min), max = Number(s.max);
    if (s.choices) return s.choices.length > 1 ? clamp((d - min) / (s.choices.length - 1)) : 0;
    return max > min ? clamp((d - min) / (max - min)) : 0;
  }
  function plainOf(s, n) {
    const min = Number(s.min), max = Number(s.max), k = count(s);
    if (k >= 2) return min + Math.round(n * (k - 1));
    return min + n * (max - min);
  }
  function textOf(s, n) {
    const x = plainOf(s, n), unit = String(s.unit || "");
    if (s.choices) return s.choices[Math.max(0, Math.min(s.choices.length - 1, x - Number(s.min)))];
    if (s.kind === "bool") return x >= 0.5 ? "On" : "Off";
    if (s.shown && /dB/.test(s.shown.join(""))) {
      if (x <= 0) return s.shown[0];
      const db = 20 * Math.log10(x) + (parseFloat(s.shown[1]) || 0);
      return (db > 0.05 ? "+" : "") + db.toFixed(1) + " dB";
    }
    if (s.generic) return Math.round(n * 100) + " %";
    switch (unit) {
      case "%": return (Number(s.max) <= 1.0001 ? x * 100 : x).toFixed(0) + " %";
      case "ms": return x >= 1000 ? (x / 1000).toFixed(2) + " s" : x.toFixed(x >= 100 ? 0 : 1) + " ms";
      case "Hz": return x >= 1000 ? (x / 1000).toFixed(2) + " kHz" : x.toFixed(x >= 100 ? 0 : 1) + " Hz";
      case "": return s.kind === "int" ? String(x) : x.toFixed(2);
      default: return (s.kind === "int" ? String(x) : x.toFixed(1)) + " " + unit;
    }
  }
  const normOf = (id) => values.has(id) ? values.get(id) : defaultNorm(settings.get(id));
  const idleOf = (id) => id.startsWith("pB.") ? "layer B empty" : id.startsWith("arp") && id !== "arpEnabled" && normOf("arpEnabled") < 0.5 ? "arp off, turn on Arp" : "";
  // a slot's settings exist while the slot holds a type, as the synth says; its type and switch always
  function absent(id) {
    if (!settings.has(id)) return true;
    const m = /^((?:p[AB]\.)?[gpif]\d)\.(\w+)$/.exec(id);
    return !!m && m[2] !== "type" && !TYPES[m[1]] && /^(p\d+|level|pan|oct|semi|fine|key|combine|amount|norm|tune|files|end)$/.test(m[2]);
  }

  function valueOf(id) {
    const s = settings.get(id), n = normOf(id);
    return { id, norm: n, value: plainOf(s, n), text: textOf(s, n), idle: idleOf(id) };
  }
  function describe(id) {
    if (absent(id)) return { id, absent: true };
    const s = settings.get(id), d = defaultNorm(s), k = count(s);
    const out = Object.assign(valueOf(id), {
      name: s.name.replace(/^[AB] /, ""), where: s.layer ? s.layer : "", default: d, defaultText: textOf(s, d),
      unit: s.unit || "", min: Number(s.min), max: Number(s.max), stepped: k >= 2,
    });
    if (k >= 2) { out.steps = k; if (k <= 128) out.choices = Array.from({ length: k }, (_, i) => textOf(s, i / (k - 1))); }
    return out;
  }
  function setNorm(id, n) {
    if (absent(id)) return;
    const s = settings.get(id), k = count(s);
    n = clamp(n);
    if (k >= 2) n = Math.round(n * (k - 1)) / (k - 1);
    values.set(id, n);
    dirty.add(id);
    edited = true;
  }

  // ---- topics ---------------------------------------------------------------------------------------------------------
  function slot(prefix, code, group) {
    const type = TYPES[prefix] || "";
    return { slot: prefix, code, group, type, empty: !type, on: type ? normOf(prefix + ".on") >= 0.5 || !settings.has(prefix + ".on") : true };
  }
  function chain() {
    const layer = (L) => ({
      letter: L, empty: ![1, 2, 3].some((i) => TYPES[`p${L}.g${i}`] || TYPES[`p${L}.p${i}`]),
      sources: [1, 2, 3].map((i) => slot(`p${L}.g${i}`, "G" + i, "source")),
      filters: [1, 2, 3].map((i) => slot(`p${L}.p${i}`, "P" + i, "filter")),
      effects: [1, 2, 3, 4, 5, 6].map((i) => slot(`p${L}.i${i}`, "I" + i, "effect")),
    });
    return { layers: [layer("A"), layer("B")], master: [1, 2, 3, 4, 5, 6].map((i) => slot("f" + i, "F" + i, "effect")) };
  }
  const t0 = performance.now();
  const env = () => 0.5 + 0.5 * Math.sin(((performance.now() - t0) / 1000) * 2.1);
  const TOPICS = {
    sound: () => ({ name: SOUNDS[sound], edited, kind: "", program: sound, room: "Made-up", canUndo: edited }),
    chain,
    meters: () => { const e = env(); return { a: [0.6 * e, 0.55 * e], b: [0, 0], fx: [0.2 * e, 0.25 * e], out: [0.7 * e, 0.65 * e], clip: false, voices: held.size, voiceLimit: 32 }; },
    scope: () => {
      const t = (performance.now() - t0) / 1000, low = [], high = [];
      for (let c = 0; c < 192; c++) { const v = Math.round(127 * Math.sin((c / 192) * 4 * Math.PI + t * 0.5)); low.push(v - 4); high.push(v + 4); }
      return { low, high, who: 1, stage: 6, hz: 220, note: held.size ? Math.max(...held) : -1 };
    },
    keys: () => ({ held: [...held].sort((a, b) => a - b), newest: held.size ? [...held].pop() : -1 }),
    arp: () => {
      const one = { on: normOf("arpEnabled") >= 0.5, steps: 0, length: 0, euclidStep: -1, notes: [...held], step: -1, stepNotes: new Array(16).fill(-1) };
      return { layers: [one, Object.assign({}, one, { on: false })], stepNotes: arpNotes.map((n, i) => ({ step: i + 1, note: n.note, octave: n.octave })) };
    },
    chord: () => ({ on: normOf("chord.on") >= 0.5, type: plainOf(settings.get("chord.type") || { min: 0, max: 0 }, normOf("chord.type")),
                    typeText: settings.has("chord.type") ? textOf(settings.get("chord.type"), normOf("chord.type")) : "", custom: false, learning: false, semitones: [0, 4, 7] }),
    tempo: () => ({ bpm: tempo, app: tempo, clock: 0 }),
    view: () => ({ controls: true, play: false, editor: true, keys: true, tab: "A", layer: "A", twoLayers: false }),
  };
  const LIVE = new Set(["meters", "scope"]);

  // ---- actions --------------------------------------------------------------------------------------------------------
  function structure() {
    const present = [], gone = [];
    for (const id of watched) (absent(id) ? gone : present).push(id);
    emit("link.structure", { present, absent: gone });
  }
  const ACTIONS = {
    "sound.previous": () => { sound = (sound + SOUNDS.length - 1) % SOUNDS.length; values.clear(); edited = false; structure(); },
    "sound.next": () => { sound = (sound + 1) % SOUNDS.length; values.clear(); edited = false; structure(); },
    "sound.load": (a) => { sound = Math.abs(Number(a.index) || 0) % SOUNDS.length; values.clear(); edited = false; structure(); },
    "note.on": (a) => { held.add(Number(a.note)); },
    "note.off": (a) => { held.delete(Number(a.note)); },
    panic: () => { held.clear(); },
    "slot.setType": (a) => {
      const prefix = String(a.slot || ""), type = String(a.type || "");
      if (!settings.has(prefix + ".type")) return { ok: false, error: "No slot " + prefix };
      if ((TYPES[prefix] || "Off") === type) return { ok: true, changed: false, words: prefix + " is " + type + " already; nothing changed." };
      if (type === "Off") delete TYPES[prefix]; else TYPES[prefix] = type;
      edited = true;
      structure();
      return { ok: true, changed: true, words: prefix + " is now " + type + ", at its defaults." };
    },
    "arp.setNote": (a) => {
      const step = Number(a.step);
      if (!(step >= 1 && step <= 16)) return { ok: false, error: "step 1 to 16" };
      arpNotes[step - 1] = { note: a.note === undefined ? -1 : Number(a.note), octave: Number(a.octave) || 0 };
    },
    "arp.clearNotes": () => { arpNotes.forEach((n) => { n.note = -1; n.octave = 0; }); },
    undo: () => ({ ok: true, done: false }),
    redo: () => ({ ok: true, done: false }),
    "tempo.set": (a) => { tempo = Math.min(240, Math.max(40, Number(a.bpm) || 120)); },
  };

  // ---- the calls and the tick -----------------------------------------------------------------------------------------
  function emit(event, payload) { for (const fn of listeners[event] || []) fn(payload); }
  const CALLS = {
    linkWatch: (ids) => { const out = {}; for (const id of [].concat(ids || [])) { watched.add(id); out[id] = describe(id); } return out; },
    linkUnwatch: (ids) => { for (const id of [].concat(ids || [])) watched.delete(id); },
    linkSet: (vals) => { for (const id in vals || {}) setNorm(id, vals[id]); },
    linkSetText: (id, text) => {
      if (absent(id)) return { id, absent: true };
      const s = settings.get(id), k = count(s);
      let n = null;
      if (k >= 2) { for (let i = 0; i < k; i++) if (textOf(s, i / (k - 1)).toLowerCase() === String(text).toLowerCase()) n = i / (k - 1); }
      if (n === null) { const x = parseFloat(text); if (!isNaN(x)) { const max = Number(s.max), min = Number(s.min); const v = s.unit === "%" && max <= 1.0001 ? x / 100 : x; n = max > min ? (v - min) / (max - min) : 0; } }
      if (n !== null) setNorm(id, n);
      dirty.delete(id);
      return valueOf(id);
    },
    linkBegin: () => {}, linkEnd: () => {},
    linkReset: (id) => { if (!absent(id)) { values.delete(id); dirty.add(id); } },
    linkSubscribe: (names) => { const out = {}; for (const n of [].concat(names || [])) { if (!TOPICS[n]) { out[n] = { absent: true }; continue; } const d = TOPICS[n](); subscribed.set(n, JSON.stringify(d)); out[n] = d; } return out; },
    linkUnsubscribe: (names) => { for (const n of [].concat(names || [])) subscribed.delete(n); },
    linkAction: (name, args) => { const a = ACTIONS[name]; if (!a) return { ok: false, error: "no action " + name }; return a(args || {}) || { ok: true }; },
    linkList: () => ({ topics: Object.keys(TOPICS).sort(), actions: Object.keys(ACTIONS).sort() }),
    ready: () => {}, pong: () => {}, report: () => {},
  };

  const idleSent = new Map();
  let ticks = 0;
  function tick() {
    const vals = {}, tops = {};
    // four times a second the idle words of every watched setting, as the synth's slow pass
    if (++ticks % 15 === 0) for (const id of watched) if (!absent(id) && idleSent.get(id) !== idleOf(id)) dirty.add(id);
    for (const id of dirty) if (watched.has(id) && !absent(id)) { vals[id] = valueOf(id); idleSent.set(id, vals[id].idle); }
    dirty.clear();
    for (const [name, last] of subscribed) {
      const d = TOPICS[name]();
      if (LIVE.has(name)) { tops[name] = d; continue; }
      const text = JSON.stringify(d);
      if (text !== last) { subscribed.set(name, text); tops[name] = d; }
    }
    if (Object.keys(vals).length || Object.keys(tops).length) emit("link.tick", { values: vals, topics: tops });
  }

  window.LinkFake = {
    backend() {
      setInterval(tick, 1000 / 60);
      return {
        // answers a turn later, as a promise, like JUCE's native functions
        call: (name, ...args) => Promise.resolve().then(() => (CALLS[name] ? CALLS[name](...args) : undefined)),
        listen: (event, fn) => { (listeners[event] = listeners[event] || []).push(fn); },
      };
    },
    settingsKnown: () => settings.size,
  };
})();
