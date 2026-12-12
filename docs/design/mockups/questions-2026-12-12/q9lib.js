'use strict';
/* Questions 9 to 11's own parts, over qbase.js and qlib.js. Each replaces or adds what these pages need where 0.10.3 as
   built draws it (PlayStrip.cpp, Menu.cpp, KeysRow.cpp, Rack.cpp, Matrix.cpp). */

/* ---- the chain's short names as 0.10.3 has them (PlayStrip::shortNameOf, PlayStrip.cpp 2309-2324): every type not in the
   list stays whole, so the shaper and the effect both stay "Drive" on a crowded chain ---- */
const REAL_SHORT = { Wavetable: 'WT', String: 'Str', Sample: 'Smp', 'TB-303': '303', Ladder: 'Ldr', Formant: 'Form', Crusher: 'Crush',
  Folder: 'Fold', Phaser: 'Pha', Flanger: 'Flng', Chorus: 'Cho', Delay: 'Dly', Reverb: 'Rev', Compressor: 'Comp', Stutter: 'Stut' };
Object.keys(T).forEach(k => { const nm = k === 'DriveFx' ? 'Drive' : k; T[k].short = REAL_SHORT[nm] || nm; });

/* ---- measuring with a letter spacing (kit::cssFont's tracking, the menu's rows 0.03 em) ---- */
const twLS = (s, f, ls) => tw(s, f) + (ls || 0) * [...s].length;

/* ---- the hint line as KeysRow.cpp lays it (386: x 17, room 1263 - 110 - 17 - 8 = 1128; the fold "▾ Hide the keys" in
   1153 to 1263), its words fitted as HintLine::fitted (KeysRow.cpp 493-569): the "mod:" list first, then dots ---- */
const HINT = { x: 17, room: 1128 };
function fitted(text, room = HINT.room, font = F.hint) {
  const fits = t => tw(t, font) <= room;
  if (fits(text)) return text;
  let words = text, at = -1, list = '';
  for (const l of ['mod: ', 'moves ']) { if (words.startsWith(l)) at = 0; else { const i = words.indexOf(D + l); if (i >= 0) at = i + D.length; }
    if (at >= 0) { list = l; break; } }
  if (at >= 0) {
    const from = at + list.length; let end = words.indexOf(D, from);
    const head = words.slice(0, from), tail = end < 0 ? '' : words.slice(end);
    const sources = words.slice(from, end < 0 ? words.length : end).split(',');
    let shortest = '';
    for (let keep = sources.length - 1; keep >= 1; keep--) {
      shortest = head + sources.slice(0, keep).map(x => x.trim()).join(', ') + ' and ' + (sources.length - keep) + ' more' + tail;
      if (fits(shortest)) return shortest;
    }
    if (shortest) words = shortest;
  }
  let lo = 0, hi = words.length - 1;
  while (lo < hi) { const n = Math.ceil((lo + hi + 1) / 2); if (fits(words.slice(0, n).trimEnd() + '…')) lo = n; else hi = n - 1; }
  return words.slice(0, lo).trimEnd() + '…';
}
function hintAndKeys(root, s, ice, y, o) {
  const hint = fitted(o.hint || 'Point at a control to see what it does.');
  const strong = !!(o.notice || o.hintStrong);
  const t = txt(root, hint, HINT.x, y, HINT.room, M.hint.h, F.hint, ice ? (strong ? P.topInk : P.topDim) : (strong ? P.ink : P.dim));
  t.dataset.hint = '1';
  const hw = tw('▾ Hide the keys', F.small) + 2; txt(root, '▾ Hide the keys', M.W - M.margin - hw, y, hw, M.hint.h, F.small, ice ? P.topDim : P.dim, 'right');
  const ky = y + M.hint.h + 6;
  [['Pitch', 32], ['Mod', 75]].forEach(w => { div(root, w[1], ky, 22, 56, { background: ice ? '#1a2127' : '#1d2026', borderRadius: '4px' });
    div(root, w[1] + 5, ky + (w[0] === 'Pitch' ? 23 : 46), 12, 5, { background: ice ? '#dfe7eb' : P.ink, borderRadius: '2px' });
    txt(root, w[0], w[1] - 14, ky + 4, 12, 40, '600 9px ASC', ice ? P.topDim : P.dim, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' }); });
  const kg = div(root, 105, ky, 1158, 56, { background: P.keysGround, borderRadius: '4px', overflow: 'hidden' });
  const ww = 1158 / 35;
  for (let i = 0; i < 35; i++) div(kg, i * ww + .5, 0, ww - 1, 56, { background: P.keyWhite, borderRadius: '0 0 3px 3px' });
  [1, 2, 4, 5, 6].forEach(b => { for (let o2 = 0; o2 < 5; o2++) div(kg, (o2 * 7 + b) * ww - 11, 0, 22, 32, { background: P.keyBlack, borderRadius: '0 0 2px 2px' }); });
}
// the hint line alone, cropped from a panel built with `hint`
const hintCrop = (par, ctx) => cropOf(par, ctx, [0, ctx.hintY - 2, M.W, M.hint.h + 4]);

/* ---- a menu as Menu::layOut and paintMain draw it (Menu.cpp 5-24, 317-467, 520-596): the plate's 1 px edge and 4 inside;
   a head 20 high, its line at its foot, 4 under it; columns side by side, each at least 150 where there are two or more
   or a column has a head, its head 20 high with a line; rows 22, 12 in, a choice menu's lens 7 across and 8 before the
   words (700 11 ASC, 0.03 em); the right-hand words 700 9.5; at least 190 wide. Under the component it opens from, or
   over it where it would pass the window's foot (11 for the shadow, 4 margin); moved in to stay inside the window. ---- */
const MN = { edge: 1, pad: 4, headH: 20, headGap: 4, side: 12, lens: 7, lensGap: 8, rowH: 22, sepH: 9, minPlate: 190, minGroup: 150,
  rightGap: 8, shadow: 11, margin: 4, row: '700 11px ASC', ls: 0.33, right: '700 9.5px ASC', silk: '600 10px ASC' };
function realMenu(ctx, near, spec) {
  const cols = spec.columns.map(c => ({ head: c.head || '', items: c.items.map(i => typeof i === 'string' ? { t: i } : i) }));
  const grouped = cols.some(c => c.head);
  const headSpace = spec.head ? MN.headH + MN.headGap : 0;
  const top = MN.edge + MN.pad + headSpace + (grouped ? MN.pad + MN.headH + MN.headGap : 0);
  const bottom = (grouped ? MN.pad : 0) + MN.pad + MN.edge;
  const lensW = spec.choice ? MN.lens + MN.lensGap : 0;
  const widths = cols.map(c => {
    let w = c.head ? MN.side + tw(c.head, MN.silk) + MN.side : 0;
    c.items.forEach(i => { if (i.rule) return; w = Math.max(w, MN.side + (spec.choice || i.lens ? MN.lens + MN.lensGap : 0) + twLS(i.t, MN.row, MN.ls) + (i.right ? MN.rightGap + tw(i.right, MN.right) : 0) + MN.side); });
    return Math.ceil(Math.max(w, grouped || cols.length > 1 ? MN.minGroup : 0));
  });
  let inner = widths.reduce((a, b) => a + b, 0);
  if (spec.head) inner = Math.max(inner, MN.side + tw(spec.head, MN.silk) + MN.side);
  if (inner + 2 * MN.edge < MN.minPlate) { widths[widths.length - 1] += MN.minPlate - 2 * MN.edge - inner; inner = MN.minPlate - 2 * MN.edge; }
  inner = Math.ceil(inner);
  let tallest = 0; const placed = []; let x = MN.edge;
  cols.forEach((c, ci) => { let y = top; c.items.forEach(i => { placed.push({ i, c: ci, x, y, w: widths[ci], h: i.rule ? MN.sepH : MN.rowH }); y += i.rule ? MN.sepH : MN.rowH; });
    tallest = Math.max(tallest, y); c.x = x; c.w = widths[ci]; x += widths[ci]; });
  if (x < MN.edge + inner) cols[cols.length - 1].w += MN.edge + inner - x;
  const h = tallest + bottom, w = inner + 2 * MN.edge;
  const H = ctx.H;
  let px = Math.max(MN.margin, Math.min(Math.max(MN.margin, M.W - w - MN.margin), near.x));
  let py = near.y + near.h, up = false;
  if (py + h + MN.shadow > H - MN.margin) { py = near.y - h - MN.shadow; up = true; }
  py = Math.max(MN.margin, Math.min(Math.max(MN.margin, H - h - MN.shadow - MN.margin), py));
  px = Math.round(px); py = Math.round(py);
  const f = div(ctx.root, px, py, w, h, { background: P.floatBg, borderRadius: '6px', boxShadow: P.floatShadow + `, inset 0 0 0 1px ${P.hair}`, zIndex: 20 }, 'float');
  const headBottom = MN.edge + MN.pad + MN.headH;
  if (spec.head) { txt(f, spec.head, MN.edge + MN.side, MN.edge + MN.pad, w - 2 * MN.side - 2, 19, MN.silk, P.dim); div(f, MN.edge, headBottom - 1, w - 2 * MN.edge, 1, { background: P.hair }); }
  cols.forEach((c, ci) => {
    if (ci > 0) { const from = spec.head ? headBottom : MN.edge + MN.pad; div(f, c.x, from, 1, h - MN.edge - MN.pad - from, { background: P.hair }); }
    if (c.head) { const ht = MN.edge + MN.pad + headSpace + MN.pad; txt(f, c.head, c.x + MN.side, ht, c.w - 2 * MN.side, 19, MN.silk, P.dim);
      div(f, c.x + (ci ? 1 : 0), ht + MN.headH - 1, c.w - (ci ? 1 : 0), 1, { background: P.hair }); }
  });
  const at = {};
  placed.forEach(p => {
    const i = p.i, rx = p.x + (p.c ? 1 : 0), rw = p.w - (p.c ? 1 : 0);
    if (i.rule) { div(f, rx, p.y + MN.pad, rw, 1, { background: P.hair }); return; }
    if (i.hot) div(f, rx, p.y, rw, MN.rowH, { background: rgba(P.ink, .12) });
    let tx = p.x + MN.side;
    if (spec.choice || i.lens) { const g = svg(f, tx, p.y + MN.rowH / 2 - 4, 8, 8); sv(g, 'circle', { cx: 3.5, cy: 4, r: 3.5 - .75, fill: i.ticked ? P.ink : 'none', stroke: P.ink === '#1f2a31' ? P.ink : P.off, 'stroke-width': 1.5 }); tx += MN.lens + MN.lensGap; }
    let right = p.x + cols[p.c].w - MN.side;
    if (i.right) { const rw2 = Math.ceil(tw(i.right, MN.right)) + 1; txt(f, i.right, right - rw2, p.y + 3, rw2, 16, MN.right, P.dim, 'right'); right -= rw2 + MN.rightGap; }
    const t = txt(f, i.t, tx, p.y + 3, Math.max(4, right - tx), 16, MN.row, i.dim ? P.dim : P.ink, 'left', { letterSpacing: MN.ls + 'px' });
    at[i.t] = { x: px + p.x, y: py + p.y, w: p.w, h: MN.rowH, text: t };
  });
  const box = { x: px, y: py, w, h, up, widths, cols: cols.map(c => ({ head: c.head, x: c.x, w: c.w, n: c.items.length })), at };
  ctx.boxes = (ctx.boxes || []).concat([box]);
  return box;
}

/* ---- the knob's box head as KnobBox::paintStill (Rack.cpp 4323-4337): 320 wide, the setting's name in 600 12 ASC ink at
   13, its place 10 after it in 600 10 ASC dim, the close mark at width - 24, all on one middle line at 17; the value at
   28; a modulation row of 26 from 46; the foot's links 8 under the rows ---- */
function knobBoxReal(root, x, y, name, where, value, rows) {
  const w = 320, n = Math.max(1, rows.length), foot = 46 + 26 * n + 8, h = foot + 29.5;
  const f = div(root, x, y, w, h, { background: P.floatBg, borderRadius: '6px', boxShadow: P.floatShadow + `, inset 0 0 0 1px ${P.hair}`, zIndex: 20 }, 'float');
  const nw = Math.ceil(tw(name, F.box)) + 1;
  txt(f, name, 13, 9, nw, 16, F.box, P.ink);
  const wx = 13 + tw(name, F.box) + 10, room = w - 24 - 6 - wx;
  txt(f, where, wx, 10, room, 14, F.small, P.dim);
  txt(f, '×', w - 24, 8, 12, 16, F.name, P.dim, 'center');
  txt(f, value, 13, 27, 100, 13, F.val, P.ink);
  rows.forEach((r, i) => { const ry = 46 + 26 * i;
    div(f, 13, ry + 7, 9, 9, { borderRadius: '50%', background: P[r[1]] });
    txt(f, r[0], 30, ry + 4, 76, 15, F.knob, P.ink);
    const bar = div(f, 110, ry + 2, 150, 19, { background: P.well, borderRadius: '3px' });
    div(bar, 75, 5, Math.abs(75 * r[2]), 9, { background: P[r[1]] === P.ringEnv ? P.env : P.lfo, borderRadius: '2px' });
    txt(bar, (r[2] > 0 ? '+' : '') + Math.round(r[2] * 100) + ' %', 4, 0, 60, 19, F.val, P.wellInk);
    txt(f, '×', 270, ry + 4, 14, 15, F.name, P.dim, 'center'); });
  div(f, 13, foot - 4, w - 26, 1, { background: P.hair });
  let fx = 13; ['Show in the Matrix ›', 'Reset value'].forEach(l => { const lw = tw(l, F.small) + 1; txt(f, l, fx, foot + 4, lw, 16, F.small, P.ink); fx += lw + 16; });
  return { x, y, w, h, whereW: tw(where, F.small), whereRoom: room, endX: wx + tw(where, F.small) };
}

/* ---- the Matrix's rows as Matrix::paintRow draws its "Moves" column (Matrix.cpp 48-51, 2785-2862): rows 32 high from x 17,
   the source's dot at 10 and its name at 27, the amount from 182, the arrow at 484, the target's tag at 516 (16 high, 3 round,
   filled in its kind's colour, 700 10 ASC, 5 in; its width the words + 10) and the setting 8 after it in 600 10 ASC ink;
   "Scaled by" from 936. Drawn on a panel of its own, the Matrix's ground ---- */
const TAG_FONT = '700 10px ASC';
function matrixPanel(look, title, rows) {
  P = PAL[look]; const ice = look === 'ice';
  const H = 26 + rows.length * 32 + 8;
  const root = document.createElement('div'); root.className = 'panel'; root.dataset.look = look;
  Object.assign(root.style, { width: M.W + 'px', height: H + 'px', background: ice ? P.face : P.frame });
  txt(root, title, 17, 4, 140, 16, F.small, P.dim);
  [['Amount', 182], ['Moves', 516], ['Scaled by', 936]].forEach(hd => txt(root, hd[0], 17 + hd[1], 4, 100, 16, F.small, P.dim));
  const out = [];
  rows.forEach((r, i) => {
    const y = 26 + 32 * i, x = 17, mid = y + 16;
    div(root, x, y, 1246, 30, { background: P.card, borderRadius: '6px' });
    div(root, x + 10, mid - 4.5, 9, 9, { borderRadius: '50%', background: P[r.src[1]] });
    txt(root, r.src[0], x + 27, mid - 7, 140, 14, F.small, P.ink);
    const g = div(root, x + 182, y + 9, 200, 14, { background: P.well, borderRadius: '7px' });
    div(g, 100, 3, 80 * r.amt, 8, { background: P[r.src[1]], borderRadius: '2px' });
    txt(root, (r.amt > 0 ? '' : '-') + Math.round(Math.abs(r.amt) * 100) + ' %', x + 392, mid - 7, 70, 14, F.val, P.ink);
    const a = svg(root, x + 484, y + 11, 20, 10); sv(a, 'path', { d: 'M1 5 H18 M13 1 L18 5 L13 9', stroke: P.dim, 'stroke-width': 1.4, fill: 'none' });
    const tw0 = Math.ceil(tw(r.tag, TAG_FONT) + 10);
    const hue = hueOnWell(r.kind);
    const tg = div(root, x + 516, mid - 8, tw0, 16, { background: hue, borderRadius: '3px' }, 'tag');
    txt(tg, r.tag, 5, 3, tw0 - 5, 10, TAG_FONT, ice ? '#0d1114' : '#111317', 'left', { lineHeight: '10px' });
    const words = txt(root, r.target, x + 516 + tw0 + 8, mid - 7, 400 - tw0, 14, F.small, P.ink);
    out.push({ tag: r.tag, tagW: tw0, wordsEnd: x + 516 + tw0 + 8 + tw(r.target, F.small), room: x + 936 });
  });
  return { root, H, rows: out };
}
