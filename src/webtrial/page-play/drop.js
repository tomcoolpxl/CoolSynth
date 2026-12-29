/* A file dragged from the system's file manager onto a card (docs/design/web-ui-trial.md, "Dropping a file"). The
   drop is the synth's: the view takes it from the web view (NativeDrop.h) and the file's path never comes here. This
   page only says which card lies under the pointer and lights the one the synth says takes the files.
     CS_DROP.at(x, y)   the picture key of the card under x and y, each 0 to 1 of the view ("pA.g2"), else ""
     link.drop { card } the card lit while a file hovers over it (its state file-drop, ringed in its part's colour,
                        style.css); "" none */
(function () {
  "use strict";

  function at(x, y) {
    const el = document.elementFromPoint(x * innerWidth, y * innerHeight);
    const card = el && el.closest("cs-card[data-picture]");
    return card ? card.getAttribute("data-picture") : "";
  }

  let lit = null;
  function light(key) {
    if (lit) lit.removeAttribute("file-drop");
    lit = key ? document.querySelector(`cs-card[data-picture="${CSS.escape(key)}"]`) : null;
    if (lit) lit.setAttribute("file-drop", ""); // a state read_screen lists
  }

  if (window.Link) Link.listen("link.drop", (d) => light((d && d.card) || ""));
  window.CS_DROP = { at };
})();
