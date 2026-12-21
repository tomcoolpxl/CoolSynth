/* page.js: one behaviour the kit lacks. A folded card that has a short name in the designer's list shows that short
   name (his list of 20 December, the one the pinned tags use); opened again, it has its full name back. It reads and
   sets the kit's own cards only; it reaches no network, keeps nothing and runs no text as code. */
(function () {
  'use strict';
  if (!window.CS || !CS.ready) return;
  var SHORT = { 'Wavetable': 'Wave', 'String': 'Str', 'Sample': 'Smpl', 'Ladder': 'Ldr', 'Crusher': 'Crush', 'Folder': 'Fold', 'Saturator': 'Sat',
    'Formant': 'Form', 'Distortion': 'Dist', 'Phaser': 'Phsr', 'Flanger': 'Flngr', 'Chorus': 'Cho', 'Vintage Chorus': 'V Cho', 'Delay': 'Dly',
    'Reverb': 'Rev', 'Compressor': 'Comp', 'Stutter': 'Stut' };
  CS.ready.then(function () {
    var cards = Array.prototype.slice.call(document.querySelectorAll('cs-card[type]'));
    function fit(card) {
      var full = card.dataset.fullName || card.getAttribute('name') || card.getAttribute('type');
      var folded = card.getAttribute('size') === 'folded', want = full;
      if (folded && SHORT[full]) want = SHORT[full];
      card.dataset.fullName = full;
      if ((card.getAttribute('name') || card.getAttribute('type')) !== want) { card.setAttribute('name', want); card.render(); }
    }
    cards.forEach(function (card) {
      fit(card);
      new MutationObserver(function () { fit(card); }).observe(card, { attributes: true, attributeFilter: ['size'] });
    });
    (document.fonts && document.fonts.ready ? document.fonts.ready : Promise.resolve()).then(function () { cards.forEach(fit); });
  });
})();
