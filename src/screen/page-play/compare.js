/* The compare page's script (compare.html; docs/design/screen.md, "Options and the compare page"). The options'
   declarations are read from the page itself, loaded once in a hidden frame (Options.list(), options.js), so a part's
   own file stays the one place its option is described. Every word of this page's address but its own (option,
   layout, sketch, mock) goes to each frame as it is; the option's see= words are added where the address does not give them.
   sketch=<path>, once per sketch, shows sketch files (sketch.js) instead, one frame each, labelled by their titles.
   mock=<folder> shows the page as built beside the page with the designer's folder (mockup.js); with sketch= or
   option=, every frame gets it. theme=<name>, once per look, shows the page in each look (the made-up synth's start
   word; theme=all: every look the page registers). */
(function () {
  "use strict";
  const PAGE = "index.html";
  const OWN = ["option", "layout", "sketch", "mock", "theme"];
  let LOOKS = []; // the page's looks (theme= words), read with the declarations: { name, label, idea }
  const here = new URLSearchParams(location.search);
  const MOCK = here.get("mock") ? { mock: here.get("mock") } : {}; // the designer's folder, for the frames that show it
  const $ = (id) => document.getElementById(id);
  const make = (tag, attrs = {}, kids = []) => {
    const e = document.createElement(tag);
    for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
    e.append(...kids);
    return e;
  };

  // an address beside this page: its passed words, then the given ones over them
  function addressOf(file, ...over) {
    const q = new URLSearchParams();
    for (const [k, v] of here) if (!OWN.includes(k)) q.set(k, v);
    for (const words of over) for (const [k, v] of Object.entries(words)) q.set(k, v);
    const s = q.toString();
    return file + (s ? "?" + s : "");
  }

  // the declarations, from the page in a hidden frame
  function declarations() {
    return new Promise((resolve) => {
      const f = make("iframe", { src: addressOf(PAGE, { fit: "0" }), hidden: "" });
      f.addEventListener("load", () => {
        let list = null;
        try {
          list = f.contentWindow.Options.list();
          // the looks a theme= names: "panel-<name>", the page's own first (Ice, Fresh), then the palette looks
          LOOKS = Object.entries(f.contentWindow.CS_LOOKS || {}).filter(([k]) => k.startsWith("panel-"))
            .map(([k, v]) => ({ name: k.slice(6), label: v.label || k.slice(6).replace(/^./, (c) => c.toUpperCase()), idea: v.idea || "" }));
          // each value's frame at the window's shape (editor.js EditorShape: 1280 by the panel's design height)
          const shape = f.contentWindow.EditorShape, h = shape && shape.height();
          if (h) document.documentElement.style.setProperty("--frame-ratio", shape.width + " / " + h);
        } catch (e) { /* a file link: the frame is another origin */ }
        f.remove();
        resolve(list);
      });
      document.body.append(f);
    });
  }

  function showList(options, note) {
    $("title").textContent = "Options";
    $("about").textContent = "Design choices built into the page; each one's values side by side.";
    const box = make("div", { class: "list" });
    if (note) box.append(make("p", { class: "note" }, [note]));
    for (const o of options) {
      const values = make("ul", {}, o.values.map((v) => make("li", {}, [v.label + " ", make("code", {}, [`opt.${o.name}=${v.value}` + (v.value === o.default ? " (default)" : "")])])));
      box.append(make("section", {}, [
        make("h2", {}, [o.name]), make("p", {}, [o.about]), values,
        make("a", { href: addressOf("compare.html", { option: o.name }) }, ["Compare its values"]),
      ]));
    }
    if (!options.length) box.append(make("p", {}, ["No option is declared now."]));
    $("main").replaceWith(box);
  }

  function showCompare(o) {
    document.title = "Compare " + o.name + ": CoolSynth";
    $("title").textContent = o.name;
    $("about").replaceChildren(o.about + " ", make("a", { href: "compare.html" }, ["All options"]));
    const see = Object.fromEntries(Object.entries(o.see).filter(([k]) => !here.has(k)));
    showFrames(o.values.map((v) => ({ label: v.label, code: `opt.${o.name}=${v.value}` + (v.value === o.default ? " (default)" : ""),
                                      address: addressOf(PAGE, see, { [`opt.${o.name}`]: v.value }, MOCK) })));
  }

  // sketches (sketch.js): each file in the page's frame, its label the file's title, read from the file
  function showSketches(paths) {
    document.title = "Compare sketches: CoolSynth";
    $("title").textContent = "Sketches";
    $("about").textContent = "Labelled blocks at true size in the window's frame; not to build from.";
    const choices = showFrames(paths.map((p) => ({ label: p.split("/").pop(), code: p, address: addressOf(PAGE, { sketch: p }, MOCK) })));
    paths.forEach((p, i) => Sketch.read(p).then((s) => choices[i].name(s.title)).catch(() => choices[i].name(p + " (not read)")));
  }

  // the designer's folder (mockup.js): the page as built, then the page with his folder, the other words in both
  function showMock(name) {
    document.title = "Compare a mock-up: CoolSynth";
    $("title").textContent = "Mock-up " + name;
    $("about").textContent = "The page as built beside the page with the designer's folder, on the made-up synth.";
    showFrames([{ label: "As built", code: "", address: addressOf(PAGE) },
                { label: "With " + name, code: "mock=" + name, address: addressOf(PAGE, MOCK) }]);
  }

  // looks (theme=, the made-up synth's start word): each in the page's frame, labelled by the look's own label;
  // theme=all every look the page registers
  function showThemes(names) {
    if (names.includes("all")) names = LOOKS.map((l) => l.name);
    document.title = "Compare looks: CoolSynth";
    $("title").textContent = "Looks";
    $("about").textContent = "The page in each look on the made-up synth.";
    showFrames(names.map((n) => {
      const l = LOOKS.find((x) => x.name === n) || { label: n + " (no such look)", idea: "" };
      return { label: l.label, code: "theme=" + n + (l.idea ? " \u00B7 " + l.idea : ""), address: addressOf(PAGE, { theme: n }, MOCK) };
    }));
  }

  // the frames, side by side or as tabs; each { label, code, address }
  function showFrames(list) {
    const main = $("main"), tabs = make("div", { class: "tabrow" }), frames = make("div", { class: "frames" });
    const choices = list.map((v) => {
      const address = v.address, label = make("b", {}, [v.label]);
      const head = make("div", { class: "head" }, [label, make("code", {}, [v.code]), make("a", { href: address, target: "_blank" }, ["Open alone"])]);
      const el = make("div", { class: "choice" }, [head, make("iframe", { src: address, title: v.label })]);
      const tab = make("button", { type: "button" }, [v.label]);
      const name = (words) => { label.textContent = words; tab.textContent = words; el.querySelector("iframe").title = words; };
      tab.addEventListener("click", () => pick(choices.indexOf(choice)));
      const choice = { el, tab, name };
      tabs.append(tab); frames.append(el);
      return choice;
    });
    function pick(i) {
      choices.forEach((c, j) => { c.el.classList.toggle("chosen", i === j); c.tab.setAttribute("aria-pressed", String(i === j)); });
    }
    function layout(how) {
      main.classList.toggle("tabs", how === "tabs");
      for (const b of $("layout").querySelectorAll("button")) b.setAttribute("aria-pressed", String(b.dataset.layout === how));
      const q = new URLSearchParams(location.search);
      if (how === "tabs") q.set("layout", "tabs"); else q.delete("layout");
      history.replaceState(null, "", "compare.html?" + q.toString()); // a reload keeps the layout
    }
    main.append(tabs, frames);
    main.classList.toggle("many", list.length > 4);
    for (const b of $("layout").querySelectorAll("button")) b.addEventListener("click", () => layout(b.dataset.layout));
    $("layout").hidden = false;
    pick(0);
    layout(here.get("layout") === "tabs" ? "tabs" : "side");
    return choices;
  }

  document.addEventListener("DOMContentLoaded", () => {
    declarations().then((options) => {
      if (!options) { showList([], "The page could not be read from here: open this page through a local server, not as a file."); return; }
      if (here.has("sketch")) { showSketches(here.getAll("sketch")); return; }
      if (here.has("theme")) { showThemes(here.getAll("theme")); return; }
      if (MOCK.mock) { showMock(MOCK.mock); return; }
      const name = here.get("option");
      const o = name && options.find((x) => x.name === name);
      if (o) showCompare(o);
      else showList(options, name ? `No option is named "${name}".` : "");
    });
  });
})();
