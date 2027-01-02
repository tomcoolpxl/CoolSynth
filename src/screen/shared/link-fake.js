/* The link's made-up synth (docs/design/screen.md, "The link"), for a page opened in a plain browser: link.js
   loads it by itself when no CoolSynth is behind the page. It answers the same calls and sends the same events as
   src/screen/LinkBridge.cpp, from the kit's facts (window.CS_FACTS, kit/facts.js, made from facts/settings.json),
   so any setting id the facts know works: its name, range, default, choices and a text in its unit. Live meters and
   the small scope are a slow sine, the stage lens's trace a made-up wave of the stage asked (lens()); the chain is
   VA > Ladder > Amp > Chorus with Reverb on the master, and slot.setType changes it. A slot's generic knobs take
   their type's name, range and choices from modules.json, and slot.describe answers the Synth view page from
   its cardKnobs and restKnobs; the topics layerLane, arpLane and chordLane give the lanes' cards, the topic
   pictures made-up lines for the cards' pictures. The sound browser (topic browser) lists the six made-up sounds
   and two saved ones, filtered and searched here as the synth's SoundCatalog does it. The
   Matrix (topic routes) has a few routings per sound and each layer's fixed ones; view=matrix in the address starts
   on it, and LinkFake.menuRow(id, "modulate") stands in for a knob menu's Modulate with. MIDI controller setup (topic
   controller) has three ready setups, two learned controls and the guided setup's steps; menuRow(id, "setup") opens it.
   Nothing here is the synth's real wording: the texts
   are approximations. */
(function () {
  "use strict";

  const settings = new Map();
  // a list's reserve places (after its `offered` ones, always the first) left out: a knob's travel is over the offered
  // alone, as the synth's (parameters::travelOf)
  for (const s of (window.CS_FACTS && window.CS_FACTS.settings && window.CS_FACTS.settings.settings) || [])
    settings.set(s.id, s.choices && s.offered ? Object.assign({}, s, { choices: s.choices.slice(0, s.offered.length) }) : s);

  const SOUNDS = ["Basic Saw", "Quill Tines", "Acid", "Juno Pad", "Deep Field", "Five Fx", "Static Hit", "Velour Stack"];
  // each sound's slots; Juno Pad and Deep Field have a layer B (the Play view page's two-layer form); Five Fx more
  // effects than the Fx strip's width holds (page-play's strips fold their cards to fit); Static Hit and Velour Stack
  // the factory's sounds with the fewest and the most parts (resources/presets: 03-arcade.csbank and 01-atelier.csbank),
  // their slots and types as there
  const LAYOUTS = [
    { "pA.g1": "VA", "pA.p1": "Ladder", "pA.i1": "Chorus", f1: "Reverb" },
    { "pA.g1": "FM2", "pA.i1": "Delay", f1: "Reverb" },
    { "pA.g1": "VA", "pA.p1": "Ladder", "pA.i1": "Distortion" },
    { "pA.g1": "VA", "pA.g2": "VA", "pA.p1": "Ladder", "pB.g1": "Wavetable", "pB.p1": "SVF", f1: "Reverb", f2: "Delay" },
    { "pA.g1": "Noise", "pA.p1": "Comb", "pB.g1": "VA", "pB.i1": "Chorus", f1: "Reverb" },
    { "pA.g1": "VA", "pA.p1": "Ladder", "pA.i1": "Chorus", "pA.i2": "Delay", "pA.i3": "Phaser", "pA.i4": "Flanger", "pA.i5": "Drive", f1: "Reverb" },
    { "pA.g1": "Noise" },
    { "pA.g1": "VA", "pA.g2": "VA", "pA.g3": "VA", "pA.p1": "Ladder", "pB.g1": "Wavetable", "pB.p1": "SVF", f1: "Chorus", f2: "Delay", f3: "Reverb" },
  ];
  // sound=<n> and view=synth in the address: the made-up synth starts on that sound and in its Synth view (for
  // page-play's compare.html, which shows an option where it is seen)
  const START = new URLSearchParams(location.search);
  const startSound = Math.abs(Number(START.get("sound")) || 0) % SOUNDS.length;
  const TYPES = Object.assign({}, LAYOUTS[startSound]);
  // slots=pA.i2:EQ,f2:Delay in the address: those slots hold those types at start (a mock-up's card the sound lacks)
  for (const pair of (START.get("slots") || "").split(",").filter(Boolean)) { const [slot, type] = pair.split(":"); if (slot && type) TYPES[slot.trim()] = type.trim(); }
  // the modulators each sound has in use, per layer (the Synth view page's modulation lane)
  const MODS = [{ A: ["lfo1"] }, { A: ["velocity"] }, { A: ["env3", "lfo1"] }, { A: ["glfo1"], B: ["velocity"] }, { A: ["step"], B: ["lfo2"] }, { A: ["lfo1"] }, { A: ["random"] }, { A: ["lfo1", "glfo1", "aftertouch"], B: ["glfo1", "wheel"] }];
  const layerEmpty = (L) => ![1, 2, 3].some((i) => TYPES["p" + L + ".g" + i] || TYPES["p" + L + ".p" + i]);
  const layerBEmpty = () => layerEmpty("B");
  const clamp = (x) => Math.min(1, Math.max(0, Number(x) || 0));

  // ---- the modules (facts/modules.json): a slot's type and its knobs, for the Synth view page's cards ---------------
  const MODULES = (window.CS_FACTS && window.CS_FACTS.modules) || { slotKinds: {}, sourceExtras: [] };
  const kindOf = (prefix) => /^p[AB]\.g\d$/.test(prefix) ? "source" : /^p[AB]\.p\d$/.test(prefix) ? "filter"
    : /^p[AB]\.i\d$/.test(prefix) ? "effect" : /^f\d$/.test(prefix) ? "masterEffect" : null;
  const groupOf = (kind) => kind === "masterEffect" ? "effect" : kind;
  const typesOf = (prefix) => ((MODULES.slotKinds[kindOf(prefix)] || {}).types || []);
  const factsOf = (prefix) => typesOf(prefix).find((t) => t.type === TYPES[prefix]);
  const storedOf = (prefix, word) => { const t = typesOf(prefix).find((x) => x.type === word || x.shownName === word); return t ? t.type : word; };
  const shownOf = (prefix) => { const f = factsOf(prefix); return f ? (f.shownNames && f.shownNames[kindOf(prefix)]) || f.shownName || f.type : ""; };
  // a slot's generic knob (pA.g1.p3) as its type has it: name, range, unit, choices; null when the type has none there
  function genericOf(id) {
    const m = /^((?:p[AB]\.)?[gpif]\d)\.(p\d+)$/.exec(id);
    if (!m || !TYPES[m[1]]) return null;
    const k = ((factsOf(m[1]) || {}).knobs || []).find((x) => x.slot === m[2]);
    return k ? { id, name: k.name, kind: k.choices ? "choice" : "float", min: k.min, max: k.max, default: k.default, unit: k.unit || "", choices: k.choices || null,
                 blends: !!k.blends } : null;
  }
  const settingOf = (id) => genericOf(id) || settings.get(id);
  // a description item's words, as the synth's (LinkBridge.cpp settingItem): a choice's or a switch's, none for a number;
  // only the choices the synth offers (SlotParameters.cpp offersChoice): a fact's own `offered`, the indexes of its
  // choices a menu offers, where the facts give one; else every choice the facts list; `blends` where the facts say its
  // choices are stops on a value it blends between (modules.json, pv::blendsBetweenNames: VA's Shape)
  const offered = (id, i) => { const s = settingOf(id), o = s && s.offered; return !Array.isArray(o) || o.includes(i); };
  // a choice's short form, as the synth's for a card (CardSettings.cpp shortWords): some of them, so a page shows them
  const CHOICE_SHORTS = { "Ping-Pong": "P-Pong", Spectral: "Spec", Alternate: "Alt", "Round Robin": "RR", "High shelf": "Hi shelf" };
  function wordsOf(id) {
    const s = settingOf(id);
    if (!s) return {};
    if (s.kind === "bool") return { choices: ["Off", "On"] };
    if (s.kind !== "choice" || !s.choices) return {};
    const choices = s.choices.filter((c, i) => offered(id, i)), shorts = choices.map((c) => CHOICE_SHORTS[c] || "");
    return Object.assign({ choices }, shorts.some(Boolean) ? { shorts } : {}, s.blends ? { blends: true } : {});
  }
  // a slot's name on its card: its shown type, numbered where its group holds two of it ("VA 1", "VA 2")
  function nameOf(prefix) {
    const shown = shownOf(prefix), group = prefix.replace(/\d$/, "");
    const same = [1, 2, 3, 4, 5, 6].map((i) => group + i).filter((p) => TYPES[p] && shownOf(p) === shown);
    return same.length > 1 ? shown + " " + (same.indexOf(prefix) + 1) : shown;
  }

  const values = new Map();   // id -> norm, set ones only
  const watched = new Set(), subscribed = new Map(), dirty = new Set(), listeners = {};
  let learnId = ""; // the setting a made-up MIDI learn waits for (the learn topic), "" none
  let octave = 0, bend = 0, mod = 0;              // the keys' octave shift, the wheels as heard
  const held = new Set(), arpNotes = new Array(16).fill(null).map(() => ({ note: -1, octave: 0 }));
  let sound = startSound, edited = false, tempo = 120, loads = 0; // loads: the sounds loaded, as the synth's loadsMade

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
      // stored in dB itself (a layer's Layer Volume, -60 to +6 dB): its own number, "off" at the bottom, as the synth's
      // (PartParameters.cpp); else a gain 0 to 1 shown in dB (Volume, FX Mix)
      if (Number(s.min) < 0) return x <= Number(s.min) ? s.shown[0] : (Math.abs(x) < 0.05 ? 0 : x).toFixed(1) + " dB";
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
  const normOf = (id) => values.has(id) ? values.get(id) : defaultNorm(settingOf(id));
  // a setting's value for its words ("Unison", "On", "40 %"), null when they are none of its
  function normForText(id, text) {
    const s = settingOf(id), k = count(s), onPitch = pitchRoute(id);
    if (onPitch) return pitchNormForText(onPitch, text);
    let n = null;
    if (k >= 2) { for (let i = 0; i < k; i++) if (textOf(s, i / (k - 1)).toLowerCase() === String(text).toLowerCase()) n = i / (k - 1); }
    // a gain 0 to 1 shown in dB (Volume, FX Mix): the words in dB back to the gain, its bottom words ("off") the bottom
    const gain = s.shown && /dB/.test(s.shown.join("")) && Number(s.min) >= 0;
    if (n === null && gain && String(text).trim().toLowerCase() === String(s.shown[0]).toLowerCase()) n = 0;
    if (n === null) { const x = parseFloat(text); if (!isNaN(x)) { const max = Number(s.max), min = Number(s.min); const v = gain ? Math.pow(10, (x - (parseFloat(s.shown[1]) || 0)) / 20) : s.unit === "%" && max <= 1.0001 ? x / 100 : x; n = max > min ? (v - min) / (max - min) : 0; } }
    return n;
  }
  // Combine's Amount (the synth's IdleRules, WP34's combine block): idle at Off, in Sync and Live, and with the slot
  // before empty; made-up words in the synth's shape
  function combineIdle(id) {
    const m = /^(p[AB])\.g([23])\.(combine|amount)$/.exec(id);
    if (!m || !TYPES[`${m[1]}.g${m[2]}`]) return "";
    const before = `${m[1]}.g${Number(m[2]) - 1}`;
    if (!TYPES[before]) return "Source " + (Number(m[2]) - 1) + " empty, add a source";
    if (m[3] !== "amount") return "";
    const mode = textNow(`${m[1]}.g${m[2]}.combine`) || "Off", modes = modesOf(TYPES[`${m[1]}.g${m[2]}`]);
    if (mode === "Off") return "Combine Off, choose a Combine";
    if (!modes.includes(mode)) return TYPES[`${m[1]}.g${m[2]}`] + " has no " + mode + ", click: " + modes[0];
    const others = modes.filter((x) => x !== "Sync" && x !== "Live");
    if (mode === "Sync" || mode === "Live") return mode + " takes no amount, choose " + (others.length > 1 ? others.slice(0, -1).join(", ") + " or " + others[others.length - 1] : others[0]);
    return "";
  }
  const idleOf = (id) => id.startsWith("pB.") && layerBEmpty() ? "layer B empty"
    : combineIdle(id) ? combineIdle(id)
    : id.startsWith("arp") && id !== "arpEnabled" && normOf("arpEnabled") < 0.5 ? "arp off, turn on Arp"
    : /^arp(Offset|Euclidean|Note)/.test(id) && normOf("arpRhythm") < 0.5 ? "Euclid off, turn on Euclid"
    : id.startsWith("chord.") && id !== "chord.on" && normOf("chord.on") < 0.5 ? "chord off, turn on Chord"
    // the FX fader with no master effect on (the synth's IdleRules)
    : id === "volumeFx" && !Object.keys(TYPES).some((k) => /^f\d$/.test(k) && (!settings.has(k + ".on") || normOf(k + ".on") >= 0.5)) ? "no master effects, add one" : "";
  // a slot's settings exist while the slot holds a type, as the synth says; its type and switch always
  function absent(id) {
    if (!settings.has(id)) return true;
    const m = /^((?:p[AB]\.)?[gpif]\d)\.(\w+)$/.exec(id);
    if (m && TYPES[m[1]] && /^p\d+$/.test(m[2])) return !genericOf(id); // a generic knob its type does not use
    if (m && m[2] === "end") return TYPES[m[1]] !== "Sample";
    return !!m && m[2] !== "type" && !TYPES[m[1]] && /^(p\d+|level|pan|oct|semi|fine|key|combine|amount|norm|tune|files|end)$/.test(m[2]);
  }

  /* A fader whose travel goes on past its setting's top into another (the synth's InterfaceModel::travelOverOf, served
     as the setting's `over` with `moves`): Volume's, the boost over 0 dB on a quarter more of the travel, made up here
     as the synth serves it. While boosted Volume reads "+6.0 dB" (InterfaceModel::volumeText). */
  const TRAVELS = { volumeMaster: { setting: "masterBoost", share: 0.25, moves: "volume.travel" } };
  function travelText(id) {
    const o = TRAVELS[id], b = o && settings.get(o.setting);
    const db = b ? plainOf(b, normOf(o.setting)) : 0;
    return db > 0 ? "+" + db.toFixed(1) + " dB" : "";
  }
  function valueOf(id) {
    const s = settingOf(id), n = normOf(id), onPitch = pitchRoute(id), aStep = /^p([AB])\.step\.s\d+$/.exec(id);
    const text = travelText(id) || (onPitch ? pitchWords(2 * n - 1) : textOf(s, n));
    const out = { id, norm: n, value: plainOf(s, n), text, idle: idleOf(id) };
    // the synth's hint line (LinkBridge hintsOf, the panel's Knob::hintLine): made up in its shape
    const where = s.layer || "", idle = out.idle, dot = " \u00b7 ";
    // a switch's line (clickHint) says what a click does, the choice after this one, in place of the drag's words
    // what routes move it, after its value, as the synth's (Cards.cpp settingWords::describe)
    const by = routes.filter((r) => !r.fixed && ringOf(r).id === id).map((r) => SOURCE_NAMES[r.source] + " " + (pitchOf(r.to) ? pitchWords(amountNow(r)) : stepWords(amountNow(r)))).join(", ");
    const still = onPitch && onPitch.curve === QUANTIZED && Math.abs((2 * n - 1) * PITCH_ST) < 0.5;
    const says = (where ? where + dot : "") + s.name.replace(/^[AB] /, "") + ": " + (aStep ? stepSays(aStep[1], 2 * n - 1) : text) + (still ? dot + "Quantized: under 0.5 st it moves nothing" : "")
      + (by ? dot + "mod: " + by : "") + (idle ? dot + "idle: " + idle : "");
    const words = wordsOf(id).choices || [], next = words.length >= 2 ? words[(Math.max(0, words.indexOf(text)) + 1) % words.length] : "";
    out.hint = says + dot + "drag" + dot + "Shift: fine" + dot + "double-click: reset" + dot + "right-click: menu";
    out.clickHint = next ? says + dot + "click: " + next + dot + "right-click: menu" : "";
    // the words alone (says), an arp step's as the synth's (Cards.cpp arpStepWords)
    const step = /^arpStep(On|Velocity|Length)(\d+)$/.exec(id), pct = (x) => Math.round(x * 100) + " %";
    out.says = !step ? says
      : step[1] === "Velocity" ? `Velocity, step ${step[2]}  ${text} of the key's velocity`
      : step[1] === "Length" ? `Length, step ${step[2]}  ${text} of Gate ${pct(normOf("arpGate"))} = ${pct(n * normOf("arpGate"))}`
      : `Step ${step[2]}: ${text.toLowerCase()}`;
    // a made-up short form for a long choice, as the synth sends the panel's own (D439) where it has one
    if (s.choices && text.length > 9) out.short = text.slice(0, 7) + ".";
    return out;
  }
  // a setting's short place, its layer and its slot's name ("A VA 2") or its LFO's, as InterfaceModel::settingWhere
  function whereOf(id, s) {
    const slot = id.slice(0, id.lastIndexOf(".")), lfo = /^p[AB]\.lfo(\d)$/.exec(slot);
    return [s.layer || "", TYPES[slot] ? nameOf(slot) : lfo ? "Voice LFO " + lfo[1] : ""].filter(Boolean).join(" ");
  }
  function describe(id) {
    if (absent(id)) return { id, absent: true };
    const s = settingOf(id), d = defaultNorm(s), k = count(s);
    const out = Object.assign(valueOf(id), {
      name: s.name.replace(/^[AB] /, ""), where: whereOf(id, s), default: d, defaultText: textOf(s, d),
      unit: s.unit || "", min: Number(s.min), max: Number(s.max), stepped: k >= 2,
    });
    if (k >= 2) { out.steps = k; if (k <= 128) out.choices = Array.from({ length: k }, (_, i) => textOf(s, i / (k - 1))).filter((c, i) => offered(id, i)); }
    const o = TRAVELS[id];
    if (o) { out.over = { setting: o.setting, share: o.share }; out.moves = o.moves; }
    return out;
  }
  /* Volume at a place on its whole travel (the synth's InterfaceModel::masterPlacesAt): the Master Volume to its top,
     the boost past it; both in the gesture open, else a gesture of their own (one step) */
  function moveTravel(id, place) {
    const o = TRAVELS[id], t = clamp(place) * (1 + o.share), own = !gestures.open.has(id);
    if (own) { CALLS.linkBegin(id); CALLS.linkBegin(o.setting); }
    setNorm(id, Math.min(1, t));
    setNorm(o.setting, t > 1 ? (t - 1) / o.share : 0);
    if (own) { CALLS.linkEnd(o.setting); CALLS.linkEnd(id); }
  }
  // typed words on it as its place: over 0 dB the boost ("+6 dB"), else the setting's own (the synth's masterPlaceOfText)
  function travelPlaceOfText(id, text) {
    const o = TRAVELS[id], m = /[-+]?\d*\.?\d+/.exec(String(text));
    if (!m) return null;
    const db = Number(m[0]), b = settings.get(o.setting);
    if (db > 0) return (1 + o.share * Math.min(Number(b.max), db) / Number(b.max)) / (1 + o.share);
    const n = normForText(id, text);
    return n === null ? null : clamp(n) / (1 + o.share);
  }
  // the Chord's Learn by clicked keys, as the synth's (SynthAudioProcessor.h toggleLearnKey): the keys clicked down, stored
  // by Learn clicked again (linkSet), let go when Learn ends otherwise
  const learnKeys = new Set();
  const chordLearning = () => normOf("chord.learn") >= 0.5 && normOf("chord.on") >= 0.5 && TOPICS.chord().custom;
  function endLearnKeys(store) {
    if (store && learnKeys.size) {
      const notes = [...learnKeys].sort((a, b) => a - b);
      CHORDS[TOPICS.chord().type] = notes.map((n) => n - notes[0]).filter((x) => x <= 36).slice(0, 6);
    }
    for (const note of learnKeys) ACTIONS["note.off"]({ note });
    learnKeys.clear();
  }
  function setNorm(id, n) {
    if (absent(id)) return;
    const s = settingOf(id), k = count(s);
    n = clamp(n);
    if (k >= 2) n = Math.round(n * (k - 1)) / (k - 1);
    values.set(id, n);
    dirty.add(id);
    edited = true;
  }

  // ---- topics ---------------------------------------------------------------------------------------------------------
  function slot(prefix, code, group) {
    const type = TYPES[prefix] || "";
    return { slot: prefix, code, group, type, name: type ? nameOf(prefix) : "", empty: !type,
             on: type ? normOf(prefix + ".on") >= 0.5 || !settings.has(prefix + ".on") : true };
  }
  function chain() {
    const layer = (L) => ({
      letter: L, empty: ![1, 2, 3].some((i) => TYPES[`p${L}.g${i}`] || TYPES[`p${L}.p${i}`]),
      sources: [1, 2, 3].map((i) => slot(`p${L}.g${i}`, "G" + i, "source")),
      filters: [1, 2, 3].map((i) => slot(`p${L}.p${i}`, "P" + i, "filter")),
      effects: [1, 2, 3, 4, 5, 6].map((i) => slot(`p${L}.i${i}`, "I" + i, "effect")),
    });
    const linked = (l) => l.sources.forEach((s, i) => {
      const before = l.sources[i - 1];
      if (before && !before.empty && !s.empty && settings.has(s.slot + ".combine")) s.combine = { setting: s.slot + ".combine", amount: s.slot + ".amount", modes: modesOf(s.type) };
    });
    const rows = [layer("A"), layer("B")].map((l) => { linked(l); return l; }), master = [1, 2, 3, 4, 5, 6].map((i) => slot("f" + i, "F" + i, "effect"));
    rows.forEach((l, row) => { l.chips = chipsOf(row, l.sources.concat(l.filters, [{ slot: "", code: "AMP", group: "amp", type: "Amp", name: "Amp", on: true }], l.effects)); });
    return { layers: rows, master, masterChips: chipsOf(2, master), output: { card: "OUT", scope: 48, stage: "Output" } };
  }
  /* the chips as the synth's chain topic gives them (LinkBridge.cpp chipsOf, from the panel's PlayStrip): a slot
     switched off left out, a filter's mode on its chip, "+" or the combine word between two sources; made up here:
     a stage's scope code from its place (row * 16, the master's 32), no file missing; quiet while a note is held, a
     source at Level 0 and, when every source of a layer is, the rest of that layer (the synth's: a stage under -60 dB
     for half a second while its notes play) */
  function chipsOf(row, list) {
    const out = [], L = ["A.", "B.", "M."][row], DOT = " · ";
    let heard = false;
    list.forEach((s, place) => {
      if (s.empty || !s.on) return;
      const silent = s.group === "source" ? settings.has(s.slot + ".level") && normOf(s.slot + ".level") <= 0 : row < 2 && !heard;
      if (s.group === "source" && !silent) heard = true;
      const quiet = held.size > 0 && silent;
      const knob = s.group === "filter" ? genericOf(s.slot + ".p5") : null, mode = knob && knob.name === "Mode" ? textOf(knob, normOf(knob.id)) : "";
      const before = out[out.length - 1], combine = s.group === "source" && settings.has(s.slot + ".combine") ? textNow(s.slot + ".combine") : "Off";
      const join = before && before.group === "source" && s.group === "source" ? (combine !== "Off" ? combine : "+") : "";
      out.push({ card: L + s.code, code: s.code, group: s.group, name: s.name, mode, join, missing: "", quiet, scope: (row < 2 ? row * 16 : 32) + place,
                 stage: ["A", "B", "Master"][row] + DOT + s.name });
    });
    return out;
  }
  const t0 = performance.now();
  const env = () => 0.5 + 0.5 * Math.sin(((performance.now() - t0) / 1000) * 2.1);
  // the arp's orders as the Pattern menu pictures them (ArpBox.cpp patternPictures): of four notes, the one each of 8 steps plays
  const ORDERS = [[0, 1, 2, 3], [3, 2, 1, 0], [0, 1, 2, 3, 2, 1], [2, 0, 3, 1], [0, 3, 1, 2], [2, 1, 3, 0], [0, 3, 1, 2], [3, 0, 2, 1],
    [2, 0, 3, 3, 1, 0, 2, 1], [0, 1, 2, 1, 2, 3, 2, 1], null, [3, 2, 1, 0, 1, 2], [0, 1, 2, 3, 3, 2, 1, 0], [3, 2, 1, 0, 0, 1, 2, 3],
    [0, 1, 0, 2, 0, 3], [0, 3, 0, 2, 0, 1], [0, 3, 1, 3, 2, 3], [2, 3, 1, 3, 0, 3], [1, 2, 0, 3]];
  // a Euclid loop's hits, as the engine's makeEuclideanCycle (Bjorklund, turned so its first hit is slot 1)
  function euclidCycle(pulses, steps) {
    steps = Math.max(1, Math.min(16, steps)); pulses = Math.max(0, Math.min(steps, pulses));
    if (pulses === 0 || pulses >= steps) return new Array(steps).fill(pulses > 0);
    const counts = [], rest = [pulses];
    let divisor = steps - pulses, level = 0;
    while (rest[level] > 1) { counts[level] = Math.floor(divisor / rest[level]); rest[level + 1] = divisor % rest[level]; divisor = rest[level]; level++; }
    counts[level] = divisor;
    const raw = [];
    const build = (l) => { if (l === -1) { raw.push(false); return; } if (l === -2) { raw.push(true); return; }
      for (let i = 0; i < (counts[l] || 0); i++) build(l - 1); if (rest[l]) build(l - 2); };
    build(level);
    const first = Math.max(0, raw.indexOf(true));
    return Array.from({ length: steps }, (_, i) => !!raw[(i + first) % steps]);
  }
  function arpPattern() {
    const s = settings.get("arpPattern"), order = s ? plainOf(s, normOf("arpPattern")) : 0;
    const notes = held.size ? [...held].sort((a, b) => a - b) : [60, 64, 67], walk = ORDERS[order];
    const steps = [];
    for (let i = 0; i < 16; i++) {
      if (!walk) { steps.push(i % 2 ? { rest: true, range: false, notes: [], low: 0, high: 0 } : { rest: false, range: false, notes: notes.slice(), low: notes[0], high: notes[notes.length - 1] }); continue; }
      const n = notes[walk[i % walk.length] % notes.length];
      steps.push({ rest: false, range: false, notes: [n], low: n, high: n });
    }
    const on = normOf("arpEnabled") >= 0.5 && held.size > 0;
    return { steps, low: notes[0], high: notes[notes.length - 1], example: !held.size, playing: on ? Math.floor((performance.now() - t0) / 125) % 16 : -1,
             page: 0, pages: 1, pattern: s ? textOf(s, normOf("arpPattern")) : "Up" };
  }
  const CHORDS = [[0, 12], [0, 7], [0, 4, 7], [0, 3, 7], [0, 2, 7], [0, 5, 7], [0, 4, 7, 11], [0, 3, 7, 10], [0, 4, 7, 10], [0, 4, 7, 11, 14], [0, 3, 7, 10, 14], [0, 3, 7, 10, 17]];
  // the meters' rules as the synth sends them (LevelBar.h levels); clip=1 in the address clips all the time, for a
  // check of its words; the stage the scope was asked to show (scope.show), -1 the default
  const LEVELS = { low: -60, high: 0, fallDbPerSecond: 20 / 1.7, peakHoldSeconds: 1, clipHoldSeconds: 1.5, clipWords: "Clip", clipMeter: "out" };
  const clipNow = () => START.get("clip") === "1";
  const scopeAsked = { code: -1, layer: "A", locked: false };
  const NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];

  /* ---- the stage lens: the scope topic's fields for the Play view's large scope (docs/design/screen.md, "The
     stage lens"), as LinkBridge.cpp addLens serves them from the engine's live frame. Made up here from a few harmonics
     per source type, a two-pole filter per filter (its first knob the cutoff, its second the resonance), the amp
     envelope's level and a small change per effect, one cycle at a time, synced to the newest note's pitch as the
     engine's scope is:
       trace     { low, high }: 1024 columns of two cycles of the stage shown, min and max, 1 the full scale (0 dB); the
                 synth serves the engine's 192, the page draws either at its size
       before    { card, name, kind, points }: the stage before it, 128 points as the engine's per-stage traces; after
                 the sources their mix, named "VA + Noise"; null for a source
       stages    [{ card, code, name, kind }]: the layer in view's chain, then the master's, then the output; code the
                 stage's scope code (scope.show), kind its lane (source, filter, amp, effect, out)
       chosen    the card of the stage shown; locked: whether the page's padlock holds it (scope.show's locked)
       sounding  a note or its tail; note, pitch (Hz) and noteName of the newest note (the last one while it rings out)
       peak      the trace's peak, 1 the full scale
       env       the layer's amp envelope: stage (attack, decay, sustain, release, idle), progress in it 0 to 1, level
                 0 to 1, and its shape: attack, decay, release in seconds, sustain 0 to 1; opens: the key of the
                 layer's Amp Env large view, which a click on the lens's envelope opens */
  const LENS = { columns: 1024, before: 128, table: 512, harmonics: 32, scope: 192 }; // scope: the record's columns (LiveScope)
  let noteOnAt = 0, noteOffAt = -1e9, offLevel = 0, lastNote = 48;
  const ms = (id) => (settings.has(id) ? plainOf(settings.get(id), normOf(id)) : 0);
  function ampEnv(L) {
    const p = `p${L}.env1.`, a = Math.max(0.001, ms(p + "attack") / 1000), d = Math.max(0.001, ms(p + "decay") / 1000);
    const s = clamp(ms(p + "sustain")), r = Math.max(0.001, ms(p + "release") / 1000), now = performance.now() / 1000;
    const shape = { attack: a, decay: d, sustain: s, release: r };
    if (held.size) {
      const t = now - noteOnAt / 1000;
      if (t < a) return Object.assign({ stage: "attack", progress: t / a, level: t / a }, shape);
      if (t < a + d) { const q = (t - a) / d; return Object.assign({ stage: "decay", progress: q, level: s + (1 - s) * Math.pow(1 - q, 2) }, shape); }
      return Object.assign({ stage: "sustain", progress: 1, level: s }, shape);
    }
    const q = (now - noteOffAt / 1000) / r;
    if (q < 1) return Object.assign({ stage: "release", progress: q, level: offLevel * Math.pow(1 - q, 2) }, shape);
    return Object.assign({ stage: "idle", progress: 0, level: 0 }, shape);
  }
  // one cycle of a source type, as harmonics (re for cosines, im for sines), each type's own shape; Noise adds noise
  const TAU = 2 * Math.PI;
  const SHAPES = {
    VA: (th) => 1 - th / Math.PI, Wavetable: (th) => 0.7 * Math.sin(th) + 0.3 * Math.sign(Math.sin(th)), FM2: (th) => Math.sin(th + 1.3 * Math.sin(th)),
    FM: (th) => Math.sin(th + 0.9 * Math.sin(2 * th)), Sample: (th) => Math.sin(th) + 0.3 * Math.sin(2 * th) + 0.15 * Math.sin(3 * th), Noise: () => 0,
  };
  const harmCache = new Map();
  function harmonicsOf(type) {
    const key = SHAPES[type] ? type : "VA";
    if (harmCache.has(key)) return harmCache.get(key);
    const N = LENS.table, re = [0], im = [0], f = SHAPES[key];
    for (let k = 1; k <= LENS.harmonics; k++) {
      let x = 0, y = 0;
      for (let i = 0; i < N; i++) { const th = (TAU * i) / N, v = f(th); x += v * Math.cos(k * th); y += v * Math.sin(k * th); }
      re.push((2 * x) / N); im.push((2 * y) / N);
    }
    const h = { re, im, noise: key === "Noise" ? 0.5 : 0 };
    harmCache.set(key, h);
    return h;
  }
  const scaled = (h, g) => ({ re: h.re.map((v) => v * g), im: h.im.map((v) => v * g), noise: h.noise * g });
  const summed = (list) => list.reduce((s, h) => ({ re: s.re.map((v, k) => v + h.re[k]), im: s.im.map((v, k) => v + h.im[k]), noise: s.noise + h.noise }),
                                       { re: new Array(LENS.harmonics + 1).fill(0), im: new Array(LENS.harmonics + 1).fill(0), noise: 0 });
  // a complex response per harmonic k: (re, im) of H(k)
  function through(h, H) {
    const out = { re: [0], im: [0], noise: h.noise };
    for (let k = 1; k <= LENS.harmonics; k++) { const [a, b] = H(k); out.re.push(h.re[k] * a - h.im[k] * b); out.im.push(h.re[k] * b + h.im[k] * a); }
    return out;
  }
  const slotOf = (card) => { const [L, code] = card.split("."); return L === "M" ? code.toLowerCase() : "p" + L + "." + code.toLowerCase(); };
  // a stage after the sources, applied: a filter its two-pole response at the note's pitch, the Amp the envelope's level,
  // an effect a delayed copy (Chorus and Flanger slowly moving), a drive a soft clip of the shape (as a little more of
  // the odd harmonics)
  function stageOf(h, st, f0, t, envLevel) {
    if (st.kind === "amp") return scaled(h, envLevel);
    const slot = slotOf(st.card), type = TYPES[slot] || "";
    const drives = /Distortion|Drive|Crusher|Folder|Saturator/.test(type);
    if (st.kind === "filter" && !drives) {
      // the cutoff in Hz where the knob's unit is Hz, else its place on 20 Hz to 20 kHz
      const cut = genericOf(slot + ".p1"), res = genericOf(slot + ".p2");
      const fc = cut && cut.unit === "Hz" ? Math.max(20, plainOf(cut, normOf(cut.id))) : 20 * Math.pow(1000, cut ? normOf(cut.id) : 0.6), q = 0.7 + 3 * (res ? normOf(res.id) : 0.2), hp = /HP/.test(st.name), comb = type === "Comb";
      const out = through(h, (k) => {
        if (comb) { const ph = (k * TAU) / 3; return [(1 + 0.7 * Math.cos(ph)) / 1.7, (-0.7 * Math.sin(ph)) / 1.7]; }
        const w = (k * f0) / fc, dr = 1 - w * w, di = w / q, d = dr * dr + di * di, nr = hp ? -w * w : 1;
        return [(nr * dr) / d, (-nr * di) / d];
      });
      out.noise *= 0.5;
      return out;
    }
    const moving = /Chorus|Flanger|Phaser/.test(type) ? 0.25 + 0.08 * Math.sin(t * 0.8) : /Delay|Reverb/.test(type) ? 0.37 : 0;
    if (moving) return through(h, (k) => { const ph = k * TAU * moving; return [(1 + 0.6 * Math.cos(ph)) / 1.6, (-0.6 * Math.sin(ph)) / 1.6]; });
    if (drives) {
      const out = scaled(h, 1);
      for (let k = 3; k <= LENS.harmonics; k += 2) { out.re[k] += 0.25 * h.re[k - 2] / k; out.im[k] += 0.25 * h.im[k - 2] / k; }
      return out;
    }
    return h;
  }
  // the signal at each stage of the list: a source alone; the first stage after the sources their mix, through it
  function signals(stages, f0, t, envLevel) {
    const sources = stages.filter((s) => s.kind === "source"), mix = summed(sources.map((s) => harmonicsOf(TYPES[slotOf(s.card)])));
    const g = sources.length ? 0.85 / Math.sqrt(sources.length) : 0, mixed = scaled(mix, g);
    const out = [];
    let now = mixed;
    for (const st of stages) {
      if (st.kind === "source") { out.push(scaled(harmonicsOf(TYPES[slotOf(st.card)]), 0.85)); continue; }
      if (st.kind !== "out") now = stageOf(now, st, f0, t, envLevel);
      out.push(now);
    }
    return { out, mixed };
  }
  // two cycles of a stage's signal at n places, each a column's min and max where `columns`, else one value
  // the cosines and sines of every harmonic at the places of a sampling, made once per sampling
  const bases = new Map();
  function basis(n, offset) {
    const key = n + ":" + offset;
    if (!bases.has(key)) {
      const cos = [], sin = [];
      for (let i = 0; i < n; i++) {
        const ph = (2 * TAU * (i + offset)) / n, c = new Float64Array(LENS.harmonics + 1), s = new Float64Array(LENS.harmonics + 1);
        for (let k = 1; k <= LENS.harmonics; k++) { c[k] = Math.cos(k * ph); s[k] = Math.sin(k * ph); }
        cos.push(c); sin.push(s);
      }
      bases.set(key, { cos, sin });
    }
    return bases.get(key);
  }
  function sampled(h, n, columns, noiseOf) {
    const at = (b, i) => { let v = 0; for (let k = 1; k <= LENS.harmonics; k++) v += h.re[k] * b.cos[i][k] + h.im[k] * b.sin[i][k]; return v + noiseOf(); };
    const round = (v) => Math.round(v * 1e5) / 1e5, b0 = basis(n, 0);
    if (!columns) return Array.from({ length: n }, (_, i) => round(at(b0, i)));
    const b1 = basis(n, 0.5), low = [], high = [];
    for (let c = 0; c < n; c++) { const a = at(b0, c), b = at(b1, c); low.push(round(Math.min(a, b))); high.push(round(Math.max(a, b))); }
    return { low, high };
  }
  /* A sound at the app's levels (the lens's quiet scale): its Amp stage peaks at `amp` (1 the full scale) as
     a note starts and halves every `half` seconds, as a plucked note; the app's quiet factory pluck, Comb Clav's C3,
     peaks near -22 dB at the Amp (0.08) and -32 dB at Out. The others keep the made-up loud levels (Juno Pad, sound=3,
     a loud sustained one). A note held by the address (note=) strikes again every `again` seconds on such a sound, so
     a still picture shows it sounding. */
  const LOUDNESS = { 1: { amp: 0.08, half: 0.35, again: 2 } };
  const heldByAddress = Number.isInteger(Number(START.get("note"))) && START.get("note") !== null ? Number(START.get("note")) : -1;
  if (heldByAddress >= 0 && heldByAddress < 128) { held.add(heldByAddress); lastNote = heldByAddress; noteOnAt = performance.now(); }
  // arp=on and euclid=on start the arp and its Euclid loops on (the Arp window's comparisons); chord=60,64,67 holds those
  // notes from load, as note= holds one
  // a made-up pattern for a sound whose step sequencer is in use, so its bars show something to drag (levels -1 to 1)
  const STEP_PATTERNS = { 4: [0.8, -0.2, 0.4, -0.6, 0.9, 0.1, -0.4, 0.5, 0.7, -0.8, 0.2, 0.0, 0.6, -0.3, 0.3, -0.5] };
  function stepsOf(index) { (STEP_PATTERNS[index] || []).forEach((v, i) => values.set(`pA.step.s${i + 1}`, (v + 1) / 2)); }
  stepsOf(startSound);
  if (START.get("arp") === "on") values.set("arpEnabled", 1);
  if (START.get("euclid") === "on") values.set("arpRhythm", 1);
  // boost=6 starts Volume's boost over 0 dB at 6 dB (masterBoost, 0 to 12 dB), so a fader showing it can be judged
  if (Number(START.get("boost")) > 0) values.set("masterBoost", Math.min(1, Number(START.get("boost")) / 12));
  for (const n of String(START.get("chord") || "").split(",").map(Number)) if (Number.isInteger(n) && n > 0 && n < 128) { held.add(n); lastNote = n; noteOnAt = performance.now(); }
  const peakOf = (h) => Math.max(0, ...sampled(h, LENS.before, false, () => 0).map(Math.abs));
  const scaledAll = (s, g) => ({ out: s.out.map((h) => scaled(h, g)), mixed: scaled(s.mixed, g) });
  function lens() {
    const L = scopeAsked.layer, c = chain(), row = c.layers[L === "B" ? 1 : 0];
    const stages = row.chips.concat(c.masterChips).map((x) => ({ card: x.card, code: x.scope, name: x.name + (x.mode ? " \u00b7 " + x.mode : ""), kind: x.group }));
    stages.push({ card: c.output.card, code: c.output.scope, name: "Out", kind: "out" });
    const found = stages.find((s) => s.code === scopeAsked.code), def = stages.find((s) => s.kind === "amp");
    const shown = found || def || stages[stages.length - 1], at = stages.indexOf(shown);
    const loud = LOUDNESS[sound];
    if (loud && held.has(heldByAddress) && performance.now() - noteOnAt > loud.again * 1000) noteOnAt = performance.now();
    const env = Object.assign(ampEnv(L), { opens: `p${L}.amp.large` }), sounding = held.size > 0 || env.stage === "release";
    const note = held.size ? Math.max(...held) : lastNote, f0 = 440 * Math.pow(2, (note - 69) / 12), t = performance.now() / 1000;
    let { out, mixed } = signals(stages, f0, t, env.level);
    if (loud) {
      // its own envelope's shape left aside: the pluck is its level
      const amp = stages.findIndex((s) => s.kind === "amp"), full = amp >= 0 ? peakOf(out[amp]) : 0;
      const pluck = Math.pow(0.5, (performance.now() - noteOnAt) / 1000 / loud.half);
      ({ out, mixed } = scaledAll({ out, mixed }, full > 0 ? (loud.amp / full) * pluck : 0));
    }
    const quiet = () => 0;
    const noisy = (h) => (h.noise ? () => (Math.random() - 0.5) * h.noise : quiet);
    const silent = { low: new Array(LENS.columns).fill(0), high: new Array(LENS.columns).fill(0) };
    const trace = sounding ? sampled(out[at], LENS.columns, true, noisy(out[at])) : silent;
    let before = null;
    if (shown.kind !== "source" && at > 0) {
      const prev = stages[at - 1], afterSources = prev.kind === "source";
      const h = afterSources ? mixed : out[at - 1];
      before = { card: afterSources ? "" : prev.card, kind: prev.kind,
                 name: afterSources ? stages.filter((s) => s.kind === "source").map((s) => s.name).join(" + ") : prev.name,
                 points: sounding ? sampled(h, LENS.before, false, noisy(h)) : new Array(LENS.before).fill(0) };
    }
    const peak = Math.max(0, ...trace.high.map(Math.abs), ...trace.low.map(Math.abs));
    return { trace, before, stages, chosen: shown.card, locked: !!scopeAsked.locked, sounding, note: sounding ? note : -1, pitch: Math.round(f0 * 10) / 10,
             noteName: NOTE_NAMES[note % 12] + (Math.floor(note / 12) - 1), peak: Math.round(peak * 1e5) / 1e5, env };
  }
  const TOPICS = {
    sound: () => ({ name: sound < 0 ? "Init" : sound >= MINE_BASE ? (mineOf(sound) || { name: "?" }).name : SOUNDS[sound], edited, kind: "", program: sound, room: "Made-up", canUndo: edited || doneSteps.length > 0, canRedo: future.length > 0 }),
    load: () => ({ voices: held.size, voiceLimit: 32, cpu: 3 + held.size }),
    arpPattern,
    chain,
    // as the synth's: no voices (the load topic has them); the scope's columns once, the lens's trace with its peak
    // the knobs' live dots (LinkBridge liveDots): while a note sounds each route's target swung by its amount and a slow
    // wave, to a thousandth, only where it differs from the value set; none in silence
    live: () => {
      const dots = {};
      if (!held.size) return { dots };
      const w = Math.sin(((performance.now() - t0) / 1000) * 3.1);
      for (const r of routes) {
        const ring = ringOf(r), id = ring.id;
        if (r.fixed || r.bypassed || !id || !settingOf(id) || !settingOf(r.key + ".amount")) continue; // a made-up route's setting the facts lack
        const v = Math.round(clamp(normOf(id) + (2 * normOf(r.key + ".amount") - 1) * ring.reach * w) * 1000) / 1000;
        if (Math.abs(v - normOf(id)) >= 0.001) dots[id] = v;
      }
      return { dots };
    },
    meters: () => { const e = env(); return { a: [0.6 * e, 0.55 * e], b: [0, 0], fx: [0.2 * e, 0.25 * e], out: [0.7 * e, 0.65 * e], clip: clipNow(),
                                  levels: LEVELS }; },
    scope: () => {
      const l = lens();
      const note = held.size ? Math.max(...held) : -1;
      return Object.assign({ who: l.sounding ? 1 : 0, stage: scopeAsked.code >= 0 ? scopeAsked.code : (scopeAsked.layer === "B" ? 16 : 0) + 6, hz: 220, note,
                             words: note < 0 ? "No note" : NOTE_NAMES[note % 12] + (Math.floor(note / 12) - 1) + " · 220.0 Hz" }, l);
    },
    keys: () => {
      // as the synth's: the keys' first key (C0 moved by the octave), the wheels with the panel's words, the arp's note now
      const a = TOPICS.arp().layers[0];
      const tenths = Math.round(bend * 2 * 10);
      if (learnKeys.size && !chordLearning()) endLearnKeys(false);
      return { held: [...held].sort((x, y) => x - y), learn: chordLearning(),
        newest: held.size ? [...held].pop() : -1, arp: a.on && a.notes.length ? [a.notes[Math.floor(performance.now() / 125) % a.notes.length]] : [],
        first: Math.max(0, Math.min(36, 12 + 12 * octave)), span: 81, octave, maxOctave: 3, bend, mod,
        bendWords: "Pitch bend: " + (tenths === 0 ? "0" : (tenths > 0 ? "+" : "") + (tenths / 10).toFixed(1) + " st"), modWords: "Mod wheel: " + Math.round(mod * 100) + " %" };
    },
    knobs: () => ({ dragPixels: 180, fineDragPixels: 800, wheelStep: 1 / 50 }),
    arp: () => {
      // loops (the Arp window's dots, page-play/arp.js): the two Euclid loops as the engine builds them (EuclideanRhythm.h
      // makeEuclideanCycle; LinkBridge.cpp reads them from the live record), each its slots' hits and the slot playing
      // (the clock step less Offset), -1 none
      const plain = (id) => (settings.has(id) ? plainOf(settings.get(id), normOf(id)) : 0);
      const on = normOf("arpEnabled") >= 0.5, step = on && held.size ? Math.floor((performance.now() - t0) / 125) : -1, offset = plain("arpOffset");
      const loop = (lengthId, hitsId) => { const length = Math.max(1, plain(lengthId)); return { length, hits: euclidCycle(plain(hitsId), length), now: step < 0 ? -1 : (((step - offset) % length) + length) % length }; };
      const loops = { on: plain("arpRhythm") >= 1, trigger: loop("arpEuclideanSteps", "arpEuclideanPulses"), note: loop("arpNoteSteps", "arpNotePulses") };
      const one = { on, steps: 0, length: 0, euclidStep: loops.on ? loops.trigger.now : -1, notes: [...held], step: -1, stepNotes: new Array(16).fill(-1) };
      return { layers: [one, Object.assign({}, one, { on: false })], stepNotes: arpNotes.map((n, i) => ({ step: i + 1, note: n.note, octave: n.octave })), loops };
    },
    chord: () => ({ on: normOf("chord.on") >= 0.5, type: plainOf(settings.get("chord.type") || { min: 0, max: 0 }, normOf("chord.type")),
                    typeText: settings.has("chord.type") ? textOf(settings.get("chord.type"), normOf("chord.type")) : "",
                    custom: plainOf(settings.get("chord.type") || { min: 0, max: 0 }, normOf("chord.type")) >= 12, learning: normOf("chord.learn") >= 0.5,
                    semitones: CHORDS[plainOf(settings.get("chord.type") || { min: 0, max: 0 }, normOf("chord.type"))] || [0] }),
    // host=1 in the address: the tempo as a host's, read only
    tempo: () => ({ bpm: tempo, app: tempo, clock: 0, settable: !/[?&]host=1(&|$)/.test(location.search), low: 40, high: 240, reset: 120, dragPixels: 180, fineDragPixels: 800,
                    wheelStep: 1, fineWheelStep: 0.1 }),
    // folded: the slots whose cards the player folded (the synth's ViewState cardSizes, "2 folded"), kept per computer there
    view: () => ({ play: view.play, editor: !view.play, keys: view.keys, tab: view.matrix ? "matrix" : view.layer, layer: view.layer, twoLayers: !layerBEmpty(),
                   folded: [...view.folded], kept: [...view.kept], popupHints: view.popupHints }),
    learn: () => ({ id: learnId, tag: "Learn" }),
    modulators: () => ({ layers: ["A", "B"].map((L) => { const keys = modsShown(L); return { letter: L, list: keys.map((key) => modulator(L, key)), addable: L === "B" && layerBEmpty() ? [] : addable(L, keys) }; }), loads }),
  };
  TOPICS.layerLane = layerLane;
  TOPICS.arpLane = () => playLane("ARP");
  TOPICS.chordLane = () => playLane("CHORD");
  TOPICS.pictures = pictures;
  TOPICS.pinned = pinned;
  const view = { play: !["synth", "matrix"].includes(START.get("view")), matrix: START.get("view") === "matrix", layer: "A", keys: true, folded: new Set(), kept: new Set(), popupHints: true };

  /* The eight knobs (the topic pinned), the shape LinkBridge.cpp pinned() serves from InterfaceModel's eight knobs
     (InterfaceModel.h, "The eight knobs: pins"): each knob's kind as its KnobKind (pin; default, a free 5 to 8 showing
     its default; macro; free), the setting it moves (knobTarget: a pin's, a default's, a macro's own macroN; "" for a
     free one), its name (knobName), its tag (knobTag) and its value's words. Made up here: two pins on the layer A
     filter's first two settings, a macro, knob 4 free, 5 to 8 their defaults (Glide A, Brightness, Space, Volume); a pin
     whose setting is not there now is free */
  // in the order the panel gives them after pinning in order: the pins and the macro first, then the defaults, the free
  // knob last (made up: knob 8 is left free so a free one shows; the app has had no defaults since WP40, D566, so
  // there a knob is a pin, a macro or free)
  const PINS = [["pin", "pA.p1.p1"], ["pin", "pA.p1.p2"], ["macro", "macro3", "Swell"], ["pin", "pA.env1.decay", "Decay", "A \u00b7 Amp Env"],
                ["default", "pA.voice.glide", "Glide A"], ["default", "brightness", "Brightness"], ["default", "space", "Space"], ["free"]];
  // Velour Stack's own: its eight macros by their names in the bank, each tag counting its routes
  const VELOUR_PINS = ["Digital", "Open", "Breathe", "Swell", "Shimmer", "Width", "Wobble", "Space"].map((name, i) => ["macro", "macro" + (i + 1), name]);
  const macroTag = (i) => { const n = routes.filter((r) => [r.source, r.via].includes("Macro " + (i + 1))).length; return "Macro \u00b7 " + n + (n === 1 ? " setting" : " settings"); };
  function pinned() {
    const own8 = SOUNDS[sound] === "Velour Stack";
    return { knobs: (own8 ? VELOUR_PINS : PINS).map(([kind, id, name, own], i) => {
      const number = i + 1;
      if (kind === "free" || absent(id)) return { number, kind: "free", id: "", name: "Free", tag: "", text: "" };
      const slot = /^(p[AB])\.(p\d)\./.exec(id), generic = genericOf(id);
      const tag = own || (kind === "pin" ? (slot ? slot[1].slice(1) + " \u00b7 " + shownOf(slot[1] + "." + slot[2]) : "") : kind === "macro" ? (own8 ? macroTag(i) : "Macro \u00b7 2 settings") : "Default");
      return { number, kind, id, name: generic ? generic.name : name, tag, text: textOf(settingOf(id), normOf(id)) };
    }) };
  }

  // ---- the routes (the Matrix, the topic routes): a few made-up routings per sound, the engine's source and curve
  // names from the facts (a matrix row's choices); the groups, the words and the colours approximate the synth's ------
  const SOURCE_NAMES = (settings.get("pA.mod1.src") || { choices: ["Off"] }).choices;
  const CURVE_NAMES = (settings.get("pA.mod1.curve") || { choices: ["Linear"] }).choices;
  const GROUP_NAMES = ["Layer A", "Layer B", "Layer A effects", "Layer B effects", "Master effects"];
  const src = (name) => Math.max(0, SOURCE_NAMES.indexOf(name));
  const ROUTE_SETS = [
    [{ source: "Voice LFO 1", tag: "Ladder", target: "Cutoff", to: "pA.p1.p1", amount: 0.35 }],
    [{ source: "Velocity", tag: "Voice", target: "Level", to: "pA.amp.level", amount: 0.5 }],
    [{ source: "Filter Env", tag: "Ladder", target: "Cutoff", to: "pA.p1.p1", amount: 0.6 },
     { source: "Voice LFO 1", tag: "VA", target: "Pitch", to: "pA.g1.pitch", amount: -0.1, via: "Mod Wheel" }],
    [{ source: "Layer LFO 1", tag: "VA 1", target: "Detune", to: "pA.g1.p2", amount: 0.2 },
     { source: "Velocity", layer: "B", tag: "SVF", target: "Cutoff", to: "pB.p1.p1", amount: 0.4 },
     { source: "Macro 1", effect: true, tag: "Reverb", target: "Mix", to: "f1.p1", amount: 0.3, master: true }],
    [{ source: "Step Seq", tag: "Comb", target: "Tune", to: "pA.p1.p1", amount: 0.25, bypassed: true },
     { source: "Voice LFO 2", layer: "B", tag: "VA", target: "Pitch", to: "pB.g1.pitch", amount: 0.05, curve: 4 }],
    [{ source: "Voice LFO 1", tag: "Chorus", target: "Rate", to: "pA.i1.p1", amount: 0.3 },
     { source: "Macro 2", tag: "VA 2", target: "Level", to: "pA.g2.p1", amount: 0.5, slotEmpty: true }],
    // Static Hit's and Velour Stack's own (their mod and fx lines in the bank); a route at a slot's knob by at and knob
    [{ source: "Macro 1", at: "pA.g1", knob: "Tone", amount: -0.3 }, { source: "Macro 2", at: "pA.g1", knob: "Clock", amount: -0.125 },
     { source: "Macro 3", tag: "AMP", target: "Times", to: "pA.env1.times", amount: 0.3 }, { source: "Random", at: "pA.g1", knob: "Clock", amount: 0.1, via: "Macro 4" }],
    [{ source: "Filter Env", at: "pA.p1", knob: "Cutoff", amount: 0.25 }, { source: "Filter Env", at: "pA.p1", knob: "Cutoff", amount: 0.1, via: "Velocity" },
     { source: "Layer LFO 1", at: "pA.p1", knob: "Cutoff", amount: 0.08 }, { source: "Voice LFO 1", tag: "VA 1", target: "Pitch", to: "pA.g1.pitch", amount: 0.002 },
     { source: "Aftertouch", tag: "LFO 1", target: "Rate", to: "pA.lfo1.rate", amount: 0.25 }, { source: "Macro 2", at: "pA.p1", knob: "Cutoff", amount: 0.2 },
     { source: "Layer LFO 1", at: "pA.p1", knob: "Cutoff", amount: 0.1, via: "Macro 3" }, { source: "Macro 4", tag: "AMP", target: "Times", to: "pA.env1.times", amount: 0.3 },
     { source: "Macro 4", tag: "ENV", target: "Times", to: "pA.env2.times", amount: 0.3 }, { source: "Voice LFO 1", tag: "VA 1", target: "Pitch", to: "pA.g1.pitch", amount: 0.003, via: "Macro 7" },
     { source: "Layer LFO 1", layer: "B", at: "pB.g1", knob: "Position", amount: 0.15 }, { source: "Mod Wheel", layer: "B", at: "pB.g1", knob: "Position", amount: 0.4 },
     { source: "Macro 1", layer: "B", tag: "Wavetable", target: "Level", to: "pB.g1.level", amount: 0.35 }, { source: "Macro 1", layer: "B", at: "pB.g1", knob: "Position", amount: 0.3 },
     { source: "Macro 1", layer: "B", at: "pB.p1", knob: "Cutoff", amount: 0.25 }, { source: "Macro 2", layer: "B", at: "pB.p1", knob: "Cutoff", amount: 0.2 },
     { source: "Macro 4", layer: "B", tag: "AMP", target: "Times", to: "pB.env1.times", amount: 0.3 },
     { source: "Macro 5", effect: true, master: true, at: "f3", knob: "Shimmer", amount: 0.4 }, { source: "Macro 6", effect: true, master: true, at: "f1", knob: "Mix", amount: 0.4 },
     { source: "Macro 8", effect: true, master: true, at: "f3", knob: "Mix", amount: 0.25 }, { source: "Macro 8", effect: true, master: true, at: "f3", knob: "Size", amount: 0.15 }],
  ];
  // the connections the engine always makes, a layer's last rows (the fixed fold)
  const FIXED = [{ source: "Amp Env", tag: "Voice", target: "Level", to: "pA.amp.level" }, { source: "Filter Env", tag: "ENV", target: "Filter Env · Amount", to: "pA.eg.amount" }];
  // a route at a slot's knob (at, knob): its card's name, the knob's name and id as the slot's type has them
  const knobsAt = (slot) => ((factsOf(slot) || {}).knobs || []).map((k) => ({ at: slot, knob: k.name, slot: k.slot }));
  const placed = (r) => {
    if (!r.at) return r;
    const k = knobsAt(r.at).find((x) => x.knob === r.knob);
    return Object.assign({ tag: nameOf(r.at), target: r.knob, to: r.at + "." + (k ? k.slot : "p1") }, r);
  };
  let routes = [];
  // the tiles the player added since the sound loaded, per layer (the panel's kept chips, SourceStrip addSource)
  const shownMods = { A: [], B: [] };
  function routesFor(index) {
    const set = (ROUTE_SETS[index >= 0 && index < ROUTE_SETS.length ? index : 0] || []).map(placed);
    const used = { A: 0, B: 0 }, fx = { A: 0, B: 0 };
    shownMods.A = []; shownMods.B = []; // the tiles added since the last load go
    routes = set.map((r) => {
      const layer = r.layer === "B" ? "B" : "A", key = r.effect ? "p" + layer + ".fx" + ++fx[layer] : "p" + layer + ".mod" + ++used[layer];
      values.set(key + ".amount", clamp((r.amount + 1) / 2));
      return { key, layer, effect: !!r.effect, master: !!r.master, source: src(r.source), via: r.via ? src(r.via) : 0, curve: r.curve || 0,
               bypassed: !!r.bypassed, slotEmpty: !!r.slotEmpty, tag: r.tag, target: r.target, to: r.to };
    });
    for (const L of layerBEmpty() ? ["A"] : ["A", "B"])
      FIXED.forEach((f, i) => routes.push({ key: "p" + L + ".fixed" + (i + 1), layer: L, fixed: true, source: src(f.source), via: 0, curve: 0, tag: f.tag, target: f.target,
                                           to: f.to.replace("pA.", "p" + L + ".") }));
  }
  const colourOfSource = (name) => /^Macro (\d)/.test(name) ? "macro" + /^Macro (\d)/.exec(name)[1] : /Env|Follower/.test(name) ? "envelope"
    : /LFO/.test(name) ? "lfo" : /Step|Chaos|Drift/.test(name) ? "seqHue" : "ink";
  // the sources every menu offers, in the synth's groups and order (RouteLines.cpp sourceGroups): MPE Pressure and MPE
  // Slide in none, as the synth does not feed them (Modulators.cpp offered, D722)
  const SOURCE_GROUPS = [["Envelopes", ["Amp Env", "Filter Env", "Env 3", "Layer Env", "Env Follower"]],
    ["LFOs and random", ["Voice LFO 1", "Voice LFO 2", "Layer LFO 1", "Layer LFO 2", "Step Seq", "Chaos", "Drift"]],
    ["Playing", ["Velocity", "Rel Velocity", "Key", "Random", "Aftertouch", "Mod Wheel", "Pitch Bend", "Expression"]],
    ["Macros", [1, 2, 3, 4, 5, 6, 7, 8].map((n) => "Macro " + n)]].map(([name, names]) => ({ name, sources: names.map(src).filter((s) => s > 0) }));
  const offeredSource = (source) => SOURCE_GROUPS.some((g) => g.sources.includes(source));
  /* A route on a pitch (the synth's ModRoutings): its target the layer's or a source's pitch (to "pA.mix.pitch",
     "pA.g1.pitch"), one for two knobs; its ring on the Fine while its swing fits there, else on the Transpose or the
     Semitone; 1 of its amount 48 st, read in st and ct (PartParameters pitchAmountText) */
  const PITCH_KNOB = /^(p[AB]\.(?:mix|g\d))\.(transpose|semi|fine|pitch)$/;
  const PITCH_ST = 48;
  const pitchOf = (id) => { const m = PITCH_KNOB.exec(id || ""); return m ? m[1] + ".pitch" : ""; };
  const amountNow = (r) => 2 * (values.has(r.key + ".amount") ? values.get(r.key + ".amount") : 0.5) - 1;
  const pitchKnobs = (to) => { const base = to.slice(0, -6); return [base + (base.endsWith(".mix") ? ".transpose" : ".semi"), base + ".fine"]; };
  function ringOf(r) {
    if (r.fixed || pitchOf(r.to) !== r.to) return { id: r.to, reach: 1 };
    const [coarse, fine] = pitchKnobs(r.to), cents = settings.get(fine), st = settings.get(coarse);
    if (!cents || !st) return { id: "", reach: 1 };
    return Math.abs(amountNow(r)) * PITCH_ST * 100 <= Number(cents.max) + 0.01 ? { id: fine, reach: (PITCH_ST * 100) / (cents.max - cents.min) } : { id: coarse, reach: PITCH_ST / (st.max - st.min) };
  }
  const shortly = (x) => String(Math.round(x * 10) / 10 + 0);
  function pitchWords(amount) {
    const st = amount * PITCH_ST, ct = st * 100;
    return Math.abs(ct) < 0.05 ? "0 st" : Math.abs(ct) < 4.95 ? shortly(ct) + " ct" : Math.abs(ct) < 99.5 ? Math.round(ct) + " ct" : shortly(st) + " st";
  }
  const plus = (v, words) => (v > 0 ? "+" : "") + words;
  // the route of an amount's id while it moves a pitch
  const pitchRoute = (id) => { const m = /^(p[AB]\.mod\d+)\.amount$/.exec(id); return m ? routes.find((r) => r.key === m[1] && !r.fixed && pitchOf(r.to)) : undefined; };
  const QUANTIZED = Math.max(0, CURVE_NAMES.indexOf("Quantized"));
  // typed words on a pitch route's amount as its norm, null when they are no amount: cents, semitones, octaves, % or, bare,
  // the unit shown (PartParameters pitchAmountOf)
  function pitchNormForText(r, text) {
    const m = /^([-+]?(?:\d+[.,]?\d*|[.,]\d+))(?:(ct|c|cents?)|(st|semi|semitones?)|(oct|octaves?)|(%))?$/.exec(String(text).replace(/\u2212/g, "-").replace(/\s/g, "").toLowerCase());
    if (!m) return null;
    const cents = m[2] || (!m[3] && !m[4] && !m[5] && pitchWords(amountNow(r)).endsWith("ct"));
    return clamp((Number(m[1].replace(",", ".")) / (m[5] ? 100 : cents ? PITCH_ST * 100 : m[4] ? PITCH_ST / 12 : PITCH_ST) + 1) / 2);
  }
  // a step's words: on a Quantized pitch route the note it plays after its percentage (ModRoutings stepNoteWords)
  function stepSays(L, v) {
    const r = routes.find((x) => x.layer === L && !x.fixed && !x.bypassed && pitchOf(x.to) && x.curve === QUANTIZED && SOURCE_NAMES[x.source] === "Step Seq");
    if (!r) return stepWords(v);
    const macro = r.via ? /^Macro (\d)/.exec(SOURCE_NAMES[r.via]) : null;
    const note = Math.round(v * amountNow(r) * (macro ? normOf("macro" + macro[1]) : 1) * PITCH_ST) / PITCH_ST + 0;
    return plus(v, stepWords(v)) + " \u00B7 " + (r.via && !macro && note ? "up to " : "") + plus(note, pitchWords(note));
  }
  const routeGroup = (r) => (r.effect ? (r.master ? 4 : r.layer === "B" ? 3 : 2) : r.layer === "B" ? 1 : 0);
  function routeTopic() {
    const dot = " \u00B7 ";
    const list = routes.map((r) => ({
      key: r.key, group: routeGroup(r), layer: r.layer, fixed: !!r.fixed, kind: r.fixed ? "fixed" : r.effect ? "effect" : "matrix",
      source: r.source, sourceName: SOURCE_NAMES[r.source], colour: colourOfSource(SOURCE_NAMES[r.source]),
      via: r.via, viaName: r.via ? SOURCE_NAMES[r.via] : "None", curve: r.curve, curveName: CURVE_NAMES[r.curve] || "Linear",
      tag: r.tag, target: r.target, targetName: r.tag + dot + r.target, targetId: r.fixed && pitchOf(r.to) ? "" : ringOf(r).id, reach: ringOf(r).reach,
      pitch: !r.fixed && !!pitchOf(r.to), moves: r.fixed ? "" : (r.master ? "M" : r.layer) + r.to, amount: r.fixed ? "" : r.key + ".amount",
      bypassed: !!r.bypassed, stale: false, slotEmpty: !!r.slotEmpty, idle: r.slotEmpty ? "idle: slot empty" : "" }));
    // a group shows while its layer is there (RouteLines layerThere), an effects group only with a route in it
    const layerThere = (g) => g === GROUP_NAMES.length - 1 || !layerEmpty(g % 2 ? "B" : "A");
    const groups = GROUP_NAMES.map((name, g) => {
      const n = list.filter((r) => r.group === g && !r.fixed).length, fixed = list.filter((r) => r.group === g && r.fixed).length;
      return { name, head: name + dot + n + (g < 2 ? " of 24" : ""), used: n, free: g < 2 ? 24 - n : 0, shown: layerThere(g) && (g < 2 || n > 0), fixed: fixed + " fixed" };
    });
    return { groups, routes: list, sourceGroups: SOURCE_GROUPS, curves: CURVE_NAMES, columns: ["Modulator", "Amount", "Moves", "Scaled by", "Curve"], empty: "No modulation yet. Click + Add route, or right-click a knob \u203A Modulate with." };
  }
  TOPICS.routes = routeTopic;
  routesFor(startSound);

  // the Layer lane of each layer, the shape of the synth's (LinkBridge.cpp layerLane, from the panel's
  // mainKnobs::layerSettings): its cards with one layer Output and Voices, with two also Range and Layers; Unison's
  // three while Mode is Unison; the Split knob by the Layer Mode, its moves through layer.split in Split. Made-up here
  const LANE_CARDS = [
    { code: "OUTPUT", name: "Output", main: [["mix.level", "Volume"], ["mix.pan", "Pan"], ["mix.transpose", "Transpose"], ["mix.fine", "Fine"]] },
    { code: "RANGE", name: "Range", two: true, main: [["mix.keyLow", "Low key"], ["mix.keyHigh", "High key"], ["mix.velLow", "Low vel"], ["mix.velHigh", "High vel"]] },
    { code: "VOICES", name: "Voices", noPicture: true, main: [["play.mode", "Mode"], ["play.voices", "Voices"], ["voice.glide", "Glide"], ["play.bendRange", "Bend"]],
      unison: [["play.unison", "Voices"], ["play.unisonDetune", "Detune"], ["play.unisonSpread", "Spread"]],
      rest: [["voice.accent", "Accent"], ["voice.accentThreshold", "Threshold"], ["voice.slide", "Slide"], ["voice.glideMode", "Glide Mode"], ["play.priority", "Priority"]] },
    { code: "LAYERS", name: "Layers", two: true, shared: true, main: [["part.mode", "Mode", "switch"], ["split", "Split"], ["part.balance", "Balance"], ["part.velFade", "Fade"]],
      rest: [["part.detune", "Detune"], ["part.spread", "Spread"]] },
  ];
  const textNow = (id) => settings.has(id) ? textOf(settings.get(id), normOf(id)) : "";
  function layerLane() {
    const two = !layerBEmpty(), byKey = textNow("part.mode") === "Split";
    return { layers: ["A", "B"].map((L) => ({ letter: L, cards: LANE_CARDS.filter((c) => two || !c.two).map((c) => {
      const unison = textNow(`p${L}.play.mode`) === "Unison";
      const item = (main) => ([field, name, control]) => {
        const id = field === "split" ? (byKey ? "pB.mix.keyLow" : "part.velSplit") : c.shared ? field : `p${L}.${field}`;
        const out = Object.assign({ id, name, wholeName: name, main, control: control || "knob" }, wordsOf(id));
        if (field === "split" && byKey) out.moves = "layer.split";
        return out;
      };
      const rest = (unison && c.unison ? c.unison : []).concat(c.rest || []);
      return { code: c.code, name: c.name, settings: c.main.map(item(true)).concat(rest.map(item(false))).filter((s) => settings.has(s.id)),
               picture: c.noPicture ? undefined : `p${L}.layer.${c.name.toLowerCase()}` };
    }) })) };
  }

  // the Arp's and the Chord's card, the shape of the synth's (LinkBridge.cpp playLane, from the panel's
  // mainKnobs::playCardGroups): the settings in groups, a group's caption, the Chord's Learn a lamp. Made-up here
  const PLAY_CARDS = {
    ARP: [["", [["arpEnabled", "Arp"], ["arpLayers", "Plays"], ["arpLatch", "Hold"]]],
          ["", [["arpRateDivision", "Div"], ["arpPattern", "Pattern"], ["arpOctaveRange", "Oct"], ["arpGate", "Gate"], ["arpSwing", "Swing"], ["arpChance", "Chance"]]],
          ["", [["arpRhythm", "Euclid"], ["arpOffset", "Rotate"]]],
          ["Trigger loop", [["arpEuclideanSteps", "Length"], ["arpEuclideanPulses", "Triggers"]]],
          ["Note loop", [["arpNoteSteps", "Length"], ["arpNotePulses", "Triggers"]]]],
    CHORD: [["", [["chord.on", "Chord"]]], ["", [["chord.learn", "Learn", "lamp"], ["chord.type", "Chord"], ["chord.strum", "Strum"]]]],
  };
  function playLane(code) {
    const groups = PLAY_CARDS[code], items = [];
    groups.forEach(([caption, list], g) => list.forEach(([id, name, control]) => {
      if (settings.has(id)) items.push(Object.assign({ id, name, wholeName: caption ? caption + " " + name : name, main: true, control: control || "knob", group: g }, wordsOf(id)));
    }));
    return { cards: [{ code, name: "", settings: items, groups: groups.map(([caption]) => ({ caption })) }] };
  }

  // the cards' pictures, the shape of the synth's (LinkBridge.cpp pictures): a key's lines, points 0 to 1 across and
  // down; made-up here: an envelope from its four times, a filter's slope from its cutoff, a cycle for the rest
  function pictures() {
    const cards = {}, n = (id) => (settings.has(id) || genericOf(id) ? normOf(id) : 0.5);
    const env = (p) => { const a = 0.05 + 0.25 * n(p + ".attack"), d = a + 0.05 + 0.25 * n(p + ".decay"), su = 0.9 - 0.8 * n(p + ".sustain"), r = Math.max(d, 1 - 0.3 * n(p + ".release"));
                         return [[0.04, 0.91, a, 0.11, d, su, r, su, 0.96, 0.91]]; };
    const cycle = (k) => [Array.from({ length: 33 }, (_, i) => [i / 32, 0.5 - 0.35 * Math.sin((i / 32) * 2 * Math.PI * k)]).flat()];
    // an LFO's one cycle by its Shape, as the panel's tile (Modulators.cpp: one cycle, the square its corners)
    const shapeCycle = (id) => {
      const s = textNow(id).toLowerCase();
      const f = /tri/.test(s) ? (t) => (t < 0.5 ? 4 * t - 1 : 3 - 4 * t) : /saw|ramp/.test(s) ? (t) => 2 * t - 1 : /square|pulse/.test(s) ? null : (t) => Math.sin(t * 2 * Math.PI);
      if (!f) return [[0, 0.15, 0.5, 0.15, 0.5, 0.85, 1, 0.85]];
      return [Array.from({ length: 33 }, (_, i) => [i / 32, 0.5 - 0.35 * f(i / 32)]).flat()];
    };
    for (const L of ["A", "B"]) {
      // an envelope card's picture opens its large picture on a click (opens: that picture's key)
      for (const [code, e] of Object.entries(ENVS)) {
        cards[`p${L}.${code}`] = { lines: env(`p${L}.${e.env}`), fill: true, opens: `p${L}.${code}.large` };
        cards[`p${L}.${code}.large`] = envPicture(`p${L}.${code}.large`, `p${L}.${e.env}`, e.name, `p${L}.${code}`);
      }
      // the tiles' modulators: an envelope's picture filled, as the panel's modulator card (Sources.cpp: envelopes only);
      // the step sequencer's steps as bars to draw on the card
      // an LFO at S&H or Smooth Random draws no line: no picture and no large view, as the synth's (Modulators.cpp drawsLevel)
      const randomLfo = (m) => /lfo/.test(m) && settings.has(`p${L}.${m}.shape`) && /^(S&H|Smooth Random)$/.test(valueOf(`p${L}.${m}.shape`).text);
      for (const m of modsShown(L))
        if ((/env|lfo/.test(m) || m === "step") && !randomLfo(m))
          cards[`p${L}.mod.${m}`] = m === "step" ? stepPicture(L) : { lines: /env/.test(m) ? env(`p${L}.${m}`) : shapeCycle(`p${L}.${m}.shape`), fill: /env/.test(m) };
      // an LFO's card opens its drawn shape's large picture
      for (const m of modsShown(L).filter((x) => /lfo/.test(x) && !randomLfo(x))) {
        const key = `p${L}.mod.${m}`, p = `p${L}.${m}`;
        cards[key].opens = key + ".large";
        cards[key + ".large"] = lfoPicture(key + ".large", p, MOD_NAMES[m] || m, key);
      }
    }
    for (const prefix of Object.keys(TYPES)) {
      const c = genericOf(prefix + ".p1"), cut = c ? normOf(c.id) : 0.5;
      if (FILTER_GRIP.includes(TYPES[prefix])) cards[prefix] = filterPicture(prefix);
      else if (TYPES[prefix] === "EQ") {
        // its handles, its large view and the gap: the page edits it in place where its bands lie apart as it draws it,
        // else a click opens the large view (LinkBridge's editable)
        cards[prefix] = Object.assign(eqPicture(prefix, false), { opens: prefix + ".large", gap: 8 });
        cards[prefix + ".large"] = eqPicture(prefix, true);
      }
      else if (TYPES[prefix] === "Sample") { cards[prefix] = { lines: cycle(3), fill: false, opens: prefix + ".large" }; cards[prefix + ".large"] = samplePicture(prefix + ".large", prefix); }
      else if (TYPES[prefix] === "Grain") { cards[prefix] = { lines: cycle(3), fill: false, opens: prefix + ".large" }; cards[prefix + ".large"] = grainPicture(prefix + ".large", prefix); }
      else cards[prefix] = kindOf(prefix) === "filter" ? { lines: [[0, 0.4, cut, 0.4, Math.min(1, cut + 0.3), 0.95]], fill: true } : { lines: cycle(1 + (prefix.length % 2)), fill: false };
    }
    // the Layer lane's cards (LinkBridge pictures: `layer`, the plan's values in pairs, its place and its units)
    // (picture 2, Voices', is gone: that card has none); Output's places and its dot as a handle (outputEditor)
    const LAYER_IDS = { 0: (L) => [`p${L}.mix.level`, `p${L}.mix.pan`], 1: (L) => [`p${L}.mix.keyLow`, `p${L}.mix.keyHigh`, `p${L}.mix.velLow`, `p${L}.mix.velHigh`],
                        3: () => ["pA.mix.keyLow", "pA.mix.keyHigh", "pB.mix.keyLow", "pB.mix.keyHigh", "part.mode", "part.velSplit"] };
    const choiceAt = (id) => { const s = settingOf(id); return s && s.choices ? Math.round(normOf(id) * (s.choices.length - 1)) : plainNow(id); };
    [["Output", 0], ["Range", 1], ["Layers", 3]].forEach(([name, picture]) => ["A", "B"].forEach((L, shows) => {
      const values = LAYER_IDS[picture](L).flatMap((id) => [Math.round(normOf(id) * 1000) / 1000, /mode$/.test(id) ? choiceAt(id) : plainNow(id)]);
      const layer = Object.assign({ picture, shows, values, says: name + " picture (stand-in)" }, picture === 0 ? { geometry: OUTPUT_GEOMETRY } : {});
      cards[`p${L}.layer.${name.toLowerCase()}`] = Object.assign({ lines: [], fill: false, layer }, picture === 0 ? { handles: outputHandles(L) } : {});
    }));
    // a Sample's recording in the columns the page shows it in: the span's and the whole's, apart from the cards
    const waves = {}, overviews = {};
    for (const [key, v] of Object.entries(sampleViews)) if (cards[key]) {
      waves[key] = Object.assign({ from: v.from, to: v.to }, peaksOver(v.from, v.to, v.columns));
      overviews[key] = peaksOver(0, 1, v.columns);
    }
    return { cards, waves, overviews };
  }

  /* ---- editable pictures (docs/design/screen.md, "Editable pictures"): the synth's half, played here --------
     A picture the player edits carries its handles in the topic pictures, each { name, x, y (0 to 1 of the picture's
     box, down), axes (x, y or xy: what a drag moves), kind (point, bend or bar), says (its words for the hint line) },
     and where they help label (a band's number), wheel (what the wheel does on it), w and base (a bar's width and the
     line it stands on); a large picture also rulers { x: [{ at, words, main }], y: [...] }, its name and the card it
     belongs to; a card's small picture opens (the key of the large one a click opens). The page maps nothing: a drag
     is the action picture.drag { key, handle, x, y, fine, phase: begin, move or end }, x and y where the handle is to
     go; double-click picture.reset { key, handle }; the wheel picture.wheel { key, handle, steps }; off the handles
     picture.add { key, x, y }; a head button picture.press { key, button, value }; a Sample's span shown picture.view
     { key, from, to, columns }, its peaks served in waves and overviews (bigpicture.js); its selection, a drag off the
     handles, picture.select { key, x, y, phase }. Here, as the synth
     would: a drag from its begin to its end is one undo step (undo, redo), Shift (fine) moves a tenth as far, an
     envelope's time scale is held while a drag is on and fitted again after it. Made-up drawings, not the synth's. */
  const ENVS = { amp: { env: "env1", name: "Amp Env" }, eg: { env: "env2", name: "Filter Env" } };
  const FILTER_GRIP = ["Ladder", "SVF", "Diode"];
  const FINE = 0.1;
  const plainNow = (id) => { const s = settingOf(id); return s ? plainOf(s, normOf(id)) : 0; };
  const textAt = (id) => { const s = settingOf(id); return s ? textOf(s, normOf(id)) : ""; };
  function setPlain(id, v) {
    const s = settingOf(id);
    if (!s || !isFinite(v)) return;
    const min = Number(s.min), max = Number(s.max);
    setNorm(id, max > min ? (v - min) / (max - min) : 0);
  }
  const toDefault = (id) => { if (absent(id)) return; values.delete(id); dirty.add(id); edited = true; };
  const LOG_SPAN = Math.log(1000); // 20 Hz to 20 kHz across a picture
  const hzX = (hz) => Math.log(Math.max(20, hz) / 20) / LOG_SPAN, xHz = (x) => 20 * Math.pow(1000, clamp(x));
  const signed = (v, unit) => (v > 0.0005 ? "+" : v < -0.0005 ? "\u2212" : "") + Math.abs(v).toFixed(1) + unit;

  // ---- an envelope's large picture: its stages at their real times in 80 % of the width, the sustain the rest before
  // the note-off line; three points (Attack; Decay and Sustain; Release) and a bend handle in each curve's middle
  const SUSTAIN_W = 0.2, STAGES_W = 1 - SUSTAIN_W, SEG = 24, CURVE_K = 4;
  const bent = (t, c) => (Math.abs(c) < 1e-3 ? t : (Math.exp(c * CURVE_K * t) - 1) / (Math.exp(c * CURVE_K) - 1));
  // the curve whose middle lies at share s of its way (the inverse of bent at 0.5), -1 to 1
  const curveFor = (s) => Math.max(-1, Math.min(1, (2 / CURVE_K) * Math.log(1 / Math.min(bent(0.5, -1), Math.max(bent(0.5, 1), s)) - 1)));
  const envOf = (p) => ({ a: plainNow(p + ".attack") / 1000, d: plainNow(p + ".decay") / 1000, s: plainNow(p + ".sustain"), r: plainNow(p + ".release") / 1000,
                          ac: plainNow(p + ".attackCurve"), dc: plainNow(p + ".decayCurve"), rc: plainNow(p + ".releaseCurve") });
  const envFrames = new Map(); // a large envelope's share of the width a second, held while a drag is on
  function frameOf(key, e) {
    if (!(edit && edit.key === key && envFrames.has(key))) envFrames.set(key, STAGES_W / Math.max(0.05, e.a + e.d + e.r));
    return envFrames.get(key);
  }
  function envLayout(e, k) { const xa = e.a * k, xd = xa + e.d * k, xo = xd + SUSTAIN_W; return { k, xa, xd, xo, xr: xo + e.r * k }; }
  // the level of each curve at t of its way, and its middle
  const attackAt = (e, t) => bent(t, e.ac), decayAt = (e, t) => 1 - (1 - e.s) * bent(t, e.dc), releaseAt = (e, t) => e.s * (1 - bent(t, e.rc));
  function rulerStep(x) { const p = Math.pow(10, Math.floor(Math.log10(x))); return [1, 2, 5, 10].map((m) => m * p).find((s) => s >= x - 1e-12); }
  const timeWords = (t) => (t < 1 ? +(t * 1000).toFixed(t < 0.01 ? 1 : 0) + " ms" : +t.toFixed(2) + " s");
  function envPicture(key, p, name, card) {
    const e = envOf(p), l = envLayout(e, frameOf(key, e)), pts = [0, 1];
    const seg = (x0, x1, lvl) => { for (let i = 1; i <= SEG; i++) pts.push(x0 + ((x1 - x0) * i) / SEG, 1 - lvl(i / SEG)); };
    seg(0, l.xa, (t) => attackAt(e, t));
    seg(l.xa, l.xd, (t) => decayAt(e, t));
    pts.push(l.xo, 1 - e.s);
    seg(l.xo, l.xr, (t) => releaseAt(e, t));
    const T = (id) => textAt(p + "." + id);
    const handles = [
      { name: "attack", x: l.xa, y: 0, axes: "x", kind: "point", says: "Attack " + T("attack") },
      { name: "decay", x: l.xd, y: 1 - e.s, axes: "xy", kind: "point", says: "Decay " + T("decay") + " \u00B7 Sustain " + T("sustain") },
      { name: "release", x: l.xr, y: 1, axes: "x", kind: "point", says: "Release " + T("release") },
      { name: "attackCurve", x: l.xa / 2, y: 1 - attackAt(e, 0.5), axes: "y", kind: "bend", says: "Attack curve " + T("attackCurve") },
      { name: "decayCurve", x: (l.xa + l.xd) / 2, y: 1 - decayAt(e, 0.5), axes: "y", kind: "bend", says: "Decay curve " + T("decayCurve") },
      { name: "releaseCurve", x: (l.xo + l.xr) / 2, y: 1 - releaseAt(e, 0.5), axes: "y", kind: "bend", says: "Release curve " + T("releaseCurve") },
    ];
    // the time ruler: a step of 1, 2 or 5 a power of ten, about eight across; the release's from the note-off line
    const step = rulerStep(1 / l.k / 8), x = [];
    for (let t = 0; t * l.k <= l.xd + 1e-9; t += step) x.push({ at: t * l.k, words: timeWords(t) });
    for (let t = step; l.xo + t * l.k <= 1 + 1e-9; t += step) x.push({ at: l.xo + t * l.k, words: "+" + timeWords(t) });
    x.push({ at: l.xo, words: "Note off", main: true });
    const y = [{ at: 0, words: "100 %" }, { at: 0.5, words: "50 %" }, { at: 1, words: "0", main: true }];
    return { name, card, lines: [pts], fill: true, handles, rulers: { x, y } };
  }
  function envEditor(key, p) {
    const now = () => { const e = envOf(p); return { e, l: envLayout(e, frameOf(key, e)) }; };
    const ids = ["attack", "decay", "sustain", "release", "attackCurve", "decayCurve", "releaseCurve"].map((s) => p + "." + s);
    const of = { attack: ["attack"], decay: ["decay", "sustain"], release: ["release"], attackCurve: ["attackCurve"], decayCurve: ["decayCurve"], releaseCurve: ["releaseCurve"] };
    return {
      ids, handles: () => envPicture(key, p, "", "").handles,
      move(name, at) {
        const { e, l } = now(), level = 1 - at.y;
        if (name === "attack") setPlain(p + ".attack", (1000 * at.x) / l.k);
        if (name === "decay") { setPlain(p + ".decay", (1000 * (at.x - l.xa)) / l.k); setPlain(p + ".sustain", 1 - at.y); }
        if (name === "release") setPlain(p + ".release", (1000 * (at.x - l.xo)) / l.k);
        if (name === "attackCurve") setPlain(p + ".attackCurve", curveFor(level));
        if (name === "decayCurve" && 1 - e.s > 0.02) setPlain(p + ".decayCurve", curveFor((1 - level) / (1 - e.s)));
        if (name === "releaseCurve" && e.s > 0.02) setPlain(p + ".releaseCurve", curveFor(1 - level / e.s));
      },
      reset: (name) => (of[name] || []).forEach((s) => toDefault(p + "." + s)),
    };
  }

  // ---- a filter's handle on its card's picture: at the curve's peak, sideways Cutoff, up and down Resonance
  const FILTER_BASE = 0.45, FILTER_PEAK = 0.35;
  function filterPicture(prefix) {
    const c = hzX(plainNow(prefix + ".p1")), r = clamp(plainNow(prefix + ".p2"));
    const bump = (t) => r * FILTER_PEAK * Math.exp(-Math.pow((t - c) / 0.06, 2));
    const yAt = (t) => Math.min(0.98, FILTER_BASE - bump(t) + (t > c ? 1.6 * (t - c) : 0));
    const line = Array.from({ length: 49 }, (_, i) => [i / 48, yAt(i / 48)]).flat();
    return { lines: [line], fill: true,
             handles: [{ name: "cutoff", x: c, y: FILTER_BASE - r * FILTER_PEAK, axes: "xy", kind: "point", says: "Cutoff " + textAt(prefix + ".p1") + " \u00B7 Resonance " + textAt(prefix + ".p2") }] };
  }
  function filterEditor(prefix) {
    return {
      ids: [prefix + ".p1", prefix + ".p2"], handles: () => filterPicture(prefix).handles,
      move(name, at) { setPlain(prefix + ".p1", xHz(at.x)); setPlain(prefix + ".p2", clamp((FILTER_BASE - at.y) / FILTER_PEAK)); },
      reset() { toDefault(prefix + ".p1"); toDefault(prefix + ".p2"); },
    };
  }

  // ---- the Layer lane's Output picture (PictureEdit.h outputPicture): its places, and its dot as the handle, sideways
  // the pan along its line, up and down the level by the bar's height from where it was
  const OUTPUT_GEOMETRY = { barX: 7 / 68, barW: 5 / 68, barTop: 5 / 70, barFoot: 65 / 70, panFrom: 19 / 68, panTo: 63 / 68, panY: 0.5 };
  const outputHandles = (L) => {
    const g = OUTPUT_GEOMETRY;
    return [{ name: "dot", x: g.panFrom + (g.panTo - g.panFrom) * normOf(`p${L}.mix.pan`), y: g.panY, axes: "xy", kind: "point", says: "Pan sideways, Level up and down" }];
  };
  function outputEditor(L) {
    const g = OUTPUT_GEOMETRY, pan = `p${L}.mix.pan`, level = `p${L}.mix.level`;
    return {
      ids: [pan, level], handles: () => outputHandles(L),
      begin(name, e) { e.startLevel = normOf(level); e.startY = e.place.y; },
      move(name, at, e) { setNorm(pan, clamp((at.x - g.panFrom) / (g.panTo - g.panFrom))); setNorm(level, clamp(e.startLevel + (e.startY - at.y) / (g.barFoot - g.barTop))); },
      reset() { toDefault(pan); toDefault(level); },
    };
  }

  // ---- the step sequencer's bars on its card: -100 % to +100 % about the middle line; a drag across bars draws
  const STEP_SPAN = 0.45;
  const stepCount = (L) => Math.max(1, Math.min(16, Math.round(plainNow(`p${L}.step.length`)) || 16));
  const stepWords = (v) => { const x = Math.round(v * 1000) / 10; return (Math.abs(x) < 5 ? x + 0 : Math.round(x)) + " %"; }; // PartParameters routingAmountText
  function stepPicture(L) {
    const count = stepCount(L), v = (i) => plainNow(`p${L}.step.s${i}`);
    // each step's level its own short line, the bar's top (no risers between: the bars are the steps)
    const lines = Array.from({ length: count }, (_, i) => { const y = 0.5 - STEP_SPAN * v(i + 1); return [i / count, y, (i + 1) / count, y]; });
    return { lines, fill: false,
             handles: Array.from({ length: count }, (_, i) => ({ name: "s" + (i + 1), x: (i + 0.5) / count, w: 1 / count, base: 0.5, y: 0.5 - STEP_SPAN * v(i + 1),
                                                                axes: "y", kind: "bar", says: `Step ${i + 1}: ${stepSays(L, v(i + 1))}` })) };
  }
  function stepEditor(L) {
    const id = (i) => `p${L}.step.s${i}`, valueAt = (y) => Math.max(-1, Math.min(1, (0.5 - y) / STEP_SPAN));
    return {
      ids: Array.from({ length: 16 }, (_, i) => id(i + 1)), handles: () => stepPicture(L).handles,
      // a bar set where the pointer is; the bars passed since the last one take the line between, so a quick stroke
      // leaves no gap; Shift (fine) moves the bar pressed alone
      move(name, at, d) {
        const i = Number(String(name).slice(1)), v = valueAt(at.y);
        if (!(i >= 1 && i <= stepCount(L))) return;
        const from = d && d.lastBar && !d.fine ? d.lastBar : null;
        if (from && from.i !== i) for (let j = from.i + Math.sign(i - from.i); j !== i; j += Math.sign(i - from.i)) setPlain(id(j), from.v + ((v - from.v) * (j - from.i)) / (i - from.i));
        setPlain(id(i), v);
        if (d) d.lastBar = { i, v };
      },
      reset: (name) => setPlain(id(Number(String(name).slice(1))), 0),
    };
  }

  // ---- the EQ's large picture: four numbered band points, sideways Freq, up and down Gain, the wheel Width
  const EQ_DB = 36; // +18 dB at the top, -18 at the foot
  const bandIds = (P, b) => ({ freq: `${P}.p${3 * b + 1}`, gain: `${P}.p${3 * b + 2}`, width: `${P}.p${3 * b + 3}`, type: `${P}.p${13 + b}` });
  const bandOf = (P, b) => { const id = bandIds(P, b); return { hz: plainNow(id.freq), db: plainNow(id.gain), q: plainNow(id.width), type: textAt(id.type) }; };
  const octavesOf = (q) => (2 / Math.LN2) * Math.asinh(1 / (2 * Math.max(0.1, q)));
  const GAINED = ["Bell", "Low shelf", "High shelf"];
  function bandDb(b, hz) {
    const o = Math.log2(hz / b.hz), w = octavesOf(b.q);
    switch (b.type) {
      case "Bell": return b.db * Math.exp(-(o * o) / (2 * Math.pow(w / 2, 2)));
      case "Low shelf": return b.db / (1 + Math.pow(hz / b.hz, 2));
      case "High shelf": return b.db / (1 + Math.pow(b.hz / hz, 2));
      case "Low cut": return -10 * Math.log10(1 + Math.pow(b.hz / hz, 4));
      case "High cut": return -10 * Math.log10(1 + Math.pow(hz / b.hz, 4));
      case "Notch": return -30 * Math.exp(-(o * o) / (2 * Math.pow(w / 4, 2)));
      default: return 0;
    }
  }
  const dbY = (db) => Math.max(0.01, Math.min(0.99, 0.5 - db / EQ_DB));
  function eqPicture(P, large) {
    const bands = [0, 1, 2, 3].map((b) => bandOf(P, b)), total = (hz) => bands.reduce((s, b) => s + bandDb(b, hz), 0);
    const line = Array.from({ length: 97 }, (_, i) => [i / 96, dbY(total(xHz(i / 96)))]).flat();
    const handles = bands.map((b, i) => {
      const gained = GAINED.includes(b.type), id = bandIds(P, i);
      return { name: "band" + (i + 1), label: String(i + 1), x: hzX(b.hz), y: gained ? dbY(b.db) : dbY(total(b.hz)), axes: gained ? "xy" : "x", kind: "point", wheel: "Width",
               says: `Band ${i + 1} \u00B7 ${b.type} ${textAt(id.freq)}` + (gained ? " " + signed(b.db, " dB") : "") + ` \u00B7 Width ${b.q.toFixed(2)}` };
    });
    if (!large) return { lines: [line], fill: false, handles };
    const hzWords = { 100: "100", 1000: "1k", 10000: "10k" };
    const x = [50, 100, 200, 500, 1000, 2000, 5000, 10000].map((hz) => ({ at: hzX(hz), words: hzWords[hz] || "" }));
    const y = [12, 6, 0, -6, -12].map((db) => ({ at: dbY(db), words: db === 0 ? "0 dB" : (db > 0 ? "+" : "\u2212") + Math.abs(db), main: db === 0 }));
    return { name: nameOf(P), card: P, lines: [line], fill: false, handles, rulers: { x, y } };
  }
  function eqEditor(P) {
    const band = (name) => Number(String(name).replace("band", "")) - 1;
    return {
      ids: Array.from({ length: 16 }, (_, i) => `${P}.p${i + 1}`), handles: () => eqPicture(P, true).handles,
      move(name, at) {
        const b = band(name), id = bandIds(P, b);
        if (!(b >= 0 && b < 4)) return;
        setPlain(id.freq, xHz(at.x));
        if (GAINED.includes(bandOf(P, b).type)) setPlain(id.gain, (0.5 - at.y) * EQ_DB);
      },
      // a band's gain back to 0 dB at its own frequency; a cut its frequency back
      reset(name) { const b = band(name), id = bandIds(P, b); if (GAINED.includes(bandOf(P, b).type)) setPlain(id.gain, 0); else toDefault(id.freq); },
      // a notch up narrows the band (a higher Q)
      wheel(name, steps) { const id = bandIds(P, band(name)); setPlain(id.width, plainNow(id.width) * Math.pow(1.15, steps)); },
    };
  }

  // ---- a drawn LFO's large picture: its points and bends on a grid (1 to 16, 8 at first, kept with the sound), the
  // starting shapes, Steps (a drag across the grid's cells draws steps); any edit sets Shape to Drawn
  const LFO_MOST = 17, LFO_BEND = 8, LFO_BENT_LEAST = 0.02;
  const lfoGrids = {}, lfoSteps = new Set(); // the grids by the LFO's ids' start; the large pictures in Steps
  let lfoSeed = 1;
  const share = (t, b) => (Math.abs(b) < 1e-3 ? t : (Math.exp(b * LFO_BEND * t) - 1) / (Math.exp(b * LFO_BEND) - 1));
  const bendFor = (s) => { s = Math.min(0.98, Math.max(0.02, s)); let lo = -1, hi = 1; for (let i = 0; i < 40; i++) { const m = (lo + hi) / 2; if (share(0.5, m) > s) lo = m; else hi = m; } return (lo + hi) / 2; };
  const gridOf = (p) => lfoGrids[p] || 8;
  const isDrawn = (p) => textAt(p + ".shape") === "Drawn";
  function drawnNow(p) {
    const n = Math.max(2, Math.min(LFO_MOST, Math.round(plainNow(p + ".points")))), d = { x: [], level: [], bend: [], step: [] };
    for (let i = 1; i <= n; i++) {
      d.x.push(plainNow(`${p}.point${i}X`)); d.level.push(plainNow(`${p}.point${i}Level`));
      if (i < n) { d.bend.push(plainNow(`${p}.line${i}Bend`)); d.step.push(plainNow(`${p}.line${i}Step`) >= 0.5); }
    }
    d.x[0] = 0; d.x[n - 1] = 1;
    return d;
  }
  function writeDrawn(p, d) {
    setPlain(p + ".shape", 8);
    setPlain(p + ".points", d.x.length);
    for (let i = 1; i <= LFO_MOST; i++) {
      const used = i <= d.x.length, line = i < d.x.length;
      setPlain(`${p}.point${i}X`, used ? d.x[i - 1] : 1); setPlain(`${p}.point${i}Level`, used ? d.level[i - 1] : 0.5);
      if (i < LFO_MOST) { setPlain(`${p}.line${i}Bend`, line ? d.bend[i - 1] : 0); setPlain(`${p}.line${i}Step`, line && d.step[i - 1] ? 1 : 0); }
    }
  }
  const lineAt = (d, x) => { let i = 0; while (i + 2 < d.x.length && d.x[i + 1] <= x) i++; return i; };
  const levelAt = (d, x) => { const i = lineAt(d, x), w = d.x[i + 1] - d.x[i]; return d.step[i] ? d.level[i] : d.level[i] + (d.level[i + 1] - d.level[i]) * share(w > 0 ? (x - d.x[i]) / w : 0, d.bend[i]); };
  function addPoint(d, x, level) {
    if (d.x.length >= LFO_MOST || x <= 0 || x >= 1) return false;
    const i = lineAt(d, x);
    d.x.splice(i + 1, 0, x); d.level.splice(i + 1, 0, clamp(level)); d.bend.splice(i + 1, 0, d.bend[i]); d.step.splice(i + 1, 0, d.step[i]);
    return true;
  }
  function stepCell(d, grid, cell, level) {
    // made-up: the cell's ends made points, the ones inside it gone, the cell a step at the level
    const a = cell / grid, b = (cell + 1) / grid, near = (x) => d.x.findIndex((v) => Math.abs(v - x) < 1e-4);
    for (const x of [a, b]) if (near(x) < 0) addPoint(d, x, levelAt(d, x));
    for (let i = d.x.length - 2; i > 0; i--) if (d.x[i] > a + 1e-4 && d.x[i] < b - 1e-4) { d.x.splice(i, 1); d.level.splice(i, 1); d.bend.splice(i, 1); d.step.splice(i, 1); }
    const i = near(a);
    if (i < 0 || d.x.length > LFO_MOST) return;
    d.level[i] = clamp(level); d.step[i] = true; d.bend[i] = 0;
  }
  function startingShape(name) {
    const S = Math.SQRT1_2, f = bendFor(S), s = bendFor(1 - S);
    if (name === "sine") return { x: [0, 0.25, 0.5, 0.75, 1], level: [0.5, 1, 0.5, 0, 0.5], bend: [f, s, f, s], step: [false, false, false, false] };
    if (name === "saw") return { x: [0, 1], level: [0, 1], bend: [0], step: [false] };
    if (name === "square") return { x: [0, 0.5, 1], level: [1, 0, 0], bend: [0, 0], step: [true, true] };
    if (name === "random") {
      let r = (lfoSeed++ * 2654435761) >>> 0 || 1;
      const lv = Array.from({ length: 16 }, () => { r ^= r << 13; r >>>= 0; r ^= r >>> 17; r ^= r << 5; r >>>= 0; return (r >>> 8) / 16777216; });
      return { x: lv.map((_, i) => i / 16).concat([1]), level: lv.concat([lv[0]]), bend: lv.map(() => 0), step: lv.map(() => true) };
    }
    return { x: [0, 0.25, 0.75, 1], level: [0.5, 1, 0, 0.5], bend: [0, 0, 0], step: [false, false, false] };
  }
  const LFO_STARTS = [["sine", "Sine"], ["triangle", "Triangle"], ["saw", "Saw"], ["square", "Square"], ["random", "Random steps"]];
  const pct = (v) => { const p = Math.round(v * 100); return (p > 0 ? "+" : p < 0 ? "\u2212" : "") + Math.abs(p) + " %"; };
  function lfoPicture(key, p, name, card) {
    const grid = gridOf(p), drawn = isDrawn(p), steps = lfoSteps.has(key), d = drawnNow(p), handles = [];
    const line = [];
    if (drawn) for (let i = 0; i + 1 < d.x.length; i++) {
      if (!i) line.push(d.x[0], 1 - d.level[0]);
      if (d.step[i]) { line.push(d.x[i + 1], 1 - d.level[i], d.x[i + 1], 1 - d.level[i + 1]); continue; }
      for (let k = 1; k <= 16; k++) line.push(d.x[i] + ((d.x[i + 1] - d.x[i]) * k) / 16, 1 - (d.level[i] + (d.level[i + 1] - d.level[i]) * share(k / 16, d.bend[i])));
    }
    if (drawn && steps)
      for (let c = 0; c < grid; c++) { const v = levelAt(d, (c + 0.5) / grid); handles.push({ name: "c" + (c + 1), x: (c + 0.5) / grid, y: 1 - v, w: 1 / grid, base: 0.5, axes: "y", kind: "bar", says: `Step ${c + 1} of ${grid}: ${pct(2 * v - 1)}` }); }
    else if (drawn) {
      d.x.forEach((x, i) => handles.push({ name: "p" + (i + 1), x, y: 1 - d.level[i], axes: i && i < d.x.length - 1 ? "xy" : "y", kind: "point",
                                           says: `Point ${i + 1}: step ${+(x * grid).toFixed(1)} of ${grid}, ${pct(2 * d.level[i] - 1)}` }));
      d.bend.forEach((b, i) => { if (!d.step[i] && Math.abs(d.level[i + 1] - d.level[i]) >= LFO_BENT_LEAST)
        handles.push({ name: "l" + (i + 1), x: (d.x[i] + d.x[i + 1]) / 2, y: 1 - (d.level[i] + (d.level[i + 1] - d.level[i]) * share(0.5, b)), axes: "y", kind: "bend", says: `Line ${i + 1} curve ${b.toFixed(2)}` }); });
    }
    const buttons = LFO_STARTS.map(([n, w]) => ({ name: n, words: w, kind: "press", says: w + ": the shape drawn from it, Shape to Drawn" }))
      .concat([{ name: "steps", words: "Steps", kind: "toggle", on: steps, says: "Steps: " + (steps ? "on \u00B7 click: off" : "off \u00B7 click: on") },
               { name: "grid", words: "Grid", kind: "count", value: grid, low: 1, high: 16, says: `Grid: ${grid} steps a cycle \u00B7 Alt: off the grid` }]);
    const x = Array.from({ length: grid + 1 }, (_, i) => ({ at: i / grid, words: String(i), main: !i || i === grid }));
    const out = { name, card, lines: drawn ? [line] : [], fill: false, handles, buttons, rulers: { x, y: [{ at: 0, words: "+1" }, { at: 0.5, words: "0", main: true }, { at: 1, words: "\u22121" }] } };
    if (!steps) out.adds = true;
    if (!drawn) out.words = "Not drawn: pick a starting shape above, or double-click to add a point";
    return out;
  }
  function lfoEditor(key, p) {
    const ids = [p + ".shape", p + ".points"];
    for (let i = 1; i <= LFO_MOST; i++) ids.push(`${p}.point${i}X`, `${p}.point${i}Level`, `${p}.line${i}Bend`, `${p}.line${i}Step`);
    return {
      ids, handles: () => lfoPicture(key, p, "", "").handles,
      move(name, at, e) {
        const d = drawnNow(p), grid = gridOf(p), level = clamp(1 - at.y), n = Number(String(name).slice(1));
        if (name[0] === "p") {
          const i = n - 1, x = e && e.free ? clamp(at.x) : Math.round(clamp(at.x) * grid) / grid;
          d.level[i] = level;
          if (i > 0 && i < d.x.length - 1) d.x[i] = Math.min(d.x[i + 1], Math.max(d.x[i - 1], x));
        } else if (name[0] === "l" && Math.abs(d.level[n] - d.level[n - 1]) > 1e-3) { d.bend[n - 1] = bendFor((level - d.level[n - 1]) / (d.level[n] - d.level[n - 1])); d.step[n - 1] = false; }
        else if (name[0] === "c") {
          const from = e && e.lastBar && !e.fine ? e.lastBar : null;
          if (from && from.i !== n) for (let j = from.i + Math.sign(n - from.i); j !== n; j += Math.sign(n - from.i)) stepCell(d, grid, j - 1, from.v + ((level - from.v) * (j - from.i)) / (n - from.i));
          stepCell(d, grid, n - 1, level);
          if (e) e.lastBar = { i: n, v: level };
        }
        writeDrawn(p, d);
      },
      reset(name) {
        const d = drawnNow(p), n = Number(String(name).slice(1));
        if (name[0] === "p") { if (n <= 1 || n >= d.x.length) return; d.x.splice(n - 1, 1); d.level.splice(n - 1, 1); d.bend.splice(n - 1, 1); d.step.splice(n - 1, 1); }
        else if (name[0] === "l") d.bend[n - 1] = 0;
        else if (name[0] === "c") stepCell(d, gridOf(p), n - 1, 0.5);
        writeDrawn(p, d);
      },
      add(x, y, free) {
        if (lfoSteps.has(key)) return false;
        const d = isDrawn(p) ? drawnNow(p) : startingShape("triangle");
        if (!addPoint(d, free ? clamp(x) : Math.round(clamp(x) * gridOf(p)) / gridOf(p), 1 - y)) return false;
        writeDrawn(p, d);
        return true;
      },
      press(button, value) {
        if (LFO_STARTS.some(([n]) => n === button)) { writeDrawn(p, startingShape(button)); return "edit"; }
        if (button === "steps") { if (!lfoSteps.delete(key)) lfoSteps.add(key); return "view"; }
        if (button === "grid") { lfoGrids[p] = Math.max(1, Math.min(16, value === undefined || value === "" ? (gridOf(p) % 16) + 1 : Math.round(Number(value)) || 8)); return "view"; }
        return "";
      },
    };
  }

  // ---- a Sample's large picture: a made-up recording (two seconds of a fading tone), the flags Start and End on top,
  // Loop Start and Loop End below while Loop is on, the crossfade's handle; the span shown the page's (picture.view)
  const REC_RATE = 48000, REC_FRAMES = 96000, REC_LEAST = 32, REC_SNAP = 64;
  const recording = Float32Array.from({ length: REC_FRAMES }, (_, f) => Math.sin((2 * Math.PI * 220 * f) / REC_RATE) * Math.exp(-f / 50000) * (0.7 + 0.3 * Math.sin(f / 900)));
  const sampleViews = {}; // key -> { from, to, columns }
  const snapOff = new Set();
  // a Sample's selection (0 to 1 of the recording) and the span asked of the page (Zoom to selection), numbered
  const sampleChosen = {}, sampleAsk = {};
  let askCount = 0;
  const LEAST_SELECTION_COLUMNS = 2;
  const peaksKept = new Map(); // the last few worked out, by span and columns (the topic is read every tick here)
  function peaksOver(from, to, columns) {
    const k = from + " " + to + " " + columns;
    if (!peaksKept.has(k)) { if (peaksKept.size > 8) peaksKept.clear(); peaksKept.set(k, peaksWorked(from, to, columns)); }
    return peaksKept.get(k);
  }
  function peaksWorked(from, to, columns) {
    const low = [], high = [];
    for (let c = 0; c < columns; c++) {
      const a = Math.floor((from + ((to - from) * c) / columns) * REC_FRAMES), b = Math.max(a + 1, Math.ceil((from + ((to - from) * (c + 1)) / columns) * REC_FRAMES));
      let lo = 1, hi = -1;
      for (let f = a; f < Math.min(b, REC_FRAMES); f++) { lo = Math.min(lo, recording[f]); hi = Math.max(hi, recording[f]); }
      low.push(+lo.toFixed(3)); high.push(+hi.toFixed(3));
    }
    return { low, high };
  }
  function zeroNear(place, within) {
    const f0 = Math.round(place * REC_FRAMES);
    for (let d = 0; d <= within; d++) for (const f of [f0 - d, f0 + d]) if (f >= 0 && f + 1 < REC_FRAMES && (recording[f] < 0) !== (recording[f + 1] < 0)) return f / REC_FRAMES;
    return place;
  }
  const SAMPLE_FLAGS = [["start", "Start", "p2"], ["end", "End", "end"], ["loopstart", "Loop Start", "p4"], ["loopend", "Loop End", "p5"]];
  function samplePicture(key, P) {
    const v = sampleViews[key] || { from: 0, to: 1 }, span = Math.max(1e-9, v.to - v.from), across = (s) => (s - v.from) / span;
    const loop = textAt(P + ".p3") === "On" || plainNow(P + ".p3") >= 0.5, handles = [];
    const snap = !snapOff.has(key);
    // the selection's buttons, dim without one (PictureEdit.cpp largeOf); the made-up recording loops as a factory one
    const sel = sampleViews[key] ? sampleChosen[key] : null, none = !sel || !(sel.to > sel.from);
    const first = "drag across the wave to select a piece first", ends = snap ? ", each on the zero crossing nearest" : "";
    const out = { name: nameOf(P), card: P, lines: [], fill: false, handles, zoom: { least: REC_LEAST / REC_FRAMES, notch: 0.8, scroll: 0.125, seconds: REC_FRAMES / REC_RATE },
                  buttons: [{ name: "snap", words: "Snap to zero", kind: "toggle", on: snap, says: "Snap to zero: " + (snap ? "on \u00B7 Alt: off \u00B7 click: off" : "off \u00B7 click: on") },
                            { name: "setStartEnd", words: "Set start and end", kind: "press", dim: none, says: "Set start and end \u00B7 " + (none ? first : "click: Start and End to the selection's ends" + ends) },
                            { name: "setLoop", words: "Set loop", kind: "press", dim: none, says: "Set loop \u00B7 " + (none ? first : "click: Loop Start and Loop End to the selection's ends" + ends + "; Loop turns on") },
                            { name: "zoomToSelection", words: "Zoom to selection", kind: "press", dim: none, says: "Zoom to selection \u00B7 " + (none ? first : "click: the view to the selection") }],
                  rulers: { x: [], y: [{ at: 0.5, words: "", main: true }] } };
    for (const b of out.buttons) if (!b.dim) delete b.dim;
    if (!sampleViews[key]) return out;
    out.selects = true;
    if (sel) {
      const t = (s) => (s * REC_FRAMES / REC_RATE).toFixed(s * REC_FRAMES / REC_RATE < 10 ? 2 : 1) + " s";
      out.selection = { from: +across(sel.from).toFixed(3), to: +across(sel.to).toFixed(3), words: "Selection " + t(sel.from) + " to " + t(sel.to) + " \u00B7 " + t(sel.to - sel.from) };
    }
    if (sampleAsk[key]) out.zoom.ask = sampleAsk[key];
    if (loop) {
      // the loop's band first, the flags' tags over its ends (PictureEdit.cpp): the part of it in the span shown
      const a = plainNow(P + ".p4"), b = plainNow(P + ".p5"), x0 = clamp(across(a)), x1 = clamp(across(b)), secs = (s) => (s * REC_FRAMES / REC_RATE).toFixed(2) + " s";
      if (x1 > x0) handles.push({ name: "loop", x: (x0 + x1) / 2, w: x1 - x0, y: 1, axes: "x", kind: "band", says: "Loop Start " + textAt(P + ".p4") + " \u00B7 Loop End " + textAt(P + ".p5") + " \u00B7 " + secs(b - a) + " long" });
    }
    SAMPLE_FLAGS.forEach(([name, words, f], i) => {
      if (i >= 2 && !loop) return;
      const s = plainNow(P + "." + f), x = across(s);
      if (x >= 0 && x <= 1) handles.push({ name, label: words, x, y: i < 2 ? 0 : 1, side: i % 2 ? "left" : "right", axes: "x", kind: "flag", says: words + " " + textAt(P + "." + f) + " \u00B7 " + (s * REC_FRAMES / REC_RATE).toFixed(2) + " s" });
    });
    if (loop) {
      const a = plainNow(P + ".p4"), b = plainNow(P + ".p5"), x = across(b - 0.5 * (b - a) * plainNow(P + ".p6"));
      if (x >= 0 && x <= 1) handles.push({ name: "fade", x, y: 0.75, axes: "x", kind: "point", says: "Loop Fade " + textAt(P + ".p6") });
      out.spans = [[Math.max(0, across(a)), Math.min(1, across(b))]];
    }
    const secs = REC_FRAMES / REC_RATE, step = rulerStep((span * secs) / 8);
    for (let t = Math.ceil((v.from * secs) / step) * step; t <= v.to * secs + 1e-9; t += step) out.rulers.x.push({ at: across(t / secs), words: timeWords(t) });
    return out;
  }
  function sampleEditor(key, P) {
    const ids = ["p2", "end", "p3", "p4", "p5", "p6"].map((f) => P + "." + f);
    const snapNear = (place) => {
      const v = sampleViews[key] || { from: 0, to: 1, columns: 1 };
      return snapOff.has(key) ? place : zeroNear(place, Math.max(REC_SNAP, Math.ceil((8 * (v.to - v.from) * REC_FRAMES) / Math.max(1, v.columns))));
    };
    return {
      ids, handles: () => samplePicture(key, P).handles,
      // a drag's start: the loop's ends at the press, for its band
      begin(name, e) { if (name === "loop") e.band = { x: e.place.x, from: plainNow(P + ".p4"), to: plainNow(P + ".p5") }; },
      move(name, at, e) {
        const v = sampleViews[key] || { from: 0, to: 1, columns: 1 }, place = clamp(v.from + (v.to - v.from) * clamp(at.x));
        if (name === "loop" && e && e.band) {
          // the loop moved whole by the way dragged, its length kept, its start on the zero crossing nearest with Snap
          const length = e.band.to - e.band.from, within = Math.max(REC_SNAP, Math.ceil((8 * (v.to - v.from) * REC_FRAMES) / Math.max(1, v.columns)));
          let start = Math.min(1 - length, Math.max(0, e.band.from + (v.to - v.from) * (at.x - e.band.x)));
          if (!snapOff.has(key) && !e.free) start = Math.min(1 - length, Math.max(0, zeroNear(start, within)));
          setPlain(P + ".p4", start); setPlain(P + ".p5", start + length);
          return;
        }
        if (name === "fade") { const a = plainNow(P + ".p4"), b = plainNow(P + ".p5"); setPlain(P + ".p6", b > a ? clamp((b - place) / (0.5 * (b - a))) : 0); return; }
        const within = Math.max(REC_SNAP, Math.ceil((8 * (v.to - v.from) * REC_FRAMES) / Math.max(1, v.columns)));
        const s = !snapOff.has(key) && !(e && e.free) ? zeroNear(place, within) : place, least = 2 / REC_FRAMES, loop = REC_SNAP / REC_FRAMES;
        const put = (f, lo, hi) => setPlain(P + "." + f, Math.min(Math.max(lo, hi), Math.max(lo, s)));
        if (name === "start") put("p2", 0, plainNow(P + ".end") - least);
        if (name === "end") put("end", Math.min(1, plainNow(P + ".p2") + least), 1);
        if (name === "loopstart") put("p4", 0, plainNow(P + ".p5") - loop);
        if (name === "loopend") put("p5", Math.min(1, plainNow(P + ".p4") + loop), 1);
      },
      reset(name) { if (name === "loop") { toDefault(P + ".p4"); toDefault(P + ".p5"); return; } const f = (SAMPLE_FLAGS.find(([n]) => n === name) || [])[2] || (name === "fade" ? "p6" : ""); if (f) toDefault(P + "." + f); },
      press(button) {
        if (button === "snap") { if (!snapOff.delete(key)) snapOff.add(key); return "view"; }
        if (!["setStartEnd", "setLoop", "zoomToSelection"].includes(button)) return "";
        const sel = sampleChosen[key];
        if (!sel || !(sel.to > sel.from)) return "dim";
        if (button === "zoomToSelection") {
          const v = sampleViews[key] || { columns: 1 };
          sampleViews[key] = { from: sel.from, to: sel.to, columns: v.columns };
          sampleAsk[key] = [sel.from, sel.to, ++askCount];
          return "view";
        }
        // each end on the zero crossing nearest with Snap; Start before End, the loop at least the shortest
        const a = snapNear(sel.from), b = snapNear(sel.to);
        if (button === "setStartEnd") { const lo = Math.min(a, 1 - 2 / REC_FRAMES); setPlain(P + ".p2", lo); setPlain(P + ".end", Math.max(b, lo + 2 / REC_FRAMES)); }
        else { const lo = Math.min(a, 1 - REC_SNAP / REC_FRAMES); setPlain(P + ".p4", lo); setPlain(P + ".p5", Math.max(b, lo + REC_SNAP / REC_FRAMES)); setPlain(P + ".p3", 1); }
        return "edit";
      },
      // a drag off the handles: begin at x (0 to 1 of the box; off it the selection goes), move, end (a click: none)
      select(phase, x, y) {
        const v = sampleViews[key];
        if (phase === "clear" || !v) { delete sampleChosen[key]; return; }
        const place = clamp(v.from + (v.to - v.from) * clamp(x));
        if (phase === "begin") {
          if (x < 0 || x > 1 || y < 0 || y > 1) delete sampleChosen[key];
          else sampleChosen[key] = { anchor: place, from: place, to: place, dragging: true };
          return;
        }
        const sel = sampleChosen[key];
        if (!sel || !sel.dragging) return "no selection drag on " + key;
        sel.from = Math.min(sel.anchor, place); sel.to = Math.max(sel.anchor, place);
        if (phase === "end") { sel.dragging = false; if (((sel.to - sel.from) / (v.to - v.from)) * v.columns <= LEAST_SELECTION_COLUMNS) delete sampleChosen[key]; }
      },
    };
  }

  // ---- a Grain's large picture: the same made-up recording, its flags Position at the top and the grain's end at the
  // foot (Size, in ms of the recording's GRAIN_SECONDS a grain at C4 takes through it all), no Snap (PictureEdit.cpp)
  const GRAIN_SECONDS = REC_FRAMES / REC_RATE;
  function grainPicture(key, P) {
    const v = sampleViews[key] || { from: 0, to: 1 }, span = Math.max(1e-9, v.to - v.from), across = (s) => (s - v.from) / span, handles = [];
    const out = { name: nameOf(P), card: P, lines: [], fill: false, handles, zoom: { least: REC_LEAST / REC_FRAMES, notch: 0.8, scroll: 0.125, seconds: GRAIN_SECONDS },
                  rulers: { x: [], y: [{ at: 0.5, words: "", main: true }] } };
    if (!sampleViews[key]) return out;
    const position = plainNow(P + ".p2"), end = position + plainNow(P + ".p4") / 1000 / GRAIN_SECONDS;
    if (across(position) >= 0 && across(position) <= 1)
      handles.push({ name: "position", label: "Position", x: across(position), y: 0, side: "right", axes: "x", kind: "flag", says: "Position " + textAt(P + ".p2") + " \u00B7 " + (position * GRAIN_SECONDS).toFixed(2) + " s" });
    if (across(end) >= 0 && across(end) <= 1)
      handles.push({ name: "size", label: "Size", x: across(end), y: 1, side: "left", axes: "x", kind: "flag", says: "Size " + textAt(P + ".p4") });
    const step = rulerStep((span * GRAIN_SECONDS) / 8);
    for (let t = Math.ceil((v.from * GRAIN_SECONDS) / step) * step; t <= v.to * GRAIN_SECONDS + 1e-9; t += step) out.rulers.x.push({ at: across(t / GRAIN_SECONDS), words: timeWords(t) });
    return out;
  }
  function grainEditor(key, P) {
    return {
      ids: [P + ".p2", P + ".p4"], handles: () => grainPicture(key, P).handles,
      move(name, at) {
        const v = sampleViews[key] || { from: 0, to: 1 }, place = clamp(v.from + (v.to - v.from) * clamp(at.x));
        if (name === "position") setPlain(P + ".p2", place);
        if (name === "size") setPlain(P + ".p4", (place - plainNow(P + ".p2")) * GRAIN_SECONDS * 1000);
      },
      reset(name) { toDefault(P + (name === "position" ? ".p2" : ".p4")); },
    };
  }

  // the picture a key names, and what dragging it does; null where it takes no editing
  function editorOf(key) {
    let m;
    if ((m = /^p([AB])\.mod\.((?:g)?lfo\d)\.large$/.exec(key)) && modsShown(m[1]).includes(m[2])) return lfoEditor(key, `p${m[1]}.${m[2]}`);
    if ((m = /^(p[AB]\.g\d)\.large$/.exec(key)) && TYPES[m[1]] === "Sample") return sampleEditor(key, m[1]);
    if ((m = /^(p[AB]\.g\d)\.large$/.exec(key)) && TYPES[m[1]] === "Grain") return grainEditor(key, m[1]);
    if ((m = /^p([AB])\.(amp|eg)\.large$/.exec(key))) return envEditor(key, `p${m[1]}.${ENVS[m[2]].env}`);
    if ((m = /^p([AB])\.mod\.step$/.exec(key)) && modsShown(m[1]).includes("step")) return stepEditor(m[1]);
    if ((m = /^((?:p[AB]\.)?[if]\d)\.large$/.exec(key)) && TYPES[m[1]] === "EQ") return eqEditor(m[1]);
    // the EQ's card picture while it is edited in place (eqPicture: its bands far enough apart)
    if (/^(?:p[AB]\.)?[if]\d$/.test(key) && TYPES[key] === "EQ") return eqEditor(key);
    if (/^p[AB]\.p\d$/.test(key) && FILTER_GRIP.includes(TYPES[key])) return filterEditor(key);
    if ((m = /^p([AB])\.layer\.output$/.exec(key))) return outputEditor(m[1]);
    return null;
  }
  // the undo steps of the pictures' drags (the synth's own undo holds every edit; here only these)
  const doneSteps = [], future = [];
  const snapshot = (ids) => new Map(ids.map((id) => [id, values.has(id) ? values.get(id) : undefined]));
  function commit(before, what, merge) {
    const after = snapshot([...before.keys()]);
    if ([...before].every(([id, v]) => after.get(id) === v)) return false;
    const top = doneSteps[doneSteps.length - 1];
    if (merge && top && top.what === what && performance.now() - top.at < 600) { top.after = after; top.at = performance.now(); return true; }
    doneSteps.push({ before, after, what, at: performance.now() });
    future.length = 0;
    return true;
  }
  function restore(map) { for (const [id, v] of map) { if (v === undefined) values.delete(id); else values.set(id, v); dirty.add(id); } edited = true; }
  let edit = null; // the drag on now: { key, ed, handle, kind, place, last, before, fine, lastBar }
  const PICTURE_ACTIONS = {
    "picture.drag": (a) => {
      const key = String(a.key || ""), ed = editorOf(key), x = Number(a.x), y = Number(a.y), fine = !!a.fine;
      if (!ed) return { ok: false, error: "no picture to edit: " + key };
      if (!isFinite(x) || !isFinite(y)) return { ok: false, error: "x and y: 0 to 1 of the picture" };
      if (a.phase === "begin") {
        const h = ed.handles().find((k) => k.name === a.handle);
        if (!h) return { ok: false, error: "no handle " + a.handle + " on " + key };
        if (ed.select) ed.select("clear"); // a flag taken lets a Sample's selection go
        edit = { key, ed, handle: h.name, kind: h.kind, place: { x: h.x, y: h.y }, last: { x, y }, before: snapshot(ed.ids), fine, free: !!a.free };
        if (ed.begin) ed.begin(h.name, edit);
        // a bar takes the press where it is; a point moves only as the pointer does
        if (h.kind === "bar") { edit.place = { x, y }; ed.move(h.name, edit.place, edit); }
        return { ok: true };
      }
      if (!edit || edit.key !== key) return { ok: false, error: "no drag on " + key };
      if (a.phase !== "move" && a.phase !== "end") return { ok: false, error: "phase: begin, move or end" };
      const by = fine ? FINE : 1;
      edit.place = { x: edit.place.x + (x - edit.last.x) * by, y: edit.place.y + (y - edit.last.y) * by };
      edit.last = { x, y };
      edit.free = !!a.free;
      if (fine !== edit.fine) { edit.fine = fine; edit.lastBar = null; }
      // across the bars the pointer's own bar, unless fine
      if (edit.kind === "bar" && !fine) { edit.place = { x, y }; ed.move(String(a.handle || edit.handle), edit.place, edit); }
      else ed.move(edit.handle, edit.place, edit);
      if (a.phase === "end") { commit(edit.before, key + "." + edit.handle); edit = null; envFrames.delete(key); }
      return { ok: true };
    },
    "picture.reset": (a) => {
      const key = String(a.key || ""), ed = editorOf(key);
      if (!ed || !ed.handles().some((h) => h.name === a.handle)) return { ok: false, error: "no handle " + a.handle + " on " + key };
      const before = snapshot(ed.ids);
      ed.reset(a.handle);
      commit(before, key + "." + a.handle + " default");
      return { ok: true };
    },
    "picture.wheel": (a) => {
      const key = String(a.key || ""), ed = editorOf(key), steps = Number(a.steps) || 0;
      if (!ed || !ed.wheel || !ed.handles().some((h) => h.name === a.handle && h.wheel)) return { ok: false, error: "no wheel on " + a.handle + " of " + key };
      const before = snapshot(ed.ids);
      ed.wheel(a.handle, steps);
      commit(before, key + "." + a.handle + " wheel", true); // a turn of several notches one undo step
      return { ok: true };
    },
    // a double-click off the handles: the drawn LFO's point added there
    "picture.add": (a) => {
      const key = String(a.key || ""), ed = editorOf(key), x = Number(a.x), y = Number(a.y);
      if (!ed || !ed.add) return { ok: false, error: "no point to add on " + key };
      const before = snapshot(ed.ids);
      if (!(isFinite(x) && isFinite(y) && ed.add(x, y, !!a.free))) return { ok: false, error: "Not on the first or the last point's place" };
      commit(before, key + " add");
      return { ok: true };
    },
    // a large picture's head button: a starting shape (one undo step), a toggle, a count to `value`
    "picture.press": (a) => {
      const key = String(a.key || ""), ed = editorOf(key);
      if (!ed || !ed.press) return { ok: false, error: "no button " + a.button + " on " + key };
      const before = snapshot(ed.ids), did = ed.press(String(a.button || ""), a.value);
      if (!did) return { ok: false, error: "no button " + a.button + " on " + key };
      if (did === "dim") return { ok: false, error: "no selection: drag across the wave first" };
      if (did === "edit") commit(before, key + "." + a.button);
      return { ok: true };
    },
    // a drag off the handles of a picture that selects (a Sample's): begin, move, end at the pointer, or clear
    "picture.select": (a) => {
      const key = String(a.key || ""), ed = editorOf(key);
      if (!ed || !ed.select) return { ok: false, error: "no selection on " + key };
      const why = ed.select(String(a.phase || ""), Number(a.x), Number(a.y));
      return why ? { ok: false, error: why } : { ok: true };
    },
    // the span a Sample's large picture shows, in how many columns; none: shown no more
    "picture.view": (a) => {
      const key = String(a.key || ""), columns = Math.round(Number(a.columns) || 0);
      if (columns <= 0) { delete sampleViews[key]; delete sampleChosen[key]; delete sampleAsk[key]; return { ok: true }; }
      if (!/^p[AB]\.g\d\.large$/.test(key)) return { ok: false, error: "no span to show on " + key };
      let from = clamp(Math.min(Number(a.from) || 0, Number(a.to))), to = clamp(Math.max(Number(a.from) || 0, Number(a.to)));
      if (!isFinite(to)) to = 1;
      if (to - from < REC_LEAST / REC_FRAMES) { to = Math.min(1, from + REC_LEAST / REC_FRAMES); from = to - REC_LEAST / REC_FRAMES; }
      sampleViews[key] = { from, to, columns: Math.min(4096, columns) };
      return { ok: true };
    },
  };

  // a modulator as the modulation lane shows it: its name, its picture's shape and its settings card's settings, the
  // drawn ones its main ones (as Sources.cpp's cardSettings; the ids from the facts)
  const MOD_SETTINGS = {
    env: [["attack", "Attack"], ["decay", "Decay"], ["sustain", "Sustain"], ["release", "Release"], ["times", "Times"], 5, ["delay", "Delay"], ["hold", "Hold"], ["loop", "Loop"], ["oneShot", "One Shot"]],
    lfo: [["shape", "Shape"], ["rate", "Rate"], ["delay", "Delay"], ["fade", "Fade"], 4, ["sync", "Sync"], ["division", "Division"], ["phase", "Phase"], ["retrigger", "Retrigger"], ["oneShot", "One Shot"]],
    step: [["division", "Division"], ["length", "Length"], ["glide", "Glide"], ["retrigger", "Retrigger"]],
  };
  const MOD_NAMES = { env3: "Env 3", lfo1: "Voice LFO 1", lfo2: "Voice LFO 2", glfo1: "Layer LFO 1", glfo2: "Layer LFO 2", step: "Step seq", velocity: "Velocity",
    // the rest as the synth names them (Sources.cpp sources::all)
    genv: "Layer Env", follower: "Env Follower", chaos: "Chaos", drift: "Drift", releaseVelocity: "Rel Velocity", key: "Key", random: "Random",
    aftertouch: "Aftertouch", wheel: "Mod Wheel", bend: "Pitch Bend", expression: "Expression" };
  function modulator(L, key) {
    const family = /env/.test(key) ? "env" : /lfo/.test(key) ? "lfo" : key === "step" ? "step" : "flat";
    const rows = key === "velocity" ? [["env1.velocity", "Velocity", true], ["voice.velToP1", "Cutoff", true]] : [];
    let drawn = 99;
    for (const r of MOD_SETTINGS[family] || []) { if (typeof r === "number") drawn = rows.length; else rows.push([key + "." + r[0], r[1], rows.length < drawn]); }
    const items = rows.filter(([id]) => settings.has(`p${L}.${id}`)).map(([id, name], i) => {
      const s = settings.get(`p${L}.${id}`), sw = s.kind === "bool";
      return Object.assign({ id: `p${L}.${id}`, name, wholeName: name, main: i < drawn, control: sw ? "switch" : "knob" }, wordsOf(`p${L}.${id}`));
    });
    // source: the engine's source number, the routes' source; idleWords: what its card says while no route has it
    // (Sources.cpp unusedWords: Velocity and the Mod wheel move their cards' knobs all the same)
    return { key, name: MOD_NAMES[key] || key, source: sourceOfKey(key), family: family === "env" ? "envelope" : family === "flat" ? "hands" : "lfo", shape: family, settings: items,
             // none while an LFO's shape is a random one, which draws no line (Modulators.cpp drawsLevel)
             picture: (family === "env" || family === "lfo" || family === "step") && !(family === "lfo" && /^(S&H|Smooth Random)$/.test(settings.has(`p${L}.${key}.shape`) ? valueOf(`p${L}.${key}.shape`).text : ""))
               ? `p${L}.mod.${key}` : null,
             idleWords: [key === "velocity" || key === "wheel" ? "No Matrix use." : "Not used.", "Drag onto a knob."] };
  }
  // a modulator's key's source number, by its name as the routes letter it (spaces and case aside: "Step seq")
  const bare = (s) => String(s).toLowerCase().replace(/\s+/g, "");
  const sourceOfKey = (key) => Math.max(0, SOURCE_NAMES.findIndex((n) => bare(n) === bare(MOD_NAMES[key] || key)));
  // the add tile's menu: the sources without a tile in the panel's four groups (Sources.cpp sources::groups), Env 1
  // and Env 2 left out (they are the envelope cards)
  const MOD_GROUPS = [["Envelopes", ["env1", "env2", "env3", "genv", "follower"]], ["LFOs", ["lfo1", "lfo2", "glfo1", "glfo2"]],
    ["Sequencers and random", ["step", "chaos", "drift", "random"]], ["Performance", ["velocity", "releaseVelocity", "key", "aftertouch", "wheel", "bend", "expression"]]];
  const modsShown = (L) => (L === "B" && layerBEmpty() ? [] : [...new Set(((MODS[Math.max(0, sound)] || {})[L] || []).concat(shownMods[L]))]);
  const addable = (L, shown) => MOD_GROUPS.map(([head, keys]) => ({ head, items: keys.filter((k) => !shown.includes(k) && k !== "env1" && k !== "env2").map((key) => ({ key, name: MOD_NAMES[key] || key })) }))
    .filter((g) => g.items.length);
  // a route the player made (a tile dropped on a knob, Modulate with): a matrix row of the setting's layer from the
  // source, +25 % or -25 % by the room above the value (Rack::dropAmount), on a pitch 12 st (Quantized from Step Seq) or on
  // a Fine 20 ct (ModRoutings startOf); its key
  function addRoute(id, source) {
    const layer = id.startsWith("pB.") ? "B" : "A";
    let n = 1;
    while (routes.some((r) => r.key === "p" + layer + ".mod" + n)) n++;
    const key = "p" + layer + ".mod" + n, pitch = pitchOf(id);
    if (pitch) {
      const fine = id.endsWith(".fine"), slot = pitch.slice(0, -6);
      routes.push({ key, layer, source, via: 0, curve: !fine && SOURCE_NAMES[source] === "Step Seq" ? QUANTIZED : 0, tag: slot.endsWith(".mix") ? "Voice" : nameOf(slot), target: "Pitch", to: pitch });
      values.set(key + ".amount", (1 + (fine ? 0.2 : 12) / PITCH_ST) / 2);
      dirty.add(key + ".amount"); // its words change with its target
      edited = true;
      return key;
    }
    const d = describe(id);
    routes.push({ key, layer, source, via: 0, curve: 0, tag: d.where.replace(/^[AB] /, ""), target: d.name, to: id });
    values.set(key + ".amount", normOf(id) > 0.75 ? 0.375 : 0.625);
    dirty.add(key + ".amount");
    edited = true;
    return key;
  }
  // the settings a source can move in a layer (the synth's ModRoutings destinationOf and reach): the knobs of the layer's
  // slots, its voice LFOs' rates, Accent and Slide, the Amp's Level and Pan, the layer's and the sources' pitch knobs, less
  // those the source moves already; none for a source no menu offers
  const MOVABLE = /^p[AB]\.([gpi]\d\.(p\d+|level|pan|amount|end)|g\d\.(semi|fine)|lfo[12]\.rate|voice\.(accent|slide)|mix\.(level|pan|transpose|fine))$/;
  const routeOn = (L, source, id) => routes.find((r) => !r.fixed && r.layer === L && r.source === source && r.to === (pitchOf(id) || id));
  const movable = (L) => [...settings.keys()].filter((id) => id.startsWith("p" + L + ".") && MOVABLE.test(id) && !absent(id) && !["bool", "choice"].includes(settings.get(id).kind));
  const reachable = (L, source) => !offeredSource(source) ? [] : movable(L).filter((id) => !routes.some((r) => r.source === source && r.to === (pitchOf(id) || id)));
  // the knobs it moves already, each with its route's key, and why some refuse it (route.reach's already and why)
  const reachedBy = (L, source) => Object.fromEntries(movable(L).map((id) => [id, routeOn(L, source, id)]).filter(([, r]) => r).map(([id, r]) => [id, r.key]));
  const refusals = (L) => Object.fromEntries([1, 2, 3].map((g) => [`p${L}.g${g}.oct`, "drop it on Semitone"]));

  // a card's description, as the synth's slot.describe gives it from the panel's tables: here from modules.json's
  // cardKnobs and restKnobs, its knobs and the sources' own settings (sourceExtras)
  const CHOOSERS = { Sample: ["Sample", "Style"], Grain: ["Sample"] };
  function describeSlot(slot) {
    const env = /^(p[AB])\.(amp|eg)$/.exec(slot);
    if (env) {
      const p = env[1], amp = env[2] === "amp", e = amp ? "env1" : "env2";
      const main = amp ? [[`${p}.${e}.attack`, "Attack"], [`${p}.${e}.decay`, "Decay"], [`${p}.${e}.sustain`, "Sustain"], [`${p}.${e}.release`, "Release"]]
        : [[`${p}.${e}.attack`, "Attack"], [`${p}.${e}.decay`, "Decay"], [`${p}.voice.env2ToP1`, "Env Amount", "Env Amt"], [`${p}.voice.env2Target`, "Target"]];
      const rest = (amp ? [] : [["sustain", "Sustain"], ["release", "Release"]]).concat([["velocity", "Velocity"], ["times", "Times"], ["delay", "Delay"], ["hold", "Hold"]])
        .map(([f, n]) => [`${p}.${e}.${f}`, n]);
      const item = (main) => ([id, name, short]) => Object.assign({ id, name: short || name, wholeName: name, main, control: /env2Target$/.test(id) ? "switch" : "knob" },
        wordsOf(id));
      const type = amp ? "Amp Env" : "Filter Env";
      return { ok: true, slot, type, name: type, detail: "", group: "envelope", settings: main.map(item(true)).concat(rest.map(item(false))), types: [], picture: slot };
    }
    const kind = kindOf(slot);
    if (!kind) return { ok: false, error: "No slot " + slot };
    const types = typesOf(slot).filter((t) => t.type !== "Off").map((t) => ({
      name: (t.shownNames && t.shownNames[kind]) || t.shownName || t.type, head: kind !== "filter" ? "" : ["Crusher", "Folder", "Drive"].includes(t.type) ? "Shapers" : "Filters" }));
    const out = { ok: true, slot, type: TYPES[slot] ? shownOf(slot) : "", name: TYPES[slot] ? nameOf(slot) : "", detail: "", group: groupOf(kind), settings: [], types,
                  picture: TYPES[slot] ? slot : null };
    const f = factsOf(slot);
    if (!f) return out;
    const taken = new Set(), extras = MODULES.sourceExtras || [];
    const add = (name, main) => {
      if (!name || taken.has(name)) return;
      const k = (f.knobs || []).find((x) => x.name === name || x.lettered === name);
      const x = !k && kind === "source" ? extras.find((e) => e.name === name || (name === "Amount" && e.suffix === "amount")) : null;
      if (!k && !x) return;
      taken.add(name);
      const control = (CHOOSERS[f.type] || []).includes(name) && kind === "source" ? "chooser" : "knob";
      const id = `${slot}.${k ? k.slot : x.suffix}`;
      out.settings.push(Object.assign({ id, name: (k && k.lettered) || (name === "Octave" ? "Oct" : name === "Resonance" ? "Res" : name),
                                        wholeName: name, main, control }, wordsOf(id), control === "chooser" && name === "Sample" ? { opensSamples: true, selfNamed: true } : {}));
    };
    (f.cardKnobs || []).forEach((n) => add(n, true));
    (f.restKnobs || []).concat((f.knobs || []).map((k) => k.name)).forEach((n) => add(n, false));
    if (kind === "source") for (const e of extras) if (!["on", "norm", "tune", "files", "end"].includes(e.suffix) && (!/g1$/.test(slot) || !["combine", "amount"].includes(e.suffix))) add(e.name, false);
    return out;
  }
  const clearSlot = (prefix) => { delete TYPES[prefix]; for (const id of [...values.keys()]) if (id.startsWith(prefix + ".")) values.delete(id); };

  // ---- a slot's menu and its moves (the panel's Rack::showSlotMenu, interface/SlotClipboard.h): made up here on the
  // stand-in's sound. A slot's state its type and its set values; a source's Combine and Amount (its link to the slot
  // before it) stay with the place in a swap, a paste and a copy, and go with it in a move
  const LINK = ["combine", "amount"];
  const WORD = { source: "Source", filter: "Filter", effect: "Effect", masterEffect: "Effect" };
  const placeOf = (p) => (kindOf(p) === "masterEffect" ? "Master" : p[1]) + " \u00B7 " + (TYPES[p] ? nameOf(p) : WORD[kindOf(p)] + " " + p.slice(-1) + " (empty)");
  const linkOf = (id) => /^p[AB]\.g\d\./.test(id) && LINK.includes(id.split(".").pop());
  // the slots of a slot's own kind and owner (a layer's sources, filters or effects, the master's effects), in order
  const siblingsOf = (p) => { const m = /^(p[AB]\.[gpi]|f)\d$/.exec(p); return m ? (m[1] === "f" || m[1].endsWith("i") ? [1, 2, 3, 4, 5, 6] : [1, 2, 3]).map((i) => m[1] + i) : []; };
  // the slots it may swap with: the same kind in both layers, the effects with the master's too, itself left out
  const partnersOf = (p) => {
    const k = groupOf(kindOf(p)), at = (L, g, n) => Array.from({ length: n }, (_, i) => `p${L}.${g}${i + 1}`);
    const all = k === "source" ? at("A", "g", 3).concat(at("B", "g", 3)) : k === "filter" ? at("A", "p", 3).concat(at("B", "p", 3))
      : at("A", "i", 6).concat(at("B", "i", 6), [1, 2, 3, 4, 5, 6].map((i) => "f" + i));
    return all.filter((o) => o !== p);
  };
  const offers = (p, type) => !type || typesOf(p).some((t) => t.type === type);
  const stateOf = (p, withLink) => ({ kind: groupOf(kindOf(p)), type: TYPES[p] || "",
    values: [...values].filter(([id]) => id.startsWith(p + ".") && (withLink || !linkOf(id))).map(([id, n]) => [id.slice(p.length + 1), n]) });
  function putState(p, s, withLink) {
    for (const id of [...values.keys()]) if (id.startsWith(p + ".") && (withLink || !linkOf(id))) { values.delete(id); dirty.add(id); }
    if (s.type) TYPES[p] = s.type; else delete TYPES[p];
    for (const [suffix, n] of s.values) if (withLink || !linkOf(p + "." + suffix)) { values.set(p + "." + suffix, n); dirty.add(p + "." + suffix); }
  }
  const routesTo = (p) => routes.filter((r) => !r.fixed && r.to && r.to.startsWith(p + "."));
  // the routes of the slots moved: each to its slot's new place, its tag the new place's name
  // (called once the slots hold their new states, the names theirs)
  function follow(moves) {
    const moved = [...moves].map(([from, to]) => [routesTo(from), to, from]);
    return () => { for (const [rs, to, from] of moved) for (const r of rs) { r.to = to + r.to.slice(from.length); r.tag = nameOf(to); if (/^p[AB]\./.test(to)) r.layer = to[1]; } };
  }
  let clipboard = null; // a slot's state, and its routes with "Copy with modulation"
  const pasteRefusal = (p) => !clipboard ? "nothing copied" : clipboard.kind !== groupOf(kindOf(p)) ? "a " + clipboard.kind + " does not fit here"
    : !offers(p, clipboard.type) ? clipboard.type + " does not fit here" : "";
  const twinOf = (p) => { const s = siblingsOf(p), i = s.indexOf(p); return s.slice(i + 1).concat(s.slice(0, i)).find((o) => !TYPES[o]) || null; };
  function copyRoutes(rs, from, to) { for (const r of rs) { const key = addRoute(to + r.to.slice(from.length), r.source); values.set(key + ".amount", values.get(r.key + ".amount") ?? 0.5); } }
  function dropRoutes(p) { const gone = routesTo(p); routes = routes.filter((r) => !gone.includes(r)); return gone.length; }
  // a slot let go: empty at its defaults, the routes that end in it taken away with it
  function deleteSlot(p) { const n = dropRoutes(p); for (const id of [...values.keys()]) if (id.startsWith(p + ".")) dirty.add(id); clearSlot(p); return n; }
  // a slot moved to place `to` among its kind's: the slots between one place along; the first source's link Off
  function moveSlot(p, to) {
    const sibs = siblingsOf(p), from = sibs.indexOf(p);
    if (from < 0 || to < 0 || to >= sibs.length || to === from) return false;
    const order = sibs.slice(); order.splice(to, 0, order.splice(from, 1)[0]);
    const states = new Map(order.map((o) => [o, stateOf(o, true)]));
    const moves = new Map(order.map((o, i) => [o, sibs[i]]));
    const retarget = follow(moves);
    order.forEach((o, i) => putState(sibs[i], states.get(o), true));
    retarget();
    if (kindOf(p) === "source") for (const s of LINK) { values.delete(sibs[0] + "." + s); dirty.add(sibs[0] + "." + s); }
    return true;
  }
  function swapSlots(a, b) {
    const sa = stateOf(a, false), sb = stateOf(b, false);
    if (!offers(a, sb.type) || !offers(b, sa.type)) return false;
    const retarget = follow(new Map([[a, b], [b, a]]));
    putState(a, sb, false); putState(b, sa, false);
    retarget();
    return true;
  }
  // the menu's rows: Cut, Copy, Paste (dim with its reason), Duplicate, Delete; Copy with modulation, Copy to layer;
  // Change type ›, Swap with ›; Reset (the panel's order, 0.33.0). The shape LinkBridge.cpp serves from Rack::slotMenuOf:
  // `note` the words at the right (the key, or why it is dim), `ticked`, `more` and `rows` on every row; Change type's
  // rows its types, Off last, keyed "type:<index of the type's choice>"
  function slotMenu(p) {
    const filled = !!TYPES[p], refusal = pasteRefusal(p), twin = filled ? twinOf(p) : null;
    const row = (key, name, on, note, ticked) => ({ key, name, dim: !on, note: note || "", ticked: !!ticked, more: false, rows: [] });
    const sub = (r, rows) => Object.assign(r, { more: true, rows });
    const rows = [row("cut", "Cut", filled, "Ctrl+X"), row("copy", "Copy", filled, "Ctrl+C"), row("paste", "Paste", !refusal, refusal || "Ctrl+V"),
      row("duplicate", "Duplicate", !!twin, filled && !twin ? "no empty slot" : "Ctrl+D"), row("delete", "Delete", filled), { rule: true },
      row("copyMods", "Copy with modulation", filled)];
    if (kindOf(p) !== "masterEffect") rows.push(row("copyAcross", "Copy to layer " + (p[1] === "B" ? "A" : "B"), filled));
    const partners = partnersOf(p), types = typesOf(p), now = TYPES[p] || "Off";
    const typeRow = (t) => row("type:" + types.indexOf(t), t.type === "Off" ? "Off" : (t.shownNames && t.shownNames[kindOf(p)]) || t.shownName || t.type, true, "", t.type === now);
    rows.push({ rule: true }, sub(row("type", "Change type", true), types.filter((t) => t.type !== "Off").concat(types.filter((t) => t.type === "Off")).map(typeRow)),
      sub(row("swap", "Swap with", partners.length > 0), partners.map((o) => row("swap:" + o, placeOf(o), offers(p, TYPES[o]) && offers(o, TYPES[p])))),
      { rule: true }, row("reset", "Reset", filled));
    // Keep this size on a filled effect's card, ticked while kept (the view topic's kept)
    if (filled && groupOf(kindOf(p)) === "effect") rows.push(row("keep", "Keep this size", true, "", view.kept.has(p)));
    return { ok: true, head: placeOf(p), rows };
  }
  function slotDo(p, key) {
    // a row of the menu, not dim and not one that opens rows, as LinkBridge.cpp's slotMenu refuses the rest
    const all = (rows) => rows.flatMap((r) => (r.rule ? [] : [r].concat(all(r.rows || []))));
    const picked = all(slotMenu(p).rows).find((r) => r.key === key);
    if (!picked) return { ok: false, error: "no row " + key };
    if (picked.dim || picked.more) return { ok: false, error: picked.name + (picked.dim && picked.note ? ": " + picked.note : " does nothing here") };
    const where = placeOf(p), name = TYPES[p] ? nameOf(p) : "";
    let words = "";
    if (key.startsWith("type:")) {
      const t = typesOf(p)[Number(key.slice(5))];
      clearSlot(p);
      if (t && t.type !== "Off") TYPES[p] = t.type;
    } else if (key === "copy" || key === "copyMods" || key === "cut") {
      if (!TYPES[p]) return { ok: false, error: "nothing in " + where };
      clipboard = Object.assign(stateOf(p, false), { from: p, routes: key === "copyMods" ? routesTo(p).map((r) => Object.assign({}, r)) : [] });
      words = (key === "cut" ? "Cut " : "Copied ") + where + (key === "copyMods" ? " with " + clipboard.routes.length + " modulations" : "");
      if (key === "cut") deleteSlot(p);
    } else if (key === "paste") {
      const no = pasteRefusal(p);
      if (no) return { ok: false, error: no };
      putState(p, clipboard, false); copyRoutes(clipboard.routes, clipboard.from, p); words = "Pasted into " + placeOf(p);
    } else if (key === "duplicate") {
      const to = twinOf(p);
      if (!TYPES[p] || !to) return { ok: false, error: "no empty slot" };
      putState(to, stateOf(p, false), false); copyRoutes(routesTo(p), p, to); words = "Duplicated " + name + " to " + placeOf(to);
    } else if (key === "delete") {
      const n = deleteSlot(p); words = "Deleted " + where + (n ? ", " + n + " modulations with it" : "");
    } else if (key === "copyAcross") {
      const to = p.replace(/^p([AB])/, (_, L) => "p" + (L === "A" ? "B" : "A"));
      if (!TYPES[p] || to === p) return { ok: false, error: "nothing to copy" };
      putState(to, stateOf(p, false), false); words = "Copied " + name + " to " + placeOf(to);
    } else if (key === "reset") {
      for (const id of [...values.keys()]) if (id.startsWith(p + ".") && !linkOf(id)) { values.delete(id); dirty.add(id); }
      words = "Reset " + where;
    } else if (key === "keep") {
      const now = !view.kept.has(p);
      if (now) view.kept.add(p); else view.kept.delete(p);
      words = where + (now ? ": keeps its size" : ": sized by its row again");
    } else if (key.startsWith("swap:")) {
      const o = key.slice(5), there = placeOf(o);
      if (!partnersOf(p).includes(o) || !swapSlots(p, o)) return { ok: false, error: "the types do not fit" };
      words = "Swapped " + where + " and " + there;
    } else return { ok: false, error: "no row " + key };
    edited = true; structure();
    emit("link.notice", { words, ms: 4000 });
    return { ok: true, words };
  }
  // the mix block before a source whose slot right before holds one (Rack.cpp, only between neighbouring sources):
  // its mode setting, Amount and the modes the source's type uses (interface/CombineModes.h modesOf; Off never stepped to)
  const modesOf = (type) => ["VA", "Chip"].includes(type) ? ["Sync", "Ring", "FM", "AM"] : ["FM2", "FM4", "Wavetable"].includes(type) ? ["Ring", "FM", "AM"]
    : type === "Grain" ? ["Ring", "AM", "Live"] : ["Ring", "AM"];

  // ---- actions --------------------------------------------------------------------------------------------------------
  // as the synth's (LinkBridge tick): the slots whose type changed, and the watched ids whose description differs from
  // the one sent other than in its value and words, with their description now; a value alone goes with the ticks
  const typesSent = Object.assign({}, TYPES), sentDescriptions = new Map();
  const shapeOf = (d) => { const c = Object.assign({}, d); for (const k of ["norm", "value", "text", "short", "idle", "hint", "clickHint", "says"]) delete c[k]; return JSON.stringify(c); };
  function structure() {
    const present = [], gone = [], described = {};
    const slots = [...new Set(Object.keys(typesSent).concat(Object.keys(TYPES)))].filter((k) => (typesSent[k] || "Off") !== (TYPES[k] || "Off"));
    for (const k of Object.keys(typesSent)) delete typesSent[k];
    Object.assign(typesSent, TYPES);
    for (const id of watched) {
      const d = describe(id);
      (d.absent ? gone : present).push(id);
      const was = sentDescriptions.get(id);
      if (was && shapeOf(was) === shapeOf(d)) continue;
      sentDescriptions.set(id, d);
      described[id] = d;
    }
    emit("link.structure", { present, absent: gone, slots, described });
  }
  // a sound's load: its slots, every setting at its default (FX Mix and Volume too, unlike the synth), not edited
  function load(index) {
    sound = index;
    loads++;
    for (const k of Object.keys(TYPES)) delete TYPES[k];
    Object.assign(TYPES, index < 0 ? { "pA.g1": "VA" } : LAYOUTS[index >= MINE_BASE ? 0 : index]);
    // the folds go with the sound, as the synth's rack clears its card sizes on a load
    values.clear(); edited = false; view.layer = "A"; view.folded.clear(); routesFor(index); structure();
  }
  const routeOf = (key) => routes.find((r) => r.key === key && !r.fixed);
  const ACTIONS = {
    "sound.previous": () => load((Math.max(0, sound) + SOUNDS.length - 1) % SOUNDS.length),
    "sound.next": () => load((sound + 1) % SOUNDS.length),
    "sound.init": () => load(-1),
    // About's link (LinkBridge's outside.open): the same list; in a plain browser a new tab
    "outside.open": (a) => {
      const known = ["https://github.com/tomcoolpxl/CoolSynth", "https://github.com/tomcoolpxl/CoolSynth/releases", "https://developer.microsoft.com/microsoft-edge/webview2/consumer/"];
      if (!known.includes(a.address)) return { ok: false, error: "not an address CoolSynth opens: " + a.address };
      window.open(a.address, "_blank", "noopener"); // null with noopener, so not a measure of success
      return { ok: true, opened: true };
    },
    "sound.revert": () => { const was = edited; if (was) load(sound); return { ok: true, done: was }; },
    // a note's start and the last one's end, for the stage lens's envelope (lens(), ampEnv)
    "note.on": (a) => { held.add(Number(a.note)); lastNote = Number(a.note); noteOnAt = performance.now(); },
    "note.off": (a) => {
      if (!held.has(Number(a.note))) return;
      const level = ampEnv(scopeAsked.layer).level;
      held.delete(Number(a.note));
      if (!held.size) { offLevel = level; noteOffAt = performance.now(); }
    },
    "chord.learnKey": (a) => {
      const n = Number(a.note);
      if (!chordLearning()) return { ok: false, error: "Learn is not listening" };
      if (learnKeys.delete(n)) return ACTIONS["note.off"]({ note: n });
      learnKeys.add(n);
      return ACTIONS["note.on"]({ note: n });
    },
    panic: () => { learnKeys.clear(); held.clear(); noteOffAt = -1e9; },
    "keys.octave": (a) => { octave = Math.max(-3, Math.min(3, octave + (Number(a.steps) || 0))); },
    "wheel.pitch": (a) => { bend = Math.max(-1, Math.min(1, Number(a.value) || 0)); },
    "wheel.mod": (a) => { mod = Math.max(0, Math.min(1, Number(a.value) || 0)); },
    // locked: the page's padlock holds what it asked (the stage lens's locked), as LinkBridge.cpp's
    "scope.show": (a) => { scopeAsked.code = Math.max(-1, Math.min(48, Number(a.code))); scopeAsked.layer = a.layer === "B" ? "B" : "A"; scopeAsked.locked = !!a.locked; },
    "slot.setType": (a) => {
      const prefix = String(a.slot || ""), type = storedOf(prefix, String(a.type || ""));
      if (!settings.has(prefix + ".type")) return { ok: false, error: "No slot " + prefix };
      if (type !== "Off" && !typesOf(prefix).some((t) => t.type === type)) return { ok: false, error: "No type " + a.type + " in " + prefix };
      if ((TYPES[prefix] || "Off") === type) return { ok: true, changed: false, words: prefix + " is " + type + " already; nothing changed." };
      clearSlot(prefix);
      if (type !== "Off") TYPES[prefix] = type;
      edited = true;
      structure();
      return { ok: true, changed: true, words: prefix + " is now " + type + ", at its defaults." };
    },
    "slot.describe": (a) => describeSlot(String(a.slot || "")),
    "slot.clear": (a) => {
      const prefix = String(a.slot || "");
      if (!kindOf(prefix)) return { ok: false, error: "No slot " + prefix };
      if (!TYPES[prefix]) return { ok: true, cleared: false };
      clearSlot(prefix); edited = true; structure();
      return { ok: true, cleared: true, words: "" };
    },
    // the slot's right-click menu, and a row of it picked (key, "swap:<slot>" for a Swap with row)
    "slot.menu": (a) => { const p = String(a.slot || ""); return kindOf(p) ? slotMenu(p) : { ok: false, error: "No slot " + p }; },
    "slot.do": (a) => { const p = String(a.slot || ""); return kindOf(p) ? slotDo(p, String(a.key || "")) : { ok: false, error: "No slot " + p }; },
    // a card dragged along its lane: to place `to` (0 the first) among its kind's slots, the ones between one along
    "slot.move": (a) => {
      const p = String(a.slot || ""), to = Number(a.to), before = TYPES[p] ? nameOf(p) : "";
      if (!TYPES[p] || !moveSlot(p, to)) return { ok: true, moved: false, words: "Nothing moved." };
      const words = "Moved " + before + " to " + placeOf(siblingsOf(p)[to]);
      edited = true; structure();
      emit("link.notice", { words, ms: 4000 });
      return { ok: true, moved: true, words };
    },
    "route.set": (a) => {
      const r = routeOf(String(a.key || "")), field = String(a.field || "");
      if (!r) return { ok: false, error: "no route " + a.key };
      if (field === "bypass") r.bypassed = !!a.value;
      else if (field === "source" || field === "via") r[field] = Math.max(field === "source" ? 1 : 0, Math.min(SOURCE_NAMES.length - 1, Number(a.value) || 0));
      else if (field === "curve") r.curve = Math.max(0, Math.min(CURVE_NAMES.length - 1, Number(a.value) || 0));
      else return { ok: false, error: "a route's fields: source, via, curve, bypass" };
      edited = true; dirty.add(r.key + ".amount");
    },
    "route.remove": (a) => {
      const r = routeOf(String(a.key || ""));
      if (!r) return { ok: false, error: "no route " + a.key };
      routes = routes.filter((x) => x !== r);
      values.delete(r.key + ".amount"); edited = true; routesMoved.push(r);
      emit("link.notice", { words: "Modulation removed: " + SOURCE_NAMES[r.source] + " \u2192 " + r.tag + " \u00B7 " + r.target + " \u00B7 Ctrl+Z: undo", ms: 6000 });
    },
    // the synth's menu is C++'s: nothing opens here (LinkFake.routeMenu picks a row by hand)
    "route.menu": (a) => (routeOf(String(a.key || "")) ? { ok: true } : { ok: false, error: "no route " + a.key }),
    // a modulator's tile dropped on a knob (the panel's Rack dropDrag, Rack::modulateWith): a route from the source to
    // the setting, where the source can move it; no box opens (the drop shows the knob's ring)
    "route.add": (a) => {
      const id = String(a.id || ""), source = Number(a.source) || 0;
      // a layer's own setting in its layer, a setting of the sound's in the layer the page names (LinkBridge's route.add)
      const L = id.startsWith("pB.") ? "B" : id.startsWith("pA.") ? "A" : a.layer === "B" ? "B" : "A";
      if (!(source > 0 && source < SOURCE_NAMES.length) || !reachable(L, source).includes(id)) return { ok: false, error: SOURCE_NAMES[source] + " can't modulate " + id };
      return { ok: true, key: addRoute(id, source) };
    },
    // the settings a source can move in a layer, for a tile's drag to mark them
    "route.reach": (a) => {
      const L = a.layer === "B" ? "B" : "A", source = Number(a.source);
      return source > 0 ? { ok: true, ids: reachable(L, source), already: reachedBy(L, source), why: refusals(L) } : { ok: true, ids: [], already: {}, why: {} };
    },
    // "+ Add modulator"'s pick: the source's tile shown in the layer (and the page chooses it), no route made
    "modulator.show": (a) => {
      const L = a.layer === "B" ? "B" : "A", key = String(a.key || "");
      if (!MOD_GROUPS.some(([, keys]) => keys.includes(key)) || key === "env1" || key === "env2") return { ok: false, error: "no modulator " + key };
      if (!shownMods[L].includes(key)) shownMods[L].push(key);
      return { ok: true };
    },
    "view.set": (a) => {
      // a card folded or opened by the player (Rack's Fold, its cardSizes); it comes alone
      if (a.card !== undefined) {
        if (!kindOf(String(a.card))) return { ok: false, error: "No slot " + a.card };
        if (a.folded) view.folded.add(String(a.card)); else view.folded.delete(String(a.card));
        return;
      }
      if (a.view === "matrix") { view.play = false; view.matrix = true; return; }
      if (a.view !== undefined) { view.play = a.view !== "synth"; view.matrix = false; }
      if (a.layer !== undefined && !view.play && (a.layer === "A" || !layerBEmpty())) view.layer = a.layer === "B" ? "B" : "A";
      // the panel's Keys shown or hidden (Board::toggleKeys, ViewState keysFolded); the view topic's keys follows
      if (a.keys !== undefined) view.keys = !!a.keys;
      // the title bar's "?": the pop-up hints on or off (ViewState popupHints)
      if (a.popupHints !== undefined) view.popupHints = !!a.popupHints;
    },
    // the pop-up hint's card from the hint line's words (interface/HintCard.cpp, a short form): the name, the place
    // before the first "a: b", the value, the gestures; the synth also adds the range, the modulators and the pictures
    "hint.card": (a) => {
      const parts = String(a.text || "").split(" \u00B7 ");
      const isGesture = (p) => /^(drag|click|double-click|right-click|wheel|ctrl|cmd|shift|alt)\b/i.test(p);
      const gestures = parts.filter((p, i) => i > 0 && isGesture(p));
      const rest = parts.filter((p, i) => i > 0 && !isGesture(p));
      const head = parts[0] || "";
      if (!head) return { ok: true };
      const colon = head.indexOf(": ");
      const s = a.id ? settings.get(a.id) : null;
      return { ok: true, title: colon > 0 ? head.slice(0, colon) : head, place: "", value: colon > 0 ? head.slice(colon + 2) : "",
        range: s && s.min !== undefined ? s.min + " to " + s.max : "", notes: rest, mods: [], gestures: gestures.join(" \u00B7 "), picture: null };
    },
    "arp.setNote": (a) => {
      const step = Number(a.step);
      if (!(step >= 1 && step <= 16)) return { ok: false, error: "step 1 to 16" };
      arpNotes[step - 1] = { note: a.note === undefined ? -1 : Number(a.note), octave: Number(a.octave) || 0 };
    },
    // the pictures' drags taken back and done again (the synth's undo holds every edit; the made-up one these)
    undo: () => { const h = doneSteps.pop(); if (!h) return { ok: true, done: false }; restore(h.before); future.push(h); return { ok: true, done: true, words: "Undo " + h.what }; },
    redo: () => { const h = future.pop(); if (!h) return { ok: true, done: false }; restore(h.after); doneSteps.push(h); return { ok: true, done: true, words: "Redo " + h.what }; },
    "tempo.set": (a) => {
      if (!TOPICS.tempo().settable) return { ok: false, error: "the tempo is the host's" };
      tempo = Math.min(240, Math.max(40, Number(a.bpm) || 120));
    },
    // "+ Layer B": a VA in layer B; the Split in Split mode: B's Low key at the note, A's High key under it
    "layer.add": () => {
      if (!layerBEmpty()) return { ok: true, added: false };
      TYPES["pB.g1"] = "VA"; edited = true; structure();
      return { ok: true, added: true };
    },
    // the menu's MIDI learn stopped by the page's Escape; a macro's Rename… typed on the page
    "learn.cancel": () => { const was = !!learnId; if (was) { learnId = ""; emit("link.notice", { words: "", ms: 1 }); } return { ok: true, stopped: was }; },
    "macro.rename": (a) => {
      const m = /^macro([1-8])$/.exec(String(a.id || ""));
      if (!m) return { ok: false, error: "no macro " + a.id };
      const plain = "Macro " + m[1], name = String(a.text || "").trim().slice(0, 12);
      emit("link.notice", { words: !name || name === plain ? plain + ": its plain name back" : plain + " renamed " + name, ms: 4000 });
    },
    "layer.split": (a) => {
      const lo = settings.get("pB.mix.keyLow"), hi = settings.get("pA.mix.keyHigh");
      if (!lo || !hi) return { ok: false, error: "no split" };
      if (a.phase === "reset") a = { norm: defaultNorm(lo) }; // a double-click: B's Key Low's default
      if (a.norm === undefined) return;
      setNorm("pB.mix.keyLow", a.norm);
      const under = Math.max(0, plainOf(lo, normOf("pB.mix.keyLow")) - 1);
      setNorm("pA.mix.keyHigh", (under - Number(hi.min)) / (Number(hi.max) - Number(hi.min)));
    },
    // Volume over its whole travel (LinkBridge's volume.travel): begin and end one gesture over both settings, norm
    // the place on the whole travel, reset 0 dB with no boost
    "volume.travel": (a) => {
      const id = "volumeMaster", o = TRAVELS[id];
      if (a.phase === "begin" && !gestures.open.has(id)) { CALLS.linkBegin(id); CALLS.linkBegin(o.setting); }
      if (a.phase === "reset") moveTravel(id, 1 / (1 + o.share));
      else if (a.norm !== undefined) moveTravel(id, Number(a.norm));
      if (a.phase === "end" && gestures.open.has(id)) { CALLS.linkEnd(o.setting); CALLS.linkEnd(id); }
    },
  };
  Object.assign(ACTIONS, PICTURE_ACTIONS);

  // ---- the sound browser and Save (LinkBridge.cpp's browser topic and actions) -------------------------------------
  // the factory's six with made-up rooms, kinds and engines; two saved sounds (ids from the synth's mySoundBase)
  const MINE_BASE = 1000000;
  const FACTORY = SOUNDS.map((name, id) => ({ id, name, room: ["Basses", "Keys", "Basses", "Pads", "Pads", "Leads", "Leads", "Pads"][id],
    kind: ["Bass", "Keys", "Bass", "Pad", "Pad", "Lead", "FX", "Pad"][id],
    pills: [["VA"], ["FM"], ["VA"], ["A+B", "VA", "WT"], ["A+B", "Noise", "VA"], ["VA"], ["Noise"], ["A+B", "VA", "WT"]][id] }));
  let mine = [{ name: "My Bass", kind: "Bass", pills: ["VA"] }, { name: "Night Pad", kind: "Pad", pills: ["WT"] }];
  const mineList = () => mine.slice().sort((a, b) => a.name.localeCompare(b.name)).map((m, k) => Object.assign({ id: MINE_BASE + k, room: "" }, m));
  const mineOf = (id) => mineList().find((m) => m.id === id);
  const KINDS = ["Bass", "Lead", "Pad", "Keys", "Pluck", "Brass", "Strings", "Bell", "FX", "Drum"];
  const FILTERS = [{ key: "room", name: "Room", all: "All rooms", values: ["Basses", "Keys", "Pads", "Leads"], soundsOnly: true },
    { key: "kind", name: "Kind", all: "All kinds", values: KINDS }, { key: "made", name: "Made with", all: "Anything", values: ["VA", "FM", "WT", "Noise"] }];
  // a sound's stars by its name, made-up ratings that differ; Quill Tines' instrument not installed (its row greyed)
  const stars = new Map([["Basic Saw", 4], ["Acid", 2], ["Juno Pad", 5], ["Five Fx", 3], ["My Bass", 1]]);
  const MISSING = { "Quill Tines": "Steinway Grand" };
  const br = { open: false, tab: "sounds", search: "", chosen: { room: "", kind: "", made: "" }, into: -1, auditioning: -1, playing: -1, ask: null, typed: "", preview: false };
  const listed = () => (br.tab === "mine" ? mineList() : FACTORY).filter((s) => (br.tab !== "sounds" || !br.chosen.room || s.room === br.chosen.room)
    && (!br.chosen.kind || s.kind === br.chosen.kind) && (!br.chosen.made || s.pills.includes(br.chosen.made))
    && (!br.search || s.name.toLowerCase().includes(br.search.toLowerCase())));
  const soundOf = (id) => (id >= MINE_BASE ? mineOf(id) : FACTORY[id]) || null;
  const endAudition = () => { const was = br.auditioning >= 0; br.auditioning = -1; br.playing = -1; return was; };
  // the nothing-new rule as the synth's: a click on the loaded sound's row loads nothing
  const loadById = (id) => { endAudition(); if (id === sound) return false; load(id); if (br.preview) br.playing = id; return true; };
  TOPICS.browser = () => !br.open ? { open: false } : Object.assign({
    open: true, tab: br.tab, search: br.search, into: br.into === 0 ? "A" : br.into === 1 ? "B" : "whole",
    filters: FILTERS.filter((f) => !f.soundsOnly || br.tab === "sounds").map((f) => ({ key: f.key, name: f.name, all: f.all, values: f.values, chosen: br.chosen[f.key] })),
    rows: listed().map((s) => ({ id: s.id, name: s.name, room: s.room, kind: s.kind, pills: s.pills, stars: stars.get(s.name) || 0,
      marks: s.id === sound ? (s.pills.includes("A+B") ? "AB" : "A") : "", missing: MISSING[s.name] || "" })),
    empty: br.tab === "mine" && mine.length === 0, loaded: sound, auditioning: br.auditioning, playing: br.playing, preview: br.preview,
  }, br.ask ? { ask: br.ask } : {});
  const step = (to) => { const ids = listed().map((s) => s.id); const now = ids.indexOf(sound);
    const at = !ids.length ? -1 : now < 0 ? (to > 0 ? 0 : ids.length - 1) : Math.max(0, Math.min(ids.length - 1, now + to));
    if (at >= 0 && at !== now) loadById(ids[at]); return { ok: true, id: at >= 0 ? ids[at] : -1 }; };
  const close = () => { endAudition(); br.open = false; br.into = -1; br.ask = null; };
  Object.assign(ACTIONS, {
    "browser.open": () => { br.open = true; br.ask = null; },
    "browser.close": () => close(),
    "browser.escape": () => (endAudition() ? { ok: true, closed: false } : (close(), { ok: true, closed: true })),
    "browser.enter": () => { if (br.auditioning >= 0) loadById(br.auditioning); close(); },
    "browser.tab": (a) => { if (a.tab !== "sounds" && a.tab !== "mine") return { ok: false, error: "no tab " + a.tab }; endAudition(); br.tab = a.tab; },
    "browser.filter": (a) => { const f = FILTERS.find((x) => x.key === a.key); const v = String(a.value || "");
      if (!f || (v && !f.values.includes(v))) return { ok: false, error: "no filter " + a.key + " " + v }; endAudition(); br.chosen[a.key] = v; },
    "browser.search": (a) => { const t = String(a.text || "").trim(); if (t !== br.search) { endAudition(); br.search = t; } },
    "browser.step": (a) => step(Number(a.step) || 0),
    "browser.type": (a) => { br.typed += String(a.key || ""); const ids = listed(); const hit = ids.find((s) => s.name.toLowerCase().startsWith(br.typed.toLowerCase()));
      setTimeout(() => { br.typed = ""; }, 500); if (hit && hit.id !== sound) loadById(hit.id); return { ok: true, id: hit ? hit.id : -1 }; },
    "browser.menu": () => ({ ok: true }), // the synth's menu opens nothing here: LinkFake.browserRow picks its rows by hand
    "browser.askCancel": () => { br.ask = null; },
    "browser.preview": (a) => { if (typeof a.on !== "boolean") return { ok: false, error: "on is true or false" }; br.preview = a.on; if (!a.on && br.auditioning < 0) br.playing = -1; },
    "sound.load": (a) => { const id = Number(a.id); if (!soundOf(id)) return { ok: false, error: "no sound " + a.id }; return { ok: true, loaded: loadById(id) }; },
    "sound.loadInto": (a) => { endAudition(); br.into = Math.max(-1, Math.min(1, Number(a.layer))); },
    "sound.audition": (a) => { const id = Number(a.id); if (!soundOf(id)) return { ok: false, error: "no sound " + a.id };
      if (id === br.auditioning) endAudition(); else if (br.playing === id) br.playing = -1; else { br.auditioning = id === sound ? -1 : id; br.playing = id; } },
    "sound.auditionEnd": () => ({ ok: true, ended: endAudition() }),
    "sound.rate": (a) => { const s = soundOf(Number(a.id)); if (!s) return { ok: false, error: "no sound " + a.id };
      const k = Math.max(1, Math.min(5, Number(a.stars) || 1)); const now = (stars.get(s.name) || 0) === k ? 0 : k; stars.set(s.name, now); return { ok: true, stars: now }; },
    "sound.rename": (a) => { const s = mineOf(Number(a.id)); if (!s) return { ok: false, error: "no saved sound " + a.id };
      const name = String(a.name || "").trim(), other = mine.find((m) => m.name.toLowerCase() === name.toLowerCase() && m.name !== s.name);
      if (!name) return { ok: true, done: false, taken: false, failed: true };
      if (other && !a.replace) return { ok: true, done: false, taken: true, failed: false };
      mine = mine.filter((m) => m !== other); mine.find((m) => m.name === s.name).name = name; br.ask = null; return { ok: true, done: true, taken: false, failed: false }; },
    "sound.delete": (a) => { const s = mineOf(Number(a.id)); if (!s) return { ok: false, error: "no saved sound " + a.id };
      endAudition(); mine = mine.filter((m) => m.name !== s.name); br.ask = null; return { ok: true, done: true }; },
    "sound.setKind": (a) => { const s = mineOf(Number(a.id)); if (!s) return { ok: false, error: "no saved sound" }; mine.find((m) => m.name === s.name).kind = String(a.kind || ""); return { ok: true, done: true }; },
    "sound.showInFolder": () => {}, "mySounds.showFolder": () => {},
    "sound.saveStart": () => ({ ok: true, name: sound < 0 ? "Init" : (soundOf(sound) || { name: "Sound" }).name + (sound < MINE_BASE ? " 2" : ""), kind: (soundOf(sound) || {}).kind || "",
      kinds: KINDS, ownTempo: false, tempoApplies: true, tempoWords: "Own tempo: the sound brings the tempo in use, " + tempo.toFixed(1) + " BPM, when it loads" }),
    "sound.nameTaken": (a) => ({ ok: true, taken: mine.some((m) => m.name.toLowerCase() === String(a.name || "").trim().toLowerCase()) }),
    "sound.save": (a) => { const name = String(a.name || "").replace(/[<>:"/\\|?*]/g, "").trim().slice(0, 60);
      if (!name) return { ok: true, is: "nothing", name: "", words: "" };
      const old = mine.find((m) => m.name.toLowerCase() === name.toLowerCase());
      if (old && !a.replace) return { ok: true, is: "replace", name, words: "" };
      mine = mine.filter((m) => m !== old).concat([{ name, kind: String(a.kind || ""), pills: ["VA"] }]); edited = false;
      return { ok: true, is: "saved", name, words: "" }; },
  });

  // ---- MIDI controller setup (LinkBridge.cpp's controller topic and actions) ------------------------------------------
  // the card's words and rows as the synth's (ControllerSetupCard.cpp), three ready setups, two learned controls, the
  // guided setup's seventeen steps; LinkFake.controllerMoved() is a control heard by a step
  const CW = { title: "MIDI controller", guidedTitle: "MIDI controller \u00B7 Guided setup", choose: "Choose a controller", load: "Load", start: "Start\u2026",
    on: "On", off: "Off", resetAll: "Remove all mappings\u2026", remove: "Remove", cancel: "Cancel", back: "Back", skip: "Skip", done: "Done",
    learnedTitle: "Learned controls", learnedNone: "none", removeAllLearned: "Remove all\u2026", controllerColumn: "Controller", movesColumn: "Moves",
    rangeColumn: "Range, lowest to highest", learn: "Learn", lowest: "Lowest", highest: "Highest" };
  // a learned row's range ends as the setting writes them (0 to 1) and their words; Learn listening on a row
  const rangeWords = (l, v) => l.id === "space" ? Math.round(v * 100) + " %" : v >= 0.5 ? (20 * Math.pow(1000, v) / 1000).toFixed(1) + " kHz" : Math.round(20 * Math.pow(1000, v)) + " Hz";
  // words typed for a range end, back to 0 to 1 (rangeWords' way round: "40 %", "2.5 kHz", "800 Hz", "2k"); else `was`
  const rangeValue = (l, text, was) => {
    const m = /^\s*(-?\d+(?:\.\d+)?)\s*(k)?/i.exec(String(text));
    if (!m) return was;
    const n = Number(m[1]);
    if (l.id === "space") return Math.max(0, Math.min(1, n / 100));
    const hz = m[2] || /khz/i.test(text) ? n * 1000 : n;
    return hz > 0 ? Math.max(0, Math.min(1, Math.log(hz / 20) / Math.log(1000))) : 0;
  };
  let listeningRow = "";
  const PRESETS = [{ name: "Akai MPK mini mk3", note: "Program 1 on the keyboard. Its pads are not used." },
    { name: "Arturia KeyLab Essential 49", note: "Arturia mode, the DAW button off." }, { name: "Novation Launchkey 37 mk3", note: "Its knobs on Device." }];
  const STEP_NAMES = ["Knob 1", "Knob 2", "Knob 3", "Knob 4", "Knob 5", "Knob 6", "Knob 7", "Knob 8", "Browse knob", "Browse knob press", "Page button",
    "Layer A", "Layer B", "FX Mix", "Volume", "Shift", "Back"];
  const howOf = (n) => /^Knob/.test(n) ? "Turn the knob a little right, then left, and release." : /^(Layer|FX|Volume)/.test(n) ? "Move the fader or knob for this volume up and down."
    : "Press the button for " + n + ".";
  const ct = { open: false, driver: true, chosen: -1, inUse: -1, askReset: false, askLearned: false, mapped: {}, step: -1, heard: "", before: null,
    learned: [{ id: "pA.p1.cutoff", control: "CC 74 ch 1", moves: "A \u00B7 Ladder \u00B7 Cutoff", lowNorm: 0, highNorm: 1 },
      { id: "space", control: "CC 91 ch 1", moves: "Space", lowNorm: 0.2, highNorm: 0.8 }] };
  let advance = 0; // counts the steps shown: a heard control's pause moves on only from its own step
  const statusOf = () => (ct.inUse >= 0 ? PRESETS[ct.inUse].name + " (detected)." : Object.keys(ct.mapped).length + ct.learned.length
    ? "Custom mapping: " + (Object.keys(ct.mapped).length + ct.learned.length) + " controls." : "None. Keys play notes; knobs and faders are not mapped.")
    + " Shared by the app and the plugin, in every project.";
  TOPICS.controller = () => !ct.open ? { open: false } : Object.assign({
    open: true, words: CW, driver: ct.driver, presets: PRESETS.map((p) => p.name), chosen: ct.chosen, askReset: ct.askReset,
    rows: [{ key: "status", label: "Status", says: statusOf(), column: 0 },
      { key: "presets", label: "Controller presets", says: ct.chosen >= 0 ? PRESETS[ct.chosen].note : "Pick your keyboard and click Load.", column: 0 },
      { key: "guided", label: "Guided setup", says: "Maps the browse knob, the knobs, the faders, Shift and Back one by one. Skip what your keyboard lacks.", column: 0 },
      { key: "driver", label: "MiniLab 3 driver", says: ct.driver ? "On: CoolSynth drives the MiniLab's screen and knobs." : "Off: the MiniLab 3 works like any other keyboard.", column: 1 },
      { key: "reset", label: "Reset", says: ct.askReset ? "Removes every mapping on this computer. Continue?" : "Removes the guided setup's and the learned ones.", column: 1 }],
    learned: ct.learned.map((l) => Object.assign({ turned: l.highNorm < l.lowNorm, low: rangeWords(l, l.lowNorm), high: rangeWords(l, l.highNorm) }, l)),
    listening: ct.learned.some((l) => l.id === listeningRow) ? { id: listeningRow, words: "Move a control\u2026" } : null,
    learnedEmpty: "No learned controls yet: right-click a control and choose MIDI learn, then move a knob or fader on your keyboard.",
    askLearned: ct.askLearned && ct.learned.length ? "Remove all " + ct.learned.length + " learned controls? The guided setup's stay." : "",
  }, ct.step < 0 ? {} : { steps: { at: ct.step, count: STEP_NAMES.length, number: "Step " + (ct.step + 1) + " of " + STEP_NAMES.length, place: STEP_NAMES[ct.step],
    how: howOf(STEP_NAMES[ct.step]), current: "Current: " + (ct.mapped[STEP_NAMES[ct.step]] || "not mapped"), heard: ct.heard || "Waiting for input\u2026", waiting: !ct.heard } });
  const goStep = (n) => { advance++; ct.heard = ""; ct.step = n >= STEP_NAMES.length ? -1 : Math.max(0, n); };
  const endSteps = () => { advance++; ct.step = -1; ct.heard = ""; };
  Object.assign(ACTIONS, {
    "controller.open": () => { endSteps(); ct.open = true; ct.askReset = ct.askLearned = false; ct.chosen = ct.inUse; },
    "controller.close": () => { endSteps(); ct.open = false; ct.askReset = ct.askLearned = false; },
    "controller.escape": () => (ct.step >= 0 ? (endSteps(), { ok: true, closed: false }) : (ACTIONS["controller.close"](), { ok: true, closed: true })),
    "controller.driver": (a) => { ct.driver = !!a.on; },
    "controller.choose": (a) => { const i = Number(a.index); if (!(i >= -1 && i < PRESETS.length)) return { ok: false, error: "no ready setup " + a.index }; ct.chosen = i; },
    "controller.load": () => { if (ct.chosen < 0) return { ok: true, loaded: false }; ct.inUse = ct.chosen; ct.mapped = {}; return { ok: true, loaded: true }; },
    "controller.reset": () => { ct.askReset = true; },
    "controller.reset.cancel": () => { ct.askReset = false; },
    "controller.reset.remove": () => { ct.askReset = false; ct.inUse = -1; ct.mapped = {}; ct.learned = []; },
    "controller.learned.remove": (a) => { const had = ct.learned.length; ct.learned = ct.learned.filter((l) => l.id !== a.id); if (had === ct.learned.length) return { ok: false, error: "no learned control " + a.id }; },
    // a row's Learn (again: Cancel); LinkFake.controllerMoved() while it listens takes the row
    "controller.learned.learn": (a) => {
      if (!ct.learned.some((l) => l.id === a.id)) return { ok: false, error: "no learned control " + a.id };
      listeningRow = listeningRow === a.id ? "" : String(a.id);
      return { ok: true, listening: listeningRow === a.id };
    },
    "controller.learned.range": (a) => {
      const l = ct.learned.find((x) => x.id === a.id);
      if (!l) return { ok: false, error: "no learned control " + a.id };
      let low = Math.max(0, Math.min(1, Number(a.low))), high = Math.max(0, Math.min(1, Number(a.high)));
      // an end typed (lowText, highText) in the setting's words, read as the synth's setting reads them
      if (a.lowText !== undefined) low = rangeValue(l, a.lowText, low);
      if (a.highText !== undefined) high = rangeValue(l, a.highText, high);
      if (!a.preview) { l.lowNorm = low; l.highNorm = high; }
      return { ok: true, low: rangeWords(l, low), high: rangeWords(l, high), lowNorm: low, highNorm: high };
    },
    "controller.learned.removeAll": () => { ct.askLearned = ct.learned.length > 0; },
    "controller.learned.removeAll.cancel": () => { ct.askLearned = false; },
    "controller.learned.removeAll.remove": () => { ct.askLearned = false; const removed = ct.learned.length > 0; ct.learned = []; return { ok: true, removed }; },
    "controller.guided": () => { ct.askReset = ct.askLearned = false; ct.before = { mapped: Object.assign({}, ct.mapped), inUse: ct.inUse }; goStep(0); },
    "controller.step.back": () => { if (ct.step >= 0) goStep(ct.step - 1); },
    "controller.step.skip": () => { if (ct.step >= 0) goStep(ct.step + 1); },
    "controller.step.done": () => { endSteps(); },
    "controller.step.cancel": () => { if (ct.step < 0) return; ct.mapped = ct.before.mapped; ct.inUse = ct.before.inUse; endSteps(); },
  });

  // ---- Preferences, the computer keys, a layer's menu, the Samples tab, Add files (the shapes asked of LinkBridge.cpp;
  // docs/design/screen.md, "Preferences and About", "A layer's menu", "The Samples tab") ------------------------
  // host=1 in the address: a host, not the standalone app (no Audio and MIDI, no MIDI clock in, no computer keys)
  const IN_HOST = /[?&]host=1(&|$)/.test(location.search);
  // theme=<name> in the address: the made-up synth starts in that look (one of the Theme row's: a comparison or a
  // sketch in another look); Studio, the synth's default, without one or with a name the synth does not know
  const THEMES = ["studio", "ice", "fresh", "graphite", "ember", "prism"];
  const startTheme = THEMES.includes(START.get("theme")) ? START.get("theme") : "studio";
  const prefs = { keyboard: 0, multicore: true, quality: "standard", velocity: 1, clock: 0, theme: startTheme, mcp: false, windowSize: 100, valueArcs: true };
  const PREF_VALUES = { keyboard: [0, 25, 37, 49, 61, 88], multicore: [true, false], quality: ["standard", "high"], velocity: [0, 1, 2], clock: [0, 1, 2],
                        theme: THEMES, mcp: [false, true], windowSize: [75, 100, 125, 150, 200], valueArcs: [true, false] };
  // the app's audio and MIDI devices (the standalone's AudioDeviceManager), made up
  const audio = { type: "Windows Audio", output: "Speakers (Realtek(R) Audio)", pair: 1, rate: 48000, buffer: 128, midiChannel: 0,
                  midi: [{ id: "midi1", name: "Arturia MiniLab 3", on: true }, { id: "midi2", name: "loopMIDI Port", on: false }] };
  const AUDIO = { types: ["Windows Audio", "Windows Audio (Exclusive Mode)", "ASIO"], outputs: { "Windows Audio": ["Speakers (Realtek(R) Audio)", "Headphones (USB Audio)"],
                  "Windows Audio (Exclusive Mode)": ["Speakers (Realtek(R) Audio)"], ASIO: ["ASIO4ALL v2", "XR18"] }, channels: { XR18: 18 }, rates: [44100, 48000, 96000], buffers: [64, 128, 256, 512, 1024] };
  const audioWords = () => (audio.rate / 1000).toFixed(1) + " kHz \u00B7 " + audio.buffer + " samples \u00B7 " + audio.type + " \u00B7 " + audio.output
    + (audio.pair > 1 ? " \u00B7 outputs " + audio.pair + "/" + (audio.pair + 1) : "");
  // the stereo pairs of a device with more than two outputs (StandaloneAudioSupport.cpp, outputPairs)
  const outputPairs = () => { const n = AUDIO.channels[audio.output] || 2;
    return n > 2 ? Array.from({ length: Math.floor(n / 2) }, (_, i) => ({ first: 2 * i + 1, name: (2 * i + 1) + "/" + (2 * i + 2) })) : []; };
  TOPICS.prefs = () => ({
    app: !IN_HOST, audio: IN_HOST ? null : audioWords(),
    controller: "None", keyboard: prefs.keyboard, keyboardSays: "Marks your keyboard's range on the on-screen keys.",
    multicore: prefs.multicore, quality: prefs.quality, velocity: prefs.velocity,
    clock: IN_HOST ? null : prefs.clock, clockBpm: 0, theme: prefs.theme,
    mcp: IN_HOST ? null : { on: prefs.mcp, says: prefs.mcp ? "On: port 47640, 0 clients." : "Off." },
    windowSize: prefs.windowSize, windowSizes: PREF_VALUES.windowSize, windowSizeSays: "In per cent. New windows open at it. Too large here: 150, 200.", windowSizesTooLarge: [150, 200],
    valueArcs: prefs.valueArcs, popupHints: view.popupHints,
    cpu: ["Load 4 % \u00B7 peak 9 %", "8 cores \u00B7 16 threads \u00B7 4 worker threads"], version: "Version 0.35.3",
  });
  TOPICS.audio = () => (IN_HOST ? { absent: true } : {
    type: audio.type, types: AUDIO.types, output: audio.output, outputs: AUDIO.outputs[audio.type], outputChannels: audio.pair, outputPairs: outputPairs(), rate: audio.rate, rates: AUDIO.rates,
    buffer: audio.buffer, buffers: AUDIO.buffers, midiInputs: audio.midi.map((m) => Object.assign({}, m)), midiChannel: audio.midiChannel, says: audioWords(),
  });
  // the computer keys (ComputerKeys, the panel's hint line KEYS, HOLD, Velocity): the app's only
  const computer = { on: true, hold: false, velocity: 100 };
  const keysTopic = TOPICS.keys;
  // their letters on the keys they play (a US keyboard's), from C4 moved by the octave; the player's keyboard's line
  // while Preferences has a size (25 keys from C3, as the MiniLab's)
  const LETTERS = ["A", "W", "S", "E", "D", "F", "T", "G", "Y", "H", "U", "J", "K", "O", "L", "P", ";", "'"];
  const nameOfNote = (n) => NOTE_NAMES[n % 12] + (Math.floor(n / 12) - 1);
  TOPICS.keys = () => {
    const k = keysTopic(), low = 60 + 12 * (k.octave || 0);
    const range = prefs.keyboard > 0 ? { low: 48, high: 48 + prefs.keyboard - 1 } : null;
    if (range) range.says = "Your keyboard's " + prefs.keyboard + " keys: " + nameOfNote(range.low) + " to " + nameOfNote(range.high);
    // Hold is the arp's Hold while the arp is on (0.43.0, InterfaceModel::followArp): a sustain on when the arp came on
    // ends and becomes the arp's Hold, switched on
    const arp = normOf("arpEnabled") >= 0.5;
    if (arp && computer.hold) { computer.hold = false; setNorm("arpLatch", 1); }
    const hold = arp ? normOf("arpLatch") >= 0.5 : computer.hold;
    return Object.assign(k, { keyboard: range,
                              computer: IN_HOST ? null : Object.assign({}, computer, { hold, arp, letters: computer.on ? { low, each: LETTERS } : null }) });
  };

  // a layer's menu (the panel's Editor::showLayerMenu): the slot menu's row shape, a head on each row naming its column
  let layerClip = "", solo = "";
  const otherOf = (L) => (L === "A" ? "B" : "A");
  function layerMenu(L) {
    const to = otherOf(L), hasB = !layerBEmpty(), head = "Layer " + L, cards = "Copy one card to Layer " + to;
    const row = (key, name, on, note, ticked, h) => ({ key, name, dim: !on, note: note || "", ticked: !!ticked, more: false, rows: [], head: h || head });
    const rule = (h) => ({ rule: true, head: h || head });
    const rows = [row("copyAcross", "Copy to Layer " + to, true, layerEmpty(to) ? "" : "over Layer " + to), row("delete", "Delete layer", hasB), rule(),
      row("swap", "Swap A and B", hasB), row("double", "Double", true), row("octaveDown", "Other layer: octave down", true), row("octaveUp", "Other layer: octave up", true), rule(),
      row("solo", "Solo", hasB, "", solo === L), rule(),
      row("copy", "Copy layer", true), row("pasteA", "Paste into layer A", layerClip !== ""), row("pasteB", "Paste into layer B", layerClip !== "")];
    for (const p of Object.keys(TYPES).filter((k) => k[1] === L && TYPES[k] && kindOf(k) !== "masterEffect").sort())
      rows.push(row("card:" + p, nameOf(p), true, TYPES["p" + to + p.slice(2)] ? "over " + placeOf("p" + to + p.slice(2)) : "as a new card", false, cards));
    rows.push(rule(cards), row("note", "Routes and pins stay behind", false, "", false, cards));
    return { ok: true, head, rows };
  }
  function layerDo(L, key) {
    const picked = layerMenu(L).rows.find((r) => r.key === key);
    if (!picked) return { ok: false, error: "no row " + key };
    if (picked.dim) return { ok: false, error: picked.name + (picked.note ? ": " + picked.note : ": not with one layer") };
    const to = otherOf(L), copy = (from, into) => { for (const k of Object.keys(TYPES)) if (k[1] === into && kindOf(k) !== "masterEffect") delete TYPES[k];
      for (const k of Object.keys(TYPES)) if (k[1] === from && kindOf(k) !== "masterEffect") TYPES["p" + into + k.slice(2)] = TYPES[k]; };
    let words = "";
    if (key === "copyAcross") { copy(L, to); words = "Layer " + L + " copied to Layer " + to; }
    else if (key === "delete") { for (const k of Object.keys(TYPES)) if (k[1] === "B") delete TYPES[k]; if (L === "A") copy("B", "A"); view.layer = "A"; words = "Layer " + L + " deleted"; }
    else if (key === "swap") { const a = {}; for (const k of Object.keys(TYPES)) if (kindOf(k) !== "masterEffect") { a[k] = TYPES[k]; delete TYPES[k]; }
      for (const k in a) TYPES["p" + otherOf(k[1]) + k.slice(2)] = a[k]; words = "Swapped layers A and B"; }
    else if (key === "double") { copy(L, to); words = "Layer " + L + " doubled into Layer " + to; }
    else if (key === "octaveDown" || key === "octaveUp") words = "Layer " + to + " an octave " + (key === "octaveUp" ? "up" : "down");
    else if (key === "solo") { solo = solo === L ? "" : L; words = solo ? "Layer " + L + " solo" : "Solo off"; }
    else if (key === "copy") { layerClip = L; words = "Copied layer " + L; }
    else if (key === "pasteA" || key === "pasteB") { const into = key === "pasteA" ? "A" : "B"; copy(layerClip, into); words = "Pasted into layer " + into; }
    else if (key.startsWith("card:")) { const p = key.slice(5); TYPES["p" + to + p.slice(2)] = TYPES[p]; words = nameOf(p) + " copied to Layer " + to; }
    edited = true; structure();
    emit("link.notice", { words, ms: 4000 });
    return { ok: true, words };
  }

  // the Samples tab (the panel browser's, SampleChoices): Source without an All row, Family; a click puts the sample in
  // the slot the For words name, an edit of the sound
  const SAMPLE_BASE = 1 << 28;
  const SAMPLES = [["Steinway Grand", "Acoustic", "Keys", "Instruments"], ["Rhodes Mk I", "Electric", "Keys", "Instruments"], ["Cello Section", "Ensemble", "Strings", "Instruments"],
    ["Muted Trumpet", "Solo", "Brass", "Instruments"], ["Nylon Guitar", "Acoustic", "Guitars", "Instruments"], ["Choir Aahs", "Ensemble", "Voices", "Instruments"],
    ["Marimba", "Solo", "Mallets", "Instruments"], ["kick-07.wav", "", "", "Your files"], ["field-rain.flac", "", "", "Your files"]]
    .map(([name, style, family, source], k) => ({ id: SAMPLE_BASE + k, name, style, family, source }));
  const SAMPLE_FILTERS = [{ key: "source", name: "Source", all: null, values: ["Instruments", "Your files", "Recent"] },
    { key: "family", name: "Family", all: "All families", values: ["Keys", "Strings", "Brass", "Guitars", "Voices", "Mallets", "Drums"] }];
  const samplesChosen = { source: "Instruments", family: "" }, recent = [];
  const sampleIn = {}; // slot -> the sample it plays
  const sampleTarget = (L) => {
    for (const i of [1, 2, 3]) if (["Sample", "Grain"].includes(TYPES["p" + L + ".g" + i])) return { slot: "p" + L + ".g" + i, empty: false };
    for (const i of [1, 2, 3]) if (!TYPES["p" + L + ".g" + i]) return { slot: "p" + L + ".g" + i, empty: true };
    return null;
  };
  const samplesListed = () => SAMPLES.filter((s) => (samplesChosen.source === "Recent" ? recent.includes(s.id) : s.source === samplesChosen.source)
    && (!samplesChosen.family || s.family === samplesChosen.family) && (!br.search || s.name.toLowerCase().includes(br.search.toLowerCase())));
  const intoLayer = () => (br.into === 1 ? "B" : "A");
  const browserTopic = TOPICS.browser;
  // a card's browser (D442): br.card its slot ("pA.g1"), br.before what it played then; Undo puts that back. From the
  // sound's name, Undo is the edit a load replaced (br.recall); the locks made up
  let locks = "Locked: Cutoff, Glide";
  TOPICS.browser = () => {
    const t = browserTopic();
    if (!t.open) return t;
    if (br.card && !["Sample", "Grain"].includes(TYPES[br.card])) { br.card = null; br.before = null; }
    t.card = br.card ? br.card[1] + " G" + br.card.slice(-1) : null;
    t.clearLayer = br.card ? null : br.tab === "samples" ? "A" : br.into === 1 || (br.into < 0 && !layerBEmpty()) ? "B" : "A";
    // from a card, once its slot plays another than it did (LinkBridge::undoWords)
    t.undo = br.card ? (br.before && sampleIn[br.card] !== br.before ? "Undo: back to " + br.before : null) : br.recall ? "Undo: back to " + br.recall + " (edited)" : null;
    t.locks = locks;
    if (br.tab !== "samples") return t;
    const L = br.card ? br.card[1] : intoLayer(), at = br.card ? { slot: br.card, empty: false } : sampleTarget(L);
    return Object.assign(t, {
      into: L, filters: SAMPLE_FILTERS.map((f) => ({ key: f.key, name: f.name, all: f.all, values: f.values, chosen: samplesChosen[f.key] })),
      rows: samplesListed().map((s) => ({ id: s.id, name: s.name, style: s.style, family: s.family, stars: stars.get(s.name) || 0, marks: Object.values(sampleIn).includes(s.name) ? L : "", missing: "" })),
      empty: samplesListed().length === 0, loaded: -1,
      for: at ? "For " + L + " \u00B7 " + (at.empty ? "Source " + at.slot.slice(-1) + " (empty)" : nameOf(at.slot)) : "No Sample slot free in " + L,
      forHint: at ? "A click puts the sample into " + L + " \u00B7 " + (at.empty ? "Source " + at.slot.slice(-1) + ", made a Sample" : nameOf(at.slot)) + ": an edit of the sound, Revert takes it out"
                  : "Layer " + L + " has no Sample or Grain card and no empty slot: a click changes nothing",
      addFiles: samplesChosen.source === "Your files",
    });
  };
  const sampleOf = (id) => SAMPLES.find((s) => s.id === id) || null;
  const was = { tab: ACTIONS["browser.tab"], filter: ACTIONS["browser.filter"], load: ACTIONS["sound.load"], audition: ACTIONS["sound.audition"], rate: ACTIONS["sound.rate"],
                open: ACTIONS["browser.open"] };
  Object.assign(ACTIONS, {
    "prefs.set": (a) => {
      const key = String(a.key || ""), allowed = PREF_VALUES[key];
      // Pop-up hints: the view's own value, the title bar's "?" (ViewState popupHints)
      if (key === "popupHints") { if (typeof a.value !== "boolean") return { ok: false, error: key + " has no value " + a.value }; view.popupHints = a.value; return; }
      if (!allowed) return { ok: false, error: "no setting " + key };
      if ((key === "clock" || key === "mcp") && IN_HOST) return { ok: false, error: "the app's only" };
      if (!allowed.includes(a.value)) return { ok: false, error: key + " has no value " + a.value };
      prefs[key] = a.value;
    },
    "sound.reset": () => { load(0); for (const k of Object.keys(TYPES)) if (k[1] === "B") delete TYPES[k]; structure(); emit("link.notice", { words: "The default sound, layer B cleared", ms: 4000 }); },
    "audio.set": (a) => {
      if (IN_HOST) return { ok: false, error: "the host's" };
      if (a.type !== undefined) { if (!AUDIO.types.includes(a.type)) return { ok: false, error: "no device type " + a.type }; if (a.type !== audio.type) audio.pair = 1; audio.type = a.type; audio.output = AUDIO.outputs[a.type][0]; }
      if (a.outputChannels !== undefined) { if (!outputPairs().some((p) => p.first === a.outputChannels)) return { ok: false, error: "the device has no output pair from " + a.outputChannels }; audio.pair = a.outputChannels; }
      if (a.output !== undefined) { if (!AUDIO.outputs[audio.type].includes(a.output)) return { ok: false, error: "no device " + a.output }; if (a.output !== audio.output) audio.pair = 1; audio.output = a.output; }
      if (a.rate !== undefined) { if (!AUDIO.rates.includes(Number(a.rate))) return { ok: false, error: "the device has no rate " + a.rate }; audio.rate = Number(a.rate); }
      if (a.buffer !== undefined) { if (!AUDIO.buffers.includes(Number(a.buffer))) return { ok: false, error: "the device has no buffer of " + a.buffer }; audio.buffer = Number(a.buffer); }
    },
    "audio.midi": (a) => {
      if (a.channel !== undefined) { if (!Number.isInteger(a.channel) || a.channel < 0 || a.channel > 16) return { ok: false, error: "no MIDI channel " + a.channel }; audio.midiChannel = a.channel; return; }
      const m = audio.midi.find((x) => x.id === a.id); if (!m) return { ok: false, error: "no MIDI input " + a.id }; m.on = !!a.on; },
    "keys.computer": (a) => { if (IN_HOST) return { ok: false, error: "the computer keys are the app's" }; computer.on = !!a.on; if (!computer.on) computer.hold = false; },
    "keys.hold": (a) => {
      if (IN_HOST || !computer.on) return { ok: false, error: "the computer keys are off" };
      if (normOf("arpEnabled") >= 0.5) setNorm("arpLatch", a.on ? 1 : 0); else computer.hold = !!a.on; // one Hold with the arp's (0.43.0)
    },
    "layer.menu": (a) => (a.layer === "A" || a.layer === "B" ? layerMenu(a.layer) : { ok: false, error: "no layer " + a.layer }),
    "layer.do": (a) => (a.layer === "A" || a.layer === "B" ? layerDo(a.layer, String(a.key || "")) : { ok: false, error: "no layer " + a.layer }),
    "layer.clear": (a) => {
      if (a.layer !== "A" && a.layer !== "B") return { ok: false, error: "no layer " + a.layer };
      if (layerEmpty(a.layer)) return { ok: false, error: "Layer " + a.layer + " is empty" };
      for (const k of Object.keys(TYPES)) if (k[1] === a.layer && kindOf(k) !== "masterEffect") delete TYPES[k];
      edited = true; structure(); emit("link.notice", { words: "Layer " + a.layer + " cleared \u00B7 Ctrl+Z: undo", ms: 4000 });
    },
    // Add files: the app's open window (WAV, AIFF, FLAC, several); the result later as a notice
    "files.add": () => { setTimeout(() => emit("link.notice", { words: "Added 2 files to your files", ms: 4000 }), 300); return { ok: true }; },
    "browser.tab": (a) => { if (a.tab !== "samples") return was.tab(a); endAudition(); br.tab = "samples"; },
    "browser.filter": (a) => {
      if (br.tab !== "samples") return was.filter(a);
      const f = SAMPLE_FILTERS.find((x) => x.key === a.key), v = String(a.value || "");
      if (!f || (v && !f.values.includes(v)) || (!v && !f.all)) return { ok: false, error: "no filter " + a.key + " " + v };
      samplesChosen[a.key] = v;
    },
    "browser.open": (a) => {
      was.open(a);
      const id = String((a && a.id) || "");
      // what Cancel puts back: the sound as the browser opened or became the card's
      const keep = () => { br.kept = { sound, edited, types: Object.assign({}, TYPES), values: new Map(values), samples: Object.assign({}, sampleIn) }; };
      if (!id) { br.card = null; br.before = null; keep(); return; }
      const slot = id.split(".").slice(0, 2).join(".");
      if (!["Sample", "Grain"].includes(TYPES[slot])) return { ok: false, error: id + " is no card's sample" };
      endAudition();
      br.card = slot; br.before = sampleIn[slot] || null; br.tab = "samples";
      keep();
    },
    "browser.cancel": () => {
      endAudition();
      const k = br.kept;
      br.kept = null;
      if (br.open && k) {
        if (k.sound !== sound) load(k.sound);
        for (const key of Object.keys(TYPES)) delete TYPES[key];
        Object.assign(TYPES, k.types);
        values.clear(); for (const [key, v] of k.values) values.set(key, v);
        for (const key of Object.keys(sampleIn)) delete sampleIn[key];
        Object.assign(sampleIn, k.samples);
        edited = k.edited; structure();
      }
      return ACTIONS["browser.close"]();
    },
    "browser.undo": () => {
      if (br.card) { if (!br.before) return { ok: false, error: "nothing to undo here" }; sampleIn[br.card] = br.before; edited = true; structure(); return; }
      if (!br.recall) return { ok: false, error: "nothing to undo here" };
      const back = FACTORY.findIndex((s) => s.name === br.recall);
      br.recall = null;
      if (back >= 0) load(back);
    },
    "sound.load": (a) => {
      const s = sampleOf(Number(a.id));
      if (!s) {
        if (br.card) { br.into = Number(br.card[1] === "B"); br.card = null; br.before = null; }
        if (edited && soundOf(Number(a.id)) && Number(a.id) !== sound) br.recall = (soundOf(sound) || {}).name || null;
        return was.load(a);
      }
      const at = br.card ? { slot: br.card, empty: false } : sampleTarget(intoLayer());
      if (!at) return { ok: false, error: "no Sample slot free in " + intoLayer() };
      if (!br.card) { br.card = at.slot; br.before = sampleIn[at.slot] || null; }
      if (at.empty) TYPES[at.slot] = "Sample";
      sampleIn[at.slot] = s.name; if (!recent.includes(s.id)) recent.unshift(s.id);
      edited = true; structure(); emit("link.notice", { words: s.name + " in " + placeOf(at.slot), ms: 4000 });
      return { ok: true, loaded: true };
    },
    "sound.audition": (a) => { const s = sampleOf(Number(a.id)); if (!s) return was.audition(a); br.playing = br.playing === s.id ? -1 : s.id; },
    "sound.rate": (a) => { const s = sampleOf(Number(a.id)); if (!s) return was.rate(a);
      const k = Math.max(1, Math.min(5, Number(a.stars) || 1)), now = (stars.get(s.name) || 0) === k ? 0 : k; stars.set(s.name, now); return { ok: true, stars: now }; },
    // a sample row's menu (SampleTab.h rowMenu): Load into layer A and B, the slot each fills at the right or why none;
    // Show in folder for the player's own file, dim on a built-in one
    "sample.menu": (a) => {
      const s = sampleOf(Number(a.id));
      if (!s) return { ok: false, error: "no sample " + a.id };
      const load = (L) => { const at = sampleTarget(L); return { key: "load" + L, name: "Load into layer " + L, dim: !at, note: at ? L + " G" + at.slot.slice(-1) : "no slot free" }; };
      const own = s.source === "Your files";
      return { ok: true, head: s.name, rows: [load("A"), load("B"), { rule: true }, { key: "show", name: "Show in folder", dim: !own, note: own ? "" : "built in" }] };
    },
    "sample.do": (a) => {
      const s = sampleOf(Number(a.id)), key = String(a.key || "");
      if (!s) return { ok: false, error: "no sample " + a.id };
      if (key === "show") {
        if (s.source !== "Your files") return { ok: false, error: "Show in folder: built in" };
        emit("link.notice", { words: s.name + " shown in its folder", ms: 4000 }); // the app's file window; none here
        return { ok: true, done: true };
      }
      const L = key === "loadA" ? "A" : key === "loadB" ? "B" : "";
      if (!L) return { ok: false, error: "no row " + key };
      const at = sampleTarget(L);
      if (!at) return { ok: false, error: "Load into layer " + L + ": no slot free" };
      endAudition();
      if (at.empty) TYPES[at.slot] = "Sample";
      sampleIn[at.slot] = s.name; if (!recent.includes(s.id)) recent.unshift(s.id);
      edited = true; structure(); emit("link.notice", { words: s.name + " in " + placeOf(at.slot), ms: 4000 });
      return { ok: true, done: true };
    },
  });

  // ---- the calls and the tick -----------------------------------------------------------------------------------------
  function emit(event, payload) { for (const fn of listeners[event] || []) fn(payload); }
  const gestures = { open: new Set(), before: null, steps: [] };
  const CALLS = {
    linkWatch: (ids) => { const out = {}; for (const id of [].concat(ids || [])) { watched.add(id); out[id] = describe(id); sentDescriptions.set(id, out[id]); } return out; },
    linkUnwatch: (ids) => { for (const id of [].concat(ids || [])) watched.delete(id); },
    linkSet: (vals) => { for (const id in vals || {}) { if (id === "chord.learn" && vals[id] < 0.5) endLearnKeys(true); setNorm(id, vals[id]); } },
    linkSetText: (id, text) => {
      if (absent(id)) return { id, absent: true };
      const place = TRAVELS[id] ? travelPlaceOfText(id, text) : null;
      const n = place === null ? normForText(id, text) : null;
      if (place !== null) moveTravel(id, place); else if (n !== null) setNorm(id, n);
      dirty.delete(id);
      return valueOf(id);
    },
    // a setting's gesture: the gestures that overlap are one step, counted when the last ends having changed something
    // (gestureSteps, for a check; the synth's undo holds them, the made-up undo only the pictures')
    linkBegin: (id) => { if (!gestures.open.size) gestures.before = snapshot([...settings.keys()]); gestures.open.add(id); },
    linkEnd: (id) => {
      if (!gestures.open.delete(id) || gestures.open.size) return;
      const after = snapshot([...settings.keys()]);
      const ids = [...after.keys()].filter((k) => after.get(k) !== gestures.before.get(k));
      if (ids.length) gestures.steps.push(ids);
    },
    linkReset: (id) => { if (!absent(id)) { values.delete(id); dirty.add(id); } },
    linkSubscribe: (names) => { const out = {}; for (const n of [].concat(names || [])) { if (!TOPICS[n]) { out[n] = { absent: true }; continue; } const d = TOPICS[n](); subscribed.set(n, JSON.stringify(d)); if (PATCHED.has(n)) sentEntries.set(n, entriesOf(d)); out[n] = d; } return out; },
    linkUnsubscribe: (names) => { for (const n of [].concat(names || [])) subscribed.delete(n); },
    linkAction: (name, args) => { const a = ACTIONS[name]; if (!a) return { ok: false, error: "no action " + name }; return a(args || {}) || { ok: true }; },
    linkList: () => ({ topics: Object.keys(TOPICS).sort(), actions: Object.keys(ACTIONS).sort() }),
    ready: () => {}, pong: () => {}, report: () => {},
  };

  /* A topic sent as a patch, as LinkBridge's tick sends it (entriesOf): each object field's entries changed since the
     last sent, any other field whole when it changed, `gone` those no longer there (a whole field by its name, no keys);
     the subscribe's answer is the whole. The live ones too, compared as any: in silence nothing after the first. */
  const PATCHED = new Set(["pictures", "meters", "scope", "live"]), sentEntries = new Map();
  function entriesOf(d) {
    const out = new Map();
    for (const field in d || {}) {
      if (d[field] && typeof d[field] === "object" && !Array.isArray(d[field])) for (const key in d[field]) out.set(field + "/" + key, JSON.stringify(d[field][key]));
      else out.set(field, JSON.stringify(d[field] === undefined ? null : d[field]));
    }
    return out;
  }
  function patchOf(name, d) {
    const entries = entriesOf(d), sent = sentEntries.get(name) || new Map(), patch = { patch: true }, gone = {};
    for (const [where, text] of entries) if (sent.get(where) !== text) {
      if (!where.includes("/")) { patch[where] = d[where] === undefined ? null : d[where]; continue; }
      const [field, key] = [where.slice(0, where.indexOf("/")), where.slice(where.indexOf("/") + 1)];
      if (!patch[field] || typeof patch[field] !== "object" || Array.isArray(patch[field])) patch[field] = {};
      patch[field][key] = d[field][key];
    }
    for (const where of sent.keys()) if (!entries.has(where)) {
      const field = where.includes("/") ? where.slice(0, where.indexOf("/")) : where;
      gone[field] = gone[field] || [];
      if (where.includes("/")) gone[field].push(where.slice(where.indexOf("/") + 1));
    }
    if (Object.keys(gone).length) patch.gone = gone;
    sentEntries.set(name, entries);
    return patch;
  }

  const idleSent = new Map(), routesMoved = [];
  let ticks = 0;
  function tick() {
    const vals = {}, tops = {};
    // four times a second the idle words of every watched setting, as the synth's slow pass
    if (++ticks % 15 === 0) for (const id of watched) if (!absent(id) && idleSent.get(id) !== idleOf(id)) dirty.add(id);
    // Volume's text with its boost, in the boost's tick
    for (const id in TRAVELS) if (dirty.has(TRAVELS[id].setting)) dirty.add(id);
    // a route made, moved or gone: the words of what it moves ("mod: ...") and of the steps (their notes)
    for (const r of routesMoved.concat(routes.filter((x) => dirty.has(x.key + ".amount")))) {
      for (const id of pitchOf(r.to) ? pitchKnobs(r.to) : [r.to]) if (settings.has(id)) dirty.add(id);
      for (let i = 1; i <= 16; i++) dirty.add(`p${r.layer}.step.s${i}`);
    }
    routesMoved.length = 0;
    for (const id of dirty) if (watched.has(id) && !absent(id)) { vals[id] = valueOf(id); idleSent.set(id, vals[id].idle); }
    dirty.clear();
    for (const [name, last] of subscribed) {
      const d = TOPICS[name]();
      const text = JSON.stringify(d);
      if (text !== last) { subscribed.set(name, text); tops[name] = PATCHED.has(name) ? patchOf(name, d) : d; }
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
        // the page's events, as the synth's listeners take them (LinkBridge addTo): a turn later, no answer
        send: (event, p) => Promise.resolve().then(() => {
          const by = { linkSet: () => CALLS.linkSet(p.values), linkBegin: () => CALLS.linkBegin(p.id), linkEnd: () => CALLS.linkEnd(p.id),
                       linkReset: () => CALLS.linkReset(p.id), linkUnwatch: () => CALLS.linkUnwatch(p.ids), linkUnsubscribe: () => CALLS.linkUnsubscribe(p.names),
                       linkMove: () => CALLS.linkAction(p.name, { norm: p.norm }) };
          if (by[event]) by[event]();
        }),
      };
    },
    settingsKnown: () => settings.size,
    // the pictures' undo steps so far (their key and handle), for a check
    pictureSteps: () => doneSteps.map((h) => h.what),
    // the settings' gesture steps so far, each the ids it changed (overlapping gestures one step), for a check
    gestureSteps: () => gestures.steps.map((ids) => ids.slice()),
    // the synth's menu is C++'s (menu.show opens nothing here): its rows that answer the page, by hand from the
    // console or a check. menuRow(id, "learn"): MIDI learn waits for it; menuRow(id, "rename"): Rename… types its name
    // on the page; controllerMoved(): the learn hears a control
    menuRow(id, row) {
      if (row === "learn") { learnId = id; emit("link.notice", { words: "MIDI learn " + ((settings.get(id) || {}).name || id) + ": turn a knob right, then left · Esc: cancel", ms: 0 }); }
      if (row === "rename") emit("link.type", { id, text: "Macro " + id.slice(-1), action: "macro.rename", maxLength: 12 });
      if (row === "setup") ACTIONS["controller.open"](); // MIDI controller setup…: the page's box opens (the topic controller)
      // menuRow("arpEnabled" or "arpLatch", "lockArpHold"): Lock Arp and Hold, or Unlock; the browser's foot names the locks
      if (row === "lockArpHold" && (id === "arpEnabled" || id === "arpLatch")) {
        const both = ", Arp, Hold", locking = !locks.endsWith(both);
        locks = locking ? locks + both : locks.slice(0, -both.length);
        emit("link.notice", { words: locking ? "Arp and Hold: locked, they keep their values when a sound loads" : "Arp and Hold: unlocked", ms: 4000 });
      }
      // menuRow(id, "modulate"): Modulate with › LFO 1 on it, a matrix row of its layer at +25 % (a pitch's as a drop's, and
      // the one there already if there is one); the page opens the setting's routes beside its knob (route.made)
      if (row === "modulate") {
        const pitched = pitchOf(id), there = pitched && routeOn(id.charAt(1), src("Voice LFO 1"), id);
        const key = there ? there.key : addRoute(id, src("Voice LFO 1"));
        if (!pitched) values.set(key + ".amount", 0.625);
        emit("route.made", { key, id });
      }
    },
    // a menu of the synth's open over the page, or closed (link.menu), for a check: synthMenu(true), synthMenu(false)
    synthMenu(open) { emit("link.menu", { open: !!open }); },
    // a route's Source, Scaled by or Curve menu by hand: routeMenu(key, "curve", 2), as a pick there
    routeMenu(key, field, value) { return ACTIONS["route.set"]({ key, field, value }); },
    // the browser's row menu by hand: browserRow(id, "rename" | "delete" | "A" | "B")
    browserRow(id, row) {
      const s = soundOf(Number(id));
      if (!s) return;
      if (row === "rename" && id >= MINE_BASE) br.ask = { what: "rename", id: s.id, name: s.name };
      if (row === "delete" && id >= MINE_BASE) br.ask = { what: "delete", id: s.id, name: s.name, bin: "Recycle Bin" };
      if (row === "A" || row === "B") { endAudition(); load(s.id); }
    },
    controllerMoved() {
      // the guided setup's step hears it: saved at once, the next step after a moment, as the synth's
      if (ct.step >= 0) {
        const at = ct.step;
        ct.mapped[STEP_NAMES[at]] = "CC " + (21 + at) + " ch 1";
        ct.heard = "Got it: " + ct.mapped[STEP_NAMES[at]] + ".";
        const shown = ++advance;
        setTimeout(() => { if (advance === shown) goStep(at + 1); }, 900);
        return;
      }
      // a learned row's Learn: the row takes the control, its range kept
      const row = ct.learned.find((l) => l.id === listeningRow);
      if (row) { row.control = "CC 22 ch 1"; listeningRow = ""; return; }
      if (!learnId) return;
      emit("link.notice", { words: ((settings.get(learnId) || {}).name || learnId) + ": CC 74 ch 1", ms: 6000 });
      learnId = "";
    },
  };
})();
