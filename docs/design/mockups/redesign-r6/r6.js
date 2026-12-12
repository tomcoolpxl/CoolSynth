'use strict';
/* WP34's pictures (D518, D519): only what no question page draws yet. Over base.js (qbase: r5's helpers), lib.js (qlib)
   and lib5.js (q5lib: question 4 C's layout), copied unchanged from docs/design/mockups/questions-2026-12-12/.
   Each section builds whole panels off the page and shows a crop of them; ?look=fresh (default) or ?look=ice. */

const R6 = { tabW: 14, maxAcross: 15, blockW: 44, gapL: 5, gapR: 3 };
// q12 A (D519): the raised fill and the two lines, light inside and dark outside on Fresh, the other way on Ice
const TONES = { fresh: { raise: '#23262c', inner: '#d8d5cc', outer: '#0b0c0e' }, ice: { raise: '#eef3f6', inner: '#1f2a31', outer: '#f4f8fa' } };
const isIce = () => P === PAL.ice;
const tabPlate = () => isIce() ? P.floatBg : P.btn;
const tabEdge = () => isIce() ? P.btnEdge : P.off;
const f2 = v => v.toFixed(2);
const NOTES = [];
const note = (par, s) => { NOTES.push(s); return Pcap(s, par, 'cap num'); };

/* ---- the words (q9, q10): the chain's short names as built (PlayStrip::shortNameOf), and the two renamed parts ---- */
const REAL_SHORT = { Wavetable: 'WT', String: 'Str', Sample: 'Smp', Ladder: 'Ldr', Crusher: 'Crush', Phaser: 'Pha', Flanger: 'Flng',
  Chorus: 'Cho', Delay: 'Dly', Reverb: 'Rev', Compressor: 'Comp', Stutter: 'Stut', Drive: 'Sat', DriveFx: 'Dist' };
Object.keys(T).forEach(k => { T[k].short = REAL_SHORT[k] || (k === 'DriveFx' ? 'Dist' : k); });
const SHOWN = { Drive: 'Saturator', DriveFx: 'Distortion' };
chainName = c => c.kind === 'amp' ? 'Amp' : (SHOWN[c.type] || c.type);
// the combine mode stands where the "+" stands, as a word without an arrow: lib.js's joinWidth and drawJoin (edited in
// this copy; q3 drew "Sync →")
// a module with its shown name; G2 and G3 lose Combine and Amount to the combine block (q3 C)
function mm(layer, slot, type, o = {}) {
  const x = m(layer, slot, type, o);
  if (SHOWN[type]) { x.name = SHOWN[type]; }
  if (x.kind === 'src') x.set = x.set.filter(k => !k || (k.n !== 'Combine' && k.n !== 'Amount'));
  return x;
}
// the "Env" knob (q8 A): second on the first filter slot's card, pA.voice.env2ToP1, -100 to +100 %, default +20 %
const ENVK = (v = '+20 %', f = .6) => S('Env', v, f, 1);
function withEnv(mod, k) { mod.set.splice(1, 0, k || ENVK()); return mod; }

/* ---- the side arrow (q7 C), drawn on the card's right side: a 14 wide tab, the card's right corners square, the tab's
   round. Its plate the button colour, its 1 px edge in the off words' colour (Fresh) or the button edge (Ice); the count
   of hidden settings at its top, the sign on the knob row's middle line (58), the pin square on the knob names' line (80),
   the modulation dot under it. info.ring: the hover ring (q2b A), 2 wide in the ink, inside the edge. ---- */
sideArrow = function (par, x, y, h, open, ice, info = {}) {
  const W = R6.tabW;
  const plate = div(par, x, y, W, h, { background: tabPlate(), borderRadius: '0 6px 6px 0', zIndex: 3 }, 'tab');
  plate.dataset.arrow = open ? 'open' : 'shut';
  if (!open && info.hidden) { const t = txt(par, String(info.hidden), x, y + 6, W, 12, F.badge, P.dim, 'center'); t.style.zIndex = 4; t.dataset.count = info.hidden; }
  const g = svg(par, x + 4.5, y + M.card.knobY - 4.5, 5, 9); g.style.zIndex = 4;
  sv(g, 'path', { d: open ? 'M4.2 0.8 L0.8 4.5 L4.2 8.2' : 'M0.8 0.8 L4.2 4.5 L0.8 8.2', stroke: P.ink, 'stroke-width': 1.6, fill: 'none', 'stroke-linecap': 'round', 'stroke-linejoin': 'round', 'data-sign': 'arrow' });
  const edge = div(par, x, y, W, h, { border: `1px solid ${tabEdge()}`, borderRadius: '0 6px 6px 0', zIndex: 5, pointerEvents: 'none' }, 'tab-edge');
  edge.dataset.sign = 'tab edge';
  if (info.ring) div(par, x + 1, y + 1, W - 2, h - 2, { border: `2px solid ${P.ink}`, borderRadius: '0 5px 5px 0', zIndex: 6, pointerEvents: 'none' }, 'ring');
  if (!open && info.pin) {
    const b = div(par, x + 0.5, y + M.card.nameY, 13, 13, { border: `1.5px solid ${P.ink}`, borderRadius: '2px', background: tabPlate(), zIndex: 7 }, 'sign-pin');
    txt(b, String(info.pin), 0, 0, 10, 10, F.badge, P.ink, 'center');
  }
  if (!open && info.dot) div(par, x + 3.5, y + 97.5, 7, 7, { borderRadius: '50%', background: P[info.dot], border: `1px solid ${tabPlate()}`, zIndex: 7 }, 'sign-dot');
  return plate;
};
arrowCard = function (root, ctx, mod, x, y, opt = {}) {
  const ice = ctx.look === 'ice', id = mod.layer + '.' + mod.slot;
  const full = mod.set.slice();
  const shown = Object.assign({}, mod, { set: full.slice(0, mod.n) });
  const p = drawCard(root, shown, x, y, ctx);
  const w = mod.forceW || cardW(mod.n);
  const el = [...root.querySelectorAll(`[data-card="${id}"]`)].pop(); if (el) el.style.borderRadius = '6px 0 0 6px';
  if (mod.mark) { const nw = Math.min(tw(mod.name, F.name) + 1, w - 40); const mw = Math.ceil(tw(mod.mark, F.knob)) + 1; txt(root, mod.mark, x + 22 + nw + 6, y + 7, mw, 14, F.knob, P.dim); }
  const hid = []; for (let i = mod.n; i < full.length; i++) if (full[i]) hid.push(i);
  const pins = hid.map(i => (ctx.s.pinOf || {})[id + '.' + i]).filter(Boolean).sort((a, b) => a - b);
  const dotK = hid.map(i => full[i].rings && full[i].rings[0] && full[i].rings[0][0]).find(Boolean);
  const ring = (ctx.o || {}).ringTab === id;
  sideArrow(root, x + w, y, M.card.h, !!opt.open, ice, { hidden: hid.length, pin: pins[0], dot: dotK, ring });
  p.full = full; p.mod = mod; p.outerW = w + R6.tabW; p.name = mod.name; p.tab = { x: x + w, y, w: R6.tabW, h: M.card.h, pin: pins[0], dot: dotK };
  return p;
};
const hiddenOf = c => c.set.slice(c.n).filter(Boolean).length;

/* ---- the combine block (q3 C, narrowed): 44 wide, 114 high like a card, 5 after the tab before it and 3 before the next
   card; the on/off dot as a card's power dot, the mode in a well on the head line, Amount on the knob row ---- */
function block6(root, ctx, x, y, st) {
  const ice = ctx.look === 'ice', hue = hueOf('src'), on = st.mode !== 'Off';
  const g = div(root, x, y, R6.blockW, M.card.h, { background: P.card, borderRadius: '6px', boxShadow: ice ? P.shadow + ', inset 0 1px 0 #f3f7f9' : 'none' });
  g.dataset.block = st.mode;
  dot(g, 4, 9, { off: !on }, hue, ice);
  const ww = R6.blockW - 16 - 3;
  const wl = div(g, 16, 6, ww, 16, { background: P.well, borderRadius: '4px' });
  txt(wl, st.mode, 0, 0, ww, 16, '600 10px ASC', on && !st.modeIdle ? P.wellInk : P.wellDim, 'center');
  const amt = Object.assign({}, st.amt || S('Amount', '50 %', .5), { idle: !on || !!st.amtIdle || !!st.modeIdle });
  knob(g, R6.blockW / 2, M.card.knobY, amt, { hue: ice ? hueOnWell('src') : hue, ice });
  knobWords(g, R6.blockW / 2, M.card.nameY, amt);
  if (st.ring) hoverRing(g, R6.blockW / 2, M.card.knobY, 0);
  return { x, y, w: R6.blockW, h: M.card.h, wordW: tw(st.mode, '600 10px ASC'), wellW: ww };
}

/* ---- the lanes with the side arrow on every card that hides settings; Sources with a block before G2 and G3 ---- */
function r6Lane(root, ctx, cards, x0, cy, room, kind) {
  const blocks = kind === 'src' ? Math.max(0, cards.length - 1) : 0, hasPlus = cards.length < 3;
  const extra = blocks * (R6.gapL + R6.blockW + R6.gapR - M.gap);
  sizeLane(cards, room - (hasPlus ? M.card.plusW + M.gap : 0) - R6.tabW * cards.length - extra, ctx.s.touched);
  let x = x0;
  cards.forEach((c, i) => {
    const id = c.layer + '.' + c.slot;
    if (i && blocks) { x += R6.gapL - M.gap; ctx.pos['block.' + c.slot] = block6(root, ctx, x, cy, (ctx.s.combine || {})[id] || { mode: 'Off' }); x += R6.blockW + R6.gapR; }
    if (!c.vn && hiddenOf(c) > 0) { ctx.pos[id] = arrowCard(root, ctx, c, x, cy, { open: (ctx.o || {}).openSide === id }); x += cardW(c.n) + R6.tabW + M.gap; }
    else { ctx.pos[id] = drawCard(root, c, x, cy, ctx); ctx.pos[id].name = c.name; x += (c.vn ? M.card.vnW : cardW(c.n)) + M.gap; }
  });
  if (hasPlus) { plusTile(root, x, cy, M.card.plusW, M.card.h, hueOf(kind)); ctx.pos['plus.' + kind] = { x, y: cy, w: M.card.plusW, h: M.card.h }; x += M.card.plusW; }
  else x -= M.gap;
  ctx.laneEnd = Object.assign(ctx.laneEnd || {}, { [kind]: x });
}
let FX_ARROWS = false;
const fitFx0 = fitFx;
fitFx = (cards, space, rule, touched) => fitFx0(cards, space - (FX_ARROWS ? R6.tabW * cards.length : 0), rule, touched);
function r6Fx(root, ctx, c, x, y) {
  if (c.vn || c.set.length - c.n <= 0) { c.extraW = 0; return drawCard(root, c, x, y, ctx); }
  c.extraW = R6.tabW; return arrowCard(root, ctx, c, x, y, { open: (ctx.o || {}).openSide === c.layer + '.' + c.slot });
}
const AMP_EG = () => envMod('Amp EG', 'Amp EG', ADSR1().concat([S('Level', '-8.5 dB', .6), S('Pan', '0.00', .5, 1), S('Pitch', '0', .5, 1), S('Velocity', '100 %', 1), S('Times', '100 %', .5)],
  [S('Delay', '0.0 ms', 0), S('Hold', '0.0 ms', 0), S('Atk Curve', '-0.3', .4, 1), S('Dec Curve', '-0.6', .3, 1), S('Rel Curve', '-0.6', .3, 1), S('Key Time', '0 %', 0), S('Loop', 'Off', 0), S('One Shot', 'Off', 0)]));
const EG = () => envMod('EG', 'EG', ADSR2().concat([S('Velocity', '0 %', 0), S('Times', '100 %', .5), S('Delay', '0.0 ms', 0), S('Hold', '0.0 ms', 0), S('Atk Curve', '-0.3', .4, 1),
  S('Dec Curve', '-0.6', .3, 1), S('Rel Curve', '-0.6', .3, 1), S('Key Time', '0 %', 0), S('Loop', 'Off', 0), S('One Shot', 'Off', 0)]));
function build6(look, s, o = {}) {
  FX_ARROWS = true;
  try {
    const ctx = buildC5(look, s, Object.assign({ amp: () => Object.assign(AMP_EG(), { mark: 'Env 1' }), eg: () => Object.assign(EG(), { mark: 'Env 2' }), laneCards: r6Lane, fxCard: r6Fx }, o));
    ctx.o = o; return ctx;
  } finally { FX_ARROWS = false; }
}

/* ---- the opened card: every setting, in rows of at most 15 (84 + 52 x 15 + 14 = 878, the Sources lane's room), the rows
   balanced; raised as q12 A ---- */
function acrossOf(n) { const rows = Math.ceil(n / R6.maxAcross); return { rows, across: Math.ceil(n / rows) }; }
function open6(ctx, id, opt = {}) {
  const pos = ctx.pos[id], all = (opt.set || pos.full).filter(Boolean), r = acrossOf(all.length);
  const right = /\.(I|F)\d$/.test(id) ? FX_RIGHT : ctx.G.leftW + M.margin - M.lane.pad;
  const b = sideOpen(ctx, id, Object.assign({ set: all, across: r.across }, /Amp EG|^EG$/.test(id) ? { growLeft: true } : { right }));
  const f = [...ctx.root.querySelectorAll(':scope > .float')].pop();
  const t = TONES[ctx.look];
  const from = rgbOf(P.card);
  [...f.querySelectorAll('div')].forEach(e => { if (getComputedStyle(e).backgroundColor === from) e.style.background = t.raise; });
  f.firstElementChild.style.boxShadow = 'none';
  const card = f.querySelector('[data-card]'); if (card) card.style.borderRadius = '6px 0 0 6px';
  f.firstElementChild.style.borderRadius = '6px 0 0 6px';
  if (opt.head) { const nm = pos.mod.name, nw = tw(nm, F.name) + 1; txt(f, opt.head, 22 + nw + 6, 7, Math.ceil(tw(opt.head, F.knob)) + 1, 14, F.knob, P.dim); }
  div(f, 0, 0, b.w, b.h, { border: `1px solid ${t.inner}`, borderRadius: '6px', boxShadow: `0 0 0 1px ${t.outer}, ${P.floatShadow}`, pointerEvents: 'none', zIndex: 8 }, 'edge12');
  ctx.opened = f;
  return b;
}
const rgbOf = hex => hexRgb(hex).replace(/,/g, ', ');

/* ---- the knob's box and a menu, raised the same way (D519 for every part that lies over the panel) ---- */
function raise(ctx, el) {
  const t = TONES[ctx.look];
  el.style.background = t.raise;
  el.style.boxShadow = `0 0 0 1px ${t.outer}, ${P.floatShadow}`;
  el.style.border = `1px solid ${t.inner}`;
}

/* ---- the sounds ---- */
function worst6(o = {}) {
  const s = worst(); s.tab = 'A';
  s.mods = ['LFO 1', 'Velocity', 'Pitch bend']; s.modChosen = 'LFO 1';
  const L = l => ({
    src: nameRow([mm(l, 'G1', 'Wavetable'), mm(l, 'G2', 'VA', { patch: { Pan: { rings: [['ringLfo', .35, .6]] } } }), mm(l, 'G3', 'Sample', l === 'A' ? { missing: true } : {})]),
    flt: [withEnv(mm(l, 'P1', 'Ladder', { patch: { Cutoff: { rings: [['ringEnv', .6, .7]] } } })), mm(l, 'P2', 'Drive'), mm(l, 'P3', 'Comb')],
    ins: [mm(l, 'I1', 'LoFi'), mm(l, 'I2', 'Chorus'), mm(l, 'I3', 'Phaser'), mm(l, 'I4', 'Compressor'), mm(l, 'I5', 'EQ'), mm(l, 'I6', 'DriveFx')]
  });
  s.A = L('A'); s.B = L('B');
  s.master = [mm('M', 'F1', 'Delay'), mm('M', 'F2', 'Reverb'), mm('M', 'F3', 'Room'), mm('M', 'F4', 'Pump'), mm('M', 'F5', 'Grain'), mm('M', 'F6', 'Stutter')];
  s.combine = { 'A.G2': { mode: 'Sync', amt: S('Amount', '50 %', .5), amtIdle: true }, 'A.G3': { mode: 'Ring', amt: S('Amount', '40 %', .4) } };
  s.joinWords = { 'A.G2': 'Sync', 'A.G3': 'Ring' };
  s.knobs = plainKnobs();
  s.knobs[2] = PIN('Fine', '0 ct', .5, 'src', 'A · VA', { id: 'A.G2.12' });
  s.otherBox = 'WT + VA + Sample → Ladder → Saturator → Comb → Amp → 6 effects';
  return Object.assign(s, o);
}
function typical6() {
  const s = soundC();
  s.A.src = nameRow([mm('A', 'G1', 'VA', { patch: { Unison: { v: '7', f: .4 }, Detune: { v: '50 ct', f: .5 }, Level: { v: '85 %', f: .85 } } }), mm('A', 'G2', 'VA', { patch: { Level: { v: '80 %', f: .8 } } })]);
  s.A.flt = [withEnv(mm('A', 'P1', 'Ladder', { patch: { Cutoff: { v: '1.69 kHz', f: .6, rings: [['ringEnv', .6, .7]] } } }))];
  s.A.ins = [mm('A', 'I1', 'Compressor'), mm('A', 'I2', 'DriveFx')];
  s.master = [mm('M', 'F1', 'Delay'), mm('M', 'F2', 'Reverb')];
  s.combine = { 'A.G2': { mode: 'Off', amt: S('Amount', '50 %', .5) } };
  s.mods = ['LFO 1', 'Velocity', 'Pitch bend']; s.modChosen = 'LFO 1';
  return s;
}

/* ---- the page's parts ---- */
function section(title, words) {
  const d = document.createElement('section'); d.className = 'opt'; doc.appendChild(d);
  const h = document.createElement('h2'); h.textContent = title; d.appendChild(h);
  if (words) Pcap(words, d, 'cap');
  return d;
}
const laneCrop = (d, ctx, row, extra = 0, x = 0, w = M.W) => cropOf(d, ctx, [x, ctx.rows[row] - 4 - extra, w, M.lane.h + 8 + extra]);
const lanesOf = look => { const p = PAL[look]; return [['card', p.card], ['Sources lane', p.laneSrc], ['Filters lane', p.laneFlt], ['Amp lane', p.laneAmp], ['Modulation lane', p.laneMod], ['effects lane', p.laneFx]]; };

function render() {
  const L = LOOK, ice = L === 'ice';
  P = PAL[L];

  /* ======== 1. the side arrow on each kind of card ======== */
  let d = section('1. The side arrow on each kind of card',
    'A 14 wide tab on the card\'s right side, in place of "N more": the count of hidden settings at its top, the sign on the knob row\'s line, the pin square on the knob names\' line, the modulation dot under it. A card that hides nothing, a very narrow card and a compact card have no tab.');
  sub(d, 'The fullest Sources lane: three sources, two combine blocks, three knobs a card. VA hides Fine (pinned on knob 3: the square "3") and Pan (moved by LFO 1: the dot)');
  const s1 = build6(L, worst6());
  laneCrop(d, s1, 'src');
  const tabG2 = s1.pos['A.G2'].tab;
  sub(d, 'You point at knob 3 in the Pinned strip: its ring, and the ring inside VA\'s tab (q2b A: the tab is the way to the hidden Fine)');
  const s1b = build6(L, worst6(), { pinnedOpen: true, ringTab: 'A.G2' });
  const hot = s1b.strip[2]; ringAt(s1b.root, hot.cx, hot.cy, 0); pointer(s1b.root, hot.cx + 6, hot.cy + 4);
  cropOf(d, s1b, [0, OPEN_Y - 4, M.W, M.pinned.h + M.gap + M.lane.h + 8]);
  sub(d, 'The fullest Filters lane and Filter env: the Ladder, the Saturator, the Comb at three knobs; EG with its count');
  const s1c = build6(L, worst6());
  laneCrop(d, s1c, 'flt');
  sub(d, 'The fullest effects lane: cards of one knob carry the tab, very narrow cards do not (a click on them opens them whole, as today)');
  const s1d = build6(L, worst6());
  laneCrop(d, s1d, 'fx');
  sub(d, 'A card that hides nothing: one filter, the Comb shows all four; no tab, its 14 stay at the lane\'s end');
  const s1f = (() => { const s = typical6(); s.A.flt = [mm('A', 'P1', 'Comb')]; return build6(L, s); })();
  laneCrop(d, s1f, 'flt');
  // the numbers
  const edgeList = lanesOf(L).concat([['tab plate', tabPlate()]]);
  const edgeR = edgeList.map(([n, c]) => n + ' ' + f2(ratio(tabEdge(), c)));
  note(d, 'Tab ' + L + ': plate ' + tabPlate() + ', edge ' + tabEdge() + ' against ' + edgeR.join(', ') + ' (min ' + f2(Math.min(...edgeList.map(e => ratio(tabEdge(), e[1])))) + '); the plate alone against the card ' + f2(ratio(tabPlate(), P.card)) + '.');
  note(d, 'Tab ' + L + ': sign (ink) on the plate ' + f2(ratio(P.ink, tabPlate())) + ', count (dim) ' + f2(ratio(P.dim, tabPlate())) + ', pin square (ink) ' + f2(ratio(P.ink, tabPlate())) + ', LFO dot ' + f2(ratio(P.ringLfo, tabPlate())) + ', envelope dot ' + f2(ratio(P.ringEnv, tabPlate())) + '.');
  const g2 = s1.pos['A.G2'];
  note(d, 'Places, VA in the fullest lane: card ' + g2.x + ' to ' + (g2.x + g2.w) + ', tab ' + tabG2.x + ' to ' + (tabG2.x + tabG2.w) + '; the sign\'s middle at y ' + (tabG2.y + M.card.knobY) + ' = the knob row ' + g2.knobs[0].cy + ' (offset ' + (tabG2.y + M.card.knobY - g2.knobs[0].cy) + '); the square\'s top ' + (tabG2.y + M.card.nameY) + ' = the knob names\' top ' + (g2.y + M.card.nameY) + ' (offset 0). The last knob\'s 48 box (as the app places it, 83 + 52k) ends ' + (g2.x + M.card.knob0 + M.card.pitch * (g2.knobs.length - 1) + 26) + ', 24 circle round the tab\'s middle from ' + (tabG2.x + 7 - 12) + ': ' + (tabG2.x + 7 - 12 - (g2.x + M.card.knob0 + M.card.pitch * (g2.knobs.length - 1) + 26)) + ' apart (WCAG 2.5.8 spacing: 0 or more passes).');
  const ks = ['A.G1', 'A.G2', 'A.G3'].map(id => s1.pos[id].knobs.length), kf = ['A.P1', 'A.P2', 'A.P3'].map(id => s1c.pos[id].knobs.length);
  const fxS = s1d.fxShown;
  note(d, 'Knobs at the worst case: Sources ' + ks.join(' + ') + ' = ' + ks.reduce((a, b) => a + b) + ' (lane ends ' + s1.laneEnd.src + ', room to 918), Filters ' + kf.join(' + ') + ' = ' + kf.reduce((a, b) => a + b) + ', effects ' + fxS.reduce((a, c) => a + c.n, 0) + ' knobs on ' + fxS.filter(c => !c.vn).length + ' cards, ' + fxS.filter(c => c.vn).length + ' very narrow.');

  /* ======== 2. the opened card ======== */
  d = section('2. An opened card: rows, width, place; raised (q12 A)',
    'The tab opens the card to every setting it has, in rows of at most 15, the rows balanced (rows = ceil(places / 15), across = ceil(places / rows)). It grows to the right from the card\'s left edge, moved left to end at its lane\'s card edge (918 in Sources and Filters, 1260 in the effects); the envelope cards grow to the left from 1260. One open at a time; the tab ("‹") closes it, so do Escape and a press outside.');
  sub(d, 'Far from the edge: VA 1 (14 places) opened in one row over VA 2 and the block');
  const s2 = build6(L, typical6(), { openSide: 'A.G1' });
  const o2 = open6(s2, 'A.G1'); pointer(s2.root, o2.x + o2.w - 6, o2.y + 68, 'hand');
  laneCrop(d, s2, 'src', 0);
  note(d, 'VA 1 opened ' + o2.w + ' by ' + o2.h + ' at (' + o2.x + ', ' + o2.y + '), ' + o2.across + ' across, ' + o2.rows + ' row; ends ' + (o2.x + o2.w) + ' (lane edge 918); covers ' + (o2.covers.join(', ') || 'nothing') + '; 0 px into the Filters lane.');
  const lastTab = c => { const ids = Object.keys(c.pos).filter(k => /\.(I|F)\d$/.test(k) && c.pos[k].tab); return ids.sort((a, b) => c.pos[b].x - c.pos[a].x)[0]; };
  const s2t = build6(L, typical6(), { pinnedOpen: true }), farId = lastTab(s2t);
  sub(d, 'Near the edge, the Pinned strip open: the master ' + s2t.pos[farId].name + ' (' + s2t.pos[farId].full.length + ' places), the lane\'s last card with a tab, opened and moved left to end at 1260');
  const s2b = build6(L, typical6(), { pinnedOpen: true, openSide: farId });
  const o2b = open6(s2b, farId); pointer(s2b.root, o2b.x + o2b.w - 6, o2b.y + 68, 'hand');
  cropOf(d, s2b, [560, s2b.rows.fx - 4, 720, M.lane.h + 8 + M.gap + M.hint.h]);
  note(d, s2b.pos[farId].name + ' opened ' + o2b.w + ' by ' + o2b.h + ' at (' + o2b.x + ', ' + o2b.y + '), its card at ' + s2b.pos[farId].x + '; foot ' + (o2b.y + o2b.h) + ', the hint line at ' + s2b.hintY + ' (' + (s2b.hintY - o2b.y - o2b.h) + ' clear). The lowest any opened card reaches: an effect with the strip open, one row, ' + (o2b.y + o2b.h) + '.');
  const t = TONES[L];
  const edges = lanesOf(L).concat([['ink words', P.ink], ['dim words', P.dim], ['off words', P.off], ['knob track', P.track], ['sources arc', P.src], ['filters arc', P.flt], ['effects arc', P.fx], ['Amp arc', P.amp], ['envelope ring', P.ringEnv], ['LFO ring', P.ringLfo], ['tab plate', tabPlate()], ['tab edge', tabEdge()]]);
  const best = edges.map(([n, c]) => [n, Math.max(ratio(t.inner, c), ratio(t.outer, c))]);
  note(d, 'Raised ' + L + ': fill ' + t.raise + ', a 1 px line ' + t.inner + ' inside and a 1 px line ' + t.outer + ' outside, the float shadow. The edge against what it lies over (the better of the two lines): ' + best.map(b => b[0] + ' ' + f2(b[1])).join(', ') + '; min ' + f2(Math.min(...best.map(b => b[1]))) + '.');
  note(d, 'Rule, measured: one row up to 15 places (826 wide at 14, 878 at 15), two rows from 16 (16: 8 + 8, 514 by 198; 17: 9 + 8, 566 by 198); every effect (at most 12 places) opens in one row, at most 722 wide.');

  /* ======== 3. Amp EG and EG opened ======== */
  d = section('3. Amp EG and EG opened, their final contents',
    'Amp EG: Env 1\'s settings with Level, Pan and Pitch (Velocity is Env 1\'s own), 17 places: two rows, 9 and 8. EG: Env 2\'s settings, no Amount (q8 puts the amount on the filter card as "Env"), 14 places: one row. The head says which envelope and how many destinations; the card\'s screen keeps the envelope\'s picture, Loop as a line and One Shot dashed as the modulator panel draws them today.');
  sub(d, 'Amp EG opened');
  const s3 = build6(L, typical6(), { openSide: 'Amp EG' });
  const o3 = open6(s3, 'Amp EG', { head: 'Env 1 · 1 destination' }); pointer(s3.root, o3.x + o3.w - 6, o3.y + 68, 'hand');
  cropOf(d, s3, [400, s3.rows.src - 4, 880, 2 * (M.lane.h + M.gap) + 4]);
  note(d, 'Amp EG opened ' + o3.w + ' by ' + o3.h + ' at (' + o3.x + ', ' + o3.y + '), ' + o3.across + ' across, 2 rows; row 1 at y ' + (o3.y + 58) + ' = the VA\'s ' + s3.pos['A.G1'].knobs[0].cy + ' (offset 0), row 2 at ' + (o3.y + 58 + 84) + '; covers ' + o3.covers.join(', ') + '.');
  sub(d, 'EG opened');
  const s3b = build6(L, typical6(), { openSide: 'EG' });
  const o3b = open6(s3b, 'EG', { head: 'Env 2 · 1 destination' }); pointer(s3b.root, o3b.x + o3b.w - 6, o3b.y + 68, 'hand');
  cropOf(d, s3b, [400, s3b.rows.flt - 4, 880, M.lane.h + 8 + M.gap + 60]);
  note(d, 'EG opened ' + o3b.w + ' by ' + o3b.h + ' at (' + o3b.x + ', ' + o3b.y + '), ' + o3b.across + ' across, one row; foot ' + (o3b.y + o3b.h) + ', the Modulation lane from ' + s3b.rows.mod + ': ' + (s3b.rows.mod - o3b.y - o3b.h) + ' clear (q6 drew 15 places in two rows of 9, 566 by 198, over 7 of the lane\'s knobs).');

  /* ======== 4. the combine block ======== */
  d = section('4. The combine block',
    'Between two source cards: the on/off dot, the mode in a well (a click steps through the modes the type uses), Amount. Narrowed from q3\'s 60 to 44, set 5 after the tab and 3 before the next card, so three sources keep three knobs each with the tabs. It stays when Off (the word "Off", Amount pale), so switching it on moves nothing.');
  const two = mode => { const s = typical6(); s.combine = { 'A.G2': mode }; return build6(L, s); };
  sub(d, 'Off: the block stays; the chain shows "+"');
  const s4 = two({ mode: 'Off', amt: S('Amount', '50 %', .5) }); laneCrop(d, s4, 'src', 0, 0, 940);
  sub(d, 'Sync: Amount pale (Sync takes no amount, its hint says so)');
  const s4b = two({ mode: 'Sync', amt: S('Amount', '50 %', .5), amtIdle: true }); laneCrop(d, s4b, 'src', 0, 0, 940);
  sub(d, 'A type that has not got the mode set: a Noise after Sync; the word pale, Amount pale, the hint offers Ring');
  const s4c = (() => { const s = typical6(); s.A.src = [mm('A', 'G1', 'VA'), mm('A', 'G2', 'Noise')]; s.combine = { 'A.G2': { mode: 'Sync', modeIdle: true, amt: S('Amount', '50 %', .5) } }; return build6(L, s); })();
  laneCrop(d, s4c, 'src', 0, 0, 940);
  sub(d, 'The chain at full size: "Sync" in place of "+"; Saturator and Distortion whole');
  const s4d = (() => { const s = typical6(); s.combine = { 'A.G2': { mode: 'Sync' } }; s.joinWords = { 'A.G2': 'Sync' }; s.A.flt = [mm('A', 'P1', 'Drive'), withEnv(mm('A', 'P2', 'Ladder'))];
    s.A.ins = [mm('A', 'I1', 'DriveFx')]; s.master = [mm('M', 'F1', 'Reverb')]; return build6(L, s); })();
  cropOf(d, s4d, [0, 48, 844, 120]);
  const fullW = n => Math.max(36, Math.ceil(Math.max(tw(n, F.chip), tw('Silent', F.chipD))) + 16);
  note(d, 'Full size: the chip "Saturator" ' + fullW('Saturator') + ' wide and "Distortion" ' + fullW('Distortion') + ' (each was "Drive", ' + fullW('Drive') + '); the join "Sync" ' + joinWidth('Sync', false) + ' (the "+" 14). This chain ends ' + Math.round(s4d.s._chainRight) + ' (' + (s4d.s._chainCrowded ? 'crowded' : 'fits the 612') + ').');
  sub(d, 'The fullest chain, crowded: "Sync" and "Ring" as joins, "Sat" and "Dist" as the short names');
  const s4e = build6(L, worst6());
  cropOf(d, s4e, [0, 48, 844, 120]);
  const b2 = s4b.pos['block.G2'];
  note(d, 'Block ' + L + ': 44 by 114; the mode well 25 by 16 at (16, 6), "Sync" ' + f2(b2.wordW) + ' wide in it; Amount\'s middle at y 58 = the cards\' knob row (offset 0), its name and value at 80 and 92 = the cards\' (offset 0). Words: mode on the well ' + f2(ratio(P.wellInk, P.well)) + ', pale mode ' + f2(ratio(P.wellDim, P.well)) + '.');
  const kTwo = ['A.G1', 'A.G2'].map(id => s4.pos[id].knobs.length);
  note(d, 'Knobs: two sources with the block ' + kTwo.join(' and ') + '; three sources ' + ks.join(', ') + ' (with q3\'s 60 block and the tabs: 878 - 3 x 14 - 2 x 8 - 2 x 68 = 684, 228 a card, 2 knobs each). Chain: the fullest, crowded, line A ends ' + Math.round(s4e.s._crowdLines.A.end) + ' (' + (s4e.s._crowdLines.A.fits ? 'fits' : 'does not fit') + ', ' + s4e.s._crowdLines.A.codes + ' names cut to codes), line M ' + Math.round(s4e.s._crowdLines.M.end) + '.');
  const sw = (() => { const s = worst6(); s.A.flt[1].name = 'Saturator'; T.Drive.short = 'Saturator'; T.DriveFx.short = 'Distortion'; const c = build6('fresh', s); T.Drive.short = 'Sat'; T.DriveFx.short = 'Dist'; P = PAL[L]; return c; })();
  note(d, 'The same fullest chain with the whole words "Saturator" and "Distortion" in the crowded lines: line A ends ' + Math.round(sw.s._crowdLines.A.end) + ' (' + (sw.s._crowdLines.A.fits ? 'fits' : 'does not fit') + ', ' + sw.s._crowdLines.A.codes + ' names cut to codes): so the crowded chain uses "Sat" and "Dist".');

  // the crowded line A of the fullest sound, summed as lib.js's line() does (chips max(30, short + 10), joins 10 or the word's)
  const crowd = (words, names) => { const list = ['WT', 'VA', 'Smp', 'Ldr', names[0], 'Comb', 'Amp', 'LoFi', 'Cho', 'Pha', 'Comp', 'EQ', names[1]];
    const j = [null, words[0], words[1], null, null, null, null, null, null, null, null, null, null];
    return Math.round(M.strip.chainX + list.reduce((a, s) => a + Math.max(30, Math.ceil(tw(s, F.chip)) + 10), 0) + j.slice(1).reduce((a, w) => a + joinWidth(w, true), 0)); };
  const cv1 = crowd(['Sync', 'Ring'], ['Sat', 'Dist']), cv2 = crowd([null, null], ['Sat', 'Dist']), cv3 = crowd(['Sync', 'Ring'], ['Drive', 'Drive']), cv4 = crowd([null, null], ['Drive', 'Drive']);
  const withArrow = w => Math.ceil(3 + tw(w, JW.fontC) + 2 + JW.arrowC + 3);
  const cvA = cv1 + (withArrow('Sync') - joinWidth('Sync', true)) + (withArrow('Ring') - joinWidth('Ring', true));
  note(d, 'The fullest crowded line A summed whole (room ends 612): "Sync" and "Ring" as words, "Sat" and "Dist": ' + cv1 + '; the same with q3\'s arrow after each word: ' + cvA + '; with "+" joins: ' + cv2 + '; today\'s words ("+", "Drive" twice): ' + cv4 + '; mode words with "Drive" twice: ' + cv3 + '. So the mode word takes the "+"\'s place without an arrow, and the crowded chain needs "Sat" and "Dist". If a line ever still does not fit, the widest chips drop to their first three letters, no longer to slot codes (q10).');

  /* ======== 5. the Env knob ======== */
  d = section('5. The "Env" knob on the first filter slot (q8 A)',
    'pA.voice.env2ToP1, -100 to +100 %, default +20 %, drawn from the middle. Second on P1\'s card, beside Cutoff; whatever type P1 holds it moves P1\'s first setting. The Matrix\'s fixed row "Env 2 → A · Ladder · Cutoff" shows the same value.');
  sub(d, 'A Ladder in P1: Env +20 %, Env 2\'s ring on Cutoff as today');
  const s5 = build6(L, typical6()); laneCrop(d, s5, 'flt');
  sub(d, 'A Saturator in P1: Env reads 0 % (a change to a shaper sets it to 0 today) and moves Drive; the Ladder in P2 has no Env');
  const s5b = (() => { const s = typical6(); s.A.flt = [withEnv(mm('A', 'P1', 'Drive'), ENVK('0 %', .5)), mm('A', 'P2', 'Ladder')]; return build6(L, s); })();
  laneCrop(d, s5b, 'flt');
  sub(d, 'P1 empty, a filter in P2: no card carries Env (Env 2 moves nothing; its fixed row leaves the Matrix as today)');
  const s5c = (() => { const s = typical6(); s.A.flt = [mm('A', 'P2', 'SVF')]; return build6(L, s); })();
  laneCrop(d, s5c, 'flt');
  const p1 = s5.pos['A.P1'];
  note(d, 'Env\'s middle x ' + p1.knobs[1].cx + ' = Cutoff ' + p1.knobs[0].cx + ' + 52; its row y ' + p1.knobs[1].cy + ' = EG\'s ' + s5.pos['EG'].knobs[0].cy + ' (offset 0). At the worst case P1 shows ' + s1c.pos['A.P1'].knobs.map(k => k.k.n).join(', ') + '.');

  /* ======== 6. the knob's box and menus, raised ======== */
  d = section('6. The knob\'s box and the menus, raised as the opened card',
    'Every part that lies over the panel takes q12 A\'s two lines: the knob\'s box, the menus and sub-menus, the small box, Save, Preferences, the controller card. Today they have one 1 px line in the box edge colour.');
  const s6 = build6(L, typical6());
  const p1k = s6.pos['A.P1'];
  knobBox(s6, 'A.P1', 2, [['LFO 1', 'ringLfo', .12]]);
  const box = [...s6.root.querySelectorAll(':scope > .float')].pop(); raise(s6, box);
  cropOf(d, s6, [0, s6.rows.flt - 40, 560, 230]);
  const old = isIce() ? '#5d6d78' : '#3a3f48';
  const oldR = lanesOf(L).map(([n, c]) => ratio(old, c));
  note(d, 'Today\'s box edge ' + old + ' against the lanes and cards: min ' + f2(Math.min(...oldR)) + ' (under 3 on ' + oldR.filter(r => r < 3).length + ' of ' + oldR.length + '); raised: min ' + f2(Math.min(...lanesOf(L).map(([n, c]) => Math.max(ratio(t.inner, c), ratio(t.outer, c))))) + '.');
}

startPage(render);
