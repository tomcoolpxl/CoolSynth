'use strict';
/* The question pages' own parts, over qbase.js (r5's helpers). Each function here replaces r5's of the same name where
   0.10.3 as built draws it differently (PlayStrip.cpp, Rack.cpp, PanelEditor.cpp), or adds what a question needs. */

/* ---- the page ---- */
const params = new URLSearchParams(location.search);
const LOOK = params.get('look') === 'ice' ? 'ice' : 'fresh';
const doc = document.getElementById('doc');
const Pcap = (t, par = doc, cls = 'cap') => { const p = document.createElement('p'); p.className = cls; p.textContent = t; par.appendChild(p); return p; };
const D = ' · ';
const OPEN_Y = M.tabs.y + M.tabs.h + M.gap; // 206
const laneY = (i, strip) => OPEN_Y + (strip ? M.pinned.h + M.gap : 0) + i * (M.lane.h + M.gap);
const MEAS = []; // the offsets measured, read by the check script
const meas = s => MEAS.push(s);
function option(letterName, caption, rec) {
  const d = document.createElement('section'); d.className = 'opt'; doc.appendChild(d);
  const h = document.createElement('h2'); h.textContent = letterName + (rec ? ' (recommended)' : ''); d.appendChild(h);
  Pcap(caption, d, 'cap');
  return d;
}
function sub(par, words) { const p = document.createElement('p'); p.className = 'moment'; p.textContent = words; par.appendChild(p); return p; }
function frame(par, ctx) { const f = document.createElement('div'); f.className = 'frame'; f.appendChild(ctx.root); par.appendChild(f); return f; }
function cropOf(par, ctx, rect) {
  let [rx, ry, rw, rh] = rect;
  rx = Math.max(0, Math.round(rx)); ry = Math.max(0, Math.round(ry)); rw = Math.min(M.W - rx, Math.round(rw)); rh = Math.min(ctx.H - ry, Math.round(rh));
  const c = document.createElement('div'); c.className = 'crop'; Object.assign(c.style, { width: rw + 'px', height: rh + 'px' });
  ctx.root.style.left = -rx + 'px'; ctx.root.style.top = -ry + 'px'; c.appendChild(ctx.root); par.appendChild(c); return c;
}
function row(par) { const r = document.createElement('div'); r.className = 'row'; par.appendChild(r); return r; }

/* ---- the chain's chips as 0.10.3 draws them at rest (PlayStrip::paintChip): the name, the second line, the bar's track
   along the foot tinted amber from -6 dB with its mark; crowded, the short name centred and a thinner track ---- */
const BAR_X6 = (-6 + 48) / 54; // levels::barFraction(hardDb) on -48 to +6 dB
function chip(root, c, x, y, w, mode, chosen, ice, hh) {
  const hue = hueOnWell(c.kind);
  const st = { background: P.well, borderRadius: '6px' };
  if (chosen) { st.background = mix(P.well, hue, PAL[ice ? 'ice' : 'fresh'].fillAlpha); st.boxShadow = `inset 0 0 0 2px ${hue}`; }
  const d = div(root, x, y, w, hh || M.strip.rowH, st); d.dataset.chip = c.id;
  const tcol = chosen ? P.wellInk : hue;
  const crowd = !!hh, inset = crowd ? 4 : 6, top = crowd ? 19 : 33, bh = crowd ? 3 : 4, bw = w - 2 * inset, x6 = Math.round(BAR_X6 * bw);
  div(d, inset, top, bw, bh, { background: P.barTrack, borderRadius: '1px' });
  div(d, inset + x6, top, bw - x6, bh, { background: mix(P.well, P.barAmber, .22), borderRadius: '0 1px 1px 0' });
  if (!crowd) div(d, inset + x6, 32, 1, 6, { background: P.mark });
  if (crowd) { txt(d, c.short || c.name, 3, 3, w - 6, 14, F.chip, tcol, 'center'); if (c.missing) div(d, w - 7, 3, 4, 4, { borderRadius: '50%', background: P.redOnWell }); return d; }
  txt(d, c.name, 8, 5, w - 16, 14, F.chip, tcol);
  if (c.detail) txt(d, (c.missing ? '! ' : '') + c.detail, 8, 19, w - 16, 12, F.chipD, c.missing ? P.redOnWell : (chosen ? P.wellInk : P.wellDim));
  return d;
}
// a drawn arrow, as PlayStrip::arrowAt (the faces lack U+2192): a line with a small head
function arrow(root, x, midY, len, col) {
  const g = svg(root, x, midY - 4, len + 1, 8);
  sv(g, 'path', { d: `M0 4 H${len - 0.5} M${len - 3.5} 1 L${len - 0.5} 4 L${len - 3.5} 7`, stroke: col, 'stroke-width': 1.3, fill: 'none', 'stroke-linecap': 'round', 'stroke-linejoin': 'round' });
  return g;
}
/* A join between two chips. s.joinWords[id] (question 3, A and C): the combine mode before the chip, "Sync" then an
   arrow, in 600 11 (the crowded "+"'s size) at full size, 600 10 crowded. Its width: 3 + words + 2 + arrow + 3. */
const JW = { font: '600 11px ASC', fontC: '600 10px ASC', arrow: 8, arrowC: 6 };
const joinWidth = (word, crowd) => word ? Math.ceil(3 + tw(word, crowd ? JW.fontC : JW.font) + 2 + (crowd ? JW.arrowC : JW.arrow) + 3) : (crowd ? 10 : 14);
function drawJoin(root, x, y, h, kind, word, crowd, ice) {
  const ink = ice ? P.ink : P.dim;
  const w = joinWidth(word, crowd);
  if (word) {
    const f = crowd ? JW.fontC : JW.font, ww = Math.ceil(tw(word, f)) + 1;
    const t = txt(root, word, x + 3, y, ww, h, f, P.ink, 'left'); t.dataset.join = word;
    arrow(root, x + 3 + ww + 1, y + h / 2, crowd ? JW.arrowC : JW.arrow, P.ink);
  } else if (kind === '+') txt(root, '+', x, y, w, h, crowd ? '600 11px ASC' : '600 12px ASC', ink, 'center');
  else arrow(root, x + w / 2 - (crowd ? 3 : 4), y + h / 2, crowd ? 6 : 8, ink);
  return w;
}
function chainName(c) { return c.kind === 'amp' ? 'Amp' : (T[c.type] && c.kind === 'src' ? c.type : c.type === 'DriveFx' ? 'Drive' : c.type); }
function topStrip(root, s, ice, o) {
  const st = M.strip;
  div(root, st.p1x, st.y, st.p1w, st.h, { background: P.plate, borderRadius: '10px' });
  div(root, st.p2x, st.y, st.p2w, st.h, { background: P.plate, borderRadius: '10px' });
  const chipOf = c => ({ id: c.layer + '.' + c.slot, code: c.slot, name: chainName(c), short: c.kind === 'amp' ? 'Amp' : (T[c.type].short || c.type),
    detail: c.missing ? 'Missing' : (c.detail || (c.type === 'VA' ? (c.set[0].v) : '')), kind: c.kind, missing: c.missing });
  const rowOf = l => { const L = s[l]; if (!L.src.length) return null;
    return L.src.filter(c => !c.off).map(chipOf).map((c, i) => Object.assign(c, { join: i ? '+' : null }))
      .concat(L.flt.filter(c => !c.off).map(chipOf).concat([{ id: l + '.AMP', code: '', name: 'Amp', short: 'Amp', detail: '', kind: 'amp' }]).concat(L.ins.filter(c => !c.off).map(chipOf)).map(c => Object.assign(c, { join: '→' }))); };
  const rows = { A: rowOf('A'), B: rowOf('B') };
  const master = s.master.filter(c => !c.off).map(chipOf).map(c => Object.assign(c, { join: '→' }));
  const jw = s.joinWords || {};
  const full = c => Math.max(36, Math.ceil(Math.max(tw(c.name, F.chip), c.detail ? tw(c.detail, F.chipD) : 0, tw('Silent', F.chipD))) + 16);
  const outW = 8 + Math.ceil(tw(' Out', F.small));
  // full size: the rows from 44, the bracket, the master's chips, "→ Out"
  let maxX = st.chainX; const ends = {};
  ['A', 'B'].forEach(l => { let x = st.chainX; const r = rows[l];
    if (!r) { maxX = Math.max(maxX, st.chainX + 300); return; }
    r.forEach((c, i) => { if (i) x += joinWidth(jw[c.id], false); x += full(c); }); ends[l] = x; maxX = Math.max(maxX, x); });
  let right = maxX;
  if (master.length) { right = maxX + 4 + 16 + master.reduce((a, c, i) => a + full(c) + (i ? 14 : 0), 0) + 2 + outW; }
  s._chainRight = right; s._chainCrowded = right > st.chainX + st.chainW;
  const mode = s._chainCrowded ? 1 : 0;
  if (mode === 0) {
    const ry = { A: st.rowA, B: st.rowB };
    ['A', 'B'].forEach(l => {
      txt(root, l, 26, ry[l], 12, st.rowH, '700 12px ASC', s.tab === l ? P.ink : P.dim, 'center');
      const r = rows[l];
      if (!r) { const t = div(root, st.chainX, ry[l], 300, st.rowH, { border: `1px dashed ${P.src}`, borderRadius: '6px' });
        txt(t, '+ Add a source to start Layer ' + l, 0, 0, 298, st.rowH - 2, F.chip, P.ink, 'center'); return; }
      let x = st.chainX;
      r.forEach((c, i) => { if (i) x += drawJoin(root, x, ry[l], st.rowH, c.join, jw[c.id], false, ice);
        chip(root, c, x, ry[l], full(c), 0, s.chainChosen === c.id, ice); x += full(c); });
    });
    if (master.length) {
      const bx = maxX + 4;
      const sv1 = svg(root, bx, st.rowA + 20, 12, st.rowB - st.rowA);
      sv(sv1, 'path', { d: `M0 0 H6 V${st.rowB - st.rowA} H0 M6 ${(st.rowB - st.rowA) / 2} H12`, stroke: ice ? P.ink : P.dim, 'stroke-width': 1.4, fill: 'none' });
      let x = bx + 16;
      master.forEach((c, i) => { if (i) x += drawJoin(root, x, st.masterY, st.rowH, '→', null, false, ice); chip(root, c, x, st.masterY, full(c), 0, s.chainChosen === c.id, ice); x += full(c); });
      arrow(root, x + 2, st.masterY + st.rowH / 2, 8, P.dim); txt(root, 'Out', x + 2 + 8 + 3, st.masterY, 24, st.rowH, F.small, P.dim);
    }
  } else { // crowded (layOutChain's second pass): lines of 26 at 60, 92, 124; short names, then codes, widest first, until a line fits
    const ys = { A: 60, B: 92, M: 124 }; const limit = st.chainX + st.chainW; s._crowdLines = {};
    const line = (list, y, lead, key) => {
      let x = st.chainX;
      const shown = list.map(c => c.short), widths = list.map(c => Math.max(30, Math.ceil(tw(c.short, F.chip)) + 10));
      const joins = list.map((c, i) => i ? joinWidth(jw[c.id], true) : 0);
      const sum = () => st.chainX + (lead ? 40 + outW + 2 : 0) + widths.reduce((a, b) => a + b, 0) + joins.reduce((a, b) => a + b, 0);
      let guard = 0, codes = 0;
      while (sum() > limit && guard++ < 20) { let wi = -1; list.forEach((c, i) => { if (c.code && shown[i] !== c.code && (wi < 0 || widths[i] > widths[wi])) wi = i; });
        if (wi < 0) break; shown[wi] = list[wi].code; widths[wi] = Math.max(30, Math.ceil(tw(list[wi].code, F.chip)) + 10); codes++; }
      s._crowdLines[key] = { end: sum(), fits: sum() <= limit, codes };
      if (lead) { txt(root, 'A + B', x, y, 26, 26, F.small, P.dim); arrow(root, x + 28, y + 13, 8, P.dim); x += 40; }
      list.forEach((c, i) => { if (i) x += drawJoin(root, x, y, 26, c.join, jw[c.id], true, ice);
        chip(root, Object.assign({}, c, { short: shown[i] }), x, y, widths[i], 0, s.chainChosen === c.id, ice, 26); x += widths[i]; });
      return x; };
    ['A', 'B'].forEach(l => { txt(root, l, 26, ys[l], 12, 26, '700 12px ASC', s.tab === l ? P.ink : P.dim, 'center'); if (rows[l]) line(rows[l], ys[l], false, l); });
    if (master.length) { txt(root, 'M', 26, ys.M, 12, 26, '700 12px ASC', P.dim, 'center'); const x = line(master, ys.M, true, 'M');
      arrow(root, x + 2, ys.M + 13, 8, P.dim); txt(root, 'Out', x + 13, ys.M, 24, 26, F.small, P.dim); }
  }
  // the scope (0.10.3): "Scope · A · Amp", "Newest voice"; at rest "Play a note" on the line and "No note" under it
  txt(root, 'Scope' + D + s.tab + D + 'Amp', st.scopeX, st.scopeHeadY, 130, 14, F.small, P.ink);
  txt(root, 'Newest voice', st.scopeX + 120, st.scopeHeadY, 80, 14, F.small, P.ink, 'right');
  const sb = div(root, st.scopeX, st.scopeBoxY, st.scopeW, st.scopeBoxH, { background: P.well, borderRadius: '6px' });
  div(sb, 4, st.scopeBoxH / 2 + 3, st.scopeW - 8, 1, { background: P.wellDim, opacity: .6 });
  txt(sb, 'Play a note', 0, st.scopeBoxH / 2 - 14, st.scopeW, 14, F.small, P.wellInk, 'center');
  txt(root, 'No note', st.scopeX + 2, st.scopeBoxY + st.scopeBoxH + 1, 80, 12, F.chipD, P.dim);
  // Always: Glide A, Brightness, Space; four faders
  const ax = st.p2x;
  const lab = div(root, ax + 4, st.y + 4, 16, st.h - 8, { background: ice ? P.floatBg : 'transparent', borderRadius: '4px' });
  txt(lab, 'Always', 2, 0, 12, st.h - 8, F.lab, ice ? P.ink : P.dim, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' });
  const ak = [S('Glide ' + s.tab, '0.0 ms', 0), S('Brightness', '0 %', .5, 1), S('Space', '0 %', .5, 1)];
  s._always = [];
  ak.forEach((k, i) => { const cx = ax + 50 + 52 * i; knob(root, cx, st.y + 40, k, { hue: P.ink, ice }); knobWords(root, cx, st.y + 62, k); s._always.push({ cx, cy: st.y + 40, k }); });
  div(root, ax + 188, st.y + 12, 1, st.h - 24, { background: P.hair });
  s._faders = [];
  FADERS_REST().forEach((f, i) => { f.pin = (o.faderPins || {})[i]; f.marks = (o.faderMarks || {})[i];
    faderM(root, ax + 226 + 52 * i, f, i === 3, ice, { amber: -6 }); s._faders.push({ cx: ax + 226 + 52 * i, cy: st.y + 42, k: { n: f.n } }); });
}

/* ---- the Modulation lane as 0.10.3 words it: "▾ Env 1", "1 destination in Layer A", Env 1's "Per voice. Always controls
   level."; the knobs' names as built (Atk Curve, Key Time, One Shot) ---- */
function modLane(root, s, ice, y, o, ctx) {
  const h = M.mod.h;
  lane(root, M.margin, y, M.W - 2 * M.margin, h, 'Modulation', 'env', 'laneMod', ice);
  const x0 = M.margin + M.lane.pad + M.lane.label + M.lane.labelGap, avail = M.W - M.margin - M.lane.pad - x0;
  let x = x0; const cy = y + M.lane.pad; const cw = M.mod.chipW;
  ctx.modChips = {};
  s.mods.forEach(nm => {
    const k = MOD_KIND(nm), hue = P[k], chosen = s.modChosen === nm;
    const c = div(root, x, cy, cw, M.mod.chipH, { background: chosen ? mix(P.well, hue, P.fillAlpha) : P.well, borderRadius: '8px', boxShadow: chosen ? `inset 0 0 0 2px ${hue}` : 'none' });
    c.dataset.mod = nm;
    const g = svg(c, 8, 6, cw - 16, 18), W = cw - 16;
    const d = k === 'env' ? `M1 17 L${W * .1} 2 L${W * .7} 4 Q${W * .9} 4 ${W - 1} 17` : k === 'lfo' ? `M1 9 C${W * .2} -3 ${W * .3} -3 ${W * .5} 9 S${W * .8} 21 ${W - 1} 9` : `M1 12 H${W - 1}`;
    sv(g, 'path', { d, stroke: hue, 'stroke-width': 1.6, fill: 'none' });
    txt(c, nm, 8, 28, cw - 16, 14, F.chip, P.wellInk);
    ctx.modChips[nm] = { x, y: cy, w: cw, h: M.mod.chipH };
    x += cw + M.mod.chipGap;
  });
  plusTile(root, x, cy, M.mod.addW, M.mod.chipH, ice ? P.ink : P.env, '+ Add modulator');
  const py = cy + M.mod.chipH + 4;
  const p = div(root, x0, py, avail, M.mod.panelH, { background: P.card, borderRadius: '6px', boxShadow: ice ? P.shadow : 'none' });
  const nm = s.modChosen, k = MOD_KIND(nm), hue = P[k];
  txt(p, '▾', 10, 12, 9, 16, F.small, P.dim);
  txt(p, nm, 20, 12, 100, 16, F.name, ice ? P.ink : hue);
  txt(p, '1 destination in Layer ' + s.tab, 10, 34, 112, 13, F.small, P.ink);
  if (nm === 'Env 1') { txt(p, 'Per voice. Always', 10, 52, 112, 13, F.small, P.dim); txt(p, 'controls level.', 10, 65, 112, 13, F.small, P.dim); }
  const pic = div(p, M.mod.picX - x0, 9, M.mod.picW, M.mod.picH, { background: P.well, borderRadius: '6px' });
  const ps = svg(pic, 0, 0, M.mod.picW, M.mod.picH);
  if (k === 'lfo') sv(ps, 'path', { d: 'M6 46 C70 -6 130 -6 170 46 S270 98 334 46', stroke: hue, 'stroke-width': 1.8, fill: 'none' });
  else { sv(ps, 'path', { d: 'M6 86 L8 10 L212 16 Q260 60 334 84', stroke: hue, 'stroke-width': 1.8, fill: 'none' }); sv(ps, 'path', { d: 'M6 86 L8 10 L212 16 Q260 60 334 84 L334 86 Z', fill: rgba(hue, .12) }); }
  const E = o.env || {};
  const knobs = k === 'lfo' ? [S('Shape', 'Sine', 0), S('Rate', '2.00 Hz', .4), S('Delay', '0.0 ms', 0), S('Fade', '0.0 ms', 0), '|', S('Sync', 'Off', 0), S('Division', '1/4', .4), S('Phase', '0°', 0), S('Retrigger', 'On', 1), S('One Shot', 'Off', 0), S('Wheel', '0 %', 0)]
    : [S('Attack', E.a || '8.0 ms', .1), S('Decay', E.d || '500 ms', .4), S('Sustain', E.s || '90 %', .9), S('Release', E.r || '420 ms', .4), S('Times', '100 %', .5), '|', S('Delay', '0.0 ms', 0), S('Hold', '0.0 ms', 0), S('Atk Curve', '-0.3', .4, 1), S('Dec Curve', '-0.6', .3, 1), S('Rel Curve', '-0.6', .3, 1), S('Velocity', '50 %', .5), S('Key Time', '0 %', 0), S('Loop', 'Off', 0), S('One Shot', 'Off', 0)];
  let kx = M.mod.knobX - x0 + 22, ki = 0;
  ctx.modKnobs = [];
  knobs.forEach(kk => {
    if (kk === '|') { div(p, kx - 22 + 4, 14, 1, 82, { background: P.hair }); kx += 13; return; }
    const st = (o.modKnobState || {})[kk.n] || {};
    knob(p, kx, 36, Object.assign({}, kk, st), { hue: k === 'env' ? P.src : (ice ? P.ringLfo : hue), ice });
    const pinned = (s.pinOf || {})['mod.' + nm + '.' + ki++];
    if (pinned) pinBadge(p, kx, 36, pinned);
    knobWords(p, kx, 58, kk);
    ctx.modKnobs.push({ cx: x0 + kx, cy: py + 36, k: kk });
    kx += 52;
  });
}

/* ---- the hint line and the keys as 0.10.3: the hint at the left, "▾ Hide the keys" alone at the right ---- */
function hintAndKeys(root, s, ice, y, o) {
  const hint = o.hint || 'Point at a control to see what it does.';
  const strong = !!(o.notice || o.hintStrong);
  txt(root, hint, M.margin, y, 1080, M.hint.h, F.hint, ice ? (strong ? P.topInk : P.topDim) : (strong ? P.ink : P.dim));
  const hw = tw('▾ Hide the keys', F.small) + 2; txt(root, '▾ Hide the keys', M.W - M.margin - hw, y, hw, M.hint.h, F.small, ice ? P.topDim : P.dim, 'right');
  const ky = y + M.hint.h + 6;
  [['Pitch', 32], ['Mod', 75]].forEach(w => { div(root, w[1], ky, 22, 56, { background: ice ? '#1a2127' : '#1d2026', borderRadius: '4px' });
    div(root, w[1] + 5, ky + (w[0] === 'Pitch' ? 23 : 46), 12, 5, { background: ice ? '#dfe7eb' : P.ink, borderRadius: '2px' });
    txt(root, w[0], w[1] - 14, ky + 4, 12, 40, '600 9px ASC', ice ? P.topDim : P.dim, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' }); });
  const kg = div(root, 105, ky, 1158, 56, { background: P.keysGround, borderRadius: '4px', overflow: 'hidden' });
  const ww = 1158 / 35;
  for (let i = 0; i < 35; i++) div(kg, i * ww + .5, 0, ww - 1, 56, { background: P.keyWhite, borderRadius: '0 0 3px 3px' });
  const blacks = [1, 2, 4, 5, 6];
  for (let o2 = 0; o2 < 5; o2++) blacks.forEach(b => div(kg, (o2 * 7 + b) * ww - 11, 0, 22, 32, { background: P.keyBlack, borderRadius: '0 0 2px 2px' }));
}

/* ---- the Pinned strip (PlayStrip::paintMacroStrip): a free 1 to 4 is a dashed ring of 30 with a drawn "+" and "Free".
   o.litPlace: question 1's lit place (pick mode, the drag's start); o.hot: the strip knob's hover ring; o.tagHover: a tag's
   pointer state (question 2 C) ---- */
function pinnedStrip(root, s, ice, y, o = {}) {
  const h = M.pinned.h;
  div(root, M.margin, y, M.W - 2 * M.margin, h, { background: P.plate, borderRadius: '8px' });
  const lab = div(root, M.margin + 4, y + 4, 16, h - 8, { background: ice ? P.floatBg : 'transparent', borderRadius: '4px' });
  txt(lab, 'Pinned', 2, 0, 12, h - 8, F.lab, ice ? P.ink : P.dim, 'center', { writingMode: 'vertical-rl', transform: 'rotate(180deg)', lineHeight: '12px' });
  const x0 = M.margin + 28, pw = M.pinned.place, pos = [];
  s.knobs.forEach((kn, i) => {
    const px = x0 + i * pw, cx = px + 24, cy = y + h / 2, wx = px + 52, room = pw - 58;
    const p = { x: px, y, w: pw, h, cx, cy, wx }; pos.push(p);
    const lit = o.litPlace === i + 1;
    if (lit) div(root, px - 4, y + 3, pw - 4, h - 6, { background: rgba(P.ink, ice ? .14 : .10), border: `1.5px solid ${P.ink}`, borderRadius: '6px' }, 'sign-lit');
    txt(root, String(i + 1), px + 2, y + 6, 10, 12, F.badge, lit ? P.ink : P.dim);
    if (kn.k === 'free') {
      const col = lit ? P.ink : P.dim;
      const g = svg(root, cx - 16, cy - 16, 32, 32);
      sv(g, 'circle', { cx: 16, cy: 16, r: 14.25, fill: 'none', stroke: col, 'stroke-width': 1.5, 'stroke-dasharray': lit ? 'none' : '3 3', 'data-sign': 'free' });
      sv(g, 'rect', { x: 11, y: 15.2, width: 10, height: 1.6, fill: col }); sv(g, 'rect', { x: 15.2, y: 11, width: 1.6, height: 10, fill: col });
      txt(root, kn.n || 'Free', wx, y + 10, room, 14, F.name, lit ? P.ink : P.dim);
      return;
    }
    let hue, words, wcol, edge, ground = P.well, dash = false;
    if (kn.k === 'pin') { hue = P[SEC_HUE[kn.sec]]; words = kn.where; wcol = hue; edge = ice ? P.well : hue; }
    else if (kn.k === 'macro') { const c = P.macro[i]; hue = ice ? mix(c, '#ffffff', .45) : c; words = 'Macro' + D + kn.count + (kn.count === 1 ? ' setting' : ' settings'); wcol = P.wellInk; edge = ice ? P.well : P.dim; }
    else { hue = P.amp; words = 'Default'; wcol = P.dim; edge = P.dim; ground = 'transparent'; dash = true; }
    knob(root, cx, cy, { f: kn.f, bip: kn.bip, rings: kn.rings || [], idle: kn.idle, boxed: o.hot === i + 1 }, { hue, ice });
    let nx = wx;
    if (kn.k === 'macro') { const gs = svg(root, wx, y + 13, 5, 8); [0, 1].forEach(c => [0, 1, 2].forEach(r => sv(gs, 'circle', { cx: 1 + c * 3, cy: 1 + r * 3, r: .8, fill: P.dim }))); nx = wx + 8; }
    txt(root, letter(kn.n, F.name, room - (nx - wx)), nx, y + 10, room - (nx - wx), 14, F.name, kn.idle ? P.dim : P.ink);
    txt(root, letter(kn.v, F.val, room), wx, y + 25, room, 13, F.val, kn.idle ? P.dim : P.ink);
    const tgw = Math.min(room, Math.ceil(tw(words, F.tag)) + 12);
    const hov = o.tagHover === i + 1;
    const t = div(root, wx, y + 40, tgw, 15, { background: hov ? mix(ground === 'transparent' ? P.plate : ground, hue, .28) : ground, borderRadius: '3px', border: `1px ${dash ? 'dashed' : 'solid'} ${hov ? P.ink : edge}` }, 'tag');
    t.dataset.tag = kn.k;
    txt(t, words, 5, 0, tgw - 12, 13, F.tag, hov ? P.wellInk : wcol, 'left', hov ? { textDecoration: 'underline', textUnderlineOffset: '2px' } : {});
    p.tag = { x: wx, y: y + 40, w: tgw, h: 15 };
  });
  return pos;
}

/* ---- the lid closed as 0.10.3 draws it (panel-pins-closed.png, measured at true size): the Sounds plate 16 to 414, Arp
   422 to 1074, the Pinned button and "Open the lid ▾" over the Chord plate 1082 to 1264, 172 to 364; the Pinned strip at
   372 when shown; the hint line at 444 (372 without the strip) ---- */
function buildClosed(look, s, o = {}) {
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
  // Sounds
  div(root, 16, 172, 398, 192, { background: P.plate, borderRadius: '10px' });
  labStrip(20, 176, 184, 'Sounds', ice ? P.floatBg : 'transparent', ice ? P.ink : P.dim);
  const se = div(root, 40, 176, 234, 26, { background: P.well, borderRadius: '6px' }); txt(se, 'Search sounds', 10, 0, 200, 26, F.mono11, P.wellDim);
  const b1 = div(root, 282, 176, 62, 26, { background: P.tabOn, borderRadius: '6px' }); txt(b1, 'By room', 0, 0, 62, 26, F.top, P.tabOnInk, 'center');
  const b2 = div(root, 352, 176, 56, 26, { background: P.btn, borderRadius: '6px', border: ice ? `1px solid ${P.btnEdge}` : 'none' }); txt(b2, 'By kind', 0, 0, 54, 24, F.top, P.btnInk, 'center');
  const li = div(root, 40, 210, 370, 150, { background: P.well, borderRadius: '6px' });
  txt(li, '‹ Back', 12, 6, 80, 22, F.small, P.wellInk);
  [['Reese', ['VA']], ['Supersaw', ['A+B', 'VA'], true], ['Riser', ['VA']], ['Pluck Drop', ['VA']]].forEach((r, i) => {
    const ry = 32 + 28 * i;
    div(li, 6, ry, 354, 1, { background: P.hair, opacity: .5 });
    if (r[2]) { div(li, 4, ry + 1, 356, 27, { background: rgba(P.wellInk, .1), borderRadius: '3px' }); div(li, 4, ry + 1, 2, 27, { background: P.wellInk }); txt(li, 'AB', 11, ry + 1, 20, 27, F.small, P.wellInk); }
    txt(li, r[0], 34, ry + 1, 200, 27, F.chip, P.wellInk);
    let rx = 350; r[1].slice().reverse().forEach(t => { const w = Math.ceil(tw(t, F.tag)) + 10; rx -= w; const tg = div(li, rx, ry + 7, w, 14, { border: `1px solid ${P.wellDim}`, borderRadius: '3px' }); txt(tg, t, 0, 0, w - 2, 12, F.tag, P.wellInk, 'center'); rx -= 6; });
  });
  div(li, 364, 4, 4, 86, { background: P.wellDim, borderRadius: '2px' });
  // Arp
  div(root, 422, 172, 652, 192, { background: P.plate, borderRadius: '10px' });
  labStrip(426, 176, 184, 'Arp', ice ? P.lfo : 'transparent', ice ? P.labModInk : P.lfo);
  div(root, 446, 176, 624, 184, { background: P.card, borderRadius: '6px', boxShadow: ice ? P.shadow : 'none' });
  [['Off', 455, 46], ['Latch', 509, 58], ['New patterns', 575, 94]].forEach(b => { const d = div(root, b[1], 180, b[2], 18, { background: P.btn, borderRadius: '4px', border: ice ? `1px solid ${P.btnEdge}` : 'none' });
    div(d, 8, 4, 9, 9, { borderRadius: '50%', border: `1.5px solid ${P.dim}` }); txt(d, b[0], 23, 0, b[2] - 26, 16, F.small, P.ink); });
  txt(root, 'Sets both layers', 900, 180, 160, 18, F.small, P.dim, 'right');
  const aw = div(root, 455, 211, 244, 140, { background: P.well, borderRadius: '4px' });
  [63, 121, 179].forEach(x => { div(aw, x, 14, 1, 42, { background: P.wellDim, opacity: .5 }); div(aw, x, 84, 1, 42, { background: P.wellDim, opacity: .5 }); });
  txt(aw, 'Arp off', 0, 60, 244, 14, F.small, P.wellInk, 'center');
  const AK = [[S('Rate', '1/16', .45), S('Pattern', 'Up', 0), S('Octaves', '1 oct', 0), S('Gate', '50 %', .5), S('Swing', '0 %', 0), S('Ratchet', 'Off', 0), S('Ratch Prob', '0 %', 0)],
    [S('Chance', '100 %', 1), S('Acc Every', 'Off', 0), S('Accent', '0 %', 0), S('Rhythm', 'Straight', 0), S('Pulses', '4', .2), S('Steps', '8', .4), S('Rotation', '0', 0)]];
  AK.forEach((r, ri) => r.forEach((k, i) => { const cx = 727 + 52 * i, cy = 237 + 72 * ri; knob(root, cx, cy, k, { hue: ice ? P.ringLfo : P.lfo, ice }); knobWords(root, cx, cy + 20, k); }));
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

/* ---- rings ---- */
// the hover ring (WP33, Rack::lightUp's shape in the ink): outside the knob's rings; dashed for question 1's "can be picked"
function ringAt(par, cx, cy, rings, style = 'solid', col) {
  const r = 18.5 + 3 * Math.min(rings || 0, 2) + 1;
  const g = svg(par, cx - r - 2, cy - r - 2, 2 * r + 4, 2 * r + 4); g.style.zIndex = 6;
  sv(g, 'circle', { cx: r + 2, cy: r + 2, r, fill: 'none', stroke: col || P.ink, 'stroke-width': style === 'bold' ? 3 : 2, 'stroke-dasharray': style === 'dashed' ? '3 2.6' : 'none', 'data-sign': 'ring' });
  return r;
}
// a drag's lit knob (panel-drag-macro.png): an arc round the knob's open circle in the dragged source's colour
function dragArc(par, cx, cy, col) {
  const g = svg(par, cx - 24, cy - 24, 48, 48); g.style.zIndex = 6;
  sv(g, 'path', { d: arcD(24, 24, 20.5, 0, 1), stroke: col, 'stroke-width': 2.6, fill: 'none', 'stroke-linecap': 'round' });
}
// every knob drawn on the panel with its absolute middle: cards (ctx.pos), the modulator panel, Always, the faders
function allKnobs(ctx) {
  const out = [];
  Object.keys(ctx.pos).forEach(id => { const p = ctx.pos[id]; if (p && p.knobs) p.knobs.forEach((k, i) => k.k && out.push({ id: id + '.' + i, cx: k.cx, cy: k.cy, k: k.k, rings: (k.k.rings || []).length })); });
  (ctx.modKnobs || []).forEach((k, i) => out.push({ id: 'mod.' + i, cx: k.cx, cy: k.cy, k: k.k, rings: 0 }));
  (ctx.s._always || []).forEach((k, i) => out.push({ id: 'always.' + i, cx: k.cx, cy: k.cy, k: k.k, rings: 0, strip: true }));
  return out;
}
// what "Pin to knob ›" takes (SynthAudioProcessor::canPin): a knob's setting but a switch (Off and On only) or a type
const pinnable = k => !(['On', 'Off'].includes(k.v) && !['Combine', 'Chord', 'Ratchet', 'Acc Every'].includes(k.n));

/* ---- the pointer: the arrow, the hand, or the grabbing hand; drawn white with a black edge, over everything ---- */
function pointer(root, x, y, kind = 'arrow') {
  const g = svg(root, x - (kind === 'arrow' ? 1 : 6), y - 1, 18, 22); g.style.zIndex = 40; g.classList.add('cursor');
  if (kind === 'arrow') sv(g, 'path', { d: 'M1 1 L1 16 L5 12.5 L8 19 L10.5 18 L7.6 11.6 L12.5 11.6 Z', fill: '#ffffff', stroke: '#000000', 'stroke-width': 1, 'stroke-linejoin': 'round' });
  else sv(g, 'path', { d: 'M6 9 V3 a1.5 1.5 0 0 1 3 0 V9 V7.5 a1.5 1.5 0 0 1 3 0 V9.5 a1.5 1.5 0 0 1 3 0 V11 a1.5 1.5 0 0 1 3 0 V15 q0 5 -5 5 H9 q-3 0 -5 -4 L1.6 11.5 a1.4 1.4 0 0 1 2.3 -1.5 L6 12 Z', fill: '#ffffff', stroke: '#000000', 'stroke-width': 1, 'stroke-linejoin': 'round' });
  return g;
}
// a drag's ghost (Rack's drag image, panel-drag-macro.png): a well with a 2 px edge in the source's colour, its words in ink
function ghost(root, cx, cy, words, col, font = F.chip) {
  const w = Math.max(44, Math.ceil(tw(words, font)) + 26), h = 22;
  const d = div(root, cx - w / 2, cy - h / 2, w, h, { background: P.well, borderRadius: '6px', boxShadow: `inset 0 0 0 2px ${col}, ${P.floatShadow}`, zIndex: 30 }, 'float');
  d.dataset.dragghost = '1';
  txt(d, words, 0, 0, w, h, font, P.wellInk, 'center');
  return { x: cx - w / 2, y: cy - h / 2, w, h };
}
function dotted(root, x1, y1, x2, y2, col) {
  const l = Math.min(x1, x2) - 2, t = Math.min(y1, y2) - 2;
  const g = svg(root, l, t, Math.abs(x2 - x1) + 4, Math.abs(y2 - y1) + 4); g.style.zIndex = 29;
  sv(g, 'line', { x1: x1 - l, y1: y1 - t, x2: x2 - l, y2: y2 - t, stroke: col, 'stroke-width': 1.6, 'stroke-dasharray': '1.6 4', 'stroke-linecap': 'round' });
}

/* ---- the unfolded card (0.10.4 fork 3 A: at least four across, 292 wide), with its knobs' pin badges and states ---- */
function drawUnfold(ctx, id, opt = {}) {
  const pos = ctx.pos[id], mod = modOf(ctx.s, id);
  const w = Math.max(pos.w, GROW.w), n = Math.min(mod.set.length, across(w));
  let x = pos.x; const right = laneRightOf(id); if (x + w > right) x = right - w;
  const rows = Math.max(0, Math.ceil((mod.set.length - n) / n));
  const h = 122 + 76 * rows + 1;
  const y = pos.y;
  const f = div(ctx.root, x, y, w, h, { background: P.card, borderRadius: '6px', boxShadow: P.floatShadow, zIndex: 20 }, 'float');
  const copy = Object.assign({}, mod, { vn: false, n, forceW: w });
  drawCard(f, copy, 0, 0, Object.assign({}, ctx, { unfold: id, s: Object.assign({}, ctx.s, { cardChosen: null }) }));
  div(f, 0, 113, w, 1, { background: P.hair });
  const ice = ctx.look === 'ice', hue = ice ? hueOnWell(mod.kind) : hueOf(mod.kind);
  const knobs = [];
  for (let i = n; i < mod.set.length; i++) {
    const k = mod.set[i]; if (!k) continue;
    const col = (i - n) % n, rw = Math.floor((i - n) / n);
    const cx = M.card.knob0 + M.card.pitch * col, cy = 122 + 22 + 76 * rw;
    const kk = Object.assign({}, k, (ctx.knobState || {})[id + '.' + i] || {});
    knob(f, cx, cy, kk, { hue, ice }); knobWords(f, cx, cy + 22, kk);
    const pinned = (ctx.s.pinOf || {})[id + '.' + i]; if (pinned) pinBadge(f, cx, cy, pinned);
    knobs.push({ cx: x + cx, cy: y + cy, k, i });
    if (opt.ring === i) ringAt(f, cx, cy, 0, 'bold');
  }
  ctx.unfolded = { x, y, w, h, rows, across: n, knobs };
  return f;
}

/* ---- run ---- */
function start(render) {
  document.fonts.load('600 12px "ASC"').then(() => Promise.all(['700 10px "ASC"', '500 12px "Arc"', '800 16px "Arc"', '500 10px "Plex"', '600 9px "Plex"', '500 11px "Plex"'].map(f => document.fonts.load(f)))).then(() => {
    render();
    const t = window.__test();
    const r = document.getElementById('result');
    r.textContent = (t.ok ? 'check: ok' : 'check: ' + t.fails.length + ' fails: ' + t.fails.slice(0, 40).join(' | '));
    window.__measures = () => MEAS.slice();
    document.body.dataset.ready = '1';
  });
}
