/* The designer's dark look, 2026-12-13: the light look with his dark neutrals from the hand-over note.
   The section colours, the top band, the tags, the keys and the screens stay as in the light look.
   His dark pattern is patternDark.png blended 75 % with the flat section colour #1e262c: the lanes' ground is
   #1e262c and the pattern lies over it at patternOpacity 0.75. No shadows under the name tags. */
(window.CS_LOOKS = window.CS_LOOKS || {})["dark"] = {
  extends: "light",
  light: false,

  colours: {
    panel: "#161c21",
    strip: "#1e262c",
    plate: "#2a343b",
    button: "#2a343b",
    floatGround: "#2a343b",
    ink: "#e4ebef",
    dim: "#9aabb6",
    buttonInk: "#e4ebef",
    offInk: "#74858f",
    pointer: "#e4ebef",
    track: "#0e1317",
    barTrack: "#0e1317",
    meterTrack: "#0e1317",
    well: "#0b0f12",
    hair: "#3c4953",
    tabOn: "#e4ebef",
    tabOnInk: "#161c21",
    pinCircle: "#e4ebef"   // the number badges: light, with a dark digit
  },

  // the lanes' ground under the pattern: his dark section colour
  sectionColours: {
    source: { ground: "#1e262c" }, filter: { ground: "#1e262c" }, effect: { ground: "#1e262c" },
    envelope: { ground: "#1e262c" }, amp: { ground: "#1e262c" }, modulation: { ground: "#1e262c" }
  },

  styles: {
    // the tags stay filled in their section's colour with dark words, as in the light look; the plain ones (the closed lid) as the Always tag
    stripMode: "fill", lanePlainStrip: "#f4f8fa",
    cardShadow: "0 1px 2px rgba(0,0,0,.35)",
    buttonShadow: "0 1px 2px rgba(0,0,0,.35)",
    stripShadow: "none",
    // the on/off dots: a near-black ring and a soft shadow below
    cardDotEdge: "#0b0f12", dotRing: "#0b0f12", dotShadow: "0 1px 3px rgba(0,0,0,.6)",
    pinnedGround: "#1e262c",
    patternOpacity: 0.75,
    offArc: "#5d6d78",
    offLabel: "#74858f",
    offName: "#74858f",
    smallFill: "#36424b",
    pillFill: "#0b0f12",
    pillOffInk: "#74858f", pillOnInk: "#e4ebef",
    chipFill: "#0b0f12",
    scopeWhoInk: "#9aabb6",
    fadersLine: "#3c4953",
    pinFill: "#252d33", pinTagFill: "#0b0f12", pinNoInk: "#161c21",
    combineFill: "#4d2637", combineOffFill: "#313b43", combineDotOff: "#313b43", combineSumFill: "#313b43",
    addFill: "#1e262c", addInk: "#9aabb6",
    tileChosenRing: "0 0 0 2px #e4ebef"
  },

  knobStyle: {
    capFill: "linear-gradient(135deg, #313b43 0%, #525f69 50%, #7b8892 100%)",
    capShadow: "inset .0244em .0244em .0183em rgba(255,255,255,.18), inset -.0244em -.0244em .0366em rgba(0,0,0,.3), .0244em .0366em .0854em rgba(0,0,0,.35), .195em .244em .439em rgba(0,0,0,.4)"
  },
  knobVariants: {
    always: { capFill: "linear-gradient(135deg, #313b43 0%, #525f69 50%, #7b8892 100%)", capShadow: "inset .5px .5px .5px rgba(255,255,255,.18), 2.2px 2.8px 5px rgba(0,0,0,.4)" },
    pin: { capFill: "linear-gradient(135deg, #313b43 0%, #525f69 50%, #7b8892 100%)", capShadow: "inset .5px .5px .5px rgba(255,255,255,.18), 2.2px 2.8px 5px rgba(0,0,0,.4)" }
  },

  images: { lane: "patternDark.png" }
};
