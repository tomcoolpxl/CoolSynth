/* CoolSynth prototyping kit, kit.js.
   One classic script, no dependencies, no build step, nothing fetched from outside its own folder tree. A page includes
     <script src="../../kit/facts.js"></script>
     <script src="../../kit/kit.js"></script>
   and writes the panel with cs-* elements. The kit reads the engine's and panel's facts (window.CS_FACTS from facts.js,
   or facts/*.json fetched beside it), draws every element at the panel's true size in the look chosen, lets the page
   declare its states and clicks in attributes, and lists every control for the lead with CS.describe().
   README.md beside this file explains it all.

   This file in order: start-up; the facts; looks and fonts; values; states and clicks; drawing; the elements (one class
   each, a comment on top); the checks; CS.describe(); CS itself. */
(() => {
  'use strict';

  const SCRIPT = document.currentScript;
  const KIT = new URL('.', SCRIPT ? SCRIPT.src : location.href);
  const PARAMS = new URLSearchParams(location.search);
  const SVGNS = 'http://www.w3.org/2000/svg';
  document.documentElement.classList.add('cs-loading');
  if (PARAMS.get('clean') === '1') document.documentElement.classList.add('cs-clean');
  {
    const css = document.createElement('link');
    css.rel = 'stylesheet';
    css.href = new URL('kit.css', KIT).href;
    document.head.appendChild(css);
  }

  /* ============================================================================================ the facts */

  const F = { settings: null, modules: null, looks: null, parts: null };
  const IX = { setting: new Map(), type: new Map(), extras: new Map(), part: new Map() };
  const problems = [];
  /* A problem shows on the page (a red ring on the element, a list under the panel) and in CS.describe(). */
  function problem(el, text, soft = false) {
    if (problems.some(p => p.el === el && p.text === text)) return;
    problems.push({ el, text, soft });
    if (el && el.classList && !soft) { el.classList.add('cs-unbound'); el.title = (el.title ? el.title + '\n' : '') + text; }
  }

  async function loadFacts() {
    const names = ['settings', 'modules', 'looks', 'parts'];
    if (!window.CS_FACTS) {
      const base = new URL('../facts/', KIT);
      const got = await Promise.all(names.map(n => fetch(new URL(n + '.json', base)).then(r => r.ok ? r.json() : null).catch(() => null)));
      if (got.every(g => g === null)) await loadScript(new URL('facts.js', KIT).href);
      else names.forEach((n, i) => { F[n] = got[i]; });
    }
    if (window.CS_FACTS) names.forEach(n => { if (!F[n]) F[n] = window.CS_FACTS[n] || null; });
    names.forEach(n => { if (!F[n]) problem(null, `the facts' ${n} could not be read: include kit/facts.js before kit.js`); });
    for (const s of (F.settings && F.settings.settings) || []) IX.setting.set(s.id, s);
    for (const [kind, group] of Object.entries((F.modules && F.modules.slotKinds) || {}))
      for (const t of group.types || []) {
        const entry = Object.assign({ kind }, t);
        const shown = t.shownNames ? Object.values(t.shownNames) : [];
        for (const key of [t.type, t.shownName, ...shown].filter(Boolean)) {
          const k = String(key).toLowerCase();
          if (!IX.type.has(kind + ':' + k)) IX.type.set(kind + ':' + k, entry);
          if (!IX.type.has('*:' + k)) IX.type.set('*:' + k, entry);
        }
      }
    for (const x of (F.modules && F.modules.sourceExtras) || []) IX.extras.set(String(x.name).toLowerCase(), x);
    for (const p of (F.parts && F.parts.parts) || []) if (!IX.part.has(p.name)) IX.part.set(p.name, p);
  }
  const loadScript = src => new Promise(done => { const s = document.createElement('script'); s.src = src; s.onload = s.onerror = () => done(); document.head.appendChild(s); });

  function typeOf(name, kind) {
    if (!name) return null;
    const k = String(name).toLowerCase(), bare = k.replace(/[\s-]/g, '');
    return IX.type.get((kind || '*') + ':' + k) || (kind ? null : IX.type.get('*:' + k)) || IX.type.get((kind || '*') + ':' + bare) || null;
  }
  const typeNames = kind => { const g = F.modules && F.modules.slotKinds && F.modules.slotKinds[kind]; return g ? g.types.map(t => t.shownName || t.type) : []; };
  /* A measure by its looks.json name ("effectsRow::pitch"), the note in brackets left out. */
  function measure(name, dflt) {
    const all = (F.looks && F.looks.measures) || {};
    if (typeof all[name] === 'number') return all[name];
    const key = Object.keys(all).find(k => k.replace(/\s*\(.*\)$/, '') === name);
    return key && typeof all[key] === 'number' ? all[key] : dflt;
  }
  /* The words a knob letters: settings.json's name without its layer and place ("A Source 1 Level" is Level, "A Amp EG
     Attack" Attack, "Master Effect 2 Size" Size; the slot codes of before 0.30.0 too), then the panel's short form (modules.json "lettered"; Octave is Oct and Resonance Res, MainKnobs.cpp). */
  const LETTERED = { Octave: 'Oct', Resonance: 'Res' };
  function shownName(s, whole = false) {
    if (!s) return '';
    if (s.lettered && !whole) return s.lettered;
    let n = String(s.name || '');
    if (s.id && /^p[AB]\./.test(s.id)) n = n.replace(/^[AB] /, '');
    n = n.replace(/^(Source \d|Filter \d|Effect \d|Master Effect \d|Amp EG|EG|Env \d|Voice LFO \d|Layer LFO \d|Layer env|Step Seq|G\d|P\d|I\d|F\d|LFO \d|Global LFO \d|GEnv|Mod \d+|FX \d+) /, '');
    return whole ? n : LETTERED[n] || n;
  }

  /* A slot as the settings name it: "A.G1" or "pA.g1" is pA.g1, "M.F2" or "f2" is f2, "A.AMP" is pA.env1, "A.EG" pA.env2. */
  function slotPrefix(slot) {
    if (!slot) return '';
    const m = /^p?([AB])\.(\w+)$/i.exec(slot);
    if (m) {
      const code = m[2].toLowerCase();
      return `p${m[1].toUpperCase()}.${code === 'amp' || code === 'ampeg' ? 'env1' : code === 'eg' ? 'env2' : code}`;
    }
    const f = /^(?:M\.)?(F\d)$/i.exec(slot);
    return f ? f[1].toLowerCase() : slot;
  }
  /* The kind of slot a prefix holds: source, filter, effect, masterEffect, envelope, or the settings' group. */
  function slotKind(prefix) {
    const m = /^p[AB]\.([a-z]+)\d*$/.exec(prefix);
    if (m) return { g: 'source', p: 'filter', i: 'effect', env: 'envelope', lfo: 'lfo', glfo: 'layerLfo', genv: 'layerEnvelope' }[m[1]] || m[1];
    return /^f\d$/.test(prefix) ? 'masterEffect' : '';
  }

  /* The nearest names to a wrong one, for the errors. */
  function nearest(word, list, n = 3) {
    const w = String(word).toLowerCase();
    const dist = (a, b) => {
      const d = Array.from({ length: b.length + 1 }, (_, i) => i);
      for (let i = 1; i <= a.length; i++) {
        let prev = d[0]; d[0] = i;
        for (let j = 1; j <= b.length; j++) { const t = d[j]; d[j] = Math.min(d[j] + 1, d[j - 1] + 1, prev + (a[i - 1] === b[j - 1] ? 0 : 1)); prev = t; }
      }
      return d[b.length];
    };
    return [...new Set(list)].map(x => [x, dist(w, String(x).toLowerCase()) - (String(x).toLowerCase().includes(w) || w.includes(String(x).toLowerCase()) ? 4 : 0)])
      .sort((a, b) => a[1] - b[1]).slice(0, n).map(x => x[0]);
  }

  /* ============================================================================================ looks and fonts */

  const SYSTEM_FONTS = {
    label: '"Arial Narrow", "Roboto Condensed", "Segoe UI", Arial, sans-serif',
    body: '"Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif',
    mono: 'Consolas, "Cascadia Mono", Menlo, "DejaVu Sans Mono", monospace'
  };
  const ROLE_SYSTEM = { label: 'label', labelBold: 'label', stencil: 'label', title: 'body', body: 'body', mono: 'mono', monoBold: 'mono' };
  const kebab = s => String(s).replace(/::/g, '-').replace(/\(.*?\)/g, '').trim().replace(/([a-z0-9])([A-Z])/g, '$1-$2').replace(/[^a-zA-Z0-9-]+/g, '-').replace(/^-|-$/g, '').toLowerCase();

  /* Fonts in kit/fonts besides the app's, for a look to name: the designer's Inter (one variable file, every weight) and
     JetBrains Mono. They load only on a page whose look names them, so the app's pages load as before. */
  const MORE_FONTS = [
    { family: 'Inter', file: 'InterVariable.woff2', weight: '100 900' },
    { family: 'JetBrains Mono', file: 'JetBrainsMono-Regular.woff2', weight: '400' },
    { family: 'JetBrains Mono', file: 'JetBrainsMono-Medium.woff2', weight: '500' },
    { family: 'JetBrains Mono', file: 'JetBrainsMono-SemiBold.woff2', weight: '600' },
    { family: 'JetBrains Mono', file: 'JetBrainsMono-Bold.woff2', weight: '700' }
  ].map(d => Object.assign(d, { face: new FontFace('CS ' + d.family, `url("${new URL('fonts/' + d.file, KIT).href}")`, { weight: d.weight }) }));
  for (const d of MORE_FONTS) document.fonts.add(d.face); // known from the start: a look switched to later loads them on use
  async function loadLookFonts(look) { // the faces a look names, loaded before the panel is drawn
    const said = JSON.stringify(look || {});
    const wanted = MORE_FONTS.filter(d => said.includes('CS ' + d.family));
    const loaded = await Promise.all(wanted.map(d => d.face.load().then(() => true).catch(() => false)));
    if (loaded.some(x => !x)) problem(null, 'a font the look names could not be loaded from kit/fonts: its words are drawn in system fonts', true);
  }

  /* The fonts: looks.json's roles, each a family, a weight and a file in kit/fonts; a system font stack where a file fails.
     A role whose family MORE_FONTS has (Inter, JetBrains Mono: every weight in one WOFF2 file) takes that face, so its
     TTF is not fetched as well; the faces alone are known but load only when a look names one. */
  async function loadFonts() {
    const roles = (F.looks && F.looks.fonts) || {};
    const faces = new Map();
    const more = new Set(MORE_FONTS.map(d => d.family)), named = new Set();
    for (const d of Object.values(roles)) {
      const file = String(d.file || '').split(/[\\/]/).pop();
      const key = d.family + '|' + d.weight;
      if (file && !more.has(d.family) && !faces.has(key)) faces.set(key, new FontFace('CS ' + d.family, `url("${new URL('fonts/' + file, KIT).href}")`, { weight: String(d.weight || 400) }));
      // each face also alone, under its family and style ("CS Archivo Medium"): a look may name one face, and the browser thickens it for a heavier weight
      const alone = d.family + ' ' + (d.style || d.weight);
      if (file && !named.has(alone)) { named.add(alone); document.fonts.add(new FontFace('CS ' + alone, `url("${new URL('fonts/' + file, KIT).href}")`, { weight: String(d.weight || 400) })); }
    }
    const loaded = await Promise.all([...faces.values()].map(f => f.load().then(x => { document.fonts.add(x); return true; }).catch(() => false)));
    if (loaded.some(x => !x)) problem(null, 'some fonts in kit/fonts could not be loaded: the words are drawn in system fonts and will not measure as the app\'s', true);
    const root = document.documentElement.style;
    for (const [role, d] of Object.entries(roles)) {
      root.setProperty('--cs-font-' + kebab(role), `"CS ${d.family}", ${SYSTEM_FONTS[ROLE_SYSTEM[role] || 'label']}`);
      root.setProperty('--cs-weight-' + kebab(role), String(d.weight || 400));
    }
  }

  /* How a knob is drawn: README, "knobStyle". Sizes are shares of the ring's outer radius (Draw.cpp, knobGeometry). */
  const KNOB_STYLE = {
    light: {
      ring: 0.88, cap: 0.7193, pointerFrom: 0.2193, pointerTo: 0.5315, pointerWidth: 0.125, sweep: 270, pinCircle: 0.8126,
      capFill: 'linear-gradient(135deg, #d0d0d0 0%, #eeeeee 50%, #ffffff 100%)',
      capShadow: 'inset .0244em .0244em .0183em #ffffff, inset -.0244em -.0244em .0366em rgba(110,110,110,.16), -.0366em -.0366em .122em rgba(112,112,112,.07), .0244em .0366em .0854em rgba(96,96,96,.14), .195em .244em .439em rgba(106,106,106,.34)',
      track: 'track', pointer: 'pointer', capImage: null
    },
    dark: {
      ring: 0.88, cap: 0.7193, pointerFrom: 0.2193, pointerTo: 0.5315, pointerWidth: 0.125, sweep: 270, pinCircle: 0.8126,
      capFill: 'linear-gradient(135deg, #4a5863 0%, #2b363f 45%, #1c242b 100%)',
      capShadow: 'inset .054em .081em .054em rgba(255,255,255,.30), inset -.054em -.081em .135em rgba(0,0,0,.45), 0 .027em .054em rgba(15,20,25,.40)',
      track: 'track', pointer: 'pointer', capImage: null
    }
  };

  /* The knob's cap drawn in its own SVG (28 December): the face is capFill as an SVG gradient, capShadow's inner shadows
     radial gradients over the face, its outer shadows radial gradients under the ring, so the ring meets the cap at the
     SVG's own smooth edge. (An HTML cap with the ring masked round it drew that edge stepped: a CSS gradient's hard stop
     has no anti-aliasing.) A capFill that is neither a colour nor a linear-gradient, and a capImage, keep the HTML cap. */
  const cssList = s => String(s || '').split(/,(?![^(]*\))/).map(x => x.trim()).filter(Boolean);
  // a box-shadow list as its parts in px (an em is the cap's radius, the cap's font-size)
  const capShadows = (list, em) => cssList(list).filter(one => one !== 'none').map(one => {
    const colour = (one.match(/rgba?\([^)]*\)|hsla?\([^)]*\)|#[0-9a-f]{3,8}\b|\b[a-z]+\b(?<!inset)/i) || ['#000'])[0];
    const n = [...one.replace(colour, '').matchAll(/(-?[\d.]+)(px|em)?/g)].map(m => parseFloat(m[1]) * (m[2] === 'em' ? em : 1));
    return { inset: /\binset\b/.test(one), dx: n[0] || 0, dy: n[1] || 0, blur: n[2] || 0, spread: n[3] || 0, colour };
  });
  // a linear-gradient as its angle (CSS's: 0 up, clockwise) and stops; null for any other gradient
  const CAP_SIDES = { 'to top': 0, 'to right': 90, 'to bottom': 180, 'to left': 270 };
  const capLinear = fill => {
    const m = /^linear-gradient\(\s*(?:([-\d.]+)deg|(to (?:top|right|bottom|left)))\s*,(.*)\)$/i.exec(String(fill || '').trim());
    if (!m) return null;
    const stops = cssList(m[3]).map(s => { const p = /\s([-\d.]+)%$/.exec(s); return { colour: p ? s.slice(0, p.index).trim() : s, at: p ? parseFloat(p[1]) / 100 : null }; });
    stops.forEach((s, i) => { if (s.at === null) s.at = stops.length > 1 ? i / (stops.length - 1) : 0; });
    return { angle: m[1] !== undefined ? parseFloat(m[1]) : CAP_SIDES[m[2].toLowerCase()], stops };
  };
  // the share a Gaussian blur leaves covered t standard deviations outside a straight edge: 1/2 erfc(t / sqrt 2)
  // (Abramowitz and Stegun 7.1.26, to 1.5e-7)
  const gaussEdge = t => {
    const z = Math.abs(t) / Math.SQRT2, k = 1 / (1 + 0.3275911 * z);
    const erf = 1 - k * (0.254829592 + k * (-0.284496736 + k * (1.421413741 + k * (-1.453152027 + k * 1.061405429)))) * Math.exp(-z * z);
    return t >= 0 ? (1 - erf) / 2 : (1 + erf) / 2;
  };
  let capIds = 0;
  /* The cap of radius r round (c, c) into the knob's SVG g, round its ring (a g): defs and the outer shadows before it,
     the face after it. False where the fill is not one an SVG draws (the HTML cap then). */
  function capInSvg(g, ring, ks, c, r) {
    const fill = ks.capFill || '#eeeeee', lin = capLinear(fill);
    if (!lin && /\(/.test(fill.replace(/^(rgba?|hsla?)\([^)]*\)$/i, ''))) return false;
    const id = 'cs-cap-' + (++capIds), defs = sv('defs');
    const all = capShadows(ks.capShadow, r), outer = all.filter(s => !s.inset), inner = all.filter(s => s.inset);
    // a shadow as a radial gradient round its offset centre: outer, its colour fading out from the cap's edge; inner,
    // clear inside the edge and its colour outside it. The blur is CSS's, a Gaussian of half the blur radius, as nine
    // stops across one and a half blur radii either side of the edge. Each clear stop is the shadow's own colour at no
    // opacity (SVG blends stops unpremultiplied: transparent black would darken the ramp).
    const shade = (s, i, inset) => {
      const edge = r + (inset ? -s.spread : s.spread), reach = 1.5 * s.blur, b = Math.max(0.01, edge + reach);
      const gr = sv('radialGradient', { id: `${id}-s${i}`, gradientUnits: 'userSpaceOnUse', cx: c + s.dx, cy: c + s.dy, r: b });
      const steps = s.blur > 0 ? 8 : 1;
      for (let k = 0; k <= steps; k++) {
        const x = steps > 1 ? edge - reach + 2 * reach * k / steps : edge, cover = steps > 1 ? gaussEdge((x - edge) / (s.blur / 2)) : k ? 0 : 1;
        if (x < 0) continue;
        gr.append(sv('stop', { offset: Math.min(1, x / b), 'stop-color': s.colour, 'stop-opacity': (inset ? 1 - cover : cover).toFixed(4) }));
      }
      defs.append(gr);
      return inset ? sv('circle', { cx: c, cy: c, r, fill: `url(#${id}-s${i})` }) : sv('circle', { cx: c + s.dx, cy: c + s.dy, r: b, fill: `url(#${id}-s${i})` });
    };
    // CSS paints a shadow list's first on top: drawn last here
    const under = sv('g', { class: 'cs-cap-shadow' }), face = sv('g', { class: 'cs-cap-face' });
    outer.map((s, i) => shade(s, i, false)).reverse().forEach(e => under.append(e));
    let paint = fill;
    if (lin) {
      // the gradient line through the middle along the angle, as long as CSS makes it for a square box
      const t = lin.angle * Math.PI / 180, sx = Math.sin(t), sy = -Math.cos(t), half = (Math.abs(sx) + Math.abs(sy)) * r;
      const gr = sv('linearGradient', { id: id + '-f', gradientUnits: 'userSpaceOnUse', x1: c - sx * half, y1: c - sy * half, x2: c + sx * half, y2: c + sy * half });
      for (const s of lin.stops) gr.append(sv('stop', { offset: s.at, 'stop-color': s.colour }));
      defs.append(gr);
      paint = `url(#${id}-f)`;
    }
    face.append(sv('circle', { cx: c, cy: c, r, fill: paint }));
    inner.map((s, i) => shade(s, outer.length + i, true)).reverse().forEach(e => face.append(e));
    g.append(defs, under, ring, face);
    return true;
  }

  /* The measures looks.json names, as the kit's CSS calls them. */
  const MEASURE_VARS = {
    'effectsRow::base': 'card-base', 'effectsRow::pitch': 'card-pitch', 'effectsRow::gap': 'gap', 'effectsRow::slimWidth': 'card-folded',
    'effectsRow::tabWidth': 'card-side', 'designHeights::lane': 'lane-height', 'designHeights::modulationLane': 'lane-modulation-height',
    'HintLine::height': 'hint-height', 'KeysRow::height': 'keys-height', 'kit::screenCorner': 'screen-radius',
    'closedLid::laneHeight': 'closed-lane-height', 'closedLid::gap': 'gap', 'closedLid::arpWidth': 'arp-width', 'closedLid::arpOffWidth': 'arp-off-width',
    'closedLid::voicesWidth': 'voices-width', 'closedLid::labelWidth': 'lane-label', 'closedLid::pad': 'lane-pad'
  };

  /* Looks a page registers itself (a look .js file: CS_LOOKS["name"] = {...} or CS.look("name", {...})). */
  window.CS_LOOKS = window.CS_LOOKS || {};
  const lookCache = new Map();
  async function lookOf(spec) {
    spec = spec || 'ice';
    if (lookCache.has(spec)) return lookCache.get(spec);
    let look = null, base = new URL(location.href);
    const builtIn = F.looks && F.looks.looks;
    if (window.CS_LOOKS[spec]) look = window.CS_LOOKS[spec];
    else if (builtIn && builtIn[spec]) look = builtIn[spec];
    else if (spec.startsWith('#')) { const el = document.querySelector(spec); try { look = el ? JSON.parse(el.textContent) : null; } catch (e) { look = null; } }
    else if (/\.json$/i.test(spec)) { const url = new URL(spec, location.href); look = await fetch(url).then(r => r.ok ? r.json() : null).catch(() => null); base = new URL('.', url); }
    if (look && look.base) base = new URL(look.base, base);
    if (look && look.extends) {
      const parent = (await lookOf(look.extends)).look;
      look = merge(parent, look);
    }
    if (!look) {
      const known = Object.keys(window.CS_LOOKS).concat(Object.keys(builtIn || {}));
      problem(null, `the look "${spec}" could not be read; Ice is drawn instead. Known looks: ${known.join(', ')}. On a page opened from disk a look must be a .js file that sets CS_LOOKS["name"]; a .json look needs a server.`);
      look = (builtIn && builtIn.ice) || { colours: {} };
    }
    if (builtIn && Object.values(builtIn).includes(look)) look = appLook(look);
    const out = { look, base, name: spec };
    lookCache.set(spec, out);
    return out;
  }
  /* looks.json's app looks in the kit's look format: their sectionColours name the app's colours (source, filter, effect,
     amp, envelope, lfo, and the lanes' grounds); the app draws an envelope card's arcs in the envelope colour (the
     designer's boards, D567: the amp colour is Ice's card plate, so its arcs did not show), its pictures in the amp
     colour, the envelope lanes' tags in laneEnvelopeHue, and the modulation lane's tag in laneModulationHue with LFO arcs. */
  function appLook(look) {
    const c = look.colours || {}, sc = look.sectionColours || {}, lanes = sc.lanes || {};
    const out = Object.assign({}, look, { sectionColours: {
      source: { tag: sc.source, arc: sc.source, ground: lanes.sources },
      filter: { tag: sc.filter, arc: sc.filter, ground: lanes.filters },
      effect: { tag: sc.effect, arc: sc.effect, ground: lanes.effects },
      envelope: { tag: c.laneEnvelopeHue || sc.envelope, arc: sc.envelope || sc.amp, well: sc.amp, ground: lanes.amp },
      amp: { tag: sc.amp, arc: sc.amp, ground: lanes.amp },
      modulation: { tag: c.laneModulationHue || sc.lfo, arc: sc.lfo, well: sc.lfo, ground: lanes.modulation }
    } });
    return out;
  }
  const merge = (a, b) => {
    const o = Object.assign({}, a);
    for (const [k, v] of Object.entries(b)) o[k] = v && typeof v === 'object' && !Array.isArray(v) && a[k] && typeof a[k] === 'object' ? merge(a[k], v) : v;
    return o;
  };
  const lum = hex => { const m = /^#?([0-9a-f]{6})/i.exec(hex || ''); if (!m) return 0.5; const n = parseInt(m[1], 16); return (0.2126 * (n >> 16) + 0.7152 * ((n >> 8) & 255) + 0.0722 * (n & 255)) / 255; };

  /* The sections and what each takes in the app's looks when a look's sectionColours names none: a tag colour (the lane's
     name strip) and an arc colour (its knobs' value arcs). The plain sections' arcs are a look's plainArc where it names
     one: a colour of no section that stands out from both the knob's dark track and a pale plate (Ice: its value band
     colour; its ink is as dark as the track and its amp colour is the card plate's own). */
  const SECTIONS = {
    source: { tag: 'var(--cs-source)', arc: 'var(--cs-source)', well: 'var(--cs-glass-source, var(--cs-source))', ground: 'lane-sources' },
    filter: { tag: 'var(--cs-filter)', arc: 'var(--cs-filter)', well: 'var(--cs-glass-filter, var(--cs-filter))', ground: 'lane-filters' },
    effect: { tag: 'var(--cs-effect)', arc: 'var(--cs-effect)', well: 'var(--cs-glass-effect, var(--cs-effect))', ground: 'lane-effects' },
    envelope: { tag: 'var(--cs-lane-envelope-hue)', arc: 'var(--cs-amp)', well: 'var(--cs-glass-amp, var(--cs-amp))', ground: 'lane-amp' },
    amp: { tag: 'var(--cs-amp)', arc: 'var(--cs-amp)', well: 'var(--cs-glass-amp, var(--cs-amp))', ground: 'lane-amp' },
    modulation: { tag: 'var(--cs-lane-modulation-hue)', arc: 'var(--cs-lane-modulation-hue)', well: 'var(--cs-lane-modulation-hue)', ground: 'lane-modulation' },
    // the Arp and the Chord keep the light blue (the app's colour arp, 0.29.0), now that the Mods are yellow
    arp: { tag: 'var(--cs-arp, #7fd4ff)', arc: 'var(--cs-arp, #7fd4ff)', well: 'var(--cs-arp, #7fd4ff)', ground: 'strip' },
    chord: { tag: 'var(--cs-arp, #7fd4ff)', arc: 'var(--cs-arp, #7fd4ff)', well: 'var(--cs-arp, #7fd4ff)', ground: 'strip' },
    // the step sequencer, Chaos and Drift: the lime seqHue on a dark well, seqOnPlate on a pale card (Ice's darker green)
    seq: { tag: 'var(--cs-seq-hue)', arc: 'var(--cs-seq-on-plate, var(--cs-seq-hue))', well: 'var(--cs-seq-hue)', ground: 'lane-modulation' },
    voices: { tag: 'var(--cs-lane-plain-strip)', arc: 'var(--cs-plain-arc, var(--cs-amp))', well: 'var(--cs-amp)', ground: 'strip', plain: true },
    always: { tag: 'var(--cs-lane-plain-strip)', arc: 'var(--cs-plain-arc, var(--cs-amp))', well: 'var(--cs-amp)', ground: 'strip', plain: true },
    pinned: { tag: 'var(--cs-lane-plain-strip)', arc: 'var(--cs-plain-arc, var(--cs-ink))', well: 'var(--cs-well-ink)', ground: 'strip', plain: true },
    sounds: { tag: 'var(--cs-lane-plain-strip)', arc: 'var(--cs-plain-arc, var(--cs-ink))', well: 'var(--cs-well-ink)', ground: 'strip', plain: true }
  };
  const SECTION_ALIAS = { sources: 'source', filters: 'filter', effects: 'effect', master: 'effect', masterEffect: 'effect', envelopes: 'envelope',
    env: 'envelope', ampenv: 'envelope', filterenv: 'envelope', lfo: 'modulation', mod: 'modulation', layerLfo: 'modulation', layerEnvelope: 'modulation',
    sequencer: 'seq', stepSequencer: 'seq', chaos: 'seq', drift: 'seq' };
  const sectionName = s => SECTION_ALIAS[s] || s;
  const tagOf = s => `var(--cs-tag-${sectionName(s)})`;
  const arcOf = s => `var(--cs-arc-${sectionName(s)})`;
  const wellOf = s => `var(--cs-well-${sectionName(s)})`;
  /* A colour attribute: a section's name, a look colour's name or a CSS colour. */
  function colourCss(v, use = 'arc') {
    if (!v) return null;
    if (/^(#|rgb|hsl|var\(|color-mix)/.test(v)) return v;
    const s = sectionName(v);
    if (SECTIONS[s]) return use === 'tag' ? tagOf(s) : use === 'well' ? wellOf(s) : arcOf(s);
    return `var(--cs-${kebab(v)})`;
  }

  /* Sets a look on a panel: every colour, style and measure as a --cs- property, the section colours, the images (drawn at
     their own size, tiled, never scaled) and the knob style. */
  function applyLook(panel, { look, base, name }) {
    const st = panel.style;
    const colours = look.colours || {};
    const values = look.values || {};
    for (const [k, v] of Object.entries(colours)) st.setProperty('--cs-' + kebab(k), v);
    const light = look.light !== undefined ? !!look.light : values.light !== undefined ? !!values.light : lum(colours.panel || '#cccccc') > 0.45;
    panel.toggleAttribute('light', light);
    // what the app's two looks draw differently and their colours alone do not say (WP29, WP37); a look's styles win
    const derived = {
      cardShadow: light ? '0 1px 2px rgba(31,42,49,.3), inset 0 1px 0 rgba(255,255,255,.55)' : 'none',
      floatShadow: light ? '0 8px 24px rgba(13,17,20,.45)' : '0 8px 24px rgba(0,0,0,.6)',
      screenFill: light ? 'linear-gradient(150deg, #3a4650 0%, #141b20 48%, #07090b 100%)' : 'linear-gradient(150deg, #262b33 0%, #0e1013 55%, #08090b 100%)',
      lanePlainStrip: light ? (colours.plate || '#dce5ea') : 'transparent',
      stripMode: light ? 'fill' : 'words', idleOpacity: 0.4, offOpacity: 0.4
    };
    const styles = Object.assign(derived, look.styles || {});
    for (const [k, v] of Object.entries(styles)) st.setProperty('--cs-' + kebab(k), String(v));
    panel.setAttribute('strip-mode', styles.stripMode);
    panel.toggleAttribute('idle-whole', !!styles.idleWhole);
    // pinTag "hue": the pins' tags lettered in their section's colour; chipRing "hue": a chosen chain chip ringed in its own colour;
    // addEdgeLine "hair": the add slots' dashed outlines half a pixel thin
    for (const [k, attr] of [['pinTag', 'pin-tag'], ['chipRing', 'chip-ring'], ['addEdgeLine', 'add-edge']]) if (styles[k]) panel.setAttribute(attr, styles[k]); else panel.removeAttribute(attr);
    // sections: the app's colours unless the look names its own; a string is the tag's and the arc's colour, an object
    // may give tag, arc, well (on a dark well), ground (the lane's fill) and image (the lane's picture)
    const given = look.sectionColours || {};
    for (const [s, d] of Object.entries(SECTIONS)) {
      const g = given[s] || given[Object.keys(SECTION_ALIAS).find(a => SECTION_ALIAS[a] === s && given[a]) || ''];
      const o = typeof g === 'string' ? { tag: g, arc: g, well: g } : (g || {});
      st.setProperty('--cs-tag-' + s, o.tag || d.tag);
      st.setProperty('--cs-arc-' + s, o.arc || o.tag || d.arc);
      st.setProperty('--cs-well-' + s, o.well || o.arc || o.tag || d.well);
      st.setProperty('--cs-ground-' + s, o.ground || `var(--cs-${d.ground}, var(--cs-strip))`);
      if (o.image) st.setProperty('--cs-img-lane-' + s, `url("${new URL(o.image, base).href}")`);
    }
    const measures = Object.assign({}, (F.looks && F.looks.measures) || {}, look.measures || {});
    for (const [k, v] of Object.entries(measures)) {
      if (typeof v !== 'number') continue;
      const key = k.replace(/\s*\(.*\)$/, '');
      st.setProperty('--cs-m-' + kebab(key), v + 'px');
      if (MEASURE_VARS[key]) st.setProperty('--cs-' + MEASURE_VARS[key], v + 'px');
      else if (!key.includes('::')) st.setProperty('--cs-' + kebab(key), v + 'px');
    }
    for (const [k, v] of Object.entries(look.images || {})) st.setProperty('--cs-img-' + kebab(k), `url("${new URL(v, base).href}")`);
    const ks = Object.assign({}, KNOB_STYLE[light ? 'light' : 'dark'], look.knobStyle || {});
    st.setProperty('--cs-cap-fill', ks.capFill);
    st.setProperty('--cs-cap-shadow', ks.capShadow);
    if (ks.capImage) st.setProperty('--cs-img-cap', `url("${new URL(ks.capImage, base).href}")`);
    panel._knobStyle = ks;
    panel._look = look; panel._lookBase = base;
    if (!panel.getAttribute('look')) panel.setAttribute('look', name);
  }

  /* ============================================================================================ values */

  /* A value as the panel letters it, by its setting's unit (facts' unitNotes: % stored 0 to 1, Hz to kHz and ms to s from 1000). */
  function formatValue(s, v) {
    if (v === null || v === undefined || v === '') return '';
    if (s && s.choices && s.choices.length) {
      if (typeof v === 'string' && isNaN(Number(v))) return v;
      const i = Math.round(Number(v) - (Number(s.min) || 0));
      return s.choices[Math.max(0, Math.min(s.choices.length - 1, i))];
    }
    if (typeof v === 'string' && isNaN(Number(v))) return v;
    const x = Number(v);
    const unit = s ? String(s.unit || '').trim() : '';
    if (s && /bool|switch|toggle/i.test(String(s.kind || ''))) return x >= 0.5 ? 'On' : 'Off';
    if (s && s.shown && s.shown.length === 2 && /dB/.test(s.shown[0] + s.shown[1])) return gainText(s, x);
    switch (unit) {
      case 'Hz': return x >= 1000 ? (x / 1000).toFixed(2) + ' kHz' : x >= 100 ? x.toFixed(0) + ' Hz' : x >= 10 ? x.toFixed(1) + ' Hz' : x.toFixed(2) + ' Hz';
      case 'ms': return x >= 1000 ? (x / 1000).toFixed(2) + ' s' : x >= 100 ? x.toFixed(0) + ' ms' : x.toFixed(1) + ' ms';
      case 's': return x < 1 ? (x * 1000).toFixed(0) + ' ms' : x.toFixed(1) + ' s';
      case 'dB': return x.toFixed(1) + ' dB';
      case '%': return (Math.abs(x) <= 1.0001 && (s.max === undefined || Number(s.max) <= 1.0001) ? x * 100 : x).toFixed(0) + ' %';
      case 'ct': return x.toFixed(1) + ' ct';
      case '°': return x.toFixed(0) + '°';
      case 'st': return x.toFixed(0) + ' st';
      case 'oct': return x.toFixed(0) + ' oct';
      case 'BPM': return x.toFixed(1) + ' BPM';
      default: {
        const whole = s && (s.kind === 'int' || (s.kind === undefined && (!s.skew || s.skew === 'linear') && !s.slot && Number.isInteger(x) && Number.isInteger(Number(s.min)) && Number.isInteger(Number(s.max))));
        const t = whole ? Math.round(x).toFixed(0) : Math.abs(x) >= 100 ? x.toFixed(0) : Math.abs(x) >= 10 ? x.toFixed(1) : x.toFixed(2);
        return unit === '°' ? t + unit : unit ? `${t} ${unit}` : t;
      }
    }
  }
  /* A fader's 0 to 1 as dB: the shown texts at min and max ("-inf dB", "+12.0 dB"), JUCE's gain law between. A setting
     stored in dB itself (a layer's Layer Volume, -60 to +6 dB, its bottom "off") letters its own number as the synth
     does (PartParameters.cpp): "off" at the bottom, else "0.0 dB", "-3.0 dB", "6.0 dB". */
  function gainText(s, x) {
    if (Number(s.min) < 0) return x <= Number(s.min) ? s.shown[0] : (Math.abs(x) < 0.05 ? 0 : x).toFixed(1) + ' dB';
    if (x <= 0) return s.shown[0];
    const top = parseFloat(s.shown[1]);
    const db = 20 * Math.log10(x) + (isNaN(top) ? 0 : top);
    return (db > 0.05 ? '+' : '') + db.toFixed(1) + ' dB';
  }
  /* A value's place on its knob, 0 to 1, by modules.json's skew: "linear", "squared" (the value runs as the place
     squared), "logarithmic" (equal ratios to equal steps); a number is JUCE's skew factor (place = share ^ skew). */
  const skewOf = s => s.skew === 'squared' ? 0.5 : s.skew === 'logarithmic' ? 'log' : Number(s.skew) > 0 ? Number(s.skew) : 1;
  function normOf(s, v) {
    if (!s) return Math.max(0, Math.min(1, Number(v) || 0));
    if (s.choices && s.choices.length) {
      const i = typeof v === 'string' && isNaN(Number(v)) ? s.choices.indexOf(v) : Number(v) - (Number(s.min) || 0);
      return s.choices.length > 1 ? Math.max(0, Math.min(1, i / (s.choices.length - 1))) : 0;
    }
    const min = Number(s.min), max = Number(s.max), x = Number(v), skew = skewOf(s);
    if (!(max > min) || isNaN(x)) return 0;
    if (skew === 'log' && min > 0) return Math.max(0, Math.min(1, Math.log(x / min) / Math.log(max / min)));
    const share = Math.max(0, Math.min(1, (x - min) / (max - min)));
    return Math.pow(share, skew === 'log' ? 1 : skew);
  }
  function valueOfNorm(s, n) {
    if (!s) return n;
    if (s.choices && s.choices.length) return s.choices[Math.round(n * (s.choices.length - 1))];
    const min = Number(s.min), max = Number(s.max), skew = skewOf(s), p = Math.max(0, Math.min(1, n));
    let v = skew === 'log' && min > 0 ? min * Math.pow(max / min, p) : min + (max - min) * Math.pow(p, 1 / (skew === 'log' ? 1 : skew));
    if (s.kind === 'int' || (s.kind === undefined && !s.unit && Number.isInteger(min) && Number.isInteger(max) && max - min <= 256)) v = Math.round(v);
    if (s.unit === 'st') v = Math.round(v);
    return v;
  }
  const isBipolar = s => !!s && !s.choices && Number(s.min) < 0 && Math.abs(Number(s.min) + Number(s.max)) < 1e-6;
  /* "120 ms", "1.20 s", "80 %", "3.20 kHz" back to a number in ms, %, Hz (for the pictures drawn from values). */
  function plain(text) {
    const m = /(-?[\d.]+)\s*(k?Hz|ms|s|%|dB|ct)?/.exec(String(text || ''));
    if (!m) return NaN;
    const x = parseFloat(m[1]);
    return m[2] === 's' ? x * 1000 : m[2] === 'kHz' ? x * 1000 : x;
  }

  /* ============================================================================================ states and clicks */

  const PANEL_OWN = new Set(['look', 'class', 'style', 'id', 'light', 'title', 'part', 'strip-mode', 'idle-whole', 'pin-tag', 'chip-ring', 'add-edge']);
  const panelOf = el => (el && el.closest && el.closest('cs-panel')) || document.querySelector('cs-panel');
  const stateOf = panel => { const o = {}; for (const a of panel.attributes) if (!PANEL_OWN.has(a.name)) o[a.name] = a.value; return o; };
  const pairs = text => String(text || '').trim().split(/\s+/).filter(Boolean).map(p => { const i = p.indexOf(':'); return i < 0 ? [p, null] : [p.slice(0, i), p.slice(i + 1)]; });

  /* "lid:open layer:A|B arp:!on": true while every pair holds on the panel; "arp:off or euclid:off" while either side
     does (0.29.0: the arp's loops are idle unless Arp and Euclid are both on). */
  function holds(panel, text) {
    return String(text || '').split(/\s+or\s+/).some(side => pairs(side).every(([k, v]) => {
      const now = panel.getAttribute(k);
      if (v === null) return now !== null && now !== 'off' && now !== 'false';
      if (v.startsWith('!')) return !v.slice(1).split('|').includes(now ?? '');
      return v.split('|').includes(now ?? '');
    }));
  }
  function setState(panel, key, value) {
    if (!panel) return;
    if (key === 'look') { if (panel.getAttribute('look') !== value) { panel.setAttribute('look', value); relook(panel, value); } return; }
    if (!PANEL_OWN.has(key)) panel.setAttribute(key, value);
  }
  /* look is a state too: toggles="look:mine-light|mine-dark" or a pair switch with state="look" draws the panel in another look. */
  async function relook(panel, name) {
    const got = await lookOf(name);
    for (const prop of [...panel.style]) if (prop.startsWith('--cs-')) panel.style.removeProperty(prop);
    applyLook(panel, got);
    for (const el of panel.querySelectorAll('*')) if (el._built && el.render && !(el.tagName === 'CS-CHAIN')) el.render();
    for (const el of panel.querySelectorAll('cs-chain')) el.render();
    refreshState(panel);
  }
  /* A measure of the panel's look (its "measures"), else the facts' measure of that name, else dflt. */
  function lookMeasure(el, name, dflt) {
    const p = el && (el.tagName === 'CS-PANEL' ? el : panelOf(el));
    const m = p && p._look && p._look.measures;
    return m && typeof m[name] === 'number' ? m[name] : measure(name, dflt);
  }
  /* After a change: shows what holds and hides what does not; tabs and switches that set a state show whether it holds. */
  function refreshState(panel) {
    for (const el of panel.querySelectorAll('[when]')) el.hidden = !holds(panel, el.getAttribute('when'));
    for (const el of panel.querySelectorAll('cs-tab[sets], cs-button[sets][follows], cs-chip[sets]')) el.toggleAttribute('chosen', holds(panel, el.getAttribute('sets')));
    // follows="controls:on": a button chosen while that state holds (the view switch's four buttons)
    for (const el of panel.querySelectorAll('[follows]')) if (el.getAttribute('follows')) el.toggleAttribute('chosen', holds(panel, el.getAttribute('follows')));
    for (const el of panel.querySelectorAll('[idle-when]')) {
      if (el._idleWhy === undefined) el._idleWhy = el.getAttribute('idle') || `idle while ${el.getAttribute('idle-when')}`;
      if (holds(panel, el.getAttribute('idle-when'))) el.setAttribute('idle', el._idleWhy); else el.removeAttribute('idle');
    }
    for (const el of panel.querySelectorAll('cs-hint')) if (el._built) el.render();
    for (const el of panel.querySelectorAll('cs-switch[sets]')) { el.toggleAttribute('on', holds(panel, el.getAttribute('sets'))); el.render(); }
    for (const el of panel.querySelectorAll('cs-switch[state]')) el.render();
    for (const el of panel.querySelectorAll('cs-lane')) el.render();
    for (const el of panel.querySelectorAll('cs-card[size="all"]')) el.place();
    if (started) describeIfAsked();
  }

  function closeFloating(keep) {
    for (const m of document.querySelectorAll('cs-menu[open]')) if (!(keep && (m.contains(keep) || m === keep))) m.removeAttribute('open');
    for (const c of document.querySelectorAll('cs-card[size="all"]')) if (!(keep && c.contains(keep))) c.size = c._before || 'normal';
  }

  /* The click actions any element can carry: toggles, sets, shows, hides, grows, shrinks. */
  function act(el) {
    const panel = panelOf(el);
    if (el.hasAttribute('toggles'))
      for (const [k, v] of pairs(el.getAttribute('toggles'))) {
        const values = v ? v.split('|') : k === 'lid' ? ['closed', 'open'] : ['off', 'on'];
        setState(panel, k, values[(values.indexOf(panel.getAttribute(k)) + 1) % values.length]);
      }
    if (el.hasAttribute('sets')) for (const [k, v] of pairs(el.getAttribute('sets'))) setState(panel, k, v ?? 'on');
    for (const attr of ['shows', 'hides']) {
      if (!el.hasAttribute(attr)) continue;
      for (const sel of el.getAttribute(attr).split(/\s*,\s*/)) {
        const t = sel ? document.querySelector(sel) : null;
        if (!t) { problem(el, `${attr}="${sel}": no element on the page matches it`); showProblems(); continue; }
        if (t.tagName === 'CS-MENU') { if (attr === 'hides' || t.hasAttribute('open')) t.removeAttribute('open'); else t.openAt(el); }
        else t.hidden = attr === 'hides' ? true : !t.hidden;
      }
    }
    for (const [attr, step] of [['grows', 1], ['shrinks', -1]]) {
      if (!el.hasAttribute(attr)) continue;
      const sel = el.getAttribute(attr);
      const t = sel ? document.querySelector(sel) : el.closest('cs-card');
      if (t && t.step) t.step(step); else problem(el, `${attr}="${sel}": no card matches it`);
    }
    if (panel) refreshState(panel);
  }
  const ACTS = '[toggles],[sets],[shows],[hides],[grows],[shrinks]';
  document.addEventListener('click', ev => {
    if (!started) return;
    const actor = ev.target.closest(ACTS);
    const opens = actor && actor.getAttribute('shows') ? document.querySelector(actor.getAttribute('shows')) : null;
    closeFloating(opens || ev.target);
    if (actor && !(actor.tagName === 'CS-SWITCH' && actor.getAttribute('variant'))) act(actor);
    const item = ev.target.closest('cs-menu cs-item');
    if (item && !item.hasAttribute('dim') && !item.hasAttribute('heading')) item.closest('cs-menu').removeAttribute('open');
  });
  document.addEventListener('keydown', ev => { if (ev.key === 'Escape') closeFloating(null); });

  /* The hint line says what is under the pointer, as the panel does. */
  document.addEventListener('pointerover', ev => {
    const panel = panelOf(ev.target);
    const hint = panel && panel.querySelector('cs-hint');
    if (!hint || !hint.say) return;
    const el = ev.target.closest('[hint], cs-knob, cs-fader, cs-readout, cs-switch, cs-button, cs-tab, cs-chip, cs-pin, cs-amount, cs-combine, cs-slider');
    hint.say(el ? hintOf(el) : '');
  });
  function hintOf(el) {
    if (el.hasAttribute('hint')) return el.getAttribute('hint');
    if (el.hintText) return el.hintText();
    const words = el.textContent.trim().replace(/\s+/g, ' ');
    return el.hasAttribute('new') ? `${words} · new: ${el.getAttribute('new')}` : words;
  }

  /* ============================================================================================ drawing */

  const h = (tag, attrs = {}, kids = []) => {
    const e = document.createElement(tag);
    e._kit = true; // made by the kit, not written by the page: its part names are the kit's own
    for (const [k, v] of Object.entries(attrs)) {
      if (v === null || v === undefined || v === false) continue;
      if (k === 'text') e.textContent = v; else if (k === 'html') e.innerHTML = v; else e.setAttribute(k, v === true ? '' : v);
    }
    for (const k of [].concat(kids)) if (k !== null && k !== undefined && k !== false) e.append(k);
    return e;
  };
  const sv = (tag, attrs = {}) => { const e = document.createElementNS(SVGNS, tag); for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v); return e; };
  const svgBox = (w, hh) => { const g = sv('svg', { width: w, height: hh, viewBox: `0 0 ${w} ${hh}` }); g.style.overflow = 'visible'; return g; };
  const num = (el, name, dflt) => { const v = el.getAttribute(name); return v === null || v === '' || isNaN(Number(v)) ? dflt : Number(v); };
  /* An element's box in the CSS pixels its own styles are written in (web page, 26 December). getBoundingClientRect()
     answers in the viewport's pixels, which a CSS zoom on the page (or on an ancestor) scales; a width or a place set as
     left/width px is in the element's own unzoomed pixels. Divided by the element's effective zoom (currentCSSZoom,
     1 where the browser has none) the two agree at any zoom. Every measure the kit turns into a style goes through it. */
  const boxOf = (el) => {
    const r = el.getBoundingClientRect(), z = el.currentCSSZoom || 1;
    return { left: r.left / z, top: r.top / z, right: r.right / z, bottom: r.bottom / z, width: r.width / z, height: r.height / z };
  };
  const pt = (c, r, f, sweep) => { const a = (-sweep / 2 + sweep * f) * Math.PI / 180; return [c + r * Math.sin(a), c - r * Math.cos(a)]; };
  function arc(c, r, f0, f1, sweep) {
    if (f1 < f0) [f0, f1] = [f1, f0];
    if (f1 - f0 < 0.0005) f1 = f0 + 0.0005;
    const [x0, y0] = pt(c, r, f0, sweep), [x1, y1] = pt(c, r, f1, sweep);
    return `M${x0.toFixed(2)} ${y0.toFixed(2)} A${r} ${r} 0 ${(f1 - f0) * sweep > 180 ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`;
  }

  /* The pictures: a still drawn from what the card holds (its Shape, its envelope's times, its cutoff). Each kind is a
     function of the box, the colour and the values by name. */
  const PICTURES = {};
  function picture(box, kind, colour, values = {}) {
    const w = Number(box.dataset.w) || box.clientWidth, hh = Number(box.dataset.h) || box.clientHeight;
    box.querySelectorAll('svg.cs-pic').forEach(e => e.remove());
    const g = svgBox(w, hh); g.classList.add('cs-pic'); g.style.position = 'absolute'; g.style.left = '0'; g.style.top = '0';
    box.append(g);
    const X = f => (6 + f * (w - 12)).toFixed(1), Y = f => (hh - 7 - f * (hh - 14)).toFixed(1);
    const P = {
      g, w, h: hh, X, Y, values, colour,
      line: (d, width = 2, op = 1, col = colour) => g.append(sv('path', { d, fill: 'none', 'stroke-width': width, 'stroke-linejoin': 'round', 'stroke-linecap': 'round', opacity: op, style: `stroke:${col}` })),
      area: (d, op = 0.22) => g.append(sv('path', { d, opacity: op, style: `fill:${colour}` })),
      fn: (f, n = 80) => 'M' + Array.from({ length: n + 1 }, (_, i) => X(i / n) + ' ' + Y(f(i / n))).join(' L'),
      under: d => d + ` L${X(1)} ${Y(-0.2)} L${X(0)} ${Y(-0.2)} Z`
    };
    (PICTURES[kind] || PICTURES.wave)(P);
  }
  const cycles = (n, f) => t => f((t * n) % 1);
  Object.assign(PICTURES, {
    wave(P) { // a source's cycle, from its Shape
      const s = String(P.values.Shape || P.values.Wave || 'Saw').toLowerCase();
      const n = Number(P.values.cycles) || 3;
      const f = /sine|sin\b/.test(s) ? cycles(n, p => 0.5 + 0.4 * Math.sin(p * 2 * Math.PI))
        : /square|pulse|pls/.test(s) ? cycles(n, p => p < 0.5 ? 0.9 : 0.1)
          : /tri/.test(s) ? cycles(n, p => 0.1 + 0.8 * (p < 0.5 ? p * 2 : 2 - p * 2))
            : /noise/.test(s) ? (t => 0.5 + 0.36 * Math.sin(t * 97) * Math.cos(t * 41)) : null;
      if (f) P.line(P.fn(f, 300));
      else P.line('M' + Array.from({ length: n }, (_, i) => `${P.X(i / n)} ${P.Y(0.1)} L${P.X((i + 1) / n)} ${P.Y(0.9)} L${P.X((i + 1) / n)} ${P.Y(0.1)}`).join(' L'));
    },
    noise(P) { P.line(P.fn(t => 0.5 + 0.36 * Math.sin(t * 97) * Math.cos(t * 41), 90), 1.2); },
    fm(P) { P.line(P.fn(t => 0.5 + 0.38 * Math.sin(t * 4 * Math.PI + 2.2 * Math.sin(t * 12 * Math.PI)), 200)); },
    wavetable(P) { P.line(P.fn(t => 0.5 + 0.3 * Math.sin(t * 4 * Math.PI) + 0.1 * Math.sin(t * 12 * Math.PI), 120)); },
    sample(P) { for (let i = 0; i < 36; i++) { const a = 0.42 * Math.exp(-i / 16) * (0.55 + 0.45 * Math.abs(Math.sin(i * 1.7))); P.line(`M${P.X(i / 36)} ${P.Y(0.5 - a)} L${P.X(i / 36)} ${P.Y(0.5 + a)}`, 1.4); } },
    lowpass(P) { // a filter's curve: flat, a bump at the cutoff, then down; Mode HP turns it
      const hp = /HP/i.test(P.values.Mode || '');
      const cut = Math.max(0.15, Math.min(0.85, Math.log10(Math.max(20, plain(P.values.Cutoff) || 1690) / 20) / 3));
      const res = Math.min(1, (plain(P.values.Res || P.values.Resonance) || 10) / 100);
      const lp = t => t < cut ? 0.6 + res * 0.25 * Math.exp(-Math.pow((t - cut) / 0.06, 2)) : Math.max(0, 0.6 + res * 0.25 * Math.exp(-Math.pow((t - cut) / 0.06, 2)) - Math.pow((t - cut) / (1 - cut), 0.7) * 0.9);
      const f = hp ? (t => lp(1 - t + 2 * cut - 1 < 0 ? 0 : Math.min(1, 2 * cut - t))) : lp;
      P.area(P.under(P.fn(f))); P.line(P.fn(f));
    },
    shaper(P) { P.line(P.fn(t => 0.5 + 0.45 * Math.tanh((t - 0.5) * 5))); },
    comb(P) { P.line(P.fn(t => 0.42 + 0.3 * Math.abs(Math.cos(t * 5 * Math.PI)), 120)); },
    crusher(P) { P.line(P.fn(t => Math.round((0.5 + 0.38 * Math.sin(t * 4 * Math.PI)) * 6) / 6, 240), 1.6); },
    env(P) { // an envelope from its own Attack, Decay, Sustain and Release
      const v = (k, d) => { const x = plain(P.values[k]); return isNaN(x) ? d : x; };
      const scale = t => Math.log10(1 + t / 4) / Math.log10(1 + 8000 / 4);
      const a = 0.02 + 0.3 * scale(v('Attack', 10)), d = 0.03 + 0.3 * scale(v('Decay', 300)), r = 0.05 + 0.35 * scale(v('Release', 300));
      const sus = Math.max(0, Math.min(1, v('Sustain', 70) / 100)) * 0.9;
      const hold = Math.max(0.08, 1 - a - d - r);
      const ease = (x0, y0, x1, y1) => Array.from({ length: 21 }, (_, i) => { const t = i / 20, e = 1 - Math.pow(1 - t, 3); return `${P.X(x0 + (x1 - x0) * t)} ${P.Y(y0 + (y1 - y0) * e)}`; }).join(' L');
      const s0 = a + d, s1 = Math.min(1 - r, s0 + hold);
      P.line(`M${P.X(0)} ${P.Y(0)} L${P.X(a)} ${P.Y(0.9)} L${ease(a, 0.9, s0, sus)} L${P.X(s1)} ${P.Y(sus)} L${ease(s1, sus, Math.min(1, s1 + r), 0)}`, 2);
    },
    lofi(P) { P.line(P.fn(t => 0.5 + 0.22 * Math.sin(t * 8 * Math.PI) * (0.6 + 0.4 * Math.sin(t * 9)), 160)); },
    reverb(P) { const f = t => 0.92 * Math.exp(-t * 3.2); P.area(P.under(P.fn(f)), 0.16); P.line(P.fn(f)); },
    delay(P) { [0, 0.25, 0.5, 0.75].forEach((t, i) => P.line(`M${P.X(0.06 + t)} ${P.Y(0)} L${P.X(0.06 + t)} ${P.Y(0.85 * Math.pow(0.62, i))}`, 2.4)); },
    chorus(P) { P.line(P.fn(t => 0.5 + 0.3 * Math.sin(t * 2 * Math.PI))); P.line(P.fn(t => 0.5 + 0.3 * Math.sin(t * 2 * Math.PI + 0.7)), 1, 0.5); },
    compressor(P) { P.line(`M${P.X(0)} ${P.Y(0)} L${P.X(0.55)} ${P.Y(0.55)} L${P.X(1)} ${P.Y(0.72)}`); P.line(`M${P.X(0)} ${P.Y(0)} L${P.X(1)} ${P.Y(1)}`, 1, 0.35); },
    eq(P) { P.line(P.fn(t => 0.45 + 0.2 * Math.exp(-Math.pow((t - 0.2) / 0.1, 2)) - 0.14 * Math.exp(-Math.pow((t - 0.75) / 0.12, 2)))); },
    pump(P) { P.line(P.fn(t => { const p = (t * 4) % 1; return 0.1 + 0.8 * (1 - Math.exp(-p * 6)); }, 240)); },
    // 0.33.0: Tremolo, the app's tile: a sine whose loudness swells and falls
    tremolo(P) { P.line(P.fn(t => 0.5 + 0.4 * (0.55 + 0.45 * Math.sin(t * 2 * Math.PI * 2)) * Math.sin(t * 2 * Math.PI * 12), 240)); },
    grain(P) { for (let i = 0; i < 10; i++) P.line(`M${P.X(i / 10 + 0.03)} ${P.Y(0.3 + (i % 3) * 0.18)} l5 0`, 3); },
    pitch(P) { P.line(P.fn(t => 0.5 + 0.25 * Math.sin(t * 4 * Math.PI))); P.line(P.fn(t => 0.5 + 0.25 * Math.sin(t * 8 * Math.PI), 160), 1, 0.55); },
    stutter(P) { P.line(P.fn(t => ((t * 5) % 1) < 0.5 ? 0.75 : 0.2, 400), 1.8); },
    lfo(P) { // an LFO's cycle from its Shape, its start marked
      const s = String(P.values.Shape || 'Sine').toLowerCase();
      const f = /saw/.test(s) ? (t => 0.1 + 0.8 * ((t * 2) % 1)) : /square/.test(s) ? (t => ((t * 2) % 1) < 0.5 ? 0.9 : 0.1) : /tri/.test(s) ? (t => { const p = (t * 2) % 1; return 0.1 + 0.8 * (p < 0.5 ? p * 2 : 2 - p * 2); }) : (t => 0.5 - 0.42 * Math.cos(t * 2 * 2 * Math.PI));
      P.line(P.fn(f, 200));
      if (P.values.dot !== 'none') P.g.append(sv('circle', { cx: P.X(0), cy: P.Y(f(0)), r: 3, style: `fill:var(--cs-well-ink);stroke:var(--cs-well);stroke-width:1` }));
    },
    flat(P) { P.line(`M${P.X(0)} ${P.Y(0.6)} L${P.X(1)} ${P.Y(0.6)}`, 2, 1, 'var(--cs-well-ink)'); },
    scope(P) { P.line(P.fn(t => 0.5 + 0.28 * Math.sin(t * 6 * Math.PI) + 0.14 * Math.sin(t * 18 * Math.PI + 1), 300), 2, 1, 'var(--cs-well-ink)'); },
    arp(P) { // the pattern on C E G, a step a bar
      const steps = [0, 1, 2, 3, 1, 2, 3, 4, 2, 3, 4, 5, 3, 4, 5, 6];
      for (let i = 1; i < 4; i++) P.g.append(sv('line', { x1: P.X(i / 4), y1: 8, x2: P.X(i / 4), y2: P.h - 22, style: 'stroke:var(--cs-well-dim);stroke-width:1', opacity: 0.45 }));
      steps.forEach((n, i) => P.g.append(sv('rect', { x: Number(P.X(i / 16)) + 2, y: Number(P.Y(n / 7)) - 16, width: 4, height: 6, style: `fill:${P.values.colour || 'var(--cs-well-arp)'}` })));
      const t = sv('text', { x: 6, y: P.h - 8, style: 'fill:var(--cs-well-ink);font:var(--cs-weight-label) 10px var(--cs-font-label)' }); t.textContent = P.values.foot || 'Shown on C E G'; P.g.append(t);
    },
    keys(P) { // a small keyboard with the chord lit
      const lit = new Set(String(P.values.lit || '').split(/\s+/).filter(Boolean).map(Number));
      const kw = (P.w - 8) / 14;
      for (let i = 0; i < 14; i++) P.g.append(sv('rect', { x: 4 + i * kw + 0.5, y: 4, width: kw - 1, height: P.h - 8, rx: 1.5, style: `fill:${lit.has(i) ? 'var(--cs-well-chord)' : 'var(--cs-white-key-top)'}` }));
      [1, 2, 4, 5, 6, 8, 9, 11, 12, 13].forEach(i => P.g.append(sv('rect', { x: 4 + i * kw - kw * 0.3, y: 4, width: kw * 0.6, height: (P.h - 8) * 0.6, rx: 1, style: 'fill:var(--cs-black-key)' })));
    },
    path(P) { // a path of the page's own (path=, view="56 40" its box), stretched to the picture's box, its line with it
      const [vw, vh] = String(P.values.view || '100 100').trim().split(/[\s,]+/).map(Number);
      P.g.setAttribute('viewBox', `0 0 ${vw || 100} ${vh || 100}`); P.g.setAttribute('preserveAspectRatio', 'none');
      P.g.append(sv('path', { d: P.values.path || '', fill: 'none', 'stroke-width': Number(P.values.lineW) || 2, 'stroke-linejoin': 'round', 'stroke-linecap': 'round',
        style: `stroke:${P.colour}` }));
    },
    none() {}
  });
  // the picture each module type draws (a drawing, not a fact of the engine)
  const PICTURE_OF = { va: 'wave', chip: 'wave', 'tb-303': 'wave', noise: 'noise', fm2: 'fm', fm4: 'fm', modal: 'fm', wavetable: 'wavetable', string: 'noise',
    sample: 'sample', grain: 'sample', kick: 'env', '808 drums': 'env', '808 metal': 'noise', '808 snare & clap': 'noise',
    ladder: 'lowpass', svf: 'lowpass', crusher: 'crusher', folder: 'shaper', saturator: 'shaper', formant: 'eq', comb: 'comb', drive: 'shaper',
    distortion: 'shaper', lofi: 'lofi', 'lo-fi': 'lofi', phaser: 'chorus', flanger: 'chorus', chorus: 'chorus', delay: 'delay', reverb: 'reverb',
    compressor: 'compressor', eq: 'eq', pump: 'pump', tremolo: 'tremolo', room: 'reverb', pitch: 'pitch', stutter: 'stutter', 'grain fx': 'grain' };

  /* ============================================================================================ the elements */

  const REGISTRY = {};   // tag -> { about, attrs }: the checks, CS.describe() and CS.elements() read it
  const CONTROLS = new Set(); // tags that are controls: they take setting=, new= or part=
  const GLOBAL = ['id', 'class', 'style', 'title', 'slot', 'hidden', 'lang', 'dir', 'tabindex', 'role', 'when', 'toggles', 'sets', 'shows', 'hides',
    'grows', 'shrinks', 'hint', 'part', 'new', 'follows', 'idle-when'];
  const VALUE = ['setting', 'name', 'value', 'text', 'norm', 'min', 'max', 'default', 'unit', 'choices', 'skew', 'from', 'idle', 'hue'];

  class Base extends HTMLElement {
    connectedCallback() { if (!this._built) { this._built = true; this.build(); } this.render(); }
    build() {}
    render() {}
    get panel() { return panelOf(this); }
    get light() { const p = this.panel; return !!(p && p.hasAttribute('light')); }
  }
  function define(tag, about, attrs, cls, control = false) {
    REGISTRY[tag] = { about, attrs };
    if (control) CONTROLS.add(tag);
    if (!customElements.get(tag)) customElements.define(tag, cls);
  }

  /* The setting a control shows: settings.json's by id (a slot's generic knob takes its type's name, range and unit from
     modules.json through its card), or the one a new= control describes in its own attributes. */
  function settingFor(el) {
    const id = el.getAttribute('setting');
    if (id) {
      if (el._meta) return el._meta;
      const s = IX.setting.get(id);
      if (s) return s;
    }
    if (el.hasAttribute('new') || id) {
      const choices = el.getAttribute('choices');
      const list = choices ? choices.split('|') : null;
      return { id: null, name: el.getAttribute('name') || '', min: num(el, 'min', 0), max: num(el, 'max', list ? list.length - 1 : 1),
        default: el.getAttribute('default') ?? (list ? list[0] : 0), unit: el.getAttribute('unit') ?? (list ? '' : '%'), choices: list, skew: num(el, 'skew', 1) };
    }
    return null;
  }

  /* What a value control shares (knob, fader, read-out, amount, pin): its setting, value, place on its travel and text;
     a drag (up or sideways, Shift fine), the wheel and a double-click (back to the default) move it. */
  const Valued = Sup => class extends Sup {
    get setting() { return settingFor(this); }
    get value() { return this._value !== undefined ? this._value : this.hasAttribute('value') ? this.getAttribute('value') : (this.setting ? this.setting.default : 0); }
    get norm() { if (this._norm !== undefined) return this._norm; if (this.hasAttribute('norm')) return num(this, 'norm', 0); return normOf(this.setting, this.value); }
    get text() { if (this._value === undefined && this.hasAttribute('text')) return this.getAttribute('text'); return formatValue(this.setting, this.value); }
    get label() { return this.getAttribute('name') || shownName(this.setting); }
    get wholeName() { return shownName(this.setting, true) || this.label; }
    get bipolar() { const f = this.getAttribute('from'); return f === 'middle' || (f !== 'start' && isBipolar(this.setting)); }
    place() { const c = this.closest('cs-card'); return c ? c.where() : ''; }
    hintText() {
      const p = this.place();
      const idle = this.hasAttribute('idle') && this.getAttribute('idle') ? ` · idle: ${this.getAttribute('idle')}` : '';
      return `${p ? p + ' · ' : ''}${this.wholeName}: ${this.text}${idle}${this.hasAttribute('new') ? ' · new: ' + this.getAttribute('new') : ''} · drag · Shift: fine · double-click: reset`;
    }
    move(n) {
      const s = this.setting;
      this._norm = Math.max(0, Math.min(1, n));
      this._value = s ? valueOfNorm(s, this._norm) : this._norm;
      if (s && s.choices) this._norm = normOf(s, this._value);
      this.render();
      const card = this.closest('cs-card'); if (card && card.repaint) card.repaint();
      const hint = this.panel && this.panel.querySelector('cs-hint'); if (hint && hint.say) hint.say(this.hintText());
    }
    /* The places its travel stops at: a choice's entries, 0 for a smooth setting (a page may say otherwise: link.js). */
    stops() { const s = this.setting; return s && s.choices && s.choices.length > 1 ? s.choices.length : 0; }
    wire(vertical = true) {
      this.addEventListener('pointerdown', ev => {
        if (ev.button !== 0 || ev.target.closest('.cs-x')) return;
        ev.preventDefault();
        try { this.setPointerCapture(ev.pointerId); } catch (_) { /* a made-up pointer */ }
        // the drag's own place, from the press on: a value written meanwhile (the synth's, a choice's snap) moves it not.
        // A short list's travel (32 stops at most: Semitone's 25) at least step-px (12) a stop, so each can be stopped on; a longer
        // one (Transpose's 73) keeps the whole travel, Shift for one at a time
        // A stepped one's press stands in the middle of its stop's share, so as far either way goes to the next
        const stops = this.stops();
        let last = vertical ? ev.clientY : ev.clientX, at = stops > 1 ? (Math.round(this.norm * (stops - 1)) + 0.5) / stops : this.norm;
        // the pixels of the whole travel, Shift's finer ones: the panel's drag-px= and fine-px= where a page gives them
        // (web page: the synth's own knob numbers), else the kit's 200 and 2000
        const p = this.panel, n = stops, least = n <= 32 ? n * num(p || this, 'step-px', 12) : 0;
        const travel = s => Math.max(p ? num(p, s ? 'fine-px' : 'drag-px', s ? 2000 : 200) : s ? 2000 : 200, least);
        const step = e => { const now = vertical ? e.clientY : e.clientX; const d = vertical ? last - now : now - last; last = now; if (d) { at = Math.max(0, Math.min(1, at + d / travel(e.shiftKey))); this.move(at); } };
        // the drag ends at its release, and also where the release never comes here (let go outside the window, the
        // capture lost): a move with the button up ends it too, so a pointer passing over later moves nothing
        const ends = ['pointerup', 'pointercancel', 'lostpointercapture'];
        const held = e => { if (!(e.buttons & 1)) return up(); step(e); };
        const up = () => { this.removeEventListener('pointermove', held); for (const t of ends) this.removeEventListener(t, up); };
        this.addEventListener('pointermove', held); for (const t of ends) this.addEventListener(t, up);
      });
      this.addEventListener('dblclick', () => { this._value = this.setting ? this.setting.default : 0; this._norm = undefined; this.render(); });
      // a notch: the panel's wheel-step= where a page gives it, else the kit's hundredth; on a stepped one whole stops,
      // one at least (a notch smaller than half a stop moved nothing: the synth rounded it back)
      this.addEventListener('wheel', ev => {
        ev.preventDefault();
        const w = this.panel ? num(this.panel, 'wheel-step', 0.01) : 0.01, n = this.stops();
        const s = n > 1 ? Math.max(1, Math.round(w * (n - 1))) / (n - 1) : w;
        this.move(this.norm + (ev.deltaY < 0 ? s : -s));
      }, { passive: false });
    }
  };

  /* ---------------------------------------------------------------------------------------------- the window */

  /* cs-panel: the window at its design size, 1280 wide, in one look (look="ice", "fresh", a registered look's name or a
     .json beside the page); lid, layer and tab, and any other attribute, are states the page switches. */
  class Panel extends Base {
    build() {
      // 0.25.0: a panel with the view switch's four states (controls, play, editor, keys, each on or off) has no lid
      const view = this.hasAttribute('editor');
      for (const [k, v] of [['lid', 'closed'], ['layer', 'A'], ['tab', 'layer']]) if (!this.hasAttribute(k) && !(view && k === 'lid')) this.setAttribute(k, v);
      for (const a of [...this.attributes]) if (!PANEL_OWN.has(a.name) && PARAMS.get(a.name)) this.setAttribute(a.name, PARAMS.get(a.name));
      if (view) {
        // an old address still opens something near it: ?lid=closed the Play view without the editor, ?lid=open the
        // editor, ?pinned=hidden the controls off, ?keys=hidden or shown the keys off or on
        const lid = PARAMS.get('lid'), pinned = PARAMS.get('pinned');
        if (lid === 'closed') { this.setAttribute('editor', 'off'); if (!PARAMS.get('play')) this.setAttribute('play', 'on'); }
        if (lid === 'open') this.setAttribute('editor', 'on');
        if (pinned === 'hidden' || pinned === 'shown') this.setAttribute('controls', pinned === 'hidden' ? 'off' : 'on');
        for (const k of ['controls', 'play', 'editor', 'keys']) {
          const v = this.getAttribute(k);
          if (['hidden', 'off', '0', 'false', 'no'].includes(v)) this.setAttribute(k, 'off');
          else if (v !== null) this.setAttribute(k, 'on');
        }
      }
    }
  }

  /* cs-topbar: the dark band: the logo (or the look's "title" image), the sound with ‹ ›, Save, Revert, the room, then Arp,
     the tempo, the voices, the CPU, undo, redo, Panic and Prefs. items= picks and orders them; children go before Arp. */
  const TOP_ITEMS = 'logo previous sound next save revert room | arp tempo voices cpu undo redo panic prefs';
  class TopBar extends Base {
    build() {
      this._own = [...this.childNodes];
      const a = n => this.getAttribute(n);
      const edited = this.hasAttribute('edited');
      const make = {
        logo: () => { const img = getComputedStyle(this).getPropertyValue('--cs-img-title').trim(); return img && img !== 'none' ? h('span', { class: 'cs-logo cs-logo-img', part: 'logo' }) : h('span', { class: 'cs-logo', part: 'logo', html: (a('title') || 'COOL<b>SYNTH</b>') }); },
        previous: () => h('cs-button', { part: 'sound.previous', class: 'cs-square', hint: 'The sound before in its room' }, ['‹']),
        sound: () => h('span', { class: 'cs-well cs-sound', part: 'sound.name', hint: 'The sound: a click opens the browser' }, [(a('sound') || 'Init') + (edited ? ' (edited)' : ''), h('i', { text: '▾' })]),
        next: () => h('cs-button', { part: 'sound.next', class: 'cs-square', hint: 'The sound after in its room' }, ['›']),
        save: () => h('cs-button', { part: 'play.save', hint: 'Save sound' }, ['Save']),
        revert: () => edited ? h('cs-button', { part: 'revert', hint: 'Each layer back as it was loaded' }, ['Revert']) : null,
        room: () => h('span', { class: 'cs-room', part: 'sound.room', text: a('room') || '' }),
        arp: () => h('cs-switch', { part: 'play.arp', on: this.hasAttribute('arp'), hint: 'Arp: switches the arp the Arp lane shows' }, ['Arp']),
        tempo: () => h('span', { class: 'cs-well cs-tempo', part: 'tempo', hint: 'The tempo: drag to set it' }, [a('tempo') || '120.0', h('i', { text: 'BPM' })]),
        voices: () => h('span', { class: 'cs-read cs-voices', part: 'voices', text: a('voices') || '0/0 voices' }),
        cpu: () => h('span', { class: 'cs-read cs-cpu', part: 'load', text: a('cpu') || 'CPU 0%' }),
        undo: () => h('cs-button', { part: 'undo', class: 'cs-square', hint: 'Undo' }, [this.arrow(false)]),
        redo: () => h('cs-button', { part: 'redo', class: 'cs-square', dim: true, hint: 'Redo: nothing to redo' }, [this.arrow(true)]),
        panic: () => h('cs-button', { part: 'play.panic', class: 'cs-wide', hint: 'Panic: every sound stops at once' }, ['Panic']),
        prefs: () => h('cs-button', { part: 'prefs', class: 'cs-wide', hint: 'Preferences' }, ['Prefs']),
        // 0.25.0, the designer's short top bar: undo and redo joined, the Arp button with its lamp right of them (lit while
        // the state arp is on), the voices and the CPU as one reading, and the gear for the preferences
        history: () => h('span', { class: 'cs-seg cs-history' }, [
          h('cs-button', { part: 'undo', class: 'cs-square', hint: 'Undo the last change' }, [this.turn(false)]),
          h('cs-button', { part: 'redo', class: 'cs-square', dim: true, hint: 'Redo: nothing to redo' }, [this.turn(true)])]),
        arplamp: () => h('cs-button', { part: 'play.arp', class: 'cs-arp', setting: 'arpEnabled', toggles: 'arp:off|on', hint: 'Arp: on or off (the lamp lights while it plays)' },
          [h('span', { class: 'cs-arp-lamp' }), 'Arp']),
        load: () => h('span', { class: 'cs-read cs-load', part: 'load', text: `${a('voices') || '0/16 voices'} · ${a('cpu') || 'CPU 0%'}` }),
        gear: () => h('cs-button', { part: 'prefs', class: 'cs-square cs-gear', hint: 'Preferences' }, [this.gear()])
      };
      this.textContent = '';
      for (const item of (a('items') || TOP_ITEMS).split(/\s+/)) {
        if (item === '|') { this.append(h('span', { class: 'cs-spring' }), ...this._own); continue; }
        if (!make[item]) { problem(this, `cs-topbar items: "${item}" is none of ${Object.keys(make).join(', ')}, |`); continue; }
        const el = make[item](); if (el) this.append(el);
      }
      // sounds="A|B|C": the arrows step through these sounds, the sound's name shown bare
      if (a('sounds')) {
        const list = a('sounds').split('|').map(x => x.trim()), name = this.querySelector('.cs-sound');
        const step = d => { const i = list.indexOf(this._sound ?? a('sound')); this._sound = list[(i + d + list.length) % list.length]; if (name) name.firstChild.textContent = this._sound; };
        const prev = this.querySelector('[part="sound.previous"]'), next = this.querySelector('[part="sound.next"]');
        if (prev) prev.addEventListener('click', () => step(-1));
        if (next) next.addEventListener('click', () => step(1));
      }
    }
    arrow(redo) {
      const g = svgBox(14, 12);
      g.append(sv('path', { d: redo ? 'M3 9 C3 4 9 3 11 6 M11 2 L11 6 L7 6' : 'M11 9 C11 4 5 3 3 6 M3 2 L3 6 L7 6', fill: 'none', 'stroke-width': 1.8, 'stroke-linecap': 'round', 'stroke-linejoin': 'round', style: 'stroke:currentColor' }));
      return g;
    }
    // the designer's undo arrow (redo its mirror), 14 by 14
    turn(redo) {
      const g = sv('svg', { width: 14, height: 14, viewBox: '0 0 14 14' });
      if (redo) g.style.transform = 'scaleX(-1)';
      const st = { fill: 'none', 'stroke-width': 1.7, 'stroke-linecap': 'round', 'stroke-linejoin': 'round', style: 'stroke:currentColor' };
      g.append(sv('path', Object.assign({ d: 'M5.2 2.6 L2.4 5.4 L5.2 8.2' }, st)), sv('path', Object.assign({ d: 'M2.8 5.4 H8.3 A3.3 3.3 0 0 1 8.3 12 H5.6' }, st)));
      return g;
    }
    // the designer's gear: a dashed ring of teeth round a ring, 15 across
    gear() {
      const g = sv('svg', { width: 15, height: 15, viewBox: '0 0 14 14' });
      g.append(sv('circle', { cx: 7, cy: 7, r: 4.7, fill: 'none', 'stroke-width': 2.6, 'stroke-dasharray': '1.9 1.79', transform: 'rotate(-14 7 7)', style: 'stroke:currentColor' }),
        sv('circle', { cx: 7, cy: 7, r: 3.2, fill: 'none', 'stroke-width': 1.7, style: 'stroke:currentColor' }));
      return g;
    }
  }

  /* cs-face: the face under the top bar (Ice's pale one; in Fresh the frame's colour). Holds the strip, tabs and lanes. */
  class Face extends Base {}
  /* cs-plate: a flat plate in the strip's colour; cs-box: a card's plate; cs-row and cs-column: flex rows and columns 8 apart. */
  class Plate extends Base {}
  class Box extends Base {}
  class Row extends Base {}
  class Column extends Base {}
  /* cs-top-strip: the two plates under the top bar: the chain and the scope, then Always and the faders. */
  class TopStrip extends Base {}

  /* cs-chain: the chain, one line a layer, written as text: a="VA:Saw + VA:Saw > Ladder:LP24 > Amp > LoFi > Reverb",
     b="VA:Sine > Amp", master="LoFi > Reverb". ">" an arrow; "+" or a combine word (Sync, Ring, FM, AM, Live, "FM>") between
     two sources; "Type:detail"; "*" after a chip chooses it; "Type@0.4" its level bar. An empty b is "+ Add a source".
     chip-w and pitch size the chips; detail="inline" letters "Ladder · LP24" on one line. */
  class Chain extends Base {
    render() {
      if (this.getAttribute('variant') === 'line') return this.line();
      this.textContent = '';
      const rowY = { A: num(this, 'row-a', 12), B: num(this, 'row-b', 60) };
      const pitch = num(this, 'pitch', 66), chipW = num(this, 'chip-w', 52), x0 = num(this, 'x', 28), inline = this.getAttribute('detail') === 'inline';
      const known = () => [...new Set([...IX.type.values()].map(t => t.shownName || t.type))].concat(['Amp']);
      const parse = (text, layer) => {
        const tokens = String(text).trim().split(/\s+(>|\+|(?:Sync|Ring|FM|AM|Live)>?)\s+/);
        const out = [], count = { G: 0, P: 0, I: 0, F: 0 };
        let afterAmp = false;
        for (let i = 0; i < tokens.length; i += 2) {
          const m = /^([^:@*]+)(?::([^@*]*))?(?:@([\d.]+))?(\*)?$/.exec(tokens[i].trim());
          if (!m) continue;
          const type = m[1].trim(), base = type.replace(/\s+\d+$/, ''); // "VA 1" is a VA, lettered "VA 1"
          let letter;
          if (base === 'Amp') { afterAmp = true; letter = 'AMP'; }
          else if (layer === 'M') letter = 'F';
          else if (afterAmp) letter = 'I';
          else letter = typeOf(base, 'source') && !out.some(c => c.letter === 'P') ? 'G' : 'P';
          const code = letter === 'AMP' ? 'AMP' : letter + (++count[letter]);
          if (base !== 'Amp' && !typeOf(base)) problem(this, `cs-chain: "${type}" is no module type; nearest: ${nearest(type, known()).join(', ')}`);
          out.push({ type, detail: m[2] || '', level: m[3], chosen: !!m[4], letter, code, join: tokens[i - 1] || null });
        }
        return out;
      };
      const chipKind = c => c.letter === 'AMP' ? 'amp' : { G: 'source', P: 'filter', I: 'effect', F: 'effect' }[c.letter];
      const chip = (c, layer, x, y, into) => {
        const el = h('cs-chip', { kind: chipKind(c), part: `chain.${layer === 'M' ? 'master' : layer}.${c.code === 'AMP' ? 'amp' : c.code}`, chosen: c.chosen, level: c.level || null, generated: '',
          hint: `${layer === 'M' ? 'Master' : layer} · ${c.type}${c.detail ? ' · ' + c.detail : ''}: a click chooses it`,
          style: into ? null : `left:${x}px;top:${y}px;width:${c.letter === 'AMP' && !this.hasAttribute('chip-w') ? 46 : chipW}px` });
        el.dataset.type = c.type; el.dataset.detail = c.detail; if (inline) el.dataset.inline = '1';
        (into || this).append(el);
      };
      // fill="572": each row a line of entries sharing that width, an entry its join (the layer's letter first) and its chip
      const fill = this.hasAttribute('fill');
      let longest = 0;
      for (const layer of ['A', 'B']) {
        const text = this.getAttribute(layer.toLowerCase());
        if (text === null && layer === 'B' && this.hasAttribute('one-layer')) continue;
        if (fill && text) {
          const line = h('div', { class: 'cs-row', style: `left:${x0}px;top:${rowY[layer]}px;width:${num(this, 'fill', 572)}px;height:var(--cs-chip-height)` });
          parse(text, layer).forEach((c, i) => {
            const pre = i ? (c.join === '>' ? '→' : c.join.replace('>', '→')) : layer;
            const entry = h('span', { class: 'cs-entry' }, [h('span', { class: i ? 'cs-join' + (/[A-Za-z]/.test(pre) ? ' cs-word' : '') : 'cs-layer', text: pre })]);
            line.append(entry);
            chip(c, layer, 0, 0, entry);
          });
          this.append(line);
          continue;
        }
        this.append(h('span', { class: 'cs-layer', text: layer, style: `top:${rowY[layer] + 13}px` }));
        if (!text) { this.append(h('span', { class: 'cs-add', part: `add.${layer}.sources`, hint: `Add a source to start Layer ${layer}`, style: `left:${x0}px;top:${rowY[layer]}px;width:${pitch * 4 + chipW}px;height:40px` }, [`+ Add a source to start Layer ${layer}`])); continue; }
        const row = parse(text, layer);
        row.forEach((c, i) => {
          const x = x0 + pitch * i;
          if (i) this.append(h('span', { class: 'cs-join', text: c.join === '>' ? '→' : c.join.replace('>', '→'), style: `left:${x - (pitch - chipW)}px;width:${pitch - chipW}px;top:${rowY[layer] + 13}px` }));
          chip(c, layer, x, rowY[layer]);
        });
        longest = Math.max(longest, x0 + pitch * (row.length - 1) + chipW);
      }
      const master = this.getAttribute('master');
      if (master !== null) {
        const bx = longest + 4;
        this.append(h('span', { class: 'cs-bracket', style: `left:${bx}px;top:${rowY.A + 20}px;height:${rowY.B - rowY.A}px` }));
        const row = parse(master, 'M');
        const my = (rowY.A + rowY.B) / 2;
        row.forEach((c, i) => {
          const x = bx + 16 + pitch * i;
          if (i) this.append(h('span', { class: 'cs-join', text: '→', style: `left:${x - (pitch - chipW)}px;width:${pitch - chipW}px;top:${my + 13}px` }));
          chip(c, 'M', x, my);
        });
        this.append(h('span', { class: 'cs-out', part: 'chain.out', text: '→Out', hint: 'The output: a click shows it on the scope', style: `left:${bx + 16 + pitch * (row.length - 1) + chipW + 2}px;top:${my + 14}px` }));
      }
    }

    /* variant="line" (0.25.0, the designer's top card): a row a layer, its letter first, chips 42 high, the rows 10 apart.
       Before each chip a link 20 wide: his chevron; "+" between two plain sources; his pink flag lettered with the mode
       between two linked ones ("FM", "Sync", "Ring", "AM", "Live"). A click on a plus or a flag opens the editor on that
       layer and lights the pair's block there (cs-combine slot="A.G2"). master="Reverb > Delay": a bracket joins both
       rows, a link, the master effects in columns of two (a down chevron inside a column), a link into the scope; no
       master effects, nothing after the rows. Every chip is one width: the rows' share of the chain's width, all
       narrowing alike as master columns come (at most 131; below 70 the links narrow to 14; under 32 the chain takes
       its 14 gap before the scope). width= the chain's width before the page is laid out. */
    line() {
      this.textContent = '';
      let LINK = 20;
      const LETTER = 16, CHIP_H = 42, ROW_B = 52, MID = CHIP_H / 2;
      const parse = (text, layer) => {
        const tokens = String(text || '').trim().split(/\s+(>|\+|Sync|Ring|FM|AM|Live)\s+/);
        const out = [], count = { G: 0, P: 0, I: 0, F: 0 };
        let afterAmp = false;
        for (let i = 0; i < tokens.length; i += 2) {
          const m = /^([^:@*]+)(?::([^@*]*))?(?:@([\d.]+))?(\*)?$/.exec(tokens[i].trim());
          if (!m) continue;
          const type = m[1].trim(), base = type.replace(/\s+\d+$/, '');
          let letter;
          if (base === 'Amp') { afterAmp = true; letter = 'AMP'; }
          else if (layer === 'M') letter = 'F';
          else if (afterAmp) letter = 'I';
          else letter = typeOf(base, 'source') && !out.some(c => c.letter === 'P') ? 'G' : 'P';
          if (base !== 'Amp' && !typeOf(base)) problem(this, `cs-chain: "${type}" is no module type`);
          out.push({ type, detail: m[2] || '', level: m[3], chosen: !!m[4], letter, code: letter === 'AMP' ? 'AMP' : letter + (++count[letter]), join: tokens[i - 1] || null });
        }
        return out;
      };
      const kindOf = c => c.letter === 'AMP' ? 'amp' : { G: 'source', P: 'filter', I: 'effect', F: 'effect' }[c.letter];
      const rows = { A: parse(this.getAttribute('a'), 'A'), B: this.getAttribute('b') === null && this.hasAttribute('one-layer') ? [] : parse(this.getAttribute('b'), 'B') };
      const master = parse(this.getAttribute('master'), 'M').slice(0, 6);
      // the chain's width; a chain that took the 14 before the scope on an earlier pass gives it back first
      const taken = this.dataset.gapTaken ? 14 : 0;
      const laid = boxOf(this).width;
      let W = laid ? laid - taken : num(this, 'width', 760);
      const n = Math.max(1, rows.A.length, rows.B.length), m = Math.ceil(master.length / 2);
      // 0.25.0, his flex: the chips share the row, at most 131 wide; below 70 the links narrow from 20 (4 a side) to 14
      // (1 a side); a chip that would still drop under 32 takes the chain's 14 gap before the scope
      const chipFor = link => (W - LETTER - (n - 1) * link - (m ? 3 + 9 + link + (m - 1) * link + link : 0)) / (n + m);
      if (chipFor(LINK) < 70) LINK = 14;
      if (chipFor(LINK) < 32) { W += 14; this.dataset.gapTaken = '1'; this.style.marginRight = '-14px'; }
      else if (taken) { delete this.dataset.gapTaken; this.style.marginRight = ''; }
      const chip = Math.max(1, Math.min(131, Math.floor(chipFor(LINK))));
      // a narrow chip pads 3 a side, not 8, and letters its name and mode where they fit, else its name, else three letters
      const pad = chip < 70 ? 3 : 8, inner = chip - 4 - 2 * pad;
      const ctx = (Chain._ctx = Chain._ctx || document.createElement('canvas').getContext('2d'));
      ctx.font = `600 10px ${getComputedStyle(this).getPropertyValue('--cs-font-label') || 'sans-serif'}`;
      const labelOf = c => [c.detail ? `${c.type} · ${c.detail}` : c.type, c.type].find(t => ctx.measureText(t).width <= inner) || c.type.slice(0, 3);
      this.style.height = (ROW_B + CHIP_H) + 'px';
      const at = (el, x, y, w, hh) => { el.style.cssText += `;position:absolute;left:${x}px;top:${y}px` + (w !== undefined ? `;width:${w}px` : '') + (hh !== undefined ? `;height:${hh}px` : ''); return el; };
      const chevron = (x, y, down) => {
        const g = sv('svg', { width: 6, height: 10, viewBox: '0 0 6 10', class: 'cs-chevron' });
        g.append(sv('path', { d: 'M1 1 L5 5 L1 9', fill: 'none', 'stroke-width': 1.5, 'stroke-linecap': 'round', 'stroke-linejoin': 'round', style: 'stroke:var(--cs-chain-mark, var(--cs-ink))' }));
        g.style.cssText = `position:absolute;left:${x - 3}px;top:${y - 5}px` + (down ? ';transform:rotate(90deg)' : '');
        return g;
      };
      const makeChip = (c, layer, x, y) => {
        const el = h('cs-chip', { kind: kindOf(c), part: `chain.${layer === 'M' ? 'master' : layer}.${c.code === 'AMP' ? 'amp' : c.code}`, chosen: c.chosen, level: c.level || null, generated: '',
          hint: `${layer === 'M' ? 'Master' : 'Layer ' + layer} · ${c.type}${c.detail ? ' · ' + c.detail : ''}: a click chooses it` });
        el.dataset.type = labelOf(c); el.dataset.detail = ''; el.dataset.inline = '1';
        if (!c.level) el.setAttribute('level', '0.6');
        el.style.setProperty('--cs-chip-pad', pad + 'px');
        if (chip < 70) el.dataset.narrow = '1'; // a narrow chip centres its name, as the app's crowded chain does
        this.append(at(el, x, y, chip, CHIP_H));
      };
      const leads = (layer, c) => {
        // the pair's block in the editor: opens the editor on that layer, lights the block a moment
        const go = ev => {
          ev.stopPropagation();
          const panel = this.panel;
          for (const [k, v] of [['editor', 'on'], ['tab', 'layer'], ['layer', layer]]) if (panel.hasAttribute(k)) setState(panel, k, v);
          refreshState(panel);
          const block = panel.querySelector(`cs-combine[slot="${layer}.${c.code}"]`);
          if (block) { block.scrollIntoView({ block: 'nearest' }); block.setAttribute('lit', ''); setTimeout(() => block.removeAttribute('lit'), 1200); }
        };
        return go;
      };
      const ends = {};
      for (const [layer, y] of [['A', 0], ['B', ROW_B]]) {
        if (layer === 'B' && this.getAttribute('b') === null && this.hasAttribute('one-layer')) continue;
        this.append(at(h('span', { class: 'cs-layer', text: layer }), 0, y + MID - 7, 12));
        const row = rows[layer];
        if (!row.length) {
          // an empty layer: the app's dashed box, 300 wide, and no arm from it into the bracket
          this.append(at(h('span', { class: 'cs-add', part: `add.${layer}.sources`, hint: `Add a source to start Layer ${layer}` }, [`+ Add a source to start Layer ${layer}`]), LETTER, y, Math.min(300, n * chip + (n - 1) * LINK), CHIP_H));
          continue;
        }
        row.forEach((c, i) => {
          const x = LETTER + i * (chip + LINK);
          if (i) {
            const mode = c.join === '>' || c.join === '+' ? null : c.join;
            const lx = x - LINK / 2; // the link's middle
            if (mode) {
              const flag = h('span', { class: 'cs-flag', part: `chain.${layer}.${c.code}.join`, hint: `${row[i - 1].type} ${mode} ${c.type}: a click shows their block` });
              // his flag 20 wide over a 20 link; it narrows with the link so it never reaches the chips
              const fw = Math.min(20, LINK);
              const g = sv('svg', { width: fw, height: 24, viewBox: '0 0 20 24', preserveAspectRatio: 'none' });
              g.append(sv('path', { d: 'M0 0 H12 L20 12 L12 24 H0 Z', style: `fill:${wellOf('source')}` }));
              flag.append(g, h('b', { text: mode, style: `width:${fw * 0.6}px` }));
              flag.addEventListener('click', leads(layer, c));
              this.append(at(flag, lx - fw / 2, y + MID - 12, fw, 24));
            } else if (c.join === '+') {
              const plus = h('span', { class: 'cs-plus', part: `chain.${layer}.${c.code}.join`, text: '+', hint: `${row[i - 1].type} and ${c.type} mixed: a click shows their block` });
              plus.addEventListener('click', leads(layer, c));
              this.append(at(plus, lx - 6, y + MID - 7, 12, 14));
            } else this.append(chevron(lx, y + MID));
          }
          makeChip(c, layer, x, y);
        });
        ends[layer] = LETTER + row.length * chip + (row.length - 1) * LINK;
      }
      if (!master.length) return;
      // the bracket: an arm from each row's end at its middle, the upright joining them, a stub out at the middle
      const longest = Math.max(ends.A || 0, ends.B || 0), bx = longest + 3 + 4.5, both = (MID + ROW_B + MID) / 2;
      const br = sv('svg', { class: 'cs-bracket-line', width: bx + 5, height: ROW_B + CHIP_H, viewBox: `0 0 ${bx + 5} ${ROW_B + CHIP_H}` });
      br.style.cssText = 'position:absolute;left:0;top:0;overflow:visible;pointer-events:none';
      // the upright runs from the arms to the middle: with one layer empty, from the other's arm to the middle only
      const arms = [['A', MID], ['B', ROW_B + MID]].filter(([l]) => ends[l]), ys = [both, ...arms.map(a => a[1])];
      const d = arms.map(([l, y]) => `M${ends[l] + 1} ${y} H${bx}`).join(' ') + ` M${bx} ${Math.min(...ys)} V${Math.max(...ys)} M${bx} ${both} H${bx + 4.5}`;
      br.append(sv('path', { d, fill: 'none', 'stroke-width': 1.5, style: 'stroke:var(--cs-chain-mark, var(--cs-ink))' }));
      this.append(br);
      let x = bx + 4.5 + LINK;
      this.append(chevron(x - LINK / 2, both));
      for (let j = 0; j < m; j++) {
        if (j) this.append(chevron(x - LINK / 2, both));
        // a column of two: one at each row, a down chevron between; a column of one sits in the middle, as the app's
        if (master[2 * j + 1]) { makeChip(master[2 * j], 'M', x, 0); this.append(chevron(x + chip / 2, both, true)); makeChip(master[2 * j + 1], 'M', x, ROW_B); }
        else makeChip(master[2 * j], 'M', x, both - MID);

        x += chip + LINK;
      }
      const out = chevron(x - LINK / 2, both);
      out.setAttribute('part', 'chain.out');
      this.append(out);
    }
  }

  /* cs-chip: a chain chip (cs-chain makes them) or a modulator tile: kind="mod" with shape= (lfo, env, flat, step,
     random) and hue=, its name as text; chosen; off greys it. kind="add" is the dashed "+ Add modulator". A chain
     chip's quiet: its part silent while notes play, its name dim and its bar empty (kit.css). */
  class Chip extends Base {
    build() {
      this._label = this.textContent.trim();
      // a chain chip: a click chooses it, or lets it go
      this.addEventListener('click', () => {
        const chain = this.closest('cs-chain');
        if (!chain || this.hasAttribute('sets')) return;
        const was = this.hasAttribute('chosen');
        for (const c of chain.querySelectorAll('cs-chip[chosen]')) c.removeAttribute('chosen');
        if (!was) this.setAttribute('chosen', '');
      });
    }
    get label() { return this._label || this.dataset.type || ''; }
    render() {
      const kind = this.getAttribute('kind') || 'source';
      this.textContent = '';
      if (kind === 'mod') {
        const hue = colourCss(this.getAttribute('hue') || 'modulation', 'well');
        this.style.setProperty('--cs-hue', hue);
        const w = this.offsetWidth || 104;
        const pic = h('span', { class: 'cs-pic-box', 'data-w': lookMeasure(this, 'tilePictureW', w - 12), 'data-h': lookMeasure(this, 'tilePictureH', 24) });
        this.append(pic, h('span', { class: 'cs-name', text: this._label }));
        const shape = this.getAttribute('shape') || 'lfo';
        picture(pic, this.getAttribute('path') ? 'path' : shape === 'flat' ? 'flat' : shape === 'env' ? 'env' : 'lfo', shape === 'flat' && this.getAttribute('path') ? 'var(--cs-well-ink)' : hue,
          { dot: 'none', Shape: this.getAttribute('wave') || 'Sine', path: this.getAttribute('path'), view: this.getAttribute('view'), lineW: this.getAttribute('line-w') });
        return;
      }
      if (kind === 'add') { this.append(h('span', { class: 'cs-name', text: this._label || '+ Add modulator' })); return; }
      this.style.setProperty('--cs-hue', kind === 'amp' ? 'var(--cs-well-ink)' : wellOf(kind));
      const inline = this.dataset.inline;
      const t = this.dataset.type || this._label, d = this.dataset.detail || '';
      this.append(h('span', { class: 'cs-name', text: inline && d ? `${t} · ${d}` : t }));
      if (!inline) this.append(h('span', { class: 'cs-detail', text: d }));
      const level = num(this, 'level', 0.78);
      this.toggleAttribute('hot', level >= lookMeasure(this, 'chipHotLevel', 2)); // a look's chipHotLevel: from that level the bar fills in barHot
      this.append(h('span', { class: 'cs-bar' }, [h('i', { style: `width:${level * 100}%` }), h('b', { style: `left:${level * 100}%` })]));
    }
  }

  /* cs-scope: the scope: stage=, who=, note=; picture= draws a wave in its box (scope, lfo, wave, none) instead of
     "Play a note"; box-h its box's height. */
  class Scope extends Base {
    render() {
      const a = (n, d) => this.getAttribute(n) ?? d;
      this.textContent = '';
      // variant="lock" (0.25.0, the designer's): the trace alone in a box 94 high, a padlock at its top left (locked=
      // pins the module it shows, its trace still live (0.29.0); a click locks or unlocks it), "Locked to …" beside it while locked
      if (this.getAttribute('variant') === 'lock') {
        const box = h('div', { class: 'cs-box', part: 'scope', hint: 'The scope: what the chosen chip makes, or the output' });
        const g = sv('svg', { viewBox: '0 0 240 50', preserveAspectRatio: 'none', width: '100%', height: '100%' });
        g.append(sv('path', { d: this.getAttribute('path') || 'M0 34 Q14 40 26 22 T50 18 Q66 6 80 34 Q94 40 106 22 T130 18 Q146 6 160 34 Q174 40 186 22 T210 18 Q226 6 240 34',
          fill: 'none', 'stroke-width': 1.8, 'vector-effect': 'non-scaling-stroke', style: `stroke:${colourCss(this.getAttribute('hue')) || 'var(--cs-well-ink)'}` }));
        box.append(g);
        const locked = this.hasAttribute('locked');
        const lock = h('span', { class: 'cs-lock', part: 'scope.lock', on: locked, hint: locked ? 'Unlock the scope: a chip chooses what it shows again' : 'Lock the scope to the module it shows; the trace stays live' });
        const p = sv('svg', { width: 12, height: 12, viewBox: '0 0 12 12' });
        p.append(sv('rect', { x: 2, y: 5.5, width: 8, height: 5.5, rx: 1.2, style: 'fill:currentColor' }),
          sv('path', { d: locked ? 'M4 5.5 V4 a2 2 0 0 1 4 0 V5.5' : 'M4 5.5 V3.6 a2 2 0 0 1 4 0', fill: 'none', 'stroke-width': 1.3, 'stroke-linecap': 'round', style: 'stroke:currentColor' }));
        lock.append(p);
        lock.addEventListener('click', ev => { ev.stopPropagation(); this.toggleAttribute('locked'); this.render(); });
        this.append(box, lock);
        if (locked) this.append(h('span', { class: 'cs-locked', text: `Locked to ${a('stage', 'Output')}` }));
        return;
      }
      const box = h('div', { class: 'cs-box', style: `height:${num(this, 'box-h', 72)}px` });
      this.append(h('div', { class: 'cs-head' }, [h('span', { text: 'Scope · ' + a('stage', 'A · Amp') }), h('span', { text: a('who', 'Newest voice') })]), box);
      if (this.getAttribute('picture')) {
        box.dataset.w = this.offsetWidth || 200; box.dataset.h = num(this, 'box-h', 72);
        picture(box, this.getAttribute('picture'), colourCss(this.getAttribute('hue')) || 'var(--cs-well-ink)', { path: this.getAttribute('path'), view: this.getAttribute('view'), lineW: this.getAttribute('line-w') });
      }
      else box.append(h('span', { text: a('play', 'Play a note') }), h('i'));
      if (a('note', 'No note')) this.append(h('div', { class: 'cs-note', text: a('note', 'No note') }));
    }
  }

  /* cs-always: the Always group (Glide, Brightness, Space) with its upright name tag. */
  class Always extends Base { build() { this.prepend(h('span', { class: 'cs-label', text: this.getAttribute('name') || 'Always' })); } }
  /* cs-faders: the faders after a hair line. */
  class Faders extends Base {}

  /* ---------------------------------------------------------------------------------------------- controls */

  /* cs-knob: a knob, its name and value under it. setting= gives all three; size="small" is the 18 knob without words;
     diameter= another size; hue= the arc's colour (a section's name or a colour; by default its card's or lane's, and
     outside any, the look's plainArc or its ink);
     idle="why" draws it at the look's idle opacity; pin="3" wears pin 3's number on its cap; moddot= a modulation dot.
     Its drawing is made once and made anew only when what shapes it changes (the look, its size, variant, hue, pin,
     words, badge, dot, from the middle or the start); a new value moves the track, the value arc and the pointer and
     letters the name and value in place (dialAt), each only where it changed, so a drag or the synth's echo costs no
     new nodes. A part a page adds into the knob or its dial stays until the drawing is made anew. */
  class Knob extends Valued(Base) {
    build() { this.wire(true); }
    render() {
      // variant="name": the look's knobVariants[name] over its knobStyle (a knob drawn another way: its sizes, cap, pointer, diameter)
      const base = (this.panel && this.panel._knobStyle) || KNOB_STYLE.light;
      const variants = (this.panel && this.panel._look && this.panel._look.knobVariants) || {};
      const ks = this.getAttribute('variant') && variants[this.getAttribute('variant')] ? Object.assign({}, base, variants[this.getAttribute('variant')]) : base;
      const inPin = this.parentElement && this.parentElement.tagName === 'CS-PIN';
      const size = this.getAttribute('size') === 'small' ? 18 : num(this, 'diameter', ks.diameter || 44);
      const ring = size < 30 ? 16.2 : size * ks.ring, outer = ring / 2, cap = outer * ks.cap, mid = (outer + cap) / 2, width = outer - cap;
      const c = size / 2, sweep = ks.sweep || 270, f = this.norm, from = this.bipolar ? 0.5 : 0;
      const hue = colourCss(this.getAttribute('hue')) || 'var(--cs-hue, var(--cs-plain-arc, var(--cs-ink)))';
      const words = size >= 30 && !inPin && !this.hasAttribute('bare');
      const shape = JSON.stringify([size, this.getAttribute('variant'), hue, from, words, this.getAttribute('pin'), this.getAttribute('badge'), this.getAttribute('moddot')]);
      const was = this._drawn;
      if (was && was.base === base && was.variants === variants && was.shape === shape && was.dial.parentNode === this) { this.dialAt(was, f); return; }
      this.textContent = '';
      const dial = h('span', { class: 'cs-dial', style: `width:${size}px;height:${size}px;margin-left:${-size / 2}px` });
      const g = svgBox(size, size);
      const tr = (cap - 1 + outer) / 2, len = tr * sweep * Math.PI / 180;
      const track = sv('path', { d: arc(c, tr, 0, 1, sweep), fill: 'none', 'stroke-width': outer - cap + 1, style: `stroke:var(--cs-${kebab(ks.track)})` });
      // the track and the value arc in a g of their own (.cs-ring), between the cap's shadow and its face
      const arcs = sv('g', { class: 'cs-ring' });
      arcs.append(track);
      dial.append(g);
      if (ks.capImage || !capInSvg(g, arcs, ks, c, cap)) {
        g.append(arcs);
        dial.append(h('span', { class: 'cs-cap' + (ks.capImage ? ' cs-image' : ''), style: `left:${c - cap}px;top:${c - cap}px;width:${2 * cap}px;height:${2 * cap}px;font-size:${cap}px` +
          (ks !== base && ks.capFill ? `;background:${ks.capFill}` : '') + (ks !== base && ks.capShadow ? `;box-shadow:${ks.capShadow}` : '') }));
      }
      const p = svgBox(size, size); p.classList.add('cs-pointer');
      const line = sv('line', { 'stroke-width': Math.max(1.4, outer * ks.pointerWidth), 'stroke-linecap': 'round', style: `stroke:var(--cs-${kebab(ks.pointer)})` });
      p.append(line);
      dial.append(p);
      if (this.getAttribute('pin')) {
        const d = ks.pinSize || outer * ks.pinCircle * 1.1;
        dial.append(h('span', { class: 'cs-pin-no', text: this.getAttribute('pin'), style: `left:${c - d / 2}px;top:${c - d / 2}px;width:${d}px;height:${d}px;font-size:${ks.pinFontSize || Math.max(8, d * 0.62)}px;line-height:${d}px` }));
      }
      this.append(dial);
      // a variant's nameGap and valueGap: its words that far under the knob's middle
      const under = (gap, cls) => h('span', { class: cls, style: gap !== undefined && ks !== base ? `top:${size / 2 + gap}px` : null });
      const name = words ? under(ks.nameGap, 'cs-name') : null, value = words ? under(ks.valueGap, 'cs-value') : null;
      if (words) this.append(name, value);
      if (this.hasAttribute('badge')) this.append(h('span', { class: 'cs-badge', text: this.getAttribute('badge') }));
      if (this.hasAttribute('moddot')) this.append(h('span', { class: 'cs-moddot', style: `background:${colourCss(this.getAttribute('moddot') || 'modulation')}` }));
      this._drawn = { base, variants, shape, dial, arcs, track, value: null, line, name, words: value, c, tr, len, mid, width, outer, sweep, from, hue, ks };
      this.dialAt(this._drawn, f);
    }
    /* The drawing d at the place f: the dark track only where the value arc is not, running 0.4 under an end of the arc
       that meets it (0.29.0: no faint dark line along the coloured arc), the arc, the pointer, the name and the value's
       words; an attribute or a text written only where it changed. */
    dialAt(d, f) {
      const set = (e, k, v) => { if (e.getAttribute(k) !== String(v)) e.setAttribute(k, v); };
      const lit = Math.abs(f - d.from) > 0.004;
      let dash = null;
      if (lit) {
        const a0 = Math.max(0, Math.min(f, d.from)), b0 = Math.min(1, Math.max(f, d.from));
        const lo = a0 <= 0 ? 0 : a0 * d.len + 0.4, hi = b0 >= 1 ? d.len : b0 * d.len - 0.4;
        if (hi > lo) dash = `${lo.toFixed(2)} ${(hi - lo).toFixed(2)} ${(d.len - hi + 1).toFixed(2)}`;
      }
      if (dash === null) d.track.removeAttribute('stroke-dasharray'); else set(d.track, 'stroke-dasharray', dash);
      if (lit) {
        const path = arc(d.c, d.mid, d.from, f, d.sweep);
        if (d.value) set(d.value, 'd', path);
        else d.arcs.append(d.value = sv('path', { d: path, fill: 'none', 'stroke-width': d.width, style: `stroke:${d.hue}` }));
      } else if (d.value) { d.value.remove(); d.value = null; }
      const [x0, y0] = pt(d.c, d.outer * d.ks.pointerFrom, f, d.sweep), [x1, y1] = pt(d.c, d.outer * d.ks.pointerTo, f, d.sweep);
      set(d.line, 'x1', x0); set(d.line, 'y1', y0); set(d.line, 'x2', x1); set(d.line, 'y2', y1);
      const label = String(this.label ?? ''), text = String(this.text ?? '');
      if (d.name && d.name.textContent !== label) d.name.textContent = label;
      if (d.words && d.words.textContent !== text) d.words.textContent = text;
    }
  }

  /* cs-fader: a fader: its track and thumb, its meter beside it (level= 0 to 1), its name and value under it;
     variant="slim" a thin track filled to its value with a round thumb. */
  class Fader extends Valued(Base) {
    build() {
      this.wire(true);
      this.addEventListener('dblclick', () => { if (this.overShare()) { this._over = 0; this.render(); } }); // after the kit's own reset
    }
    /* over-share="0.25": the travel goes on past the setting's top by that share of it, for a second setting that
       carries on where the first ends (Volume's boost over 0 dB: over-setting="masterBoost", its 0 to 12 dB from the
       facts; the synth serves both, the setting's `over`); over= that setting's place 0 to 1. Then norm is the place
       on the whole travel, the setting's top at 1 / (1 + share); a drag, the wheel and move(n) fill the setting first,
       then the one over it; a double-click puts both back. placeAt(n) puts a place on the whole travel into the two
       without moving anything (a page that sends the move itself: the web page's link). */
    overShare() { const s = num(this, 'over-share', 0); return s > 0 ? s : 0; }
    overNorm() { return Math.max(0, Math.min(1, this._over !== undefined ? this._over : num(this, 'over', 0))); }
    get norm() { const n = super.norm, s = this.overShare(); return s ? (n + s * this.overNorm()) / (1 + s) : n; }
    // the text= a page gives (the synth's, "+6.0 dB" while boosted) wins; else past the top the second setting's
    get text() {
      const o = this.overShare() && this.overNorm() > 0 && IX.setting.get(this.getAttribute('over-setting') || '');
      if (!o || (this._value === undefined && this.hasAttribute('text'))) return super.text;
      const v = Number(o.min) + (Number(o.max) - Number(o.min)) * this.overNorm();
      return '+' + v.toFixed(1) + (o.unit ? ' ' + o.unit : '');
    }
    placeAt(n) {
      const s = this.overShare(), t = Math.max(0, Math.min(1, n)) * (1 + s);
      if (s) this._over = Math.max(0, Math.min(1, (t - 1) / s));
      this._norm = Math.min(1, t);
    }
    move(n) {
      const s = this.overShare();
      if (!s) return super.move(n);
      const t = Math.max(0, Math.min(1, n)) * (1 + s);
      this._over = Math.max(0, Math.min(1, (t - 1) / s));
      super.move(Math.min(1, t));
    }
    render() {
      if (this.getAttribute('variant') === 'lettered') return this.lettered();
      const f = this.norm, slim = this.getAttribute('variant') === 'slim';
      const top = num(this, 'track-top', 5), len = num(this, 'track-h', 64);
      this.textContent = '';
      if (this.getAttribute('hue')) this.style.setProperty('--cs-meter-fill', colourCss(this.getAttribute('hue')));
      const thumb = lookMeasure(this, 'faderThumbSize', 0); // a look's faderThumbSize: the slim thumb's size, its travel inside the track
      if (slim) this.append(h('span', { class: 'cs-track', style: `top:${top}px;height:${len}px` }, [h('i', { style: `height:${f * 100}%` })]),
        h('span', { class: 'cs-dot-thumb', style: `top:${thumb ? top + (len - thumb) * (1 - f) : top + len * (1 - f) - 7}px` }));
      if (slim) { if (this.hasAttribute('level')) this.append(h('span', { class: 'cs-meter cs-one', style: `top:${top}px;height:${len}px` }, [h('i', { style: `--cs-level:${num(this, 'level', 0) * 100}%` })])); }
      else this.append(h('span', { class: 'cs-track', style: `top:${top}px;height:${len}px` }), h('span', { class: 'cs-thumb', style: `top:${(top + len * (1 - f) - 5).toFixed(1)}px` }),
        h('span', { class: 'cs-meter', style: `top:${top + 4}px;height:${len - 4}px` }, [h('i', { style: `--cs-level:${num(this, 'level', 0) * 100}%` }), h('i', { style: `--cs-level:${num(this, 'level', 0) * 100}%` })]));
      this.append(h('span', { class: 'cs-name', text: this.label, style: `top:${top + len + lookMeasure(this, 'faderNameGap', 4)}px` }),
        h('span', { class: 'cs-value', text: this.text, style: `top:${top + len + lookMeasure(this, 'faderValueGap', 17)}px` }));
    }
    /* variant="lettered" (0.25.0, the designer's): a groove 79 long filled to the value, four ticks, a dark cap with its
       letter (letter="A", "B", "Fx", "Vol"), the meter's glass window beside it (level= 0 to 1, two bars, a peak mark),
       the value under them. The groove filled to the value as every fader's, amber only past the setting's top (the old
       panel's, TopCard.cpp drawFaderMoving); while it is, the fader carries boost (a state it sets itself: Volume
       boosted over 0 dB). With over-share the ticks are the setting's top (strong) and its quarters below it, so they
       follow the share; at 0.25 they land on the fifths. An idle fader's travel and value pale, its meter's window as
       dark as ever (kit.css).
       The groove sits 6 inside the travel's top and foot, and the ticks and the cap are placed in shares of it
       (calc), so a page that gives the travel and the window another height (height: auto) has the fader drawn at
       that height; at the stylesheet's 91 they land on the same pixels. Its drawing is made once and made anew only
       when its letter, its share over the top or its hue change; a new value moves the fill, the boost, the cap, the
       meter and the words in place (letteredAt), each only where it changed, the words checked against what the
       fader shows (a page's own words there are put back). */
    lettered() {
      const s = this.overShare(), top = 1 / (1 + s), letter = this.getAttribute('letter') || this.label.slice(0, 3);
      const shape = JSON.stringify([s, letter, this.getAttribute('hue')]), was = this._drawn;
      if (was && was.lettered && was.shape === shape && was.travel.parentNode === this) { this.letteredAt(was); return; }
      this.textContent = '';
      if (this.getAttribute('hue')) this.style.setProperty('--cs-hue', colourCss(this.getAttribute('hue'))); // its meter's bars (Volume's green)
      const along = (y, less) => `calc(${6 - less}px + (100% - 12px) * ${((y - 6) / 79).toFixed(4)})`;
      const fill = h('i'), shade = h('b'), groove = h('span', { class: 'cs-groove' }, [fill, shade]);
      const ticks = (s ? [4, 3, 2, 1].map((k) => 6 + Math.round((1 - top * k / 4) * 79)) : [22, 38, 53, 69])
        .map((y, i) => h('span', { class: 'cs-tick' + (i === 0 && s ? ' cs-zero' : ''), style: `top:${along(y, 0)}` }));
      const cap = h('span', { class: 'cs-cap', text: letter });
      const bars = [0, 1].map(() => ({ el: h('span', { class: 'cs-mbar' }, [h('i')]), mark: null }));
      const travel = h('span', { class: 'cs-travel' }, [groove, ...ticks, cap]), words = h('span', { class: 'cs-value' });
      this.append(travel, h('span', { class: 'cs-window' }, bars.map((b) => b.el)), words);
      this._drawn = { lettered: true, shape, travel, groove, fill, shade, over: null, cap, bars, words, s, top, along, lv: null };
      this.letteredAt(this._drawn);
    }
    letteredAt(d) {
      const set = (e, k, v) => { if (e.style[k] !== v) e.style[k] = v; };
      const f = this.norm, pc = (x) => (x * 100).toFixed(2) + '%', boost = d.s > 0 && f > d.top;
      if (this.hasAttribute('boost') !== boost) this.toggleAttribute('boost', boost);
      set(d.fill, 'height', pc(f));
      if (boost) {
        if (!d.over) d.groove.insertBefore(d.over = h('u', { class: 'cs-over' }), d.shade);
        set(d.over, 'bottom', pc(d.top)); set(d.over, 'height', pc(f - d.top));
      } else if (d.over) { d.over.remove(); d.over = null; }
      set(d.cap, 'top', d.along(6 + +((1 - f) * 79).toFixed(1), 6));
      const lv = num(this, 'level', 0) * 100;
      if (d.lv !== lv) {
        d.lv = lv;
        [[lv, lv + 9], [lv - 7, lv + 2]].forEach(([pct, pk], i) => {
          const b = d.bars[i];
          b.el.firstChild.style.height = Math.max(0, pct) + '%';
          if (pct > 0) { if (!b.mark) b.el.append(b.mark = h('b')); b.mark.style.bottom = pk + '%'; } else if (b.mark) { b.mark.remove(); b.mark = null; }
        });
      }
      const text = String(this.text ?? '');
      if (d.words.textContent !== text) d.words.textContent = text;
    }
  }

  /* cs-slider: the designer's sideways slider (0.25.0): its name, a groove 64 long filled white to the value (from the
     middle for a setting either side of zero), its ticks, a dark cap with a white line, the value after it. width= the
     value's room. The groove, its fill, ticks and cap are placed in shares of the travel (web page, 26 December), so a
     page may widen the travel (kit.css: 76 wide, a groove of 64) and all follow; at 76 they land where they did. */
  class Slider extends Valued(Base) {
    build() { this.wire(false); }
    render() {
      const f = this.norm, mid = this.bipolar, p = (v) => (100 * v).toFixed(3) + '%';
      this.textContent = '';
      const fill = mid ? `left:${p(Math.min(0.5, f))};width:${p(Math.abs(f - 0.5))}` : `left:0;width:${p(f)}`;
      const ticks = (mid ? [[16, ''], [31.5, ' cs-zero'], [48, '']] : [[12.8, ''], [25.6, ''], [38.4, ''], [51.2, '']]).map(([t, c]) => h('span', { class: 'cs-tick' + c, style: `left:calc(6px + (100% - 12px) * ${t / 64})` }));
      this.append(h('span', { class: 'cs-name', text: this.label }),
        h('span', { class: 'cs-travel' }, [h('span', { class: 'cs-groove' }, [h('i', { style: fill }), h('b')]), ...ticks, h('span', { class: 'cs-cap', style: `left:calc((100% - 12px) * ${f})` })]),
        h('span', { class: 'cs-value', text: this.text, style: this.getAttribute('width') ? `min-width:${num(this, 'width', 36)}px` : null }));
    }
  }

  /* cs-readout: a value in a dark well, dragged sideways (Balance, Detune, Spread), its name before it (nameless: not drawn, for a value that says what it is, a sample's name; the name stays its hint's); bare draws the
     well alone (a value pill); width= the well's width, width="auto" as wide as its words up to the look's
     readoutMax (kit.css), a longer text cut there with an ellipsis (the whole in its hint). Given less room than that
     (a box narrower than it, a large view's cell) the well gives way, its name kept whole. room() is its whole width,
     name and well, for a row that places it (a card's). */
  class Readout extends Valued(Base) {
    build() { this.wire(false); }
    render() {
      const f = this.norm, mid = this.bipolar, auto = this.getAttribute('width') === 'auto', w = auto ? 58 : num(this, 'width', 58);
      const lo = mid ? Math.min(0.5, f) : 0, hi = mid ? Math.max(0.5, f) : f;
      this.textContent = '';
      if (!this.hasAttribute('bare') && !this.hasAttribute('nameless')) this.append(h('span', { class: 'cs-name', text: this.label }));
      this.append(h('span', { class: 'cs-well', style: auto ? 'width:auto' : `width:${w}px` }, [h('span', { class: 'cs-words', text: this.text }), this.hasAttribute('bare') ? null : h('i', { style: `left:${4 + (w - 8) * lo}px;width:${Math.max(1.5, (w - 8) * (hi - lo))}px` })]));
      // new words of another width in a card: the card places its row again (not while the card itself draws)
      const card = this._roomUsed !== undefined && this.closest('cs-card');
      if (card && !card._drawing && card.render && this.room() !== this._roomUsed) card.render();
    }
    /* Its whole width: the name, the gap and the well (an auto well its words and padding, up to its max-width), from
       its styles and its words' widths on a canvas, no layout read; null while it has no styles (not in a page). */
    room() {
      const name = this.querySelector(':scope > .cs-name'), well = this.querySelector(':scope > .cs-well');
      if (!well) return null;
      const ws = getComputedStyle(well);
      if (!ws.fontSize) return null;
      const px = (v) => parseFloat(v) || 0;
      const pad = px(ws.paddingLeft) + px(ws.paddingRight), border = ws.boxSizing === 'border-box';
      let w = px(well.style.width) + (border ? 0 : pad);
      if (well.style.width === 'auto') {
        w = textWidth(ws, this.text) + pad;
        if (ws.maxWidth.endsWith('px')) w = Math.min(w, px(ws.maxWidth) + (border ? 0 : pad));
      }
      return Math.ceil(w + (name ? textWidth(getComputedStyle(name), this.label) + px(getComputedStyle(this).columnGap) : 0));
    }
  }
  // a text's width in an element's font (its computed style), measured once per font and text on a canvas
  const textWidths = new Map();
  let textPen = null;
  function textWidth(cs, text) {
    const font = `${cs.fontStyle} ${cs.fontWeight} ${cs.fontSize} ${cs.fontFamily}`, spacing = cs.letterSpacing === 'normal' ? '0px' : cs.letterSpacing;
    const key = font + '\n' + spacing + '\n' + text;
    let w = textWidths.get(key);
    if (w === undefined) {
      textPen = textPen || document.createElement('canvas').getContext('2d');
      textPen.font = font;
      if ('letterSpacing' in textPen) textPen.letterSpacing = spacing;
      textWidths.set(key, w = textPen.measureText(String(text ?? '')).width);
    }
    return w;
  }
  if (typeof document !== 'undefined' && document.fonts && document.fonts.addEventListener) document.fonts.addEventListener('loadingdone', () => textWidths.clear());

  /* cs-amount: a modulation amount as a short bar that fills left or right from its middle, the destination and the
     signed amount under it (a Matrix row's amount: setting="pA.mod1.amount"). */
  class Amount extends Valued(Base) {
    build() { this.wire(false); }
    get bipolar() { return true; }
    render() {
      const f = this.norm, w = num(this, 'width', 96);
      const lo = Math.min(0.5, f), hi = Math.max(0.5, f);
      this.textContent = '';
      this.style.width = w + 'px';
      this.append(h('span', { class: 'cs-bar' }, [h('i', { style: `left:${lo * 100}%;width:${(hi - lo) * 100}%` }), h('b')]),
        h('span', { class: 'cs-name', text: this.label }), h('span', { class: 'cs-value', text: this.text }));
    }
  }

  /* cs-switch: a switch. Plain: a lamp and its words (On, Hold), on when lit. variant="pair": options side by side
     ("A|B"), value= or state="key" (it sets and follows that state). variant="pill": an upright pill of two or three
     positions (options="On|Off", "Cutoff|Pitch|Pitch 2") with its name and value under it, as a knob's; labels= letters
     the options (state="arp" options="on|off" labels="On|Off"). variant="lamp": the Play view's round Learn button
     (0.29.0, ArpBox.cpp paintLearn): a 22 lamp with an 8 dot, its name 14 under it; on (listening) lights the dot in the
     arp's blue, blinking; idle dims it; line="19" draws the line from the lamp's right to the knob it serves. */
  class Switch extends Base {
    build() {
      this._label = this.textContent.trim();
      this.addEventListener('click', ev => {
        const v = this.getAttribute('variant');
        if (v === 'pair' || v === 'pill') {
          const opts = this.options;
          const o = ev.target.closest('[data-o]');
          const next = o ? o.dataset.o : opts[(opts.indexOf(this.current) + 1) % opts.length];
          this.setAttribute('value', next);
          if (this.hasAttribute('state')) { setState(this.panel, this.getAttribute('state'), next); refreshState(this.panel); }
          this.render();
          return;
        }
        if (!this.hasAttribute('sets')) { this.toggleAttribute('on'); this.render(); }
      });
    }
    get setting() { return settingFor(this); }
    get options() { const s = this.setting; return (this.getAttribute('options') || (s && s.choices ? s.choices.join('|') : this.getAttribute('variant') === 'pill' ? 'On|Off' : 'A|B')).split('|'); }
    get current() { return this.hasAttribute('state') ? this.panel.getAttribute(this.getAttribute('state')) : this.getAttribute('value') || (this.setting && this.setting.choices ? formatValue(this.setting, this.setting.default) : this.options[0]); }
    get label() { return this.getAttribute('name') || shownName(this.setting) || this._label; }
    /* an option's words: labels= in the options' order, else the option itself */
    shown(o) { const words = (this.getAttribute('labels') || '').split('|'), j = this.options.indexOf(o); return (j >= 0 && words[j]) || o; }
    /* shorts= the options' short forms ("Ping|Spectr."), each shown in place of its whole words only where these are
       wider than their room: the column beside the pill (its place, a card's pitch by its span, else the switch's own
       width, less the pill and its gap), and the value line under it (the place). Measured on a canvas from the
       styles, no layout read; without styles (not in a page) the whole words stay. */
    fitWords(opts, labels, value, i) {
      const shorts = (this.getAttribute('shorts') || '').split('|');
      if (!shorts.some(Boolean)) return;
      const cs = getComputedStyle(this), px = (v) => parseFloat(v) || 0;
      if (!cs.fontSize) return;
      const card = this.closest('cs-card');
      const place = card ? num(card, 'pitch', measure('effectsRow::pitch', 54)) * num(this, 'span', 1) : px(cs.width);
      const column = place - px(cs.getPropertyValue('--cs-pill-w')) - px(cs.getPropertyValue('--cs-pill-gap'));
      const fit = (el, j, room) => { if (shorts[j] && textWidth(getComputedStyle(el), el.textContent) > room) el.textContent = shorts[j]; };
      [...labels.children].forEach((el, j) => fit(el, j, column));
      fit(value, i, place);
    }
    hintText() { const v = this.getAttribute('variant'); return `${this.label}: ${v && v !== 'lamp' ? this.shown(this.current) : this.hasAttribute('on') ? 'On' : 'Off'}${this.hasAttribute('new') ? ' · new: ' + this.getAttribute('new') : ''}`; }
    render() {
      const v = this.getAttribute('variant');
      this.textContent = '';
      if (v === 'pair') {
        const words = (this.getAttribute('labels') || '').split('|');
        this.options.forEach((o, j) => this.append(h('span', { 'data-o': o, class: o === this.current ? 'cs-on' : '', text: words[j] || o })));
        return;
      }
      if (v === 'pill') {
        const opts = this.options, i = Math.max(0, opts.indexOf(this.current)), n = opts.length;
        // a look's pill2Height, pill3Height, pillInset and pillDot size the pill and its dot's travel
        const hh = n === 2 ? lookMeasure(this, 'pill2Height', 34) : lookMeasure(this, 'pill3Height', 46), inset = lookMeasure(this, 'pillInset', 3), dot = lookMeasure(this, 'pillDot', 10) + (lookMeasure(this, 'pillDot', 0) ? 0 : 2);
        if (this.getAttribute('hue')) this.style.setProperty('--cs-hue', colourCss(this.getAttribute('hue')));
        else this.style.removeProperty('--cs-hue');
        const pill = h('span', { class: 'cs-pill', style: `height:${hh}px` }, [h('i', { style: `top:${inset + i * (hh - 2 * inset - dot) / (n - 1)}px;left:${lookMeasure(this, 'pillDotX', 2)}px;width:${lookMeasure(this, 'pillDot', 10)}px;height:${lookMeasure(this, 'pillDot', 10)}px` })]);
        const labels = h('span', { class: 'cs-opts', style: `height:${hh}px` }, opts.map((o, j) => h('span', { 'data-o': o, class: j === i ? 'cs-on' : '', text: this.shown(o) })));
        const value = h('span', { class: 'cs-value', text: this.shown(this.current) });
        this.append(h('span', { class: 'cs-pill-box' }, [pill, labels]), h('span', { class: 'cs-name', text: this.label }), value);
        this.fitWords(opts, labels, value, i);
        return;
      }
      if (v === 'lamp') {
        const line = num(this, 'line', 0);
        this.append(h('span', { class: 'cs-lamp' }), h('span', { class: 'cs-name', text: this.label }), line ? h('span', { class: 'cs-line', style: `width:${line}px` }) : null);
        return;
      }
      this.append(h('span', { class: 'cs-lamp' }), document.createTextNode(this._label));
    }
  }

  /* cs-button: a flat button; variant="ink" the filled one, "dashed" a dashed outline, "dark" the top bar's; small, dim. */
  class Button extends Base {}
  /* cs-tab: a tab; with sets="tab:layer layer:A" it shows chosen while that state holds; tag="Solo" a tag after its name. */
  class Tab extends Base {
    build() { if (this.getAttribute('tag')) this.append(h('span', { class: 'cs-tag', text: this.getAttribute('tag') })); }
  }
  /* cs-tabrow: the row under the top strip with the lid open: tabs, read-outs, the other layer's box, the buttons. */
  class TabRow extends Base {}

  /* cs-pinned: the Pinned strip: its name tag and eight cs-pin; variant="slots" sets each on a flat plate of its own. */
  class Pinned extends Base { build() { this.prepend(h('span', { class: 'cs-label', text: this.getAttribute('name') || 'Pinned' })); } }

  /* cs-pin: one of the eight places. kind="pin" (a setting: setting=, its tag the setting's place, as "A · Ladder", in its
     section's colour: section=), "macro" (name=, colour=, tag="Macro · 2 settings", a drag handle), "default" (5 to 8 free:
     Glide, Brightness, Space, Volume, a dashed Default tag) or "free" (a dashed +). number="cap" draws its number on the
     knob's cap instead of at its corner; closable adds a × at its top right (0.29.0, the macro's drag handle at its bottom
     right). The tag letters a module's short name, as the app's pinned row does: "A · Ladder" reads "A · Ldr". */
  const PIN_SHORT = { 'Wavetable': 'Wave', 'String': 'Str', 'Sample': 'Smpl', 'Ladder': 'Ldr', 'Crusher': 'Crush', 'Folder': 'Fold', 'Saturator': 'Sat',
    'Formant': 'Form', 'Distortion': 'Dist', 'Phaser': 'Phsr', 'Flanger': 'Flngr', 'Chorus': 'Cho', 'Vintage Chorus': 'V Cho', 'Delay': 'Dly',
    'Reverb': 'Rev', 'Compressor': 'Comp', 'Stutter': 'Stut', 'Tremolo': 'Trem', 'Source': 'Src' };
  function shortTag(tag) {
    const at = tag.indexOf(' · ');
    if (at < 0) return tag;
    const head = tag.slice(0, at + 3), m = /^(.*?)( \d+)?$/.exec(tag.slice(at + 3));
    return PIN_SHORT[m[1]] ? head + PIN_SHORT[m[1]] + (m[2] || '') : tag;
  }
  class Pin extends Valued(Base) {
    build() { this.wire(true); }
    get section() {
      if (this.getAttribute('section')) return this.getAttribute('section');
      const id = this.getAttribute('setting') || '';
      return slotKind(id.split('.').slice(0, 2).join('.')) || '';
    }
    get tag() {
      if (this.getAttribute('tag') !== null) return this.getAttribute('tag');
      const kind = this.getAttribute('kind') || 'pin';
      if (kind === 'default') return 'Default';
      const id = this.getAttribute('setting') || '';
      const m = /^p([AB])\.(\w+)\./.exec(id);
      return m ? `${m[1]} · ${m[2].toUpperCase()}` : '';
    }
    render() {
      const kind = this.getAttribute('kind') || 'pin', n = this.getAttribute('n') || '';
      const onCap = this.getAttribute('number') === 'cap';
      const colour = colourCss(this.getAttribute('colour')) || (kind === 'macro' ? `var(--cs-macro${n}, var(--cs-ink))` : this.section ? arcOf(this.section) : 'var(--cs-ink)');
      const tagColour = colourCss(this.getAttribute('colour'), 'tag') || (kind === 'macro' ? colour : this.section ? tagOf(this.section) : 'var(--cs-tab-on)');
      this.style.setProperty('--cs-hue', colour);
      this.style.setProperty('--cs-tag-hue', tagColour);
      this.textContent = '';
      if (!onCap) this.append(h('span', { class: 'cs-n', text: n }));
      if (kind === 'free') { this.append(h('span', { class: 'cs-plus', part: `macro.${n}.pick` }, [onCap ? h('b', { text: n }) : '+'])); return; }
      const pv = this.panel && this.panel._look && this.panel._look.knobVariants && this.panel._look.knobVariants.pin; // a look's knobVariants.pin draws the eight knobs
      this.append(h('cs-knob', { hue: colour, norm: String(this.norm), pin: onCap ? n : null, idle: this.hasAttribute('idle') ? this.getAttribute('idle') : null, generated: '', variant: pv ? 'pin' : null }));
      if (kind === 'macro') this.append(h('span', { class: 'cs-handle', part: `macro.${n}.handle` }));
      const tag = shortTag(this.tag);
      if (tag && onCap) this.append(h('span', { class: 'cs-tag cs-tag-top', text: tag }));
      this.append(h('span', { class: 'cs-pname', part: `macro.${n}.name`, text: this.label }), h('span', { class: 'cs-pvalue', text: this.text }));
      if (tag && !onCap) this.append(h('span', { class: 'cs-tag' + (kind === 'default' ? ' cs-dashed' : kind === 'macro' ? ' cs-dark' : ''), text: tag }));
      if (this.hasAttribute('closable')) {
        const x = h('span', { class: 'cs-x', text: '×', hint: 'Unpin: the place turns free' });
        x.addEventListener('click', ev => { ev.stopPropagation(); this.setAttribute('kind', 'free'); this.render(); });
        this.append(x);
      }
    }
  }

  /* ---------------------------------------------------------------------------------------------- lanes and cards */

  /* cs-lanes: the lid open's lanes, wrapped in rows 8 apart. cs-closed: the lid closed's row of lanes. */
  class Lanes extends Base {}
  class Closed extends Base {}

  /* cs-lane: a section of cards with its upright name tag. kind= sources, filters, effects, master, ampenv, filterenv,
     modulation (the lid open's), sounds, arp, voices, chord (the lid closed's), or any name with section= for its colours;
     name= the tag's words. A click on the tag folds every card in it, or unfolds them when all are folded. The tag goes
     grey (the lane's idle colour) while no card in it is on, as the app's. */
  const LANES = {
    sources: ['Sources', 'source'], filters: ['Filters', 'filter'], effects: ['Fx', 'effect'], master: ['Master fx', 'effect'],
    ampenv: ['Amp env', 'envelope'], filterenv: ['Filter env', 'envelope'], modulation: ['Mods', 'modulation'],
    sounds: ['Sounds', 'sounds'], arp: ['Arp', 'arp'], voices: ['Voices', 'voices'], chord: ['Chord', 'chord']
  };
  const CLOSED_LANES = new Set(['sounds', 'arp', 'voices', 'chord']);
  class Lane extends Base {
    build() {
      const kind = this.getAttribute('kind') || '';
      const d = LANES[kind];
      if (!d && !this.getAttribute('section')) problem(this, `cs-lane kind="${kind}": no such lane; kinds: ${Object.keys(LANES).join(', ')}; or give section= and name=`);
      this._section = sectionName(this.getAttribute('section') || (d ? d[1] : 'sounds'));
      this._closedLane = CLOSED_LANES.has(kind) || this.hasAttribute('closed');
      if (this._closedLane) this.setAttribute('closed', '');
      if (SECTIONS[this._section] && SECTIONS[this._section].plain) this.setAttribute('data-plain', '');
      this._tag = h('span', { class: this._closedLane ? 'cs-label' : 'cs-strip' });
      this.prepend(this._tag);
      if (!this._closedLane) this._tag.addEventListener('click', () => this.fold());
      this.style.setProperty('--cs-hue', arcOf(this._section));
      this.style.setProperty('--cs-tag-hue', tagOf(this._section));
      this.style.setProperty('--cs-lane-ground', `var(--cs-ground-${this._section})`);
      this.style.setProperty('--cs-lane-image', `var(--cs-img-lane-${this._section}, var(--cs-img-lane, none))`);
      if (!this._closedLane && kind !== 'modulation') {
        const box = h('div', { class: 'cs-cards' });
        while (this.childNodes.length > 1) box.append(this.childNodes[1]);
        this.append(box);
      }
    }
    render() {
      const d = LANES[this.getAttribute('kind')];
      const layer = this.panel ? this.panel.getAttribute('layer') || 'A' : 'A';
      this._tag.textContent = (this.getAttribute('name') || (d ? d[0] : '')).replace('{layer}', layer);
      this.setAttribute('aria-label', this._tag.textContent); // its name as shown ("Layer B"), for the tools
      this._tag.setAttribute('hint', this._closedLane ? this._tag.textContent : `${this._tag.textContent}: a click folds every card in it, or unfolds them`);
      const cards = [...this.querySelectorAll('cs-card')].filter(c => !c.hidden && c.getAttribute('kind') !== 'envelope' && !/^p[AB]\.env/.test(slotPrefix(c.getAttribute('slot') || '')));
      const idle = this.hasAttribute('idle') || (cards.length > 0 && cards.every(c => c.hasAttribute('off')) && !['ampenv', 'filterenv', 'modulation'].includes(this.getAttribute('kind')));
      this.toggleAttribute('data-idle', idle);
    }
    fold() {
      const cards = [...this.querySelectorAll('cs-card')].filter(c => !c.hasAttribute('nofold') && c._kind !== 'envelope');
      const folded = cards.every(c => c.size === 'folded');
      for (const c of cards) c.size = folded ? 'normal' : 'folded';
    }
  }

  /* cs-card: one slot. type= the module type ("VA", "Ladder"; "Amp EG" and "EG" for the envelope cards); slot= its place
     ("A.G1" or pA.g1, "A.P1", "A.I1", "M.F1", "A.AMP", "A.EG") binds its knobs to the slot's settings; size= folded,
     normal or all; knobs= how many controls it shows at normal size; values="Shape=Saw; Level=0.85" sets them by name.
     Without control children the card makes its knobs from modules.json in the card's order (cardKnobs); with them it
     lays out its own: cs-knob, cs-switch variant="pill", cs-amount, cs-readout and cs-sep (a hair line), left to right
     at pitch=. Its picture: picture= (wave, lowpass, env, lfo ...), from its values; picture-w, -h, -x, -y place it;
     picture="none" leaves it out. Children with slot="head" go in its head, slot="under" under its picture;
     fold-button adds "‹ Fold" there. arrows="two" (the app's bigger and smaller), "one" (a single › at a hair line),
     "none". Clicks: the bigger arrow grows it (folded to normal, normal to all settings), the smaller shrinks it; a click
     on it makes it the card in hand (chosen); its dot switches it on or off (off). */
  const ROW_ITEMS = 'cs-knob, cs-switch[variant="pill"], cs-amount, cs-readout, cs-sep';
  // what a source card shows after its cardKnobs (MainKnobs.cpp; modules.json lists only the first four)
  const SOURCE_NEXT = { VA: ['Level', 'Pan', 'Unison', 'Detune'] };
  class Card extends Base {
    build() {
      const type = this.getAttribute('type') || '';
      this._prefix = slotPrefix(this.getAttribute('slot') || '');
      const slotK = slotKind(this._prefix);
      const isEnv = /^(amp eg|eg|envelope)$/i.test(type) || slotK === 'envelope';
      this._kind = this.getAttribute('kind') || (isEnv ? 'envelope' : slotK || (typeOf(type) ? typeOf(type).kind : 'source'));
      this._section = sectionName(this._kind);
      const facts = isEnv ? null : typeOf(type, slotK && !['envelope', 'layerLfo', 'lfo'].includes(slotK) ? slotK : null);
      if (type && !facts && !isEnv && !this.hasAttribute('new') && SECTIONS[this._section] && ['source', 'filter', 'effect'].includes(this._section)) {
        const names = typeNames(slotK || this._kind);
        problem(this, `cs-card type="${type}" is not a ${slotK || this._kind} type in modules.json; nearest: ${nearest(type, names.length ? names : [...IX.type.keys()].map(k => k.split(':')[1])).join(', ')}`);
      }
      this._facts = facts;
      const values = {};
      // "Size=0.88 (3.5 s)": the value, and in brackets the words shown where the facts give no way to letter them
      const texts = {};
      for (const part of (this.getAttribute('values') || '').split(';')) {
        const i = part.indexOf('=');
        if (i <= 0) continue;
        const name = part.slice(0, i).trim(), m = /^(.*?)\s*\((.*)\)\s*$/.exec(part.slice(i + 1).trim());
        values[name] = m ? m[1] : part.slice(i + 1).trim();
        if (m) texts[name] = m[2];
      }
      this._texts = texts;
      this._values = values;
      let items = [...this.querySelectorAll(':scope > ' + ROW_ITEMS.split(', ').join(', :scope > '))];
      if (!items.length && (facts || isEnv)) items = this.makeKnobs(facts, values);
      else for (const k of items) {
        this.meta(k);
        const s = settingFor(k);
        const key = [k.getAttribute('name'), shownName(s), shownName(s, true)].find(n => n && values[n] !== undefined);
        if (key && !k.hasAttribute('value')) { k.setAttribute('value', values[key]); if (texts[key]) k.setAttribute('text', texts[key]); }
      }
      this._items = items;
      this._head = [...this.querySelectorAll(':scope > [slot="head"]')];
      this._under = [...this.querySelectorAll(':scope > [slot="under"]')];
      // the fold button: "‹ Fold" under the picture with fold-button; folded, every card that folds shows it as "Open ›"
      if (this.hasAttribute('fold-button') || !(this.hasAttribute('nofold') || isEnv || this.getAttribute('kind') === 'modulation')) {
        this._foldButton = h('cs-button', { small: true, slot: 'under', part: this._prefix ? `card.${this.code()}.shrink` : null }, [this.getAttribute('fold-button') || '‹ Fold']);
        this._foldButton.addEventListener('click', ev => { ev.stopPropagation(); this.size = this.size === 'folded' ? 'normal' : 'folded'; });
        this._under.unshift(this._foldButton);
      }
      this.style.setProperty('--cs-hue', colourCss(this.getAttribute('hue')) || arcOf(this._section));
      this.style.setProperty('--cs-hue-well', colourCss(this.getAttribute('hue'), 'well') || wellOf(this._section));
      this.style.setProperty('--cs-hue-on', 'var(--cs-hue)'); // what an off card's arcs fall back to when its look names no offArc
      this.style.setProperty('--cs-hue-well-on', 'var(--cs-hue-well)');
      if (!this.hasAttribute('size')) this.setAttribute('size', 'normal');
      // its parts, in a plate that an opened card can move left
      const code = this.code();
      this._in = h('div', { class: 'cs-in' });
      this._dot = this.hasAttribute('nodot') || (isEnv && !this.hasAttribute('dot')) ? null : h('span', { class: 'cs-dot', part: code ? `card.${code}.lamp` : null, hint: 'On or off' });
      if (this._dot) this._dot.addEventListener('click', ev => { ev.stopPropagation(); this.toggleAttribute('off'); const l = this.closest('cs-lane'); if (l) l.render(); });
      this._title = h('span', { class: 'cs-title', part: code ? `card.${code}.type` : null });
      if (this.getAttribute('menu')) this._title.setAttribute('shows', this.getAttribute('menu'));
      this._x = isEnv || this.hasAttribute('noclose') ? null : h('span', { class: 'cs-x', text: '×', part: code ? `card.${code}.clear` : null, hint: 'Clear this slot' });
      if (this._x) this._x.addEventListener('click', ev => { ev.stopPropagation(); this.hidden = true; const l = this.closest('cs-lane'); if (l) l.render(); });
      this._pic = h('div', { class: 'cs-screen' });
      const glyph = this.getAttribute('arrow'); // arrow="›": the single arrow as a letter in place of the drawn one
      this._grow = h('span', { class: 'cs-arrow cs-grow' + (glyph ? ' cs-glyph' : ''), part: code ? `card.${code}.grow` : null }, [glyph || this.arrowSvg(true)]);
      this._shrink = h('span', { class: 'cs-arrow cs-shrink', part: code ? `card.${code}.shrink` : null }, [this.arrowSvg(false)]);
      this._grow.addEventListener('click', ev => {
        ev.stopPropagation();
        if (this.getAttribute('more') === 'side') { this.size = this.size === 'all' ? 'normal' : 'all'; return; }
        if (!this._grow.hasAttribute('dim')) this.step(1);
      });
      this._shrink.addEventListener('click', ev => { ev.stopPropagation(); if (!this._shrink.hasAttribute('dim')) this.step(-1); });
      this._sideLine = h('span', { class: 'cs-side-line' });
      this._hiddenMod = h('span', { class: 'cs-hidden-mod' });
      this._underBox = this._under.length ? h('div', { class: 'cs-under' }, this._under) : null;
      const headBox = this._head.length ? h('div', { class: 'cs-head-slot' }, this._head) : null;
      this._in.append(...[this._dot, this._title, this._x, headBox, this._pic, this._underBox, ...items, this._sideLine, this._grow, this._shrink].filter(Boolean));
      this.append(this._in);
      this.addEventListener('click', ev => {
        if (ev.target.closest('cs-knob, .cs-arrow, .cs-dot, .cs-x, cs-switch, cs-button, cs-amount, cs-readout, [shows]')) return;
        if (this.size === 'folded') { this.size = 'normal'; return; }
        if (this.hasAttribute('nochoose') || !this.panel) return;
        for (const c of this.panel.querySelectorAll('cs-card[chosen]')) if (c !== this) c.removeAttribute('chosen');
        this.setAttribute('chosen', '');
      });
    }
    code() { const s = this.getAttribute('slot') || ''; const m = /^p?([AB])\.(\w+)$/i.exec(s); return m ? `${m[1].toUpperCase()}.${m[2].toUpperCase() === 'AMP' ? 'AMPEG' : m[2].toUpperCase()}` : /^(?:M\.)?F\d$/i.test(s) ? 'M.' + s.replace(/^M\./i, '').toUpperCase() : s; }
    /* A slot's generic knob (pA.g1.p3) takes its type's name, range and unit (modules.json). */
    meta(k) {
      const id = k.getAttribute('setting');
      if (!id || !this._facts || !this._prefix || !id.startsWith(this._prefix + '.')) return;
      const leaf = id.slice(this._prefix.length + 1);
      const m = (this._facts.knobs || []).find(x => x.slot === leaf);
      if (m) k._meta = Object.assign({ id }, m);
    }
    /* The card's knobs, in the app's order: modules.json's cardKnobs first (what the card shows at its normal size), then
       for a source its Level and Pan (VA: Level, Pan, Unison, Detune, MainKnobs.cpp), then the type's other knobs, then a
       source's Key Track. An envelope card: Attack, Decay, Sustain, Release, then the envelope's other settings. */
    makeKnobs(facts, values) {
      const out = [];
      const code = this.code();
      const add = (id, meta, name) => {
        const el = h('cs-knob', { setting: id, generated: '', part: code ? `card.${code}.knob.${out.length + 1}` : null });
        if (F.settings && !IX.setting.has(id)) { el.removeAttribute('setting'); el.setAttribute('new', `${name}: settings.json has no ${id}`); el.setAttribute('name', name); }
        if (meta) el._meta = Object.assign({ id }, meta);
        const key = [name, meta && meta.lettered, LETTERED[name]].find(k => k && values[k] !== undefined);
        if (key) { el.setAttribute('value', values[key]); if (this._texts[key]) el.setAttribute('text', this._texts[key]); }
        this.append(el); out.push(el);
      };
      if (facts) {
        const knobs = facts.knobs || [];
        const source = this._kind === 'source';
        // 0.22.0: a filter's card in P1 shows Env second (modules.json firstSlotCardKnobs, the setting firstSlotEnv);
        // the knobs behind the arrow come from restKnobs where the facts have them
        const firstSlot = /\.p1$/.test(this._prefix || '') && (facts.firstSlotCardKnobs || []).length;
        const front = (firstSlot ? facts.firstSlotCardKnobs : facts.cardKnobs || []).filter(Boolean);
        const order = front.slice();
        const then = facts.restKnobs ? facts.restKnobs.slice() : source ? (SOURCE_NEXT[facts.type] || ['Level', 'Pan']) : [];
        for (const n of then.concat(knobs.map(k => k.name), source ? ['Key Track'] : [])) if (!order.includes(n)) order.push(n);
        this._normal = front.length;
        for (const name of order) {
          if (firstSlot && name === 'Env' && facts.firstSlotEnv) {
            const layer = (this._prefix.match(/^p([AB])\./) || [, 'A'])[1];
            add(facts.firstSlotEnv.replace(/^pA\./, `p${layer}.`), null, 'Env');
            continue;
          }
          const k = knobs.find(x => x.name === name || x.lettered === name);
          if (k) { add(`${this._prefix}.${k.slot}`, k, k.name); continue; }
          const x = IX.extras.get(String(name).toLowerCase());
          if (x) add(`${this._prefix}.${x.suffix}`, null, x.name);
          else add(`${this._prefix}.${name.toLowerCase()}`, null, name);
        }
        const names = out.flatMap(k => [k.label, k.wholeName]);
        const unknown = Object.keys(values).filter(n => !names.includes(n));
        if (unknown.length) problem(this, `values: ${unknown.join(', ')} not on a ${facts.shownName || facts.type} card; its settings: ${out.map(k => k.wholeName).join(', ')}`);
      } else {
        const list = [...IX.setting.values()].filter(s => s.id.startsWith(this._prefix + '.'));
        const first = ['attack', 'decay', 'sustain', 'release'];
        const rank = s => { const i = first.indexOf(s.id.split('.').pop()); return i < 0 ? 9 : i; };
        list.sort((a, b) => rank(a) - rank(b));
        for (const s of list) add(s.id, null, shownName(s));
        this._normal = 4;
      }
      return out;
    }
    arrowSvg(big) {
      const g = svgBox(10, 12);
      const w = big ? 3.4 : 2.9, hh = big ? 7.4 : 6.3, x0 = 5 - w / 2, x1 = 5 + w / 2;
      g.append(sv('path', { d: big ? `M${x0} ${6 - hh / 2} L${x1} 6 L${x0} ${6 + hh / 2}` : `M${x1} ${6 - hh / 2} L${x0} 6 L${x1} ${6 + hh / 2}`, fill: 'none', 'stroke-width': 1.6, 'stroke-linecap': 'round', 'stroke-linejoin': 'round', style: 'stroke:var(--cs-ink)' }));
      return g;
    }
    get size() { return this.getAttribute('size') || 'normal'; }
    set size(v) {
      if (v === 'all') { for (const c of document.querySelectorAll('cs-card[size="all"]')) if (c !== this) c.size = c._before || 'normal'; if (this.size !== 'all') this._before = this.size; }
      this.setAttribute('size', v);
    }
    static get observedAttributes() { return ['size', 'off', 'knobs', 'chosen']; }
    attributeChangedCallback(name) { if (this._built) { this.render(); if (name === 'off') { const l = this.closest('cs-lane'); if (l) l.render(); } } }
    where() {
      const code = this.code(), owner = code.split('.')[0];
      return (owner === 'M' ? 'Master · ' : owner === 'A' || owner === 'B' ? owner + ' · ' : '') + this.title_();
    }
    /* Its name: name=, else its type's shown name for its kind of slot; two cards of one type in a lane are "VA 1", "VA 2". */
    title_() {
      if (this.getAttribute('name')) return this.getAttribute('name');
      const f = this._facts, type = this.getAttribute('type') || '';
      const base = f ? (f.shownNames && f.shownNames[this._kind]) || f.shownName || type : type;
      const lane = this.closest('cs-lane') || this.parentElement;
      const same = lane ? [...lane.querySelectorAll('cs-card')].filter(c => (c.getAttribute('type') || '') === type && !c.getAttribute('name')) : [];
      return same.length > 1 ? `${base} ${same.indexOf(this) + 1}` : base;
    }
    step(dir) {
      const s0 = this.size, nofold = this.hasAttribute('nofold') || this._kind === 'envelope';
      if (dir > 0) this.size = s0 === 'folded' ? 'normal' : 'all';
      else this.size = s0 === 'all' ? (this._before && this._before !== 'all' ? this._before : 'normal') : nofold ? s0 : 'folded';
    }
    /* Where everything sits (Rack.cpp): the picture 68 by 70 at 9, 35; the first knob's middle 28 after it, 58 down;
       knobs 54 apart; 6 after the last knob's room, then the side column 14 wide: 84 + 54 a knob + 14. All settings:
       rows of up to 14, 76 apart and 8 more after the first, a hair line between. */
    geometry() {
      const pic = this.getAttribute('picture') === 'none' ? 0 : 1;
      const pw = pic ? num(this, 'picture-w', lookMeasure(this, 'cardPictureW', measure('windowMeasure::screenWidth', 68))) : 0;
      const px = num(this, 'picture-x', lookMeasure(this, 'cardPictureX', 9));
      const pitch = num(this, 'pitch', measure('effectsRow::pitch', 54));
      const side = num(this, 'side', this.getAttribute('arrows') === 'none' ? 0 : lookMeasure(this, 'cardSide', measure('effectsRow::tabWidth', 14)));
      // the first knob's room starts 1 after the picture (78), so a card is effectsRow::base (84) + a pitch a knob + the side;
      // a look's cardKnobX puts the first knob's middle there instead, cardKnobY its height, cardTail the room after the last
      const kx = this.hasAttribute('knob-x') ? num(this, 'knob-x', 0) : pic ? lookMeasure(this, 'cardKnobX', 0) : 0;
      // the column under the picture as wide as its widest button's words ("‹ Back to Layer A"), never narrower than
      // the picture; what it takes past the picture moves the controls along
      const uw = pic ? Math.max(pw, this.underRoom()) : 0;
      const left = (kx ? kx - pitch / 2 : pic ? px + pw + 1 : 0) + uw - pw;
      const y0 = num(this, 'knob-y', lookMeasure(this, 'cardKnobY', 58));
      const tail = num(this, 'tail', lookMeasure(this, 'cardTail', pic && px === 9 && pw === 68 ? measure('effectsRow::base', 84) - 78 : 6));
      // a readout its whole width (name and well, room()) with 6 either side, never less than its well's 58 room of old
      const widthOf = el => el.tagName === 'CS-SEP' ? num(el, 'width', 16) : el.tagName === 'CS-AMOUNT' ? num(el, 'width', 96) + 8
        : el.tagName === 'CS-READOUT' ? Math.max(num(el, 'width', 58), (el._roomUsed = el.room && el.room()) || 0) + 12
        : el.tagName === 'CS-KNOB' ? Math.max(pitch * num(el, 'span', 1), this.nameRoom(el)) : pitch * num(el, 'span', 1);
      const sideMore = this.getAttribute('more') === 'side';
      const controls = this._items.filter(i => i.tagName !== 'CS-SEP');
      const size = this.size;
      // folded (0.29.0): the card keeps its on/off button, its name, its picture and "Open ›" under it, as wide as the
      // picture with its margin either side (the app's 68); a card with no picture the facts' slim width
      if (size === 'folded') return { w: num(this, 'folded-w', pic ? px * 2 + uw : measure('effectsRow::slimWidth', 68)), places: [], under: uw };
      let shownList;
      if (size === 'all' && !sideMore) shownList = this._items;
      else {
        const order = (this.getAttribute('normal-knobs') || '').split(/\s+/).filter(Boolean).map(x => controls[Number(x) - 1]).filter(Boolean);
        const generated = controls.length && controls[0].hasAttribute('generated');
        const count = Math.min(controls.length, num(this, 'knobs', generated ? this._normal || controls.length : controls.length));
        const keep = new Set(order.length ? order : controls.slice(0, count));
        shownList = this._items.filter((el, i, all) => keep.has(el) || (el.tagName === 'CS-SEP' && all.slice(0, i).some(x => keep.has(x)) && all.slice(i + 1).some(x => keep.has(x))));
      }
      if (sideMore) { // more="side": the card keeps its normal controls; all settings shows the rest in a panel beside it
        const rest = this._items.filter(el => !shownList.includes(el) && el.tagName !== 'CS-SEP');
        const extra = [];
        if (size === 'all') {
          // more-x= the first one's middle in the panel, more-pitch= their distance, more-note= words after them ("+6 more")
          const mp = num(this, 'more-pitch', lookMeasure(this, 'cardMorePitch', pitch)), pad = num(this, 'more-pad', lookMeasure(this, 'cardMorePad', 16));
          let x = num(this, 'more-x', lookMeasure(this, 'cardMoreX', pad + mp / 2));
          for (const el of rest) { extra.push({ el, x, y: y0 }); x += mp; }
          this._moreNoteX = x - mp / 2 + lookMeasure(this, 'cardMoreNoteGap', mp / 2);
          this._moreW = Math.round(this.getAttribute('more-note') ? this._moreNoteX + num(this, 'more-note-w', 40) + pad : x - mp / 2 + pad);
        }
        let x = left;
        const places = shownList.map(el => { const w = widthOf(el); const p = { el, x: x + w / 2, y: y0 }; x += w; return p; });
        return { w: num(this, 'width', Math.round(Math.max(x + tail, this.titleRoom()) + side)), places, extra, rows: 1, rowStep: 76, hidden: rest.length, side, under: uw };
      }
      const rowsWanted = size === 'all' ? Math.ceil(shownList.filter(i => i.tagName !== 'CS-SEP').length / num(this, 'across', 14)) : num(this, 'rows', 1);
      const across = Math.ceil(shownList.filter(i => i.tagName !== 'CS-SEP').length / rowsWanted);
      const rowStep = num(this, 'row-step', size === 'all' ? 76 : 72);
      const places = []; let x = left, row = 0, inRow = 0, widest = 0;
      for (const el of shownList) {
        if (el.tagName !== 'CS-SEP' && inRow >= across) { widest = Math.max(widest, x); row++; inRow = 0; x = left; }
        const w = widthOf(el);
        places.push({ el, x: x + w / 2, y: y0 + rowStep * row + (size === 'all' && row > 0 ? 8 : 0) });
        x += w; if (el.tagName !== 'CS-SEP') inRow++;
      }
      widest = Math.max(widest, x);
      const w = num(this, 'width', Math.round(Math.max(widest + tail, this.titleRoom()) + side));
      return { w, places, rows: row + 1, rowStep, hidden: controls.length - places.filter(p => p.el.tagName !== 'CS-SEP').length, side, under: uw };
    }
    /* The card's room for its name, the side column left out: where the name starts (the title's left, the look's
       name-x), its text up to the look's cardNameMax (180), and the on/off dot's distance from the left edge after it;
       so a card never narrows below its name, and only a name longer than the cap is cut (kit.css ellipsis). Measured
       on a canvas once per name and look, 0 before styles. */
    titleRoom() {
      const t = this._title, look = this.panel && this.panel._look;
      if (!t || !t.textContent) return 0;
      const key = t.textContent + (this.hasAttribute('nodot') ? '|nodot' : '');
      if (this._titleRoom && this._titleRoom.key === key && this._titleRoom.look === look) return this._titleRoom.w;
      const cs = getComputedStyle(t);
      if (!cs.fontSize) return 0;
      const dot = parseFloat(getComputedStyle(this).getPropertyValue('--cs-card-dot-x')) || 9;
      const text = Math.min(textWidth(cs, t.textContent), lookMeasure(this, 'cardNameMax', 180));
      this._titleRoom = { key, look, w: Math.ceil((parseFloat(cs.left) || 0) + text + dot) };
      return this._titleRoom.w;
    }
    /* A knob's place for its name: the name's width and the look's cardNameGap (6) between it and the next, so two long
       names ("Op 3 Wave", "Op 4 Wave") never touch; measured on a canvas once per name and look, 0 before styles. */
    nameRoom(el) {
      const n = el.querySelector(':scope > .cs-name'), look = this.panel && this.panel._look;
      if (!n || !n.textContent) return 0;
      const key = n.textContent;
      if (el._nameRoom && el._nameRoom.key === key && el._nameRoom.look === look) return el._nameRoom.w;
      const cs = getComputedStyle(n);
      if (!cs.fontSize) return 0;
      el._nameRoom = { key, look, w: Math.ceil(textWidth(cs, n.textContent) + lookMeasure(this, 'cardNameGap', 6)) };
      return el._nameRoom.w;
    }
    /* The widest shown button under the picture: its words in its font and its padding, from its styles and the words'
       widths on a canvas, no layout read; 0 with none or before it has styles. A caller that changes a button's words
       renders the card again. */
    underRoom() {
      let w = 0;
      for (const b of this._under || []) {
        if (b.hidden) continue;
        const cs = getComputedStyle(b);
        if (!cs.fontSize) continue;
        const px = (v) => parseFloat(v) || 0;
        w = Math.max(w, Math.ceil(textWidth(cs, b.textContent.trim()) + px(cs.paddingLeft) + px(cs.paddingRight)));
      }
      return w;
    }
    render() {
      if (!this._in) return;
      this._drawing = true;
      try { this.draw(); } finally { this._drawing = false; }
    }
    draw() {
      for (const el of this._items) if (el._built && el.render) el.render(); // first: a readout's room is its drawing's
      const g = this.geometry(), size = this.size, light = this.light;
      this.hiddenCount = g.hidden > 0 ? g.hidden : 0; // its settings not shown now (a page offers them elsewhere)
      if (size !== 'all' || g.extra) this._normalW = g.w;
      this.style.width = (size === 'all' ? this._normalW || g.w : g.w) + 'px';
      this.toggleAttribute('data-folded-picture', size === 'folded');
      if (this._foldButton) {
        this._foldButton.textContent = size === 'folded' ? this.getAttribute('unfold-button') || 'Open ›' : this.getAttribute('fold-button') || '‹ Fold';
        this._foldButton.hidden = size !== 'folded' && !this.hasAttribute('fold-button');
      }
      if (this.getAttribute('height')) this.style.height = num(this, 'height', 114) + 'px';
      // the look's rules for a card: Ice letters the name in ink, Fresh in the section's colour (WP29); the on/off dot
      this.style.setProperty('--cs-card-name', 'var(--cs-ink)');
      this.style.setProperty('--cs-dot-edge', light ? 'var(--cs-card-dot-edge, var(--cs-ink))' : 'var(--cs-card-dot-edge, var(--cs-hue))'); // a look's cardDotEdge wins
      if (!this.hasAttribute('sub') && this._kind === 'envelope' && /env(\d)$/.test(this._prefix)) this.setAttribute('sub', 'Env ' + this._prefix.slice(-1)); // sub="" for none
      this.style.setProperty('--cs-dot-off', light ? 'var(--cs-plate)' : 'transparent');
      this._title.textContent = this.title_();
      if (this.getAttribute('sub')) this._title.append(h('i', { text: this.getAttribute('sub') }));
      if (!this._dot) this.setAttribute('nodot', '');
      // the picture
      const kind = this.getAttribute('picture') || PICTURE_OF[String(this.getAttribute('type') || '').toLowerCase()] || (this._kind === 'envelope' ? 'env' : this._kind === 'filter' ? 'lowpass' : 'wave');
      const pw = num(this, 'picture-w', lookMeasure(this, 'cardPictureW', measure('windowMeasure::screenWidth', 68))), ph = num(this, 'picture-h', lookMeasure(this, 'cardPictureH', measure('windowMeasure::screenHeight', 70)));
      const px = num(this, 'picture-x', lookMeasure(this, 'cardPictureX', 9)), py = num(this, 'picture-y', lookMeasure(this, 'cardPictureY', 35));
      this._pic.hidden = kind === 'none';
      Object.assign(this._pic.style, { left: px + 'px', top: py + 'px', width: pw + 'px', height: ph + 'px' });
      this._pic.dataset.w = pw; this._pic.dataset.h = ph;
      if (this._underBox) Object.assign(this._underBox.style, { left: px + 'px', top: (py + ph + lookMeasure(this, 'cardUnderGap', 4)) + 'px', width: (g.under || pw) + 'px' });
      this.repaint();
      // the controls
      for (const el of this._items) el.hidden = true;
      for (const p of g.places) { p.el.hidden = false; p.el.style.left = p.x + 'px'; p.el.style.top = (p.y - 22) + 'px'; if (this._in !== p.el.parentElement) this._in.insertBefore(p.el, this._sideLine); }
      // more="side": the rest in a panel of its own beside the card, more-note= words at its end ("+6 more")
      if (this._more) this._more.remove();
      this._more = null;
      if (g.extra && size === 'all') {
        this._more = h('div', { class: 'cs-more', style: `width:${this._moreW}px` });
        for (const p of g.extra) { p.el.hidden = false; p.el.style.left = p.x + 'px'; p.el.style.top = (p.y - 22) + 'px'; this._more.append(p.el); }
        if (this.getAttribute('more-note')) this._more.append(h('span', { class: 'cs-more-note', text: this.getAttribute('more-note'), style: `left:${this._moreNoteX}px;top:${g.places.length ? g.places[0].y : 40}px` }));
        this._in.append(this._more);
      }
      this.classList.toggle('cs-left', this._kind === 'envelope' || this.hasAttribute('grows-left'));
      this._in.querySelectorAll('.cs-sep-row').forEach(e => e.remove());
      if (size === 'all') for (let r = 1; r < g.rows; r++) this._in.append(h('span', { class: 'cs-sep-row', style: `top:${113 + g.rowStep * (r - 1)}px` }));
      // the arrows
      const arrows = this.getAttribute('arrows') || 'two';
      const nofold = this.hasAttribute('nofold') || this._kind === 'envelope';
      // folded: no arrows and no side column, "Open ›" opens it
      this._grow.hidden = arrows === 'none' || (arrows === 'one' && size === 'all' && !g.extra) || size === 'folded';
      this._shrink.hidden = arrows !== 'two' || size === 'folded';
      this._sideLine.hidden = arrows !== 'one';
      const growDim = g.extra ? false : size === 'all' || (size === 'normal' && g.hidden <= 0 && !this.hasAttribute('grows-always'));
      const shrinkDim = size === 'folded' || (size === 'normal' && nofold);
      this._grow.toggleAttribute('dim', growDim); this._shrink.toggleAttribute('dim', shrinkDim);
      const one = arrows === 'one';
      this._grow.style.top = (one ? (this.offsetHeight || 114) / 2 - 10 : num(this, 'grow-y', 50) - 10) + 'px';
      this._shrink.style.top = (num(this, 'shrink-y', 66) - 10) + 'px';
      if (one) { this._grow.style.width = g.side + 'px'; this._sideLine.style.right = g.side + 'px'; }
      // the name's room ends at the side column (kit.css: cut with an ellipsis there, the whole name in its hint)
      this.style.setProperty('--cs-card-side', (one && size !== 'folded' ? g.side : 0) + 'px');
      // the clear cross's column: the side column's own width, the look's where the card has none (kit.css .cs-x)
      this.style.setProperty('--cs-card-x-col', (g.side || lookMeasure(this, 'cardSide', measure('effectsRow::tabWidth', 14))) + 'px');
      this._title.setAttribute('hint', this._title.textContent);
      this._sideLine.hidden = !one || size === 'folded';
      this._grow.setAttribute('hint', size === 'folded' ? 'Unfold' : growDim ? 'Shows all its settings' : `All settings · ${g.hidden} more`);
      this._shrink.setAttribute('hint', size === 'all' ? 'Back to its size' : shrinkDim ? (nofold ? 'Never folds' : 'Folded') : 'Fold');
      // hidden-mod: folded, one dot in the middle of the on/off button, in its outline's colour, while a macro or a
      // modulator drives any of the card's settings (0.29.0)
      if (this.hasAttribute('hidden-mod') && size === 'folded' && this._dot) this._in.append(this._hiddenMod); else this._hiddenMod.remove();
      this._in.style.width = g.w + 'px';
      this._in.style.height = size === 'all' && !g.extra ? (114 + g.rowStep * (g.rows - 1) + (g.rows > 1 ? 8 : 0)) + 'px' : '';
      this._in.style.left = '0px';
      if (size === 'all' && !g.extra) requestAnimationFrame(() => this.place());
    }
    /* The picture again, from the values its controls show now; drawn anew only when what it is drawn from changed
       (a path= picture from its path, box and line alone, so a control's move leaves it until a new path comes). */
    repaint() {
      if (!this._pic || this._pic.hidden) return;
      const kind = this.getAttribute('picture') || PICTURE_OF[String(this.getAttribute('type') || '').toLowerCase()] || (this._kind === 'envelope' ? 'env' : this._kind === 'filter' ? 'lowpass' : 'wave');
      const vals = Object.assign({}, this._values, { path: this.getAttribute('path'), view: this.getAttribute('view'), lineW: this.getAttribute('line-w') });
      for (const el of this._items) if (el.label) vals[el.label] = el.text !== undefined ? el.text : el.current;
      const drawn = this.getAttribute('path') && !this.getAttribute('picture') ? 'path' : kind;
      const from = JSON.stringify([drawn, this._pic.dataset.w, this._pic.dataset.h, drawn === 'path' ? [vals.path, vals.view, vals.lineW] : vals]);
      const was = this._pic.querySelector(':scope > svg.cs-pic');
      if (was && was._from === from) return;
      // a path= picture in the same box and line as drawn: its path alone set, in place (a picture's handle dragged sends
      // a new path each frame; the picture made anew each time was most of the drag's work)
      const box = drawn === 'path' ? JSON.stringify([this._pic.dataset.w, this._pic.dataset.h, vals.view, vals.lineW]) : null;
      const line = box && was && was._box === box ? was.querySelector(':scope > path') : null;
      if (line) { line.setAttribute('d', vals.path || ''); was._from = from; return; }
      picture(this._pic, drawn, 'var(--cs-hue-well)', vals);
      const now = this._pic.querySelector(':scope > svg.cs-pic');
      if (now) { now._from = from; now._box = box; }
    }
    /* An opened card grows right and moves left to stay in its lane; an envelope card (or grows-left) grows left. */
    place() {
      if (this.size !== 'all' || !this._in) return;
      const lane = this.closest('cs-lane') || this.parentElement;
      const r = boxOf(this), lr = boxOf(lane), w = this._in.offsetWidth;
      const pad = lane.tagName === 'CS-LANE' ? 4 : 0;
      let left = this._kind === 'envelope' || this.hasAttribute('grows-left') ? r.width - w : 0;
      if (r.left + left + w > lr.right - pad) left = lr.right - pad - w - r.left;
      const panel = this.panel ? boxOf(this.panel) : lr;
      if (r.left + left < panel.left + 16) left = panel.left + 16 - r.left;
      this._in.style.left = left + 'px';
    }
  }

  /* cs-sep: a hair line between groups of a card's controls. */
  class Sep extends Base {
    render() { // width= its room; line= where in it the hair line runs, from its left
      if (this.getAttribute('width')) this.style.width = num(this, 'width', 16) + 'px';
      if (this.getAttribute('line')) this.style.setProperty('--cs-sep-line', num(this, 'line', 8) + 'px');
    }
  }

  /* cs-combine: the block between two source cards: its on/off dot, its mode, the Amount knob. variant="strip" draws it as a
     narrow tinted card with the knob, its value and a dark strip at its foot with the mode and an arrow ("FM →"). */
  class Combine extends Base {
    build() {
      const code = (() => { const m = /^p?([AB])\.(\w+)$/i.exec(this.getAttribute('slot') || ''); return m ? `${m[1].toUpperCase()}.${m[2].toUpperCase()}` : ''; })();
      const prefix = slotPrefix(this.getAttribute('slot') || '');
      this._knob = this.querySelector('cs-knob') || h('cs-knob', { setting: prefix ? `${prefix}.amount` : null, name: 'Amount', generated: '' });
      if (!this._knob.parentElement) this.append(this._knob);
      if (this._knob.getAttribute('setting') && !IX.setting.has(this._knob.getAttribute('setting')) && F.settings) { this._knob.setAttribute('new', 'the combine Amount'); this._knob.removeAttribute('setting'); }
      this._dot = h('span', { class: 'cs-dot', part: code ? `card.${code}.combine.power` : null, hint: 'Combine on or off' });
      this._mode = h('span', { class: 'cs-mode', part: code ? `card.${code}.combine.mode` : null });
      this.prepend(this._dot, this._mode);
      this._dot.addEventListener('click', ev => { ev.stopPropagation(); this.toggleAttribute('on'); this.render(); });
      // modes="+|Sync|Ring|FM|AM": a click on the mode steps through them; "+" is the plain sum, a narrow column
      this._mode.addEventListener('click', ev => {
        const list = (this.getAttribute('modes') || '').split('|').filter(Boolean);
        if (!list.length) return;
        ev.stopPropagation();
        this.setAttribute('mode', list[(list.indexOf(this.getAttribute('mode') || list[0]) + 1) % list.length]);
        this.render();
      });
      if (!this.getAttribute('setting') && prefix && IX.setting.has(`${prefix}.combine`)) this.setAttribute('setting', `${prefix}.combine`);
      this.style.setProperty('--cs-hue', colourCss(this.getAttribute('hue')) || arcOf('source'));
    }
    get label() { return 'Combine'; }
    hintText() { return `Combine: ${this.hasAttribute('on') ? this.getAttribute('mode') || 'Ring' : 'Off'}`; }
    render() {
      const on = this.hasAttribute('on'), strip = this.getAttribute('variant') === 'strip';
      const mode = this.getAttribute('mode') || 'Ring';
      this._mode.textContent = mode === '+' ? '+' : on || this.hasAttribute('modes') ? mode + (strip ? ' ' : '') : 'Off';
      if (strip && mode !== '+' && (on || this.hasAttribute('modes'))) this._mode.append(h('span', { class: 'cs-arrow', text: '→' })); // its own font: combineArrowFont
      this._mode.setAttribute('hint', this.hasAttribute('modes') ? `Combine: ${mode}; a click steps to the next way` : 'Combine mode');
      if (!strip) this._knob.toggleAttribute('idle', !on);
      if (this.getAttribute('width')) this.style.width = num(this, 'width', 44) + 'px';
    }
  }

  /* cs-add: the dashed "+" that ends a group; words="+ Add an effect" makes it wide; width= any width. */
  class Add extends Base { render() { this.textContent = this.getAttribute('words') || '+'; if (this.getAttribute('width')) this.style.width = num(this, 'width', 40) + 'px'; } }

  /* cs-modchips: the modulation lane's row of tiles, after the eye button (0.29.0, part mods.eye): a square as high as a
     tile that hides or shows the chosen modulator's card through the panel's state modcard (shown or hidden). An open eye
     with a small arrow up while the card shows, the eye struck through with the arrow down while it is hidden; hidden,
     only the tile row stays in the lane, and a tile with sets= chooses without showing the card. noeye leaves it out. */
  class ModChips extends Base {
    build() {
      if (this.hasAttribute('noeye') || this.querySelector(':scope > .cs-mods-eye, :scope > cs-button.eye')) return;
      const panel = this.panel;
      if (panel && !panel.getAttribute('modcard')) panel.setAttribute('modcard', 'shown');
      const eye = sv('svg', { width: 18, height: 12, viewBox: '0 0 18 12', 'aria-hidden': 'true' });
      eye.append(sv('path', { d: 'M1 6 Q9 -3 17 6 Q9 15 1 6 Z', fill: 'none', 'stroke-width': 1.5, style: 'stroke:currentColor' }),
        sv('circle', { cx: 9, cy: 6, r: 2.4, style: 'fill:currentColor' }),
        sv('path', { class: 'cs-slash', d: 'M3 11 L15 1', fill: 'none', 'stroke-width': 1.5, 'stroke-linecap': 'round', style: 'stroke:currentColor' }));
      const arrow = sv('svg', { width: 8, height: 5, viewBox: '0 0 8 5', 'aria-hidden': 'true' });
      const chevron = (cls, d) => sv('path', { class: cls, d, fill: 'none', 'stroke-width': 1.5, 'stroke-linecap': 'round', 'stroke-linejoin': 'round', style: 'stroke:currentColor' });
      arrow.append(chevron('cs-up', 'M1 4 L4 1 L7 4'), chevron('cs-down', 'M1 1 L4 4 L7 1'));
      this.prepend(h('cs-button', { class: 'cs-mods-eye', part: 'mods.eye', toggles: 'modcard:shown|hidden', hint: "Hide or show the chosen modulator's card" }, [eye, arrow]));
    }
  }

  /* cs-modpanel: the app's modulator panel under the chips: source=, moves= (what it moves), note= (a sentence), shape=,
     and its knobs as children; cs-sep splits groups. (A designer's own settings card is a cs-card.) */
  class ModPanel extends Base {
    build() {
      const hue = colourCss(this.getAttribute('hue') || 'modulation');
      this.style.setProperty('--cs-hue', hue);
      const items = [...this.querySelectorAll(':scope > cs-knob, :scope > cs-sep, :scope > cs-switch')];
      // the app's modulator row (ModulatorRow): the picture 339 by 92 at 121, 9; the first knob's middle at 494, 54 apart
      const pw = num(this, 'picture-w', 339), ph = num(this, 'picture-h', 92);
      this._pic = h('div', { class: 'cs-screen', 'data-w': pw, 'data-h': ph, style: `left:${num(this, 'picture-x', 121)}px;top:${num(this, 'picture-y', 9)}px;width:${pw}px;height:${ph}px` });
      this.prepend(h('span', { class: 'cs-mname', text: '▾ ' + (this.getAttribute('source') || 'LFO 1') }), h('span', { class: 'cs-mmoves', text: this.getAttribute('moves') || '' }),
        h('span', { class: 'cs-mnote', text: this.getAttribute('note') || '' }), this._pic);
      const pitch = num(this, 'pitch', 54);
      let x = num(this, 'knob-x', 494) - pitch / 2;
      for (const k of items) {
        if (k.tagName === 'CS-SEP') { const w = num(k, 'width', 13); k.style.left = (x + w / 2) + 'px'; x += w; continue; }
        k.style.left = (x + pitch / 2) + 'px'; x += pitch;
        if (!k.getAttribute('hue')) k.setAttribute('hue', this.getAttribute('hue') || 'modulation');
      }
    }
    render() { picture(this._pic, this.getAttribute('shape') || 'lfo', colourCss(this.getAttribute('hue') || 'modulation', 'well'), { Shape: this.getAttribute('wave') || 'Sine' }); }
  }

  /* cs-picture: a picture on its own (an arp's pattern, the chord's keys, a wave): kind=, hue=, lit= (keys 0 to 13), foot=;
     its size from its style's width and height. */
  class Picture extends Base {
    render() {
      const w = parseFloat(this.style.width) || 68, hh = parseFloat(this.style.height) || 70;
      this.dataset.w = w; this.dataset.h = hh;
      picture(this, this.getAttribute('kind') || 'wave', colourCss(this.getAttribute('hue') || 'source', 'well'), { foot: this.getAttribute('foot'), lit: this.getAttribute('lit'), Shape: this.getAttribute('wave') });
    }
  }

  /* cs-menu: a floating menu, shut until an element with shows="#its-id" opens it under that element; head= its first,
     grey line; cs-item rows and <hr> lines. A click on a row or elsewhere shuts it; fixed keeps the page's own place. */
  class Menu extends Base {
    build() { if (this.getAttribute('head')) this.prepend(h('div', { class: 'cs-menu-head', text: this.getAttribute('head') })); }
    openAt(opener) {
      this.setAttribute('open', '');
      if (this.hasAttribute('fixed')) return;
      const host = this.offsetParent || document.body;
      const o = boxOf(opener), p = boxOf(host);
      // always inside the window: under the opener, else over it where there is more room above, else on the roomier
      // side scrolling inside itself; its right end kept off the panel's and the window's right edges
      const gap = 4, edge = 8, z = this.currentCSSZoom || 1, W = innerWidth / z, H = innerHeight / z; // the window in boxOf's pixels
      Object.assign(this.style, { maxHeight: '', overflowY: '', boxSizing: '' });
      this.style.left = (o.left - p.left) + 'px'; this.style.top = (o.bottom - p.top + gap) + 'px';
      const r = boxOf(this), panel = this.panel ? boxOf(this.panel) : null;
      const right = Math.min(panel ? panel.right : W, W) - edge;
      if (r.right > right) this.style.left = (Math.max(edge, o.right - r.width) - p.left) + 'px';
      const below = H - edge - (o.bottom + gap), above = o.top - gap - edge;
      if (r.height <= below) return;
      const up = above > below, room = up ? above : below;
      if (r.height > room) Object.assign(this.style, { maxHeight: room + 'px', overflowY: 'auto', boxSizing: 'border-box' });
      if (up) this.style.top = (o.top - gap - Math.min(r.height, room) - p.top) + 'px';
    }
  }
  /* cs-item: a row of a menu or the sound list: key= its right-hand words (a shortcut, a target), chosen, dim, heading
     (a grey group head); in a list mark= ("A") and tags= ("VA", "A+B"), and a click lights it. */
  class Item extends Base {
    build() {
      if (this.getAttribute('key')) this.append(h('i', { text: this.getAttribute('key') }));
      if (this.closest('cs-list')) {
        if (this.getAttribute('mark')) this.prepend(h('span', { class: 'cs-mark', text: this.getAttribute('mark') }));
        const tags = (this.getAttribute('tags') || '').split(/\s+/).filter(Boolean); // side by side at the row's right end
        if (tags.length) this.append(h('span', { class: 'cs-tags' }, tags.map(t => h('span', { class: 'cs-pill-tag', text: t }))));
        this.addEventListener('click', () => { for (const i of this.closest('cs-list').querySelectorAll('cs-item[chosen]')) i.removeAttribute('chosen'); this.setAttribute('chosen', ''); });
      }
    }
  }
  /* cs-list: the sound list's dark well, its rows cs-item. cs-search: the search field, its words as the placeholder. */
  class List extends Base { build() { this.append(h('span', { class: 'cs-scroll' })); } }
  class Search extends Base {}

  /* cs-hint: the hint line under the panel; the kit writes what is under the pointer into it. text= its resting words;
     right= its right-hand words ("▾ Hide the keys" by default, toggling the state keys); right-hint= the hint the
     pointer on them shows, right-hidden= and right-hidden-hint= their words and hint while the keys are hidden. */
  class Hint extends Base {
    build() {
      this._idle = this.getAttribute('text') || 'Point at a control to see what it does.';
      this._text = h('span', { class: 'cs-text', text: this._idle });
      const right = this.getAttribute('right') ?? '▾ Hide the keys';
      this.textContent = '';
      this._right = right ? h('span', { class: 'cs-right', text: right, toggles: 'keys:shown|hidden', part: 'keys.fold' }) : null;
      if (this._right && this.getAttribute('right-hint')) this._right.setAttribute('hint', this.getAttribute('right-hint'));
      this.append(this._text, this._right || '');
    }
    render() {
      if (!this._right) return;
      const hidden = this.panel && this.panel.getAttribute('keys') === 'hidden';
      if (this.getAttribute('right-hidden')) this._right.textContent = hidden ? this.getAttribute('right-hidden') : this.getAttribute('right') ?? '▾ Hide the keys';
      const hint = hidden && this.getAttribute('right-hidden-hint') ? this.getAttribute('right-hidden-hint') : this.getAttribute('right-hint');
      if (hint) this._right.setAttribute('hint', hint);
    }
    say(t) { this._text.textContent = t || this._idle; }
  }

  /* cs-keys: the keys: five octaves from C2 (octaves=, from=; panel.html: the app's 48 white keys from C1, whites="48" from="1"), the pitch and mod wheels (wheels="none" leaves them out);
     lit="C4 E4 G4" lights keys. */
  class Keys extends Base {
    render() {
      const oct = num(this, 'octaves', 5), from = num(this, 'from', 2), wheels = this.getAttribute('wheels') !== 'none';
      const lit = new Set((this.getAttribute('lit') || '').split(/\s+/));
      this.textContent = '';
      if (wheels) {
        this._wheels = [h('span', { class: 'cs-wheel', part: 'keys.pitch', style: 'left:32px' }, [h('b')]), h('span', { class: 'cs-wheel', part: 'keys.mod', style: 'left:75px' }, [h('b')])];
        this.append(h('span', { class: 'cs-wheel-name', text: 'Pitch', style: 'left:17px' }), this._wheels[0], h('span', { class: 'cs-wheel-name', text: 'Mod', style: 'left:60px' }), this._wheels[1]);
        this.wheelsAt(this._at || [0.5, 0]);
      }
      const x0 = num(this, 'keys-x', wheels ? 107 : 16), x1 = num(this, 'keys-right', 1261), whites = num(this, 'whites', oct * 7 + 1), kw = (x1 - x0) / whites;
      const gap = lookMeasure(this, 'whiteKeyGap', 1.5), bw = lookMeasure(this, 'blackKeyWidth', kw * 0.6); // a look's key gap and black key width
      const names = ['C', 'D', 'E', 'F', 'G', 'A', 'B'];
      // the key bed: the keys' ground, from the first key to the last, rounded as the look says
      const bed = h('span', { class: 'cs-keybed', style: `left:${x0}px;width:${(x1 - x0).toFixed(2)}px` });
      this.append(bed);
      for (let i = 0; i < whites; i++) bed.append(h('span', { class: 'cs-white', lit: lit.has(names[i % 7] + (from + Math.floor(i / 7))), style: `left:${(i * kw + (gap === 1.5 ? 0.5 : 0)).toFixed(2)}px;width:${(kw - gap).toFixed(2)}px` }));
      for (let i = 0; i < whites - 1; i++) {
        const nm = names[i % 7];
        if (nm === 'E' || nm === 'B') continue;
        bed.append(h('span', { class: 'cs-black', lit: lit.has(nm + '#' + (from + Math.floor(i / 7))), style: `left:${((i + 1) * kw - bw / 2).toFixed(2)}px;width:${bw.toFixed(2)}px` }));
      }
    }
    /* The wheels' handles at their places, 0 to 1 of each wheel's travel up (the pitch wheel's rest its middle, the mod
       wheel's its foot), without drawing the keys again; the handle 3 inside the wheel's top and foot (web page). */
    wheelsAt([pitch, mod]) {
      this._at = [pitch, mod];
      (this._wheels || []).forEach((w, i) => {
        const b = w.firstChild, room = w.clientHeight || 56, handle = b.offsetHeight || 6;
        b.style.top = (3 + (1 - Math.max(0, Math.min(1, [pitch, mod][i]))) * (room - handle - 6)).toFixed(1) + 'px';
      });
    }
  }

  /* cs-block: a sketch's labelled block (../sketches/README.md): a plain plate at true size that stands in for a part
     not drawn yet (a card, a lane, a scope, a row of knobs), its name on it, note= under the name, and with size its
     own measured size. w= and h= take a token's name, the custom property without its two dashes (knob-large,
     cs-lane-height), or any CSS length; a name the page has no token for is a problem. kind= is card (the default, a
     card's plate), well (a dark screen: a scope, a picture, a display), plate (a flat plate round a group), lane (its
     name in a lane's strip) or free (room left, dashed). Blocks hold blocks or real parts; the sketch lays them out
     with CSS grid or flex. */
  class Block extends Base {
    build() {
      this._label = h('span', { class: 'cs-block-label' }, [h('b'), h('i'), h('em')]);
      this.prepend(this._label);
      if (window.ResizeObserver) new ResizeObserver(() => this.measure()).observe(this);
    }
    render() {
      const [name, note] = this._label.children;
      name.textContent = this.getAttribute('name') || '';
      note.textContent = this.getAttribute('note') || '';
      for (const [attr, prop] of [['w', 'width'], ['h', 'height']]) {
        const v = (this.getAttribute(attr) || '').trim();
        if (!v) this.style.removeProperty(prop);
        else if (/^-*[a-z][a-z0-9-]*[0-9a-z]$/i.test(v) && !/^(auto|min-content|max-content|fit-content)$/.test(v)) this.style.setProperty(prop, `var(--${v.replace(/^-+/, '')})`);
        else this.style.setProperty(prop, v);
      }
      this.measure();
    }
    // the measured size, and the tokens checked once the page's styles apply
    measure() {
      if (!this._label) return;
      this._label.children[2].textContent = this.hasAttribute('size') && this.offsetWidth ? `${this.offsetWidth} × ${this.offsetHeight}` : '';
      if (this._checked || !this.offsetParent) return;
      this._checked = true;
      for (const attr of ['w', 'h']) {
        const v = (this.getAttribute(attr) || '').trim(), m = /^var\((--[^)]+)\)$/.exec(this.style.getPropertyValue(attr === 'w' ? 'width' : 'height'));
        if (v && m && !getComputedStyle(this).getPropertyValue(m[1]).trim()) {
          problem(this, `${attr}="${v}": the page has no token ${m[1]}`);
          this._label.children[1].textContent = `no token ${m[1]}`; // on the block too: the page's clean=1 hides the ring
          console.warn(`cs-block "${this.getAttribute('name') || ''}": ${attr}="${v}", the page has no token ${m[1]}`);
        }
      }
    }
  }

  function defineAll() {
    define('cs-panel', 'the window at true size; its attributes are its states', ['look', 'lid', 'layer', 'tab'], Panel);
    define('cs-topbar', 'the top bar', ['sound', 'edited', 'room', 'tempo', 'voices', 'cpu', 'arp', 'items', 'title', 'sounds'], TopBar);
    define('cs-face', 'the face under the top bar', [], Face);
    define('cs-plate', 'a flat plate', ['variant'], Plate);
    define('cs-box', 'a card\'s plate', [], Box);
    define('cs-row', 'a flex row, 8 apart', [], Row);
    define('cs-column', 'a flex column, 8 apart', [], Column);
    define('cs-top-strip', 'the top strip', [], TopStrip);
    define('cs-chain', 'the chain', ['a', 'b', 'master', 'pitch', 'chip-w', 'x', 'row-a', 'row-b', 'detail', 'one-layer', 'fill', 'variant', 'width'], Chain);
    define('cs-chip', 'a chain chip or a modulator tile', ['kind', 'hue', 'shape', 'wave', 'chosen', 'off', 'quiet', 'level', 'hot', 'setting', 'generated', 'path', 'view', 'line-w'], Chip, true);
    define('cs-scope', 'the scope', ['stage', 'who', 'play', 'note', 'picture', 'box-h', 'hue', 'path', 'view', 'line-w', 'variant', 'locked'], Scope);
    define('cs-always', 'the Always group', ['name'], Always);
    define('cs-faders', 'the faders', ['variant'], Faders);
    define('cs-fader', 'a fader', VALUE.concat(['level', 'variant', 'track-top', 'track-h', 'letter', 'boost', 'over-share', 'over', 'over-setting']), Fader, true);
    define('cs-slider', 'a sideways slider with its name and value', VALUE.concat(['width']), Slider, true);
    define('cs-knob', 'a knob', VALUE.concat(['size', 'diameter', 'badge', 'moddot', 'pin', 'span', 'generated', 'variant', 'bare']), Knob, true);
    define('cs-readout', 'a value in a dark well', VALUE.concat(['width', 'bare', 'nameless', 'span']), Readout, true);
    define('cs-amount', 'a modulation amount bar', VALUE.concat(['width']), Amount, true);
    define('cs-switch', 'a switch, a pair, a pill or a lamp', ['setting', 'name', 'on', 'variant', 'options', 'value', 'state', 'hue', 'idle', 'span', 'labels', 'shorts', 'line'], Switch, true);
    define('cs-button', 'a button', ['variant', 'dim', 'small', 'chosen', 'setting'], Button, true);
    define('cs-tab', 'a tab', ['chosen', 'tag', 'setting'], Tab, true);
    define('cs-tabrow', 'the tab row', [], TabRow);
    define('cs-pinned', 'the Pinned strip', ['name', 'variant'], Pinned);
    define('cs-pin', 'one of the eight Pinned places', VALUE.concat(['n', 'kind', 'tag', 'colour', 'section', 'number', 'closable']), Pin, true);
    define('cs-lanes', 'the lid open\'s lanes', [], Lanes);
    define('cs-closed', 'the lid closed\'s lanes', [], Closed);
    define('cs-lane', 'a section with its name tag', ['kind', 'name', 'section', 'idle', 'closed'], Lane);
    define('cs-card', 'a card: one slot', ['type', 'slot', 'kind', 'size', 'knobs', 'normal-knobs', 'off', 'name', 'sub', 'values', 'picture', 'picture-w', 'picture-h',
      'picture-x', 'picture-y', 'knob-x', 'knob-y', 'pitch', 'rows', 'row-step', 'across', 'width', 'height', 'tail', 'side', 'arrows', 'fold-button', 'folded-w',
      'chosen', 'idle', 'nofold', 'nodot', 'dot', 'noclose', 'nochoose', 'hidden-mod', 'grows-left', 'grows-always', 'menu', 'hue', 'grow-y', 'shrink-y',
      'fold', 'unfold-button', 'arrow', 'more', 'more-note', 'more-x', 'more-pitch', 'more-pad', 'more-note-w', 'path', 'view', 'line-w'], Card);
    define('cs-sep', 'a hair line between a card\'s groups', ['width', 'line'], Sep);
    define('cs-combine', 'the block between two sources', ['slot', 'on', 'mode', 'modes', 'setting', 'variant', 'width', 'hue', 'lit'], Combine, true);
    define('cs-add', 'a dashed + tile', ['words', 'width'], Add);
    define('cs-modchips', 'the modulation lane\'s tiles', ['noeye'], ModChips);
    define('cs-modpanel', 'the app\'s modulator panel', ['source', 'moves', 'note', 'shape', 'wave', 'hue', 'picture-w', 'picture-h', 'picture-x', 'picture-y', 'knob-x', 'pitch'], ModPanel);
    define('cs-picture', 'a picture on its own', ['kind', 'hue', 'lit', 'foot', 'wave'], Picture);
    define('cs-menu', 'a floating menu', ['open', 'head', 'fixed'], Menu);
    define('cs-item', 'a row of a menu or a list', ['key', 'chosen', 'dim', 'heading', 'mark', 'tags'], Item);
    define('cs-list', 'the sound list', [], List);
    define('cs-search', 'the search field', [], Search);
    define('cs-hint', 'the hint line', ['text', 'right', 'right-hidden', 'right-hint', 'right-hidden-hint'], Hint);
    define('cs-keys', 'the keys', ['octaves', 'from', 'lit', 'keys-x', 'keys-right', 'wheels', 'whites'], Keys);
    define('cs-block', 'a sketch\'s labelled block at true size', ['name', 'note', 'kind', 'w', 'h', 'size'], Block);
  }

  /* ============================================================================================ the checks */

  /* Every cs- element: a known element, known attributes, a setting that exists, a part that exists, and a control
     bound to a setting, a new thing or a part. */
  function check() {
    for (const el of document.querySelectorAll('*')) {
      const tag = el.tagName.toLowerCase();
      if (!tag.startsWith('cs-')) continue;
      const spec = REGISTRY[tag];
      if (!spec) { problem(el, `<${tag}> is no kit element; nearest: ${nearest(tag, Object.keys(REGISTRY)).join(', ')}`); continue; }
      if (tag !== 'cs-panel')
        for (const a of el.attributes) {
          if (GLOBAL.includes(a.name) || a.name.startsWith('data-') || a.name.startsWith('aria-') || spec.attrs.includes(a.name)) continue;
          problem(el, `<${tag} ${a.name}=…>: ${tag} has no attribute ${a.name}; nearest: ${nearest(a.name, spec.attrs.concat(GLOBAL)).join(', ')}`);
        }
      const id = el.getAttribute('setting');
      if (id && F.settings && !IX.setting.has(id)) { el.classList.add('cs-unknown'); problem(el, `setting="${id}" is not in settings.json; nearest: ${nearest(id, [...IX.setting.keys()]).join(', ')}`); }
      const part = el.getAttribute('part');
      if (part && !el._kit && IX.part.size && !IX.part.has(part)) problem(el, `part="${part}" is not in parts.json; nearest: ${nearest(part, [...IX.part.keys()]).join(', ')}`, true);
      if (CONTROLS.has(tag) && !el.hasAttribute('setting') && !el.hasAttribute('new') && !el.hasAttribute('part') && !el.hasAttribute('generated') && !el.closest('cs-pin, cs-combine'))
        problem(el, `<${tag}> "${String(el.label || el.textContent || '').trim().slice(0, 30)}" has no setting=, new= or part=: bind it to a setting, or describe it with new="…"`);
    }
  }
  function showProblems() {
    document.querySelectorAll('.cs-problems').forEach(e => e.remove());
    if (!problems.length || PARAMS.get('clean') === '1') return;
    const hard = problems.filter(p => !p.soft).length, soft = problems.length - hard;
    const box = h('div', { class: 'cs-problems' }, [h('b', { text: `The kit found ${hard} problem${hard === 1 ? '' : 's'}${soft ? ` and ${soft} note${soft === 1 ? '' : 's'}` : ''} (red rings on the panel; CS.describe() lists them):` })]);
    const ul = h('ul');
    problems.sort((a, b) => a.soft - b.soft);
    for (const p of problems.slice(0, 60)) ul.append(h('li', { text: (p.soft ? 'note: ' : '') + p.text }));
    if (problems.length > 60) ul.append(h('li', { text: `and ${problems.length - 60} more` }));
    box.append(ul);
    const last = [...document.querySelectorAll('cs-panel')].pop();
    if (last) last.after(box); else document.body.append(box);
  }

  /* ============================================================================================ CS.describe() */

  const LISTED = new Set(['cs-panel', 'cs-knob', 'cs-fader', 'cs-slider', 'cs-readout', 'cs-amount', 'cs-switch', 'cs-button', 'cs-tab', 'cs-pin', 'cs-chip', 'cs-combine',
    'cs-card', 'cs-lane', 'cs-menu', 'cs-item', 'cs-add', 'cs-list', 'cs-scope', 'cs-keys', 'cs-hint', 'cs-pinned', 'cs-chain', 'cs-topbar']);
  /* Every control and part on the page: its element, setting or new, part, label, state and bounds in page pixels
     (null while hidden), with its problems. */
  function describe() {
    const out = [];
    const seen = new Set();
    for (const el of document.querySelectorAll('cs-panel, cs-panel *, cs-menu, cs-menu *, [part]')) {
      const tag = el.tagName.toLowerCase();
      if (seen.has(el) || (!LISTED.has(tag) && !el.hasAttribute('part'))) continue;
      if (tag === 'cs-knob' && el.parentElement && el.parentElement.tagName === 'CS-PIN') continue;
      seen.add(el);
      const e = { element: tag };
      if (el.getAttribute('setting')) e.setting = el.getAttribute('setting');
      if (el.hasAttribute('new')) e.new = el.getAttribute('new');
      if (el.getAttribute('part')) e.part = el.getAttribute('part');
      let label = '';
      if (tag === 'cs-card') label = el.where();
      else if (['cs-knob', 'cs-fader', 'cs-slider', 'cs-readout', 'cs-amount', 'cs-pin'].includes(tag)) label = (el.place() ? el.place() + ' · ' : '') + el.label;
      else if (tag === 'cs-switch' || tag === 'cs-chip' || tag === 'cs-combine') label = el.label;
      else if (tag === 'cs-lane') label = (el.querySelector(':scope > .cs-strip, :scope > .cs-label') || {}).textContent || '';
      else if (!['cs-panel', 'cs-keys', 'cs-list', 'cs-chain', 'cs-pinned', 'cs-topbar'].includes(tag)) label = (el.textContent || '').trim().replace(/\s+/g, ' ').slice(0, 60);
      if (label) e.label = label;
      const st = {};
      if (tag === 'cs-panel') Object.assign(st, stateOf(el), { look: el.getAttribute('look') });
      if (['cs-knob', 'cs-fader', 'cs-slider', 'cs-readout', 'cs-amount', 'cs-pin'].includes(tag)) { st.value = el.text; st.position = Math.round(el.norm * 1000) / 1000; }
      if (tag === 'cs-card') Object.assign(st, { type: el.getAttribute('type'), slot: el.getAttribute('slot') || undefined, size: el.size, controls: el._items.length, shown: el._items.filter(k => !k.hidden && k.tagName !== 'CS-SEP').length });
      if (tag === 'cs-switch') st.value = el.getAttribute('variant') ? el.current : el.hasAttribute('on') ? 'On' : 'Off';
      if (tag === 'cs-combine') st.value = el.hasAttribute('on') ? el.getAttribute('mode') || 'Ring' : 'Off';
      if (tag === 'cs-pin') st.kind = el.getAttribute('kind') || 'pin';
      for (const b of ['chosen', 'off', 'dim', 'open', 'idle']) if (el.hasAttribute(b)) st[b] = el.getAttribute(b) || true;
      for (const a of ['when', 'toggles', 'sets', 'shows', 'hides', 'grows', 'shrinks']) if (el.hasAttribute(a)) st[a] = el.getAttribute(a) || 'its card';
      if (Object.keys(st).length) e.state = st;
      const r = el.getClientRects().length ? el.getBoundingClientRect() : null;
      e.bounds = r && r.width ? [Math.round(r.left + scrollX), Math.round(r.top + scrollY), Math.round(r.width), Math.round(r.height)] : null;
      const mine = problems.filter(p => p.el === el).map(p => p.text);
      if (mine.length) e.problems = mine;
      if (CONTROLS.has(tag) && !e.setting && !e.new && !e.part && !el.hasAttribute('generated') && !el.closest('cs-pin, cs-combine')) e.unbound = true;
      out.push(e);
    }
    for (const p of problems.filter(p => !p.el)) out.push({ element: 'page', problems: [p.text] });
    return out;
  }
  function describeIfAsked() {
    if (PARAMS.get('describe') !== '1') return;
    let pre = document.getElementById('cs-describe');
    if (!pre) { pre = h('pre', { class: 'cs-describe', id: 'cs-describe' }); document.body.append(pre); }
    pre.textContent = JSON.stringify(describe(), null, 1);
  }

  /* ============================================================================================ CS */

  let started = false;
  const CS = window.CS = {
    version: '1.0',
    facts: F,
    describe,
    problems: () => problems.map(p => (p.soft ? 'note: ' : '') + p.text),
    elements: () => JSON.parse(JSON.stringify(REGISTRY)),
    setting: id => IX.setting.get(id) || null,
    settings: filter => [...IX.setting.keys()].filter(id => !filter || id.includes(filter)),
    types: kind => typeNames(kind),
    look: (name, look) => { window.CS_LOOKS[name] = look; },
    state: panel => stateOf(panel || document.querySelector('cs-panel')),
    set: (key, value, panel) => { panel = panel || document.querySelector('cs-panel'); setState(panel, key, value); refreshState(panel); },
    ready: null
  };
  CS.ready = (async () => {
    await new Promise(r => document.readyState === 'loading' ? document.addEventListener('DOMContentLoaded', r, { once: true }) : r());
    await loadFacts();
    await loadFonts();
    const panels = [...document.querySelectorAll('cs-panel')];
    for (const p of panels) {
      if (PARAMS.get('look')) p.setAttribute('look', PARAMS.get('look'));
      const look = await lookOf(p.getAttribute('look') || 'ice');
      await loadLookFonts(look);
      applyLook(p, look);
    }
    defineAll();
    await document.fonts.ready;
    check();
    started = true;
    for (const p of panels) refreshState(p);
    document.documentElement.classList.remove('cs-loading');
    // two frames, or 50 ms: a headless browser on virtual time (shot.py) may draw no frame once nothing is loading
    await new Promise(r => { requestAnimationFrame(() => requestAnimationFrame(r)); setTimeout(r, 50); });
    for (const c of document.querySelectorAll('cs-card')) c.render();
    for (const c of document.querySelectorAll('cs-chip[kind="mod"], cs-scope[picture], cs-chain[variant="line"]')) c.render();
    showProblems();
    describeIfAsked();
    // the bottom of the body's children, and of a panel's own children: a part placed under the panel (a look switch) is in the picture
    document.documentElement.setAttribute('data-cs-height', String(Math.ceil(Math.max(0, ...[...document.body.children, ...document.querySelectorAll('cs-panel > *')].map(e => e.getBoundingClientRect().bottom + scrollY)))));
    // 0.22.0: what shot.py --all shoots: the looks the page registers, and each state with the values its controls set
    {
      const states = {};
      const add = (k, v) => { if (!k || v == null || v === '' || v.startsWith('!')) return; for (const one of v.split('|')) (states[k] = states[k] || new Set()).add(one); };
      for (const a of ['sets', 'toggles', 'when']) for (const el of document.querySelectorAll(`[${a}]`)) for (const [k, v] of pairs(el.getAttribute(a))) add(k, v);
      for (const el of document.querySelectorAll('cs-switch[state][options]')) for (const v of el.getAttribute('options').split('|')) add(el.getAttribute('state'), v);
      // a value the page starts in is its start picture already
      const start = {};
      for (const p of panels) Object.assign(start, stateOf(p), p.hasAttribute('look') ? { look: p.getAttribute('look') } : {});
      delete states.look;
      const out = {};
      for (const [k, set] of Object.entries(states)) { const left = [...set].filter(v => start[k] !== v); if (left.length) out[k] = left; }
      document.documentElement.setAttribute('data-cs-states', JSON.stringify(out));
      document.documentElement.setAttribute('data-cs-looks', Object.keys(window.CS_LOOKS).filter(n => n !== start.look).join(' '));
    }
    document.documentElement.setAttribute('data-cs-ready', '1');
    return CS;
  })();
})();
