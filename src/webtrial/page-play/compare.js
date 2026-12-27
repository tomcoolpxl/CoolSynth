/* The compare page's script (compare.html; docs/design/web-ui-trial.md, "Options and the compare page"). The options'
   declarations are read from the page itself, loaded once in a hidden frame (Options.list(), options.js), so a part's
   own file stays the one place its option is described. Every word of this page's address but its own (option,
   layout) goes to each frame as it is; the option's see= words are added where the address does not give them. */
(function () {
  "use strict";
  const PAGE = "index.html";
  const OWN = ["option", "layout"];
  const here = new URLSearchParams(location.search);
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
    document.title = "Compare " + o.name + ": CoolSynth web trial";
    $("title").textContent = o.name;
    $("about").replaceChildren(o.about + " ", make("a", { href: "compare.html" }, ["All options"]));
    const main = $("main"), tabs = make("div", { class: "tabrow" }), frames = make("div", { class: "frames" });
    const see = Object.fromEntries(Object.entries(o.see).filter(([k]) => !here.has(k)));
    const choices = o.values.map((v) => {
      const address = addressOf(PAGE, see, { [`opt.${o.name}`]: v.value });
      const head = make("div", { class: "head" }, [
        make("b", {}, [v.label]), make("code", {}, [`opt.${o.name}=${v.value}` + (v.value === o.default ? " (default)" : "")]),
        make("a", { href: address, target: "_blank" }, ["Open alone"]),
      ]);
      const el = make("div", { class: "choice" }, [head, make("iframe", { src: address, title: v.label })]);
      const tab = make("button", { type: "button" }, [v.label]);
      tab.addEventListener("click", () => pick(choices.indexOf(choice)));
      const choice = { el, tab };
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
    for (const b of $("layout").querySelectorAll("button")) b.addEventListener("click", () => layout(b.dataset.layout));
    $("layout").hidden = false;
    pick(0);
    layout(here.get("layout") === "tabs" ? "tabs" : "side");
  }

  document.addEventListener("DOMContentLoaded", () => {
    declarations().then((options) => {
      if (!options) { showList([], "The page could not be read from here: open this page through a local server, not as a file."); return; }
      const name = here.get("option");
      const o = name && options.find((x) => x.name === name);
      if (o) showCompare(o);
      else showList(options, name ? `No option is named "${name}".` : "");
    });
  });
})();
