/* Sketch mode (docs/design/prototyping/sketches/README.md; docs/design/screen.md, "Options and the compare page"): the page as the window's
   frame at its true shape, its real title bar, hint line and keys, and in the middle, in place of the views, the
   blocks of one sketch file (the kit's cs-block, laid out by the file's own CSS grid or flex with the tokens).

   sketch=<path> in the address: the file, its path from the checkout's root (docs/design/mockups/x/a.html), read
   through the server that serves this page. sketch= alone: the frame with its free room measured. The file is plain
   HTML: its <title> names it, its <style> elements and its body's parts are put in the middle. The root gets
   data-sketch-ready (1, or "failed") once it is in, and the middle shows what went wrong.

   Sketch.read(path) and Sketch.address(path) are also compare.html's, which shows several sketches side by side. */
(function () {
  "use strict";
  // the checkout's root from this folder (src/screen/page-play/), as the looks' pictures are named (index.html)
  const ROOT = "../../../";
  const here = new URLSearchParams(location.search);
  const address = (path) => new URL(ROOT + String(path).replace(/^\/+/, ""), location.href).href;

  // a sketch file: its title, its styles and its parts, parsed, not run (a sketch has no scripts)
  function read(path) {
    return fetch(address(path)).then((r) => {
      if (!r.ok) throw new Error(r.status + " " + r.statusText);
      return r.text();
    }).then((text) => {
      const doc = new DOMParser().parseFromString(text, "text/html");
      const title = (doc.title || "").trim() || String(path).split("/").pop().replace(/\.html?$/, "");
      const styles = [...doc.querySelectorAll("style")];
      styles.forEach((s) => s.remove());
      doc.querySelectorAll("script").forEach((s) => s.remove());
      return { title, styles, nodes: [...doc.body.childNodes] };
    });
  }
  window.Sketch = { read, address };

  const face = () => document.querySelector("cs-panel > cs-face");
  // the page itself (its root names it), not compare.html, which only reads sketches
  if (!here.has("sketch") || !document.documentElement.hasAttribute("data-link-page")) return;
  document.documentElement.classList.add("sketching");

  document.addEventListener("DOMContentLoaded", () => {
    const middle = document.createElement("div");
    middle.className = "sketch";
    middle.setAttribute("part", "sketch");
    face().append(middle);
    const path = here.get("sketch");
    const done = (state) => document.documentElement.setAttribute("data-sketch-ready", state);
    if (!path) {
      middle.innerHTML = '<cs-block kind="free" name="Room for a sketch" size></cs-block>';
      document.title = "Sketch: the frame";
      done("1");
      return;
    }
    read(path).then((s) => {
      middle.append(...s.styles, ...s.nodes);
      document.title = "Sketch: " + s.title;
      document.documentElement.setAttribute("data-sketch-title", s.title);
      done("1");
    }).catch((e) => {
      middle.innerHTML = "";
      const b = document.createElement("cs-block");
      b.setAttribute("kind", "free");
      b.setAttribute("name", "The sketch could not be read");
      b.setAttribute("note", path + ": " + e.message + " (open the page through a local server)");
      middle.append(b);
      done("failed");
    });
  });
})();
