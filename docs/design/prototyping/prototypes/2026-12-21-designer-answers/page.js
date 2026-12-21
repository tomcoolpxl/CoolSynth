/* page.js: three behaviours the kit lacks. A click on a card's picture folds or opens the card. A click anywhere on the
   EG's Target switch goes to its next choice. A folded card that has a short name in the designer's list shows that short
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
    // a click on an open card's picture folds the card, for every card that has a Fold button; a folded card's picture
    // already opens it in the kit, as in the app
    document.addEventListener('click', function (ev) {
      var pic = ev.target.closest ? ev.target.closest('cs-card[fold-button] .cs-screen') : null;
      if (!pic) return;
      var card = pic.closest('cs-card');
      if (card.getAttribute('size') === 'folded') return; // the kit opens it
      setTimeout(function () { card.size = 'folded'; }, 0);
    }, true);
    // the EG's Target: a click anywhere on the switch, its words or its name goes to the next choice, the last to the first
    Array.prototype.forEach.call(document.querySelectorAll('cs-switch[data-cycle]'), function (sw) {
      sw.addEventListener('click', function (ev) {
        ev.stopPropagation();
        var opts = (sw.getAttribute('options') || '').split('|'), at = opts.indexOf(sw.getAttribute('value'));
        sw.setAttribute('value', opts[(at + 1) % opts.length]);
        sw.render();
      }, true);
    });
    (document.fonts && document.fonts.ready ? document.fonts.ready : Promise.resolve()).then(function () { cards.forEach(fit); });
  });
})();
