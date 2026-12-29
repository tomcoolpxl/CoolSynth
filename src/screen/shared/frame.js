/* Drawing only when something changed (docs/design/screen.md, "Drawing the live parts"): Frame.ask(fn) runs fn once
   in the next animation frame, however often it was asked before then; nothing runs while nothing asks, so a part
   that asks only when its data arrived or its box changed costs nothing at rest. Frame.same(a, b) says whether two
   served values are alike in every entry (a live topic's event equal to the last one is not drawn again). */
(function () {
  "use strict";
  const due = new Set();
  let asked = false;

  function run(t) {
    asked = false;
    const fns = [...due];
    due.clear();
    for (const fn of fns) { try { fn(t); } catch (err) { console.error(err); } }
  }

  function ask(fn) {
    due.add(fn);
    if (asked) return;
    asked = true;
    requestAnimationFrame(run);
  }

  function same(a, b) {
    if (a === b) return true;
    if (!a || !b || typeof a !== "object" || typeof b !== "object" || Array.isArray(a) !== Array.isArray(b)) return false;
    if (Array.isArray(a)) {
      if (a.length !== b.length) return false;
      for (let i = 0; i < a.length; i++) if (!same(a[i], b[i])) return false;
      return true;
    }
    const keys = Object.keys(a);
    if (keys.length !== Object.keys(b).length) return false;
    for (const k of keys) if (!same(a[k], b[k])) return false;
    return true;
  }

  window.Frame = { ask, same };
})();
