/* The looks of panel.html: the app's Ice and Fresh with the outside designer's layout and drawing, which the app has
   followed since 0.14.0 (WP40). The colours are the app's, from the facts; the sizes, fonts and finer drawing are his,
   taken from his look files of 2026-12-13 (prototypes/2026-12-13-simplified-layout/), and his grain is copied beside
   this file. It registers "panel-ice" and "panel-fresh"; panel.html names them. */
(function () {
const looks = (window.CS_LOOKS = window.CS_LOOKS || {});
looks["panel-ice"] = {
  extends: "ice",
  light: true,

  styles: {
    // the words: his Inter (400 to 700) and JetBrains Mono (400, 500)
    fontLabel: '"CS Inter", "Segoe UI", Arial, sans-serif',
    fontLabelBold: '"CS Inter", "Segoe UI", Arial, sans-serif',
    fontBody: '"CS Inter", "Segoe UI", Arial, sans-serif',
    fontButton: '"CS Inter", "Segoe UI", Arial, sans-serif',
    fontKnobName: '"CS Inter", "Segoe UI", Arial, sans-serif',
    fontCardName: '"CS Inter", "Segoe UI", Arial, sans-serif',
    fontMono: '"CS JetBrains Mono", Consolas, monospace',
    weightLabel: 500, weightLabelBold: 600, weightButton: 600, weightKnobName: 500, weightCardName: 600, weightMono: 400, weightBody: 400,

    // the title: italic heavy letters with speed lines and a pink and cyan fringe, for his TT Racing word mark
    titleFont: '"CS Archivo ExtraBold", "Segoe UI", sans-serif',
    titleWeight: 800, titleSize: "25px", titleSpacing: ".04em", titleInk: "#ffffff", titleMargin: "0 7.5px 0 -7px",
    titleTransform: "skewX(-12deg) scaleX(.89)",
    titleFill: "linear-gradient(to bottom, #fff 0 61%, transparent 61% 63%, #fff 63% 72%, transparent 72% 75%, #fff 75% 83%, transparent 83% 88%, #fff 88%)",
    titleFillInk: "transparent",
    titleFilter: "drop-shadow(-.6px 0 0 rgba(255,61,122,.85)) drop-shadow(.6px 0 0 rgba(126,203,242,.85))",
    // 0.25.0 (D606): the title is the designer's own picture (panel-title.png), its word 157 wide in his 167 by 23
    titleWidth: "167px", titleHeight: "23px", titleImageSize: "161px auto", titleImageAt: "0px center",


    // the top bar
    topGap: "10px", topControlHeight: "28px", topWellPad: "10px", topUnitSize: "12px", topUnitInk: "#dfe7eb", topUnitGap: "7.2px",
    soundWidth: "210px", soundArrow: "none", tempoWidth: "85px", topSquareWidth: "28.5px", topWideWidth: "53px", topPrefsWidth: "51.5px",
    topReadWeight: 500, topReadSize: "10px", topReadInk: "#9fb0ba", voicesGap: "0.3px",
    panelRadius: "0 0 12px 12px",

    // the face, plates and cards
    faceRadius: "12px", facePad: "10px", facePadTop: "10px", facePadBottom: "10px",
    cardShadow: "0 1px 2px rgba(31,42,49,.25), inset 0 1px 0 #f3f7f9",
    buttonShadow: "0 1px 2px rgba(31,42,49,.3), inset 0 1px 0 #f3f7f9",
    buttonEdge: "transparent",
    stripShadow: "3px 0 5.5px -3px rgba(13,17,20,.76)", // the tags are turned half round, so +x falls to the left,
    dotShadow: "-0.5px -0.5px 1.5px rgba(112,112,112,.10), 0.5px 0.75px 1.5px rgba(96,96,96,.20), -1px -1px 1.5px #fff, -1.5px -1.5px 3px rgba(255,255,255,.95), 1.5px 2px 3.5px rgba(106,106,106,.40)",
    screenFill: "linear-gradient(135deg,#46586a 0%,#1c262e 40%,#05080a 100%) padding-box, linear-gradient(135deg,#c3d0d9 0%,#50606c 45%,#0c1115 100%) border-box",
    screenBorder: "1px solid transparent",
    screenDrawShift: "-1px -1px",
    labelFill: "#f4f8fa",
    labelRadius: "0 10px 10px 0",
    pinnedGround: "#c0ccd3",
    idleOpacity: 0.38,
    offOpacity: 1,
    idleWhole: true,

    // an off card: grey arcs and picture, grey value words, the names kept dark
    offArc: "#7f909b",
    offLabel: "#53626c",
    offName: "#1f2a31",
    dotOff: "var(--cs-plate)",
    // the plain knobs' value arcs (the Pinned knobs, the Layer row, Always): the value band's colour, as the dark ink
    // vanishes on the knob's dark track and the amp colour on the white card plate (kit.js SECTIONS)
    plainArc: "var(--cs-value-band)",

    // buttons and the tab row
    tabPad: "12px",
    smallHeight: "14px", smallSize: "9px", smallWeight: 600, smallFill: "#c3cfd6", smallShadow: "none",
    readoutH: "24px", readoutPad: "10px", readoutRadius: "6px", readoutSize: "11px", readoutMark: "none",
    pillFill: "#141b20", pillShadow: "inset 0 1px 2px rgba(0,0,0,.5)", pillWeight: 600, pillLine: "13px",
    pillOffInk: "#7d8c96", pillOffOpacity: 1, pillOnInk: "#1f2a31",
    knobValueY: "59px",

    // the chain and its chips
    chipFill: "#141b20", chipNameX: "10px", chipNameY: "9px", chipNameSize: "10px", chipNameWeight: 600,
    chipBarX: "10px", chipBarBottom: "9px", chipBarH: "4px", chipBarRadius: "2px",
    chipTickY: "-1px", chipTickW: "2px", chipTickH: "6px", chipTickShift: "5%",
    chipRing: "hue",
    chainLayerWeight: 600, chainJoinWeight: 600,
    scopeHeadH: "14px", scopeHeadLine: "14px", scopeBoxGap: "4.5px", scopeWhoInk: "#3f4d57", scopeWhoWeight: 500,

    // the faders: no track, a round thumb in the look's thumb colour as the app draws it (his was blue), a meter beside it
    fadersLine: "#9fb0ba", fadersLineTop: "6px", fadersLineH: "107px",
    faderWidth: "48px", faderTrack: "transparent", faderTrackFill: "transparent", faderThumb: "var(--cs-thumb)", faderThumbX: "12px", faderThumbShadow: "none",
    faderMeterX: "33.6px", faderMeterW: "4px", faderMeterRadius: "2px",

    // the Pinned strip's eight slots
    pinNoFont: '"CS JetBrains Mono", Consolas, monospace', pinNoWeight: 500,
    pinFill: "#c0ccd3", pinHeight: "64px", pinKnobX: "14px", pinKnobY: "4.7px", pinTextX: "69px",
    pinTagY: "9.5px", pinNameY: "26.5px", pinValueY: "39px", pinTagFill: "#141b20", pinTag: "hue",
    pinCloseRight: "3px", pinCloseTop: "3px", // 0.29.0: the × in its 16 box at the place's top right
    pinPlusX: "12px", pinPlusY: "8px", pinPlusSize: "48px", pinPlusEdge: "2px dotted #7f909b",

    // the cards' parts
    cardNameX: "26px", cardNameY: "5.5px", cardNameMin: "0px", cardNameAlign: "left", cardNameNodotX: "8px",
    cardDotX: "8px", cardDotY: "7px", cardGap: "6px",
    arrowSize: "14px",
    moreShadow: "0 4px 14px rgba(31,42,49,.35)",
    combineFill: "#e6b9c8", combineOffFill: "#d3dde3", combineDotOff: "#d3dde3", combineOverflow: "hidden",
    combineDotX: "8px", combineDotShift: "0px", combineDotY: "9px", combineKnobY: "20.4px", combineValueY: "41.6px",
    combineFootH: "20px", combineFootBottom: "0px", combineFootSize: "10px", combineFootInk: "#f4f8fa",
    combineSumFill: "#d3dde3", combineSumWidth: "22px",
    // the arrow in "FM →" from a system font, as on his boards: the Inter he loaded has no arrows
    combineArrowFont: '"Segoe UI", "Helvetica Neue", Arial, sans-serif', combineArrowWeight: 400,
    // his dashed outlines are half a pixel thin, a dash every 2.67 px
    addFill: "#c0ccd3", addEdge: "rgba(93,109,120,.7)", addEdgeLine: "hair", addInk: "#3a4852", addSize: "16px", addWeight: 500, addWordsSize: "11px",

    // the modulation tiles
    tileWidth: "104px", tileHeight: "44px", tileRadius: "8px", tileBorder: "2px solid transparent",
    tileFill: "linear-gradient(135deg,#46586a 0%,#1c262e 40%,#05080a 100%)",
    tileChosenFill: "linear-gradient(135deg,#46586a 0%,#1c262e 40%,#05080a 100%)",
    tileChosenRing: "0 0 0 2px #1f2a31",
    tilePicX: "5px", tilePicY: "3px", tilePicH: "16px", tileNameX: "5px", tileNameBottom: "3px", tileNameSize: "10px", tileInk: "#dfe7eb",
    tileAddWidth: "150px", tileAddSize: "11px",
    modulationGap: "6px",

    // the hint line and the keys
    hintInk: "#9fb0ba", hintSize: "11px", hintWeight: 400, hintPad: "0 22px 0 16px", hintRightWeight: 500,
    keysGap: "6px", keysBelow: "12px", keysRadius: "6px", keysOverflow: "hidden", keysTop: "0px", whiteKeyH: "56px", blackKeyH: "32.5px", keyRadius: "0",
    // the Play lanes' head switches, flat, as the app draws them (0.25.0; the designer did not draw them)
    playPill: "#c3cfd6", playPillRing: "#3f4d57", playPillInk: "#1f2a31",
    // words in a hue (a Matrix route's source name): the hue at no more than this oklch lightness on a pale plate,
    // no less than hueWordsFloor on a dark one, so every hue reads at 4.5:1; a missing row's words on a well, 4.5:1 on
    // a chosen row too (0.43.0)
    hueWordsCap: 0.48, hueWordsFloor: 0, wellOffInk: "#91a1ab"
  },

  measures: {
    topbarHeight: 48, margin: 16, faceInset: 10, gap: 10,
    stripHeight: 127, stripLeftWidth: 790, chipHeight: 42,
    tabrowHeight: 28, buttonHeight: 28,
    laneHeight: 109, lanePad: 6, laneRadius: 10, laneStrip: 22, laneStripGap: 6, laneLabel: 22, labelInset: 0,
    "closedLid::arpWidth": 400, // the lid closed: the arp lane 120 off, 400 on (the app keeps 400 for its five knobs; his export 390)
    laneLeftWidth: 874, laneRightWidth: 358, laneModulationHeight: 158,
    cardHeight: 97, cardRadius: 8, plusWidth: 22, combineWidth: 60,
    hintHeight: 16, keysHeight: 56,
    buttonRadius: 6,
    // a card: its picture 52 by 44 at 8, 25.5; its first knob's middle at 104.75, 36.3; 20 for the arrow after a hair line
    cardPictureX: 8, cardPictureY: 25.5, cardPictureW: 52, cardPictureH: 44, cardUnderGap: 4.5,
    cardKnobX: 104.75, cardKnobY: 36.3, cardTail: 2.75, cardSide: 20,
    // the panel beside a card with more="side": columns 64 apart, the first one's middle 41 in, its note 14 after
    cardMorePitch: 64, cardMorePad: 16, cardMoreX: 41, cardMoreNoteGap: 39,
    // the pills: 38 high, a 10 dot 2 in
    pill2Height: 38, pill3Height: 38, pillInset: 2, pillDot: 10, pillDotX: 2,
    // the chips' bars turn amber from 78 %
    chipHotLevel: 0.78,
    faderThumbSize: 15, faderNameGap: 3, faderValueGap: 18,
    tilePictureW: 90, tilePictureH: 16,
    whiteKeyGap: 2, blackKeyWidth: 14
  },

  // his knobs: the cards' are Ice's; Always, the Pinned slots and the closed lid's have a white cap of their own
  // the cards' knobs are Ice's; their pin badge is 13 across, its digit 8
  knobStyle: { pinSize: 13, pinFontSize: 8 },
  knobVariants: {
    // 0.17.0: the ring the whole 40.91 across, as the app's 41 (it was the cards' 0.88 of it, about 3 px short each side)
    always: { diameter: 40.91, ring: 1, cap: 0.75, pointerFrom: 0.239, pointerTo: 0.55, pointerWidth: 0.1333, nameGap: 22, valueGap: 38,
      capFill: "linear-gradient(315deg,#ffffff 0%,#eeeeee 50%,#d0d0d0 100%)",
      capShadow: "inset .5px .5px .5px #fff, inset -.5px -.5px .5px rgba(110,110,110,.16), .5px .5px 1px rgba(96,96,96,.14), 2.2px 2.8px 5px rgba(106,106,106,.34)" },
    pin: { diameter: 54.55, cap: 0.7708, pointerFrom: 0.396, pointerTo: 0.646, pointerWidth: 0.0833, pinSize: 18, pinFontSize: 10,
      capFill: "linear-gradient(315deg,#ffffff 0%,#eeeeee 50%,#d0d0d0 100%)",
      capShadow: "inset .5px .5px .5px #fff, inset -.5px -.5px .5px rgba(110,110,110,.16), .5px .5px 1px rgba(96,96,96,.14), 2.2px 2.8px 5px rgba(106,106,106,.34)" }
  },

  images: { lane: "panel-pattern-ice.png", title: "panel-title.png" }
};

// Fresh: his dark look's drawing over the same layout
const ice = looks["panel-ice"];
// the Pinned places' numbers, as the app draws them: in the chosen tab's colours
const badge = { pinCircle: "var(--cs-tab-on)", pinNoInk: "var(--cs-tab-on-ink)" };
Object.assign(ice.styles, badge);
const darkStyles = {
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
    // the plain knobs' arcs in the light ink, as before: it stands out from the dark track and the dark plates
    plainArc: "var(--cs-ink)",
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
    tileChosenRing: "0 0 0 2px #e4ebef",
    // 0.25.0's new parts in the dark look, from his dark board (DraftDark): the inset plates, the grooves, the light caps
    insetShadow: "inset 0 1px 2px rgba(0,0,0,.5)",
    groove: "#0e1317", grooveFill: "#9fb0ba", grooveLip: "0 1px 0 rgba(255,255,255,.07)", grooveShade: "inset 0 1px 2px rgba(0,0,0,.6)",
    grooveTick: "#5d6d78", grooveZero: "#e4ebef",
    capFillDark: "#dfe7eb", faderCapEdge: "#0b0f12",
 faderCapInk: "#141b20", capLift
: "0 1px 2px rgba(0,0,0,.5)",
    chainPlus: "#9aabb6", chainMark: "#9aabb6", buttonDimInk: "#74858f",
    // the Play lanes' head switches as the app's Fresh pictures show them
    playPill: "#36424b", playPillRing: "#9aabb6", playPillInk: "#c7ced4",
    hueWordsCap: 1, hueWordsFloor: 0.73, wellOffInk: "#85959f"

};
const darkKnob = {
    capFill: "linear-gradient(135deg, #313b43 0%, #525f69 50%, #7b8892 100%)",
    capShadow: "inset .0244em .0244em .0183em rgba(255,255,255,.18), inset -.0244em -.0244em .0366em rgba(0,0,0,.3), .0244em .0366em .0854em rgba(0,0,0,.35), .195em .244em .439em rgba(0,0,0,.4)"
};
const darkVariants = {
    always: { capFill: "linear-gradient(135deg, #313b43 0%, #525f69 50%, #7b8892 100%)", capShadow: "inset .5px .5px .5px rgba(255,255,255,.18), 2.2px 2.8px 5px rgba(0,0,0,.4)" },
    pin: { capFill: "linear-gradient(135deg, #313b43 0%, #525f69 50%, #7b8892 100%)", capShadow: "inset .5px .5px .5px rgba(255,255,255,.18), 2.2px 2.8px 5px rgba(0,0,0,.4)" }
};
looks["panel-fresh"] = {
  extends: "fresh",
  light: false,
  styles: Object.assign({}, ice.styles, darkStyles, badge),
  measures: ice.measures,
  knobStyle: Object.assign({}, ice.knobStyle, darkKnob),
  knobVariants: {
    always: Object.assign({}, ice.knobVariants.always, darkVariants.always),
    pin: Object.assign({}, ice.knobVariants.pin, darkVariants.pin)
  },
  images: { lane: "panel-pattern-fresh.png", title: "panel-title.png" }
};
})();
