/* look.js: this prototype's look, "notes-light": the kit's own light look "panel-ice" (kit/panel-looks.js) with one
   change, the Mods section's colour. The designer, 21 December 2026: #ffcc00 instead of the light blue, because Arp and
   Chord already use that blue. Light only for now: the dark look is taken off this page, as nothing here was drawn or
   checked in it. */
(function () {
  var looks = (window.CS_LOOKS = window.CS_LOOKS || {});
  delete looks["panel-fresh"];
  looks["notes-light"] = { extends: "panel-ice", light: true, sectionColours: { modulation: "#ffcc00" } };
})();
