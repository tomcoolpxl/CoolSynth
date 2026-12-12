'use strict';
/* Question 2b's own parts, over qbase.js and qlib.js (which it leaves unchanged): the lead ring on a chain chip, a layer
   tab and a card's "N more"; the pin's square beside "N more"; "N more"'s modulation dot as Rack.cpp draws it (WP15 E15);
   the hint line's room as KeysRow.cpp sets it; and the extra colour checks. */

/* ---- the sound: q2.html's hardest case. The lid closed, Layer A in view, knob 3 pinned to Layer B's VA 2 Semitone,
   which sits under "10 more" ---- */
function sound2b() {
  const s = typical();
  s.name = 'Supersaw'; s.edited = true; s.room = 'Main Stage · Lead · Stack'; s.voices = '0/0 voices'; s.cpu = 'CPU 0%';
  s.A = { src: [m('A', 'G1', 'VA', { patch: { Unison: { v: '7', f: .4 }, Detune: { v: '50 ct', f: .5 }, Level: { v: '85 %', f: .85 }, Spread: { v: '100 %', f: 1 } } })],
          flt: [m('A', 'P1', 'SVF', { patch: { Cutoff: { v: '120.0 Hz', f: .2 } } }), m('A', 'P2', 'Ladder', { patch: { Cutoff: { v: '12.0 kHz', f: .85 } } })], ins: [] };
  s.B = { src: nameRow([m('B', 'G1', 'VA', { patch: { Shape: { v: 'Sine', f: 0 } } }), m('B', 'G2', 'VA', { patch: { Semitone: { v: '+7', f: .79 }, Level: { v: '60 %', f: .6 } } })]), flt: [], ins: [] };
  s.master = [m('M', 'F1', 'Delay'), m('M', 'F2', 'Reverb', { patch: { Modulation: { v: '50 %', f: .5 } } })];
  s.mods = ['Env 1', 'LFO 1', 'Velocity', 'Pitch bend']; s.modChosen = 'Env 1';
  s.otherBox = 'VA + VA → Amp'; s.chainChosen = null; s.cardChosen = null; s.touched = [];
  s.knobs = [PIN('Cutoff', '120.0 Hz', .2, 'flt', 'A · SVF', { id: 'A.P1.0' }), MAC('Thickness', '20 %', .2, 2),
    PIN('Semitone', '+7', .79, 'src', 'B · VA 2', { id: 'B.G2.11', bip: true }), MAC('Vibrato', '30 %', .3, 1), DFT(4), DFT(5), DFT(6), DFT(7)];
  return s;
}
const layerB = s => { s.tab = 'B'; s.otherBox = 'VA → SVF → Ladder → Amp'; return s; };

/* ---- the hint lines (PlayStrip.cpp's describe lambda, WP33's order, then Knob::hint's tail) ---- */
const TAIL = D + 'drag' + D + 'Shift: fine' + D + 'double-click: reset' + D + 'right-click: menu';
const PLACE = 'Knob 3' + D + 'B' + D + 'G2 VA 2' + D + 'Semitone: +7';
const H_TODAY = PLACE + TAIL;
const WAY = steps => D + 'to see it: ' + steps.join(', ');
const H_CLOSED = PLACE + WAY(['open the lid', 'Layer B', '10 more']) + TAIL;
const H_OPEN_A = PLACE + WAY(['Layer B', '10 more']) + TAIL;
const H_OPEN_B = PLACE + WAY(['10 more']) + TAIL;
// the hint words' room (KeysRow.cpp): 17 to 8 before the fold, 1263 - 110 - 17 - 8 = 1128 in a host; 8 before the computer
// keys' group in the app (its comment: "the drawing's 842 from 17")
const ROOM = { host: 1263 - 110 - 17 - 8, app: 842 };
// the worst parts the panel can give: a renamed pin (12 letters, the rename box's most), the longest numbered source,
// the longest setting name, the longest value, two movers, the longest way (a two-digit count)
const H_WORST_TODAY = 'Knob 7, Shimmer Tail' + D + 'B' + D + 'G3 Wavetable 3' + D + 'Pick Position: Triangle > Saw 42 %' + D + 'Env 2 and LFO 1 move it' + TAIL;
const H_WORST_WAY = 'Knob 7, Shimmer Tail' + D + 'B' + D + 'G3 Wavetable 3' + D + 'Pick Position: Triangle > Saw 42 %' + D + 'Env 2 and LFO 1 move it' + WAY(['open the lid', 'Layer B', '13 more']) + TAIL;
// HintLine::fitted: cut and end with U+2026 where the words pass the room
function fitted(text, room) {
  if (tw(text, F.hint) <= room) return text;
  let t = text; while (t.length && tw(t + '…', F.hint) > room) t = t.slice(0, -1);
  return t.trimEnd() + '…';
}

/* ---- the lead ring: WP33's hover ring (the ink, 2 wide) laid on a rectangle's own edge, inside it, as a drag lights a
   compact bar's or a card's own edge (Board.cpp, DragLayer::Lit::Kind::bar and card). On a well (a chain chip) in the
   well's ink, as the well's own lettering. ---- */
function edgeRing(root, x, y, w, h, radius, col, z = 6) {
  const g = svg(root, x, y, w, h); g.style.zIndex = z;
  sv(g, 'rect', { x: 1, y: 1, width: w - 2, height: h - 2, rx: Math.max(0, radius - 1), fill: 'none', stroke: col, 'stroke-width': 2, 'data-sign': 'lead ring' });
  return g;
}
const px = v => parseFloat(v) || 0;
function chipBox(ctx, id) {
  const d = ctx.root.querySelector('[data-chip="' + id + '"]');
  return { x: px(d.style.left), y: px(d.style.top), w: px(d.style.width), h: px(d.style.height), el: d };
}
function ringChip(ctx, id) { const b = chipBox(ctx, id); edgeRing(ctx.root, b.x, b.y, b.w, b.h, 6, P.wellInk); return b; }
// the tab row as qbase's tabRow lays it: from 16, each tab its words + 24, 8 apart, 26 high at 172
function tabBoxes() {
  let x = M.margin; const out = {};
  [['Layer A', 'A'], ['Layer B', 'B'], ['Matrix', 'M']].forEach(t => { const w = tw(t[0], F.top) + 24; out[t[1]] = { x, y: M.tabs.y, w, h: M.tabs.h, words: t[0] }; x += w + 8; });
  return out;
}
function ringTab(ctx, letter) { const b = tabBoxes()[letter]; edgeRing(ctx.root, b.x, b.y, b.w, b.h, 6, P.ink); return b; }

/* ---- a card head's right end, as drawCard (and Rack.cpp's headOf) lays it: × 9 in from the right, "N more" 18 before it,
   right-aligned; the modulation dot 5 across, its middle 4 past the words' end on the capitals' top line (13.5 - 3.5) ---- */
function headOf(ctx, id) {
  const pos = ctx.pos[id], mod = modOf(ctx.s, id);
  const hidden = mod.set.length - mod.n, slim = mod.n <= 2;
  const moreRight = pos.w - 9 - (mod.kind !== 'amp' && !slim ? 18 : 0);
  const words = slim ? '+' + hidden : hidden + ' more', ww = tw(words, F.small);
  const room = pos.w - 9 - (mod.kind !== 'amp' && !slim ? 18 : 0) - (ww + 9) - 22 - 19;
  const nmW = Math.min(tw(mod.name, F.name) + 1, room);
  return { pos, mod, hidden, slim, words, moreRight, moreLeft: moreRight - ww, ww, crossL: pos.w - 20, crossR: pos.w - 9,
    powerL: 22 + nmW + 7, powerR: 22 + nmW + 17, nmW };
}
// the pin's square beside "N more": 13, filled with the card, 4 before the words, its middle on the head's (13.5)
const SQ = { size: 13, gap: 4, y: 7 };
function moreSquare(ctx, id, n) {
  const h = headOf(ctx, id);
  const x = h.moreLeft - SQ.gap - SQ.size;
  pinSquare(ctx.root, h.pos.x + Math.round(x), h.pos.y + SQ.y, n, P.card);
  return Object.assign(h, { sqL: Math.round(x), sqR: Math.round(x) + SQ.size });
}
// "N more"'s modulation dot (Rack.cpp moreDotArea), with a 1 px edge in the card's colour so a ring under it stops there
function moreDot(ctx, id, col) {
  const h = headOf(ctx, id), cx = h.pos.x + h.moreRight + 4, cy = h.pos.y + 13.5 - 3.5;
  const g = svg(ctx.root, cx - 4, cy - 4, 8, 8); g.style.zIndex = 7;
  sv(g, 'circle', { cx: 4, cy: 4, r: 3.5, fill: P.card });
  sv(g, 'circle', { cx: 4, cy: 4, r: 2.5, fill: col, 'data-sign': 'more dot' });
  return { l: h.moreRight + 1.5, r: h.moreRight + 6.5, t: 7.5, b: 12.5 };
}
// the ring on "N more" and its square: from 4 before the square to 4 past the words, 3 to 24 in the head (26), round 4
const MR = { padL: 4, padR: 4, top: 3, bottom: 24, radius: 4 };
function ringMore(ctx, id, h) {
  const l = (h.sqL != null ? h.sqL : h.moreLeft) - MR.padL, r = h.moreRight + MR.padR;
  edgeRing(ctx.root, h.pos.x + Math.round(l), h.pos.y + MR.top, Math.round(r) - Math.round(l), MR.bottom - MR.top, MR.radius, P.ink);
  return { l: Math.round(l), r: Math.round(r) };
}

/* ---- a bare hint line at true size, its words fitted to a room, a hair where the room ends ---- */
function hintStrip(par, words, room) {
  const root = document.createElement('div'); root.className = 'panel'; root.dataset.look = LOOK;
  Object.assign(root.style, { width: M.W + 'px', height: M.hint.h + 'px', background: P.frame });
  const shown = fitted(words, room);
  txt(root, shown, 17, 0, room, M.hint.h, F.hint, LOOK === 'ice' ? P.topInk : P.ink);
  div(root, 17 + room, 4, 1, M.hint.h - 8, { background: LOOK === 'ice' ? P.topDim : P.dim });
  const f = document.createElement('div'); f.className = 'frame'; f.appendChild(root); par.appendChild(f);
  return shown;
}

/* ---- the extra colour checks: the new marks 3 to 1 on their grounds ---- */
const base2b = window.__test;
window.__test = () => {
  const r = base2b();
  ['fresh', 'ice'].forEach(l => {
    const p = PAL[l];
    [['lead ring on a chain chip (the well\'s ink on the well)', p.wellInk, p.well], ['lead ring on an unchosen tab', p.ink, p.btn],
     ['lead ring on a tab, against the face round it', p.ink, l === 'ice' ? p.face : p.frame],
     ['lead ring on "N more" (on the card)', p.ink, p.card], ['square edge beside "N more"', p.ink, p.card],
     ['"N more" dot (LFO) on the card', l === 'ice' ? p.ringLfo : p.lfo, p.card]].forEach(q => {
      const v = ratio(q[1], q[2]); CONTRAST.push(l + ': ' + q[0] + ' ' + v.toFixed(2));
      if (v < 3) r.fails.push('sign ' + l + ': ' + q[0] + ' ' + v.toFixed(2)); });
    const v = ratio(p.ink, p.card); CONTRAST.push(l + ': square number on the card ' + v.toFixed(2));
    if (v < 4.5) r.fails.push('words ' + l + ': square number ' + v.toFixed(2));
  });
  r.ok = r.fails.length === 0;
  const pre = document.getElementById('meas2b');
  if (pre) pre.textContent = MEAS.concat(CONTRAST).join('\n') + '\nheight ' + document.body.scrollHeight;
  return r;
};
const CONTRAST = [];
