/* strip.js: the top card's strip as 0.32.0 draws it (PlayStrip.cpp layOutChain, D647), for the kit's panel page. A
   div.strip with data-a, data-b (left out with one layer) and data-master ("VA 1 FM VA 2 > Ladder:LP12 > Amp > LoFi")
   is drawn once the kit is ready. Every tile has one width: the room shared evenly, at most 140, never under 34; the
   links 20, 10 once a tile would drop to 70 or under, a link with a mode flag 16. With one layer the row takes the
   plate's full height (94) and the master effects follow it after an upright, unless the row would drop under 34: then
   they stand in columns of two after the bracket, as with two layers. A tile shows one of three steps: smallest (under
   64: the short name, centred, and the level bar), middle (the lamp, the name, the bar), largest (full height and 76 or
   wider: the lamp, the name, the small picture, the main value, the bar). data-picked="A" or "B": that row on the
   picked plate, its letter a lit button, the other row at half strength. It reaches no network and keeps nothing. */
(function () {
  'use strict';
  if (!window.CS || !CS.ready) return;

  const SVGNS = 'http://www.w3.org/2000/svg';
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
  // the designer's short names (his note of 20 December); names not in it are short already
  const SHORT = { Wavetable: 'Wave', String: 'Str', Sample: 'Smpl', Ladder: 'Ldr', Crusher: 'Crush', Folder: 'Fold', Saturator: 'Sat',
    Formant: 'Form', Distortion: 'Dist', Phaser: 'Phsr', Flanger: 'Flngr', Chorus: 'Cho', 'Vintage Chorus': 'V Cho', Delay: 'Dly',
    Reverb: 'Rev', Compressor: 'Comp', Stutter: 'Stut', Tremolo: 'Trem' };
  const SOURCES = /^(VA|Noise|FM2|FM4|Wavetable|Sample|String|Grain|Chip|Modal|TB-303)\b/;
  const PIC = { VA: 'wave', Noise: 'noise', Ladder: 'lowpass', SVF: 'lowpass', Comb: 'comb', Amp: 'env', LoFi: 'lofi', Chorus: 'chorus',
    Phaser: 'chorus', Flanger: 'chorus', Delay: 'delay', Reverb: 'reverb', Compressor: 'compressor', EQ: 'eq', Pump: 'pump', Tremolo: 'tremolo' };
  // the main value a tile shows at its largest
  const MAIN = { source: ['Level', '80 %'], filter: ['Cutoff', '1.69 kHz'], amp: ['Level', '0.0 dB'], effect: ['Mix', '25 %'] };
  // the app's measures: the letter's button 20 and 6 to the first tile; links 20 or 10, a flag's 16; the bracket 3 and 9,
  // the upright 12; rows 42 high, 52 apart, 94 with one layer; tiles 34 to 140; the steps at 64 and 76
  const M = { letter: 26, link: 20, linkNarrow: 10, narrow: 70, flag: 16, bracket: 12, upright: 12, rowH: 42, rowB: 52, full: 94,
    floor: 34, largest: 140, smallStep: 64, largeW: 76 };
  const FLAGS = /^(FM|Sync|Ring|AM|Live)$/;

  function parse(text, layer) {
    if (!text) return [];
    const tokens = String(text).trim().split(/\s+(>|\+|FM|Sync|Ring|AM|Live)\s+/);
    const out = []; let afterAmp = false;
    for (let i = 0; i < tokens.length; i += 2) {
      const [type, detail] = tokens[i].trim().split(':');
      const base = type.replace(/\s+\d+$/, '');
      let kind;
      if (base === 'Amp') { kind = 'amp'; afterAmp = true; }
      else if (layer === 'M' || afterAmp) kind = 'effect';
      else kind = SOURCES.test(base) && !out.some(c => c.kind === 'filter') ? 'source' : 'filter';
      out.push({ type, base, detail: detail || '', kind, join: i ? tokens[i - 1] : null });
    }
    return out;
  }
  const linkW = (join, L) => (join && FLAGS.test(join) ? Math.max(M.flag, L) : L);
  const ctx = document.createElement('canvas').getContext('2d');
  const textW = (t, font) => { ctx.font = font; return ctx.measureText(t).width; };

  /* the tile width at link L: the room after the letter, less the links and the master effects' marks, shared evenly */
  function share(W, rows, master, inRow, L) {
    const cols = !master.length ? 0 : inRow ? master.length : Math.ceil(master.length / 2);
    const fixed = !cols ? 0 : (inRow ? M.upright : M.bracket) + L + (cols - 1) * L + L;
    let w = M.largest;
    for (const r of rows) {
      if (!r.length) continue;
      const links = r.slice(1).reduce((s, c) => s + linkW(c.join, L), 0);
      w = Math.min(w, Math.floor((W - M.letter - links - fixed) / (r.length + cols)));
    }
    return w;
  }
  function widthFor(W, rows, master, inRow) {
    let L = M.link, w = share(W, rows, master, inRow, L);
    if (w <= M.narrow) { L = M.linkNarrow; w = share(W, rows, master, inRow, L); }
    return { L, w };
  }

  function chevron(x, y, down) {
    const g = document.createElementNS(SVGNS, 'svg');
    g.setAttribute('width', 6); g.setAttribute('height', 10); g.setAttribute('viewBox', '0 0 6 10'); g.setAttribute('class', 'chev');
    const p = document.createElementNS(SVGNS, 'path');
    p.setAttribute('d', 'M1 1 L5 5 L1 9'); g.append(p);
    g.style.cssText = `left:${x - 3}px;top:${y - 5}px` + (down ? ';transform:rotate(90deg)' : '');
    return g;
  }

  function tile(c, w, hh, step) {
    const t = el('div', 'tile ' + step);
    t.style.width = w + 'px'; t.style.height = hh + 'px';
    t.style.setProperty('--hue', c.kind === 'amp' ? 'var(--cs-well-ink)' : `var(--cs-well-${c.kind})`);
    const font = step === 'small' ? '600 10px "CS Inter", sans-serif' : '600 11px "CS Inter", sans-serif';
    const room = step === 'small' ? w - 4 : w - 16 - 6;
    const full = c.detail ? `${c.type} · ${c.detail}` : c.type, short = SHORT[c.base] ? c.type.replace(c.base, SHORT[c.base]) : c.type;
    const name = step === 'small' ? short : [full, c.type, short].find(n => textW(n, font) <= room) || short;
    if (step !== 'small') t.append(el('i', 'lamp-s'));
    t.append(el('span', 'nm', name));
    if (step === 'large') {
      const pic = document.createElement('cs-picture');
      pic.setAttribute('kind', PIC[c.base] || 'wave'); pic.setAttribute('hue', c.kind === 'amp' ? 'well-ink' : c.kind);
      pic.style.width = (w - 12) + 'px'; pic.style.height = '26px';
      const box = el('span', 'pic'); box.append(pic); t.append(box);
      const [vn, vv] = MAIN[c.kind];
      t.append(el('span', 'vn', vn), el('span', 'vv', vv));
    }
    const bar = el('span', 'tbar'); const lv = c.kind === 'amp' ? 0.8 : 0.6;
    bar.append(el('i')); bar.firstChild.style.width = lv * 100 + '%';
    t.append(bar);
    return t;
  }
  const stepOf = (w, hh) => (w < M.smallStep ? 'small' : hh >= 80 && w >= M.largeW ? 'large' : 'middle');

  function draw(box) {
    box.textContent = '';
    const W = box.offsetWidth;
    const a = parse(box.dataset.a, 'A'), b = parse(box.dataset.b, 'B'), master = parse(box.dataset.master, 'M');
    const one = !b.length;
    const rows = one ? [a] : [a, b];
    let inRow = one, { L, w } = widthFor(W, rows, master, inRow);
    if (inRow && master.length && w < M.floor) { inRow = false; ({ L, w } = widthFor(W, rows, master, inRow)); }
    w = Math.max(M.floor, w);
    const hh = one ? M.full : M.rowH;
    const step = stepOf(w, hh);
    box.dataset.tile = w; box.dataset.step = step;
    const picked = one ? '' : box.dataset.picked || '';
    const ends = [];
    rows.forEach((row, ri) => {
      const y = ri * M.rowB, layer = ri ? 'B' : 'A';
      const isPicked = picked === layer, dim = picked && !isPicked;
      const group = el('div', 'srow' + (isPicked ? ' picked' : '') + (dim ? ' dimmed' : ''));
      group.style.top = y + 'px'; group.style.height = hh + 'px';
      const letter = el('span', 'letter' + (isPicked ? ' lit' : ''), layer);
      if (isPicked) letter.prepend(el('i', 'ldot'));
      group.append(letter);
      let x = M.letter;
      row.forEach((c, i) => {
        if (i) {
          const lw = linkW(c.join, L), mid = x + lw / 2;
          if (FLAGS.test(c.join)) { const f = el('span', 'flag', c.join); f.style.left = (x + 1) + 'px'; f.style.width = (lw - 2) + 'px'; f.style.top = (hh / 2 - 9) + 'px'; group.append(f); }
          else if (c.join === '+') { const p = el('span', 'plus', '+'); p.style.left = (mid - 5) + 'px'; p.style.top = (hh / 2 - 8) + 'px'; group.append(p); }
          else group.append(chevron(mid, hh / 2));
          x += lw;
        }
        const t = tile(c, w, hh, step); t.style.left = x + 'px'; group.append(t);
        x += w;
      });
      if (inRow && master.length) { // the upright, then the master effects in the same row
        group.append(chevron(x + L / 2, hh / 2)); x += L;
        const up = el('span', 'upright'); up.style.left = (x + M.upright / 2) + 'px'; up.style.top = '10px'; up.style.height = (hh - 20) + 'px'; group.append(up);
        x += M.upright;
        master.forEach(c => { group.append(chevron(x + L / 2, hh / 2)); x += L; const t = tile(c, w, hh, step); t.style.left = x + 'px'; group.append(t); x += w; });
        group.append(chevron(x + L / 2, hh / 2));
      }
      ends.push(x);
      group.style.width = (x + 4) + 'px';
      box.append(group);
    });
    if (!inRow && master.length) { // the bracket joins the rows (or the one row's middle), then columns of two
      const longest = Math.max(...ends);
      const mids = one ? [hh / 2 - M.rowB / 2, hh / 2 + M.rowB / 2] : [M.rowH / 2, M.rowB + M.rowH / 2];
      const both = (mids[0] + mids[1]) / 2, top = both - M.rowB / 2 - M.rowH / 2;
      const br = el('span', 'bracket'); br.style.left = (longest + 3) + 'px'; br.style.width = (M.bracket / 2) + 'px'; br.style.top = mids[0] + 'px'; br.style.height = (mids[1] - mids[0]) + 'px';
      box.append(br);
      let x = longest + M.bracket;
      for (let j = 0; j < Math.ceil(master.length / 2); j++) {
        box.append(chevron(x + L / 2, both)); x += L;
        const ma = master[2 * j], mb = master[2 * j + 1];
        const mstep = stepOf(w, M.rowH);
        if (mb) {
          const ta = tile(ma, w, M.rowH, mstep); ta.style.left = x + 'px'; ta.style.top = top + 'px';
          const tb = tile(mb, w, M.rowH, mstep); tb.style.left = x + 'px'; tb.style.top = (top + M.rowB) + 'px';
          box.append(ta, chevron(x + w / 2, both, true), tb);
        } else { const ta = tile(ma, w, M.rowH, mstep); ta.style.left = x + 'px'; ta.style.top = (both - M.rowH / 2) + 'px'; box.append(ta); }
        x += w;
      }
      box.append(chevron(x + L / 2, both));
    }
  }

  CS.ready.then(() => {
    const all = () => document.querySelectorAll('div.strip');
    all().forEach(draw);
    // a strip hidden at first (when=) has no width yet: drawn again when the page's state changes it
    document.addEventListener('click', () => requestAnimationFrame(() => all().forEach(s => { if (s.offsetWidth && !s.childElementCount) draw(s); })));
  });
})();
