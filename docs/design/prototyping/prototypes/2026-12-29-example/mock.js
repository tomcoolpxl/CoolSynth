// A click the page lacks, for this mock-up only: Alt and a click on a modulator tile marks it (mock.css draws the mark).
document.addEventListener("click", (ev) => {
  const tile = ev.altKey && ev.target.closest('#synthView cs-chip[kind="mod"]');
  if (tile) tile.toggleAttribute("data-mock-marked");
});
