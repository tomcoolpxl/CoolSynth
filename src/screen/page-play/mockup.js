/* Mock-up mode (docs/design/prototyping/README.md, "His folder"): the designer's folder laid over the page as built.

   mock=<folder> in the address: docs/design/prototyping/prototypes/<folder>/mock.css after the page's own styles,
   then that folder's mock.js once the page is up; either may be missing. Everything else shows as built.
   Only on the made-up synth: link.js loads link-fake.js only when no CoolSynth is behind the page, so inside the app
   window.LinkFake never exists and the word does nothing. The folder's name is a date and a short name
   (2026-12-29-example), letters, digits and hyphens, so no path leaves the prototypes folder.
   With sketch= as well, a sketch in his folder shows in the frame with his look (sketch.js; paths from the root).
   The root gets data-mock-ready: 1 once both are in, or "failed" with the reason in the console. */
(function () {
  "use strict";
  const FOLDER = /^\d{4}-\d{2}-\d{2}-[A-Za-z0-9]+(?:-[A-Za-z0-9]+)*$/;
  const PROTOTYPES = "../../../docs/design/prototyping/prototypes/"; // from this folder, as sketch.js names the root
  const name = new URLSearchParams(location.search).get("mock");
  const root = document.documentElement;
  if (name === null || !root.hasAttribute("data-link-page") || !window.Link) return;

  // a file of the folder, added at the head's end; a missing one is no fault (a sketch or a look alone)
  const add = (tag, attrs) => new Promise((resolve) => {
    const e = Object.assign(document.createElement(tag), attrs);
    e.onload = () => resolve(true);
    e.onerror = () => { e.remove(); resolve(false); };
    document.head.append(e);
  });

  Link.ready.then(() => {
    if (!window.LinkFake) return; // the app: no mock-ups
    if (!FOLDER.test(name)) {
      console.warn(`mock=${name}: a folder is named <yyyy-mm-dd>-<short-name>, letters, digits and hyphens`);
      root.setAttribute("data-mock-ready", "failed");
      return;
    }
    const folder = PROTOTYPES + name + "/";
    root.setAttribute("data-mock", name);
    add("link", { rel: "stylesheet", href: folder + "mock.css" })
      .then((css) => add("script", { src: folder + "mock.js" }).then((js) => {
        if (!css && !js) console.warn(`mock=${name}: neither mock.css nor mock.js was found in ${folder}`);
        root.setAttribute("data-mock-ready", css || js ? "1" : "failed");
      }));
  });
})();
