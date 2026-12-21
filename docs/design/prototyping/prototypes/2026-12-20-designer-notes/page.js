/* page.js: the few behaviours of this prototype that the kit lacks. It reads and sets the panel's states and the kit's own
   elements only; it reaches no network, keeps nothing and runs no text as code.
   - the Play cards' upright switches (Arp, Euclid, Chord) follow and set the states arp, euclid and chord
   - loops: the two loops and Offset are greyed unless Arp and Euclid are both on
   - learn: Learn is dimmed unless Chord is on and the Chord knob is on Custom 1, 2 or 3
   - item 2: the scope shows the chosen chain chip; its padlock pins what it shows
   - item 5: a pinned slot's tag that would come too close to the cross is shortened with the designer's short names
   - item 10: the page's "Three folded" switch folds three cards of layer A
   - every knob's ring is drawn without the faint dark hairline along its coloured arc */
(function () {
  'use strict';
  if (!window.CS || !CS.ready) return;
  CS.ready.then(function () {
    var panel = document.querySelector('cs-panel');
    if (!panel) return;
    var all = function (sel, root) { return Array.prototype.slice.call((root || panel).querySelectorAll(sel)); };
    var put = function (key, value) { if (panel.getAttribute(key) !== value) CS.set(key, value); };

    /* ---- the upright switches and the derived states ---- */
    var pills = all('cs-switch[data-state]');
    var chordKnob = panel.querySelector('#chord-type');
    var learn = panel.querySelector('cs-switch.learn');
    pills.forEach(function (p) {
      p.addEventListener('click', function () { put(p.dataset.state, p.getAttribute('value') === 'On' ? 'on' : 'off'); });
    });
    var lastFold = null, lastPick = null;
    function derive() {
      pills.forEach(function (p) {
        var want = panel.getAttribute(p.dataset.state) === 'on' ? 'On' : 'Off';
        if (p.getAttribute('value') !== want) { p.setAttribute('value', want); p.render(); }
      });
      put('loops', panel.getAttribute('arp') === 'on' && panel.getAttribute('euclid') === 'on' ? 'on' : 'off');
      // the Chord knob: the address or a click may name a choice; the knob then shows it
      var pick = panel.getAttribute('chordpick') || '';
      if (chordKnob && pick !== lastPick) {
        lastPick = pick;
        if (chordKnob.text !== pick) { chordKnob._value = undefined; chordKnob._norm = undefined; chordKnob.setAttribute('value', pick); chordKnob.render(); }
      }
      var ready = panel.getAttribute('chord') === 'on' && /^Custom /.test(pick);
      put('learn', ready ? 'ready' : 'dim');
      if (learn) {
        var listening = ready && panel.getAttribute('learning') === 'on';
        if (learn.hasAttribute('on') !== listening) { learn.toggleAttribute('on', listening); }
        if (!ready) put('learning', 'off');
      }
      // item 10's demonstration: three cards of layer A folded
      var fold = panel.getAttribute('fold');
      if (fold !== lastFold) {
        if (lastFold !== null || fold === 'on') all('cs-card[data-fold-demo]').forEach(function (c) { c.size = fold === 'on' ? 'folded' : 'normal'; });
        lastFold = fold;
      }
    }
    if (chordKnob) new MutationObserver(function () { if (chordKnob.text) { lastPick = chordKnob.text; put('chordpick', chordKnob.text); } })
      .observe(chordKnob, { childList: true, subtree: true, characterData: true });
    if (learn) learn.addEventListener('click', function () { put('learning', learn.hasAttribute('on') ? 'on' : 'off'); });
    new MutationObserver(derive).observe(panel, { attributes: true, attributeFilter: ['arp', 'euclid', 'chord', 'chordpick', 'learning', 'fold'] });
    derive();

    /* ---- item 2: the scope and its padlock ---- */
    var scope = panel.querySelector('cs-scope[variant="lock"]');
    var TRACE = { // the designer's traces, from his board
      source: 'M0 40 L76 10 L80 40 L156 10 L160 40 L236 10 L240 40',
      filter: 'M0 40 Q30 32 76 10 Q80 8 80 40 Q110 32 156 10 Q160 8 160 40 Q190 32 236 10 Q240 8 240 40',
      amp: 'M0 36 Q30 30 76 14 Q80 12 80 36 Q110 30 156 14 Q160 12 160 36 Q190 30 236 14 Q240 12 240 36',
      effect: 'M0 38 L10 34 L22 30 L30 31 L44 22 L52 24 L66 14 L76 12 L80 38 L90 34 L102 30 L110 31 L124 22 L132 24 L146 14 L156 12 L160 38 L170 34 L182 30 L190 31 L204 22 L212 24 L226 14 L236 12 L240 38'
    };
    function chain() { return all('cs-chain').filter(function (c) { return c.offsetParent !== null; })[0] || null; }
    function chosen() { var c = chain(); return c ? c.querySelector('cs-chip[chosen]') : null; }
    function show(chip) {
      if (!scope) return;
      if (chip) {
        var part = (chip.getAttribute('part') || '').split('.'), kind = chip.getAttribute('kind') || 'source';
        var name = ((chip.getAttribute('hint') || '').split(':')[0].split(' · ')[1] || chip.dataset.type || '').trim();
        scope.setAttribute('stage', (part[1] === 'master' ? 'Master' : part[1]) + ' · ' + name);
        scope.setAttribute('path', TRACE[kind] || TRACE.source);
        scope.setAttribute('hue', kind === 'amp' ? 'var(--cs-well-ink)' : 'var(--cs-well-' + kind + ')');
      } else { scope.setAttribute('stage', 'Output'); scope.removeAttribute('path'); scope.removeAttribute('hue'); }
      scope.render();
    }
    function choose(code) {
      var c = chain(); if (!c || !code) return null;
      var chip = c.querySelector('cs-chip[part="chain.' + code + '"]');
      if (!chip) return null;
      all('cs-chip[chosen]', c).forEach(function (x) { x.removeAttribute('chosen'); });
      chip.setAttribute('chosen', '');
      return chip;
    }
    if (scope) {
      // unlocked: a click on a chip shows that module, a second click on it the output again; locked: the scope stays
      panel.addEventListener('click', function (ev) {
        if (ev.target.closest && ev.target.closest('cs-chain cs-chip') && !scope.hasAttribute('locked')) show(chosen());
      });
      scope.addEventListener('click', function (ev) {
        if (ev.target.closest('.cs-lock')) { // the kit locks or unlocks; unlocked, the scope shows the chosen chip again
          setTimeout(function () { if (!scope.hasAttribute('locked')) show(chosen()); }, 0);
          return;
        }
        if (scope.hasAttribute('locked')) return; // locked: a click on the scope does nothing
        var c = chain(); if (c) all('cs-chip[chosen]', c).forEach(function (x) { x.removeAttribute('chosen'); });
        show(null);
      }, true);
      // by the address: ?lockto=A.amp locks the scope to that chip, ?pick=A.P1 then chooses another chip
      var lockto = panel.getAttribute('lockto'), pick = panel.getAttribute('pick');
      if (lockto) { var l = choose(lockto); if (l) { show(l); scope.setAttribute('locked', ''); scope.render(); } }
      if (pick) { var k = choose(pick); if (k && !scope.hasAttribute('locked')) show(k); }
    }

    /* ---- the knobs' rings without the faint dark hairline ----
       The kit draws a knob's dark track all the way round and the coloured arc on top of it, so the track's edge shows
       as a thin dark line along the arc. Here the track is drawn only where the arc is not, as on the designer's board. */
    function ring(knob) {
      var svg = knob.querySelector('.cs-dial > svg'); if (!svg) return;
      var paths = svg.querySelectorAll('path'), track = paths[0];
      if (!track || !track.getTotalLength) return;
      if (paths.length < 2) { track.style.strokeDasharray = ''; return; }
      var len = track.getTotalLength(), f = Math.max(0, Math.min(1, Number(knob.norm) || 0)), from = knob.bipolar ? 0.5 : 0;
      var a = Math.min(f, from), b = Math.max(f, from);
      var lo = a <= 0 ? 0 : a * len + 0.4, hi = b >= 1 ? len : b * len - 0.4; // the track runs 0.4 under an end of the arc that meets it
      if (hi <= lo) { track.style.strokeDasharray = ''; return; }
      track.style.strokeDasharray = lo.toFixed(2) + ' ' + (hi - lo).toFixed(2) + ' ' + (len - hi + 1).toFixed(2);
    }
    all('cs-knob').forEach(ring);
    new MutationObserver(function (list) {
      var seen = [];
      list.forEach(function (m) { var k = m.target.closest ? m.target.closest('cs-knob') : null; if (k && seen.indexOf(k) < 0) { seen.push(k); ring(k); } });
    }).observe(panel, { childList: true, subtree: true });

    /* ---- item 5: a tag keeps clear of the cross ---- */
    var SHORT = { 'Wavetable': 'Wave', 'String': 'Str', 'Sample': 'Smpl', 'Ladder': 'Ldr', 'Crusher': 'Crush', 'Folder': 'Fold', 'Saturator': 'Sat',
      'Formant': 'Form', 'Distortion': 'Dist', 'Phaser': 'Phsr', 'Flanger': 'Flngr', 'Chorus': 'Cho', 'Vintage Chorus': 'V Cho', 'Delay': 'Dly',
      'Reverb': 'Rev', 'Compressor': 'Comp', 'Stutter': 'Stut', 'Source': 'Src' };
    function shorten(tag) {
      var at = tag.indexOf(' · ');
      if (at < 0) return tag;
      var head = tag.slice(0, at + 3), name = tag.slice(at + 3), m = /^(.*?)( \d+)?$/.exec(name);
      return SHORT[m[1]] ? head + SHORT[m[1]] + (m[2] || '') : tag;
    }
    function tags() {
      all('cs-pin').forEach(function (pin) {
        var tag = pin.querySelector('.cs-tag'), x = pin.querySelector('.cs-x');
        if (!tag || !x || pin.dataset.fullTag) return;
        var p = pin.getBoundingClientRect(), t = tag.getBoundingClientRect(), c = x.getBoundingClientRect();
        var need = 1.5 * (p.right - c.right);
        pin.dataset.tagGap = (c.left - t.right).toFixed(1); pin.dataset.tagNeed = need.toFixed(1);
        if (c.left - t.right >= need) return;
        var full = tag.textContent, short = shorten(full);
        if (short === full) return;
        pin.dataset.fullTag = full; pin.dataset.fullTagGap = (c.left - t.right).toFixed(1);
        pin.setAttribute('tag', short);
        pin.render();
        var t2 = pin.querySelector('.cs-tag').getBoundingClientRect(), c2 = pin.querySelector('.cs-x').getBoundingClientRect();
        pin.dataset.tagGap = (c2.left - t2.right).toFixed(1);
      });
    }
    (document.fonts && document.fonts.ready ? document.fonts.ready : Promise.resolve()).then(tags);
  });
})();
