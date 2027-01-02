/* Preferences and About (docs/design/screen.md, "Preferences and About"). The rows, their names, choices and
   words are the panel's Preferences (Prefs.cpp: the words for the value chosen); the values and the words that
   change (the device playing, the controller, the MCP server, the CPU lines, the version) are the synth's: the
   link's topic prefs, set by prefs.set { key, value }. Audio and MIDI is the standalone's own device setup, the topic
   audio and audio.set, audio.midi (the panel opened a window of its own). A refusal is said on the hint line
   (Link.act).

   Preferences is a dialog box (shared/box.js "dialog": centred over the dimmed views, as large as its content),
   opened by the gear: the sections in the kit's list at the left, one shown beside it, a setting a row (its name,
   its controls, its words under them); Save sound… and Reset sound… in the foot, the version at its right. Every
   section is a pane in the same grid cell, the ones not shown invisible, so the box is as wide and as high as the
   largest and keeps its size while the sections change (style.css). The device setup is one more pane, shown in Audio
   and MIDI's place. A pane names the part that shows it (data-shown-by), so the tools reach a part of one not shown
   (shared/screen.js). About by the logo, a small dialog over the dimmed views. The version also shows in the title bar, beside the
   reading; a click opens About. */
Link.ready.then(() => {
  "use strict";
  const make = (tag, cls, text) => {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text !== undefined) e.textContent = text;
    return e;
  };
  const views = document.getElementById("views");
  const ELLIPSIS = "\u2026";

  // the choices of a row: [value, words]; its words for the value chosen (Prefs.cpp's says); section: its group
  // (SECTIONS), "foot" an action in the box's foot; name: its words where they differ from the action's label
  const ROWS = [
    { key: "saveSound", label: "Sound", section: "foot", button: "Save sound" + ELLIPSIS, open: () => { show(false); if (window.SaveSound) window.SaveSound.open(); } },
    { key: "audio", label: "Audio and MIDI", name: "Devices", section: "audio", when: (p) => p.audio !== null, button: "Audio and MIDI settings" + ELLIPSIS,
      open: () => sheet(true), says: (p) => p.audio },
    { key: "controller", label: "MIDI controller", section: "audio", button: "Set up" + ELLIPSIS,
      open: () => { show(false); Link.act("controller.open", {}, "MIDI controller"); }, says: (p) => p.controller },
    { key: "clock", label: "MIDI clock in", section: "audio", when: (p) => p.clock !== null, choices: [[0, "Off"], [1, "Tempo"], [2, "Tempo + Start/Stop"]],
      says: (p) => (p.clockBpm > 0 ? "Following a MIDI clock: " + p.clockBpm.toFixed(1) + " BPM."
        : ["Off: the app's own tempo.", "Follows a clock's tempo; keeps it when the clock stops.", "Follows a clock's tempo, Start and Stop."][p.clock]) },
    { key: "keyboard", label: "Keyboard size", section: "playing", choices: [[0, "Off"], [25, "25"], [37, "37"], [49, "49"], [61, "61"], [88, "88"]],
      says: (p) => p.keyboardSays },
    { key: "velocity", label: "Velocity curve", section: "playing", choices: [[0, "Soft"], [1, "Normal"], [2, "Hard"]],
      says: (p) => ["Full volume with light playing.", "Linear.", "Needs harder playing for full volume."][p.velocity] },
    { key: "reset", label: "Reset", section: "foot" },
    { key: "quality", label: "Quality", section: "engine", choices: [["standard", "Standard"], ["high", "High"]],
      says: (p) => (p.quality === "high" ? "High: cleaner highs, about twice the CPU." : "Standard: the usual sound and CPU.") },
    { key: "multicore", label: "Multicore", section: "engine", choices: [[true, "Auto"], [false, "Off"]],
      says: (p) => (p.multicore ? "Auto: voices run on several CPU cores." : "Off: everything on the audio thread.") },
    { key: "cpu", label: "CPU", section: "engine", lines: (p) => p.cpu || [] },
    { key: "theme", label: "Theme", section: "display",
      choices: [["studio", "Studio"], ["ice", "Ice"], ["fresh", "Fresh"], ["graphite", "Graphite"], ["ember", "Ember"], ["prism", "Prism"]] },
    { key: "valueArcs", label: "Knob value arcs", section: "display", choices: [[true, "On"], [false, "Off"]] },
    // the same value as the title bar's "?" (hints.js; the view's popupHints, kept on this computer)
    { key: "popupHints", label: "Pop-up hints", section: "display", choices: [[true, "On"], [false, "Off"]],
      says: (p) => (p.popupHints ? "On: a card with the hint beside the control under the pointer." : "Off: the hint line alone.") },
    // the sizes the synth offers; none lit after a corner drag to another size
    { key: "windowSize", label: "Window size", section: "display", choices: (p) => (p.windowSizes || []).map((n) => [n, String(n)]),
      says: (p) => p.windowSizeSays,
      dimmed: (p) => Object.assign((p.windowSizesTooLarge || []).slice(), { why: "taller than this screen" }) },
    { key: "mcp", label: "MCP server", section: "developers", when: (p) => p.mcp !== null, choices: [[false, "Off"], [true, "On"]], value: (p) => p.mcp.on,
      says: (p) => p.mcp.says },
  ];
  // the sections, in their order, named as DAWs name them; one with no row shown is left out (a plugin: no Devices,
  // MIDI clock in or MCP server)
  const SECTIONS = [
    { id: "audio", name: "Audio and MIDI" },
    { id: "playing", name: "Playing" },
    { id: "engine", name: "Engine" },
    { id: "display", name: "Display" },
    { id: "developers", name: "For developers" },
  ];
  const DEVICES = { id: "devices", name: "Audio and MIDI settings" };
  // the section shown: the last one shown while the page lives, the first at start; the device setup in its place
  let section = SECTIONS[0].id, sheetOn = false;
  // a theme's look: "panel-" and its name, a look panel-looks.js or palette-looks.js registers
  const lookOf = (theme) => (theme && window.CS_LOOKS && window.CS_LOOKS["panel-" + theme] ? "panel-" + theme : null);

  // the box: its head (shared/box.js), the list and the panes, the foot with the actions and the version
  const el = make("cs-box", "prefs");
  for (const [k, v] of Object.entries({ id: "prefs", part: "prefs", "data-box": "dialog", "data-box-title": "Preferences", hidden: "" })) el.setAttribute(k, v);
  const list = make("cs-list", "prefs-list"), panes = make("div", "prefs-panes"), body = make("div", "prefs-body");
  body.append(list, panes);
  // the device setup's menus: in the box, not in a row (the body scrolls in a small window and would cut them)
  const menus = make("div", "prefs-menus");
  const foot = make("div", "box-foot prefs-foot"), actions = make("div", "prefs-actions"), version = make("span", "prefs-version");
  foot.append(make("span", "box-label", "Sound"), actions, version);
  el.append(body, foot, menus);
  views.append(el);
  let p = null, asking = false, stop = null, stopAudio = null, sectionPanes = [], devicesPane = null;
  const box = Box.wire(el, { escape: () => (sheetOn ? sheet(false) : show(false)), close: () => show(false) });

  function show(on) {
    if (on && !box.shown()) el.setAttribute("data-waiting", "");
    box.show(on);
    if (!on) {
      asking = false; sheetOn = false;
      if (stop) { stop(); stop = null; }
      if (stopAudio) { stopAudio(); stopAudio = null; }
      return;
    }
    if (!stop) stop = Link.subscribe("prefs", (x) => { p = x; draw(); });
  }
  function choiceRow(r) {
    const seg = make("span", "cs-seg");
    const now = r.value ? r.value(p) : p[r.key];
    const dimmed = r.dimmed ? r.dimmed(p) : null; // choices that work less well here, dimmed, still offered
    for (const [value, words] of typeof r.choices === "function" ? r.choices(p) : r.choices) {
      const b = make("cs-button", "", words);
      b.setAttribute("part", "prefs." + r.key + "." + String(value).toLowerCase());
      b.toggleAttribute("chosen", now === value);
      if (dimmed && dimmed.includes(value)) { b.setAttribute("dim", ""); b.setAttribute("hint", words + ": " + dimmed.why); }
      b.addEventListener("click", () => Link.act("prefs.set", { key: r.key, value }, r.label));
      seg.append(b);
    }
    return seg;
  }
  function button(words, part, fn) {
    const b = make("cs-button", "", words);
    b.setAttribute("part", part);
    b.addEventListener("click", fn);
    return b;
  }
  // a row's controls and the words for it now: its choices, its button, Reset's question, the CPU lines
  function partsOf(r) {
    const controls = make("div", "box-row");
    let says = r.says ? r.says(p) : "";
    if (r.key === "reset") {
      if (asking) {
        controls.append(button("Reset", "prefs.reset.yes", () => { asking = false; Link.act("sound.reset", {}, "Reset").then((x) => { if (x && x.ok !== false) show(false); }); }),
                        button("Cancel", "prefs.reset.no", () => { asking = false; draw(); }));
        says = "Loads the default sound and clears layer B. Continue?";
      } else controls.append(button("Reset sound" + ELLIPSIS, "prefs.reset", () => { asking = true; draw(); }));
    } else if (r.lines) {
      const cpu = make("div", "prefs-cpu");
      cpu.append(...r.lines(p).map((line) => make("div", "", line)));
      controls.append(cpu);
    } else if (r.choices) controls.append(choiceRow(r));
    else controls.append(button(r.button, "prefs." + r.key, r.open));
    return { controls, says };
  }
  // a setting's row: its name in the names' column, the controls, its words under them; wide: no words; cls: a class
  // of the controls' own
  function row(name, controls, says, wide, cls) {
    const r = make("div", "prefs-row"), c = controls.nodeType ? controls : make("div", "box-row");
    if (!controls.nodeType) c.append(...controls);
    if (cls) c.classList.add(cls);
    r.append(make("div", "prefs-name", name), c);
    if (wide) c.classList.add("prefs-wide");
    else r.append(make("div", "box-says", says || ""));
    return r;
  }
  // a pane: a section's rows (or the device setup's), on the panes' shared columns, its rows its own (style.css)
  function pane(id, shownBy, rows) {
    const e = make("div", "prefs-pane");
    e.dataset.pane = id;
    e.setAttribute("data-shown-by", shownBy);
    e.append(...rows);
    return e;
  }
  function draw() {
    if (!p) return;
    const shown = ROWS.filter((r) => !r.when || r.when(p));
    const groups = SECTIONS.map((s) => Object.assign({ rows: shown.filter((r) => r.section === s.id) }, s)).filter((s) => s.rows.length);
    if (!groups.some((s) => s.id === section)) section = groups[0].id;
    list.replaceChildren(...groups.map((s) => {
      const i = make("cs-item", "", s.name);
      i.setAttribute("part", "prefs.section." + s.id);
      i.dataset.section = s.id;
      i.addEventListener("click", () => { section = s.id; sheetOn = false; mark(); });
      return i;
    }));
    sectionPanes = groups.map((s) => pane(s.id, "prefs.section." + s.id, s.rows.map((r) => {
      const { controls, says } = partsOf(r), e = row(r.name || r.label, controls, says);
      e.dataset.key = r.key;
      return e;
    })));
    // the foot: the actions (Save sound…, Reset sound… with its question)
    actions.replaceChildren();
    for (const r of shown.filter((x) => x.section === "foot")) {
      const { controls, says } = partsOf(r);
      if (says) actions.append(make("span", "box-says", says));
      actions.append(...controls.childNodes);
    }
    version.textContent = p.version || "";
    about.version.textContent = p.version || "";
    // the standalone's devices, while the box is open, so their pane is ready when Audio and MIDI settings… opens it
    if (p.audio !== null && !stopAudio) stopAudio = Link.subscribe("audio", drawDevices);
    lay();
  }
  function lay() {
    panes.replaceChildren(...sectionPanes, ...(devicesPane ? [devicesPane] : []));
    mark();
    // shown once what decides its size has come: the settings (the sections alone size it)
    if (p) el.removeAttribute("data-waiting");
  }
  // the pane shown and the list's row chosen; the box's words for the tools (read_screen) name the pane
  function mark() {
    const on = sheetOn && devicesPane ? DEVICES.id : section;
    for (const e of panes.children) {
      e.toggleAttribute("data-shown", e.dataset.pane === on);
      e.inert = e.dataset.pane !== on;
    }
    for (const i of list.children) i.toggleAttribute("chosen", i.dataset.section === section);
    const s = on === DEVICES.id ? DEVICES : SECTIONS.find((x) => x.id === on);
    el.setAttribute("aria-label", "Preferences: " + (s ? s.name : ""));
    box.title(on === DEVICES.id ? DEVICES.name : "Preferences");
  }
  // the theme is the page's look at start and at once on each change, Preferences open or not (prefs.set from the box,
  // the MCP server or another window): its own lasting subscription, the box's ends when it closes
  function applyLook(theme) {
    const look = lookOf(theme), panel = document.querySelector("cs-panel");
    if (look && panel && panel.getAttribute("look") !== look) CS.set("look", look);
  }
  // Knob value arcs Off: the round knobs without their track and value arc (style.css), the same way
  // the version in the title bar (index.html's part version): the number of the synth's version words, "v" before it
  const barVersion = document.querySelector('cs-topbar [part="version"]');
  const showVersion = (words) => {
    const n = /\d+(?:\.\d+)+\S*/.exec(words || "");
    if (!barVersion || !n || barVersion.textContent === "v" + n[0]) return;
    barVersion.textContent = "v" + n[0];
    barVersion.setAttribute("hint", "CoolSynth " + n[0] + " \u00B7 click: About");
  };
  CS.ready.then(() => Link.subscribe("prefs", (x) => {
    applyLook(x && x.theme);
    document.documentElement.classList.toggle("value-arcs-off", !!x && x.valueArcs === false);
    showVersion(x && x.version);
  }));

  /* Audio and MIDI: the standalone's devices (its AudioDeviceManager, the panel's settings window): the device type,
     the output with the device playing (or why none) beside it, its output channels where it has more than two, the
     sample rate and the buffer size the device offers, each MIDI input on or off, the MIDI channel they play on, Back.
     In Audio and MIDI's place; Escape, Back or a section in the list returns. */
  function sheet(on) {
    sheetOn = on;
    if (on) section = "audio";
    mark();
  }
  // all: names, or [value, words]; an item of such a pair has a part name of its own ("prefs.midiChannel.5")
  function drop(id, words, all, chosen, pick) {
    // its words in a span of their own, cut with an ellipsis where the row is too narrow (the hint says them whole)
    const b = make("cs-button", "box-drop");
    b.append(make("span", "box-drop-words", words));
    b.setAttribute("hint", words);
    b.setAttribute("shows", "#" + id);
    b.setAttribute("part", "prefs." + id);
    const menu = make("cs-menu");
    menu.setAttribute("id", id);
    for (const one of all) {
      const [v, name] = Array.isArray(one) ? one : [one, String(one)];
      const i = make("cs-item", "", name);
      if (Array.isArray(one)) i.setAttribute("part", "prefs." + id + "." + v);
      i.toggleAttribute("chosen", v === chosen);
      i.addEventListener("click", () => pick(v));
      menu.append(i);
    }
    return [b, menu];
  }
  function drawDevices(a) {
    if (!a || a.absent) { devicesPane = null; menus.replaceChildren(); lay(); return; }
    const set = (args, what) => Link.act("audio.set", args, what);
    const seg = (all, now, key, label, words) => {
      const s = make("span", "cs-seg");
      for (const v of all) {
        const b = make("cs-button", "", words(v));
        b.toggleAttribute("chosen", v === now);
        b.addEventListener("click", () => set({ [key]: v }, label));
        s.append(b);
      }
      return s;
    };
    const [typeButton, typeMenu] = drop("audioType", a.type, a.types, a.type, (v) => set({ type: v }, "Device type"));
    const [outButton, outMenu] = drop("audioOutput", a.output, a.outputs, a.output, (v) => set({ output: v }, "Output"));
    // stereo pairs, offered by a device with more than two outputs
    const pairs = (a.outputPairs || []).map((x) => [x.first, x.name]), pair = pairs.find(([v]) => v === a.outputChannels);
    const [pairButton, pairMenu] = drop("outputChannels", pair ? pair[1] : "Choose" + ELLIPSIS, pairs, a.outputChannels, (v) => set({ outputChannels: v }, "Output channels"));
    const channels = [[0, "Omni"]].concat(Array.from({ length: 16 }, (_, i) => [i + 1, String(i + 1)]));
    const [channelButton, channelMenu] = drop("midiChannel", channels[a.midiChannel || 0][1], channels, a.midiChannel || 0, (v) => Link.act("audio.midi", { channel: v }, "MIDI channel"));
    menus.replaceChildren(typeMenu, outMenu, pairMenu, channelMenu);
    const inputs = a.midiInputs.map((m) => {
      const b = make("cs-button", "", m.name);
      b.setAttribute("part", "prefs.midi." + m.id);
      b.toggleAttribute("chosen", !!m.on);
      b.setAttribute("hint", m.name + (m.on ? ": on \u00B7 click: off" : ": off \u00B7 click: on"));
      b.addEventListener("click", () => Link.act("audio.midi", { id: m.id, on: !m.on }, "MIDI input"));
      return b;
    });
    devicesPane = pane(DEVICES.id, "prefs.audio", [
      row("Device type", [typeButton], "", true),
      row("Output", [outButton], a.says || ""),
      ...(pairs.length ? [row("Output channels", [pairButton], "", true)] : []),
      row("Sample rate", [seg(a.rates, a.rate, "rate", "Sample rate", (v) => (v / 1000).toFixed(1) + " kHz")], "", true),
      row("Buffer size", [seg(a.buffers, a.buffer, "buffer", "Buffer size", (v) => String(v))], "", true),
      row("MIDI inputs", inputs.length ? inputs : [make("span", "box-says", "No MIDI input found.")], "", true, "prefs-inputs"),
      row("MIDI channel", [channelButton], a.midiChannel ? "Only channel " + a.midiChannel + " plays. MIDI learn hears every channel." : "Omni: every channel plays."),
      row("", [button("\u2039 Back", "prefs.devices.back", () => sheet(false))], "", true),
    ]);
    devicesPane.classList.add("prefs-devices");
    lay();
  }

  // the gear opens it, and again closes it; prefs=1 in the address from the start (to look at it in a plain browser),
  // prefs=audio with Audio and MIDI settings shown
  const gear = document.querySelector('cs-topbar [part="prefs"]');
  if (gear) {
    gear.setAttribute("hint", "Preferences");
    gear.addEventListener("click", () => show(!box.shown()));
  }

  /* About (AboutBox.cpp): CoolSynth, the version, Close; a small dialog over the dimmed views (beside the logo it lay over the stage lens), Close, Escape or the
     logo's click again closes it */
  const aboutEl = make("cs-box", "about");
  for (const [k, v] of Object.entries({ id: "about", part: "about", "data-box": "dialog", "data-box-title": "CoolSynth", hidden: "" })) aboutEl.setAttribute(k, v);
  const about = { version: make("div", "about-version") };
  // the makers' lines (the owner, 2026-12-30): who, the project's page and the licence (LICENSE). The page's link asks
  // the synth to open it in the system's browser (outside.open, only addresses on LinkBridge's own list); the web view
  // itself opens only CoolSynth's own pages (ScreenView.cpp's pageAboutToLoad), so the click's own navigation is stopped.
  const aboutMakers = make("div", "about-line", "Made by tomcoolpxl");
  aboutMakers.setAttribute("part", "about.makers");
  const PROJECT_PAGE = "https://github.com/tomcoolpxl/CoolSynth";
  const aboutLink = make("a", "about-line about-link", "github.com/tomcoolpxl/CoolSynth");
  aboutLink.href = PROJECT_PAGE;
  aboutLink.setAttribute("part", "about.link");
  aboutLink.setAttribute("hint", "Opens the project's page in your browser");
  aboutLink.addEventListener("click", (ev) => { ev.preventDefault(); Link.act("outside.open", { address: PROJECT_PAGE }, "Project page"); });
  const aboutLicence = make("div", "about-line", "MIT License");
  aboutLicence.setAttribute("part", "about.licence");
  // the trademark line, the same sentence as the README's and THIRD_PARTY_NOTICES.txt's (the owner, 2026-12-29)
  const aboutTrademarks = make("div", "about-note", "Other makers' names for synthesizers, instruments and sound chips used in CoolSynth are trademarks of their owners, used only to describe a kind of sound; CoolSynth is not affiliated with or endorsed by them.");
  aboutTrademarks.setAttribute("part", "about.trademarks");
  const aboutClose = make("cs-button", "", "Close");
  aboutClose.setAttribute("part", "about.close");
  const aboutFoot = make("div", "box-row about-foot");
  aboutFoot.append(aboutClose);
  aboutEl.append(about.version, aboutMakers, aboutLink, aboutLicence, aboutTrademarks, aboutFoot);
  views.append(aboutEl);
  const aboutBox = Box.wire(aboutEl);
  aboutClose.addEventListener("click", () => aboutBox.show(false));
  const logo = document.querySelector('cs-topbar [part="logo"]');
  const showAbout = (on) => {
    if (on && !p) Link.subscribe("prefs", (x) => { if (!p) { p = x; about.version.textContent = x.version || ""; } });
    aboutBox.show(on);
  };
  if (logo) {
    logo.setAttribute("hint", "About CoolSynth");
    logo.addEventListener("click", () => showAbout(!aboutBox.shown()));
  }
  if (barVersion) barVersion.addEventListener("click", () => showAbout(!aboutBox.shown()));
  // a press outside About closes it (not the logo's or the version's own, which toggle it)
  document.addEventListener("pointerdown", (ev) => {
    if (!aboutBox.shown() || aboutEl.contains(ev.target) || (logo && logo.contains(ev.target)) || (barVersion && barVersion.contains(ev.target))) return;
    aboutBox.show(false);
  }, true);

  const q = new URLSearchParams(location.search).get("prefs");
  if (q) { show(true); if (q === "audio") sheet(true); }
  if (new URLSearchParams(location.search).get("about") === "1") showAbout(true);
  window.Prefs = { show, sheet, about: showAbout };
});
