'use strict';
/* Questions 5 to 8's shared parts, over qbase.js and qlib.js (both left unchanged): the panel as question 4's option C lays
   it out (the layout picked), with the hooks those pages need: the right column with or without the side arrow, a third
   right lane beside the effects, items after Spread in the tab row, a card with the side arrow and its opened part, the
   lid closed with room for a Voices lane, and a start that leaves the measures in the page for the headless check. */

/* ---- the sound: Supersaw as q4 draws it (0.10.3's pictures), Env 1 chosen ---- */
const ENV1 = { a: '8.0 ms', d: '500 ms', s: '90 %', r: '420 ms' };
const ADSR1 = () => [S('Attack', ENV1.a, .1), S('Decay', ENV1.d, .4), S('Sustain', ENV1.s, .9), S('Release', ENV1.r, .4)];
const ADSR2 = () => [S('Attack', '2.0 ms', .05), S('Decay', '300 ms', .35), S('Sustain', '0 %', 0), S('Release', '200 ms', .3)];
const AMP4 = () => [S('Level', '-8.5 dB', .6), S('Pan', '0.00', .5, 1), S('Pitch', '0', .5, 1), S('Velocity', '100 %', 1)];
// the Notes card (MainKnobs.cpp notesSettings): its four, then "7 more": the arp the layer plays, then its chord
const NOTES4 = () => [S('Mode', 'Poly', .1), S('Voices', '16', .5), S('Glide', '0.0 ms', 0), S('Bend', '2', .15)];
const NOTES7 = () => [S('Rate', '1/16', .4), S('Pattern', 'Up', 0), S('Octaves', '1 oct', 0), S('Gate', '50 %', .5), S('Swing', '0 %', 0), S('Chord', 'Off', 0), S('Strum', '0.0 ms', 0)];
// envelope 1's and 2's whole panel (the Modulation lane's, qlib modLane): after the four, Times, then the rest
const ENV_REST = () => [S('Times', '100 %', .5), S('Delay', '0.0 ms', 0), S('Hold', '0.0 ms', 0), S('Atk Curve', '-0.3', .4, 1), S('Dec Curve', '-0.6', .3, 1),
  S('Rel Curve', '-0.6', .3, 1), S('Velocity', '50 %', .5), S('Key Time', '0 %', 0), S('Loop', 'Off', 0), S('One Shot', 'Off', 0)];
function soundC() {
  const s = typical();
  s.name = 'Supersaw'; s.edited = true; s.room = 'Main Stage · Lead · Stack'; s.voices = '0/0 voices'; s.cpu = 'CPU 0%';
  s.A = { src: [m('A', 'G1', 'VA', { patch: { Unison: { v: '7', f: .4 }, Detune: { v: '50 ct', f: .5 }, Level: { v: '85 %', f: .85 }, Spread: { v: '100 %', f: 1 }, Mix: { v: '75 %', f: .75 }, 'Key Track': { v: 'On', f: 1 } } })],
          flt: [m('A', 'P1', 'SVF', { patch: { Cutoff: { v: '120.0 Hz', f: .2 } } }), m('A', 'P2', 'Ladder', { patch: { Cutoff: { v: '12.0 kHz', f: .85, rings: [['ringEnv', .85, .6]] } } })], ins: [] };
  s.B = { src: [m('B', 'G1', 'VA', { patch: { Shape: { v: 'Sine', f: 0 } } })], flt: [], ins: [] };
  s.master = [m('M', 'F1', 'Delay'), m('M', 'F2', 'Reverb', { patch: { Modulation: { v: '50 %', f: .5 } } })];
  s.mods = ['Env 1', 'Env 2', 'LFO 1', 'Velocity', 'Pitch bend']; s.modChosen = 'Env 1';
  s.otherBox = 'VA → Amp'; s.chainChosen = null; s.cardChosen = null; s.touched = [];
  s.knobs = plainKnobs();
  return s;
}

/* ---- the right column: each envelope card 292, with the side arrow 14 more; the column 334 (with) or 320 (without, today's) ---- */
const C5 = { card: 292, arrowW: 14 };
function geomC(arrow) {
  const cw = C5.card + (arrow ? C5.arrowW : 0), rightW = M.lane.pad + M.lane.label + M.lane.labelGap + cw + M.lane.pad;
  const rightX = M.W - M.margin - rightW;
  return { arrow, cw, rightW, rightX, leftW: rightX - M.gap - M.margin, cardX: rightX + M.lane.pad + M.lane.label + M.lane.labelGap };
}
// the side arrow (q4 C): a 20 wide tab under the card's right edge, 14 of it showing; "›" shut, "‹" open
function sideArrow(par, x, y, h, open, ice) {
  const a = div(par, x - 6, y, C5.arrowW + 6, h, { background: open ? mix(P.btn, P.ink, .18) : P.btn, borderRadius: '0 6px 6px 0', border: ice ? `1px solid ${P.btnEdge}` : 'none', borderLeft: `1px solid ${P.hair}` });
  a.dataset.arrow = open ? 'open' : 'shut';
  txt(a, open ? '‹' : '›', 6, 0, C5.arrowW - 2, Math.min(h, M.card.h) - 2, '700 14px ASC', P.ink, 'center');
  return a;
}
/* A card with the side arrow: the card shows its first `n` settings and no "N more"; the arrow opens the rest (sideOpen).
   mod: a module (m(...)) or an envelope card's spec { slot, name, set, n }. */
function arrowCard(root, ctx, mod, x, y, opt = {}) {
  const ice = ctx.look === 'ice';
  const full = mod.set.slice();
  const shown = Object.assign({}, mod, { set: full.slice(0, mod.n) });
  const p = drawCard(root, shown, x, y, ctx);
  const w = mod.vn ? M.card.vnW : (mod.forceW || cardW(mod.n));
  sideArrow(root, x + w, y, M.card.h, !!opt.open, ice);
  p.full = full; p.mod = mod; p.outerW = w + C5.arrowW; p.name = mod.name;
  return p;
}
// an envelope card's module ("Amp EG", "EG"): the Amp's neutral hue, the envelope screen, no power dot and no ×
const envMod = (slot, name, set, n = 4, layer = 'A') => ({ layer, slot, type: 'EG', kind: 'amp', name, scr: 'env', short: name, set, n });

/* ---- the panel, lid open, in q4 C's order: tab row; Pinned strip when open; Sources | Amp env; Filters | Filter env;
   Modulation; the effects lane (with o.third, a third right lane beside it and the effects as wide as the left lanes).
   o.arrow (default true): the side arrows and the 334 column; false: "N more" cards and the 320 column.
   o.amp, o.eg: the envelope cards' modules (default: ADSR, four shown). o.rightCard(root, ctx, x, y, row): draws a right
   lane's card itself. o.tabItems(root, ctx, x, y, h, ice) -> x: items after Spread. o.third { label, draw(root, ctx, x, y) } ---- */
function buildC5(look, s, o = {}) {
  P = PAL[look]; const ice = look === 'ice';
  const G = geomC(o.arrow !== false);
  s.knobs = s.knobs || plainKnobs(); s.pinOf = pinMap(s);
  const strip = !!o.pinnedOpen;
  const y0 = OPEN_Y + (strip ? M.pinned.h + M.gap : 0), rowsY = [y0, y0 + M.lane.h + M.gap];
  const modY = y0 + 2 * (M.lane.h + M.gap), fxY = modY + M.mod.h + M.gap;
  const hintY = fxY + M.lane.h + M.gap, H = hintY + M.hint.h + M.keys.h;
  const root = document.createElement('div'); root.className = 'panel'; root.dataset.look = look;
  Object.assign(root.style, { width: M.W + 'px', height: H + 'px', background: P.frame });
  if (ice) div(root, 6, M.top.h, M.W - 12, hintY - 4 - M.top.h, { background: P.face, borderRadius: '12px' });
  const ctx = { look, s, root, pos: {}, knobState: Object.assign({}, o.knobState || {}), H, hintY, y0, G, o };
  topBar(root, s, ice, o); topStrip(root, s, ice, o); tabRow5(root, s, ice, o, ctx);
  if (strip) ctx.strip = pinnedStrip(root, s, ice, OPEN_Y, o);
  const L = s[s.tab], room = G.leftW - M.lane.pad * 2 - M.lane.label - M.lane.labelGap;
  const amp = o.amp ? o.amp() : envMod('Amp EG', 'Amp EG', ADSR1()), eg = o.eg ? o.eg() : envMod('EG', 'EG', ADSR2());
  [['Sources', 'src', 'laneSrc', L.src, 'Amp env', amp, 'Add a source'], ['Filters', 'flt', 'laneFlt', L.flt, 'Filter env', eg, 'Add a filter or shaper']].forEach((r, ri) => {
    const ly = rowsY[ri];
    lane(root, M.margin, ly, G.leftW, M.lane.h, r[0], r[1], r[2], ice);
    const cx0 = M.margin + M.lane.pad + M.lane.label + M.lane.labelGap, cy = ly + M.lane.pad;
    const cards = r[3];
    if (!cards.length) plusTile(root, cx0, cy, room, M.card.h, hueOf(r[1]), '+ ' + r[6]);
    else if (o.laneCards) o.laneCards(root, ctx, cards, cx0, cy, room, r[1]);
    else {
      const hasPlus = cards.length < 3;
      sizeLane(cards, room - (hasPlus ? M.card.plusW + M.gap : 0), s.touched);
      let x = cx0; cards.forEach(c => { ctx.pos[c.layer + '.' + c.slot] = drawCard(root, c, x, cy, ctx); x += (c.vn ? M.card.vnW : cardW(c.n)) + M.gap; });
      if (hasPlus) { plusTile(root, x, cy, M.card.plusW, M.card.h, hueOf(r[1])); ctx.pos['plus.' + r[1]] = { x, y: cy, w: M.card.plusW, h: M.card.h }; }
    }
    lane(root, G.rightX, ly, G.rightW, M.lane.h, r[4], 'amp', 'laneAmp', ice);
    if (o.rightCard) o.rightCard(root, ctx, G.cardX, cy, ri, r[5]);
    else if (G.arrow) ctx.pos[r[5].slot] = arrowCard(root, ctx, r[5], G.cardX, cy, { open: o.openSide === r[5].slot });
    else { ctx.pos[r[5].slot] = drawCard(root, r[5], G.cardX, cy, ctx); ctx.pos[r[5].slot].name = r[5].name; }
  });
  modLane(root, s, ice, modY, o, ctx);
  const fxW = o.third ? G.leftW : M.W - 2 * M.margin;
  fxLane(root, ctx, s, ice, fxY, fxW, o);
  if (o.third) { lane(root, G.rightX, fxY, G.rightW, M.lane.h, o.third.label, 'amp', 'laneAmp', ice); o.third.draw(root, ctx, G.cardX, fxY + M.lane.pad); }
  hintAndKeys(root, s, ice, hintY, o);
  ctx.rows = { src: rowsY[0], flt: rowsY[1], mod: modY, fx: fxY };
  return ctx;
}
/* The effects lane as built (buildPanel's fork A, Rack.cpp effectsRow), at any width: the layer's effects, its "+",
   "Master effects" inside the lane, the master's, their "+". o.fxRule: the leftover rule ('even' as 0.10.4 builds it). */
function fxLane(root, ctx, s, ice, y, width, o = {}) {
  lane(root, M.margin, y, width, M.lane.h, 'Layer ' + s.tab + ' effects', 'fx', 'laneFx', ice);
  const x0 = M.margin + M.lane.pad + M.lane.label + M.lane.labelGap, ecy = y + M.lane.pad;
  const total = M.margin + width - M.lane.pad - x0 - (M.lane.label + M.gap + M.lane.labelGap);
  const L = s[s.tab], ins = L.ins, mas = s.master;
  const plusI = ins.length < 6, plusM = mas.length < 6;
  const wI = ins.length ? M.card.plusW : 150, wM = mas.length ? M.card.plusW : 150;
  const space = total - (plusI ? wI + M.gap : 0) - (plusM ? wM : -M.gap);
  fitFx(ins.concat(mas), space, o.fxRule || 'even', s.touched);
  ctx.fxSpace = space;
  let x = x0;
  const draw = c => { ctx.pos[c.layer + '.' + c.slot] = o.fxCard ? o.fxCard(root, ctx, c, x, ecy) : drawCard(root, c, x, ecy, ctx); x += (c.vn ? M.card.vnW : (c.forceW || cardW(c.n))) + (c.extraW || 0) + M.gap; };
  ins.forEach(draw);
  if (plusI) { plusTile(root, x, ecy, wI, M.card.h, P.fx, ins.length ? null : '+ Add an effect'); x += wI + M.gap; }
  sublabel(root, x, y + M.lane.pad, 'Master effects', ice); x += M.lane.label + M.lane.labelGap;
  mas.forEach(draw);
  if (plusM) plusTile(root, x, ecy, wM, M.card.h, P.fx, mas.length ? null : '+ Add a master effect');
  ctx.fxShown = ins.concat(mas).map(c => ({ id: c.layer + '.' + c.slot, n: c.vn ? 0 : c.n, of: c.set.length, vn: !!c.vn }));
}

/* ---- the tab row as 0.10.3 (qbase tabRow) with o.tabItems after Spread; the other layer's box takes what is left and
   letters its chain to fit (ctx.otherBoxW) ---- */
function tabRow5(root, s, ice, o, ctx) {
  const y = M.tabs.y, h = M.tabs.h;
  let x = M.margin;
  [['Layer A', 'A'], ['Layer B', 'B'], ['Matrix', 'M']].forEach(t => {
    const on = s.tab === t[1], w = tw(t[0], F.top) + 24;
    const b = div(root, x, y, w, h, { background: on ? P.tabOn : P.btn, borderRadius: '6px', border: (!on && ice) ? `1px solid ${P.btnEdge}` : 'none' });
    txt(b, t[0], 0, 0, w - (ice && !on ? 2 : 0), h - (ice && !on ? 2 : 0), F.top, on ? P.tabOnInk : P.btnInk, 'center');
    x += w + 8;
  });
  x += 12;
  ctx.tabWellsX = x;
  [['Balance', 'A = B', 58], ['Detune', '0.0 ct', 58], ['Spread', '0 %', 50]].forEach(b => {
    const lw = tw(b[0], F.small) + 1; txt(root, b[0], x, y, lw, h, F.small, P.dim); x += lw + 6;
    const wl = div(root, x, y + 2, b[2], 22, { background: P.well, borderRadius: '4px' }); txt(wl, b[1], 0, 0, b[2], 20, F.mono11, P.wellInk, 'center');
    div(wl, 4, 19, (b[2] - 8) * .5, 2, { background: P.wellDim }); x += b[2] + 14;
  });
  ctx.spreadEnd = x - 14;
  if (o.tabItems) x = o.tabItems(root, ctx, x, y, h, ice);
  x += 2;
  const lidW = tw('Close the lid ▴', F.top) + 28;
  const lidX = M.W - M.margin - lidW, macX = pinnedButton(root, s, ice, lidX - 8, !!o.pinnedOpen);
  const bw = macX - 10 - x; ctx.otherBoxW = bw; ctx.otherBoxX = x;
  const other = s.tab === 'A' ? 'B' : 'A';
  if (bw > 40) {
    const ob = div(root, x, y, bw, h, { border: `1px solid ${P.hair}`, borderRadius: '6px' });
    const lw = tw('Layer ' + other, F.top) + 1; txt(ob, 'Layer ' + other, 10, 0, lw, h - 2, F.top, P.ink);
    const ew = tw('Edit', F.small) + 1, room = bw - 20 - lw - 10 - ew - 10;
    if (room > 20) txt(ob, letter(s.otherBox || 'Empty', F.small, room), 20 + lw, 0, room, h - 2, F.small, P.dim);
    if (bw > lw + ew + 30) txt(ob, 'Edit', bw - 10 - ew, 0, ew, h - 2, F.small, P.dim, 'right');
  }
  const lb = div(root, lidX, y, lidW, h, { background: P.btn, borderRadius: '6px', border: ice ? `1px solid ${P.btnEdge}` : 'none' });
  txt(lb, 'Close the lid ▴', 0, 0, lidW - (ice ? 2 : 0), h - (ice ? 2 : 0), F.top, P.btnInk, 'center');
}
// a read-out well in the tab row, as Balance's: its name in the small dim face, the well 22 high with its value and bar
function tabWell(root, x, y, h, name, value, w, f = .5) {
  const lw = tw(name, F.small) + 1; txt(root, name, x, y, lw, h, F.small, P.dim); x += lw + 6;
  const wl = div(root, x, y + 2, w, 22, { background: P.well, borderRadius: '4px' }); txt(wl, value, 0, 0, w, 20, F.mono11, P.wellInk, 'center');
  div(wl, 4, 19, (w - 8) * f, 2, { background: P.wellDim });
  return x + w;
}
// a switch with its lens as the closed lid's Arp buttons draw it ("Off", "Latch"): 18 high, the lens 9 across
function lensButton(root, x, y, words, on, ice, h = 18) {
  const w = Math.ceil(tw(words, F.small)) + 29;
  const d = div(root, x, y, w, h, { background: P.btn, borderRadius: '4px', border: ice ? `1px solid ${P.btnEdge}` : 'none' });
  div(d, 8, (h - 9) / 2 - (ice ? 1 : 0), 9, 9, { borderRadius: '50%', border: `1.5px solid ${on ? P.ink : P.dim}`, background: on ? P.ink : 'transparent' });
  txt(d, words, 23, 0, w - 26, h - (ice ? 2 : 0), F.small, P.ink);
  return w;
}

/* ---- the side arrow's opened part: the card widened to show every setting `across` a row (rows of 76 under the first,
   as the unfolded card's), a float with the unfolded card's shadow. A right-column card grows to the left (its right edge
   stays, 14 from the panel's edge); a left lane's card grows right and moves left to stay in its lane (opt.right).
   Returns the box and what it covers (ctx.side). ---- */
function sideOpen(ctx, id, opt = {}) {
  const pos = ctx.pos[id], mod = pos.mod, ice = ctx.look === 'ice';
  const all = (opt.set || pos.full).slice();
  const across = Math.max(mod.n, Math.min(all.length, opt.across || all.length));
  const rows = Math.ceil(all.length / across);
  const cw = M.card.base + M.card.pitch * across, w = cw + C5.arrowW, h = M.card.h + 76 * (rows - 1) + (rows > 1 ? 8 : 0);
  let x = opt.growLeft ? pos.x + pos.outerW - w : pos.x;
  if (opt.right && x + w > opt.right) x = opt.right - w;
  if (x < M.margin) x = M.margin;
  let y = pos.y; const foot = ctx.hintY - M.gap; if (y + h > foot) y = foot - h;
  const f = div(ctx.root, x, y, w, h, { background: 'transparent', zIndex: 20 }, 'float');
  const plate = div(f, 0, 0, cw, h, { background: P.card, borderRadius: '6px', boxShadow: P.floatShadow });
  const copy = Object.assign({}, mod, { vn: false, n: across, set: all.slice(0, across), forceW: cw });
  drawCard(f, copy, 0, 0, Object.assign({}, ctx, { s: Object.assign({}, ctx.s, { cardChosen: null }) }));
  if (rows > 1) div(f, 0, 113, cw, 1, { background: P.hair });
  const hue = ice ? hueOnWell(mod.kind) : hueOf(mod.kind);
  const knobs = [];
  for (let i = 0; i < all.length; i++) {
    const col = i % across, rw = Math.floor(i / across), cx = M.card.knob0 + M.card.pitch * col, cy = M.card.knobY + 76 * rw + (rw ? 8 : 0);
    if (rw) { const k = all[i]; knob(f, cx, cy, k, { hue, ice }); knobWords(f, cx, cy + 22, k); }
    knobs.push({ cx: x + cx, cy: y + cy, k: all[i] });
  }
  if (opt.lit) opt.lit.forEach(i => { const k = knobs[i]; ringAt(f, k.cx - x, k.cy - y, 0, 'bold'); });
  sideArrow(f, cw, 0, h, true, ice);
  if (opt.after) opt.after(f, { x, y, w, h, cw });
  const covers = Object.keys(ctx.pos).filter(k => k !== id && !/^plus/.test(k)).filter(k => { const p = ctx.pos[k]; return p.x < x + w && p.x + (p.outerW || p.w) > x && p.y < y + h && p.y + (p.h || M.card.h) > y; });
  const coveredKnobs = [];
  Object.keys(ctx.pos).filter(k => k !== id).forEach(k => (ctx.pos[k].knobs || []).forEach(kn => { if (kn.k && kn.cx + 22 > x && kn.cx - 22 < x + w && kn.cy + 22 > y && kn.cy - 22 < y + h) coveredKnobs.push(k + ' ' + kn.k.n); }));
  ctx.side = { x, y, w, h, rows, across, covers, coveredKnobs, knobs, edgeGap: M.W - (x + w) };
  ctx.boxes = (ctx.boxes || []).concat([{ x, y, w, h }]);
  return ctx.side;
}

/* ---- the lid closed as 0.10.3 (qlib buildClosed), its widths free: o.soundsW (398), o.voices { w, draw(root, ctx, x, y,
   w, h) } a lane put between Sounds and the Arp; the Arp takes what is left before the Chord column (1082) and keeps
   its knobs where they are (its pattern screen narrows) ---- */
function buildClosed5(look, s, o = {}) {
  P = PAL[look];
  const ice = look === 'ice';
  s.knobs = s.knobs || plainKnobs(); s.pinOf = pinMap(s);
  const shown = o.pinnedShown !== false;
  const stripY = 372, hintY = shown ? 444 : 372, H = hintY + M.hint.h + M.keys.h;
  const root = document.createElement('div'); root.className = 'panel'; root.dataset.look = look;
  Object.assign(root.style, { width: M.W + 'px', height: H + 'px', background: P.frame });
  if (ice) div(root, 6, M.top.h, M.W - 12, hintY - 4 - M.top.h, { background: P.face, borderRadius: '12px' });
  const ctx = { look, s, root, pos: {}, knobState: {}, closed: true, H, hintY, stripY };
  topBar(root, s, ice, o);
  topStrip(root, s, ice, o);
  const labStrip = (x, y, h, words, fill, ink) => { const l = div(root, x, y, 16, h, { background: fill, borderRadius: '4px' });
    txt(l, words, 2, 0, 12, h, F.lab, ink, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' }); };
  ctx.labStrip = labStrip;
  // Sounds
  const sw = o.soundsW || 398, sR = 16 + sw;
  div(root, 16, 172, sw, 192, { background: P.plate, borderRadius: '10px' });
  labStrip(20, 176, 184, 'Sounds', ice ? P.floatBg : 'transparent', ice ? P.ink : P.dim);
  const kindX = sR - 62, roomX = kindX - 8 - 62, searchW = roomX - 8 - 40;
  const se = div(root, 40, 176, searchW, 26, { background: P.well, borderRadius: '6px' }); txt(se, 'Search sounds', 10, 0, searchW - 20, 26, F.mono11, P.wellDim);
  const b1 = div(root, roomX, 176, 62, 26, { background: P.tabOn, borderRadius: '6px' }); txt(b1, 'By room', 0, 0, 62, 26, F.top, P.tabOnInk, 'center');
  const b2 = div(root, kindX, 176, 56, 26, { background: P.btn, borderRadius: '6px', border: ice ? `1px solid ${P.btnEdge}` : 'none' }); txt(b2, 'By kind', 0, 0, 54, 24, F.top, P.btnInk, 'center');
  const liW = sR - 4 - 40;
  const li = div(root, 40, 210, liW, 150, { background: P.well, borderRadius: '6px' });
  txt(li, '‹ Back', 12, 6, 80, 22, F.small, P.wellInk);
  [['Reese', ['VA']], ['Supersaw', ['A+B', 'VA'], true], ['Riser', ['VA']], ['Pluck Drop', ['VA']]].forEach((r, i) => {
    const ry = 32 + 28 * i;
    div(li, 6, ry, liW - 16, 1, { background: P.hair, opacity: .5 });
    if (r[2]) { div(li, 4, ry + 1, liW - 14, 27, { background: rgba(P.wellInk, .1), borderRadius: '3px' }); div(li, 4, ry + 1, 2, 27, { background: P.wellInk }); txt(li, 'AB', 11, ry + 1, 20, 27, F.small, P.wellInk); }
    txt(li, r[0], 34, ry + 1, 120, 27, F.chip, P.wellInk);
    let rx = liW - 20; r[1].slice().reverse().forEach(t => { const w = Math.ceil(tw(t, F.tag)) + 10; rx -= w; const tg = div(li, rx, ry + 7, w, 14, { border: `1px solid ${P.wellDim}`, borderRadius: '3px' }); txt(tg, t, 0, 0, w - 2, 12, F.tag, P.wellInk, 'center'); rx -= 6; });
  });
  div(li, liW - 6, 4, 4, 86, { background: P.wellDim, borderRadius: '2px' });
  let ax = sR + 8;
  if (o.voices) { o.voices.draw(root, ctx, ax, 172, o.voices.w, 192); ctx.voicesX = ax; ax += o.voices.w + 8; }
  // Arp: from ax to 1074; its card 24 in; knobs where 0.10.3 has them (727 on), the pattern screen what is left
  const aw = 1074 - ax, cardX = ax + 24, cardR = 1070;
  div(root, ax, 172, aw, 192, { background: P.plate, borderRadius: '10px' });
  labStrip(ax + 4, 176, 184, 'Arp', ice ? P.lfo : 'transparent', ice ? P.labModInk : P.lfo);
  div(root, cardX, 176, cardR - cardX, 184, { background: P.card, borderRadius: '6px', boxShadow: ice ? P.shadow : 'none' });
  let bx = cardX + 9;
  [['Off', 46], ['Latch', 58], ['New patterns', 94]].forEach(b => { const d = div(root, bx, 180, b[1], 18, { background: P.btn, borderRadius: '4px', border: ice ? `1px solid ${P.btnEdge}` : 'none' });
    div(d, 8, 4, 9, 9, { borderRadius: '50%', border: `1.5px solid ${P.dim}` }); txt(d, b[0], 23, 0, b[1] - 26, 16, F.small, P.ink); bx += b[1] + 8; });
  const whose = o.arpWhose || 'Sets both layers', ww = Math.ceil(tw(whose, F.small)) + 2;
  txt(root, whose, cardR - 10 - ww, 180, ww, 18, F.small, P.dim, 'right');
  const knob0 = 727, scrX = cardX + 9, scrW = knob0 - 22 - 6 - scrX;
  ctx.arpScreenW = scrW; ctx.arpW = aw; ctx.soundsW = sw;
  const asc = div(root, scrX, 211, scrW, 140, { background: P.well, borderRadius: '4px' });
  [.26, .5, .74].forEach(fx => { div(asc, Math.round(scrW * fx), 14, 1, 42, { background: P.wellDim, opacity: .5 }); div(asc, Math.round(scrW * fx), 84, 1, 42, { background: P.wellDim, opacity: .5 }); });
  txt(asc, 'Arp off', 0, 60, scrW, 14, F.small, P.wellInk, 'center');
  const AK = [[S('Rate', '1/16', .45), S('Pattern', 'Up', 0), S('Octaves', '1 oct', 0), S('Gate', '50 %', .5), S('Swing', '0 %', 0), S('Ratchet', 'Off', 0), S('Ratch Prob', '0 %', 0)],
    [S('Chance', '100 %', 1), S('Acc Every', 'Off', 0), S('Accent', '0 %', 0), S('Rhythm', 'Straight', 0), S('Pulses', '4', .2), S('Steps', '8', .4), S('Rotation', '0', 0)]];
  ctx.arpKnobs = [];
  AK.forEach((r, ri) => r.forEach((k, i) => { const cx = knob0 + 52 * i, cy = 237 + 72 * ri; knob(root, cx, cy, k, { hue: ice ? P.ringLfo : P.lfo, ice }); knobWords(root, cx, cy + 20, k); ctx.arpKnobs.push({ cx, cy, k }); }));
  // Chord, under the Pinned button and the lid's button
  const lidW = tw('Open the lid ▾', F.top) + 28, lidX = M.W - M.margin - lidW;
  const lb = div(root, lidX, 172, lidW, 26, { background: P.btn, borderRadius: '6px', border: ice ? `1px solid ${P.btnEdge}` : 'none' });
  txt(lb, 'Open the lid ▾', 0, 0, lidW - (ice ? 2 : 0), 26 - (ice ? 2 : 0), F.top, P.btnInk, 'center');
  ctx.pinnedBtnX = pinnedButton(root, s, ice, lidX - 8, shown);
  div(root, 1082, 206, 182, 158, { background: P.plate, borderRadius: '10px' });
  labStrip(1086, 210, 150, 'Chord', ice ? P.lfo : 'transparent', ice ? P.labModInk : P.lfo);
  div(root, 1106, 210, 154, 150, { background: P.card, borderRadius: '6px', boxShadow: ice ? P.shadow : 'none' });
  const lr = div(root, 1190, 213, 60, 18, { background: P.btn, borderRadius: '4px', border: `1px solid ${P.dim}` }); div(lr, 8, 4, 9, 9, { borderRadius: '50%', border: `1.5px solid ${P.dim}` }); txt(lr, 'Learn', 22, 0, 34, 16, F.small, P.ink);
  const kb = div(root, 1116, 240, 134, 40, { background: P.well, borderRadius: '4px', overflow: 'hidden' });
  for (let i = 0; i < 10; i++) div(kb, 2 + i * 13, 2, 12, 36, { background: '#8b8d92', borderRadius: '0 0 2px 2px' });
  [1, 2, 4, 5, 6, 8, 9].forEach(i => div(kb, 2 + i * 13 - 4, 2, 8, 20, { background: P.keyBlack }));
  [[S('Chord', 'Off', 0), 1157], [S('Strum', '0.0 ms', 0), 1209]].forEach(a => { knob(root, a[1], 305, a[0], { hue: P.ink, ice }); knobWords(root, a[1], 325, a[0]); });
  if (shown) ctx.strip = pinnedStrip(root, s, ice, stripY, o);
  hintAndKeys(root, s, ice, hintY, o);
  return ctx;
}

/* ---- a mark for the reader, outside the check (class meas): a dashed box with a short label above or below it ---- */
function measBox(ctx, x, y, w, h, words, below) {
  const ov = div(ctx.root, x, y, w, h, { border: `1.5px dashed ${P.ink}`, borderRadius: '4px', zIndex: 35, pointerEvents: 'none' }, 'meas');
  if (words) { const tw2 = Math.ceil(tw(words, F.small)) + 10; const t = div(ctx.root, x, below ? y + h + 2 : y - 16, tw2, 14, { background: P.ink, borderRadius: '3px', zIndex: 36 }, 'meas');
    txt(t, words, 5, 0, tw2 - 10, 14, F.small, P.frame === '#0b0f12' ? '#f4f8fa' : P.frame); }
  return ov;
}

/* ---- run: qlib's start, then the measures and the page's height left in the page (#meas) for the headless check ---- */
function startPage(render) {
  start(() => {
    render();
    const pre = document.createElement('pre'); pre.id = 'meas'; pre.style.display = 'none';
    pre.textContent = MEAS.join('\n') + '\nheight ' + Math.ceil(document.getElementById('doc').getBoundingClientRect().bottom + window.scrollY);
    document.body.appendChild(pre);
  });
}
