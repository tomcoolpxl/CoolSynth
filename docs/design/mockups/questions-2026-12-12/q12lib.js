'use strict';
/* Question 12's parts, over qbase.js, qlib.js and q5lib.js (all left unchanged): the panel as question 7's option C has it
   (the side arrow on every card, the worst case), Amp EG opened to the whole envelope as question 6's option A has it,
   and the ways an opened card can show where it ends. */

/* ---- copied from q7.html's page script: the worst case and the side arrow on every card ---- */
function worstC() {
  const s = worst();
  s.mods = ['Env 1', 'Env 2', 'LFO 1', 'Velocity', 'Pitch bend']; s.modChosen = 'Env 2';
  return s;
}
const AMOUNT = () => S('Amount', '+60 %', .8, 1);
const ampMod = () => envMod('Amp EG', 'Amp EG', ADSR1().concat(AMP4()));
const egMod = () => envMod('EG', 'EG', ADSR2().concat([AMOUNT()]));
const ARROW = C5.arrowW;
let FX_ARROWS = false;
const fitFx0 = fitFx;
fitFx = (cards, space, rule, touched) => fitFx0(cards, space - (FX_ARROWS ? ARROW * cards.length : 0), rule, touched);
function arrowLane(root, ctx, cards, x0, cy, room, kind) {
  const hasPlus = cards.length < 3;
  sizeLane(cards, room - (hasPlus ? M.card.plusW + M.gap : 0) - ARROW * cards.length, ctx.s.touched);
  let x = x0;
  cards.forEach(c => {
    const id = c.layer + '.' + c.slot, hid = c.set.length - c.n;
    if (!c.vn && hid > 0) { ctx.pos[id] = arrowCard(root, ctx, c, x, cy); x += cardW(c.n) + ARROW + M.gap; }
    else { ctx.pos[id] = drawCard(root, c, x, cy, ctx); x += (c.vn ? M.card.vnW : cardW(c.n)) + M.gap; }
  });
  if (hasPlus) { plusTile(root, x, cy, M.card.plusW, M.card.h, hueOf(kind)); ctx.pos['plus.' + kind] = { x, y: cy, w: M.card.plusW, h: M.card.h }; x += M.card.plusW; }
  ctx.laneEnd = Object.assign(ctx.laneEnd || {}, { [kind]: x });
}
function arrowFx(root, ctx, c, x, y) {
  const hid = c.set.length - c.n;
  if (c.vn || hid <= 0) { c.extraW = 0; return drawCard(root, c, x, y, ctx); }
  c.extraW = ARROW; return arrowCard(root, ctx, c, x, y);
}
function buildArrowsEverywhere(look, s, o = {}) {
  FX_ARROWS = true;
  try { return buildC5(look, s, Object.assign({ amp: ampMod, eg: egMod, laneCards: arrowLane, fxCard: arrowFx }, o)); }
  finally { FX_ARROWS = false; }
}
/* ---- copied from q6.html: Env 1's whole envelope and the Amp's three on Amp EG, nine across ---- */
const AMP_ALL = () => ADSR1().concat(AMP4(), ENV_REST().filter(k => k.n !== 'Velocity')); // 17
const ACROSS = 9;
// the worst case with q6 A's Modulation lane: Env 1 and Env 2 have left it, LFO 1 chosen
function sound12() { const s = worstC(); s.mods = ['LFO 1', 'Velocity', 'Pitch bend']; s.modChosen = 'LFO 1'; return s; }

/* ---- the ways to show the opened card's end ----
   A: raised: the fill one step lighter (the menus' and the knob box's ground, P.floatBg), a 1 px line round it in the
      light tone with a 1 px line in the dark tone outside that, the float shadow.
   B: the same two lines, today's card fill, a shadow all round (an ambient one round the card and the float shadow).
   C: the same two lines, today's card fill, the float shadow; the lanes dimmed while the card is open.
   D: as drawn so far (q5lib sideOpen): the card fill and the float shadow, no edge.
   The two tones: Fresh a light line inside (the Amp's neutral #d8d5cc) and a dark line outside (#0b0c0e, the keys'
   ground); Ice a dark line inside (the ink #1f2a31) and a light line outside (the Amp's #f4f8fa). Two tones so the edge
   keeps 3 to 1 against whatever it lies over, dark fills and bright rings alike (WCAG technique C40's two-colour ring). */
const T12 = {
  fresh: { raise: '#23262c', light: '#d8d5cc', dark: '#0b0c0e', scrim: [0, 0, 0, .35], ground: '#111317',
           shadowB: '0 0 6px rgba(0,0,0,.55), 0 10px 28px rgba(0,0,0,.7)' },
  ice: { raise: '#eef3f6', light: '#f4f8fa', dark: '#1f2a31', scrim: [11, 15, 18, .35], ground: '#cdd8de',
         shadowB: '0 0 6px rgba(13,17,20,.35), 0 10px 28px rgba(13,17,20,.5)' }
};
const tones12 = look => { const t = T12[look]; return look === 'ice' ? { inner: t.dark, outer: t.light } : { inner: t.light, outer: t.dark }; };
const BARE = params.get('bare') === '1'; // the headless check's second picture: the opened card hidden, all else the same
const rgbOf = hex => hexRgb(hex).replace(/,/g, ', ');
function scrim12(ctx) {
  const c = T12[ctx.look].scrim, y = OPEN_Y - 4, h = ctx.hintY - 4 - y;
  const d = div(ctx.root, 0, y, M.W, h, { background: `rgba(${c[0]},${c[1]},${c[2]},${c[3]})`, zIndex: 15, pointerEvents: 'none' }, 'float scrim');
  ctx.scrim = { x: 0, y, w: M.W, h, el: d };
  return d;
}
function dress12(ctx, b, kind) {
  const f = [...ctx.root.querySelectorAll(':scope > .float')].filter(e => !e.classList.contains('scrim')).pop();
  f.dataset.opened = kind; ctx.opened = f; ctx.box = b; ctx.kind = kind;
  const t = T12[ctx.look], tn = tones12(ctx.look);
  ctx.fill = P.card;
  if (kind !== 'D') {
    const plate = f.firstElementChild; plate.style.boxShadow = 'none';
    if (kind === 'A') {
      const from = rgbOf(P.card);
      [...f.querySelectorAll('div')].forEach(e => { if (getComputedStyle(e).backgroundColor === from) e.style.background = t.raise; });
      ctx.fill = t.raise;
    }
    const shadow = kind === 'B' ? t.shadowB : P.floatShadow;
    div(f, 0, 0, b.w, b.h, { border: `1px solid ${tn.inner}`, borderRadius: '6px', boxShadow: `0 0 0 1px ${tn.outer}, ${shadow}`, pointerEvents: 'none', zIndex: 5 }, 'edge12');
    if (kind === 'C') scrim12(ctx);
  }
  if (BARE) { f.style.visibility = 'hidden'; ctx.root.querySelectorAll('.cursor').forEach(c => { c.style.visibility = 'hidden'; }); }
  return f;
}
// case 1: the Wavetable (A.G1) opened by its arrow over the VA and the Sample, the Sources lane full (q7 C's worst case)
function case1(look, kind) {
  const ctx = buildArrowsEverywhere(look, sound12(), { openSide: 'A.G1' });
  const GB = geomC(true);
  const b = Object.assign({}, sideOpen(ctx, 'A.G1', { right: GB.leftW + M.margin - M.lane.pad }));
  pointer(ctx.root, b.x + b.w - 6, b.y + 68, 'hand');
  dress12(ctx, b, kind);
  ctx.crop = [0, OPEN_Y - 40, M.W, 2 * (M.lane.h + M.gap) + 40]; // the tab row, Sources, Filters
  return ctx;
}
// case 2: Amp EG opened to its two rows of nine, grown left over the ends of Sources and Filters (q6 A)
function case2(look, kind) {
  const ctx = buildArrowsEverywhere(look, sound12(), { openSide: 'Amp EG' });
  const b = Object.assign({}, sideOpen(ctx, 'Amp EG', { set: AMP_ALL(), across: ACROSS, growLeft: true }));
  pointer(ctx.root, b.x + b.w - 6, b.y + 68, 'hand');
  dress12(ctx, b, kind);
  ctx.crop = [0, OPEN_Y - 40, M.W, ctx.rows.mod + M.mod.h + 6 - (OPEN_Y - 40)]; // the tab row, Sources, Filters, Modulation
  return ctx;
}

/* ---- the numbers (into the measures, not onto the page) ---- */
const blend = (top, a, under) => { const u = parseInt(under.slice(1), 16); const c = [16, 8, 0].map((s, i) => Math.round(top[i] * a + ((u >> s) & 255) * (1 - a)));
  return '#' + c.map(v => v.toString(16).padStart(2, '0')).join(''); };
// what an opened card's edge can lie beside, on the lanes: fills, words, knob parts, rings, marks
function beside12(look) {
  const p = PAL[look], list = [['card', p.card], ['Sources lane', p.laneSrc], ['Filters lane', p.laneFlt], ['Amp lane', p.laneAmp], ['Modulation lane', p.laneMod], ['effects lane', p.laneFx],
    ['ground', T12[look].ground], ['well (screen)', p.well], ['ink (words)', p.ink], ['dim words', p.dim], ['off words', p.off], ['hair', p.hair], ['button (arrow tab)', p.btn],
    ['knob track', p.track], ['knob cap', p.cap], ['sources arc', look === 'ice' ? p.src : p.src], ['filters arc', p.flt], ['effects arc', p.fx], ['Amp arc', p.amp],
    ['envelope ring', p.ringEnv], ['LFO ring', p.ringLfo], ['learn amber', p.amber], ['Missing red', p.red], ['well words', p.wellInk]];
  if (look === 'ice') list.push(['button edge', p.btnEdge], ['label tab ink', p.labSrcInk]);
  return list;
}
function edgeTable(look, kind, tn) {
  const sc = T12[look].scrim, dimmed = kind === 'C';
  return beside12(look).map(([n, c]) => {
    const cc = dimmed ? blend(sc, sc[3], c) : c;
    const ri = ratio(tn.inner, cc), ro = ratio(tn.outer, cc);
    return { n, c: cc, best: Math.max(ri, ro), by: ri >= ro ? 'inner' : 'outer', ri, ro };
  });
}
function fillTable(look, kind, fill) {
  const p = PAL[look], sc = T12[look].scrim, dimmed = kind === 'C';
  return [['card', p.card], ['Sources lane', p.laneSrc], ['Filters lane', p.laneFlt], ['Amp lane', p.laneAmp], ['ground', T12[look].ground], ['knob track', p.track], ['sources arc', p.src]]
    .map(([n, c]) => ({ n, r: ratio(fill, dimmed ? blend(sc, sc[3], c) : c) }));
}
const f2 = v => v.toFixed(2);
function measEdges(look) {
  const tn = tones12(look), p = PAL[look];
  meas('tones ' + look + ': inner ' + tn.inner + ', outer ' + tn.outer + ', inner on outer ' + f2(ratio(tn.inner, tn.outer)) + '; raised fill ' + T12[look].raise + '; scrim ' + T12[look].scrim.join(','));
  ['A', 'B', 'C'].forEach(k => {
    const t = edgeTable(look, k, tn), fails = t.filter(r => r.best < 3);
    meas(k + ' edge (best of the two tones) ' + look + ': ' + t.map(r => r.n + ' ' + f2(r.best) + (r.by === 'outer' ? 'o' : 'i')).join(', ') + '; min ' + f2(Math.min(...t.map(r => r.best))) + '; under 3: ' + (fails.map(r => r.n).join(', ') || 'none'));
    const fill = k === 'A' ? T12[look].raise : p.card;
    meas(k + ' fill ' + fill + ' against' + (k === 'C' ? ' (dimmed)' : '') + ': ' + fillTable(look, k, fill).map(r => r.n + ' ' + f2(r.r)).join(', '));
  });
  const d = beside12(look).map(([n, c]) => ({ n, r: ratio(p.card, c) }));
  meas('D (no edge: the fill is the edge) ' + look + ': ' + d.map(r => r.n + ' ' + f2(r.r)).join(', ') + '; under 3: ' + d.filter(r => r.r < 3).length + ' of ' + d.length);
  const hl = beside12(look).map(([n, c]) => ({ n, r: ratio(p.hair, c) }));
  meas('the app today (Unfolded::paintStill: plate fill, 1 px plateEdge = hair ' + p.hair + ') ' + look + ': ' + hl.map(r => r.n + ' ' + f2(r.r)).join(', ') + '; under 3: ' + hl.filter(r => r.r < 3).length + ' of ' + hl.length);
  // considered, not drawn: a 2 px edge in the lane's colour with a 1 px dark line outside it
  [['src', p.src], ['amp', p.amp]].forEach(([k, hue]) => {
    const dark = look === 'ice' ? T12.ice.dark : T12.fresh.dark;
    const t = beside12(look).map(([n, c]) => ({ n, best: Math.max(ratio(hue, c), ratio(dark, c)) })), fails = t.filter(r => r.best < 3);
    meas('considered: lane colour ' + k + ' ' + hue + ' + dark ' + dark + ' ' + look + ' (hue on dark ' + f2(ratio(hue, dark)) + '): under 3: ' + (fails.map(r => r.n + ' ' + f2(r.best)).join(', ') || 'none'));
  });
  // dimming: the knobs and words that still show
  const sc = T12[look].scrim, dc = c => blend(sc, sc[3], c);
  meas('C dimmed ' + look + ': ink on card ' + f2(ratio(p.ink, p.card)) + ' -> ' + f2(ratio(dc(p.ink), dc(p.card))) + ', dim on card ' + f2(ratio(p.dim, p.card)) + ' -> ' + f2(ratio(dc(p.dim), dc(p.card)))
    + ', sources arc on card ' + f2(ratio(p.src, p.card)) + ' -> ' + f2(ratio(dc(p.src), dc(p.card))) + ', filters arc ' + f2(ratio(p.flt, p.card)) + ' -> ' + f2(ratio(dc(p.flt), dc(p.card)))
    + ', Amp arc ' + f2(ratio(p.amp, p.card)) + ' -> ' + f2(ratio(dc(p.amp), dc(p.card))) + ', track on card ' + f2(ratio(p.track, p.card)) + ' -> ' + f2(ratio(dc(p.track), dc(p.card))));
}
/* the geometry the headless check samples: each opened card's box, its crop, the words outside it with their colours and
   grounds (dimmed where the lanes are), in page px */
const GEO12 = [];
function geo12(tag, ctx, crop) {
  const pg = r => ({ x: r.left + scrollX, y: r.top + scrollY, w: r.width, h: r.height });
  const f = ctx.opened, fr = f.getBoundingClientRect(), cr = crop.getBoundingClientRect();
  const sc = T12[ctx.look].scrim, sr = ctx.scrim ? ctx.scrim.el.getBoundingClientRect() : null;
  const words = [...ctx.root.querySelectorAll('.t')].filter(t => !f.contains(t) && t.textContent.trim() && !t.style.writingMode).map(t => {
    const range = document.createRange(); range.selectNodeContents(t); const r = range.getBoundingClientRect();
    if (!(r.width && r.right > cr.left && r.left < cr.right && r.bottom > cr.top && r.top < cr.bottom)) return null;
    const cx = r.left + r.width / 2, cy = r.top + r.height / 2;
    if (cx > fr.left - 2 && cx < fr.right + 2 && cy > fr.top - 2 && cy < fr.bottom + 2) return null; // under the card
    const col = getComputedStyle(t).color, m = col.match(/[\d.]+/g).map(Number);
    const hex = '#' + m.slice(0, 3).map(v => Math.round(v).toString(16).padStart(2, '0')).join('');
    const dimmed = sr && cy > sr.top && cy < sr.bottom;
    return { s: t.textContent, r: pg(r), col: dimmed ? blend(sc, sc[3], hex) : hex, ground: groundOf(t, ctx.root) };
  }).filter(Boolean);
  const tn = tones12(ctx.look);
  GEO12.push({ tag, kind: ctx.kind, look: ctx.look, box: pg(fr), crop: pg(cr), inner: ctx.kind === 'D' ? null : tn.inner, outer: ctx.kind === 'D' ? null : tn.outer, fill: ctx.fill,
    foot: ctx.box.y + ctx.box.h, hintY: ctx.hintY, scrimFoot: ctx.scrim ? ctx.scrim.y + ctx.scrim.h : null, words });
}
