'use strict';
/* Copied from coolsynth-redesign-r5.html (WP33's build drawing): palettes, measures, fonts, modules, the panel's parts, the check. Edited where 0.10.3 as built differs. */
const PAL = {
  fresh: {
    frame: '#111317', face: '#111317', plate: '#191b20', card: '#14161a', well: '#0e1013', floatBg: '#23262c',
    laneSrc: '#2b2018', laneFlt: '#2a2718', laneFx: '#17242f', laneAmp: '#22252b', laneMod: '#221d33',
    ink: '#e9e6df', dim: '#a3a5aa', off: '#8b8d92', wellInk: '#e9e6df', wellDim: '#a3a5aa',
    topInk: '#e9e6df', topDim: '#a3a5aa', topBtn: '#1d2026', btn: '#1d2026', btnInk: '#e9e6df', btnEdge: '#1d2026',
    tabOn: '#e9e6df', tabOnInk: '#111317', track: '#3a3f48', cap: '#2a2e35', pointer: '#e9e6df', hair: '#3a3f48',
    src: '#f0883e', flt: '#e6c94a', amp: '#d8d5cc', fx: '#6fb1ff', env: '#b3a6ee', lfo: '#5fd0c0', perf: '#e9e6df',
    ringEnv: '#b3a6ee', ringLfo: '#5fd0c0', ringPerf: '#e9e6df', labSrcInk: '#f0883e', labFltInk: '#e6c94a',
    labFxInk: '#6fb1ff', labAmpInk: '#d8d5cc', labModInk: '#b3a6ee', labelTabs: false,
    amber: '#ffb35c', amberInk: '#111317', red: '#ff6a58', redOnWell: '#ff6a58', logo2: '#f0883e',
    keysGround: '#0b0c0e', keyWhite: '#f3f1ea', keyBlack: '#111317', keyEdge: '#9a978f', range: '#f0883e',
    shadow: '0 1px 2px rgba(0,0,0,.5)', floatShadow: '0 8px 24px rgba(0,0,0,.6)',
    macro: ['#6db7ff', '#9fd06a', '#7fd3e8', '#f060e8', '#ff8496', '#ffb890', '#f2ea6a', '#7ef0b4'],
    // WP32's bars and meters (0.10.2), unchanged
    barTrack: '#262a31', barAmber: '#ffb35c', tick: '#e9e6df', mark: '#a3a5aa', mTrack: '#3a3f48', mFill: '#5fd0c0', mAmber: '#ffb35c', mTick: '#e9e6df',
    fillAlpha: 0.26
  },
  ice: {
    frame: '#0b0f12', face: '#cdd8de', plate: '#c0ccd3', card: '#dce5ea', well: '#141b20', floatBg: '#eef3f6',
    laneSrc: '#c0ccd3', laneFlt: '#c0ccd3', laneFx: '#c0ccd3', laneAmp: '#c0ccd3', laneMod: '#c0ccd3',
    ink: '#1f2a31', dim: '#3f4d57', off: '#53626c', wellInk: '#dfe7eb', wellDim: '#9fb0ba',
    topInk: '#dfe7eb', topDim: '#9fb0ba', topBtn: '#1a2127', btn: '#dce5ea', btnInk: '#1f2a31', btnEdge: '#5d6d78',
    tabOn: '#1f2a31', tabOnInk: '#f4f8fa', track: '#2b3740', cap: '#e9eff2', pointer: '#1f2a31', hair: '#7d8d97',
    src: '#ff3d7a', flt: '#ff8a1f', amp: '#f4f8fa', fx: '#19d3a2', env: '#9d8cff', lfo: '#7fd4ff', perf: '#dfe7eb',
    ringEnv: '#5b45c8', ringLfo: '#0a756d', ringPerf: '#1f2a31', labSrcInk: '#0d1114', labFltInk: '#0d1114',
    labFxInk: '#0d1114', labAmpInk: '#0d1114', labModInk: '#0d1114', labelTabs: true,
    amber: '#8a4400', amberInk: '#ffffff', red: '#9a1208', redOnWell: '#ff6a58', logo2: '#ff3d7a',
    keysGround: '#0b0f12', keyWhite: '#e9eff2', keyBlack: '#0d1114', keyEdge: '#8a979f', range: '#ff8a1f',
    shadow: '0 1px 2px rgba(31,42,49,.3)', floatShadow: '0 8px 24px rgba(13,17,20,.45)',
    macro: ['#1f6fe0', '#1f8a36', '#0a7fa6', '#c81ac0', '#d8304e', '#96582a', '#7d7d00', '#008f66'],
    barTrack: '#2a343d', barAmber: '#ffb35c', tick: '#dfe7eb', mark: '#9fb0ba', mTrack: '#2b3740', mFill: '#7fd4ff', mAmber: '#ffb35c', mTick: '#ffffff',
    fillAlpha: 0.30
  }
};
const PAL_NOTES = {
  frame: 'the window ground (Ice: the dark band of the top bar, the hint line and the keys)',
  face: 'the faceplate under the strip, the tabs and the lanes', plate: 'the top strip\'s plates, the Macros strip, Ice\'s lanes',
  card: 'a card, the modulator panel', well: 'screens, the scope, chain chips, modulator chips', floatBg: 'menus and the knob\'s box',
  laneSrc: 'Sources lane', laneFlt: 'Filters lane', laneFx: 'effects lane', laneAmp: 'Amp and Voices lanes', laneMod: 'Modulation lane',
  ink: 'lettering', dim: 'labels, lesser lettering, idle words', off: 'a switched-off card\'s words', wellInk: 'lettering on a well',
  wellDim: 'lesser lettering on a well', topInk: 'top bar lettering', topDim: 'top bar lesser lettering', topBtn: 'top bar buttons',
  btn: 'buttons and unchosen tabs', btnInk: 'button lettering', btnEdge: 'button edge (Ice repair)', tabOn: 'the chosen tab',
  tabOnInk: 'its lettering', track: 'a knob\'s value track', cap: 'a knob\'s cap', pointer: 'a knob\'s pointer', hair: 'hairlines, the other layer\'s box',
  src: 'sources', flt: 'filters and shapers', amp: 'Amp and Notes', fx: 'effects', env: 'envelopes on a well', lfo: 'LFOs on a well',
  perf: 'playing sources on a well', ringEnv: 'envelope rings on a card', ringLfo: 'LFO rings on a card', ringPerf: 'playing sources\' rings',
  amber: 'MIDI learn waiting, CPU from 60 %', amberInk: 'lettering on amber', red: 'Missing, No audio, clip, CPU from 90 %',
  redOnWell: 'Missing on a chain chip', logo2: 'the logo\'s second half', keysGround: 'keys ground', keyWhite: 'white keys',
  keyBlack: 'black keys', range: 'the keyboard\'s range line, held keys'
};

/* ====================================================================================================================
   2. Measures (px at 100 %). Every number a builder needs is here; WP29 repeats them.
   ==================================================================================================================== */
const M = {
  W: 1280, margin: 16,
  top: { h: 47, capY: 10, capH: 26 },
  strip: { y: 52, h: 112, p1x: 16, p1w: 820, p2x: 844, p2w: 420, chainX: 44, chainW: 568, rowA: 64, rowB: 112, rowH: 40,
           masterY: 88, scopeX: 624, scopeW: 200, scopeHeadY: 64, scopeBoxY: 80, scopeBoxH: 72 },
  tabs: { y: 172, h: 26 },
  pinned: { h: 64, place: 152 },
  gap: 8,
  lane: { h: 122, pad: 4, label: 16, labelGap: 4, leftX: 16, leftW: 920, rightX: 944, rightW: 320 },
  card: { h: 114, head: 26, screenX: 9, screenY: 35, screenW: 68, screenH: 70, knob0: 105, pitch: 52, knobY: 58,
          nameY: 80, valueY: 92, lineH: 12, base: 84, plusW: 40, vnW: 58 },
  mod: { h: 170, chipW: 120, chipMin: 88, chipH: 48, chipGap: 6, addW: 140, panelH: 110, picX: 160, picW: 340, picH: 92,
         knobX: 512 },
  hint: { h: 26 }, keys: { h: 69 }
};
const cardW = n => M.card.base + M.card.pitch * n;

/* ====================================================================================================================
   3. Fonts and measuring
   ==================================================================================================================== */
const F = {
  logo: '800 16px Arc', top: '600 11px ASC', topMono: '500 12px Plex', name: '600 12px ASC', knob: '600 10px ASC',
  val: '500 10px Plex', lab: '700 10px ASC', chip: '600 11px ASC', chipD: '500 10px Plex', small: '600 10px ASC',
  hint: '500 12px Arc', menu: '700 11px ASC', menuH: '600 10px ASC', tag: '700 9px ASC', badge: '600 9px Plex',
  well: '500 11px Plex', box: '600 12px ASC', mono11: '500 11px Plex'
};
const cv = document.createElement('canvas').getContext('2d');
const tw = (s, f) => { cv.font = f.replace(/ASC/, '"ASC"').replace(/Arc$/, '"Arc"').replace(/Plex/, '"Plex"'); return cv.measureText(s).width; };
const cssFont = f => { const m = f.match(/^(\d+) (\d+(?:\.\d+)?)px (\w+)$/); const fam = { ASC: '"ASC"', Arc: '"Arc"', Plex: '"Plex"' }[m[3]]; return `${m[1]} ${m[2]}px/1 ${fam}`; };

/* ====================================================================================================================
   4. The modules: setting lists (the first four are WP06's main knobs, MainKnobs.cpp), sample values
   ==================================================================================================================== */
const SHORT = { 'Pulse Width': 'P Width', 'Phase Rand': 'Phase Rnd', 'G3 To Cutoff': 'G3 > Cut', 'Pick Position': 'Pick Pos',
  'Op 2 Level': 'Op 2 Lvl', 'Combine Amount': 'Amount', 'Modulation': 'Mod', 'Retrigger': 'Retrig', 'Atk curve': 'Atk crv',
  'Dec curve': 'Dec crv', 'Rel curve': 'Rel crv' };
const S = (n, v, f, bip) => ({ n, v, f, bip: !!bip });
const GEN_TAIL = [S('Pan', '0.00', .5, 1), S('Octave', '0', .5, 1), S('Semitone', '0', .5, 1), S('Fine', '0 ct', .5, 1), S('Key Track', '100 %', 1)];
const COMBINE = [S('Combine', 'Off', 0), S('Amount', '0 %', 0)];
const T = {
  VA: { kind: 'src', set: [S('Shape', 'Saw', .67), S('Unison', '1', 0), S('Detune', '20 ct', .3), S('Level', '65 %', .65),
        S('Pulse Width', '50 %', .5), S('Spread', '60 %', .6), S('Mix', '50 %', .5), S('Phase Rand', '100 %', 1), S('Sub', '0 %', 0)], gen: 1, scr: 'saw' },
  Wavetable: { kind: 'src', set: [S('Table', 'Basic', .1), S('Position', '30 %', .3), S('Detune', '0 ct', 0), S('Level', '70 %', .7),
        S('Unison', '3', .3), S('Spread', '50 %', .5)], gen: 1, scr: 'wt', short: 'WT' },
  Sample: { kind: 'src', set: [S('Sample', 'Rhodes C3', 0), S('Start', '0 %', 0), S('Loop', 'Off', 0), S('Level', '80 %', .8),
        S('End', '100 %', 1), S('Fade', '0 ms', 0), S('Normalize', 'On', 1)], gen: 1, scr: 'smp', short: 'Smp' },
  String: { kind: 'src', set: [S('Decay', '2.40 s', .5), S('Damping', '40 %', .4), S('Pick Position', '35 %', .35), S('Level', '70 %', .7)], gen: 1, scr: 'noise', short: 'Str' },
  Noise: { kind: 'src', set: [S('Type', 'White', 0), S('Tone', '50 %', .5), S('Resonance', '0 %', 0), S('Level', '40 %', .4)], gen: 1, scr: 'noise', short: 'Nse' },
  Ladder: { kind: 'flt', set: [S('Cutoff', '1.69 kHz', .6), S('Resonance', '10 %', .1), S('Mode', 'LP24', .3), S('Drive', '0.0 dB', 0),
        S('Key Track', '50 %', .5), S('Bass', '0 %', 0), S('G3 To Cutoff', '0 %', .5, 1), S('Leak', '0 %', 0)], scr: 'lp', short: 'Lad', detail: 'LP24' },
  SVF: { kind: 'flt', set: [S('Cutoff', '120 Hz', .25), S('Resonance', '10 %', .1), S('Mode', 'HP', .5), S('Drive', '0.0 dB', 0),
        S('Key Track', '0 %', 0), S('Morph', '0 %', 0), S('Spread', '0 %', 0), S('Mix', '100 %', 1)], scr: 'hp', detail: 'HP' },
  Drive: { kind: 'flt', set: [S('Drive', '12 dB', .5), S('Curve', 'Soft', 0), S('Tone', '50 %', .5), S('Mix', '100 %', 1)], scr: 'drive', short: 'Drv' },
  Comb: { kind: 'flt', set: [S('Tune', '0 st', .5, 1), S('Feedback', '60 %', .6), S('Damping', '30 %', .3), S('Mix', '50 %', .5)], scr: 'comb', short: 'Cmb' },
  Crusher: { kind: 'flt', set: [S('Bits', '8.0', .5), S('Rate', '11 kHz', .5), S('Mix', '100 %', 1), null], scr: 'crush', short: 'Crsh' },
  LoFi: { kind: 'fx', set: [S('Wow', '71 %', .71), S('Bandwidth', '100 %', 1), S('Bits', '16.0', 1), S('Mix', '100 %', 1),
        S('Flutter', '20 %', .2), S('Hiss', '0 %', 0), S('Crackle', '0 %', 0), S('Rate', '44.1 kHz', 1)], scr: 'lofi' },
  Reverb: { kind: 'fx', set: [S('Size', '6.3 s', .6), S('Damping', '60 %', .6), S('Mix', '25 %', .25), S('Shimmer', '0 %', 0),
        S('Pre-Delay', '10 ms', .1), S('Low Cut', '80 Hz', .2), S('Modulation', '30 %', .3)], scr: 'rev', short: 'Rev' },
  Delay: { kind: 'fx', set: [S('Time', '375 ms', .4), S('Feedback', '25 %', .25), S('Mix', '12 %', .12), S('Mode', 'Tape', .5),
        S('Sync', 'Off', 0), S('Division', '1/8', .4)], scr: 'dly', short: 'Dly' },
  Chorus: { kind: 'fx', set: [S('Rate', '0.6 Hz', .3), S('Depth', '40 %', .4), S('Mix', '35 %', .35)], scr: 'cho', short: 'Cho' },
  Phaser: { kind: 'fx', set: [S('Rate', '0.3 Hz', .2), S('Depth', '60 %', .6)], scr: 'pha', short: 'Phs' },
  Compressor: { kind: 'fx', set: [S('Amount', '40 %', .4), S('Mix', '100 %', 1)], scr: 'comp', short: 'Cmp' },
  EQ: { kind: 'fx', set: [S('Low', '+2.0 dB', .6, 1), S('Tilt', '0.0 dB', .5, 1), S('High', '-1.0 dB', .45, 1)], scr: 'eq' },
  Room: { kind: 'fx', set: [S('Size', '40 %', .4), S('Damping', '50 %', .5), S('Width', '100 %', 1), S('Mix', '20 %', .2)], scr: 'rev', short: 'Rm' },
  Pump: { kind: 'fx', set: [S('Depth', '50 %', .5), S('Division', '1/4', .4), S('Release', '40 %', .4)], scr: 'pump', short: 'Pmp' },
  // the effects' Drive, Pitch and Flanger as the engine's Inserts.h lists their places (0.10.4's worst lanes need them)
  DriveFx: { kind: 'fx', set: [S('Amount', '35 %', .35), S('Mix', '50 %', .5)], scr: 'drive', short: 'Drv' },
  Pitch: { kind: 'fx', set: [S('Pitch', '+12 st', .75, 1), S('Fine', '0 ct', .5, 1), S('Spread', '14 ct', .28), S('Mix', '55 %', .55),
        S('Delay', '0.0 ms', 0), S('Sync', 'Off', 0), S('Division', '1/8', .4), S('Feedback', '0 %', 0), S('Mode', 'Heads', 0), S('Window', '90 ms', .6), S('Character', '45 %', .45)], scr: 'pitch', short: 'Pit' },
  Flanger: { kind: 'fx', set: [S('Rate', '0.11 Hz', .1), S('Depth', '30 %', .3), S('Feedback', '0.20', .6, 1), S('Mix', '20 %', .2)], scr: 'cho', short: 'Flg' },
  Grain: { kind: 'fx', set: [S('Size', '80 ms', .3), S('Density', '50 %', .5), S('Pitch', '0 st', .5, 1), S('Mix', '30 %', .3),
        S('Position', '0 %', 0), S('Spray', '10 %', .1), S('Spread', '50 %', .5), S('Freeze', 'Off', 0)], scr: 'grain', short: 'Grn' },
  Stutter: { kind: 'fx', set: [S('Interval', '1/16', .4), S('Chance', '50 %', .5), S('Roll', '0 %', 0), S('Mode', 'Gate', 0),
        S('Gate', '50 %', .5), S('Hold', 'Off', 0)], scr: 'stut', short: 'Stt' },
  Amp: { kind: 'amp', set: [S('Level', '-8.5 dB', .6), S('Pan', '0.00', .5, 1), S('Pitch', '0', .5, 1), S('Velocity', '100 %', 1)], scr: 'env' },
  Notes: { kind: 'amp', set: [S('Mode', 'Poly', .1), S('Voices', '16', .5), S('Glide', '0.0 ms', 0), S('Bend', '2', .15),
        S('Rate', '1/16', .4), S('Pattern', 'Up', 0), S('Octaves', '1', 0), S('Gate', '50 %', .5), S('Swing', '0 %', 0), S('Chord', 'Off', 0), S('Strum', '0 ms', 0)], scr: 'dots' }
};
// A module instance: m('A', 'G1', 'VA', {...})
function m(layer, slot, type, o = {}) {
  const t = T[type];
  let set = t.set.slice();
  if (t.gen) { set = set.concat(GEN_TAIL); if (slot !== 'G1') set = set.concat(COMBINE); }
  set = set.map(s => s && Object.assign({}, s));
  const mod = Object.assign({ layer, slot, type, kind: t.kind, set, name: type, scr: t.scr, short: t.short || type, detail: t.detail || '' }, o);
  if (o.patch) for (const k in o.patch) { const i = set.findIndex(s => s && s.n === k); if (i >= 0) Object.assign(set[i], o.patch[k]); }
  return mod;
}
// "VA 1", "VA 2" when a row holds two of a type (WP28: the type's name, numbered)
function nameRow(list) {
  const c = {}; list.forEach(x => c[x.type] = (c[x.type] || 0) + 1);
  const i = {}; list.forEach(x => { if (c[x.type] > 1) { i[x.type] = (i[x.type] || 0) + 1; x.name = x.type + ' ' + i[x.type]; x.short = (T[x.type].short || x.type) + i[x.type]; } });
  return list;
}

/* ====================================================================================================================
   5. The sounds drawn
   ==================================================================================================================== */
const MODS_ALL = ['Env 1', 'Env 2', 'Env 3', 'Global env', 'LFO 1', 'LFO 2', 'Global LFO 1', 'Global LFO 2', 'Step seq', 'Chaos', 'Drift',
  'Velocity', 'Rel velocity', 'Key', 'Random', 'Aftertouch', 'Mod wheel', 'Pitch bend', 'Expression'];
const MOD_KIND = n => /Env/.test(n) ? 'env' : /LFO|Step|Chaos|Drift/.test(n) ? 'lfo' : 'perf';
const MOD_GROUPS = [['Envelopes', ['Env 2', 'Env 3', 'Global env']], ['LFOs', ['LFO 1', 'LFO 2', 'Global LFO 1', 'Global LFO 2']],
  ['Sequencers and random', ['Step seq', 'Chaos', 'Drift', 'Random']], ['Performance', ['Velocity', 'Rel velocity', 'Key', 'Aftertouch', 'Mod wheel', 'Pitch bend', 'Expression']]];

function typical() {
  return {
    name: 'Warm Stack', edited: true, room: 'Main stage · Pad · Stack', tempo: '120.0', voices: '6/32 voices', cpu: 'CPU 7%',
    tab: 'A',
    A: { src: nameRow([m('A', 'G1', 'VA', { patch: { Detune: { idle: true }, Spread: { idle: true }, Mix: { idle: true } } }), m('A', 'G2', 'VA', { patch: { Unison: { v: '3', f: .33 }, Detune: { v: '12 ct', f: .25 } } })]),
         flt: [m('A', 'P1', 'Ladder', { patch: { Cutoff: { rings: [['ringEnv', .6, .82], ['ringLfo', .48, .72]] } } })],
         ins: [m('A', 'I1', 'LoFi'), m('A', 'I2', 'Reverb', { off: true })] },
    B: { src: [m('B', 'G1', 'VA')], flt: [m('B', 'P1', 'SVF')], ins: [m('B', 'I1', 'Chorus')] },
    master: [m('M', 'F1', 'Delay'), m('M', 'F2', 'Reverb')],
    mods: ['Env 1', 'Env 2', 'LFO 1', 'Velocity', 'Mod wheel'], modChosen: 'LFO 1',
    macros: [['Warmth', '0 %', 0, '2 settings'], ['Thickness', '0 %', 0, '1 setting'], ['Tail', '0 %', 0, '3 settings'], ['Vibrato', '0 %', 0, '1 setting'],
             ['Free', '0 %', 0, '→ Glide', 1], ['Free', '0 %', 0, '→ Brightness', 1], ['Free', '0 %', 0, '→ Space', 1], ['Free', '0 %', 0, '→ Volume', 1]],
    chainChosen: 'A.P1', cardChosen: 'A.P1', otherBox: 'VA → SVF → Amp → Chorus'
  };
}
function worst() {
  const s = typical();
  s.name = 'Everything On'; s.room = 'My sounds · Lead · Stack'; s.voices = '32/32 voices'; s.cpu = 'CPU 64%'; s.cpuWarn = true;
  const L = l => ({
    src: nameRow([m(l, 'G1', 'Wavetable'), m(l, 'G2', 'VA'), m(l, 'G3', 'Sample', l === 'A' ? { missing: true } : {})]),
    flt: [m(l, 'P1', 'Ladder'), m(l, 'P2', 'Drive'), m(l, 'P3', 'Comb')],
    ins: [m(l, 'I1', 'LoFi'), m(l, 'I2', 'Chorus'), m(l, 'I3', 'Phaser'), m(l, 'I4', 'Compressor'), m(l, 'I5', 'EQ'), m(l, 'I6', 'Delay')]
  });
  s.A = L('A'); s.B = L('B');
  s.master = [m('M', 'F1', 'Delay'), m('M', 'F2', 'Reverb'), m('M', 'F3', 'Room'), m('M', 'F4', 'Pump'), m('M', 'F5', 'Grain'), m('M', 'F6', 'Stutter')];
  s.touched = ['A.I2', 'A.I3', 'M.F3', 'A.I5', 'M.F4', 'M.F6', 'A.I4', 'M.F5']; // least recently touched first
  s.mods = ['Env 1', 'Env 2', 'Env 3', 'Global env', 'LFO 1', 'LFO 2', 'Global LFO 1', 'Step seq', 'Chaos', 'Velocity', 'Key', 'Random', 'Mod wheel', 'Pitch bend'];
  s.modChosen = 'Env 2'; s.chainChosen = null; s.cardChosen = null; s.otherBox = 'WT + VA + Sample → Ladder → Drive → Comb → Amp → 6 effects';
  return s;
}
function emptyB() {
  const s = typical(); s.name = 'Solo Saw'; s.room = 'Main stage · Lead'; s.edited = false;
  s.B = { src: [], flt: [], ins: [] }; s.otherBox = null; s.tab = 'B'; s.chainChosen = null; s.cardChosen = null;
  return s;
}
function oneCard() { // layer A with one source and no filter: a row with one card, an empty row
  const s = typical(); s.name = 'Bare Sine'; s.room = 'Main stage · Bass'; s.edited = false;
  s.A = { src: [m('A', 'G1', 'VA', { patch: { Shape: { v: 'Sine', f: 0 } } })], flt: [], ins: [] }; s.master = [m('M', 'F1', 'Reverb')];
  s.B = { src: [], flt: [], ins: [] }; s.otherBox = null; s.chainChosen = 'A.G1'; s.cardChosen = null;
  s.mods = ['Env 1']; s.modChosen = 'Env 1';
  return s;
}

/* ====================================================================================================================
   6. Drawing helpers
   ==================================================================================================================== */
let P = PAL.fresh;
function div(par, x, y, w, h, st = {}, cls = '') {
  const d = document.createElement('div'); d.className = 'a ' + cls;
  Object.assign(d.style, { left: x + 'px', top: y + 'px', width: w + 'px', height: h + 'px' }, st);
  par.appendChild(d); return d;
}
function txt(par, s, x, y, w, h, font, color, align = 'left', extra = {}) {
  const d = document.createElement('span'); d.className = 't'; d.textContent = s;
  Object.assign(d.style, { left: x + 'px', top: y + 'px', width: w + 'px', height: h + 'px', font: cssFont(font),
    color, textAlign: align });
  d.style.lineHeight = h + 'px';
  Object.assign(d.style, extra);
  par.appendChild(d); return d;
}
function svg(par, x, y, w, h) {
  const s = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  s.setAttribute('width', w); s.setAttribute('height', h); s.setAttribute('viewBox', `0 0 ${w} ${h}`);
  s.classList.add('a'); Object.assign(s.style, { left: x + 'px', top: y + 'px', overflow: 'visible' });
  par.appendChild(s); return s;
}
function sv(s, tag, at) { const e = document.createElementNS('http://www.w3.org/2000/svg', tag); for (const k in at) e.setAttribute(k, at[k]); s.appendChild(e); return e; }
const rgba = (hex, a) => { const n = parseInt(hex.slice(1), 16); return `rgba(${n >> 16},${(n >> 8) & 255},${n & 255},${a})`; };
const mix = (a, b, t) => { const x = parseInt(a.slice(1), 16), y = parseInt(b.slice(1), 16);
  const c = [16, 8, 0].map(s => Math.round(((x >> s) & 255) * (1 - t) + ((y >> s) & 255) * t));
  return '#' + c.map(v => v.toString(16).padStart(2, '0')).join(''); };
function pt(cx, cy, r, f) { const a = (-135 + 270 * f) * Math.PI / 180; return [cx + r * Math.sin(a), cy - r * Math.cos(a)]; }
function arcD(cx, cy, r, f0, f1) {
  if (f1 < f0) [f0, f1] = [f1, f0];
  if (f1 - f0 < 0.001) f1 = f0 + 0.001;
  const [x0, y0] = pt(cx, cy, r, f0), [x1, y1] = pt(cx, cy, r, f1);
  const large = (f1 - f0) * 270 > 180 ? 1 : 0;
  return `M${x0.toFixed(2)} ${y0.toFixed(2)} A${r} ${r} 0 ${large} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`;
}
const hueOf = kind => P[{ src: 'src', flt: 'flt', fx: 'fx', amp: 'amp', env: 'env', lfo: 'lfo' }[kind] || 'ink'];
const fit = (s, f, w) => { if (tw(s, f) <= w) return s; if (SHORT[s] && tw(SHORT[s], f) <= w) return SHORT[s]; return s; };

/* The knob (44 box). Cap r 10, value track r 13.7 (3.4 wide), rings r 18.5 and 21.5 (2.6 wide): today's radii (Draw.cpp). */
function knob(par, cx, cy, k, opt = {}) {
  const hue = opt.hue || P.ink;
  const g = svg(par, cx - 22, cy - 22, 44, 44);
  const inner = sv(g, 'g', { opacity: (k.idle || opt.idle) ? 0.4 : 1 });
  const c = 22;
  sv(inner, 'path', { d: arcD(c, c, 13.7, 0, 1), stroke: P.track, 'stroke-width': 3.4, fill: 'none', 'stroke-linecap': 'butt' });
  const from = k.bip ? 0.5 : 0;
  if (Math.abs(k.f - from) > 0.004) sv(inner, 'path', { d: arcD(c, c, 13.7, from, k.f), stroke: hue, 'stroke-width': 3.4, fill: 'none', 'data-sign': 'arc' });
  sv(inner, 'circle', { cx: c, cy: c, r: 10, fill: P.cap, stroke: opt.ice ? '#9fb0ba' : 'none', 'stroke-width': opt.ice ? 0.75 : 0 });
  const [px0, py0] = pt(c, c, 3.5, k.f), [px1, py1] = pt(c, c, 8, k.f);
  sv(inner, 'line', { x1: px0, y1: py0, x2: px1, y2: py1, stroke: P.pointer, 'stroke-width': 2, 'stroke-linecap': 'round' });
  (k.rings || []).slice(0, 2).forEach((r, i) => sv(inner, 'path', { d: arcD(c, c, i ? 21.5 : 18.5, r[1], r[2]), stroke: P[r[0]] || r[0], 'stroke-width': 2.6, fill: 'none', 'stroke-linecap': 'round' }));
  if (k.learn) sv(g, 'circle', { cx: c, cy: c, r: 21.5, fill: 'none', stroke: P.amber, 'stroke-width': 2, 'data-sign': 'learn' });
  if (k.boxed) sv(g, 'circle', { cx: c, cy: c, r: 21.5, fill: 'none', stroke: P.ink, 'stroke-width': 2 });
  if (k.lit) sv(g, 'circle', { cx: c, cy: c, r: 20, fill: 'none', stroke: P[k.lit] || k.lit, 'stroke-width': 2.6 });
  return g;
}
function knobWords(par, cx, y0, k, opt = {}) {
  const nm = fit(k.n, F.knob, 50) + (k.more ? '' : '');
  const nameCol = (k.idle || opt.off) ? P.dim : P.ink;
  if (k.count) {
    const w = tw(nm, F.knob), wc = tw(k.count, F.knob);
    txt(par, nm, cx - (w + wc + 3) / 2, y0, w + 1, 12, F.knob, nameCol);
    txt(par, k.count, cx - (w + wc + 3) / 2 + w + 3, y0, wc + 1, 12, F.knob, P.dim);
  } else txt(par, nm, cx - 25, y0, 50, 12, F.knob, nameCol, 'center');
  if (k.learn) {
    const tg = div(par, cx - 17, y0 + 13, 34, 11, { background: P.amber, borderRadius: '2px' });
    txt(tg, 'Learn', 0, 0, 34, 11, F.tag, P.amberInk, 'center');
  } else txt(par, letter(k.v, F.val, 49), cx - 25, y0 + 12, 50, 12, F.val, (k.idle || opt.off) ? P.dim : P.ink, 'center');
}

/* The little screens (0.9.7: real responses, the thin second curve, the moving wave): drawn here as stills. */
function screen(par, x, y, w, h, type, hue, opt = {}) {
  const box = div(par, x, y, w, h, { background: P.well, borderRadius: '4px', opacity: opt.dim ? 0.4 : 1 });
  const s = svg(box, 0, 0, w, h);
  const P2 = (d, sw = 1.6, col = hue, op = 1) => sv(s, 'path', { d, stroke: col, 'stroke-width': sw, fill: 'none', 'stroke-linejoin': 'round', 'stroke-linecap': 'round', opacity: op });
  const X = v => (v * (w - 10) + 5).toFixed(1), Y = v => (h - 6 - v * (h - 12)).toFixed(1);
  const lin = pts => 'M' + pts.map(p => X(p[0]) + ' ' + Y(p[1])).join(' L');
  switch (type) {
    case 'saw': P2(lin([[0, .2], [.33, .8], [.33, .2], [.66, .8], [.66, .2], [1, .8]])); P2(lin([[0, .3], [.33, .7], [.36, .25], [.66, .72], [.69, .28], [1, .7]]), 0.9, hue, 0.5); break;
    case 'wt': P2('M' + Array.from({ length: 41 }, (_, i) => X(i / 40) + ' ' + Y(.5 + .32 * Math.sin(i / 40 * 4 * Math.PI) + .1 * Math.sin(i / 40 * 12 * Math.PI))).join(' L')); break;
    case 'smp': for (let i = 0; i < 30; i++) { const a = .35 * Math.exp(-i / 14) * (0.6 + 0.4 * Math.sin(i * 1.7)); P2(`M${X(i / 30)} ${Y(.5 - a)} L${X(i / 30)} ${Y(.5 + a)}`, 1.4); } break;
    case 'noise': P2('M' + Array.from({ length: 30 }, (_, i) => X(i / 29) + ' ' + Y(.5 + .3 * Math.sin(i * 2.9) * Math.cos(i * 1.3))).join(' L'), 1.1); break;
    case 'lp': P2('M' + Array.from({ length: 31 }, (_, i) => { const f = i / 30, v = f < .55 ? .62 : .62 - Math.pow((f - .55) / .45, 1.6) * .62; return X(f) + ' ' + Y(Math.max(0, v + (Math.abs(f - .55) < .06 ? .08 : 0))); }).join(' L'));
      P2('M' + Array.from({ length: 31 }, (_, i) => { const f = i / 30, v = f < .4 ? .62 : .62 - Math.pow((f - .4) / .6, 1.4) * .62; return X(f) + ' ' + Y(Math.max(0, v)); }).join(' L'), 0.9, hue, 0.55); break;
    case 'hp': P2('M' + Array.from({ length: 31 }, (_, i) => { const f = i / 30, v = f > .3 ? .62 : .62 * Math.pow(f / .3, 1.6); return X(f) + ' ' + Y(v); }).join(' L')); break;
    case 'drive': P2(lin([[0, .05], [.3, .2], [.5, .5], [.7, .8], [1, .95]])); break;
    case 'comb': P2('M' + Array.from({ length: 41 }, (_, i) => X(i / 40) + ' ' + Y(.45 + .3 * Math.abs(Math.cos(i / 40 * 5 * Math.PI)))).join(' L')); break;
    case 'crush': P2(lin([[0, .2], [.2, .2], [.2, .45], [.4, .45], [.4, .7], [.6, .7], [.6, .45], [.8, .45], [.8, .2], [1, .2]])); break;
    case 'lofi': P2('M' + Array.from({ length: 41 }, (_, i) => X(i / 40) + ' ' + Y(.5 + .28 * Math.sin(i / 40 * 4 * Math.PI) * (1 + .3 * Math.sin(i / 6)))).join(' L')); break;
    case 'rev': P2('M' + Array.from({ length: 31 }, (_, i) => X(i / 30) + ' ' + Y(.85 * Math.exp(-i / 9))).join(' L')); break;
    case 'dly': [0, .25, .5, .75].forEach((t, i) => P2(`M${X(.05 + t)} ${Y(0)} L${X(.05 + t)} ${Y(.8 * Math.pow(.6, i))}`, 2)); break;
    case 'cho': case 'pha': P2('M' + Array.from({ length: 41 }, (_, i) => X(i / 40) + ' ' + Y(.5 + .3 * Math.sin(i / 40 * 2 * Math.PI))).join(' L')); break;
    case 'comp': P2(lin([[0, 0], [.55, .55], [1, .7]])); P2(lin([[0, 0], [1, 1]]), .8, hue, .35); break;
    case 'eq': P2('M' + Array.from({ length: 31 }, (_, i) => X(i / 30) + ' ' + Y(.5 + .15 * Math.exp(-Math.pow((i / 30 - .15) / .12, 2)) - .08 * (i / 30))).join(' L')); break;
    case 'pump': P2(lin([[0, .1], [.05, .8], [.25, .8], [.27, .1], [.3, .8], [.5, .8], [.52, .1], [.55, .8], [.75, .8], [.77, .1], [.8, .8], [1, .8]])); break;
    case 'grain': for (let i = 0; i < 9; i++) P2(`M${X(i / 9 + .03)} ${Y(.3 + (i % 3) * .15)} l4 0`, 2.4); break;
    case 'pitch': P2('M' + Array.from({ length: 41 }, (_, i) => X(i / 40) + ' ' + Y(.5 + .25 * Math.sin(i / 40 * 4 * Math.PI))).join(' L'));
      P2('M' + Array.from({ length: 41 }, (_, i) => X(i / 40) + ' ' + Y(.5 + .25 * Math.sin(i / 40 * 8 * Math.PI))).join(' L'), 0.9, hue, 0.55); break;
    case 'stut': P2(lin([[0, .2], [.1, .2], [.1, .7], [.3, .7], [.3, .2], [.4, .2], [.4, .7], [.6, .7], [.6, .2], [1, .2]])); break;
    case 'env': P2(lin([[0, 0], [.08, .9], [.3, .65], [.75, .65], [1, 0]]));
      if (opt.dot) sv(s, 'circle', { cx: X(.5), cy: Y(.65), r: 2.6, fill: hue }); break;
    case 'dots': for (let r = 0; r < 3; r++) for (let c = 0; c < 4; c++) sv(s, 'circle', { cx: 14 + c * 13, cy: 20 + r * 15, r: 1.3, fill: hue }); break;
  }
  return box;
}

/* ====================================================================================================================
   7. Cards
   ==================================================================================================================== */
function cardPlaces(mod) { return mod.set.length; }
// Sizes the cards of a lane: all at the same knob count, the most that fits, never more than a card's own places;
// effects shrink by knobs down to one, then the least recently touched turn very narrow (today's last step, kept).
function sizeLane(cards, space, touched = []) {
  if (!cards.length) return;
  const gaps = 8 * (cards.length - 1);
  let n = Math.floor(((space - gaps) / cards.length - M.card.base) / M.card.pitch);
  cards.forEach(c => { c.vn = false; c.n = Math.max(1, Math.min(n, cardPlaces(c))); });
  const total = () => cards.reduce((a, c) => a + (c.vn ? M.card.vnW : cardW(c.n)), 0) + gaps;
  // grow cards with fewer places' leftover to the others
  let guard = 0;
  while (total() > space && guard++ < 500) {
    const big = cards.filter(c => !c.vn && c.n > 1).sort((a, b) => b.n - a.n)[0];
    if (big) { big.n--; continue; }
    const order = cards.filter(c => !c.vn).sort((a, b) => { const ia = touched.indexOf(a.layer + '.' + a.slot), ib = touched.indexOf(b.layer + '.' + b.slot);
      return (ia < 0 ? 99 : ia) - (ib < 0 ? 99 : ib); });
    if (!order.length) break; order[0].vn = true;
  }
  // a card that went very narrow frees room: give it back to the others
  guard = 0;
  while (guard++ < 200) { const c = cards.filter(c => !c.vn && c.n < Math.min(n, cardPlaces(c))).sort((a, b) => a.n - b.n)[0]; if (!c) break; c.n++; if (total() > space) { c.n--; break; } }
}
function drawCard(par, mod, x, y, ctx) {
  const ice = ctx.look === 'ice';
  const hue = hueOf(mod.kind);
  const w = mod.forceW || (mod.vn ? M.card.vnW : cardW(mod.n));
  const g = div(par, x, y, w, M.card.h, { background: P.card, borderRadius: '6px', boxShadow: ice ? P.shadow + ', inset 0 1px 0 #f3f7f9' : 'none' });
  g.dataset.card = mod.layer + '.' + mod.slot;
  const off = !!mod.off, chosen = ctx.s.cardChosen === mod.layer + '.' + mod.slot;
  if (chosen) div(par, x - 3, y - 3, w + 6, M.card.h + 6, { border: `2px solid ${P.ink}`, borderRadius: '8px' });
  if (ctx.dragFrom === mod.layer + '.' + mod.slot) g.style.opacity = 0.4;
  const pos = { x, y, w, h: M.card.h, knobs: [] };
  if (mod.vn) { // very narrow: 58 wide, the name upright, small knobs in a column (today's, kept as the last step)
    dot(g, 9, 8, mod, hue, ice);
    txt(g, mod.name, 9, 26, 12, 80, F.small, off ? P.off : P.ink, 'left', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' });
    const ks = mod.set.filter(Boolean).slice(0, 4);
    ks.forEach((k, i) => { const s = svg(g, 30, 28 + i * 20, 18, 18); const c = 9;
      sv(s, 'path', { d: arcD(c, c, 7, 0, 1), stroke: P.track, 'stroke-width': 2.2, fill: 'none' });
      if (k.f > .01) sv(s, 'path', { d: arcD(c, c, 7, k.bip ? .5 : 0, k.f), stroke: hue, 'stroke-width': 2.2, fill: 'none' });
      sv(s, 'circle', { cx: c, cy: c, r: 4.5, fill: P.cap }); });
    return pos;
  }
  // head: arrow (compact), name (click: type list), power dot, "N more", ×
  txt(g, '▾', 8, 7, 9, 12, F.small, P.dim, 'center');
  const nameCol = off ? P.off : (ice ? P.ink : hue);
  const hidden0 = mod.set.length - mod.n, slim0 = mod.n <= 2;
  const more0 = (off ? (slim0 ? 'Off ' : 'Off · ') : '') + (hidden0 > 0 ? (slim0 ? '+' + hidden0 : hidden0 + ' more') : '');
  const room = w - 9 - (mod.kind !== 'amp' && !slim0 ? 18 : 0) - (more0 ? tw(more0, F.small) + 9 : 0) - 22 - (mod.kind !== 'amp' ? 19 : 0);
  const nmW = Math.min(tw(mod.name, F.name) + 1, room);
  txt(g, mod.name, 22, 7, nmW, 14, F.name, nameCol);
  if (mod.kind !== 'amp') dot(g, 22 + nmW + 7, 9, mod, hue, ice);
  if (mod.type === 'Amp') { const ew = Math.ceil(tw('Env 1', F.knob)) + 1;
    const e = txt(g, 'Env 1', 22 + nmW + 6, 7, ew, 14, F.knob, mod.envLink ? P.ink : P.dim, 'left', mod.envLink ? { textDecoration: 'underline', textUnderlineOffset: '2px' } : {});
    if (mod.envLink) { e.dataset.link = '1'; pos.envMark = { x: x + 22 + nmW + 6, y: y + 7, w: ew, h: 14 }; } }
  const hidden = mod.set.length - mod.n;
  const slim = mod.n <= 2; // a card of one or two knobs: "+N" for "N more", no × (Clear stays in the head's menu)
  let rx = w - 9;
  if (mod.kind !== 'amp' && !slim) { txt(g, '×', rx - 11, 6, 11, 14, F.name, P.dim, 'center'); rx -= 18; }
  const more = (off ? (slim ? 'Off ' : 'Off · ') : '') + (hidden > 0 ? (ctx.unfold === mod.layer + '.' + mod.slot ? 'Less' : (slim ? '+' + hidden : hidden + ' more')) : '');
  if (more) { const mw = tw(more, F.small) + 1; txt(g, more, rx - mw, 7, mw, 14, F.small, P.dim, 'right'); rx -= mw + 8; }
  if (mod.type === 'Notes') { const ow = tw('Own arp', F.small) + 1; div(g, rx - ow - 12, 11, 7, 7, { borderRadius: '50%', border: `1.5px solid ${P.dim}` }); txt(g, 'Own arp', rx - ow, 7, ow, 14, F.small, P.dim); }
  // screen and knobs
  screen(g, M.card.screenX, M.card.screenY, M.card.screenW, M.card.screenH, mod.scr, ice ? hueOnWell(mod.kind) : hue, { dim: off, dot: mod.type === 'Amp' });
  for (let i = 0; i < mod.n; i++) {
    const k = mod.set[i];
    const cx = M.card.knob0 + M.card.pitch * i;
    pos.knobs.push({ cx: x + cx, cy: y + M.card.knobY, k });
    if (!k) continue; // a card place with no setting stays empty (D489)
    if (i === 0 && (mod.type === 'Sample')) { // the sample's name in the first knob's place; Missing in red
      if (mod.missing) { txt(g, '!', cx - 6, 46, 12, 22, '700 16px ASC', P.red, 'center'); txt(g, 'Missing', cx - 25, M.card.nameY, 50, 12, F.knob, P.red, 'center'); txt(g, 'file', cx - 25, M.card.valueY, 50, 12, F.val, P.dim, 'center'); }
      else { txt(g, 'Rhodes', cx - 25, 50, 50, 14, F.knob, P.ink, 'center'); txt(g, 'Sample', cx - 25, M.card.nameY, 50, 12, F.knob, P.dim, 'center'); txt(g, 'C3', cx - 25, M.card.valueY, 50, 12, F.val, P.ink, 'center'); }
      continue;
    }
    const kk = Object.assign({}, k, (ctx.knobState || {})[mod.layer + '.' + mod.slot + '.' + i] || {});
    knob(g, cx, M.card.knobY, kk, { hue: ice ? hueOnWell(mod.kind) : hue, idle: off, ice });
    if (kk.hover) hoverRing(g, cx, M.card.knobY, (kk.rings || []).length); // under the badge (0.10.4)
    knobWords(g, cx, M.card.nameY, kk, { off });
    const circle = ctx.badges && chosen && i < 8;
    if (circle) badge(g, cx, i + 1);
    const pinned = (ctx.s.pinOf || {})[mod.layer + '.' + mod.slot + '.' + i] || kk.pinAs;
    if (pinned) pinBadge(g, cx, M.card.knobY, pinned);
    if (kk.marks) knobMarks(g, cx, M.card.knobY, kk.marks, !!pinned, circle);
  }
  return pos;
}
const hueOnWell = kind => P[{ src: 'src', flt: 'flt', fx: 'fx', amp: 'amp' }[kind] || 'ink'];
function dot(par, x, y, mod, hue, ice) { // the power dot: on = filled with a dark ring, off = hollow (shape, not colour alone)
  const on = !mod.off;
  div(par, x, y, 10, 10, { borderRadius: '50%', border: `1.5px solid ${ice ? P.ink : (on ? hue : P.off)}`, background: on ? hue : 'transparent' }, 'sign-dot');
}
function badge(par, cx, n) { const b = div(par, cx + 9, 33, 13, 13, { borderRadius: '50%', background: P.ink }); txt(b, String(n), 0, 0, 13, 13, F.badge, P.card, 'center'); }
function plusTile(par, x, y, w, h, hue, words) {
  const t = div(par, x, y, w, h, { border: `1px dashed ${hue}`, borderRadius: '6px' });
  if (words) txt(t, words, 0, 0, w, h - 2, F.chip, P.ink, 'center');
  else txt(t, '+', 0, (h - 22) / 2 - 1, w - 2, 22, '600 18px ASC', P.ink, 'center');
  return t;
}

/* ====================================================================================================================
   8. The panel
   ==================================================================================================================== */
function buildPanel(look, s, o = {}) {
  P = PAL[look];
  const ice = look === 'ice';
  const fork = o.fork || 'A';
  const pinnedOpen = !!o.pinnedOpen;
  s.knobs = s.knobs || plainKnobs(); s.pinOf = pinMap(s);
  const y0 = M.tabs.y + M.tabs.h + M.gap + (pinnedOpen ? M.pinned.h + M.gap : 0); // first lane
  // modulator chips: 120 wide, narrowed down to 88, then a second line (11 at 88 fit on one line)
  o.modLines = s.mods.length > Math.floor((M.W - 2 * M.margin - 28 - M.mod.addW) / (M.mod.chipMin + M.mod.chipGap)) ? 2 : 1;
  const ext = o.modLines === 2 ? 54 : 0;
  const lanesH = 3 * M.lane.h + 3 * M.gap + M.mod.h + ext;
  const hintY = y0 + lanesH + M.gap, keysY = hintY + M.hint.h, H = keysY + M.keys.h;
  const root = document.createElement('div'); root.className = 'panel'; root.dataset.look = look;
  Object.assign(root.style, { width: M.W + 'px', height: H + 'px', background: P.frame });
  if (ice) div(root, 6, M.top.h, M.W - 12, hintY - 4 - M.top.h, { background: P.face, borderRadius: '12px' });
  const ctx = { look, s, root, pos: {}, unfold: o.unfold, knobState: Object.assign({}, o.knobState || {}), badges: o.badges, dragFrom: o.dragFrom };
  if (o.hoverCard) ctx.knobState[o.hoverCard] = Object.assign({}, ctx.knobState[o.hoverCard] || {}, { hover: true });

  topBar(root, s, ice, o);
  topStrip(root, s, ice, o);
  tabRow(root, s, ice, o);
  if (pinnedOpen) ctx.strip = pinnedStrip(root, s, ice, M.tabs.y + M.tabs.h + M.gap, o);

  const L = s[s.tab];
  const lanes = { y0 };
  // Sources and Filters: left lane (cards 892), right lane (Amp, Notes)
  const leftCards = M.lane.leftW - M.lane.pad * 2 - M.lane.label - M.lane.labelGap; // 892
  const rows = [['Sources', 'src', 'laneSrc', L.src, 3, 'Amp', m(s.tab, 'AMP', 'Amp', o.amp ? o.amp() : {}), 'Add a source'],
                ['Filters', 'flt', 'laneFlt', L.flt, 3, 'Voices', m(s.tab, 'NOTES', 'Notes'), 'Add a filter or shaper']];
  const emptyLayer = !L.src.length && !L.flt.length && !L.ins.length;
  rows.forEach((r, ri) => {
    const ly = y0 + ri * (M.lane.h + M.gap);
    lane(root, M.lane.leftX, ly, M.lane.leftW, M.lane.h, r[0], r[1], r[2], ice);
    const cx0 = M.lane.leftX + M.lane.pad + M.lane.label + M.lane.labelGap, cy = ly + M.lane.pad;
    const cards = r[3], hasPlus = cards.length < r[4];
    if (ri === 0 && o.srcLane) { o.srcLane(root, ctx, cx0, cy, leftCards); // question 3 C: the Sources lane laid out by the page
    } else if (emptyLayer && ri === 0) {
      plusTile(root, cx0, cy, leftCards, M.card.h, hueOf(r[1]), 'Add a source to start Layer ' + s.tab);
    } else if (!cards.length) {
      plusTile(root, cx0, cy, leftCards, M.card.h, hueOf(r[1]), '+ ' + r[7]);
    } else {
      sizeLane(cards, leftCards - (hasPlus ? M.card.plusW + M.gap : 0), s.touched);
      let x = cx0;
      cards.forEach(c => { ctx.pos[c.layer + '.' + c.slot] = drawCard(root, c, x, cy, ctx); x += (c.vn ? M.card.vnW : cardW(c.n)) + M.gap; });
      if (hasPlus) { const t = plusTile(root, x, cy, M.card.plusW, M.card.h, hueOf(r[1])); ctx.pos['plus.' + r[1]] = { x, y: cy, w: M.card.plusW, h: M.card.h }; }
    }
    lane(root, M.lane.rightX, ly, M.lane.rightW, M.lane.h, r[5], 'amp', 'laneAmp', ice);
    const rc = r[6]; rc.n = 4;
    ctx.pos[rc.layer + '.' + rc.slot] = drawCard(root, rc, M.lane.rightX + M.lane.pad + M.lane.label + M.lane.labelGap, cy, ctx);
  });
  // Effects lane
  const ey = y0 + 2 * (M.lane.h + M.gap), ecy = ey + M.lane.pad;
  if (fork === 'A') {
    lane(root, M.lane.leftX, ey, M.W - 2 * M.margin, M.lane.h, 'Layer ' + s.tab + ' effects', 'fx', 'laneFx', ice);
    const x0 = M.lane.leftX + M.lane.pad + M.lane.label + M.lane.labelGap;
    const total = M.W - M.margin - M.lane.pad - x0 - (M.lane.label + M.gap + M.lane.labelGap); // 1192
    const ins = L.ins, mas = s.master;
    const plusI = ins.length < 6, plusM = mas.length < 6;
    // as built (Rack.cpp effectsRow): the wide "+" (150) when a group is empty; the last tile needs no gap after it
    const wI = ins.length ? M.card.plusW : 150, wM = mas.length ? M.card.plusW : 150;
    const space = total - (plusI ? wI + M.gap : 0) - (plusM ? wM : -M.gap);
    const all = ins.concat(mas);
    fitFx(all, space, o.fxRule || 'even', s.touched);
    ctx.fxSpace = space;
    let x = x0;
    if (!ins.length && !mas.length) { /* both empty: two "+" words */ }
    ins.forEach(c => { ctx.pos[c.layer + '.' + c.slot] = drawCard(root, c, x, ecy, ctx); x += (c.vn ? M.card.vnW : cardW(c.n)) + M.gap; });
    if (plusI) { plusTile(root, x, ecy, ins.length ? M.card.plusW : 150, M.card.h, P.fx, ins.length ? null : '+ Add an effect'); x += (ins.length ? M.card.plusW : 150) + M.gap; }
    // the master group's own label, inside the lane
    sublabel(root, x, ey + M.lane.pad, 'Master effects', ice); x += M.lane.label + M.lane.labelGap;
    mas.forEach(c => { ctx.pos[c.layer + '.' + c.slot] = drawCard(root, c, x, ecy, ctx); x += (c.vn ? M.card.vnW : cardW(c.n)) + M.gap; });
    if (plusM) plusTile(root, x, ecy, mas.length ? M.card.plusW : 150, M.card.h, P.fx, mas.length ? null : '+ Add a master effect');
  } else { // fork 1 B: the prototype's right column
    lane(root, M.lane.leftX, ey, M.lane.leftW, M.lane.h, 'Layer ' + s.tab + ' effects', 'fx', 'laneFx', ice);
    const x0 = M.lane.leftX + M.lane.pad + M.lane.label + M.lane.labelGap;
    const ins = L.ins, plusI = ins.length < 6;
    sizeLane(ins, leftCards - (plusI ? M.card.plusW + M.gap : 0), s.touched);
    let x = x0;
    ins.forEach(c => { ctx.pos[c.layer + '.' + c.slot] = drawCard(root, c, x, ecy, ctx); x += cardW(c.n) + M.gap; });
    if (plusI) plusTile(root, x, ecy, M.card.plusW, M.card.h, P.fx);
    lane(root, M.lane.rightX, ey, M.lane.rightW, M.lane.h, 'Master effects', 'fx', 'laneFx', ice);
    const rx0 = M.lane.rightX + M.lane.pad + M.lane.label + M.lane.labelGap;
    const mas = s.master; sizeLane(mas, 292, s.touched);
    x = rx0; mas.forEach(c => { ctx.pos[c.layer + '.' + c.slot] = drawCard(root, c, x, ecy, ctx); x += (c.vn ? M.card.vnW : cardW(c.n)) + M.gap; });
  }
  // Modulation lane
  modLane(root, s, ice, y0 + 3 * (M.lane.h + M.gap), o, ctx);
  hintAndKeys(root, s, ice, hintY, o);
  ctx.H = H; ctx.y0 = y0; ctx.hintY = hintY;
  // 0.10.4's measured overlays (left out of the text check): the name's click spot, the fader's and the meter's boxes
  if (o.nameSpot) {
    const [l, slot, i] = o.nameSpot.split('.'); const k = ctx.pos[l + '.' + slot].knobs[+i];
    const nm = fit(k.k.n, F.knob, 50), w = tw(nm, F.knob), wc = tw(k.k.count, F.knob);
    const ov = div(root, 0, 0, M.W, H, { zIndex: 30 }, 'float meas'); const top = k.cy - M.card.knobY + M.card.nameY;
    div(ov, k.cx - 25, top, 50, 12, { border: `1px dashed ${P.dim}` });
    div(ov, k.cx - (w + wc + 3) / 2 - 1, top - 1, w + 2, 14, { border: `1.5px dashed ${P.ink}` });
    div(ov, k.cx - (w + wc + 3) / 2 + w + 2, top - 1, wc + 3, 14, { border: `1.5px dashed ${P.ink}` });
  }
  if (o.meterBoxes) {
    const cx = M.strip.p2x + 226; const ov = div(root, 0, 0, M.W, H, { zIndex: 30 }, 'float meas');
    div(ov, cx - 26, 56, 52, 98, { border: `1.5px dashed ${P.ink}` });
    div(ov, cx + 7, 62, 7, 64, { background: rgba(P.ink, .35) });
  }
  return ctx;
}
function lane(root, x, y, w, h, label, kind, tint, ice) {
  const l = div(root, x, y, w, h, { background: P[tint], borderRadius: '8px' });
  const lab = div(l, M.lane.pad, M.lane.pad, M.lane.label, h - 2 * M.lane.pad, { background: ice ? hueOf(kind) : 'transparent', borderRadius: '4px' });
  const ink = ice ? P[{ src: 'labSrcInk', flt: 'labFltInk', fx: 'labFxInk', amp: 'labAmpInk', env: 'labModInk' }[kind]] : (kind === 'amp' ? P.dim : hueOf(kind));
  const lh = h - 2 * M.lane.pad;
  txt(lab, label, 2, 0, 12, lh, F.lab, ink, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px', textAlign: 'center' });
  return l;
}
function sublabel(root, x, y, label, ice) {
  const lab = div(root, x, y, M.lane.label, M.lane.h - 2 * M.lane.pad, { background: ice ? P.fx : 'transparent', borderRadius: '4px', borderLeft: ice ? 'none' : `1px solid ${P.hair}` });
  txt(lab, label, 2, 0, 12, M.lane.h - 2 * M.lane.pad, F.lab, ice ? P.labFxInk : P.fx, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' });
}

/* ---- the top bar: today's items in today's order (PlayStrip.cpp), sentence case ---- */
function topBar(root, s, ice, o) {
  const y = M.top.capY, h = M.top.capH;
  const btn = (x, w, label, st = {}) => { const b = div(root, x, y, w, h, Object.assign({ background: P.topBtn, borderRadius: '6px' }, st)); txt(b, label, 0, 0, w, h, F.top, st.color || P.topInk, 'center'); return b; };
  const lw1 = Math.ceil(tw('COOL', F.logo) + 4 * 2.56) + 2;
  txt(root, 'COOL', 16, y, lw1, h, F.logo, P.topInk, 'left', { letterSpacing: '0.16em' });
  txt(root, 'SYNTH', 16 + lw1, y, 151 - 16 - lw1 - 4, h, F.logo, P.logo2, 'left', { letterSpacing: '0.16em' });
  btn(151, 22, '‹');
  const well = div(root, 181, y, 230, h, { background: P.topBtn, borderRadius: '6px' });
  txt(well, s.name + (s.edited ? ' (edited)' : ''), 10, 0, 196, h, F.topMono, P.topInk);
  txt(well, '▾', 210, 0, 12, h, F.top, P.topDim, 'center');
  btn(419, 22, '›');
  let x = 449; const sw = tw('Save', F.top) + 24; btn(x, sw, 'Save'); x += sw + 8;
  if (s.edited) { const rw = tw('Revert', F.top) + 24; btn(x, rw, 'Revert'); x += rw + 8; }
  // right side, from Prefs leftwards
  let r = M.W - M.margin;
  const rb = (label, w) => { w = w || tw(label, F.top) + 24; r -= w; btn(r, w, label); r -= 8; return r + 8; };
  rb('Prefs', 59); rb('Panic');
  r -= 22; btn(r, 22, '↷', { color: P.topDim }); r -= 4; r -= 22; btn(r, 22, '↶'); r -= 10;
  const cpu = o.noAudio ? 'No audio' : s.cpu; const cw = Math.max(44, tw(cpu, F.top) + (o.noAudio ? 14 : 0));
  r -= cw;
  if (o.noAudio) { txt(root, '!', r, y, 10, h, '700 12px ASC', ice ? P.redOnWell : P.red, 'center'); txt(root, cpu, r + 12, y, cw - 12, h, F.top, ice ? P.redOnWell : P.red, 'right'); }
  else txt(root, cpu, r, y, cw, h, F.top, s.cpuWarn ? (ice ? '#ffb35c' : P.amber) : P.topDim, 'right');
  r -= 10; const vw = tw('88/88 voices', F.top) + 2; r -= vw; txt(root, s.voices, r, y, vw, h, F.top, P.topDim, 'right'); r -= 12;
  r -= 85; const tw2 = div(root, r, y, 85, h, { background: P.topBtn, borderRadius: '6px' }); txt(tw2, s.tempo + ' BPM', 0, 0, 85, h, F.topMono, P.topInk, 'center'); r -= 8;
  // 0.10.3 has no Tap button beside the tempo
  r -= 60; const arp = btn(r, 60, ''); txt(arp, 'Arp', 24, 0, 30, h, F.top, P.topInk); div(arp, 11, 9, 8, 8, { borderRadius: '50%', border: `1.5px solid ${P.topDim}` });
  const roomX = x, roomW = r - 10 - roomX;
  txt(root, s.room, roomX, y, roomW, h, F.top, P.topDim, 'left', { textOverflow: 'ellipsis' });
}

/* ---- the top strip: the chain per layer (names, no bars until R3), one scope (all voices), Always, four faders ---- */
function topStrip(root, s, ice, o) {
  const st = M.strip;
  div(root, st.p1x, st.y, st.p1w, st.h, { background: P.plate, borderRadius: '10px' });
  div(root, st.p2x, st.y, st.p2w, st.h, { background: P.plate, borderRadius: '10px' });
  // the chain
  const chipOf = c => ({ id: c.layer + '.' + c.slot, name: c.kind === 'amp' ? 'Amp' : c.name, short: c.kind === 'amp' ? 'Amp' : c.short,
    detail: c.missing ? 'Missing' : (c.detail || (c.type === 'VA' ? (c.set[0].v) : '')), kind: c.kind, missing: c.missing });
  const rowOf = l => { const L = s[l]; if (!L.src.length) return null;
    return { src: L.src.filter(c => !c.off).map(chipOf), rest: L.flt.filter(c => !c.off).map(chipOf).concat([{ id: l + '.AMP', name: 'Amp', short: 'Amp', detail: '', kind: 'amp' }]).concat(L.ins.filter(c => !c.off).map(chipOf)) }; };
  const rows = { A: rowOf('A'), B: rowOf('B') };
  const master = s.master.filter(c => !c.off).map(chipOf);
  const JOIN = 14;
  const widthOf = (c, mode) => mode === 2 ? 14 : Math.max(36, Math.ceil(Math.max(tw(mode ? c.short : c.name, F.chip), c.detail && mode === 0 ? tw(c.detail, F.chipD) : 0)) + 16);
  const rowW = (r, mode) => r ? r.src.concat(r.rest).reduce((a, c) => a + widthOf(c, mode) + JOIN, -JOIN) : 0;
  const mW = mode => master.length ? master.reduce((a, c) => a + widthOf(c, mode) + JOIN, 0) + 16 : 0;
  let mode = Math.max(rowW(rows.A, 0), rowW(rows.B, 0)) + mW(0) > st.chainW ? 1 : 0;
  if (mode === 1) { // crowded: three lines of 26 (A, B, then the master effects after "A + B"), short names, no detail
    const CJ = 10, cw = c => Math.max(30, Math.ceil(tw(c.short, F.chip)) + 10);
    const line = (list, y, lead) => { let x = st.chainX;
      if (lead) { txt(root, lead, x, y, 38, 26, F.small, P.dim); x += 40; }
      list.forEach((c, i) => { if (i > 0) { txt(root, c.join, x, y, CJ, 26, '600 11px ASC', ice ? P.ink : P.dim, 'center'); x += CJ; }
        const w = cw(c); const d = chip(root, Object.assign({}, c, { name: c.short, detail: '' }), x, y, w, 0, s.chainChosen === c.id, ice, 26); x += w; });
      return x; };
    const ys = { A: 60, B: 92, M: 124 };
    ['A', 'B'].forEach(l => { txt(root, l, 26, ys[l], 12, 26, '700 12px ASC', s.tab === l ? P.ink : P.dim, 'center');
      const r = rows[l]; if (!r) return; const list = r.src.map((c, i) => Object.assign({ join: '+' }, c)).concat(r.rest.map(c => Object.assign({ join: '→' }, c))); line(list, ys[l]); });
    if (master.length) { txt(root, 'M', 26, ys.M, 12, 26, '700 12px ASC', P.dim, 'center'); const x = line(master.map(c => Object.assign({ join: '→' }, c)), ys.M, 'A + B →'); txt(root, '→ Out', x + 2, ys.M, 34, 26, F.small, P.dim); }
  }
  const ry = { A: st.rowA, B: st.rowB };
  let maxX = st.chainX;
  if (mode === 0) {
  ['A', 'B'].forEach(l => {
    txt(root, l, 26, ry[l], 12, st.rowH, '700 12px ASC', s.tab === l ? P.ink : P.dim, 'center');
    const r = rows[l];
    if (!r) { const t = div(root, st.chainX, ry[l], 300, st.rowH, { border: `1px dashed ${P.src}`, borderRadius: '6px' });
      txt(t, '+ Add a source to start Layer ' + l, 0, 0, 298, st.rowH - 2, F.chip, ice ? P.ink : P.ink, 'center'); return; }
    let x = st.chainX;
    r.src.concat(r.rest).forEach((c, i) => {
      if (i > 0) { txt(root, i < r.src.length ? '+' : '→', x, ry[l], JOIN, st.rowH, '600 12px ASC', ice ? P.ink : P.dim, 'center'); x += JOIN; }
      chip(root, c, x, ry[l], widthOf(c, mode), mode, s.chainChosen === c.id, ice); x += widthOf(c, mode);
    });
    maxX = Math.max(maxX, x);
  });
  if (master.length) { // both layers meet, then the master effects, then Out
    const bx = maxX + 4;
    const sv1 = svg(root, bx, st.rowA + 20, 12, st.rowB - st.rowA);
    sv(sv1, 'path', { d: `M0 0 H6 V${st.rowB - st.rowA} H0 M6 ${(st.rowB - st.rowA) / 2} H12`, stroke: ice ? P.ink : P.dim, 'stroke-width': 1.4, fill: 'none' });
    let x = bx + 16;
    master.forEach((c, i) => { if (i) { txt(root, '→', x, st.masterY, JOIN, st.rowH, '600 12px ASC', ice ? P.ink : P.dim, 'center'); x += JOIN; }
      chip(root, Object.assign({}, c), x, st.masterY, widthOf(c, mode), mode, s.chainChosen === c.id, ice); x += widthOf(c, mode); });
    txt(root, '→ Out', x + 2, st.masterY, 34, st.rowH, F.small, P.dim);
  }
  } // mode 0
  // the scope: the chosen stage, all voices (R1); the newest voice comes in R3
  const chosen = s.chainChosen ? (s.chainChosen.split('.')) : null;
  const chosenMod = chosen ? [].concat(s.A.src, s.A.flt, s.A.ins, s.B.src, s.B.flt, s.B.ins, s.master).find(c => c.layer + '.' + c.slot === s.chainChosen) : null;
  const scopeName = chosenMod ? (chosenMod.layer === 'M' ? 'Master · ' : chosenMod.layer + ' · ') + chosenMod.name : 'Output';
  const sh = chosenMod ? hueOnWell(chosenMod.kind) : P.wellInk;
  txt(root, 'Scope · ' + scopeName, st.scopeX, st.scopeHeadY, 130, 14, F.small, ice ? P.ink : (chosenMod ? hueOf(chosenMod.kind) : P.ink));
  txt(root, 'All voices', st.scopeX + 130, st.scopeHeadY, 70, 14, F.small, P.dim, 'right');
  const sb = div(root, st.scopeX, st.scopeBoxY, st.scopeW, st.scopeBoxH, { background: P.well, borderRadius: '6px' });
  const ss = svg(sb, 0, 0, st.scopeW, st.scopeBoxH);
  sv(ss, 'path', { d: `M4 ${st.scopeBoxH / 2} H${st.scopeW - 4}`, stroke: P.wellDim, 'stroke-width': .6, 'stroke-dasharray': '2 3', fill: 'none', opacity: .5 });
  sv(ss, 'path', { d: 'M' + Array.from({ length: 97 }, (_, i) => { const t = i / 96, ph = (t * 2) % 1; const v = ph < .9 ? -1 + 2 * ph / .9 : 1 - 2 * (ph - .9) / .1;
      return (4 + t * (st.scopeW - 8)).toFixed(1) + ' ' + (st.scopeBoxH / 2 - v * 22 * (1 - .25 * Math.pow(ph, 3))).toFixed(1); }).join(' L'), stroke: sh, 'stroke-width': 1.6, fill: 'none', 'data-sign': 'scope' });
  // Always: Glide A, Brightness, Space
  const ax = st.p2x;
  const lab = div(root, ax + 4, st.y + 4, 16, st.h - 8, { background: ice ? P.card : 'transparent', borderRadius: '4px' });
  txt(lab, 'Always', 2, 0, 12, st.h - 8, F.lab, ice ? P.ink : P.dim, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' });
  const ak = [S('Glide ' + s.tab, '0.0 ms', 0), S('Brightness', '0 %', .5, 1), S('Space', '0 %', .5, 1)];
  ak.forEach((k, i) => { const cx = ax + 50 + 52 * i; knob(root, cx, st.y + 40, k, { hue: P.ink, ice }); knobWords(root, cx, st.y + 62, k); });
  div(root, ax + 188, st.y + 12, 1, st.h - 24, { background: P.hair });
  // four faders: Layer A, Layer B, Effects, Volume (0 dB at four fifths, +12 dB above); Volume carries today's OUT meter
  // four faders with WP32's meters (0.10.2) at rest; 0.10.4: a pinned fader's square and the controller's marks
  FADERS_REST().forEach((f, i) => {
    f.pin = (o.faderPins || {})[i]; f.marks = (o.faderMarks || {})[i];
    faderM(root, ax + 226 + 52 * i, f, i === 3, ice, { amber: i === 3 ? -6 : 0 }); // the bus faders at fork 2 A's 0 dB
  });
}
function chip(root, c, x, y, w, mode, chosen, ice, hh) {
  const hue = hueOnWell(c.kind);
  const st = { background: P.well, borderRadius: '6px' };
  if (chosen) { st.background = mix(P.well, hue, PAL[ice ? 'ice' : 'fresh'].fillAlpha); st.boxShadow = `inset 0 0 0 2px ${hue}`; }
  const d = div(root, x, y, w, hh || M.strip.rowH, st); d.dataset.chip = c.id;
  const tcol = chosen ? P.wellInk : hue;
  if (hh) { txt(d, c.name, 3, 6, w - 6, 14, F.chip, tcol, 'center'); if (c.missing) div(d, w - 7, 3, 4, 4, { borderRadius: '50%', background: P.redOnWell }); return d; }
  txt(d, c.name, 8, 6, w - 16, 14, F.chip, tcol);
  if (mode === 0 && c.detail) txt(d, (c.missing ? '! ' : '') + c.detail, 8, 21, w - 16, 13, F.chipD, c.missing ? P.redOnWell : (chosen ? P.wellInk : P.wellDim));
  return d;
}

/* ---- tab row ---- */
function tabRow(root, s, ice, o) {
  const y = M.tabs.y, h = M.tabs.h;
  let x = M.margin;
  [['Layer A', 'A'], ['Layer B', 'B'], ['Matrix', 'M']].forEach(t => {
    const on = s.tab === t[1], w = tw(t[0], F.top) + 24 + (t[2] ? 0 : 0);
    const b = div(root, x, y, w, h, { background: on ? P.tabOn : P.btn, borderRadius: '6px', border: (!on && ice) ? `1px solid ${P.btnEdge}` : 'none' });
    txt(b, t[0], 0, 0, w - (ice && !on ? 2 : 0), h - (ice && !on ? 2 : 0), F.top, on ? P.tabOnInk : P.btnInk, 'center');
    x += w + 8;
  });
  x += 12;
  [['Balance', 'A = B', 58], ['Detune', '0.0 ct', 58], ['Spread', '0 %', 50]].forEach(b => {
    const lw = tw(b[0], F.small) + 1; txt(root, b[0], x, y, lw, h, F.small, P.dim); x += lw + 6;
    const wl = div(root, x, y + 2, b[2], 22, { background: P.well, borderRadius: '4px' }); txt(wl, b[1], 0, 0, b[2], 20, F.mono11, P.wellInk, 'center');
    div(wl, 4, 19, (b[2] - 8) * .5, 2, { background: P.wellDim }); x += b[2] + 14;
  });
  x += 2;
  const lidW = tw('Close the lid ▴', F.top) + 28;
  const lidX = M.W - M.margin - lidW, macX = pinnedButton(root, s, ice, lidX - 8, !!o.pinnedOpen);
  const ob = div(root, x, y, macX - 10 - x, h, { border: `1px solid ${P.hair}`, borderRadius: '6px' });
  const other = s.tab === 'A' ? 'B' : 'A';
  if (s.otherBox) { const lw = tw('Layer ' + other, F.top) + 1; txt(ob, 'Layer ' + other, 10, 0, lw, h - 2, F.top, P.ink); txt(ob, s.otherBox, 20 + lw, 0, macX - 10 - x - lw - 70, h - 2, F.small, P.dim, 'left', { textOverflow: 'ellipsis' }); txt(ob, 'Edit', macX - 10 - x - 40, 0, 30, h - 2, F.small, P.dim, 'right'); }
  else { const lw = tw('Layer ' + other, F.top) + 1; txt(ob, 'Layer ' + other, 10, 0, lw, h - 2, F.top, P.ink); txt(ob, 'Empty', 20 + lw, 0, 60, h - 2, F.small, P.dim); }
  const lb = div(root, lidX, y, lidW, h, { background: P.btn, borderRadius: '6px', border: ice ? `1px solid ${P.btnEdge}` : 'none' });
  txt(lb, 'Close the lid ▴', 0, 0, lidW - (ice ? 2 : 0), h - (ice ? 2 : 0), F.top, P.btnInk, 'center');
}

/* ---- the Modulation lane: chips in use, "+ Add modulator", the chosen one's panel ---- */
function modLane(root, s, ice, y, o, ctx) {
  const h = M.mod.h + (o.modLines === 2 ? 54 : 0);
  lane(root, M.margin, y, M.W - 2 * M.margin, h, 'Modulation', 'env', 'laneMod', ice);
  const x0 = M.margin + M.lane.pad + M.lane.label + M.lane.labelGap, avail = M.W - M.margin - M.lane.pad - x0;
  const n = s.mods.length;
  let cw = M.mod.chipW;
  const perLine = w => Math.floor((avail - M.mod.addW - M.mod.chipGap + M.mod.chipGap) / (w + M.mod.chipGap));
  if (perLine(cw) < n) cw = Math.max(M.mod.chipMin, Math.floor((avail - M.mod.addW) / n) - M.mod.chipGap);
  const fitN = Math.floor((avail - M.mod.addW) / (cw + M.mod.chipGap));
  let x = x0, cy = y + M.lane.pad;
  s.mods.forEach((nm, i) => {
    if (i === fitN && o.modLines === 2) { x = x0; cy += 54; }
    const k = MOD_KIND(nm), hue = P[k];
    const chosen = s.modChosen === nm;
    const st = { background: chosen ? mix(P.well, hue, P.fillAlpha) : P.well, borderRadius: '8px', boxShadow: chosen ? `inset 0 0 0 2px ${hue}` : 'none' };
    const c = div(root, x, cy, cw, M.mod.chipH, st); c.dataset.mod = nm;
    const g = svg(c, 8, 6, cw - 16, 18);
    const W = cw - 16;
    const d = k === 'env' ? `M1 17 L${W * .1} 2 L${W * .7} 4 Q${W * .9} 4 ${W - 1} 17` : k === 'lfo' && /Step/.test(nm) ? 'M1 14 H12 V6 H24 V10 H36 V3 H48 V12 H' + (W - 1) : k === 'lfo' ? `M1 9 C${W * .2} -3 ${W * .3} -3 ${W * .5} 9 S${W * .8} 21 ${W - 1} 9` : `M1 12 H${W - 1}`;
    sv(g, 'path', { d, stroke: hue, 'stroke-width': 1.6, fill: 'none' });
    txt(c, nm, 8, 28, cw - 16, 14, F.chip, chosen ? P.wellInk : P.wellInk);
    x += cw + M.mod.chipGap;
  });
  const add = plusTile(root, x, cy, M.mod.addW, M.mod.chipH, ice ? P.ink : P.env, '+ Add modulator');
  ctx.pos['plus.mod'] = { x, y: cy, w: M.mod.addW, h: M.mod.chipH };
  // the panel of the chosen modulator: name column, picture 340 by 92 (kept, WP25), knobs from 512 on a 52 pitch
  const py = cy + M.mod.chipH + 4;
  const p = div(root, x0, py, avail, M.mod.panelH, { background: P.card, borderRadius: '6px', boxShadow: ice ? P.shadow : 'none' });
  const nm = s.modChosen, k = MOD_KIND(nm), hue = P[k];
  txt(p, nm, 10, 12, 110, 16, F.name, ice ? P.ink : hue);
  txt(p, k === 'env' ? '2 destinations' : '1 destination', 10, 32, 110, 13, F.small, P.dim);
  txt(p, 'in Layer ' + s.tab, 10, 45, 110, 13, F.small, P.dim);
  if (nm === 'Env 1') txt(p, 'Always moves the level', 10, 62, 120, 13, F.small, P.dim);
  const pic = div(p, M.mod.picX - x0, 9, M.mod.picW, M.mod.picH, { background: P.well, borderRadius: '6px' });
  const ps = svg(pic, 0, 0, M.mod.picW, M.mod.picH);
  if (k === 'lfo') sv(ps, 'path', { d: 'M6 46 C70 -6 130 -6 170 46 S270 98 334 46', stroke: hue, 'stroke-width': 1.8, fill: 'none' });
  else sv(ps, 'path', { d: 'M6 86 L40 8 L120 30 L250 30 Q300 30 334 86', stroke: hue, 'stroke-width': 1.8, fill: 'none' });
  const knobs = k === 'lfo' ? [S('Shape', 'Sine', 0), S('Rate', '2.00 Hz', .4), S('Delay', '0.0 ms', 0), S('Fade', '0.0 ms', 0), '|', S('Sync', 'Off', 0), S('Division', '1/4', .4), S('Phase', '0°', 0), S('Retrigger', 'On', 1), S('One shot', 'Off', 0), S('Wheel', '0 %', 0)]
    : [S('Attack', '8.0 ms', .1), S('Decay', '500 ms', .4), S('Sustain', '90 %', .9), S('Release', '420 ms', .4), S('Times', '100 %', .5), '|', S('Delay', '0.0 ms', 0), S('Hold', '0.0 ms', 0), S('Atk curve', '-0.3', .4, 1), S('Dec curve', '-0.6', .3, 1), S('Rel curve', '-0.6', .3, 1), S('Velocity', '50 %', .5), S('Key time', '0 %', 0), S('Loop', 'Off', 0), S('One shot', 'Off', 0)];
  let kx = M.mod.knobX - x0 + 22, ki = 0;
  knobs.forEach(kk => {
    if (kk === '|') { div(p, kx - 22 + 4, 14, 1, 82, { background: P.hair }); kx += 13; return; }
    knob(p, kx, 36, kk, { hue: ice ? (k === 'lfo' ? P.ringLfo : P.ringEnv) : hue, ice });
    const pinned = (s.pinOf || {})['mod.' + nm + '.' + ki++];
    if (pinned) pinBadge(p, kx, 36, pinned);
    knobWords(p, kx, 60, kk); kx += 52;
  });
}

/* ---- hint line and keys (today's measures: 26 and 69) ---- */
function hintAndKeys(root, s, ice, y, o) {
  const hint = o.hint || 'Point at a control to see what it does.';
  const notice = !!o.notice;
  if (notice) { div(root, M.margin, y + 9, 6, 6, { borderRadius: '50%', background: P.ink === '#1f2a31' ? '#dfe7eb' : P.ink }); }
  txt(root, hint, M.margin + (notice ? 12 : 0), y, 820, M.hint.h, F.hint, ice ? (notice || o.hintStrong ? P.topInk : P.topDim) : (notice || o.hintStrong ? P.ink : P.dim));
  let r = M.W - M.margin;
  const hw = tw('Hide the keys ▾', F.small) + 2; r -= hw; txt(root, 'Hide the keys ▾', r, y, hw, M.hint.h, F.small, ice ? P.topDim : P.dim, 'right'); r -= 18;
  ['Hold', 'Velocity 100', 'Octave ‹ C4 ›', 'Keys'].forEach(w => { const ww = tw(w, F.small) + 2; r -= ww; txt(root, w, r, y, ww, M.hint.h, F.small, ice ? P.topDim : P.dim, 'right'); r -= 14; });
  const ky = y + M.hint.h + 6;
  [['Pitch', 32], ['Mod', 75]].forEach(w => { div(root, w[1], ky, 22, 56, { background: P.keysGround === '#0b0c0e' ? '#1d2026' : '#1a2127', borderRadius: '4px' });
    div(root, w[1] + 5, ky + (w[0] === 'Pitch' ? 23 : 40), 12, 9, { background: ice ? '#dfe7eb' : P.ink, borderRadius: '2px' }); });
  const kg = div(root, 105, ky, 1158, 56, { background: P.keysGround, borderRadius: '4px', overflow: 'hidden' });
  const ww = 1158 / 35;
  for (let i = 0; i < 35; i++) div(kg, i * ww + .5, 0, ww - 1, 56, { background: P.keyWhite, borderRadius: '0 0 3px 3px' });
  const blacks = [1, 2, 4, 5, 6];
  for (let o2 = 0; o2 < 5; o2++) blacks.forEach(b => div(kg, (o2 * 7 + b) * ww - 11, 0, 22, 32, { background: P.keyBlack, borderRadius: '0 0 2px 2px' }));
  div(kg, 14 * ww, 0, 14 * ww, 3, { background: P.range, opacity: .85 }); // the keyboard's range line
  const lettersAt = 14; ['A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L'].forEach((l, i) => txt(kg, l, (lettersAt + i) * ww, 40, ww, 12, F.small, '#3a3d43', 'center'));
}

/* ====================================================================================================================
   9. Overlays: the knob's box, menus, drag
   ==================================================================================================================== */
function floatPlate(root, x, y, w, h) {
  const f = div(root, x, y, w, h, { background: P.floatBg, borderRadius: '6px', boxShadow: P.floatShadow, zIndex: 20 }, 'float');
  return f;
}
function knobBox(ctx, id, ki, rows) {
  const k = ctx.pos[id].knobs[ki];
  const w = 320, h = 46 + 26 * rows.length + 8 + 30;
  let x = k.cx + 34, y = k.cy - 30, left = false;
  if (x + w > M.W - 8) { x = k.cx - 34 - w; left = true; }
  const f = floatPlate(ctx.root, x, y, w, h);
  const tail = svg(ctx.root, left ? x + w - 1 : x - 9, k.cy - 8, 10, 16); tail.style.zIndex = 21;
  sv(tail, 'path', { d: left ? 'M0 0 L10 8 L0 16 Z' : 'M10 0 L0 8 L10 16 Z', fill: P.floatBg });
  const mod = id.split('.');
  txt(f, k.k.n, 13, 9, 90, 16, F.box, P.ink);
  txt(f, (mod[0] === 'M' ? 'Master' : mod[0]) + ' · ' + ctx.pos[id].name, 13 + tw(k.k.n, F.box) + 10, 9, 150, 16, F.small, P.dim);
  txt(f, '×', w - 24, 8, 12, 16, F.name, P.dim, 'center');
  txt(f, k.k.v, 13, 27, 100, 13, F.val, P.ink);
  rows.forEach((r, i) => {
    const ry = 46 + 26 * i;
    div(f, 13, ry + 7, 9, 9, { borderRadius: '50%', background: P[r[1]] });
    txt(f, r[0], 30, ry + 4, 76, 15, F.knob, P.ink);
    const bar = div(f, 110, ry + 2, 150, 19, { background: P.well, borderRadius: '3px' });
    div(bar, 75, 3, 1, 13, { background: P.wellDim });
    div(bar, r[2] >= 0 ? 75 : 75 + 75 * r[2], 5, Math.abs(75 * r[2]), 9, { background: P[r[1]] === P.ringEnv ? P.env : P.lfo, borderRadius: '2px' });
    txt(bar, (r[2] > 0 ? '+' : '') + Math.round(r[2] * 100) + ' %', 4, 0, 60, 19, F.val, P.wellInk);
    txt(f, '×', 270, ry + 4, 14, 15, F.name, P.dim, 'center');
  });
  const fy = 46 + 26 * rows.length + 8;
  div(f, 13, fy - 4, w - 26, 1, { background: P.hair });
  let fx = 13;
  ['Show in the Matrix ›', 'Remove all', 'Reset value'].forEach(l => { const lw = tw(l, F.small) + 1; txt(f, l, fx, fy + 4, lw, 16, F.small, P.ink); fx += lw + 16; });
  return f;
}
function menu(ctx, anchor, title, groups, opt = {}) {
  const rows = []; groups.forEach(g => { if (g[0]) rows.push({ h: true, t: g[0] }); g[1].forEach(r => rows.push({ t: r })); });
  const cols = opt.cols || 1;
  const perCol = Math.ceil(rows.length / cols);
  const colW = Math.max(190, ...rows.map(r => tw(r.t, F.menu) + 40)) ;
  const w = colW * cols + 8, h = 26 + perCol * 22 + 8;
  let x = anchor.x, y = anchor.y + anchor.h + 4;
  if (y + h > ctx.H - 8) y = anchor.y - h - 4;
  if (x + w > M.W - 8) x = M.W - 8 - w;
  const f = floatPlate(ctx.root, x, y, w, h);
  txt(f, title, 12, 6, w - 24, 16, F.menuH, P.dim);
  rows.forEach((r, i) => {
    const c = Math.floor(i / perCol), ri = i % perCol;
    const rx = 4 + c * colW, ry = 26 + ri * 22;
    if (r.h) { txt(f, r.t, rx + 8, ry + 4, colW - 16, 16, F.menuH, P.dim); div(f, rx + 8, ry + 2, colW - 16, 1, { background: P.hair, opacity: .6 }); }
    else { if (opt.hot === r.t) div(f, rx, ry, colW, 22, { background: rgba(P.ink, .12), borderRadius: '4px' });
      txt(f, r.t, rx + 16, ry + 3, colW - 24, 16, F.menu, P.ink); }
  });
  return f;
}

/* ====================================================================================================================
   9b. The pins (0.10.3): the eight knobs' contents, the Pinned strip, the lid closed, the menus, the MiniLab's screen
   ==================================================================================================================== */
// The value as a bar letters it (Rack.cpp valueLettered, D438, D439): whole where it fits, else its short form, else cut
// at its end with an ellipsis. The strip and the card's knob letter alike; the hint line, the menu and the host keep it whole.
function shortForm(v) {
  const lists = { 'Tri+Saw+Pulse': 'Tri+Saw+Pls', 'Buzz Triangle': 'Buzz Tri', 'Stack Plus One': 'Stack + One', 'One Into Three': 'One Into Thr' };
  if (lists[v]) return lists[v];
  const words = { Wood: 'Wd', Metal: 'Mtl', Glass: 'Glss', Tine: 'Tn', Sine: 'Sin', Triangle: 'Tri', Saw: 'Saw', Pulse: 'Pls' };
  const m2 = v.match(/^(\w+) > (\w+) (\d+) %$/);
  if (!m2 || !words[m2[1]] || !words[m2[2]]) return '';
  return words[m2[1]] + '>' + words[m2[2]] + ' ' + m2[3] + '%';
}
function letter(v, font, room) {
  if (tw(v, font) <= room) return v;
  const s = shortForm(v); if (s && tw(s, font) <= room) return s;
  let t = v; while (t.length > 1 && tw(t + '…', font) > room) t = t.slice(0, -1);
  return t.trimEnd() + '…';
}

// A knob of the eight: a pin (one setting), a macro (several, as today), free (1 to 4: "+"), or a free 5 to 8 showing its
// default pin (Glide of the sound's layer, Brightness, Space, Volume: D467 kept as pins, Part 14 A).
// sec: the section the setting sits in, which colours its tag (WP29's lanes: Sources, Filters, effects, Amp and Voices,
// Modulation; the top strip and the tab row's read-outs take Amp's neutral).
const SEC_HUE = { src: 'src', flt: 'flt', fx: 'fx', amp: 'amp', mod: 'env' };
const PIN = (n, v, f, sec, where, o = {}) => Object.assign({ k: 'pin', n, v, f, sec, where }, o);
const MAC = (n, v, f, count) => ({ k: 'macro', n, v, f, count });
const FREE = () => ({ k: 'free' });
const DEFAULTS = [null, null, null, null, ['Glide A', '0.0 ms', 0], ['Brightness', '0 %', .5, 1], ['Space', '0 %', .5, 1], ['Volume', '0.0 dB', .8]];
const DFT = i => ({ k: 'def', n: DEFAULTS[i][0], v: DEFAULTS[i][1], f: DEFAULTS[i][2], bip: !!DEFAULTS[i][3] });
const plainKnobs = () => [MAC('Warmth', '0 %', 0, 2), MAC('Thickness', '0 %', 0, 1), FREE(), FREE(), DFT(4), DFT(5), DFT(6), DFT(7)];

// The real worst case on the strip: two Cutoffs of different layers, the longest setting name (Pick Position, 13), the
// longest value (a morph, "Triangle > Saw 42 %", lettered "Tri>Saw 42%"), a macro between pins, an idle pin, a
// modulated pin, a renamed pin (12 letters, the rename box's most), four tag colours side by side.
function pinnedSound() {
  const s = typical();
  s.name = 'Glass Pluck'; s.room = 'My sounds · Pluck · Stack'; s.edited = true;
  s.A.src = nameRow([m('A', 'G1', 'VA', { patch: { Detune: { idle: true }, Spread: { idle: true }, Mix: { idle: true } } }),
    m('A', 'G2', 'VA', { patch: { Shape: { v: 'Triangle > Saw 42 %', f: .42 } } }), m('A', 'G3', 'String')]);
  s.A.flt = [m('A', 'P1', 'Ladder', { patch: { Cutoff: { rings: [['ringEnv', .6, .82], ['ringLfo', .48, .72]] } } }), m('A', 'P2', 'Drive')];
  s.B = { src: [m('B', 'G1', 'VA')], flt: [m('B', 'P1', 'Ladder', { patch: { Cutoff: { v: '120 Hz', f: .25 } } })], ins: [m('B', 'I1', 'Chorus')] };
  s.otherBox = 'VA → Ladder → Amp → Chorus'; s.cardChosen = null; s.chainChosen = 'A.P1';
  s.knobs = [
    PIN('Cutoff', '1.69 kHz', .6, 'flt', 'A · Ladder', { rings: [['ringEnv', .6, .82], ['ringLfo', .48, .72]], id: 'A.P1.0' }),
    MAC('Swell', '42 %', .42, 3),
    PIN('Cutoff', '120 Hz', .25, 'flt', 'B · Ladder', { id: 'B.P1.0' }),
    PIN('Detune', '20 ct', .3, 'src', 'A · VA 1', { idle: true, id: 'A.G1.2' }),
    PIN('Pick Position', '35 %', .35, 'src', 'A · String', { id: 'A.G3.2' }),
    PIN('Shape', 'Triangle > Saw 42 %', .42, 'src', 'A · VA 2', { id: 'A.G2.0' }),
    PIN('Shimmer Tail', '25 %', .25, 'fx', 'Master · Reverb', { own: 'Mix', id: 'M.F2.2' }),
    PIN('Rate', '2.00 Hz', .4, 'mod', 'A · LFO 1', { id: 'mod.LFO 1.1' })];
  return s;
}
function plainSound() { const s = typical(); s.knobs = plainKnobs(); return s; }
const pinCount = s => s.knobs.filter(k => k.k === 'pin' || k.k === 'macro').length;
function pinMap(s) { const o = {}; s.knobs.forEach((k, i) => { if (k.k === 'pin' && k.id) o[k.id] = i + 1; }); return o; }

/* The pin badge on a pinned setting's own knob: a square at the knob's top left, outlined in ink, the knob's number in it.
   The controller badge of the card in hand stays a filled circle at the top right (WP29): two shapes, two corners. */
function pinBadge(par, cx, cy, n, ground) { // 0.10.4: filled with its ground (the card), so a ring under it stops at its edge
  const b = div(par, cx - 22, cy - 25, 13, 13, { border: `1.5px solid ${P.ink}`, borderRadius: '2px', background: ground || P.card }, 'sign-pin');
  txt(b, String(n), 0, 0, 10, 10, F.badge, P.ink, 'center');
}

/* The Pinned strip (D496 Part 10 B, Part 16 A): eight equal places of 152 at fixed x, knob N where the MiniLab's knob N
   is; the number, the 44 knob drawn as the setting's own knob (its arc, its rings, idle at 40 %), the name, the value in
   its unit, and the tag. Pins: the tag in the section's colour, words "A · Ladder". Macros: their own colour on the knob as
   on the cards' rings, a neutral tag "Macro · 3 settings". Defaults: a dashed tag "Default". Free 1 to 4: a quiet "+". */
function pinnedStrip(root, s, ice, y, o = {}) {
  const h = M.pinned.h;
  div(root, M.margin, y, M.W - 2 * M.margin, h, { background: P.plate, borderRadius: '8px' });
  const lab = div(root, M.margin + 4, y + 4, 16, h - 8, { background: ice ? P.card : 'transparent', borderRadius: '4px' });
  txt(lab, 'Pinned', 2, 0, 12, h - 8, F.lab, ice ? P.ink : P.dim, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' });
  const x0 = M.margin + 28, pw = M.pinned.place, pos = [];
  s.knobs.forEach((kn, i) => {
    const px = x0 + i * pw, cx = px + 24, cy = y + h / 2, wx = px + 52, room = pw - 58;
    pos.push({ x: px, y, w: pw, h, cx, cy, wx });
    txt(root, String(i + 1), px + 2, y + 6, 10, 12, F.badge, P.dim);
    if (kn.k === 'free') {
      div(root, cx - 15, cy - 15, 30, 30, { border: `1.5px dashed ${P.dim}`, borderRadius: '50%' }, 'sign-free');
      txt(root, '+', cx - 15, cy - 16, 30, 30, '600 16px ASC', P.dim, 'center');
      txt(root, 'Free', wx, y + 8, room, 14, F.name, P.dim);
      return;
    }
    let hue, words, wcol, edge, ground = P.well, dash = false;
    if (kn.k === 'pin') { hue = P[SEC_HUE[kn.sec]]; words = kn.where; wcol = hue; edge = ice ? P.well : hue; }
    else if (kn.k === 'macro') { const c = (o.macroHue || (j => P.macro[j]))(i); hue = ice ? mix(c, '#ffffff', .45) : c; words = 'Macro · ' + kn.count + (kn.count === 1 ? ' setting' : ' settings');
      wcol = o.macroTagHue ? hue : P.wellInk; edge = o.macroTagHue ? (ice ? P.well : hue) : (ice ? P.well : P.dim); }
    else { hue = P.amp; words = 'Default'; wcol = P.dim; edge = P.dim; ground = 'transparent'; dash = true; }
    knob(root, cx, cy, { f: kn.f, bip: kn.bip, rings: kn.rings || [], idle: kn.idle, boxed: o.hot === i + 1 }, { hue, ice });
    let nx = wx;
    if (kn.k === 'macro') { const gs = svg(root, wx, y + 11, 5, 8); [0, 1].forEach(c => [0, 1, 2].forEach(r => sv(gs, 'circle', { cx: 1 + c * 3, cy: 1 + r * 3, r: .8, fill: P.dim }))); nx = wx + 8; }
    txt(root, letter(kn.n, F.name, room - (nx - wx)), nx, y + 8, room - (nx - wx), 14, F.name, kn.idle ? P.dim : P.ink);
    txt(root, letter(kn.v, F.val, room), wx, y + 23, room, 13, F.val, kn.idle ? P.dim : P.ink);
    const tgw = Math.min(room, Math.ceil(tw(words, F.tag)) + 12);
    const t = div(root, wx, y + 40, tgw, 15, { background: ground, borderRadius: '3px', border: `1px ${dash ? 'dashed' : 'solid'} ${edge}` }, 'tag');
    t.dataset.tag = kn.k;
    txt(t, words, 5, 0, tgw - 12, 13, F.tag, wcol);
  });
  return pos;
}

/* The lid closed (WP29's estimate, 0.10.1 draws the rest): the top bar and the strip, a 26 row with the Pinned button and
   "Open the lid ▾", the Pinned strip 8 under it, then the sound list and the Arp and Chord box as WP30 draws them. */
function buildClosed(look, s, o = {}) {
  P = PAL[look];
  const ice = look === 'ice';
  s.knobs = s.knobs || plainKnobs(); s.pinOf = pinMap(s);
  const shown = o.pinnedShown !== false;
  const rowY = M.tabs.y, stripY = rowY + M.tabs.h + M.gap;
  const restY = stripY + (shown ? M.pinned.h + M.gap : 0), restH = 218;
  const hintY = restY + restH + M.gap, H = hintY + M.hint.h + M.keys.h;
  const root = document.createElement('div'); root.className = 'panel'; root.dataset.look = look;
  Object.assign(root.style, { width: M.W + 'px', height: H + 'px', background: P.frame });
  if (ice) div(root, 6, M.top.h, M.W - 12, hintY - 4 - M.top.h, { background: P.face, borderRadius: '12px' });
  const ctx = { look, s, root, pos: {}, knobState: {}, closed: true };
  topBar(root, s, ice, o);
  topStrip(root, s, ice, o);
  const lidW = tw('Open the lid ▾', F.top) + 28, lidX = M.W - M.margin - lidW;
  const lb = div(root, lidX, rowY, lidW, M.tabs.h, { background: P.btn, borderRadius: '6px', border: ice ? `1px solid ${P.btnEdge}` : 'none' });
  txt(lb, 'Open the lid ▾', 0, 0, lidW - (ice ? 2 : 0), M.tabs.h - (ice ? 2 : 0), F.top, P.btnInk, 'center');
  pinnedButton(root, s, ice, lidX - 8, shown);
  if (shown) ctx.strip = pinnedStrip(root, s, ice, stripY, o);
  const rest = div(root, M.margin, restY, M.W - 2 * M.margin, restH, { border: `1px dashed ${ice ? P.btnEdge : P.hair}`, borderRadius: '8px' });
  txt(rest, 'The sound list, Arp and Chord: as 0.10.1 draws them (WP30)', 0, 0, M.W - 2 * M.margin - 2, restH - 2, F.small, P.dim, 'center');
  hintAndKeys(root, s, ice, hintY, o);
  ctx.H = H; ctx.hintY = hintY; ctx.stripY = stripY;
  return ctx;
}
// The Pinned button, right-aligned at `right`: "Pinned (N) ▾" while the strip is hidden, filled and "▴" while shown; N
// counts pins and macros, not the defaults; its width is the wider label's so it never jumps.
function pinnedButton(root, s, ice, right, open) {
  const n = pinCount(s), w = Math.ceil(Math.max(tw('Pinned (' + n + ') ▾', F.top), tw('Pinned (' + n + ') ▴', F.top))) + 28;
  const b = div(root, right - w, M.tabs.y, w, M.tabs.h, { background: open ? P.tabOn : P.btn, borderRadius: '6px', border: ice && !open ? `1px solid ${P.btnEdge}` : 'none' });
  txt(b, 'Pinned (' + n + ') ' + (open ? '▴' : '▾'), 0, 0, w - (ice && !open ? 2 : 0), M.tabs.h - (ice && !open ? 2 : 0), F.top, open ? P.tabOnInk : P.btnInk, 'center');
  return right - w;
}

/* A menu with today's rows: shortcuts at the right in the dim ink, "›" for a submenu, rules, one row lit. */
function menu2(ctx, x, y, title, rows, opt = {}) {
  const fw = r => r.rule ? 0 : tw(r.t, F.menu) + (r.key ? tw(r.key, F.menuH) + 24 : 0) + (r.sub ? 18 : 0) + 40;
  const w = Math.ceil(Math.max(opt.minW || 190, ...rows.map(fw), title ? tw(title, F.menuH) + 24 : 0));
  const h = (title ? 26 : 6) + rows.reduce((a, r) => a + (r.rule ? 9 : 22), 0) + 6;
  if (opt.flip || x + w > M.W - 4) x = (opt.flipX !== undefined ? opt.flipX : M.W - 4) - w;
  if (y + h > ctx.H - 4) y = ctx.H - 4 - h;
  const f = floatPlate(ctx.root, x, y, w, h);
  if (title) txt(f, title, 12, 6, w - 24, 16, F.menuH, P.dim);
  let ry = title ? 26 : 6; const at = {};
  rows.forEach(r => {
    if (r.rule) { div(f, 8, ry + 4, w - 16, 1, { background: P.hair }); ry += 9; return; }
    if (r.hot) div(f, 4, ry, w - 8, 22, { background: rgba(P.ink, .12), borderRadius: '4px' });
    const kw = r.key ? Math.ceil(tw(r.key, F.menuH)) + 2 : 0;
    txt(f, r.t, 16, ry + 3, w - 32 - (kw ? kw + 8 : 0) - (r.sub ? 14 : 0), 16, F.menu, r.dim ? P.dim : P.ink);
    if (r.key) txt(f, r.key, w - 16 - kw, ry + 3, kw, 16, F.menuH, P.dim, 'right');
    if (r.sub) txt(f, '›', w - 24, ry + 3, 10, 16, F.menu, P.ink, 'center');
    at[r.t] = { x, y: y + ry, w, h: 22 };
    ry += 22;
  });
  const box = { x, y, w, h, at };
  ctx.boxes = (ctx.boxes || []).concat([box]);
  return box;
}
const R = (t, o = {}) => Object.assign({ t }, o);
const RULE = { rule: true };
// A card knob's menu, today's order (PanelEditor::showKnobMenu) with "Pin to knob ›" after "Modulate with ›", and
// "Unpin from knob N" under it when the setting is pinned.
function knobMenuRows(pinnedOn, hot) {
  const rows = [R('Reset', { key: 'Double-click' }), R('Enter value…', { key: 'Ctrl-click' }), R('Modulate with ›', { sub: true }),
    R('Pin to knob ›', { sub: true })];
  if (pinnedOn) rows.push(R('Unpin from knob ' + pinnedOn));
  rows.push(RULE, R('MIDI learn'), R('MIDI controller setup…'), RULE, R('Lock through sound changes'), R('Host ›', { sub: true }));
  rows.forEach(r => { if (r.t === hot) r.hot = true; });
  return rows;
}
// "Pin to knob ›": the eight by their present names; a row over a pin or a macro says what goes; a free 5 to 8 names its
// default; the knob the setting is on now says so with a tick.
function pinRows(s, setting, hot) {
  return s.knobs.map((k, i) => {
    const n = i + 1;
    let t;
    if (k.k === 'free') t = n + '  Free';
    else if (k.k === 'def') t = n + '  ' + k.n + ' · default';
    else if (k.k === 'macro') t = n + '  Replace ' + k.n + ' · macro, ' + k.count + (k.count === 1 ? ' setting' : ' settings');
    else if (k.id === setting) t = n + '  ' + k.n + ' · pinned here ✓';
    else t = n + '  Replace ' + k.n + ' · ' + k.where.replace(' · ', ' ');
    return R(t, { hot: n === hot });
  });
}

/* The MiniLab's screen (MiniLab3Protocol popup): line 1 the name, 16 characters, big; line 2 the value, 18, small; the bar
   the normalised value. Drawn at about twice the device's size; the characters are what counts. */
function minilab(par, l1, l2, f, cap) {
  const cell = document.createElement('div'); cell.className = 'cell'; par.appendChild(cell);
  const d = document.createElement('div'); d.className = 'dev'; Object.assign(d.style, { width: '300px', height: '128px', background: '#202227', borderRadius: '10px' }); cell.appendChild(d);
  const scr = div(d, 22, 14, 256, 100, { background: '#000000', borderRadius: '3px' });
  txt(scr, l1, 10, 8, 236, 30, '600 20px Plex', '#ffffff');
  txt(scr, l2, 10, 44, 236, 22, '500 15px Plex', '#ffffff');
  div(scr, 10, 78, 236, 10, { border: '1.5px solid #ffffff', borderRadius: '2px' });
  div(scr, 12, 80, 232 * f, 6, { background: '#ffffff' });
  const ch = document.createElement('div'); ch.className = 'cr'; ch.style.width = '300px'; ch.textContent = l1.length + ' / 16 · ' + l2.length + ' / 18'; cell.appendChild(ch);
  Pcap(cap, cell);
}

/* ====================================================================================================================
   9c. 0.10.4's parts: the effects lane's fit as built (three leftover rules), the grown card, the unfolded card, the
       drags, the hover ring, the marks beside the pin badge, the faders with their meters and badges, the bars
   ==================================================================================================================== */
// Rack.cpp effectsRow::fit (0.10.3), ported: the even share, the most knobs shrink first, the card touched longest ago turns
// very narrow, the room left grows them back to the even share, then the rule picks who takes what is left:
// 'even' (fork 1 A) the card showing the fewest knobs that still hides settings; 'today' (B) the card hiding the most;
// 'none' (C) nobody: the rest stays empty.
function fitFx(cards, space, rule, touched = []) {
  const n = cards.length; if (!n) return;
  const places = cards.map(c => c.set.length);
  const width = () => cards.reduce((a, c) => a + (c.vn ? M.card.vnW : cardW(c.n)), 0) + M.gap * (n - 1);
  const even = Math.floor(((space - M.gap * (n - 1)) / n - M.card.base) / M.card.pitch);
  cards.forEach((c, i) => { c.vn = false; c.n = Math.max(1, Math.min(places[i], even)); });
  const key = c => c.layer + '.' + c.slot;
  const order = cards.map((c, i) => i).sort((a, b) => { const ia = touched.indexOf(key(cards[a])), ib = touched.indexOf(key(cards[b]));
    return ((ia < 0 ? 99 : ia) - (ib < 0 ? 99 : ib)) || (b - a); });
  let guard = 0;
  while (width() > space && guard++ < 500) {
    let big = -1; order.forEach(i => { if (!cards[i].vn && cards[i].n > 1 && (big < 0 || cards[i].n > cards[big].n)) big = i; });
    if (big >= 0) { cards[big].n--; continue; }
    const old = order.find(i => !cards[i].vn); if (old === undefined) break; cards[old].vn = true;
  }
  for (guard = 0; guard < 200; guard++) {
    let sm = -1; cards.forEach((c, i) => { if (c.vn || c.n >= Math.min(even, Math.max(1, places[i]))) return; if (sm < 0 || c.n < cards[sm].n) sm = i; });
    if (sm < 0) break; cards[sm].n++; if (width() > space) { cards[sm].n--; break; }
  }
  if (rule === 'none') return;
  for (guard = 0; guard < 400; guard++) {
    let pick = -1;
    cards.forEach((c, i) => { const hid = places[i] - c.n; if (c.vn || hid <= 0) return; if (pick < 0) { pick = i; return; }
      const ph = places[pick] - cards[pick].n;
      if (rule === 'today' && hid > ph) pick = i;
      if (rule === 'even' && (c.n < cards[pick].n || (c.n === cards[pick].n && hid > ph))) pick = i; });
    if (pick < 0) break; cards[pick].n++; if (width() > space) { cards[pick].n--; break; }
  }
}
const FX_RIGHT = 1260, LEFT_RIGHT = M.lane.leftX + M.lane.leftW - M.lane.pad; // the effects lane's cards end at 1260, the left lanes' at 932
const laneRightOf = id => /\.(I|F)\d$/.test(id) ? FX_RIGHT : LEFT_RIGHT;
const modOf = (s, id) => { const [l, slot] = id.split('.'); const L = l === 'M' ? { all: s.master } : s[l];
  return (L.all || [].concat(L.src, L.flt, L.ins)).find(c => c.slot === slot); };
const GROW = { w: 292, h: 273, lineY: 113, scrX: 9, scrY: 122, scrW: 274, scrH: 142, shadow: 12 };
const across = w => Math.floor((w - M.card.base) / M.card.pitch);

/* The grown card (WP25 Part 1 A, D500): a click on a card's screen. A float over its card, at least 292 wide (widening
   to the right, moved left to stay inside its lane), its head and knob row as the card's at that width, a line at 113, the
   large screen 274 by 142 at (9, 122), 273 high, the unfolded card's shadow. */
function drawGrown(ctx, id, opt = {}) {
  const pos = ctx.pos[id], mod = modOf(ctx.s, id), ice = ctx.look === 'ice';
  const w = Math.max(pos.w, GROW.w);
  let x = pos.x; const right = laneRightOf(id);
  if (x + w > right) x = right - w;
  const f = div(ctx.root, x, pos.y, w, GROW.h, { background: P.card, borderRadius: '6px', boxShadow: P.floatShadow, zIndex: 20 }, 'float');
  f.dataset.grown = id;
  const copy = Object.assign({}, mod, { vn: false, n: Math.min(mod.set.length, across(w)), forceW: w });
  const inner = drawCard(f, copy, 0, 0, Object.assign({}, ctx, { s: Object.assign({}, ctx.s, { cardChosen: null }) }));
  div(f, 0, GROW.lineY, w, 1, { background: P.hair });
  const hue = ice ? hueOnWell(mod.kind) : hueOf(mod.kind);
  const big = screen(f, GROW.scrX, GROW.scrY, GROW.scrW, GROW.scrH, mod.scr, hue);
  if (opt.after) opt.after(big, hue);
  ctx.grown = { x, y: pos.y, w, h: GROW.h, cardX: pos.x, cardW: pos.w, knobs: inner.knobs.map(k => ({ cx: k.cx + x, cy: k.cy + pos.y, k: k.k })) };
  ctx.boxes = (ctx.boxes || []).concat([{ x, y: pos.y, w, h: GROW.h }]);
  return f;
}
// the large screens' own marks: the filter point (WP25 Part 2), the sample's start and loop marks (Part 3 A)
function filterPoint(big, hue, f, q) {
  const s = svg(big, 0, 0, GROW.scrW, GROW.scrH);
  const x = 5 + f * (GROW.scrW - 10), y = GROW.scrH - 6 - (0.62 + 0.3 * q) * (GROW.scrH - 12);
  sv(s, 'circle', { cx: x, cy: y, r: 5, fill: P.well, stroke: hue, 'stroke-width': 2, 'data-sign': 'point' });
  sv(s, 'circle', { cx: x, cy: y, r: 8.5, fill: 'none', stroke: P.wellInk, 'stroke-width': 1.5 });
}
function sampleMarks(big, hue) {
  const s = svg(big, 0, 0, GROW.scrW, GROW.scrH);
  const mk = (fx, label, dash) => { const x = Math.round(5 + fx * (GROW.scrW - 10)) + .5;
    sv(s, 'line', { x1: x, y1: 4, x2: x, y2: GROW.scrH - 4, stroke: P.wellInk, 'stroke-width': 1.5, 'stroke-dasharray': dash ? '3 2' : 'none' });
    sv(s, 'path', { d: `M${x - 4} 4 H${x + 4} L${x} 10 Z`, fill: P.wellInk }); };
  mk(.06, 'Start'); mk(.42, 'Loop start', true); mk(.78, 'Loop end', true);
  sv(s, 'rect', { x: 5 + .42 * (GROW.scrW - 10), y: GROW.scrH - 9, width: .36 * (GROW.scrW - 10), height: 3, fill: hue, opacity: .8 });
}

/* The unfolded card ("N more"): rows of knobs under its own, 76 apart from 122; 0.10.3 as many across as the card shows
   (fork 3 B), 0.10.4 at least four across, 292 wide, as the grown card (fork 3 A). B with WP25's foot repair: lifted to stay
   above the hint line, never above the editor's top + 36; past that its rows scroll with the wheel. */
function drawUnfold(ctx, id, opt = {}) {
  const pos = ctx.pos[id], mod = modOf(ctx.s, id);
  const minW = opt.wide === false ? 0 : GROW.w;
  const w = Math.max(pos.w, minW), n = Math.min(mod.set.length, across(w));
  let x = pos.x; const right = laneRightOf(id); if (x + w > right) x = right - w;
  const rows = Math.max(0, Math.ceil((mod.set.length - n) / n));
  const h = 122 + 76 * rows + 1;
  let y = pos.y, scroll = false;
  const foot = ctx.hintY - M.gap;
  if (y + h > foot) { y = Math.max(36, foot - h); if (y + h > foot) scroll = true; }
  const shown = scroll ? foot - y : h;
  const f = div(ctx.root, x, y, w, shown, { background: P.card, borderRadius: '6px', boxShadow: P.floatShadow, zIndex: 20, overflow: 'hidden' }, 'float');
  const copy = Object.assign({}, mod, { vn: false, n, forceW: w });
  drawCard(f, copy, 0, 0, Object.assign({}, ctx, { unfold: id, s: Object.assign({}, ctx.s, { cardChosen: null }) }));
  div(f, 0, 113, w, 1, { background: P.hair });
  const ice = ctx.look === 'ice', hue = ice ? hueOnWell(mod.kind) : hueOf(mod.kind);
  for (let i = n; i < mod.set.length; i++) {
    const k = mod.set[i]; if (!k) continue;
    const col = (i - n) % n, row = Math.floor((i - n) / n);
    const cx = M.card.knob0 + M.card.pitch * col, cy = 122 + 21.92 + 76 * row;
    knob(f, cx, cy, k, { hue, ice }); knobWords(f, cx, cy + 22, k);
  }
  if (scroll) { div(f, w - 6, 118, 3, Math.max(20, (shown - 122) * (shown - 122) / (h - 122)), { background: P.dim, borderRadius: '2px' }); }
  ctx.unfolded = { x, y, w, h, shown, rows, across: n, lifted: pos.y - y, scroll };
  ctx.boxes = (ctx.boxes || []).concat([{ x, y, w, h: shown }]);
  return f;
}

// The hover ring (WP31, built in 0.10.4): the shape Rack::lightUp gives a drag, in the ink: around a card knob outside its
// rings (18.5 + 3 per ring, up to two: 18.5, 21.5, 24.5), 2 wide. The strip's knob keeps WP31's ring at 21.5.
function hoverRing(par, cx, cy, rings) {
  const r = 18.5 + 3 * Math.min(rings || 0, 2) + 1;
  const g = svg(par, cx - r - 2, cy - r - 2, 2 * r + 4, 2 * r + 4);
  sv(g, 'circle', { cx: r + 2, cy: r + 2, r, fill: 'none', stroke: P.ink, 'stroke-width': 2, 'data-sign': 'hover ring' });
  return r;
}
// A controller's mark (K11, Parts.h paintControllerBadge): 11 high, at least 11 wide, 2 each side of its words, radius 2,
// filled in the ink with the panel's colour on it.
const markW = words => Math.max(11, Math.ceil(tw(words, F.tag) + 4));
function ccMark(par, x, y, words) {
  const w = markW(words);
  const d = div(par, x, y, w, 11, { background: P.ink, borderRadius: '2px' }, 'sign-mark');
  txt(d, words, 0, 0, w, 11, F.tag, P.face, 'center');
  return w;
}
// The pin badge as 0.10.4 draws it: the square filled with its ground, so a ring under it does not run through the number.
function pinSquare(par, x, y, n, ground) {
  const b = div(par, x, y, 13, 13, { border: `1.5px solid ${P.ink}`, borderRadius: '2px', background: ground }, 'sign-pin');
  txt(b, String(n), 0, 0, 10, 10, F.badge, P.ink, 'center');
  return b;
}
// A card knob's marks with 0.10.4's rule: no pin, the learned marks at the knob box's top left (cx - 24, cy - 22) as today;
// pinned, they follow the square on its line (from cx - 7, 2 after it, centred on it: cy - 24) and stop 2 before the
// controller's circle (cx + 7) on the card in hand: a mark that does not fit is not drawn (the hint still says it).
function knobMarks(par, cx, cy, marks, pinned, circle) {
  if (!marks || !marks.length) return [];
  let x = pinned ? cx - 7 : cx - 24; const y = pinned ? cy - 24 : cy - 22;
  const stop = circle ? cx + 7 : Infinity, drawn = [];
  marks.forEach(m => { const w = markW(m); if (x + w > stop) return; ccMark(par, x, y, m); drawn.push({ m, x, y, w }); x += w + 2; });
  return drawn;
}

/* The faders (WP32's meters) with 0.10.4's pin badge: a 13 square at (cx - 26, 68), on the meter columns' top line, 2
   under the controller's marks (cx - 26, 55, 11 high), 3 left of the thumb. `amber`: the meter's amber start in dB
   (-6 as built; 0 for the bus faders under fork 2 A, which then show only the over triangle). */
const MTR = { dx1: 7, dx2: 11, colW: 3, cellH: 4, topGap: 2, h: 58, lo: -60, hi: 0 };
function faderM(root, cx, f, volume, ice, o = {}) {
  const ty = M.strip.y + 10, th = 64, me = MTR;
  div(root, cx - 2, ty, 4, th, { background: P.track, borderRadius: '2px' });
  div(root, cx - 2, ty + th * (1 - f.pos), 4, th * f.pos, { background: P.ink, borderRadius: '2px', opacity: .55 });
  if (volume) div(root, cx - 9, ty + th * .2 - .5, 5, 1.5, { background: P.ink });
  const cy0 = ty + me.cellH + me.topGap, yOf = db => cy0 + me.h * (1 - Math.max(0, Math.min(1, (db - me.lo) / (me.hi - me.lo))));
  const start = o.amber == null ? -6 : o.amber, ya = yOf(start);
  [[me.dx1, f.L, f.pL], [me.dx2, f.R, f.pR]].forEach(([dx, db, pk]) => {
    div(root, cx + dx, cy0, me.colW, me.h, { background: P.mTrack });
    if (db != null && db > me.lo) {
      const yt = yOf(db);
      div(root, cx + dx, Math.max(yt, ya), me.colW, cy0 + me.h - Math.max(yt, ya), { background: P.mFill }, 'sign-mfill');
      if (db > start && start < 0) div(root, cx + dx, yt, me.colW, ya - yt, { background: P.mAmber }, 'sign-mamber');
    }
    if (pk != null && pk > me.lo) div(root, cx + dx, Math.round(yOf(Math.min(pk, 0))) - 1, me.colW, 1.5, { background: P.mTick });
  });
  if (start < 0) div(root, cx + me.dx2 + me.colW + 1, Math.round(ya), 3, 1, { background: P.ink }, 'sign-m6');
  const cw = me.dx2 + me.colW - me.dx1;
  if (volume) div(root, cx + me.dx1, ty, cw, me.cellH, { background: f.clip ? P.red : P.hair });
  else { const t = svg(root, cx + me.dx1, ty, cw, me.cellH); const tri = ice ? P.amber : P.mAmber;
    sv(t, 'path', { d: `M0 ${me.cellH} L${cw / 2} 0 L${cw} ${me.cellH} Z`, fill: f.over ? tri : 'none', stroke: f.over ? tri : P.hair, 'stroke-width': f.over ? 0 : 1 }); }
  div(root, cx - 10, ty + th * (1 - f.pos) - 5, 20, 10, { background: ice ? '#eef3f6' : P.ink, border: ice ? `1px solid ${P.ink}` : 'none', borderRadius: '3px', boxShadow: P.shadow });
  txt(root, f.n, cx - 26, ty + th + 4, 52, 12, F.knob, P.ink, 'center');
  txt(root, f.clip && volume ? 'Clip' : f.v, cx - 26, ty + th + 16, 52, 12, F.val, f.clip && volume ? P.red : P.ink, 'center');
  if (f.marks) { let x = cx - 26; f.marks.forEach(m => { x += ccMark(root, x, 55, m) + 2; }); }
  if (f.pin) pinSquare(root, cx - 26, 68, f.pin, P.plate);
}
const FADERS_REST = () => [{ n: 'Layer A', v: '0.0 dB', pos: .8 }, { n: 'Layer B', v: '0.0 dB', pos: .8 }, { n: 'Effects', v: '-3.0 dB', pos: .72 }, { n: 'Volume', v: '0.0 dB', pos: .8 }];

/* The chain's chips with WP32's bars, for fork 2: the bar along the foot on -48 to +6 dB, amber from the stage's mark,
   the notch while hard, the held peak tick. `mark` null: no amber zone (fork 2 C's inner stages). */
const SCALE = { lo: -48, hi: 6 };
const fOf = db => Math.max(0, Math.min(1, (db - SCALE.lo) / (SCALE.hi - SCALE.lo)));
function barChip(root, c, x, y, w, ice) {
  const hue = hueOnWell(c.kind);
  const d = div(root, x, y, w, M.strip.rowH, { background: P.well, borderRadius: '6px' });
  txt(d, c.name, 8, 5, w - 16, 14, F.chip, hue);
  txt(d, c.det, 8, 19, w - 16, 12, F.chipD, P.wellDim);
  const bx = 6, bw = w - 12, by = 33, bh = 4;
  div(d, bx, by, bw, bh, { background: P.barTrack, borderRadius: '1px' });
  const hard = c.mark != null && c.db >= c.mark;
  if (c.mark != null) {
    const xm = Math.round(fOf(c.mark) * bw);
    div(d, bx + xm, by, bw - xm, bh, { background: mix(P.well, P.barAmber, .22), borderRadius: '0 1px 1px 0' });
    div(d, bx + xm, 32, 1, 6, { background: P.mark }, 'sign-bmark');
  }
  const xe = fOf(c.db) * bw, xm = c.mark != null ? Math.round(fOf(c.mark) * bw) : bw;
  div(d, bx, by, Math.min(xe, xm), bh, { background: hue, borderRadius: '1px' }, 'sign-bfill');
  if (hard) { div(d, bx + xm, by, xe - xm, bh, { background: P.barAmber }, 'sign-bamber'); div(d, bx + xe - 1.5, 31, 2, 8, { background: P.barAmber, borderRadius: '1px' }, 'sign-notch'); }
  d.dataset.hard = hard ? '1' : '0';
  return d;
}
function signPairs(l) {
  const p = PAL[l], out = [];
  const add = (n, a, b, need = 3) => out.push([n, a, b, need]);
  ['src', 'flt', 'fx', 'amp'].forEach(k => add('grown screen trace ' + k + ' on the well', l === 'ice' ? p[k] : p[k], p.well));
  add('filter point ring on the well', p.wellInk, p.well); add('sample marks on the well', p.wellInk, p.well);
  add('envelope point (env) on the well', p.env, p.well); add('trace (LFO) on the well', p.lfo, p.well);
  add('hover ring on a card', p.ink, p.card); add('hover ring on the strip', p.ink, p.plate);
  add('pin square edge on a card', p.ink, p.card); add('pin square edge on the top strip', p.ink, p.plate);
  add('controller mark on a card', p.ink, p.card); add('controller mark on the top strip', p.ink, p.plate);
  add('grown card on the lane (shadow aside)', p.card, l === 'ice' ? p.plate : p.laneSrc, 1.0);
  add('bar fill (bus, Amp) on its track', p.amp, p.barTrack); add('bar amber on its zone', p.barAmber, mix(p.well, p.barAmber, .22), 1.5);
  add('bar amber on the track', p.barAmber, p.barTrack); add('bar mark in the track', p.mark, p.barTrack);
  add('meter fill on its column', p.mFill, p.mTrack); add('meter amber on its column', p.mAmber, p.mTrack);
  add('over triangle on the plate', l === 'ice' ? p.amber : p.mAmber, p.plate);
  return out;
}
function tagPairs(l) {
  const p = PAL[l];
  return [['controller mark words', p.face, p.ink], ['pin square number', p.ink, p.card], ['pin square number on the strip', p.ink, p.plate],
    ['knob words', p.ink, p.card], ['hint line', l === 'ice' ? p.topInk : p.ink, p.frame], ['chip name (fx) on the well', p.fx, p.well], ['chip line 2', p.wellDim, p.well]];
}
function lum(c) { const m = c.match(/\d+(\.\d+)?/g).map(Number); return 0.2126 * ch(m[0]) + 0.7152 * ch(m[1]) + 0.0722 * ch(m[2]); }
function ch(v) { v /= 255; return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); }
function hexRgb(h) { const n = parseInt(h.slice(1), 16); return `rgb(${n >> 16},${(n >> 8) & 255},${n & 255})`; }
function ratio(a, b) { const x = lum(a[0] === '#' ? hexRgb(a) : a), y = lum(b[0] === '#' ? hexRgb(b) : b); return (Math.max(x, y) + .05) / (Math.min(x, y) + .05); }
function parseC(c) { const m = c.match(/[\d.]+/g); if (!m) return null; const v = m.map(Number); return { r: v[0], g: v[1], b: v[2], a: v.length > 3 ? v[3] : 1 }; }
let GROUNDS = null;
function groundOf(el, pn) { // what lies under the text's middle: every painted box of the panel there, top first, composited
  const r = el.getBoundingClientRect(), x = r.left + r.width / 2, y = r.top + r.height / 2;
  if (!GROUNDS || GROUNDS.pn !== pn) GROUNDS = { pn, list: [pn, ...pn.querySelectorAll('div')].map((e, i) => {
    const cs = getComputedStyle(e); let z = 0; for (let a = e; a && a !== pn; a = a.parentElement) z = Math.max(z, Number(getComputedStyle(a).zIndex) || 0);
    return { e, i, z, c: parseC(cs.backgroundColor), b: e.getBoundingClientRect() }; }).filter(o => o.c && o.c.a > 0) };
  const hit = GROUNDS.list.filter(o => { const b = o.b; return x >= b.left && x <= b.right && y >= b.top && y <= b.bottom; })
    .sort((a, b) => (b.z - a.z) || (b.i - a.i));
  const layers = [];
  for (const o of hit) { layers.push(o.c); if (o.c.a >= 1) break; }
  let base = { r: 8, g: 9, b: 11 };
  for (let i = layers.length - 1; i >= 0; i--) { const c = layers[i]; base = { r: c.r * c.a + base.r * (1 - c.a), g: c.g * c.a + base.g * (1 - c.a), b: c.b * c.a + base.b * (1 - c.a) }; }
  return `rgb(${base.r},${base.g},${base.b})`;
}
window.__test = () => {
  const fails = [];
  document.querySelectorAll('.panel').forEach(pn => {
    const pr = pn.getBoundingClientRect();
    if (Math.abs(pr.width - M.W) > 0.5) fails.push('panel not at true size: ' + pr.width);
    const floats = [...pn.querySelectorAll('.float')].filter(f => !f.classList.contains('meas')).map(f => f.getBoundingClientRect());
    const ts = [...pn.querySelectorAll('.t')].filter(t => !t.closest('.meas') && t.textContent.trim());
    const items = ts.map(t => {
      const r = t.getBoundingClientRect(); const fl = t.closest('.float');
      // text box shrunk to the drawn text (its own box may be wider for alignment); upright text keeps its box
      const range = document.createRange(); range.selectNodeContents(t); const rr = range.getBoundingClientRect();
      const up = !!t.style.writingMode;
      return { t, up, r: (!up && rr.width) ? rr : r, scope: fl || pn, covered: !fl && floats.some(f => r.left < f.right && r.right > f.left && r.top < f.bottom && r.bottom > f.top) };
    });
    // cut off
    items.forEach(it => { const t = it.t; const cut = it.up ? t.scrollHeight > t.clientHeight + 1 : (t.scrollWidth > t.clientWidth + 1 || t.scrollHeight > t.clientHeight + 1);
      if (cut) fails.push('cut: "' + t.textContent + '"'); });
    // overlap
    for (let i = 0; i < items.length; i++) for (let j = i + 1; j < items.length; j++) {
      const a = items[i], b = items[j]; if (a.scope !== b.scope || a.covered || b.covered) continue;
      const ix = Math.min(a.r.right, b.r.right) - Math.max(a.r.left, b.r.left), iy = Math.min(a.r.bottom, b.r.bottom) - Math.max(a.r.top, b.r.top);
      if (ix > 0.5 && iy > 0.5) fails.push('overlap: "' + a.t.textContent + '" / "' + b.t.textContent + '"');
    }
    // text contrast 4.5 to 1 (the knob words of an idle knob stay full strength: D483 A)
    const annotated = !!pn.querySelector('.meas');
    items.forEach(it => { if (it.covered || annotated) return; const t = it.t; const cs = getComputedStyle(t);
      let op = 1; for (let e = t; e && e !== pn; e = e.parentElement) op *= Number(getComputedStyle(e).opacity);
      if (op < 0.99 && !t.closest('[data-dragghost]')) return; // a dimmed held card during a drag is not resting text
      const gr = groundOf(t, pn), r = ratio(cs.color, gr); if (r < 4.5) fails.push('contrast ' + r.toFixed(2) + ': "' + t.textContent + '" ' + cs.color + ' on ' + gr + ' (' + pn.dataset.look + ', ' + (pn.closest('[id]') || {}).id + ')'); });
  });
  document.querySelectorAll('.dev .t').forEach(t => { if (t.scrollWidth > t.clientWidth + 1) fails.push('MiniLab cut: "' + t.textContent + '"'); });
  ['fresh', 'ice'].forEach(l => signPairs(l).forEach(p => { const r = ratio(p[1], p[2]); if (r < p[3]) fails.push('sign ' + l + ': ' + p[0] + ' ' + r.toFixed(2)); }));
  ['fresh', 'ice'].forEach(l => tagPairs(l).forEach(p => { const r = ratio(p[1], p[2]); if (r < 4.5) fails.push('words ' + l + ': ' + p[0] + ' ' + r.toFixed(2)); }));
  const uniq = [...new Set(fails)];
  return { ok: uniq.length === 0, fails: uniq };
};
