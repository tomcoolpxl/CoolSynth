/* Four looks beside Ice and Fresh (0.42.0; docs/design/screen.md, "The looks"): Graphite, Studio, Ember and Prism,
   chosen in Preferences' Theme row as Ice and Fresh are. Each is a whole token set made from its own palette by tokens()
   below: every colour of the app's looks (the facts' colours), the section colours, the panel looks' colour styles
   (panel-looks.js) and the knob caps. The sizes, fonts and drawing stay Ice's (a light look) or Fresh's (a dark one).
   Registered as "panel-<name>", the name the synth saves (SynthAudioProcessor's panelThemeNames); the start word
   theme=<name> on the made-up synth opens in one, compare.html?theme=all shows them side by side. */
(function () {
const looks = (window.CS_LOOKS = window.CS_LOOKS || {});

// a colour at an opacity, as #rrggbbaa
const alpha = (hex, a) => hex + Math.round(a * 255).toString(16).padStart(2, "0");

/* A palette's roles:
   desk, panel, plate, strip      the window's edge, the face, a card's plate, a lane's ground (lanes: per section)
   line, ink, dim, off            hair lines; the words; the second words; idle and off words
   well, wellInk, wellDim         the dark screens and their words; wellOff a missing row's words there (4.5:1 when chosen)
   hueWordsL                      words in a hue: their oklch lightness at most this (light looks), at least it (dark)
   top, topInk, topDim            the title bar's controls and words
   button, buttonInk, tabOn, tabOnInk, picked   a button; a chosen one; the picked layer and the chosen chip's plate
   track, pointer, cap, capShadow the knob's track, its pointer and its cap
   source ... seq                 the section hues on a dark well; onPlate: the ones drawn on a pale plate
   amber, amberInk, alarm         a warning, its words, a fault; meterOver the meter past full, boost Volume past 0 dB
   float, floatEdge               a dialog's and a large view's plate and edge
   macros                         the eight macro colours */
function tokens(p) {
  const light = p.light, onPlate = p.onPlate || {}, lanes = p.lanes || {};
  const hue = (k) => onPlate[k] || p[k];
  const colours = {
    desk: p.desk, panel: p.panel, panelEdge: p.desk, plate: p.plate, plateEdge: p.line, line: p.line,
    ink: p.ink, dim: p.dim, number: p.ink, numberOnKnob: p.ink,
    screen: p.well, barGround: p.well, barFill: "#00000000",
    knobLit: p.cap, knobMid: p.cap, knobDark: p.cap, knobEdge: p.knobEdge, pointer: p.pointer,
    tick: p.dim, paleLine: p.dim, trace: p.line,
    lampOn: p.lamp, lampOff: p.off, onTag: p.tagInk,
    alarm: p.alarm, alarmOnDark: p.alarmOnDark,
    source: p.source, filter: p.filter, effect: p.effect, valueBand: p.valueBand, envelope: p.envelope, lfo: p.lfo,
    strip: p.strip, panelLit: "#00000000", live: p.ink, floatShadow: alpha(p.shadow, light ? 0.45 : 0.6),
    boxEdge: p.floatEdge, capTop: p.plate, capBottom: p.plate, capEdge: "#00000000", capInk: p.ink,
    capLit: "#00000000", capDrop: "#00000000",
    wellEdge: p.well, wellInk: p.wellInk, wellName: p.wellInk, wellUnit: p.wellDim, wellHint: p.wellDim,
    lensOn: p.source, lensHalo: "#00000000", selection: alpha(p.source, 0.22), dash: alpha(p.ink, 0.36),
    keysGround: p.keysGround, whiteKeyTop: p.whiteKey, whiteKeyBottom: p.whiteKey, blackKey: p.blackKey,
    glassGround: p.well, glassScreen: p.well, glassInk: p.wellInk, glassAmber: "#00000000", glassTagInk: p.tagInk,
    glassSource: p.source, glassFilter: p.filter, glassEffect: p.effect, glassAmp: p.amp,
    hotTop: p.ink, hotBottom: p.ink, hotEdge: p.ink, hotInk: p.inkOnInk,
    stripe: light ? alpha(p.shadow, 0.045) : "#ffffff08", barFill2: p.line, screenInk: p.wellInk, barTint: alpha(p.source, 0.3),
    cellNumber: light ? p.amber : p.source, cellRing: p.ink, cellDot: light ? p.ink : p.dim, cellDotRim: light ? p.plate : p.well,
    socket: light ? alpha(p.shadow, 0.12) : "#0000004c",
    well: p.well, wellDim: p.wellDim, offInk: p.off, amp: p.amp, track: p.track, knobCap: p.cap, hair: p.line,
    floatGround: p.float, raisedInner: light ? p.ink : p.dim, raisedOuter: light ? p.float : p.well,
    sideTabPlate: p.float, sideTabEdge: light ? p.floatEdge : p.off,
    topInk: p.topInk, topDim: p.topDim, topButton: p.top,
    button: p.button, buttonInk: p.buttonInk, buttonEdge: "#00000000", tabOn: p.tabOn, tabOnInk: p.tabOnInk,
    ringEnvelope: hue("envelope"), ringLfo: hue("lfo"), amber: p.amber, amberInk: p.amberInk, red: p.alarm, logoSecond: "#ffffff",
    laneSources: lanes.sources || p.strip, laneFilters: lanes.filters || p.strip, laneEffects: lanes.effects || p.strip,
    laneAmp: lanes.amp || p.strip, laneModulation: lanes.modulation || p.strip,
    labelInk: p.tagInk, keyRange: p.filter, thumb: p.thumb, thumbEdge: p.well,
    amberOnWell: p.amberOnWell, keyOffWell: p.keyOffWell,
    barTrack: p.track, barAmber: p.amberOnWell, barTick: "#ffffff", barMark: p.wellDim,
    meterTrack: p.track, meterFill: p.wellDim, meterAmber: p.amberOnWell, meterTick: p.wellInk, meterOver: p.meterOver,
    laneModulationHue: p.lfo, laneEnvelopeHue: p.envelope, laneIdle: p.laneIdle, laneIdleInk: p.tagInk,
    lfoOnPlate: hue("lfo"), envelopeOnPlate: hue("envelope"),
    labelFill: p.labelFill, levelFill: p.wellDim, shadowInk: p.shadow, dotRing: p.dotRing, optionOffInk: p.off,
    fadersLine: p.line, smallFill: p.small, combineFill: p.combine, combineOffFill: p.combineOff, offArc: p.offArc,
    envelopeArc: p.envelope, plateLine: light ? alpha("#ffffff", 0.7) : "#ffffff12", page: p.desk,
    plusFill: p.strip, plusDash: p.floatEdge, plusInk: p.dim, pinnedPlace: p.pinned, pinnedEmptyFill: p.line,
    pinnedEmptyDots: p.offArc, badgeInk: p.tabOnInk, seqHue: p.seq, volumeFill: p.effect, nameWell: p.top,
    scopeTrace: p.amp, arp: p.arp, seqOnPlate: hue("seq"), ringSeq: hue("seq"), picked: p.picked
  };
  p.macros.forEach((m, i) => { colours["macro" + (i + 1)] = m; });

  const sectionColours = {
    source: { tag: p.source, arc: hue("source"), well: p.source, ground: colours.laneSources },
    filter: { tag: p.filter, arc: hue("filter"), well: p.filter, ground: colours.laneFilters },
    effect: { tag: p.effect, arc: hue("effect"), well: p.effect, ground: colours.laneEffects },
    envelope: { tag: p.envelope, arc: hue("envelope"), well: p.amp, ground: colours.laneAmp },
    amp: { tag: p.amp, arc: p.amp, ground: colours.laneAmp },
    modulation: { tag: p.lfo, arc: hue("lfo"), well: p.lfo, ground: colours.laneModulation },
    arp: { tag: p.arp, arc: hue("arp"), well: p.arp },
    chord: { tag: p.arp, arc: hue("arp"), well: p.arp },
    seq: { tag: p.seq, arc: hue("seq"), well: p.seq }
  };

  const shade = alpha(p.shadow, light ? 0.3 : 0.4), lip = light ? ", inset 0 1px 0 " + alpha("#ffffff", 0.6) : "";
  const styles = {
    // the plain knobs' arcs (Pinned, the Layer row, Always): a colour of no section, apart from the track and the plate
    plainArc: p.plainArc,
    topUnitInk: p.topInk, topReadInk: p.topDim,
    cardShadow: "0 1px 2px " + shade + lip, buttonShadow: "0 1px 2px " + shade + lip,
    floatShadow: "0 8px 24px " + alpha(p.shadow, light ? 0.45 : 0.6), moreShadow: "0 4px 14px " + alpha(p.shadow, 0.35),
    stripShadow: light ? "3px 0 5.5px -3px " + alpha(p.shadow, 0.6) : "none",
    lookStripShadow: light ? "1.5px 0 2px -0.5px " + alpha(p.shadow, 0.25) + ", 4px 0 6px -3px " + alpha(p.shadow, 0.45) : "none",
    dotShadow: light ? "0.5px 0.75px 1.5px " + alpha(p.shadow, 0.25) + ", -1px -1px 1.5px " + alpha("#ffffff", 0.8) : "0 1px 3px " + alpha(p.shadow, 0.6),
    cardDotEdge: p.dotRing, dotRing: p.dotRing,
    screenFill: p.screenFill, screenBorder: "1px solid transparent", screenDrawShift: "-1px -1px",
    stripMode: p.stripMode || (light ? "fill" : "words"), lanePlainStrip: light ? p.labelFill : p.ink,
    labelFill: p.labelFill, pinnedGround: p.pinned,
    offArc: p.offArc, offLabel: p.off, offName: light ? p.ink : p.off,
    smallFill: p.small, pillFill: p.well, pillShadow: "inset 0 1px 2px " + alpha("#000000", 0.5),
    pillOffInk: p.off, pillOnInk: p.ink,
    chipFill: p.well, chainBarFill: p.wellDim, scopeWhoInk: p.dim, fadersLine: p.line,
    pinFill: p.pinned, pinTagFill: p.well, pinPlusEdge: "2px dotted " + p.offArc,
    pinCircle: "var(--cs-tab-on)", pinNoInk: "var(--cs-tab-on-ink)",
    combineFill: p.combine, combineOffFill: p.combineOff, combineDotOff: p.combineOff, combineSumFill: p.combineOff,
    combineFootInk: p.wellInk,
    addFill: p.strip, addEdge: alpha(p.floatEdge, 0.7), addInk: p.dim, lookAddEdge: p.floatEdge,
    tileFill: p.screenFill.split(" padding-box")[0], tileChosenFill: p.screenFill.split(" padding-box")[0],
    tileChosenRing: "0 0 0 2px " + p.ink, tileInk: p.wellInk,
    hintInk: p.hint, playPill: p.small, playPillRing: p.dim, playPillInk: p.ink,
    insetShadow: "inset 0 1px 2px " + alpha("#000000", light ? 0.24 : 0.5),
    groove: light ? p.line : p.well, grooveFill: p.grooveFill, grooveLip: light ? "0 1px 0 " + alpha("#ffffff", 0.75) : "0 1px 0 " + alpha("#ffffff", 0.07),
    grooveShade: "inset 0 1px 2px " + alpha("#000000", light ? 0.4 : 0.6), grooveTick: p.dim, grooveZero: p.ink,
    grooveBoost: p.boost, boost: p.boost,
    capFillDark: p.faderCap, faderCapEdge: p.well, faderCapInk: p.faderCapInk,
    capLift: "inset 0 1px 0 " + alpha("#ffffff", 0.22) + ", 0 2px 3px " + alpha(p.shadow, 0.45),
    chainPlus: p.dim, chainMark: p.dim, buttonDimInk: p.off,
    // the parts the C++ panel's look draws (panel-look.css): the title bar's buttons and lamps, the wheels' names, a
    // lamp switch's idle name and its line when on
    navButton: p.navButton, navLampOn: p.navLamp, navLampOff: p.off, navLampGlow: "0 0 5px " + alpha(p.navLamp, 0.7),
    pickedInk: p.pickedInk, chosenInk: p.desk, wheelNameInk: p.wellDim,
    lampIdleName: p.off, arpOnPlate: hue("arp"),
    hueWordsCap: light ? p.hueWordsL : 1, hueWordsFloor: light ? 0 : p.hueWordsL, wellOffInk: p.wellOff,
    // the lanes' pictures (Ice's and Fresh's grain) are in those looks' own colours: a palette look's lanes are its flat ground
    patternOpacity: 0
  };
  const knobStyle = { capFill: p.capFill, capShadow: p.capShadow };
  const smallCap = { capFill: p.capFill, capShadow: p.smallCapShadow };
  return { colours, sectionColours, styles, knobStyle, knobVariants: { always: smallCap, pin: smallCap } };
}

/* A look made from a palette, over Ice's drawing (light) or Fresh's (dark). */
function look(name, label, idea, p) {
  const base = looks[p.light ? "panel-ice" : "panel-fresh"], t = tokens(p);
  looks["panel-" + name] = {
    extends: p.light ? "ice" : "fresh", light: p.light, label, idea,
    colours: t.colours, sectionColours: t.sectionColours,
    styles: Object.assign({}, base.styles, t.styles),
    measures: base.measures,
    knobStyle: Object.assign({}, base.knobStyle, t.knobStyle),
    knobVariants: { always: Object.assign({}, base.knobVariants.always, t.knobVariants.always),
                    pin: Object.assign({}, base.knobVariants.pin, t.knobVariants.pin) },
    images: base.images
  };
}

// the knob caps: a light cap lit from the top left, a dark one; the shadows in the look's shadow colour
const lightCap = (top, mid, low, shadow) => ({
  capFill: `linear-gradient(315deg, ${low} 0%, ${mid} 50%, ${top} 100%)`,
  capShadow: `inset .0244em .0244em .0183em ${top}, inset -.0244em -.0244em .0366em ${alpha(shadow, 0.16)}, .0244em .0366em .0854em ${alpha(shadow, 0.14)}, .195em .244em .439em ${alpha(shadow, 0.34)}`,
  smallCapShadow: `inset .5px .5px .5px ${top}, .5px .5px 1px ${alpha(shadow, 0.14)}, 2.2px 2.8px 5px ${alpha(shadow, 0.34)}`
});
const darkCap = (low, mid, top) => ({
  capFill: `linear-gradient(135deg, ${low} 0%, ${mid} 50%, ${top} 100%)`,
  capShadow: "inset .0244em .0244em .0183em rgba(255,255,255,.18), inset -.0244em -.0244em .0366em rgba(0,0,0,.3), .0244em .0366em .0854em rgba(0,0,0,.35), .195em .244em .439em rgba(0,0,0,.4)",
  smallCapShadow: "inset .5px .5px .5px rgba(255,255,255,.18), 2.2px 2.8px 5px rgba(0,0,0,.4)"
});
// a screen's glass: the well's colour lit from the top left, in a rim of the same light
const glass = (lit, mid, deep, rimLit, rimMid) =>
  `linear-gradient(135deg,${lit} 0%,${mid} 40%,${deep} 100%) padding-box, linear-gradient(135deg,${rimLit} 0%,${rimMid} 45%,${deep} 100%) border-box`;

/* Graphite: a hardware panel of warm dark grey metal with cream screen-printed words and calm, low-saturation hues
   (dusty rose, ochre, sage, lavender, mustard, steel blue): colour only where it means something. */
look("graphite", "Graphite", "A hardware panel: warm grey metal, cream words, muted hues.", Object.assign({
  light: false,
  desk: "#121211", panel: "#2c2c29", plate: "#3b3b37", strip: "#33332f", line: "#57574f",
  ink: "#efe9da", dim: "#bfb9a9", off: "#a6a193", hint: "#aaa496", tagInk: "#1a1a18", inkOnInk: "#1a1a18",
  well: "#161614", wellInk: "#efe9da", wellDim: "#aaa496", keyOffWell: "#6a675f", wellOff: "#a19b8d", hueWordsL: 0.81,
  top: "#21211f", topInk: "#efe9da", topDim: "#aaa496", navButton: "#353531", navLamp: "#f2e2b8", pickedInk: "#efe9da",
  button: "#4a4a45", buttonInk: "#efe9da", tabOn: "#efe9da", tabOnInk: "#1a1a18", picked: "#5a5340",
  track: "#1c1c1a", pointer: "#efe9da", cap: "#6b6a62", knobEdge: "#6b6a62",
  source: "#d08ca0", filter: "#e0985a", effect: "#6cbcc0", envelope: "#a594e0", lfo: "#e6d27a", arp: "#90d0f8", seq: "#b0d8c0",
  valueBand: "#d08ca0", plainArc: "#efe9da", lamp: "#e0a46a", amp: "#efe9da",
  amber: "#e2ac52", amberInk: "#1a1a18", alarm: "#f0647a", alarmOnDark: "#f0647a", amberOnWell: "#e8b565",
  meterOver: "#e8b565", boost: "#e6b35c",
  float: "#3b3b37", floatEdge: "#6b6a62", shadow: "#000000",
  keysGround: "#121211", whiteKey: "#e9e4d6", blackKey: "#1a1a18", thumb: "#e9e4d6",
  laneIdle: "#8f8a7d", labelFill: "#efe9da", dotRing: "#161614", small: "#4a4a45", pinned: "#33332f",
  combine: "#5a3a3e", combineOff: "#45453f", offArc: "#6f6b62", grooveFill: "#8f8a7d", faderCap: "linear-gradient(to bottom, #55554f 0%, #3a3a36 48%, #262624 100%)", faderCapInk: "#efe9da",
  screenFill: glass("#3e3e39", "#1d1d1b", "#0a0a09", "#7a786e", "#3a3a35"),
  macros: ["#86a8d8", "#9cc37a", "#7cc0c8", "#c88ac0", "#e0909a", "#d8a582", "#d4cc78", "#80c8a4"]
}, darkCap("#4a4a44", "#6e6d65", "#9a988d")));

/* Prism: colourful: a deep indigo dark where each lane's ground is tinted with its section's hue, so the sections
   read as coloured zones before a word is read; vivid hues. */
look("prism", "Prism", "Colourful: deep indigo, each lane tinted with its section's hue.", Object.assign({
  light: false,
  desk: "#0a0918", panel: "#131129", plate: "#221f42", strip: "#1a1836", line: "#3e3a6e",
  lanes: { sources: "#2c1838", filters: "#2e2023", effects: "#14293a", amp: "#231d46", modulation: "#2b2626" },
  ink: "#f4f1ff", dim: "#c3bde6", off: "#8b84b3", hint: "#aaa3d2", tagInk: "#100e22", inkOnInk: "#100e22",
  well: "#08071a", wellInk: "#f4f1ff", wellDim: "#aaa3d2", keyOffWell: "#625d85", wellOff: "#928bb9", hueWordsL: 0.7,
  top: "#1b1838", topInk: "#f4f1ff", topDim: "#aaa3d2", navButton: "#2a2652", navLamp: "#c4f0ff", pickedInk: "#f4f1ff",
  button: "#2d2957", buttonInk: "#f4f1ff", tabOn: "#f4f1ff", tabOnInk: "#100e22", picked: "#3d3484",
  track: "#0c0b22", pointer: "#f4f1ff", cap: "#4a4580", knobEdge: "#4a4580",
  source: "#ff4fa8", filter: "#ff9636", effect: "#2fe6c2", envelope: "#a07cff", lfo: "#ffe04a", arp: "#6fd8ff", seq: "#b8f8a8",
  valueBand: "#ff4fa8", plainArc: "#f4f1ff", lamp: "#ff4fa8", amp: "#f4f1ff",
  amber: "#ffb020", amberInk: "#100e22", alarm: "#ff6f6f", alarmOnDark: "#ff6f6f", amberOnWell: "#ffbd5c",
  meterOver: "#ffbd5c", boost: "#ff9636",
  float: "#221f42", floatEdge: "#4e4890", shadow: "#000000",
  keysGround: "#0a0918", whiteKey: "#efedfa", blackKey: "#100e22", thumb: "#efedfa",
  laneIdle: "#8b84b3", labelFill: "#f4f1ff", dotRing: "#08071a", small: "#2d2957", pinned: "#1a1836",
  combine: "#5a1d4a", combineOff: "#2d2957", offArc: "#5f5990", grooveFill: "#aaa3d2", faderCap: "linear-gradient(to bottom, #3e3a6e 0%, #26234a 48%, #16142e 100%)", faderCapInk: "#f4f1ff",
  screenFill: glass("#2e2a5a", "#141230", "#05040f", "#8a84c8", "#36326a"),
  macros: ["#6fb0ff", "#9fe070", "#70e0f0", "#ff6ff0", "#ff86a8", "#ffb488", "#f4ec6a", "#70f0b8"]
}, darkCap("#2a2652", "#48437e", "#6f69aa")));

/* Studio, after Live: flat neutral greys with no tint, crisp black words; the chosen and the lit in a warm orange
   with black words, the picked in a pale blue; the section hues as a clip palette, bright and a little pastel. */
look("studio", "Studio", "After Live: flat neutral greys, black words, orange for on, a clip palette.", Object.assign({
  light: true,
  desk: "#161616", panel: "#a8a8a8", plate: "#c4c4c4", strip: "#9a9a9a", line: "#858585",
  ink: "#0f0f0f", dim: "#2c2c2c", off: "#4f4f4f", hint: "#b0b0b0", tagInk: "#0f0f0f", inkOnInk: "#ffffff",
  well: "#1b1b1b", wellInk: "#eaeaea", wellDim: "#a6a6a6", keyOffWell: "#666666", wellOff: "#a1a1a1", hueWordsL: 0.4,
  top: "#2e2e2e", topInk: "#eaeaea", topDim: "#a6a6a6", navButton: "#424242", navLamp: "#ffc266", pickedInk: "#0f0f0f",
  button: "#e0e0e0", buttonInk: "#0f0f0f", tabOn: "#ffa21f", tabOnInk: "#0f0f0f", picked: "#9fcbe8",
  track: "#121212", pointer: "#0f0f0f", cap: "#dcdcdc", knobEdge: "#808080",
  source: "#ff6b8f", filter: "#ffa32a", effect: "#60e8d0", envelope: "#9a74ff", lfo: "#f7e04a", arp: "#6cc4ff", seq: "#588018",
  onPlate: { source: "#c62a55", filter: "#b05a00", effect: "#00796a", envelope: "#6f45e0", lfo: "#7f6800", arp: "#2f86d8", seq: "#3f7a00" },
  valueBand: "#c62a55", plainArc: "#e07800", lamp: "#ffa21f", amp: "#f2f2f2",
  amber: "#8a4c00", amberInk: "#ffffff", alarm: "#a3140a", alarmOnDark: "#ff6a58", amberOnWell: "#ffb34d",
  meterOver: "#8a4c00", boost: "#ffa21f",
  float: "#d2d2d2", floatEdge: "#5e5e5e", shadow: "#000000",
  keysGround: "#161616", whiteKey: "#ececec", blackKey: "#161616", thumb: "#ececec",
  laneIdle: "#8a8a8a", labelFill: "#e6e6e6", dotRing: "#1b1b1b", small: "#b6b6b6", pinned: "#9a9a9a",
  combine: "#e0a6b4", combineOff: "#b6b6b6", offArc: "#6a6a6a", grooveFill: "#f2f2f2", faderCap: "linear-gradient(to bottom, #4a4a4a 0%, #2a2a2a 48%, #1b1b1b 100%)", faderCapInk: "#f2f2f2",
  screenFill: glass("#4a4a4a", "#1f1f1f", "#080808", "#bcbcbc", "#5a5a5a"),
  macros: ["#1f6fe0", "#1f8a36", "#0a7fa6", "#c81ac0", "#d8304e", "#96582a", "#7d7d00", "#008f66"]
}, lightCap("#f2f2f2", "#dcdcdc", "#b8b8b8", "#000000")));

/* Ember, after Bitwig: neutral dark greys without a blue tint, an orange that marks what is on and chosen, the
   sections in its signal colours: the sources red, the filters amber, the effects turquoise, the envelopes purple,
   the modulators blue, the Arp and Chord yellow, the step sequencer green. */
look("ember", "Ember", "After Bitwig: neutral dark greys, orange for on, signal colours by kind.", Object.assign({
  light: false,
  desk: "#101010", panel: "#1c1c1c", plate: "#2a2a2a", strip: "#232323", line: "#3e3e3e",
  ink: "#e8e8e8", dim: "#ababab", off: "#909090", hint: "#a0a0a0", tagInk: "#101010", inkOnInk: "#101010",
  well: "#141414", wellInk: "#e8e8e8", wellDim: "#a0a0a0", keyOffWell: "#5f5f5f", wellOff: "#9b9b9b", hueWordsL: 0.74,
  top: "#1f1f1f", topInk: "#e8e8e8", topDim: "#a0a0a0", navButton: "#303030", navLamp: "#ffb070", pickedInk: "#101010",
  button: "#353535", buttonInk: "#e8e8e8", tabOn: "#ff7d1f", tabOnInk: "#101010", picked: "#ff9a4f",
  track: "#121212", pointer: "#e8e8e8", cap: "#565656", knobEdge: "#565656",
  source: "#f25c5c", filter: "#f2a33a", effect: "#2cc9b9", envelope: "#b870b8", lfo: "#5a9cff", arp: "#f0d43c", seq: "#a0f8b0",
  valueBand: "#f25c5c", plainArc: "#ff7d1f", lamp: "#ff7d1f", amp: "#e8e8e8",
  amber: "#ffb020", amberInk: "#101010", alarm: "#ff4d6d", alarmOnDark: "#ff4d6d", amberOnWell: "#ffb35c",
  meterOver: "#ffb35c", boost: "#ffb547",
  float: "#2a2a2a", floatEdge: "#4a4a4a", shadow: "#000000",
  keysGround: "#101010", whiteKey: "#e6e6e6", blackKey: "#101010", thumb: "#e6e6e6",
  laneIdle: "#7d7d7d", labelFill: "#e8e8e8", dotRing: "#101010", small: "#353535", pinned: "#232323",
  combine: "#4f2626", combineOff: "#333333", offArc: "#5e5e5e", grooveFill: "#8a8a8a", faderCap: "linear-gradient(to bottom, #474747 0%, #2b2b2b 48%, #1a1a1a 100%)", faderCapInk: "#e8e8e8",
  screenFill: glass("#3a3a3a", "#191919", "#060606", "#6e6e6e", "#303030"),
  macros: ["#4ea4ff", "#6fd14f", "#2cc9b9", "#e070e0", "#f25c5c", "#f2a33a", "#f0d43c", "#b083f0"]
}, darkCap("#2c2c2c", "#4a4a4a", "#747474")));
})();
