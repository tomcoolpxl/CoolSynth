/* Options: a design choice built in the page's own code, so the value the owner picks simply stays
   (docs/design/web-ui-trial.md, "Options and the compare page"). Loaded before the page's other scripts.

   A part declares its option once, beside the code it switches, and gets the value back:
     const rows = Options.declare("rows", {
       about: "The order of the Synth view's strips",
       values: { "mods-low": "Mods at the foot", "mods-above-fx": "Mods above Fx" },
       default: "mods-low",
       see: { view: "synth" },   // address words that show the choice; compare.html adds them (optional)
     });
   The value is the address's opt.<name>=<value> (opt.rows=mods-above-fx&opt.idle=knob: several at once), else the
   default. An unknown name or value is logged and the default stands; nothing shows on the page. The root element gets
   the class opt-<name>-<value>, for CSS. Options.get(name) gives the value again; Options.list() the declarations, for
   compare.html, which shows the page once per value.

   Retiring an option once the owner picked: delete its declaration and the branches (code and CSS) of the values not
   chosen, so the chosen behaviour is plain code. No default is changed and nothing is left behind. */
(function () {
  "use strict";
  const PREFIX = "opt.";
  const asked = new Map(); // name -> value, from the address
  for (const [k, v] of new URLSearchParams(typeof location !== "undefined" ? location.search || "" : ""))
    if (k.startsWith(PREFIX)) asked.set(k.slice(PREFIX.length), v);
  const declared = new Map();
  const warn = (words) => console.warn("Options: " + words);

  function declare(name, d) {
    if (declared.has(name)) { warn(`"${name}" declared twice; the first stands`); return declared.get(name).value; }
    const values = Object.keys(d.values || {});
    const fallback = values.includes(d.default) ? d.default : values[0];
    if (fallback !== d.default) warn(`"${name}": its default "${d.default}" is not one of its values; "${fallback}" stands`);
    let value = fallback;
    if (asked.has(name)) {
      const a = asked.get(name);
      if (values.includes(a)) value = a;
      else warn(`"${name}" has no value "${a}" (values: ${values.join(", ")}); "${fallback}" stands`);
    }
    declared.set(name, { name, about: d.about || "", values: values.map((v) => ({ value: v, label: d.values[v] })), default: fallback,
                         see: Object.assign({}, d.see || {}), value });
    document.documentElement.classList.add(`opt-${name}-${value}`);
    return value;
  }
  function get(name) {
    if (!declared.has(name)) { warn(`"${name}" is not declared`); return undefined; }
    return declared.get(name).value;
  }
  const list = () => [...declared.values()].map((o) => JSON.parse(JSON.stringify(o)));

  // a name in the address that nothing declared, once every script of the page has run
  document.addEventListener("DOMContentLoaded", () => {
    for (const n of asked.keys()) if (!declared.has(n)) warn(`the address names "${n}", which nothing declares; options: ${[...declared.keys()].join(", ")}`);
  });

  window.Options = { declare, get, list, PREFIX };
})();
